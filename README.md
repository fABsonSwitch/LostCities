<p align="center">
  <img src="icon.png" width="192" height="192" alt="The Lost Cities by McJty">
</p>

<h1 align="center">fABs LostCities</h1>
<p align="center">A native city generator for Minecraft Bedrock on Windows</p>
<p align="center">
  <a href="https://github.com/fABsonSwitch/LostCities/actions/workflows/generator.yml"><img alt="Generator checks" src="https://github.com/fABsonSwitch/LostCities/actions/workflows/generator.yml/badge.svg"></a>
  <img alt="LeviLamina 26.60.14" src="https://img.shields.io/badge/LeviLamina-26.60.14-38556a">
  <img alt="Windows x64" src="https://img.shields.io/badge/Windows-x64-44765c">
</p>

Explore city blocks built from McJty’s original floor plans. Streets divide the skyline into neighbourhoods, railways run beneath the pavement and blast damage can cut across several buildings.

**Development build · 0.1.0**
The Windows client and dedicated server builds compile. World generation and save compatibility still need in-game verification. Use a separate instance and a disposable world. No stable release is available.

## World generation

Choose **ModMenuBE → LostCities → World generation → Generation type** before creating a world. Restart Minecraft after changing the settings. The host controls generation in multiplayer. A dedicated server reads `mods/LostCities/config/config.json` on startup.

| Profile | Landscape |
| --- | --- |
| **Regular cities** · default | City districts mixed with wilderness |
| Rare cities · Only cities | Sparse settlements or continuous urban development |
| Tall buildings · No damage | Taller skylines or intact structures |
| Safe · Ancient | Lit buildings without spawners or chest loot, or heavily overgrown ruins |
| Wasteland · Atlantis | Sandstone surface or flooded districts |
| Floating islands · Cavern | Experimental terrain carving |
| Space · Biosphere · Cavern spheres | Experimental glass enclosures |

Settings are shared across worlds in the same installation. They apply as new terrain generates. Changing profiles mid-world can leave visible borders. The experimental terrain profiles can remove extensive areas of terrain.

## City settings

| Setting | Regular cities |
| --- | ---: |
| City centre chance per chunk | 1% |
| City radius bounds | 50–128 blocks |
| Street elevation | Y 71 |
| Building chance on ordinary lots | 30% |
| Maximum basement levels | 3 |
| Ruin chance | 5% |
| Large / small explosion chances | 0.2% / 3% |

The [settings file](defaults.json) lists every default. **City at world origin** forces a centre at chunk 0, 0. It does not relocate the player.

## TACZ loot

City chests use deferred Bedrock loot tables. The optional `tacz_loot_integration` companion can process them through its standard chest path when TACZ and vanilla chest loot are enabled. Set weapon and ammo probabilities in the companion. LostCities never rolls a second gun reward. Without the companion, the same chests use Bedrock loot.

## Development

See [Building and verification](DEVELOPMENT.md) for the toolchain, tests and current limitations. The [issue tracker](https://github.com/fABsonSwitch/LostCities/issues) is open for reproducible generation problems. Include the world seed, coordinates, profile and exact game build.

## Credits

Original [The Lost Cities](https://github.com/McJtyMods/LostCities) by McJty. This independent Bedrock implementation uses structure data from Fabric 26.4-13.0.1. See [upstream attribution and licence](THIRD_PARTY.md).
