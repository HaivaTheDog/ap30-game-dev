# AP30 game development

Everything shared between our games for the Hidizs AP30: the toolkit, a test cart for the real player, and [what we learned about the device](docs/lessons.md). Each game has a repository of its own.

| Game | Repository | What it is |
|---|---|---|
| Forest Bringer | [forest-bringer](https://github.com/HaivaTheDog/forest-bringer) | A squirrel grows a path through the treetops |
| Frost Hollow | [frost-hollow](https://github.com/HaivaTheDog/frost-hollow) | A bunny's ice mazes, with a fox and an owl |
| Burrow | [burrow](https://github.com/HaivaTheDog/burrow) | A mole digs for gems under falling rocks |
| Otter Deep | [otter-deep](https://github.com/HaivaTheDog/otter-deep) | A sea otter dives for treasure; the first game made of several parts |

The player's software and the tools that build a cart are in [ap30-custom-firmware](https://github.com/HaivaTheDog/ap30-custom-firmware). Otter Deep uses the toolkit. The other three are older and don't; new ones should.

# The toolkit

Small pieces of C that game carts (.GAM) for the AP30 share. A cart includes only what it uses, and the rest costs nothing. Rules, pictures and looks stay with each game.

| File | For | What it takes care of |
|---|---|---|
| `kit/kit_load.h` | `kit_load()`, `kit_get()` | Every read from the cart's file has a sum. A bad one is read again, up to four times, or refused. `kit_get()` keeps the newest pieces in a ring of `KIT_RING` bytes. |
| `kit/kit_text.h` | `kit_text()`, `kit_paragraph()`, `kit_number()` | Text measured with the player's own letters, which never leaves its box. The player breaks a centred text that is too wide; below row 239 the picture then lands at the top of the glass. |
| `kit/kit_save.h` | `kit_recall()`, `kit_keep()` | Saves with a number. Add fields at the end and older saves still count. |

Each file explains its use at the top. `carts/kittest` uses all three.

**Not in it yet:** sending parts of the screen (Kit Test on a real AP30: any pause between the two parts is fine, also none), sprites and movement, music, buttons and menus.

## Build and check

Needs the firmware project, built, at `~/ap30-saves` or in `AP30_SDK`. Its `.venv` has the Python packages.

    ~/ap30-saves/.venv/bin/python tools/kit.py build carts/kittest     # build/KITTEST.GAM
    ~/ap30-saves/.venv/bin/python tools/check.py                       # about 45 seconds

The checks use a card that lies, text in random boxes, the Cart Player's core, and the player's own code in an emulator with the file stored in pieces. None of them shows what the real screen does.

The letters' widths are read from the firmware you built, into `build/`. Don't publish that folder.

## Kit Test, on a real AP30

1. **Screen.** The green part at the bottom is sent apart from the rest, after a pause you choose with up and down (ticks of 10 ms; "one" sends both together). If green shows at the top, press A. Watch each pause for about 4 seconds, until it says ok.
2. **Loading.** Reads from all over the file. Leave it on for a minute, without music and with it. Wrong has to stay 0.
3. **Saves.** Press A, switch off and on, and compare.
4. **Text**, 5. **Buttons**, 6. **Results**: everything on one page, for a photo.

## A new game

Each game gets its own repository. Make a folder with `cart.json` and its sources, as `carts/kittest` has. `assets` or `assets_tool` in cart.json name the pictures and levels; `assets.h` then has them as `A_NAME`. Read only into static variables: the player refuses others.
