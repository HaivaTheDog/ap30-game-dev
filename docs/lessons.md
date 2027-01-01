# What we learned about the AP30

Found while making Frost Hollow, Burrow and Forest Bringer. Each of these cost real time, so look here first. How to make a cart at all is in the firmware project, `docs/carts.md`.

## Limits

| | |
|---|---|
| Screen | 296 × 240, rounded corners: keep the top bar's ends clear |
| Code and constants | 32,768 bytes |
| Variables | 75,140 bytes |
| A save | 120 bytes |
| Time | 1 tick = 10 ms |

The limits for code and variables are for one program. A cart can hold up to 32, and each has all of that room: a harbor and a dive, say. They share the save and the pictures, and hand up to 64 bytes along. Put `parts` in `cart.json` and call `AP30->part()`; the firmware's `docs/carts.md` explains it. It needs firmware from 2027-01-01 with version 3 of the functions. Tried on a real AP30 with Otter Deep.

Pictures and levels don't count as code: they stay in the cart's file and are read when needed.

## On the real player

- **Measure every text.** A centred text wider than its box goes on in a second line. Below row 239 that spoils the whole picture: it lands at the top of the screen. This was Forest Bringer's flicker. Use `kit/kit_text.h`.
- **Font 2, the usual one, is the 16-pixel one**; font 1 is the small one. Older copies of `cart.h` say it the wrong way round.
- **Give everything read from the card a sum.** Cards store files in pieces, and firmware before 2027-01-01 could then read the wrong part. Frost Hollow crashed on a damaged picture; Forest Bringer's animals stood still. Use `kit/kit_load.h`.
- **Read only into static variables.** The player refuses any other place; the Cart Player doesn't mind.
- **The screen needs no pauses.** Kit Test sent the two parts with pauses of 0 to 20 ticks, and all were fine.
- **Only one button counts at a time.** No diagonals, and no A while an arrow is held. Let things curve towards the arrow instead.
- **Free movement through a large scrolling world works.** Otter Deep draws the whole screen for every picture. The emulator's estimate is 23 to 35 pictures a second.
- **Saves belong to the cart's name.** Rename the game and its old saves are not found.
- **The song may only change the picture**, never the rules or the speed.

## Finding a fault

1. Does it happen in the Cart Player, too? If not, list what the Cart Player and the emulator leave out. The fault is probably there. Ours left out text, files in pieces and the screen's driver.
2. Put a small test page on the player (see `carts/kittest`) and ask for a photo. One photo of Kit Test ruled out a wrong theory that had cost several versions.
3. Before looking for a cause, be sure which version is on the card: compare the files after plugging it in again.
4. Don't call it fixed until it ran on the player.

## Designing for it

- One-screen puzzles where nothing moves until you do suit the player well. Frost Hollow and Burrow are the size to aim for.
- Prove that every level can be solved, with the game's own rules, when it is built.
- Say what wins. Show what an enemy will do before it does it.
