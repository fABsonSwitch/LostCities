# Building and verification

Use Windows x64, Visual Studio C++ tools, clang-cl, xmake 3.1.3 and Python 3.11 or newer. Run commands from the repository root.

```powershell
python tools/menu.py
python tests/data.py
xmake f -P . -a x64 -m release -p windows --target_type=client -y
xmake -P . -y
python tools/package.py client
xmake f -P . -a x64 -m release -p windows --target_type=server -y
xmake -P . -y
python tools/package.py server
python tests/packages.py
```

Package each target before configuring the next one. Both use the same build directory. The packaging script selects the DLL, manifest, settings, catalog, behaviour pack, attribution and original icon by name. It checks those bytes inside the ZIP. The paired package check also confirms that both archives carry the same resources and distinct x64 DLLs. With `dumpbin` on the path, supply `--client-loader` and `--server-loader` pointing to the corresponding LeviLamina DLLs to compare the imports and exports.

The checked-in catalog is ready to build. To regenerate it from the corresponding Fabric file, run `python tools/import.py path/to/lostcities-fabric-26.4-26.4-13.0.1-fabric.jar`.

## Generator checks

The planner and template interpreter build independently with a C++20 compiler and nlohmann/json headers.

```sh
g++ -std=c++20 -O2 tests/check.cpp src/Generation.cpp -o check
./check
g++ -std=c++20 -O2 -pthread tests/workers.cpp src/Generation.cpp -o workers
./workers
g++ -std=c++20 -O2 tests/templates.cpp -o templates
./templates
```

The portable suite compares eight city centre and radius fixtures from the supplied Java build. It stamps all 207 parts and builds 735 sample chunks across 15 profiles twice. It checks spawn selection, rotation, powered rails, junctions, both approaches to a surface station, scattered building slope limits and oil platform boundaries. The data checks cover 37 building definitions, 14 multi-building layouts, 30 palettes, the two converted loot tables and 64 settings.

### Comparing with Fabric

The reference checks use a trusted local copy of the Fabric JAR and a JDK that can read Java 25 class files. The JAR is excluded from both the repository and the Windows packages.

```sh
python tests/reference.py path/to/lostcities-fabric-26.4-26.4-13.0.1-fabric.jar
```

The street, distribution and highway probes and the C++ test visit all coordinates from −96 through 96 on both axes with seeds 276, −79 and 1234567890. The probes fold the results into independent 64-bit checksums. These five comparisons matched over 111,747 coordinates. Two further probes use the original noise generators and railway planner.

| Comparison | Reference input |
| --- | --- |
| Street class | The supplied hierarchical planner with the default street settings |
| Large Cities density | The supplied rarity map with legacy random and floor test doubles |
| Building random sequence | The first bounded draw from the supplied QualityRandom for each lot |
| Large and small explosion origins | Java Random calls from DamageArea at city level zero, before city filtering |
| Intercity highway axes | The supplied intercity planner using an unmodified city potential and level zero |

The ruin probe compares cut heights and leaf depths over 221,952 block columns across the same three seeds. The railway probe compares track count, rail type and elevation over 74,498 chunk positions on seed 276. It uses flat land with no highways and either continuous cities or a 0.1% city-centre chance. Both checks matched. The railway fixture supplies the world queries while the JAR decides the route.

These checks isolate planning rules. The probes do not run the Java game, copy its terrain or compare rendered worlds. Default, Large Cities and the other profiles can still produce different final blocks in Bedrock.

## Release checks for 1.0.0

The Windows dedicated server ran the packaged server DLL with LeviLamina 26.60.14, seed 276, four chunks of simulation distance and a view distance of six. The existing-world fixture was created with LostCities removed. It contained a 16 × 16 × 16 test structure, a reference copy, a chest holding 51 diamonds and a custom spawn at 5, 69, 5.

| Host setting on restart | New city chunks | Original structure | Marker created |
| --- | ---: | --- | --- |
| Existing worlds off | 0 | 4,096 blocks matched | No |
| Existing worlds on | 734 | 4,096 blocks matched | No |
| Existing worlds off again | 0 | 4,096 blocks matched | No |
| Invalid marker with expansion on | 0 | 4,096 blocks matched | No, invalid file preserved |

Each run loaded a distant Overworld area and a Nether area. The placement commands refused to edit the old world. The original chest data and spawn remained intact. Minecraft still ticks the world and saves changes. During one expansion run, a grass block changed to dirt outside the structure. Repeating the expansion with random ticks and mob spawning disabled produced 736 decorated chunks while all 230 original terrain records and the test chest data matched byte for byte.

