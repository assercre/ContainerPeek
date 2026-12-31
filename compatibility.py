"""Verify client/server loader and package layout against the eight prior local release manifests."""
from pathlib import Path
import argparse
import json
import subprocess
import tomllib

# Game build, client LL, server LL, server folder, previous public tag.
TARGETS = (
    ("1.26.60.05", "26.60.14", "26.60.7", "mods", "v2.0.8"),
    ("1.26.51.01", "26.51.9", "26.51.9", "plugins", "v2.0.7"),
    ("1.26.40.05", "26.40.6", "26.40.6", "plugins", "v2.0.6"),
    ("1.26.32.02", "26.32.4", "26.32.4", "plugins", "v2.0.5"),
    ("1.26.20.04", "26.20.7", "26.20.7", "plugins", "v2.0.4"),
    ("1.26.10.04", "26.10.14", "26.10.14", "plugins", "v2.0.3"),
    ("1.21.132.01", "1.9.9", "1.9.9", "plugins", "v2.0.2"),
    ("1.21.124.02", "1.8.0-rc.2", "1.8.0-rc.2", "plugins", "v2.0.1"),
)

def verify(data, row):
    game, client, server, folder, tag = row
    if data["id"] != "github.com/assercre/ContainerPeek" or data["version"] != tag[1:]:
        raise ValueError(f"incorrect resource or version for {game}")
    variants = data["variants"][""]
    for side, version, prefix in (("client", client, "mods"), ("server", server, folder)):
        variant, = (v for v in variants if v["side"] == side and v["platform"] == "win-x64")
        dep = variant["deps"]["github.com/LiteLDev/LeviLamina"]
        place = variant["assets"][0]["place"][0]
        dest = prefix + "/ContainerPeek/"
        if dep != version or place["dest"] != dest or place["src"] != (dest if side=="server" else ""):
            raise ValueError(f"mismatch: {game} {side} {dep} {place}")

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--history", type=Path, help="Local checkout containing tags v2.0.1 through v2.0.8")
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    sdks = json.loads((root/"dependencies.json").read_bytes())
    for row in TARGETS:
        game, client, server, folder, tag = row
        if args.history:
            spec = subprocess.check_output(["git", "-C", str(args.history), "show", tag+":lip.toml"])
            verify(tomllib.loads(spec.decode("utf-8-sig")), row)
        present = all("LeviLamina-"+v+".zip" in sdks for v in (client,server))
        print(game, client, server, folder, tag, "SDK declared" if present else "port pending")

if __name__=="__main__":
    main()
