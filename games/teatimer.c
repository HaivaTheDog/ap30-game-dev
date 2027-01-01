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
