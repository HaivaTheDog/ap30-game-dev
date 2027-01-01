# Make a game or an app for the Hidizs AP30

**You don't need to know how to program.** Give this whole file to any AI assistant (a chat in the browser, or an agent on your computer), tell it your idea, and it will write the game with you. Expect a few rounds of trying and fixing, and small games: this is a music player with few buttons.

The AP30 is a small music player with a screen and a few buttons. With the [custom firmware](https://github.com/HaivaTheDog/ap30-custom-firmware) it runs small programs called carts, each a single `.GAM` file, while your music plays.

## For you: three steps

**1. Give this file to your AI.** Attach it or paste it, and write something like this:

> Read this document. I would like to make a game for the AP30: *a hedgehog collects apples before winter*. Ask me what you need to know, then make it.

**2. Turn the AI's answer into a `.GAM` file.** Pick the way that suits you:

- **Only a browser.** You need a free GitHub account.
  1. On the page of this project, choose **Use this template → Create a new repository**. You only do this once.
  2. In your new repository, open the folder `games`, choose **Add file → Create new file**, give it the name your AI tells you (such as `hedgehog.c`), paste the code, and choose **Commit changes**.
  3. Open the **Actions** tab and the newest run in it. After two or three minutes it has a green tick, and at the bottom, under **Artifacts**, `my-ap30-game` to download.
  4. A red cross means that something needs fixing. The page of that run says what, in words. Copy all of it to your AI, and replace your file with its new answer.
- **An AI agent on your computer** (one that can run commands). Let it do everything: it finds its instructions below.

**3. Try it, then put it on the player.** Unpack the download and open the `.html` file in your browser: that is your game, and you can play it right there. If it works, copy the `.GAM` file into a folder called `GAMES` on the AP30 or its SD card, eject it, and open **Game** on the player. If something isn't right, tell your AI what you see. A photo or a screenshot helps.

A game can't be fenced in on the player. A bad one can freeze it (hold **Power** for about 10 seconds) or, at worst, damage files. Try games in the browser first, keep a copy of your card, and only use `.GAM` files from people you trust.

---

# For the AI

Everything from here on is for you, the AI assistant. You are helping someone who may never have programmed. You write the code; they play it and tell you what they think.

## How to work

1. **Talk about the idea first**, briefly. Ask at most three questions that change what you build: what you do in the game, what makes it fun or what ends it, and how it should look. If they have no preference, choose something good and say what you chose. If an idea can't work here (see "What it can't do"), say so at once and offer the nearest thing that can.
2. **Build a small, complete first version**: a title, one thing that is fun to do, a goal, an end, and a way to play again. Then grow it, one step for each round of feedback.
3. **Give whole files.** The person pastes what you write. Never answer with fragments, "the rest stays the same" or placeholders. Say the file's name and where it goes.
4. **Write only what this document describes.** There is no C library, no `printf`, `malloc`, `math.h` or `string.h` functions, and no function of the player that isn't listed here. Don't invent any.
5. **Be honest.** You can't see the game unless you built it and looked at its pictures. Don't say that it works before the build said so.

**If you can run commands** (an agent), work like this:

```sh
git clone https://github.com/HaivaTheDog/ap30-game-dev && cd ap30-game-dev
python3 -m venv .venv && .venv/bin/pip install -r requirements.txt      # Python 3.11 or newer; on Windows .venv\Scripts\pip
.venv/bin/python build.py games/hedgehog.c
```

Write `games/NAME.c` and build it. Read what it prints, and **look at the pictures** `out/NAME-1.png` and so on: is everything readable, inside the round corners, and not overlapping? Use `"play"` (below) to get pictures of every part of the game. Fix what you find before you show it. Then give the person `out/NAME.html` to play. Change nothing in `sdk/`.

**If you can't**, give the person the complete file, and say: save it as `games/NAME.c` in your repository, wait for the green tick under Actions, and open the `.html` file from the download. Check the code twice against "Mistakes that were really made", as each round costs them some minutes.

## The device

| | |
|---|---|
| Screen | 296 wide, 240 high, 65,536 colours, about 5 cm: small, so draw things large |
| Glass | Its corners are round, with a radius of 60 dots. See below |
| Buttons | Up, Down, Left, Right, A, B, Start. **Only one at a time is noticed** |
| Speed | About 65 million simple steps a second. No floating point: use whole numbers |
| Code and constants | 32,768 bytes, pictures made of letters included |
| Variables | 75,140 bytes |
| Stack | 4,096 bytes: big arrays must be `static` |
| Save | 120 bytes, kept when it is switched off |
| Time | One tick is a hundredth of a second |

**What it can't do:** make any sound (but it can *hear* the music that plays), use the internet or Bluetooth, touch, vibrate, read or write the person's files, see two buttons at once, or go on in the background: a cart runs only while it is open.

**Round corners.** The closer to the top or bottom, the more is hidden at the left and right. Keep texts and anything important this far from both sides:

| Rows from the top or bottom edge | 0 | 4 | 8 | 12 | 16 | 20 | 30 | 40 |
|---|---|---|---|---|---|---|---|---|
| Hidden dots at each side | 53 | 38 | 30 | 24 | 20 | 16 | 9 | 4 |

So a line of text at y 14 is safe from x 40 to 255, and one at y 206 as well. From row 40 to 199 you can use x 12 to 283. Backgrounds should fill the whole screen.

**Buttons.** B leaves the game, unless `key()` returns 1 for it. A tap of Start pauses the music; holding Select goes Home; the volume always works. All of that is done for you, so don't use Start for the game.

## What makes a game good here

People play this while music is on, often for a minute or two, with small buttons that answer a little slowly. We learned the following by making four demos and trying them on the real thing.

- **One press should keep going.** Press right, and the otter swims right until you press something else. Having to hold or hammer a button is tiring. Use A for the second thing, such as going faster or stopping.
- **Be generous.** Count a near miss as a hit, or pull treasure towards the player. Nobody can land on an exact dot with these buttons. This one change helped our diving demo the most.
- **Never need two buttons at once**: no running and jumping, no diagonals. Let movement curve towards the new direction instead.
- **No hurry when nothing is pressed.** People look away to change the song. Turn-based and calm games suit it best; if there is danger, let it wait, or show clearly and early what it is about to do.
- **Say what to do**, in a few words, when it matters: "A: dig". Show what wins and how much is left.
- **Every press should show something at once.**
- **Big, clear shapes.** An animal of 30 to 50 dots reads well; one of 10 doesn't. Light things on a dark background, or the other way round. Let things bob, blink and breathe: a little movement brings them to life.
- **Let the music change the looks**, such as a glow, never the rules.
- **Levels that can be finished.** If they are made at random, make sure of it in the code.

## The file

A game is one C file, `games/NAME.c`. It begins with a block that describes it, in JSON inside a comment, exactly like this:

```c
/* CART
{
  "file": "HEDGEHOG",
  "name": "Hedgehog",
  "version": "1.0",
  "author": "Your name",
  "icon": ["........", "..####..", ".######.", "########", "#######.", ".#..#...", "........", "........"],
  "play": ["A", "RIGHT", "wait 100", "shot"]
}
*/
```

| Field | |
|---|---|
| `file` | 1 to 8 capital letters and digits. It becomes `HEDGEHOG.GAM` |
| `name` | In the player's menu, up to 23 characters. The save belongs to this name, so don't change it later |
| `version`, `author` | Up to 11 and 27 characters |
| `icon` | 8 rows of exactly 8 characters. `#` is lit, `.` is not |
| `play` | What the trial run does, so that there are pictures of more than the title. It knows `"A"`, `"B"`, `"UP"`, `"DOWN"`, `"LEFT"`, `"RIGHT"` (a tap), `"hold LEFT 50"` and `"wait 50"` (50 is one second), `"shot"` (takes a picture), `"music on"` and `"music off"` |
| `in_dark` | `true` if `tick()` should go on while the screen is off. For timers; leave it out otherwise |
| `optimize` | `"Os"` makes a game that draws a lot a little faster and larger. Leave it out otherwise |

Then comes `#include "kit.h"`, which brings everything below, and at the very end the list of your functions:

```c
CART = { start, tick, draw, key, stop };      /* put 0 for one you don't have */
```

| Your function | When it is called |
|---|---|
| `static void start(void)` | Once, when the game opens. All variables are zero. Load the save, call `AP30->redraw(1)` |
| `static void tick(unsigned passed)` | About 50 times a second. `passed` is the time since the last call in ticks, usually 2 or 3. Move things here |
| `static void draw(int all)` | After you called `AP30->redraw()`. **Draw only here.** If `all` is 1, the whole screen must be drawn; otherwise the old picture is still there, and you may draw only what changed |
| `static int key(unsigned button, unsigned how)` | For every button. Return 1 if you used B, or else the game closes |
| `static void stop(void)` | When the game closes |

Every function must return quickly, as the music and the buttons wait for it. Never wait in a loop: count time in `tick()`.

## Functions of the player

Call them as `AP30->name(...)`.

```c
void AP30->redraw(int all);                     /* ask for draw(all). Nothing appears without it */
void AP30->fill(int x0, int y0, int x1, int y1, unsigned colour);    /* a box; both corners belong to it */
void AP30->header(void);                        /* a title bar like the player's menus; its text goes at y 15 */
unsigned AP30->colour(unsigned which);          /* the person's own colours: CART_ACCENT, CART_BRIGHT, CART_MID, CART_DIM, CART_PAPER (text), CART_INK, CART_RIM, CART_FOCUS */
int  AP30->item(int index, int selected);       /* a row of a menu like the player's, index 0 to 4; returns the y for its text */
void AP30->show(int top, int bottom);           /* in draw(): only these rows changed. Saves battery */
uint32_t AP30->ticks(void);                     /* time since the player started, in hundredths of a second */
void AP30->clock(cart_clock_t *now);            /* .hour .minute .second .year .month .day; may never have been set. now must be a static variable */
int  AP30->dark(void);                          /* 1 while the screen is off */
unsigned AP30->music(void);                     /* CART_NO_MUSIC, CART_MUSIC or CART_MUSIC_PAUSED */
unsigned AP30->sound(int16_t *stereo, unsigned pairs);   /* what is heard now: up to 32 pairs; returns how many, 0 without music */
void AP30->leave(void);                         /* close the game; call it from key() */
```

Colours are made with `KIT_RGB(red, green, blue)`, each from 0 to 255. `0` is black and `0xffff` is white.

## The toolkit

```c
/* Text. It always stays between x0 and x1 (both included) and ends in "..." if it is too long. Only from draw(). */
void kit_text(int x0, int y, int x1, const char *text, unsigned colour, unsigned align);    /* CART_TEXT_LEFT, CART_TEXT_CENTRE or CART_TEXT_RIGHT */
const char *kit_paragraph(int x0, int y0, int x1, int y1, const char *text, unsigned colour, unsigned step);   /* several lines, step dots apart (17 is good); returns what didn't fit */
const char *kit_number(char to[12], unsigned n);     /* a number as text:  char b[12]; kit_text(..., kit_number(b, score), ...) */
int  kit_width(const char *text);                    /* in dots */
void kit_letters(1);                                 /* small letters, 12 high; kit_letters(2): the usual ones, 16 high. Go back to 2 before draw() ends */

/* Buttons */
unsigned kit_key(unsigned button, unsigned how);     /* call it first in key(), once. Returns the button that was just pressed, or 0 */
kit_held                                             /* the button that is down now, or 0. For tick() */
/* CART_UP CART_DOWN CART_LEFT CART_RIGHT CART_A CART_B. `how` is CART_PRESS, CART_HOLD (after 0.4 s), CART_REPEAT (then 8 times a second), CART_TAP (let go soon) or KIT_RELEASE (let go later). */

/* The save. The first field belongs to the toolkit. Up to 120 bytes. */
static struct { uint8_t kit, level; uint16_t best; } kept;
unsigned kit_recall(&kept, sizeof kept, 1);          /* in start(). Returns 0 and clears it if there is none. Check what you get */
int kit_keep(&kept, sizeof kept, 1);                 /* when something was achieved, not all the time. New fields go at the end; raise the 1 if old saves no longer make sense */

/* Numbers */
unsigned kit_random(unsigned n);                     /* 0 to n - 1 */
int kit_clamp(int value, int least, int most);
int kit_wave(int turn);                              /* a sine: -256 to 256. A whole turn is 256, so kit_wave(a + 64) is the cosine */

/* Drawing. Anything may hang over the edge of the screen. */
void kit_sky(int y0, int y1, unsigned top, unsigned bottom);       /* rows from one colour to another */
void kit_disc(int x, int y, int radius, unsigned colour);
void kit_line(int x0, int y0, int x1, int y1, unsigned colour);
void kit_span(int x0, int x1, int y, unsigned colour);             /* a line across */
void kit_dot(int x, int y, unsigned colour);
unsigned kit_mix(unsigned a, unsigned b, int part);                /* between two colours: 0 is a, 256 is b */
void kit_art(int x, int y, const char *dots, int wide, int size, int flip);
```

`AP30->fill` must start on the screen: keep its x0 and y0 between 0 and the edge. For things that come in from the side use `kit_span`, `kit_disc` or `kit_art`.

### Pictures made of letters

`kit_art` draws a picture that is written in the code, one letter for each dot. `wide` is the number of letters in a row, `size` makes each dot larger (3 is good for a figure of 12 letters), and `flip` 1 turns it to look the other way.

```c
static const char bird[] =      /* 8 wide */
    "..rrr..."
    ".rkrrr.."
    "yrrrrrrr"
    "..wwrr.."
    "...u.u..";
kit_art(x, y, bird, 8, 4, 0);
```

| | | | |
|---|---|---|---|
| `.` nothing | `k` black | `w` white | `s` silver |
| `a` grey | `d` dark grey | `r` red | `o` orange |
| `y` yellow | `g` green | `e` evergreen | `t` teal |
| `c` light blue | `b` blue | `n` night blue | `p` purple |
| `m` pink | `u` brown | `h` sand | `0`–`9` your own: `kit_paint[0] = KIT_RGB(250, 120, 40);` in `start()` |

Every row must have exactly `wide` letters: count them. Other letters draw nothing. Draw figures from the side, with a clear outline, a light belly and an eye, 10 to 20 letters wide. Two versions that differ in the legs or wings, shown in turn (`AP30->ticks() / 15 & 1`), make them walk or fly.

### PNG pictures

If the person has pictures of their own, the game becomes a folder: `games/hedgehog/hedgehog.c`, with the pictures next to it. (In GitHub: type `hedgehog/hedgehog.c` as the file's name inside `games`, then open that folder and choose **Add file → Upload files**.) Name them in the CART block:

```json
"pictures": {"HOG": {"file": "hog.png", "frames": 4}, "APPLE": "apple.png"},
"backdrops": {"FOREST": "forest.png"}
```

```c
int kit_picture(unsigned asset, int frame, int x, int y, int flip);     /* kit_picture(A_HOG, step, x, y, 0). See-through dots stay see-through. Returns 0 if it couldn't be read */
int kit_backdrop(unsigned asset, int top, int bottom);                  /* kit_backdrop(A_FOREST, 0, 239): the whole screen */
```

- Frames lie side by side in one PNG, all of the same width. Pictures are shown at their own size, so make them the size they should have on the screen.
- They don't count as code. A picture takes width × height × frames × 2 bytes of memory while it is in use, and 40,000 bytes are set aside for all that are used at the same time. `#define KIT_RING 60000` before the include changes that; it must be a multiple of 4. If the pictures of one scene don't fit together, they are read again and again, which is slow.
- A backdrop must be 296 × 240. It is read from the card each time, which takes about a fifth of a second: fine for a title or a puzzle that stands still, too slow behind things that move. Use `kit_sky` there.
- Only use pictures the person made or may use.

## A complete game

This is `games/firefly.c`. It builds without errors. Start from its structure.

```c
/* CART
{
  "file": "FIREFLY",
  "name": "Firefly",
  "version": "1.0",
  "author": "AP30 community",
  "icon": ["........", "..#..#..", "...##...", ".######.", "..####..", "..####..", "...##...", "........"],
  "play": ["A", "RIGHT", "wait 50", "DOWN", "wait 50", "LEFT", "wait 120", "DOWN", "wait 24", "RIGHT", "wait 120", "shot",
           "DOWN", "wait 24", "LEFT", "wait 130", "UP", "wait 50", "RIGHT", "wait 130", "shot"]
}
*/
/* Fly to every flower and wake it. One press of an arrow keeps the firefly going that way; A lets it rest. */
#include "kit.h"

enum { TITLE, NIGHT, MORNING };
enum { MOST = 12, ONE = 16 };                        /* places are kept in sixteenths of a dot, so that slow things move smoothly */

static struct { uint8_t kit, nights; } kept;         /* the save: nights that were finished */
static struct { int x, y, lit; } flower[MOST];
static int scene, flowers, woken, x, y, vx, vy, way_x, way_y, t, loud, flip;

/* Pictures made of letters: k black, w white, y yellow ... (kit_draw.h) */
static const char fly[] =                            /* 12 wide */
    "...sww......"
    "..swwwws...."
    "...swwwws..."
    "....ssws.kk."
    ".yyyyukkkkrk"
    "yywyyyukkkkk"
    "yyyyyyukkkk."
    ".yyyyuk.k.k.";
static const char closed[] =                         /* 9 wide */
    "...ppp..."
    "..pbpbp.."
    "..pbbbp.."
    "...ppp..."
    "....e...."
    ".ee.e.ee."
    "..eeeee.."
    "....e....";
static const char open[] =
    ".mm.m.mm."
    "mwmmmmmwm"
    ".mmyyymm."
    "mwmyyymwm"
    ".mm.m.mm."
    ".gg.g.gg."
    "..ggggg.."
    "....g....";

static void new_night(void)
{
    flowers = kit_clamp(4 + kept.nights, 4, MOST);
    woken = 0;
    int first = (int)kit_random(MOST);
    for (int i = 0; i < flowers; i++) {
        int bed = (first + i * 5) % MOST;            /* twelve beds, each used once */
        flower[i].x = 40 + bed % 4 * 62 + (int)kit_random(28);
        flower[i].y = 88 + bed / 4 * 46 + (int)kit_random(22);
        flower[i].lit = 0;
    }
    x = 148 * ONE;
    y = 60 * ONE;
    vx = vy = way_x = way_y = 0;
    scene = NIGHT;
}

static void start(void)
{
    kit_recall(&kept, sizeof kept, 1);
    AP30->redraw(1);
}

static void tick(unsigned passed)
{
    int16_t pcm[64];
    unsigned n = AP30->sound(pcm, 32) * 2;
    int peak = 0;
    for (unsigned i = 0; i < n; i++) if (pcm[i] > peak) peak = pcm[i];
    loud = peak / 256 > loud ? peak / 256 : loud * 7 / 8;       /* 0 to 127: the glow follows the music */
    t += (int)passed;
    if (scene == NIGHT) {
        vx += (way_x * 30 - vx) / 6;
        vy += (way_y * 30 - vy) / 6;
        x = kit_clamp(x + vx, 24 * ONE, 272 * ONE);
        y = kit_clamp(y + vy, 44 * ONE, 216 * ONE);
        for (int i = 0; i < flowers; i++) {
            int dx = flower[i].x - x / ONE, dy = flower[i].y - y / ONE;
            if (flower[i].lit) { if (flower[i].lit < 40) flower[i].lit++; continue; }
            if (dx * dx + dy * dy < 26 * 26) {                  /* near is good enough */
                flower[i].lit = 1;
                if (++woken == flowers) {
                    scene = MORNING;
                    if (kept.nights < 250) kept.nights++;
                    kit_keep(&kept, sizeof kept, 1);
                }
            }
        }
    }
    AP30->redraw(0);
}

static void draw(int all)
{
    char number[12];
    (void)all;                                                  /* everything moves, so everything is drawn each time */
    if (scene == MORNING) kit_sky(0, CART_H - 1, KIT_RGB(248, 176, 120), KIT_RGB(120, 176, 136));
    else kit_sky(0, CART_H - 1, KIT_RGB(12, 16, 48), KIT_RGB(24, 64, 72));
    if (scene != MORNING) for (int i = 0; i < 24; i++) kit_dot(30 + i * 73 % 236, 12 + i * 37 % 56, (t / 40 + i) % 5 ? 0x8c71 : 0xffff);
    for (int i = 0; i < 296; i += 7) kit_line(i, 239, i + kit_wave(t / 3 + i) / 90, 226 - i * 5 % 9, KIT_RGB(32, 96, 56));
    if (scene == TITLE) {
        kit_disc(148, 92, 30 + loud / 12 + kit_wave(t / 2) / 100, KIT_RGB(56, 72, 56));
        kit_art(118, 72, fly, 12, 5, 0);
        kit_text(40, 136, 255, "Firefly", 0xffff, CART_TEXT_CENTRE);
        kit_text(40, 160, 255, "Press A to fly", KIT_RGB(248, 216, 72), CART_TEXT_CENTRE);
        return;
    }
    for (int i = 0; i < flowers; i++) {
        int lit = flower[i].lit;
        if (lit && scene == NIGHT) kit_disc(flower[i].x, flower[i].y, kit_clamp(lit, 0, 18) + loud / 24, KIT_RGB(48, 80, 88));
        kit_art(flower[i].x - 13, flower[i].y - 12, lit ? open : closed, 9, 3, i & 1);
    }
    if (vx) flip = vx < 0;
    kit_disc(x / ONE, y / ONE + 2, 20 + loud / 16 + kit_wave(t) / 128, KIT_RGB(72, 88, 48));
    kit_art(x / ONE - 18, y / ONE - 12 + kit_wave(t * 2) / 128, fly, 12, 3, flip);
    kit_text(50, 14, 200, scene == NIGHT ? "Flowers asleep" : "Good morning!", 0xffff, CART_TEXT_LEFT);
    if (scene == NIGHT) kit_text(205, 14, 245, kit_number(number, (unsigned)(flowers - woken)), KIT_RGB(248, 216, 72), CART_TEXT_RIGHT);
    else kit_text(40, 206, 255, "A: the next night", 0xffff, CART_TEXT_CENTRE);
}

static int key(unsigned button, unsigned how)
{
    unsigned pressed = kit_key(button, how);
    if (scene != NIGHT) {
        if (pressed == CART_A) new_night();
        return 0;                                               /* B leaves */
    }
    switch (pressed) {
    case CART_LEFT:  way_x = -1; way_y = 0; break;
    case CART_RIGHT: way_x = 1;  way_y = 0; break;
    case CART_UP:    way_y = -1; way_x = 0; break;
    case CART_DOWN:  way_y = 1;  way_x = 0; break;
    case CART_A:     way_x = way_y = 0; break;
    }
    return 0;
}

CART = { start, tick, draw, key, 0 };
```

## Apps

An app is made in the same way: a timer, a habit tracker, flash cards, a breathing guide, a counter, a dice roller, a day planner that fits in 120 bytes, a light that follows the music. Differences from a game:

- It should look like the player: `AP30->header()` for the title, `AP30->item()` for lists, and the colours of `AP30->colour()`.
- It should rest. Call `AP30->redraw()` only when something changed, not in every `tick()`.
- With `"in_dark": true` it goes on while the screen is off. Keep the time as `AP30->ticks()` at its end, don't count it down yourself. It can't ring or wake the screen, so say "ready" clearly for whoever looks.

This is `games/teatimer.c`:

```c
/* CART
{
  "file": "TEATIMER",
  "name": "Tea Timer",
  "version": "1.0",
  "author": "AP30 community",
  "in_dark": true,
  "icon": ["..#..#..", "...#..#.", "..#..#..", "........", ".#####..", ".######.", ".#####..", "..###..."],
  "play": ["UP", "shot", "A", "wait 200", "shot"]
}
*/
/* An app, not a game: choose the minutes with up and down, A starts and stops. It goes on while the screen is off. */
#include "kit.h"

static struct { uint8_t kit, minutes; } kept;
static uint32_t end;                                            /* the tick at which the tea is ready; 0: not running */
static int shown = -1, ready;

static int seconds(void) { return end ? ((int)(end - AP30->ticks()) + 99) / 100 : kept.minutes * 60; }

static void start(void)
{
    if (!kit_recall(&kept, sizeof kept, 1) || kept.minutes < 1 || kept.minutes > 60) kept.minutes = 4;
    AP30->redraw(1);
}
static void tick(unsigned passed)
{
    (void)passed;
    if (end && (int32_t)(AP30->ticks() - end) >= 0) { end = 0; ready = 1; }
    int now = ready ? 10000 + (int)(AP30->ticks() / 50 & 1) : seconds();
    if (now != shown) { shown = now; AP30->redraw(1); }         /* draws once a second, and rests in between */
}
static void draw(int all)
{
    int s = seconds(), blink = ready && shown & 1;
    char clock[6] = { (char)('0' + s / 600), (char)('0' + s / 60 % 10), ':', (char)('0' + s % 60 / 10), (char)('0' + s % 10), 0 };
    (void)all;
    AP30->fill(0, 0, CART_W - 1, CART_H - 1, blink ? KIT_RGB(120, 72, 32) : 0);
    AP30->header();
    kit_text(60, 15, 235, "Tea Timer", 0xffff, CART_TEXT_CENTRE);
    /* A cup that empties as the time goes by. */
    int full = ready ? 0 : 60 * s / (kept.minutes * 60);
    AP30->fill(108, 80, 188, 144, AP30->colour(CART_RIM));
    AP30->fill(112, 142 - full, 184, 141, AP30->colour(CART_ACCENT));
    AP30->fill(189, 92, 204, 97, AP30->colour(CART_RIM));
    AP30->fill(199, 98, 204, 122, AP30->colour(CART_RIM));
    AP30->fill(189, 118, 198, 122, AP30->colour(CART_RIM));
    kit_text(60, 156, 235, ready ? "Your tea is ready" : clock, AP30->colour(CART_PAPER), CART_TEXT_CENTRE);
    kit_text(30, 196, 265, ready ? "A: again" : end ? "A: stop" : "Up/down: time  A: start", AP30->colour(CART_MID), CART_TEXT_CENTRE);
}
static int key(unsigned button, unsigned how)
{
    unsigned pressed = how == CART_REPEAT ? button : kit_key(button, how);
    if (pressed == CART_A && how == CART_PRESS) {
        if (ready) ready = 0;
        else if (end) end = 0;
        else { end = (AP30->ticks() + kept.minutes * 6000u) | 1; kit_keep(&kept, sizeof kept, 1); }
    }
    if (!end && !ready && pressed == CART_UP && kept.minutes < 60) kept.minutes++;
    if (!end && !ready && pressed == CART_DOWN && kept.minutes > 1) kept.minutes--;
    shown = -1;
    return 0;
}

CART = { start, tick, draw, key, 0 };
```

## Mistakes that were really made

- **Nothing appears:** `start()` didn't call `AP30->redraw(1)`, or `tick()` never calls `AP30->redraw(0)` although things move.
- **Drawing outside `draw()`.** It may show half a picture, or none.
- **Trails behind moving things:** the background wasn't drawn again. The simplest way is to draw everything each time, back to front, as Firefly does.
- **Text that is too long.** Use `kit_text`, never `AP30->text`. On the real player a text that doesn't fit can spoil the whole picture. The player's letters are about 7 dots wide, capitals up to 13. The trial run tells you about texts that were cut short.
- **Things hidden by the round corners**, mostly a score at the top right. See the table above.
- **Floating point.** `float`, `double` and `/ 2.0` don't link or are very slow. For smooth movement keep places in sixteenths of a dot, as Firefly does.
- **Negative numbers in `/` and `%`:** both round towards zero in C, so `-1 % 5` is `-1`. Add 5 first.
- **Large arrays inside a function** overrun the stack. Make them `static`.
- **Going past the end of an array**, such as `grid[y][x]` with a place outside the screen. The trial run stops and names the function; the real player just freezes.
- **Too much drawing.** About 1,300,000 steps for a picture are fine, and a whole screen of `kit_sky` takes less than 200,000. Don't calculate each dot by itself on the whole screen.
- **`unsigned` minus something larger** is a huge number. Use `int` for places and speeds.
- **Leaving by accident.** If B means something in your game, such as closing a menu, act on the press and return 1 whenever `button == CART_B`, until it is let go: the player leaves on the *tap* that follows the press. Leave one place where B still leaves.
- **Saving in every `tick()`** wears out the memory. Save when a level is done.
- **Names of the toolkit or the player** (`kit_...`, `AP30`, `CART_...`, `A_...`) used for something of your own.

## The build's answers

| It says | What to do |
|---|---|
| it works | Everything is in `out/`, or in the download. Read the lines "Look at this" too |
| the compiler can't build it | The lines below it name the file, the line and the reason. `undeclared function` mostly means a function that doesn't exist here |
| `undefined symbol: __aeabi_f...` or `__aeabi_d...` | There is floating point somewhere. Names with `ldiv` mean a division of 64-bit numbers: use 32 bits |
| bytes too much code, or too many variables | Make it smaller, or split it (below) |
| it crashed while ... | The reason and the function are named. Look there for an array that is too small or a loop without an end |
| the CART block isn't correct JSON | Look for a missing comma or quotation mark, or a comma after the last entry |

The trial run plays at random for a while. It finds crashes, not boredom, and not whether a level can be won: think about that, and ask the person who plays.

## Bigger games

A cart can hold several programs, each with all of the room for code and variables: a village and a cave, for example. In the game's folder, add to the CART block `"parts": [{"name": "CAVE", "sources": ["cave.c"]}]`. Only the first file has a CART block, and every part's file ends with its own `CART = { ... };`.

`AP30->part(PART_CAVE, &bag, sizeof bag)` goes to a part, and `AP30->part(0, &bag, sizeof bag)` back to the first. `bag` is a static struct of up to 64 bytes, which the other part gets with `AP30->given(&bag, sizeof bag)` in its `start()`; that returns 0 if the game was just opened. All other variables start at zero. The save and the pictures are shared. Don't begin with this: most ideas fit in one part many times over.

## Before you say it is done

- [ ] The build says that it works, without "Look at this".
- [ ] You saw a picture of every screen, or the person did. All text is readable and nothing is under the round corners.
- [ ] Someone who has never seen it knows what to do within ten seconds.
- [ ] Every button that does something is explained on the screen where it matters.
- [ ] It can be won or finished, and played again without leaving.
- [ ] Nothing bad happens while nobody presses anything.
- [ ] B leaves.
- [ ] The save comes back after closing and opening.
