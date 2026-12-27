"""Build against the local Windows x64 Bedrock runtime. Never edits the installation."""
from pathlib import Path
import argparse
import concurrent.futures
import hashlib
import json
import os
import re
import shutil
import subprocess
import winreg
import zipfile

ROOT = Path(__file__).resolve().parent
BUILD = ROOT / ".build"
VERSIONS = {"client": "26.60.14", "server": "26.60.7"}


def run(*args):
    subprocess.run(list(map(str, args)), check=True, cwd=BUILD)


def reuse_header(src, dst):
    # Both local targets share this cache. Do not reopen identical files
    # for writing while the other compiler is reading the same header.
    if not Path(dst).is_file() or Path(dst).read_bytes() != Path(src).read_bytes():
        return shutil.copyfile(src, dst)
    return dst


def fetch(pair):
    name, spec = pair
    archive = BUILD / "downloads" / name
    if not archive.is_file():
        part = archive.with_suffix(".tmp")
        run("curl.exe", "-fsSL", "--retry", "2", "--max-time", "180", spec["url"], "-o", part)
        part.replace(archive)
    if hashlib.sha256(archive.read_bytes()).hexdigest() != spec["sha256"]:
        raise ValueError(f"Checksum mismatch for {archive}")
    dest = BUILD / "headers" / (archive.stem + "-" + spec["sha256"][:10])
    dest.mkdir(exist_ok=True, parents=True)
    if name == "expected.hpp":
        (dest / "nonstd").mkdir(exist_ok=True)
        reuse_header(archive, dest / "nonstd" / name)
        return name, dest
    marker = dest / ".complete"
    if not marker.exists():
        run("tar.exe", "-xf", archive, "-C", dest)
        marker.touch()
    if name == "prelink-release.zip":
        return name, next(dest.rglob("prelink.exe"))
    with zipfile.ZipFile(archive) as z:
        directory = dest / z.namelist()[0].split("/")[0] / spec["include"]
    if name == "pcg-cpp.zip":
        shutil.copytree(directory, dest / "pcg_cpp", dirs_exist_ok=True, copy_function=reuse_header)
        return name, dest
    return name, directory


def toolchain():
    locator = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = Path(subprocess.check_output([locator, "-latest", "-products", "*", "-requires",
        "Microsoft.VisualStudio.Component.VC.Tools.x86.x64", "-property", "installationPath",
        "-utf8"], encoding="utf-8").strip())
    version = (vs / "VC/Auxiliary/Build/Microsoft.VCToolsVersion.default.txt").read_text().strip()
    vc = vs / "VC/Tools/MSVC" / version
    clang = vs / "VC/Tools/Llvm/x64/bin"
    with winreg.OpenKey(winreg.HKEY_LOCAL_MACHINE, r"SOFTWARE\Microsoft\Windows Kits\Installed Roots") as key:
        kit = Path(winreg.QueryValueEx(key, "KitsRoot10")[0])
    sdk = max(p for p in (kit / "Include").glob("10.*") if (p / "um/Windows.h").exists())
    os.environ["PATH"] = os.pathsep.join([str(vc / "bin/Hostx64/x64"), str(clang), os.environ["PATH"]])
    os.environ["INCLUDE"] = os.pathsep.join(map(str, [vc / "include", sdk / "ucrt", sdk / "shared", sdk / "um", sdk / "winrt"]))
    os.environ["LIB"] = os.pathsep.join(map(str, [vc / "lib/x64", kit / "Lib" / sdk.name / "ucrt/x64", kit / "Lib" / sdk.name / "um/x64"]))


