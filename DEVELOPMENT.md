# Building and verification

Use Windows x64, Visual Studio C++ tools, clang-cl, xmake 3.1.3 and Python 3.11 or newer. Run commands from the repository root.

```powershell
python tools/menu.py
xmake f -P . -a x64 -m release -p windows --target_type=client -y
xmake -P . -y
python tools/package.py client
xmake f -P . -a x64 -m release -p windows --target_type=server -y
xmake -P . -y
python tools/package.py server
```

Package each target before configuring the next one. Both use the same build directory. The packaging script selects the DLL, manifest, settings, catalog, attribution and original icon by name. It checks those bytes inside the ZIP.

The checked-in catalog is ready to build. To regenerate it from the corresponding Fabric file, run `python tools/import.py path/to/lostcities-fabric-26.4-26.4-13.0.1-fabric.jar`.

## Generator checks

The planner and template interpreter build independently with a C++20 compiler and nlohmann/json headers.

```sh
g++ -std=c++20 -O2 tests/check.cpp src/Generation.cpp -o check
./check
```

The tests compare eight Java coordinate fixtures, exercise 207 parts and generate each of 686 chunks twice under controlled height inputs. These tests do not launch Minecraft.

## Scope of the port

- The normal Overworld multinoise decoration hook runs after the original decoration call. Each plan writes inside one chunk. The exact callback timing, lighting, scheduled block updates, structure collisions and save persistence require in-game checks.
- The city centre and radius streams follow the supplied Java implementation. Bedrock terrain, streets, bridge and highway routing, rail networks, damage, biome adjustments and floor selection have independent implementations. Larger layouts can be interrupted at city edges.
- Template conversion handles common Bedrock block names and a subset of states. Unsupported registry entries fall back to stone. The catalog includes parts that are not yet selected by the planner. Custom Java block entity data and loot pools are incomplete.
- The specialised landscapes reshape Overworld chunks. There is no separate dimension, bed teleporter, Nether generator, Java editor, custom spawn search or Fabric API.
- The ModMenuBE adapter uses the JSON configuration schema. Runtime dropdown behaviour, deferred chest rolls with and without TACZ, spawner initialization, concurrent exploration and multiplayer remain unverified.
- Startup logs identify the selected profile. Shutdown counters report generated chunks, assigned tables, configured spawners and missing block actors. A table assignment alone does not prove that a weapon appeared.
