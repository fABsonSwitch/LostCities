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
bp=root/"behavior_packs/LostCities"
for path in bp.rglob("*.json"):
    files[path.relative_to(root).as_posix()]=path.read_bytes()
    json.loads(path.read_bytes())
files["behavior_packs/LostCities/pack_icon.png"]=files["icon.png"]
for name,content in files.items():
    if name.startswith("behavior_packs/"):
        (out/name).parent.mkdir(parents=True,exist_ok=True)
        (out/name).write_bytes(content)
assert len([k for k in files if "/loot_tables/" in k])==2
assert files["LostCities.dll"].startswith(b"MZ") and b"ll_mod_load" in files["LostCities.dll"]
assert b"ll_memory_operator_overrided" in files["LostCities.dll"]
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
