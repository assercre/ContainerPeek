"""Create the two release archives from locally compiled DLLs."""
from pathlib import Path
import hashlib
import json
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED

ROOT = Path(__file__).resolve().parent
OUT = ROOT / ".build" / "release" / "v1.0.0"


def package(side):
    spec = ROOT / side
    version = json.loads((spec / "manifest.json").read_bytes())["version"]
    client = side == "client"
    name = "Survival-Client" if client else "Server"
    ext = "mcmod" if client else "zip"
    display = version.removesuffix(".0")
    target = OUT / f"ContainerPeek-{name}-v{display}-MC26.60-Windows-x64.{ext}"
    prefix = "" if client else "mods/ContainerPeek/"
    entries = {
        "ContainerPeek.dll": ROOT / ".build" / side / "ContainerPeek.dll",
        "manifest.json": spec / "manifest.json",
        "config/config.json": spec / "config/config.json",
        "THIRD_PARTY_NOTICES.txt": ROOT / "THIRD_PARTY_NOTICES.txt",
    }
    if client:
        entries["modmenu.json"] = spec / "modmenu.json"
    data = {prefix + key: path.read_bytes() for key, path in entries.items()}
    OUT.mkdir(parents=True, exist_ok=True)
    with ZipFile(target, "w") as z:
        for key, contents in sorted(data.items()):
            z.writestr(ZipInfo(key), contents, compress_type=ZIP_DEFLATED, compresslevel=9)
    with ZipFile(target) as z:
        if z.testzip() or data != {key: z.read(key) for key in z.namelist()}:
            raise ValueError("Archive verification failed")
    print(hashlib.sha256(target.read_bytes()).hexdigest(), target.name)


if __name__ == "__main__":
    for side in ("client", "server"):
        package(side)
