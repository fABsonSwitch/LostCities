<p align="center">
  <img src="icon.png" width="192" height="192" alt="The Lost Cities by McJty">
</p>

<h1 align="center">fABs Lost Cities</h1>
<p align="center">Procedural cities, railways and ruins for Minecraft Bedrock on Windows</p>
<p align="center">
  <a href="https://github.com/fABsonSwitch/LostCities/releases/latest"><img src="https://img.shields.io/github/v/release/fABsonSwitch/LostCities?label=download" alt="Latest release"></a>
  <a href="https://github.com/fABsonSwitch/LostCities/actions/workflows/generator.yml"><img alt="Generator checks" src="https://github.com/fABsonSwitch/LostCities/actions/workflows/generator.yml/badge.svg"></a>
  <img alt="LeviLamina 26.60.14" src="https://img.shields.io/badge/LeviLamina-26.60.14-38556a">
  <img alt="Windows x64" src="https://img.shields.io/badge/Windows-x64-44765c">
</p>

Follow a highway into an abandoned district, search the upper floors for supplies, then take the stairs down to the rail network. **fABs Lost Cities** brings McJty’s original building plans to Bedrock with 15 generation profiles, from scattered towns to a flooded skyline.

## Download v1.0.0

| Where you play | Windows x64 | Install location |
| --- | --- | --- |
| Single-player or a locally hosted world | [Client ZIP](https://github.com/fABsonSwitch/LostCities/releases/download/v1.0.0/fABs-LostCities-Client-x64-Windows.zip) | Your LeviLauncher instance |
| Dedicated server | [Server ZIP](https://github.com/fABsonSwitch/LostCities/releases/download/v1.0.0/fABs-LostCities-Server-x64-Windows.zip) | Your Bedrock server |

1. Close the game or server. Use **LeviLamina 26.60.14** on Windows x64.
2. Extract the matching ZIP into the host’s `mods` folder. Check that `mods/LostCities/LostCities.dll` exists. Keep your existing `config` folder when updating.
3. Start the host and create a world. **Regular cities** is the default. Run `/lostcities stats` with operator permissions to check the generation mode.

## Existing worlds

**Existing saves are protected by default.** The host uses `fabs-lostcities.world` to recognise worlds created with city generation enabled. Keep this file with your backups. An invalid marker disables generation as a precaution.

To explore cities beyond an existing map, back up the save and open **ModMenuBE → LostCities → World generation → Generate cities in new chunks on pre-existing worlds**. Restart the host. Dedicated servers use `"existingWorlds": true` in `mods/LostCities/config/config.json`.

| Status in `/lostcities stats` | What happens |
| --- | --- |
| `protected, generation off` | Existing terrain and unexplored areas receive no Lost Cities generation. |
| `existing world, new chunks only` | Only newly generated chunks are eligible. Spawn changes, editor placement and separate dimension registration stay disabled. |
| `city generation active` | A recognised city world continues generating cities as you explore. |

The switch applies to **all unmarked saves on the host**. Turn it off and restart before opening another save you want to keep untouched. Switching it off stops future expansion and preserves cities already generated. Roads and terrain may meet abruptly at the edge of the old map. This update does not repair terrain or restock chests from older builds.

## World generation

Choose **ModMenuBE → LostCities → World generation → Generation type** before creating a world. Restart Minecraft after changing the settings. The host controls generation in multiplayer. A dedicated server reads `mods/LostCities/config/config.json` on startup.

| Profile | Landscape |
| --- | --- |
| **Regular cities** · default | City districts mixed with wilderness |
| Large cities | Broad, connected districts with lower buildings at the outskirts |
| Rare cities · Only cities | Sparse settlements or continuous urban development |
| Tall buildings · No damage | Taller skylines or intact structures |
| Safe · Ancient | Lit buildings without spawners or chest loot, or heavily overgrown ruins |
| Wasteland · Atlantis | Sandstone surface or flooded districts |
| Floating islands · Cavern | Experimental terrain carving |
| Space · Biosphere · Cavern spheres | Experimental glass enclosures |

Settings are shared across eligible worlds in the same installation. They apply as new terrain generates. Changing profiles mid-world can leave visible borders. The experimental terrain profiles can remove extensive areas of terrain.

## City settings

| Setting | Regular cities |
| --- | ---: |
| City centre chance per chunk | 1% |
| City radius bounds | 50–128 blocks |
| Base street elevation | Y 71 |
| Building chance on ordinary lots | 30% |
| Maximum basement levels | 3 |
| Ruin chance | 5% |
| Large / small explosion chances | 0.2% / 3% |

The [settings file](defaults.json) lists every default. **City at world origin** forces a centre at chunk 0, 0. **New world spawn** separately requests a street, a building or the wilderness. The search checks for a solid floor and two clear blocks. It keeps the original spawn if the requested terrain is unavailable. Existing saves keep their spawn.

## Railways and districts

The street grid has primary routes, secondary streets and short side roads. The intercity planner connects regional hubs and routes highways around railway corridors. Higher districts rise in six-block steps. The host can adjust the street spacing, road density, rail spacing and surface stations in ModMenuBE.

City blocks can contain houses, high-rises, shopping centres, libraries and parks. Elevated highways cross the street grid. Railway lines use the original junction, platform and slope templates. Stations can extend their platforms in either direction. Underground stations have stairs to street level. In Rare cities, rail lines can terminate when the next district has no connection. Bridges, rail dungeons, roadside buildings and scattered wilderness structures use separate placement rules.

Buildings can share passages on matching floors. A building facing a street can have a double door. Ruins use continuous height and foliage patterns, and overlapping blasts combine their damage before a block is removed.

## Optional dimensions

Nether cities and the separate city dimension are both off by default. Nether generation adapts building heights to the lower ceiling. The separate dimension needs [MoreDimensions](https://github.com/LiteLDev/MoreDimensions) 0.16.0 on the host. Keep the same dimension setup when reopening a world.

The experimental crossing uses a bed over two diamond blocks. Place a skull or head at either end and two along each side, leaving the corners free. The foundation block is configurable. The server checks for a safe landing before moving a player. Player travel still needs in-game verification.

## Operator tools

Use `/lostcities help` for the complete command list. `/lostcities audit` checks block mappings against the running game. `/lostcities locate` finds a planned city centre. `/lostcities map` shows the nearby layout and `/lostcities stats` reports activity since startup. The [editor notes](DEVELOPMENT.md#editor) cover template export and placement.

## Spawners

Open **ModMenuBE → LostCities → Spawners** on the host. Restart after saving. Use `/lostcities stats` to check the effective mob list.

- **Generate monster spawners** controls city generation and editor placements. The Safe profile always disables spawners.
- **Zombies only when Undead Apocalypse is loaded** is on by default. LostCities checks the host's LeviLamina registry at startup. This override applies to all LostCities dimensions.
- Turn off the override to choose zombies, skeletons, spiders, blazes and witches individually. Witches are off by default and require Undead Apocalypse. Without that mod, the other four choices are enabled by default.
- A disabled mob is replaced with a permitted mob. An empty selection skips the spawner block. Vanilla dungeons, existing spawners and other mods' structures keep their own settings.

The list controls which spawner blocks are generated. Undead Apocalypse can still block non-zombie mobs in the Overworld when its hostile filter is on.

## TACZ loot

The default profile assigns a loot table to every city chest. The two settings for empty buildings and empty chests now start at 0%. On the first launch, the old 20% / 20% pair resets to zero. Other combinations stay as configured. Safe mode still disables loot.

City chests use deferred Bedrock loot tables. The optional `tacz_loot_integration` companion can process them through its standard chest path when TACZ and vanilla chest loot are enabled. Set weapon and ammo probabilities in the companion. LostCities never rolls a second gun reward. Without the companion, the same chests use Bedrock loot. The included behaviour pack supplies the city and rail dungeon tables. Weapon drops with the client companion still need verification.

## Testing and support

See [Building and verification](DEVELOPMENT.md) for the toolchain, tests and current limitations. The [issue tracker](https://github.com/fABsonSwitch/LostCities/issues) is open for reproducible generation problems. Include the world seed, coordinates, profile and exact game build.

## Credits

Original [The Lost Cities](https://github.com/McJtyMods/LostCities) by McJty. This independent Bedrock implementation uses structure data from Fabric 26.4-13.0.1. See [upstream attribution and licence](THIRD_PARTY.md).
