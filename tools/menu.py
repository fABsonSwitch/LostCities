import json
from pathlib import Path
root = Path(__file__).resolve().parents[1]
defaults, sections = {}, []
def section(title):
    sections.append(dict(title=title, options=[]))
def option(key, label, default, lo=None, hi=None, choices=None):
    defaults[key] = default
    row = dict(key=key, label=label)
    if lo is not None:
        row.update(min=lo, max=hi, step=0.1 if type(default)==float else 1, format="%.1f" if type(default)==float else "%.0f")
    if choices:
        row["choices"] = [dict(value=k,label=v) for k,v in choices.items()]
    sections[-1]["options"].append(row)
section("World generation")
option("enabled","Generate cities",True)
option("profile","Generation type","default",choices=dict(
    default="Regular cities",rarecities="Rare cities",onlycities="Only cities",
    tallbuildings="Tall buildings",safe="Safe",nodamage="No damage",ancient="Ancient",
    wasteland="Wasteland",atlantis="Atlantis",floating="Floating islands",cavern="Cavern",
    space="Space",biosphere="Biosphere",biosphere_caves="Cavern spheres"))
option("frequency","City centre chance per chunk (%)",1.0,0,100)
option("minRadius","Minimum city radius (blocks)",50,16,256)
option("maxRadius","Maximum city radius (blocks)",128,16,256)
option("threshold","City coverage threshold (%)",20,0,100)
option("ground","Street elevation",71,40,140)
option("spawnCity","City at world origin",False)
option("scattered","Roadside buildings and wilderness structures",True)
option("spawnMode","New world spawn", "vanilla", choices=dict(vanilla="Profile default",city="City street",building="Inside a building",wilderness="Outside the city"))
option("spawnRadius","New world spawn search radius (chunks)",32,4,64)
option("nether","Generate cities in the Nether",False)
section("Lost city dimension")
option("dimension","Register lostcities:lostcity (requires MoreDimensions 0.16.0)",False)
option("dimensionOnly","Generate cities only in the separate dimension",False)
option("bedBase","Block under both halves of the ritual bed","minecraft:diamond_block")
section("Architecture")
option("building","Building chance (%)",30,0,100)
option("minFloors","Minimum floors",1,1,24)
option("maxFloors","Maximum floors",8,1,32)
option("cellars","Maximum basements",3,0,5)
option("complexes","Large complexes (%)",25,0,100)
option("parks","Park chance on open lots (%)",80,0,100)
option("streetSpacing","Blocks between streets (chunks)",4,3,8)
option("primarySpacing","Primary street spacing (chunks)",8,4,32)
option("primaryChance","Optional primary street chance (%)",45,0,100)
option("tertiaryChance","Short side street chance (%)",40,0,100)
option("bridgeMax","Maximum primary bridge length (chunks)",12,1,24)
option("railXSpacing","East-west railway spacing (chunks)",10,4,48)
option("railZSpacing","North-south railway spacing (chunks)",10,4,48)
option("highways","Elevated highways",True)
option("railways","Underground railways",True)
option("stations","Rail stations",True)
option("bridges","Bridges over water",True)
section("Decay")
option("ruins","Ruined buildings (%)",5,0,100)
option("craters","Large explosion chance (%)",0.2,0,100)
option("miniCraters","Small explosion chance (%)",3,0,100)
option("debris","Rubble (%)",3,0,100)
option("foliage","Overgrowth (%)",3,0,100)
section("Interiors")
option("loot","Generate chest loot",True)
option("emptyBuilding","Buildings without loot (%)",20,0,100)
option("emptyChest","Empty chests (%)",20,0,100)
option("spawners","Generate monster spawners",True)
option("lighting","Interior lighting",False)
menu=dict(description="fABs LostCities | Restart after editing. Changes affect new terrain. TACZ loot follows the installed loot integration settings.",
          config=dict(files=[dict(path="config/config.json", title="fABs LostCities", restartRequired=True,sections=sections)]))
for name,obj in [("defaults",defaults),("modmenu",menu)]:
    (root/(name+".json")).write_text(json.dumps(obj,indent=2)+"\n", encoding="utf8")
