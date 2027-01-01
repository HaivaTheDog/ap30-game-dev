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

Pictures and levels don't count as code: they stay in the cart's file and are read when needed.

## On the real player

- **Measure every text.** A centred text wider than its box goes on in a second line. Below row 239 that spoils the whole picture: it lands at the top of the screen. This was Forest Bringer's flicker. Use `kit/kit_text.h`.
- **The two font sizes are named the wrong way round in `cart.h`.** Font 2, the usual one, is the 16-pixel one.
- **Give everything read from the card a sum.** Cards store files in pieces, and firmware before 2027-01-01 could then read the wrong part. Frost Hollow crashed on a damaged picture; Forest Bringer's animals stood still. Use `kit/kit_load.h`.
- **Read only into static variables.** The player refuses any other place; the Cart Player doesn't mind.
- **The screen needs no pauses.** Kit Test sent the two parts with pauses of 0 to 20 ticks, and all were fine.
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
