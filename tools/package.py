"""Build a clean package from an explicit file list and check the final bytes."""
import hashlib,json,zipfile,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
out=root/"bin/LostCities"
manifest=json.loads((out/"manifest.json").read_text())
platform=manifest["platform"]
assert platform in ("client","server") and manifest["entry"]=="LostCities.dll"
assert platform==sys.argv[1]
files={name:(out/name).read_bytes() for name in ("manifest.json","LostCities.dll")}
for name in ("icon.png","catalog.json","modmenu.json","defaults.json","THIRD_PARTY.md"):
    files[name]=(root/name).read_bytes()
    (out/name).write_bytes(files[name])
assert files["LostCities.dll"].startswith(b"MZ") and b"ll_mod_load" in files["LostCities.dll"]
assert files["icon.png"].startswith(b"\x89PNG")
data=json.loads(files["catalog.json"])
assert [len(data[k]) for k in ("parts","buildings","multibuildings","palettes")]==[207,37,14,30]
menu=json.loads(files["modmenu.json"])["config"]["files"][0]
defaults=json.loads(files["defaults.json"])
assert {row["key"] for s in menu["sections"] for row in s["options"]}==set(defaults)
assert defaults["profile"]=="default"
dest=root/"dist"/f"fABs-LostCities-{platform.title()}-x64-Windows.zip"
dest.parent.mkdir(exist_ok=True)
with zipfile.ZipFile(dest,"w",zipfile.ZIP_DEFLATED) as z:
    for name,b in files.items(): z.writestr("LostCities/"+name,b)
with zipfile.ZipFile(dest) as z:
    assert z.testzip() is None and len(z.namelist())==len(files)
    for name,b in files.items(): assert z.read("LostCities/"+name)==b
print(dest.name,hashlib.sha256(dest.read_bytes()).hexdigest())
