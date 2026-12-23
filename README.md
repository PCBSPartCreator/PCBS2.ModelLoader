# PCBS2.ModelLoader

An add-on for **PC Building Simulator 2** that puts your own 3D models into the game. Export a graphics card from Blender as FBX, describe it in a short `model.ini`, and the loader shows it in the shop, the inventory and the PC. Fans spin, LEDs follow the lighting app and cables plug in where your model has its sockets.

Unofficial fan project. Not affiliated with or endorsed by the developers or publisher of PC Building Simulator 2 or by any hardware manufacturer. No game files are included.

## Requirements

- PC Building Simulator 2 on Windows x64
- [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL) 1.0.6 or newer, which loads add-ons and part XML files

## Install

1. Install PCBS2.XPL and start the game once to see that it works.
2. Download the ZIP from the releases page and copy its `addons` folder into the game folder.
3. Copy card folders into `mods`.

Keep only one copy of the DLL anywhere under `addons`. The log is `addons\PCBS2.ModelLoader\PCBS2.ModelLoader.log`.

## Make your own card

The examples ZIP on the releases page contains `MY_CARD`, a complete card, and `graphics-card-template.blend`, its Blender file.

1. Copy `MY_CARD` to `mods` and rename the folder and the XML to your own ID, for example `GPU_ALEX_RTX5080`. Use letters, digits, `_` and `-` only.
2. Enter this ID in the XML (`ID`) and in `models/model.ini` (`ID`). Set name, price and performance in the XML. The example's figures are those of an RTX 5090.
3. Replace shroud, fans and backplate in the Blender file. `Bracket` and `PCB` already fit the slot: line your model up with them and leave both where they are.
4. Export as FBX with the default settings into `models` and enter the file name in `model.ini` (`Model`).
5. Replace `textures/icon.png` (512 x 512) and start the game.

Do not change the ID later, saves remember the card by it.

The game still builds the part named in the XML column `Asset Path` and the loader changes its looks. Number and type of the power sockets must therefore match that base card. The example uses one with a single 16-pin socket.

### Names in Blender

| Name | Effect |
| --- | --- |
| Object `Fan_...` | Spins around the y axis through its origin |
| Material `LED_...` | Lights up in the colour chosen in the game |
| Material with an alpha below 0.95 | See-through, one alpha value per material. Not for `LED_...`, and an alpha picture is not read. Looks clearer in the game than in Blender |
| Empty `Socket_16pin`, `Socket_8pin`, `Socket_HDMI` ... | Places a socket. The z arrow of a power socket points where the cable leaves |
| Empty `Cable_1`, `Cable_2` ... | Points the power cable runs through, counted from the socket |
| Object `Guide_...` | Left out in the game |

Real size in metres, z up, fans towards -y, bracket at -x. Base colour, normal map and roughness may be PNG or JPG pictures, embedded in the FBX or placed in `textures`. Metallic is one value per material. Animations are ignored.

### model.ini

Every entry is explained in the example file. Upper and lower case are the same. Without an entry:

| Entry | Default |
| --- | --- |
| `ID` | Name of the folder around `models` |
| `Model` | The only FBX in the folder |
| `LedColor` | Emission colour of the brightest `LED_` material |
| `FanSpeed` | 1, as fast as the base card. 0.1 to 3 |
| `PowerAdapter` | `yes`. For `no`, set `Power Splitter` to `NONE` in the XML too |
| `SliGroup` | A card pairs only with a second one of itself. Cards with the same group name can run together; the game still asks for the same `Chipset` and `VRAM (GB)` and `Double GPU supported` = Yes |
| `Move` | 0, 0, 0 (millimetres) |
| `[Socket ...]` | Sockets of the FBX, or else of the base card |
| `Direction` | `top`. Also `bottom`, `fans`, `backplate`, `bracket`, `end` |
| `Cable1`, `Cable2` ... | The game lays the cable |

A mistake is named in the log with its line, for example `model.ini, line 11: unknown entry Modell`.

`manifest.json` is still read when there is no `model.ini`, with the same settings as JSON or with the `.pmsh` meshes written by the PCBS1.Parts extractor. IDs starting with `PCBS1_` get an orange mark in the shop; `"pcbs1Mark": false` switches it off.

## Settings

`PCBS2.ModelLoader.ini` lies beside the DLL. Restart the game after a change.

| Section and key | Shipped | Effect |
| --- | --- | --- |
| Addon / EnableModelLoader | 1 | 0 switches the loader off |
| Addon / LocalRefresh | 1 | 0 uses the old scan every two seconds |
| FreeBuild / SyncInventory | 0 | 1 puts missing mod parts into the Free Build inventory |
| Fans / Mode | Native | `Clean` and `Soft` are older modes for case fans |
| Fans / MatchLighting, MaterialProfiles, MaterialParameters, MatteTest | 1 | Surface and lighting of PCBS1 case fans |
| Fans / BladeShadingPercent | 35 | Shading of white fan blades, 0 to 60 |
| Fans / RepairRotorNormals | 0 | Correction for older exports |
| PSU / SocketInset | 20 | Depth of plugs in sockets found in the geometry, 5 to 35 |
| PSU / LimitExtraSockets | 1 | Switches off sockets of the base part that the model does not have. 0 leaves them hanging in the air |
| Debug / VerboseLog, FanDiagnostics, AllFanReferences | 0 | More detail in the log |

### PCBS1 power supplies

The DLL contains the sockets of 59 power supplies extracted from PC Building Simulator 1, taken from `src/PsuSockets.ini`. To change one, put a `PsuSockets.ini` with its section beside the DLL. It replaces the supplies it lists, all others keep the built-in sockets. A section is the part ID, a line is one socket: kind, x, y in model units and the turn of the plug in degrees.

| Kind | Socket |
| --- | --- |
| `24pin` | Board, in one piece |
| `18pin`, `10pin` | Board, the two halves of a split socket |
| `cpu`, `pcie` | 8-pin. Cables prefer the sockets of their own kind |
| `drive5`, `drive6` | Drives, flat 5-pin or 6-pin |
| `fixed` | Opening the fixed cables come out of |

A supply listed there gets exactly these sockets. For all others the loader looks for them in the geometry. CPU, graphics and board cables of these supplies are laid in a smooth curve; the game's own supplies keep their cables.

The base part in the XML (`Asset Path`) has to match: semi-modular supplies need a semi-modular base, and `drive5` sockets a base with flat drive sockets.

## Build

Needs Visual Studio with the C++ x64 tools and the Windows SDK. `build.bat` writes `build\PCBS2.ModelLoader.dll`.

When reporting a problem, set `VerboseLog=1`, repeat it once and attach the log.

## Credits

- [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL), also by anonymus637, loads this add-on. `src/xpl_api.h` is its add-on interface.
- [ufbx](https://github.com/ufbx/ufbx) 0.25.0 reads the FBX files (MIT or public domain, see `src/ufbx/LICENSE`).

## License

Copyright (C) 2026 anonymus637

GNU General Public License, version 3, see [LICENSE](LICENSE). `src/ufbx` belongs to its authors and keeps its own license.
