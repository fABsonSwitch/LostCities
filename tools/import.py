"""Extract only the Lost Cities data registry from the supplied Fabric distribution."""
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
