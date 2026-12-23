<div align="center">

# PC Building Simulator 2 - 3D Model Loader

[![Version](https://img.shields.io/badge/version-0.1.0--beta.2-blue.svg)](https://github.com/PCBSPartCreator/PCBS2.ModelLoader/releases)
[![License](https://img.shields.io/badge/license-GPL--3.0-green.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/platform-Windows%20x64-lightgrey.svg)](#-requirements)
[![Game](https://img.shields.io/badge/game-PC%20Building%20Simulator%202-orange.svg)](https://www.pcbuildingsim.com/)
[![C++](https://img.shields.io/badge/C%2B%2B-17-00599C.svg?logo=cplusplus)](#-building-from-source)

**Shows your own 3D models in PC Building Simulator 2.**

[PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL) can add new parts to the game, but they still look like parts the game already has.
PCBS2.ModelLoader is an addon for it that replaces that look with your own model, in the shop, in the inventory and inside the PC.

[✨ Features](#-features) • [🔧 Requirements](#-requirements) • [📦 Installation](#-installation) • [🎨 Make Your Own Card](#-make-your-own-card) • [🔬 How It Works](#-how-it-works) • [🌟 Part Types](#-part-types) • [🐛 Troubleshooting](#-troubleshooting) • [🛠 Building from Source](#-building-from-source) • [© Credits](#-credits)

</div>

## ✨ Features

✅ **Your Own Graphics Cards**:  
Model a card in Blender, export it as FBX and describe it in a short text file - no programming required

✅ **Moving Fans and LEDs**:  
Fans spin, and LEDs follow the lighting you choose in the game

✅ **Matching Cables**:  
Power and display cables plug in where your model has its sockets

✅ **Clear Materials**:  
See-through parts such as acrylic covers

✅ **SLI Groups**:  
Different cards can be allowed to run together

✅ **PCBS1 Parts**:  
Displays the parts that the PCBS1.Parts installer converts from your own copy of PC Building Simulator 1

✅ **Safe Fallback**:  
If a model cannot be loaded, the part keeps the look of a part from the game, and the log says why


## 🔧 Requirements

- **Game**: [PC Building Simulator 2](https://store.epicgames.com/p/pc-building-simulator-2), tested with v1.18.01
- **Part loader**: [PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL) 1.0.6 or newer
- **OS**: Windows x64


## 📦 Installation

> **Note**: The PCBS1.Parts installer already includes PCBS2.ModelLoader. If you use it, you don't need to install anything here.

### Step 1: Install PCBS2.XPL

Follow the [PCBS2.XPL instructions](https://github.com/PCBSPartCreator/PCBS2.XPL#-installation) and start the game once to check that it works.

### Step 2: Install PCBS2.ModelLoader

1. Close the game and back up your saves.
2. Download `PCBS2.ModelLoader` from the [releases page](https://github.com/PCBSPartCreator/PCBS2.ModelLoader/releases).
3. Copy the `addons` folder from the ZIP into your PC Building Simulator 2 folder.

### Step 3: Add Parts

PCBS2.ModelLoader does not add any parts by itself. Copy the folders of the parts you want into `mods/`:

```
PCBuildingSimulator2/
├─ PCBS2.exe
├─ version.dll                  PCBS2.XPL
├─ addons/
│  └─ PCBS2.ModelLoader/        this addon
└─ mods/
   └─ MY_CARD/                  a part with its own model
```

### Verification

Check `addons/PCBS2.ModelLoader/PCBS2.ModelLoader.log` for these lines. The numbers depend on your parts:

```
--- PCBS2.ModelLoader 0.1.0-beta.2 ---
[Compatibility] Required model signatures and fields matched
[+] Ready: 1 part IDs, 1 asset groups
```


## 🎨 Make Your Own Card

Download the examples ZIP from the [releases page](https://github.com/PCBSPartCreator/PCBS2.ModelLoader/releases). It contains `MY_CARD`, a finished card, and `graphics-card-template.blend`, its Blender file.

```
MY_CARD/
├─ MY_CARD.xml                  name, price and performance
├─ models/
│  ├─ MY_CARD.fbx               the 3D model
│  └─ model.ini                 sockets, LED colour, fan speed
└─ textures/
   └─ icon.png                  the shop picture
```

1. Copy `MY_CARD` and give it your own ID.
2. Change the model in Blender and export it as FBX.
3. Adjust `model.ini` and the XML, then start the game.

📖 **[Read the full guide](docs/graphics-cards.md)** for every step, the names to use in Blender and all entries of `model.ini`.


## 🔬 How It Works

1. PCBS2.XPL adds the part from its XML file. The XML also names a **base part** from the game in the column `Asset Path`.
2. When the game builds that part, PCBS2.ModelLoader finds your model by the part's ID.
3. It hides the look of the base part and shows your model instead, with its fans, LEDs and sockets.

The base part still controls how the part behaves. Your model should therefore match it in size and in the number and type of sockets. No game files are changed.


## 🌟 Part Types

| Part type | Your own FBX model | Converted from PCBS1 |
| --- | --- | --- |
| Graphics cards | ✅ | ✅ |
| Processors, memory, case fans, power supplies | Not tested yet | ✅ |
| Other part types | Not tested yet | - |


## 🐛 Troubleshooting

### A Part Is Missing

- Check in `PCBS2.XPL.log` that PCBS2.XPL starts and finds the part's XML file
- In Free Build, set `SyncInventory=1` in `PCBS2.ModelLoader.ini` to put missing parts into the inventory

### A Part Looks Like One from the Game

- The ID in the XML and in `model.ini` must be the same
- Look for the part in `PCBS2.ModelLoader.log`. Mistakes are named with their line, for example `model.ini, line 11: unknown entry Modell`

### The Addon Doesn't Start

- Keep only one copy of `PCBS2.ModelLoader.dll` anywhere under `addons/`
- After a game update, check the [releases page](https://github.com/PCBSPartCreator/PCBS2.ModelLoader/releases) for a newer version

### Reporting a Problem

Set `VerboseLog=1` in `PCBS2.ModelLoader.ini`, repeat the problem once and open an [issue](https://github.com/PCBSPartCreator/PCBS2.ModelLoader/issues) with the log attached.

⚙️ All options are explained in **[Settings](docs/settings.md)**.


## 🛠 Building from Source

You need Visual Studio with the C++ x64 tools and the Windows SDK.

```
git clone https://github.com/PCBSPartCreator/PCBS2.ModelLoader.git
cd PCBS2.ModelLoader
build.bat
```

The result is `build\PCBS2.ModelLoader.dll`.


## © Credits

- **[PCBS2.XPL](https://github.com/PCBSPartCreator/PCBS2.XPL)** by anonymus637 - loads this addon and the part files
- **[ufbx](https://github.com/ufbx/ufbx)** - reads the FBX files [(MIT or public domain)](src/ufbx/LICENSE)

Licensed under the [GNU General Public License v3.0](LICENSE). Copyright (C) 2026 anonymus637.

This is an unofficial fan project. It is not affiliated with or endorsed by the developers or publisher of PC Building Simulator 2 or by any hardware manufacturer. No game files are included.

---

<div align="center">

**Made with ❤️ by anonymus637**  
<sub>Parts of this project and its documentation were created with the help of AI.</sub>

</div>
