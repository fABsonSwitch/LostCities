"""Convert the Lost Cities registry and chest loot from the supplied Fabric distribution."""
import json, sys, zipfile
from pathlib import Path
root = Path(__file__).resolve().parents[1]
data = {}
with zipfile.ZipFile(sys.argv[1]) as jar:
    assert json.loads(jar.read("fabric.mod.json"))["version"] == "26.4-13.0.1-fabric"
    for path in jar.namelist():
        if path.startswith("data/lostcities/lostcities/") and path.endswith(".json"):
            category, name = path.split("/")[-2:]
            data.setdefault(category, {})[name[:-5]] = json.loads(jar.read(path))
assert len(data["parts"]) == 207
for building in data["buildings"].values():
    for rule in building["parts"]:
        assert rule["part"] in data["parts"]
(root / "catalog.json").write_text(json.dumps(data, separators=(",",":")), encoding="utf8")

# Translate the two Java pools without adding a second weapon roll.
dest = root / "behavior_packs/LostCities/loot_tables/chests/fabs_lostcities"
dest.mkdir(parents=True, exist_ok=True)
with zipfile.ZipFile(sys.argv[1]) as jar:
    for source, target in (("lostcitychest","city"),("raildungeonchest","rail_dungeon")):
        obj = json.loads(jar.read(f"data/lostcities/loot_table/chests/{source}.json"))
        for pool in obj["pools"]:
            pool.pop("name")
            if pool["rolls"].pop("type") != "minecraft:uniform":
                raise ValueError("Unsupported Java roll distribution")
            for entry in pool["entries"]:
                entry["functions"] = []
                for modifier in entry.pop("modifier"):
                    assert modifier["type"]=="set_count"
                    count=modifier["count"]
                    if isinstance(count,dict):
                        if count.pop("type") != "minecraft:uniform":
                            raise ValueError("Unsupported Java count distribution")
                    entry["functions"].append(dict(function="set_count", count=count))
        (dest / (target+".json")).write_text(json.dumps(obj,indent=2)+"\n",encoding="utf8")
