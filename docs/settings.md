# ⚙️ Settings

The settings are in `PCBS2.ModelLoader.ini`, next to the DLL:

```
addons/PCBS2.ModelLoader/PCBS2.ModelLoader.ini
```

Most people never need to change anything here. Restart the game after a change.

**On this page:** [Common Settings](#common-settings) • [Case Fans](#case-fans) • [Power Supplies](#power-supplies) • [Log Details](#log-details) • [Power Supply Sockets](#power-supply-sockets)


## Common Settings

| Setting | Default | What it does |
| :--- | :---: | :--- |
| `EnableModelLoader` | `1` | `0` turns PCBS2.ModelLoader off |
| `SyncInventory` | `0` | `1` puts missing mod parts into the Free Build inventory |
| `VerboseLog` | `0` | `1` writes more details to the log, for problem reports |
| `LocalRefresh` | `1` | `0` uses the older refresh every two seconds |


## Case Fans

These settings only affect case fans converted from PC Building Simulator 1.

| Setting | Default | What it does |
| :--- | :---: | :--- |
| `Mode` | `Native` | `Native` lets the game control spin and blur. `Clean` and `Soft` are older modes |
| `BladeShadingPercent` | `35` | Shading of white fan blades, `0` to `60` |
| `MatchLighting` | `1` | Takes the lighting from the game's own fan |
| `MaterialProfiles` | `1` | Picks a fitting material from the game's own fan |
| `MaterialParameters` | `1` | Uses the gloss and metal values of the original fan |
| `MatteTest` | `1` | Matte surface for a single ARCTIC fan |
| `RepairRotorNormals` | `0` | `1` corrects the shading of older conversions |


## Power Supplies

| Setting | Default | What it does |
| :--- | :---: | :--- |
| `SocketInset` | `20` | How deep plugs sit in automatically detected sockets, `5` to `35` |
| `LimitExtraSockets` | `1` | Hides sockets that your model does not have |


## Log Details

Only needed when you look for a problem with fans.

| Setting | Default | What it does |
| :--- | :---: | :--- |
| `FanDiagnostics` | `0` | `1` logs fan materials and lighting |
| `AllFanReferences` | `0` | `1` also logs the game's own fans. Needs `FanDiagnostics=1` |


## Power Supply Sockets

PCBS2.ModelLoader already knows the sockets of 59 power supplies from PC Building Simulator 1. For all others it finds them in the model by itself.

If a plug sits in the wrong place, you can set the sockets yourself:

1. Create a file named `PsuSockets.ini` next to the DLL.
2. Add a section with the ID of the power supply.
3. Add one line for each socket: **kind**, **x**, **y** and **rotation** in degrees.

```ini
[PSU_ALEX_1000W]
; kind  x      y     rotation
24pin   -0.12  0.03  0
cpu      0.05  0.03  0
pcie     0.10  0.03  0
```

> **Note**: Your file is added to the built-in list and only replaces the power supplies it names. List **all** sockets of a power supply, the missing ones are not filled in. You can copy a section from the [built-in list](../src/PsuSockets.ini) and change it.

### Kinds of Sockets

| Kind | Socket |
| :--- | :--- |
| `24pin` | Mainboard, in one piece |
| `18pin` and `10pin` | Mainboard, split into two halves |
| `cpu` | 8-pin for the processor |
| `pcie` | 8-pin for graphics cards |
| `drive5` | Drives, flat 5-pin |
| `drive6` | Drives, 6-pin |
| `fixed` | Opening for fixed cables |

### Choosing the Base Part

The base part in the XML column `Asset Path` must fit your power supply:

- Semi-modular power supplies need a semi-modular base part
- `drive5` sockets need a base part with flat drive sockets
