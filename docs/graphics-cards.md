# Make a graphics card

You need Blender and the examples ZIP from the [releases page](https://github.com/PCBSPartCreator/PCBS2.ModelLoader/releases).

## How it works

The game still builds one of its own cards, the **base card**, and ModelLoader changes its looks. The base card is named in the XML column `Asset Path`. Your card needs the same number and type of power sockets. The example uses a base card with a single 16-pin socket.

## Step by step

1. **Copy the example.** Put `MY_CARD` into `mods`. Rename the folder and the XML to your own ID, for example `GPU_ALEX_RTX5080`. Use only letters, digits, `_` and `-`.
2. **Enter the ID** in the XML (`ID`) and in `models/model.ini` (`ID`). Do not change it later, saves remember the card by it.
3. **Describe the card.** Set name, price and performance in the XML. The example has the figures of an RTX 5090.
4. **Build the model.** Open `graphics-card-template.blend` and replace shroud, fans and backplate. `Bracket` and `PCB` already fit the slot, so leave both where they are and line your model up with them.
5. **Export it** as FBX with the default settings into `models`, and enter the file name in `model.ini` (`Model`).
6. **Replace the shop picture** `textures/icon.png` (512 x 512) and start the game.

## Names in Blender

ModelLoader recognises moving and glowing parts by their names.

| Name | Effect |
| --- | --- |
| Object `Fan_...` | Spins around the y axis through its origin |
| Material `LED_...` | Lights up in the colour chosen in the game |
| Empty `Socket_16pin`, `Socket_8pin`, `Socket_HDMI` ... | Places a socket. The z arrow of a power socket points where the cable leaves |
| Empty `Cable_1`, `Cable_2` ... | Points the power cable runs through, counted from the socket |
| Object `Guide_...` | Left out in the game |

## Model and materials

- Real size in metres, z up, fans towards -y, bracket at -x.
- Base colour, normal map and roughness may be PNG or JPG pictures, embedded in the FBX or placed in `textures`.
- Metallic is one value per material.
- A material with an alpha below 0.95 is see-through. This is one value per material, alpha pictures are not read, and it does not work for `LED_...`. It looks clearer in the game than in Blender.
- Animations are ignored.

## model.ini

The example file explains every entry. Upper and lower case are the same.

| Entry in `[Card]` | Meaning | Without it |
| --- | --- | --- |
| `ID` | Same ID as in the XML | Name of the card's folder |
| `Model` | FBX file in this folder | The only FBX in the folder |
| `LedColor` | LED colour at the start, `#RRGGBB` | Colour of the brightest `LED_` material |
| `FanSpeed` | Speed compared to the base card, 0.1 to 3 | 1 |
| `PowerAdapter` | `yes` or `no`. For `no`, also set `Power Splitter` to `NONE` in the XML | `yes` |
| `SliGroup` | Cards with the same group name can run together | Only two of the same card |
| `Move` | Moves the whole card, in millimetres | 0, 0, 0 |

For SLI the game still asks for the same `Chipset` and `VRAM (GB)` and for `Double GPU supported` = Yes in the XML.

Sockets can be placed here instead of in Blender, one section each, for example `[Socket 8pin_1]`:

| Entry in `[Socket ...]` | Meaning | Without it |
| --- | --- | --- |
| `Position` | X, Y, Z in millimetres, as shown in Blender | |
| `Direction` | Where the cable leaves: `top`, `bottom`, `fans`, `backplate`, `bracket`, `end` | `top` |
| `Cable1`, `Cable2` ... | Points the cable runs through | The game lays the cable |

Without any socket sections, the sockets of the FBX are used, or else those of the base card.

The log names a mistake with its line, for example `model.ini, line 11: unknown entry Modell`.

## manifest.json

`manifest.json` is still read when there is no `model.ini`. It holds the same settings as JSON, or describes the `.pmsh` meshes written by the PCBS1.Parts installer. IDs starting with `PCBS1_` get an orange mark in the shop; `"pcbs1Mark": false` switches it off.
