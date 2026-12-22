"""Check the port's registry, ModMenuBE settings and Bedrock loot data."""
import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return json.loads((ROOT / path).read_text(encoding="utf8"))


catalog = read("catalog.json")
for key, count in {"buildings": 37, "multibuildings": 14, "parts": 207, "palettes": 30}.items():
    assert len(catalog[key]) == count, key
for name, part in catalog["parts"].items():
    assert part["slices"] and 0 < part["xsize"] <= 16 and 0 < part["zsize"] <= 16, name
    if "refpalette" in part:
        assert part["refpalette"] in catalog["palettes"], name
    for layer in part["slices"]:
        assert len(layer) == part["zsize"], name
        assert all(len(row.encode()) == part["xsize"] for row in layer), name
for name, building in catalog["buildings"].items():
    for row in building["parts"] + building.get("parts2", []):
        assert row["part"] in catalog["parts"], name
for name, layout in catalog["multibuildings"].items():
    assert len(layout["buildings"]) == layout["dimx"], name
    for column in layout["buildings"]:
        assert len(column) == layout["dimz"], name
        assert all(b in catalog["buildings"] for b in column), name
for style in catalog["citystyles"].values():
    for group, entries in style.get("selectors", {}).items():
        target = catalog[group if group in ("buildings", "multibuildings") else "parts"]
        for row in entries:
            assert row["value"] in target and row["factor"] > 0, row
for name, style in catalog["styles"].items():
    for group in style["randompalettes"]:
        assert group and all(r["palette"] in catalog["palettes"] for r in group), name

defaults = read("defaults.json")
settings = read("modmenu.json")["config"]["files"][0]
options = [row for section in settings["sections"] for row in section["options"]]
assert len(options) == len(defaults) == 64
assert defaults["existingWorlds"] is False
assert {row["key"] for row in options} == set(defaults)
spawners = next(section for section in settings["sections"] if section["title"] == "Spawners")
assert {option["key"]: defaults[option["key"]] for option in spawners["options"]} == {
    "spawners": True, "zombiesOnlyWithUndead": True, "allowZombie": True,
    "allowSkeleton": True, "allowSpider": True, "allowBlaze": True, "allowWitch": False,
}
assert defaults["loot"] and defaults["emptyChest"] == defaults["emptyBuilding"] == 0
assert defaults["profile"] == "default" and defaults["enabled"]
for row in options:
    value = defaults[row["key"]]
    if "choices" in row:
        choices = [choice["value"] for choice in row["choices"]]
        assert value in choices and len(choices) == len(set(choices))
        if row["key"] == "profile":
            assert len(choices) == 15
    if "min" in row:
        assert row["min"] <= value <= row["max"]

pack = Path("behavior_packs/LostCities")
manifest = read(pack / "manifest.json")
assert manifest["modules"][0]["type"] == "data"
for table in ("city", "rail_dungeon"):
    pools = read(pack / "loot_tables/chests/fabs_lostcities" / (table + ".json"))["pools"]
    assert pools
    for pool in pools:
        assert pool["rolls"]["min"] <= pool["rolls"]["max"]
        assert pool["entries"]
        for item in pool["entries"]:
            assert item["type"] == "item" and item["name"].startswith("minecraft:")
            assert item.get("weight", 1) > 0 and "modifier" not in item
            assert all(fn["function"] == "set_count" for fn in item["functions"])



city = read(pack / "loot_tables/chests/fabs_lostcities/city.json")
swords = [item for pool in city["pools"] for item in pool["entries"] if item["name"] == "minecraft:diamond_sword"]
assert len(swords) == 1 and swords[0]["weight"] == 2
assert swords[0]["functions"] == [{"function": "set_count", "count": {"min": 0, "max": 1}}]
assert any(row["value"] == "minecraft:chests/village/village_weaponsmith"
           for row in catalog["conditions"]["chestloot"]["values"])
print("Catalog, settings and both Bedrock loot tables passed")
