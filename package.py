"""Create the two release archives from locally compiled DLLs."""
from pathlib import Path
import hashlib
import json
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
VERSION = "1.1.1"
OUT = ROOT / ".build" / "release" / f"v{VERSION}"


def package(side):
    spec = ROOT / side
    version = json.loads((spec / "manifest.json").read_bytes())["version"]
    if version != VERSION:
        raise ValueError(f"{side} manifest must use {VERSION}")
    client = side == "client"
    name = "Survival-Client" if client else "Server"
    ext = "mcmod" if client else "zip"
    display = version.removesuffix(".0")
    target = OUT / f"ContainerPeek-v{display}-MC26.51-{name}-Windows-x64.{ext}"
    prefix = "" if client else "plugins/ContainerPeek/"
    entries = {
        "ContainerPeek.dll": ROOT / ".build" / side / "ContainerPeek.dll",
        "manifest.json": spec / "manifest.json",
        "config/config.json": spec / "config/config.json",
        "THIRD_PARTY_NOTICES.txt": ROOT / "THIRD_PARTY_NOTICES.txt",
    }
    if client:
        entries["modmenu.json"] = spec / "modmenu.json"
    data = {prefix + key: path.read_bytes() for key, path in entries.items()}
    if f"ContainerPeek {version} {side} (Bedrock 26.51)".encode() not in data[prefix + "ContainerPeek.dll"]:
        raise ValueError(f"Rebuild the {side} DLL for {version} before packaging")
    OUT.mkdir(parents=True, exist_ok=True)
    with ZipFile(target, "w") as z:
        for key, contents in sorted(data.items()):
            z.writestr(ZipInfo(key), contents, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(target) as z:
        if z.testzip() or data != {key: z.read(key) for key in z.namelist()}:
            raise ValueError("Archive verification failed")
    return hashlib.sha256(target.read_bytes()).hexdigest() + "  " + target.name


if __name__ == "__main__":
    lines = [package(side) for side in ("server", "client")]
    (OUT / "README.md").write_bytes((ROOT / "README.md").read_bytes())
    (OUT / "SHA256SUMS.txt").write_bytes(("\n".join(lines) + "\n").encode("ascii"))
    print(*lines, sep="\n")
