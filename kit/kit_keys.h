/* Buttons, and a little arithmetic.
 *
 *   switch (kit_key(button, how)) { case CART_A: ... }    in key(): the button that was just pressed, or 0
 *   if (kit_held == CART_LEFT) ...                         in tick(): the button that is down now, or 0
 *
 * The player notices only one button at a time. */
#ifndef KIT_KEYS_H
#define KIT_KEYS_H
#include "cart.h"
enum { KIT_RELEASE = 5 };                                                /* let go after a long press; a short one ends with CART_TAP */
static unsigned kit_held;
static uint32_t kit_luck;

static unsigned kit_key(unsigned button, unsigned how)
{
    if (how == CART_PRESS) {
        kit_luck += AP30->ticks();
        kit_held = button;
        return button;
    }
    if (how == CART_TAP || how == KIT_RELEASE) kit_held = 0;
    return 0;
}
/* A number from 0 to n - 1. It differs from game to game, as the player's buttons do. */
static unsigned kit_random(unsigned n)
{
    if (!kit_luck) kit_luck = AP30->ticks() | 1;
    kit_luck = kit_luck * 1664525u + 1013904223u;
    return n ? (kit_luck >> 12) % n : 0;
}
static int kit_clamp(int v, int least, int most) { return v < least ? least : v > most ? most : v; }
/* A wave from -256 to 256. A whole turn is 256. */
static int kit_wave(int turn)
{
    int t = turn & 127, v = t * (128 - t), w = v * 256 / 4096;           /* a parabola, then closer to the real curve */
    w = (w * 199 + w * w / 256 * 57) >> 8;
    return turn & 128 ? -w : w;
}
#endif
