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
                "/CityRarityMap.class"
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
        for program in ("Compare", "Routes"):
            subprocess.run([java, "-cp", root, program], check=True)


if __name__ == "__main__":
    main()