The host checks the marker once at world startup. Protected worlds skip the city planner. Active generation skips chunks loaded from disk and chunks already finalised. The expansion switch grants no editor placement, custom spawn or separate dimension registration. It applies to every unmarked world on the host until turned off.

### Dedicated server generation time

The mod measures elapsed time inside its decoration pass, including planning and block writes. The following samples cover chunks where it placed terrain. Each row is one run on the test machine. Time spent in Bedrock’s own generation, rendering, networking and other mods is outside the measurement.

| Scenario | Chunks | Mean | Longest |
| --- | ---: | ---: | ---: |
| Regular cities, packaged defaults | 101 | 0.805 ms | 3.782 ms |
| Dense district | 139 | 1.421 ms | 5.977 ms |
| Dense district after restart | 226 | 1.496 ms | 5.812 ms |
| Expansion into new chunks | 734 | 1.566 ms | 5.642 ms |

Each chunk caches the block type, rotation and placement rules for each distinct palette entry. The dense district contained the same 163 loot assignments, 448 spawners and 40,919 pane and bar checks before and after caching. Generation timings fluctuate with host load. These samples do not predict client frame rates or multiplayer tick times.

### Portable benchmarks

For 1.0.0, seven runs with the dedicated server closed yielded a median of 0.178 s for the two workers and 0.574 s for template placement. All worker results matched in opposite orders and the template checksum remained `27e69e5a6379a193`.

#### Historical results

The portable Windows benchmark used MSVC x64 with optimisation enabled. Each pair ran seven times, alternating which executable ran first. The dedicated server was also running profile checks on this machine.

| Median elapsed time | 0.3.0 | 0.4.0 |
| --- | ---: | ---: |
| 3,312 template placements, including allocation and checking | 1.240 s | 0.730 s |
| Two workers generating 960 chunks each in opposite orders | 0.604 s | 0.193 s |

The template test runs the 207 templates with 16 palette and air-handling combinations. Both versions produced checksum `27e69e5a6379a193`. The worker test compares forward and reverse generation within each version. Changes in the generated terrain and scratch storage affect the time, so the worker result cannot isolate the decoder speedup. Neither test measures client FPS, Bedrock block updates or live server tick times.

The generator reuses approximately 960 KiB of tile storage per active generation worker. The editor and nested generator calls use separate storage. Bed travel checks at most eight of its 625 candidate columns per traveller per tick.

## Dedicated server verification

The local harness runs Bedrock Dedicated Server 1.26.60.6 with LeviLamina 26.60.14 on Windows x64. Each profile gets its own world with seed 276, simulation distance 4, view distance 6 and an empty allow list. Network listeners are restricted to loopback. No player participates.

For the profile runs, keep the shipped settings except for the profile and `spawnCity=true`. This forces a district near the test area. It does not measure the frequency of natural cities. After startup run the following on the console, waiting for terrain generation between the first and second lines.

```text
tickingarea add circle 8 72 8 3 citycheck
lostcities stats
lostcities debug
lostcities locate
tickingarea remove citycheck
stop
```

Require a clean shutdown, positive chunk count and zero missing block actors. The Safe profile should have zero loot assignments and spawners. The shutdown counters include terrain generated outside the requested area.

A separate world with the shipped defaults and the same seed located a planned city at X −104, Z −40. Loading that area and running `execute positioned -104 72 -40 run lostcities debug` classified chunk (-7, -3) as a city. The development run processed 197 chunks, assigned 38 loot tables and configured 133 spawners.

### World protection, windows and loot in 0.4.2

The 26.60 dedicated server ran with a disposable older world and a new world on seed 276. The older world had no marker. Loading distant terrain with city generation enabled produced zero LostCities chunks, loot assignments or spawners. The new world received a marker, generated 139 city chunks in the first run and continued generating after restart. A diamond block placed at 24, 72, 24 survived the restart.

A vanilla glass pane test with all 16 neighbour combinations established the four connection bits. The generator selects the actual Bedrock block permutation after the surrounding walls are in place. The first run checked 40,959 panes and bars, including isolated pieces, with zero mismatched states. A six-layer building export contained 161 panes and bars with identical states before and after reopening. Connections across a chunk edge depend on the neighbouring chunk being available at placement time.

With the previous 20% / 20% settings migrated to zero, all 124 sampled saved chests above Y 45 had deferred loot tables. This checks assignment and persistence. Actual item rolls, TACZ drops and client rendering still need in-game verification.

### Spawner checks in 0.4.1

The portable tests cover every combination of five mob toggles with the automatic override and the companion present or absent. They also exercise the master switch, Safe profile and legacy defaults.

