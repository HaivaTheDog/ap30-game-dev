/* Saves that outlive an update of the game.
 *
 *   static struct { uint8_t kit; uint8_t level, best; } kept;     the first byte is the toolkit's
 *   kit_recall(&kept, sizeof kept, 1)      once, in start(); returns 0 if there is nothing to go on from
 *   kit_keep(&kept, sizeof kept, 1)        when something was achieved
 *
 * New fields go at the END: an older, shorter save is then still read, and the
 * new ones start at 0. If a field changes its meaning, raise the number (1 to
 * 255); older saves are then forgotten. Check what you get: a level may no
 * longer exist. The player finds a save by the cart's name, so keep that. */
#ifndef KIT_SAVE_H
#define KIT_SAVE_H
#include "cart.h"
static unsigned kit_recall(void *to, unsigned bytes, unsigned number)
{
    uint8_t *p = to;
    unsigned n = 0;
    for (unsigned i = 0; i < bytes; i++) p[i] = 0;
    if (AP30->version > 1) n = AP30->load(to, bytes);
    if (n && p[0] == number && n <= bytes) return n;
    for (unsigned i = 0; i < bytes; i++) p[i] = 0;
    return 0;
}
static int kit_keep(void *from, unsigned bytes, unsigned number)         /* 0: this firmware has no saves, or it is too long */
{
    if (AP30->version < 2 || bytes > CART_SAVE) return 0;
    *(uint8_t *)from = (uint8_t)number;
    return AP30->save(from, bytes) != 0;
}
#endif
