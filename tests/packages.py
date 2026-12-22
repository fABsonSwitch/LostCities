"""Verify both packaged targets and optionally their installed loader imports."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parents[1]


def check_imports(binary, loader, dumpbin):
    def dump(flag, path):
        return subprocess.check_output([str(dumpbin), flag, str(path)]).decode("latin1").replace("\r", "")

    imports = set(re.findall(r"^ +[0-9A-F]+ ([^.\s]\S*)$", dump("/imports:LeviLamina.dll", binary), re.M))
    exports = set(re.findall(r"^ +\d+ +[0-9A-F]+ [0-9A-F]+ (\S+)", dump("/exports", loader), re.M))
    assert imports and not imports - exports, sorted(imports - exports)
    for name in ("ll_mod_load", "ll_memory_operator_overrided"):
        assert re.search(r" " + name + "$", dump("/exports", binary), re.M), name
    print(f"  {len(imports)} LeviLamina imports resolved")


def verify(target, folder, loader, dumpbin):
    archive = ROOT / "dist" / f"fABs-LostCities-{target.title()}-x64-Windows.zip"
    with ZipFile(archive) as z:
        assert z.testzip() is None
        files = {name.removeprefix("LostCities/"): z.read(name) for name in z.namelist()}
        assert len(files) == len(z.namelist())
        assert all(name.startswith("LostCities/") for name in z.namelist())
    manifest = json.loads(files.pop("manifest.json"))
    assert manifest["name"] == "LostCities" and manifest["platform"] == target
    assert manifest["entry"] == "LostCities.dll"
    binary = folder / (target + ".dll")
    binary.write_bytes(files.pop("LostCities.dll"))
    image = binary.read_bytes()
    assert image[:2] == b"MZ" and b"ll_memory_operator_overrided" in image and b"ll_mod_load" in image
    offset = int.from_bytes(image[60:64], "little")
    assert image[offset:offset+6] == b"PE\x00\x00\x64\x86"
    pack = Path("behavior_packs/LostCities")
    pack_manifest = json.loads(files[(pack / "manifest.json").as_posix()])
    pack_version = pack_manifest["header"]["version"]
    assert all(module["version"] == pack_version for module in pack_manifest["modules"])
    version = ".".join(map(str, pack_version))
    assert manifest["version"] == version
    assert f'version = "{version}"' in (ROOT / "lip.toml").read_text()
    expected = {"catalog.json", "defaults.json", "modmenu.json", "icon.png", "THIRD_PARTY.md"}
    expected.update(path.relative_to(ROOT).as_posix() for path in (ROOT / pack).rglob("*.json"))
    assert files.pop((pack / "pack_icon.png").as_posix()) == files["icon.png"]
    assert set(files) == expected
    for name in expected:
        assert files[name] == (ROOT / name).read_bytes(), name
    print(target, version, hashlib.sha256(archive.read_bytes()).hexdigest())
    if loader:
        check_imports(binary, loader, dumpbin)
    return files, image


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--client-loader", type=Path)
    parser.add_argument("--server-loader", type=Path)
    parser.add_argument("--dumpbin", default="dumpbin")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        client, client_dll = verify("client", Path(tmp), args.client_loader, args.dumpbin)
        server, server_dll = verify("server", Path(tmp), args.server_loader, args.dumpbin)
        assert client == server and client_dll != server_dll
