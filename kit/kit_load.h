/* Checked reads from the cart's own file.
 *
 * A real AP30 can hand back wrong bytes, or none. So everything packed by
 * tools/kit.py has a sum (assets.h), and nothing is used before it is right.
 *
 *   kit_load(A_TREES, trees, sizeof trees)   into your own static variable
 *   kit_get(A_FOX_3)                         kept in a ring while there is room; the newest stay
 *
 * Both give 0 if it can't be had: draw something simpler then. */
#ifndef KIT_LOAD_H
#define KIT_LOAD_H
#include "cart.h"
static struct { unsigned good, again, wrong, refused; } kit_reads;      /* again: wrong at first, right later */

static uint32_t kit_sum(const void *from, unsigned n)                   /* the same as in tools/kit.py */
{
    const uint8_t *p = from;
    uint32_t s = n;
    while (n--) s = s * 31 + *p++ + 1;
    return s;
}
/* The player reads only into a cart's variables, never the stack. */
static int kit_place(const void *to, unsigned bytes)
{
#ifdef KIT_ON_HOST
    (void)to; (void)bytes; return 1;
#else
    uint32_t at = (uint32_t)(uintptr_t)to;
    return at >= CART_DATA && at <= CART_DATA_END && bytes <= CART_DATA_END - at;
#endif
}
/* Tried four times, every other time in small pieces. */
static int kit_read(uint32_t at, void *to, unsigned bytes, uint32_t sum)
{
    if (!kit_place(to, bytes)) { kit_reads.refused++; return 0; }
    for (unsigned attempt = 0; attempt < 4; attempt++) {
        unsigned most = attempt & 1 ? 2048 : bytes, done = 0;
        while (done < bytes) {
            unsigned n = bytes - done < most ? bytes - done : most;
            if (AP30->read(at + done, (uint8_t *)to + done, n) != n) break;
            done += n;
        }
        if (done < bytes) { kit_reads.refused++; return 0; }             /* the drive is busy: trying again at once is no use */
        if (kit_sum(to, bytes) == sum) { kit_reads.good++; kit_reads.again += attempt > 0; return 1; }
    }
    kit_reads.wrong++;
    return 0;
}
#ifdef KIT_ASSETS_H
static int kit_load(unsigned asset, void *to, unsigned room)
{
    if (asset >= KIT_ASSETS || kit_assets[asset].bytes > room) return 0;
    return kit_read(kit_assets[asset].at, to, kit_assets[asset].bytes, kit_assets[asset].sum);
}
#ifdef KIT_RING                                                          /* its bytes, a multiple of 4 */
static uint8_t kit_ring[KIT_RING] __attribute__((aligned(4)));
static uint32_t kit_where[KIT_ASSETS];                                    /* 1 + where it is in the ring */
static uint32_t kit_sulk[KIT_ASSETS];                                    /* not again before this tick: a failing card mustn't slow the game down */
/* Good until the next kit_get(): what comes later may take its place. */
static const void *kit_get(unsigned asset)
{
    static unsigned next;
    if (asset >= KIT_ASSETS) return 0;
    if (kit_where[asset]) return kit_ring + kit_where[asset] - 1;
    unsigned bytes = (kit_assets[asset].bytes + 3u) & ~3u;
    if (bytes > KIT_RING || (kit_sulk[asset] && (int32_t)(AP30->ticks() - kit_sulk[asset]) < 0)) return 0;
    if (next + bytes > KIT_RING) next = 0;
    for (unsigned i = 0; i < KIT_ASSETS; i++)
        if (kit_where[i] && kit_where[i] - 1 < next + bytes && next < kit_where[i] - 1 + kit_assets[i].bytes) kit_where[i] = 0;
    if (!kit_load(asset, kit_ring + next, KIT_RING - next)) { kit_sulk[asset] = (AP30->ticks() + 50) | 1; return 0; }
    kit_sulk[asset] = 0;
    kit_where[asset] = next + 1;
    next += bytes;
    return kit_ring + kit_where[asset] - 1;
}
#endif
#endif
#endif
