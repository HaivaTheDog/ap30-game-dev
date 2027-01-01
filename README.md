# AP30 game development

A starter kit for small games and apps on the Hidizs AP30 music player. You can write the C yourself, or have an AI assistant do it:

1. Give **[MAKE-A-GAME.md](MAKE-A-GAME.md)** to any AI assistant and tell it your idea. It describes the device, its limits and every function.
2. Choose **Use this template** above to get a copy of this project, and put the file the AI writes into `games/`. GitHub builds the game for you.
3. Download it, play it in your browser, and copy the `.GAM` file to the player.

The player needs the [custom firmware](https://github.com/HaivaTheDog/ap30-custom-firmware). This is an independent project, not affiliated with or endorsed by Hidizs.

`games/` has two small examples: **Firefly**, a game, and **Tea Timer**, an app.

## Building on your own computer

With Python 3.11 or newer, on Windows, macOS or Linux. Nothing else is needed, and no firmware.

    python3 -m venv .venv
    .venv/bin/pip install -r requirements.txt        # on Windows: .venv\Scripts\pip
    .venv/bin/python build.py

For each game in `games/`, `out/` then has the `.GAM` file, a page to play it in the browser, and pictures of its screen. `build.py` also plays every game for a while and tells you about crashes and texts that don't fit.

## What is where

| | |
|---|---|
| `MAKE-A-GAME.md` | The guide, for people and for their AI |
| `games/` | Your games, and the two examples |
| `kit/` | The toolkit: drawing, text, buttons, pictures and saves |
| `preview/` | The simulated player and the page to play in. Its letters are [Spleen](https://github.com/fcambus/spleen) by Frederic Cambus (BSD licence, `preview/LETTERS-LICENSE`), not the player's own |
| `sdk/` | What builds a cart, copied from the firmware project by `tools/sync_sdk.py` (MIT licence, `sdk/LICENSE`) |
| `docs/lessons.md` | What we learned about the device |
| `carts/` | Test carts for the real player |

## Demos made so far

Small demos that try out what the player can do. They are not finished games.

| Demo | What it tries |
|---|---|
| Forest Bringer | Turn-based puzzles with a squirrel, in four seasons |
| Frost Hollow | One-screen ice mazes with a bunny |
| Burrow | Digging puzzles with a mole |
| Otter Deep | Free movement in a scrolling sea, built from several programs in one file |

# The toolkit

Small pieces of C that carts (.GAM) share. A cart includes only what it uses, and the rest costs nothing. Rules, pictures and looks stay with each game.

| File | For | What it takes care of |
|---|---|---|
| `kit/kit_load.h` | `kit_load()`, `kit_get()` | Every read from the cart's file has a sum. A bad one is read again, up to four times, or refused. `kit_get()` keeps the newest pieces in a ring of `KIT_RING` bytes. |
| `kit/kit_text.h` | `kit_text()`, `kit_paragraph()`, `kit_number()` | Text measured with the player's own letters, which never leaves its box. The player breaks a centred text that is too wide; below row 239 the picture then lands at the top of the glass. |
| `kit/kit_save.h` | `kit_recall()`, `kit_keep()` | Saves with a number. Add fields at the end and older saves still count. |

Each file explains its use at the top. `carts/kittest` uses all three.

`kit/kit_draw.h`, `kit/kit_keys.h` draw shapes and pictures and read the buttons. MAKE-A-GAME.md explains them.

`kit/kit.h` brings all of them.

## For work on the toolkit itself

    python tools/check_build.py                                         # build.py and every promise in MAKE-A-GAME.md; 10 seconds
    python tools/sync_sdk.py --check                                    # sdk/ is the same as in the firmware project

The rest needs the firmware project, built, at `~/ap30-saves` or in `AP30_SDK`. Its `.venv` has the Python packages.

    ~/ap30-saves/.venv/bin/python tools/kit.py build carts/kittest     # build/KITTEST.GAM
    ~/ap30-saves/.venv/bin/python tools/check.py                       # about a minute

These checks use a card that lies, text in random boxes, the Cart Player's core, and the player's own code in an emulator with the file stored in pieces. None of them shows what the real screen does.

`tools/kit.py` reads the letters' widths from the firmware you built, into `build/`. Don't publish that folder. Games built with `build.py` measure the letters on the player instead.

## Kit Test, on a real AP30

1. **Screen.** The green part at the bottom is sent apart from the rest, after a pause you choose with up and down (ticks of 10 ms; "one" sends both together). If green shows at the top, press A. Watch each pause for about 4 seconds, until it says ok.
2. **Loading.** Reads from all over the file. Leave it on for a minute, without music and with it. Wrong has to stay 0.
3. **Saves.** Press A, switch off and on, and compare.
4. **Text**, 5. **Buttons**, 6. **Results**: everything on one page, for a photo.

## A new game

Each game gets its own repository. Make a folder with `cart.json` and its sources, as `carts/kittest` has. `assets` or `assets_tool` in cart.json name the pictures and levels; `assets.h` then has them as `A_NAME`. Read only into static variables: the player refuses others.

## Licence

[MIT](LICENSE). `sdk/` has its own MIT licence with its authors' names (`sdk/LICENSE`), and the preview's letters are BSD (`preview/LETTERS-LICENSE`). The games you make are yours.
