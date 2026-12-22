"""Regenerate the Java comparison values using a trusted local Lost Cities JAR."""

import argparse
import json
import subprocess
import tempfile
import re
import zipfile
from pathlib import Path

# The standalone planners only use these three methods from Minecraft.
# Keep their test doubles outside the game and the distributed packages.
STUBS = {
    "net.minecraft.util.RandomSource":
        "public interface RandomSource {double nextDouble(); int nextInt(int n);}",
    "net.minecraft.util.Mth":
        "public class Mth {public static int floor(double x){return (int)Math.floor(x);}}",
    "net.minecraft.world.level.levelgen.LegacyRandomSource":
        "public class LegacyRandomSource extends java.util.Random implements net.minecraft.util.RandomSource "
        "{public LegacyRandomSource(long seed){super(seed);}}",
}


# Supply the narrow world interface used by the original Railway bytecode.
# The fixture has level ground, no highways and the default rail spacing.
BASE = "mcjty.lostcities."
WORLD = BASE + "worldgen."
LOST = WORLD + "lost."
PARTS = LOST + "regassets.data."
STUBS.update({
    BASE + "config.LostCityProfile": """
        public class LostCityProfile {
            public int RAILWAY_LEVEL_OFFSET=0, RAILWAY_SPACING_EAST_WEST=10, RAILWAY_SPACING_NORTH_SOUTH=10;
            public boolean RAILWAYS_CAN_END, RAILWAYS_ENABLED=true, RAILWAY_STATIONS_ENABLED=true,
                           RAILWAY_SURFACE_STATIONS_ENABLED=true;
            public boolean isSpace(){return false;}
            public boolean isSpheres(){return false;}
        }""",
    BASE + "varia.ChunkCoord": """
        public record ChunkCoord(int chunkX,int chunkZ) {
            public ChunkCoord offset(int x,int z){return new ChunkCoord(chunkX+x,chunkZ+z);}
            public ChunkCoord west(){return offset(-1,0);}
            public ChunkCoord east(){return offset(1,0);}
        }""",
    WORLD + "IDimensionInfo": """
        public interface IDimensionInfo {
            long getSeed();
            mcjty.lostcities.config.LostCityProfile getProfile();
            default mcjty.lostcities.worldgen.lost.cityassets.WorldStyle getWorldStyle(){
                return new mcjty.lostcities.worldgen.lost.cityassets.WorldStyle();
            }
        }""",
    LOST + "cityassets.WorldStyle": """
        import mcjty.lostcities.worldgen.lost.regassets.data.PartSelector;
        public class WorldStyle {public PartSelector getPartSelector(){return new PartSelector();}}""",
    PARTS + "PartSelector":
        "public class PartSelector {public RailwayParts railwayParts(){return new RailwayParts();}}",
    PARTS + "RailwayParts": """
        import java.util.List;
        public class RailwayParts {
            public List<String> stationOpen(){return List.of("station_open");}
            public List<String> stationOpenRoof(){return List.of("station_openroof");}
        }""",
    LOST + "Highway": """
        import mcjty.lostcities.config.LostCityProfile;
        import mcjty.lostcities.varia.ChunkCoord;
        import mcjty.lostcities.worldgen.IDimensionInfo;
        public class Highway {
            public static int getXHighwayLevel(ChunkCoord c,IDimensionInfo i,LostCityProfile p){return -1;}
            public static int getZHighwayLevel(ChunkCoord c,IDimensionInfo i,LostCityProfile p){return -1;}
        }""",
    LOST + "BuildingInfo": """
        import mcjty.lostcities.config.LostCityProfile;
        import mcjty.lostcities.varia.ChunkCoord;
        import mcjty.lostcities.worldgen.IDimensionInfo;
        import java.util.Random;
        public class BuildingInfo {
            public static int getCityLevel(ChunkCoord c,IDimensionInfo i){return 0;}
            public static LostCityProfile getProfile(ChunkCoord c,IDimensionInfo i){return i.getProfile();}
            public static boolean isCityRaw(ChunkCoord c,IDimensionInfo i,LostCityProfile p){
                if(!p.RAILWAYS_CAN_END) return true;
                float sum=0;
                for(int a=-8;a<=8;a++) for(int b=-8;b<=8;b++) {
                    int x=c.chunkX()+a,z=c.chunkZ()+b;
                    if(new Random(z*797003437L+x*295075153L).nextDouble()>=.001)continue;
                    int radius=50+new Random(z*100001653L+x*295075153L).nextInt(78);
                    double d=Math.sqrt(a*a+b*b)*16;
                    if(d<radius) sum+=(float)((radius-d)/radius);
                }
                return sum>.2f;
            }
        }""",
})


def extract(jar, root):
    with zipfile.ZipFile(jar) as archive:
        meta = json.loads(archive.read("fabric.mod.json"))
        if meta["id"] != "lostcities" or meta["version"] != "26.4-13.0.1-fabric":
            raise ValueError("Expected Lost Cities 26.4-13.0.1-fabric")
        for name in archive.namelist():
            if not re.fullmatch(r"mcjty/lostcities/[A-Za-z0-9_$/]+[.]class", name):
                continue
            if not ("/worldgen/highway/" in name or "/worldgen/street/" in name or name.endswith((
                "/LegacySimplexNoise.class", "/QualityRandom.class", "/PerlinNoiseGenerator14.class",
                "/worldgen/lost/Railway.class", "/worldgen/lost/Railway$RailChunkInfo.class",
                "/worldgen/lost/Railway$RailDirection.class", "/worldgen/lost/Railway$1.class",
                "/api/RailChunkType.class", "/CityRarityMap.class", "/NoiseGeneratorSimplex.class", "/NoiseGeneratorPerlin.class"
            ))):
                continue
            target = root / name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(archive.read(name))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("jar", type=Path)
    parser.add_argument("--jdk", type=Path, help="JDK root, version 25 or newer")
    options = parser.parse_args()
    java = options.jdk / "bin/java" if options.jdk else "java"
    javac = options.jdk / "bin/javac" if options.jdk else "javac"
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        extract(options.jar, root)
        for name, body in STUBS.items():
            package, cls = name.rsplit(".", 1)
            path = root / package.replace(".", "/") / (cls + ".java")
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_text(f"package {package}; {body}", encoding="utf8")
        sources = list(root.rglob("*.java")) + list(Path(__file__).resolve().with_name("java").glob("*.java"))
        subprocess.run([javac, "-proc:none", "-cp", root, "-d", root, *sources], check=True)
        for program in ("Compare", "Routes", "Ruins", "RailProbe"):
            subprocess.run([java, "-cp", root, program], check=True)


if __name__ == "__main__":
    main()