def build(side, base):
    base = base.resolve()
    loader = base / "mods/LeviLamina"
    version = VERSIONS[side]
    if json.loads((loader / "manifest.json").read_text(encoding="utf-8-sig"))["version"] != version:
        raise ValueError("This target needs LeviLamina " + version)
    spec = json.loads((ROOT / "dependencies.json").read_text())
    sdk = "LeviLamina-" + version + ".zip"
    entries = [(k, v) for k, v in spec.items() if k == sdk or not k.startswith("LeviLamina")]
    with concurrent.futures.ThreadPoolExecutor(max_workers=5) as pool:
        paths = dict(pool.map(fetch, entries))
    src = paths.pop(sdk)
    provider = paths.pop("SymbolProvider.zip")
    prelink = paths.pop("prelink-release.zip")
    inc = [src / s for s in ("client/windows", "client/common", "common/windows", "common/common")]
    if side == "server":
        inc = [src, src.parent / "src-server"]
    inc += list(paths.values())
    out = Path(side)
    (BUILD / out / "pre/lib").mkdir(exist_ok=True, parents=True)
    exports = subprocess.check_output(["dumpbin.exe", "/nologo", "/exports", loader / "LeviLamina.dll"])
    symbols = re.findall(rb"(?m)^\s+\d+\s+[0-9A-F]+\s+[0-9A-F]{8}\s+(\S+)", exports)
    (BUILD / out / "ll.def").write_bytes(b"LIBRARY LeviLamina.dll\nEXPORTS\n  " + b"\n  ".join(symbols) + b"\n")
    lib = out / "LeviLamina.lib"
    run("lib.exe", "/nologo", "/machine:x64", f"/def:{out}/ll.def", f"/out:{lib}")
    source = ROOT / "src"
    if side == "server":
        source = BUILD / out / "source"
        shutil.copytree(ROOT / "src", source, dirs_exist_ok=True)
        shutil.copytree(ROOT / "server-src", source, dirs_exist_ok=True)
    flags = ["/nologo", "/c", "/std:c++20", "/MD", "/O2", "/EHsc", "/utf-8"]
    run("clang-cl.exe", *flags, f"/Fo{out}/sp.obj", provider / "SymbolProvider.cpp")
    defines = ["LL_PLAT_C" if side == "client" else "LL_PLAT_S", "NDEBUG", "_HAS_CXX23=1",
        "_AMD64_", "UNICODE", "NOMINMAX", "WIN32_LEAN_AND_MEAN", "FMT_HEADER_ONLY",
        "FMT_USE_FULL_CACHE_DRAGONBOX=1", "ENTT_PACKED_PAGE=128", "ENTT_SPARSE_PAGE=4096", "ENTT_NO_MIXIN"]
    run("clang-cl.exe", *flags, "/permissive-", "/bigobj", "-Wno-everything", "-Wdeprecated-declarations",
        *["/D"+d for d in defines], *["/I"+str(p) for p in inc], f"/Fo{out}/peek.obj", source / "Main.cpp")
    shutil.copyfile(base / "bedrock_runtime_data", BUILD / out / "bedrock_runtime_data")
    run(prelink, side + "-windows-x64", out / "pre", out / "bedrock_runtime_data", out / "peek.obj", lib)
    run("link.exe", "/nologo", "/DLL", "/INCREMENTAL:NO", "/OPT:REF", "/OPT:ICF", "/MACHINE:X64",
        "/DELAYLOAD:bedrock_runtime.dll", f"/out:{out}/ContainerPeek.dll", out / "peek.obj", lib,
        out / "pre/lib/bedrock_runtime_api.lib", "kernel32.lib", "user32.lib", out / "sp.obj")
    dll = BUILD / out / "ContainerPeek.dll"
    expected = json.loads((ROOT / side / "manifest.json").read_bytes())["version"]
    if f"ContainerPeek {expected} {side}".encode() not in dll.read_bytes():
        raise ValueError(f"Missing ContainerPeek {expected} {side} entry marker in {dll}")
    print("Built", dll)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("target", choices=["client", "server", "test"])
    parser.add_argument("instance", nargs="?", type=Path)
    opts = parser.parse_args()
    (BUILD / "downloads").mkdir(parents=True, exist_ok=True)
    toolchain()
    if opts.target == "test":
        for test in ("preview_test", "live_container_test", "block_motion_test", "camera_test", "work_budget_test", "status_test", "flight_test", "hopper_rate_test",
                     "dashboard52_test", "detail_marks_test", "expanded_details_test", "signals52_test", "signals52_power", "signals52_routes", "nature52_test", "water_clock_test", "head_water_test", "saddle_chest_test", "mob_motion_test", "mob_bars_test", "transport52"):
            run("clang-cl.exe", "/nologo", "/std:c++20", "/EHsc", "/MD", "/O2", "/utf-8",
                f"/Fe:{test}.exe", ROOT / "tests" / (test + ".cpp"))
            run(BUILD / (test + ".exe"))
    elif opts.instance:
        build(opts.target, opts.instance)
    else:
        parser.error("Pass the directory containing bedrock_runtime_data.")
