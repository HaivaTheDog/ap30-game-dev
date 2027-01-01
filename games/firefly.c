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