The dedicated server used seed 276 with the dense district settings, no separate dimensions, and an editor building above the district. A control world with no permitted mob types had zero LostCities spawners. Seven underground vanilla spawners were present at the same positions in each world. Comparing saved block entities against this control yielded 316 additional spawners in the sampled area.

| Host setup | Additional saved spawners |
| --- | --- |
| No companion, witch toggle on | 109 zombies, 115 skeletons, 92 spiders, no witches |
| No companion, skeletons selected | 316 skeletons |
| Undead Apocalypse 1.0.3, automatic | 316 zombies |
| Undead Apocalypse 1.0.3, manual spider selection | 316 spiders |

A separate upgrade test retained an edited build chance and an unknown configuration field. The missing controls were added to the saved file. The server checks inspect block entity IDs. They do not simulate a player activating the cage or exercise the ModMenuBE screen.

### Three-dimension fixture

Use a new world with the following overrides and MoreDimensions 0.16.0. These deliberately dense settings exercise chest and spawner setup.

```json
{
  "spawnCity": true, "spawnMode": "building", "dimension": true, "nether": true,
  "building": 100, "craters": 0, "miniCraters": 0, "parks": 0,
  "emptyBuilding": 0, "emptyChest": 0, "complexes": 0, "ruins": 0
}
```

Load the Overworld area above and add the three rail test areas below. Wait for the chunks before running the block and loot checks.

```text
lostcities audit
tickingarea add circle 232 72 152 2 railverify
execute in nether run tickingarea add circle 232 50 152 2 ncheck
execute in lostcities:lostcity run tickingarea add circle 232 72 152 2 special
execute in nether run testforblock 232 31 149 rail
execute in lostcities:lostcity run testforblock 232 54 149 rail
testforblock 232 54 149 rail
testforblock 225 54 151 golden_rail
testforblock 232 54 159 rail
loot spawn 20 90 20 loot "chests/fabs_lostcities/city"
loot spawn 20 90 20 loot "chests/fabs_lostcities/rail_dungeon"
setblock 24 72 24 diamond_block
execute in nether run tickingarea remove ncheck
execute in lostcities:lostcity run tickingarea remove special
tickingarea remove railverify
tickingarea remove citycheck
stop
```

The fresh run selected a spawn at (-8, 72, -8). It processed 431 chunks, assigned 335 deferred loot tables and configured 1,030 spawners with no missing actors. Both loot commands produced items. On restart, load the Overworld area again and run `testforblock 24 72 24 diamond_block`. The marker, exported block and both rail anchors survived the restart. Spawn selection was skipped.

## Editor

Operators can inspect `listparts` and `palette` under `/lostcities`. Placement starts at the northwest corner of the current chunk at the command origin’s Y coordinate. Use an empty volume in a disposable world. A preflight check rejects occupied destinations.

- `exportpart <id>` saves six layers of 16 × 16 blocks under `config/editor`. IDs allow lowercase ASCII letters, digits and underscores. Existing exports are protected.
- `update` validates the exported parts and loads them into the running catalog. Repeat after a restart.
- `createpart <id>` places a part. `createbuilding <id>` assembles a building. `editpart <id>` also records a location and `resumeedit` reports that location.
- `locatepart <id>` predicts a nearby template in loaded chunks using a flat height estimate. `saveprofile` copies the current settings to the editor folder.

The native run placed a six-layer export, verified a block within it and placed `building1`. Repeating the placements over occupied blocks returned the expected refusal.

## Compatibility boundaries

- Bedrock terrain, biome classification and height samples can change city boundaries, district heights and the final appearance of roads. Nonzero station elevations, terrain at the edges of neighbouring lots, door placement, debris, scattered structure terrain checks, sphere interiors and individual block damage rolls can still differ. Generators sample the current chunk to avoid forcing neighbouring terrain to load. The sphere grid shifts by eight chunks when the explicit origin city option is enabled. A template passing the interpreter test does not guarantee natural placement in every profile.
- The live registry resolved all 161 entries including six door states in four rotations. That checks availability after translation. It does not confirm visual equivalence, block updates or interaction. For example, the potted cactus uses a Bedrock flower pot. Unsupported registry entries can fall back to stone. The editor stores Bedrock block IDs and data values. It cannot round-trip arbitrary Java block entities, data packs or Fabric API integrations.
- The client and server builds export both the mod entry point and the LeviLamina memory operator marker. All 43 imported LeviLamina symbols resolved on each target. These checks cannot establish client stability.
- ModMenuBE interaction, actual player arrival, bed travel, spawner behaviour with players nearby, TACZ drops, multiplayer exploration and long-running performance remain unverified. The dedicated server checks do not measure client frame times or show visual terrain seams.
