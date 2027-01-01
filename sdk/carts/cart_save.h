/* Where carts' saves are kept, for the cart host (games/cart_host.c) and the
 * Cart Player.
 *
 * The player keeps its settings in a 2 KB block outside the file system and
 * uses the first 757 bytes. The listening counter and Tape Deck have the end
 * of it (common/stats.h, common/tapes.h). Saves have the 768 bytes between.
 * That block may be written while music plays, which a file may not, and it
 * doesn't matter how the card is formatted.
 *
 * The saves lie one behind the other, the one written last in front, 8 bytes
 * and the cart's own each, filled up to 4. When there is no room for a new
 * one, those that weren't written for the longest time go. */
#ifndef AP30_CART_SAVE_H
#define AP30_CART_SAVE_H
#include <stdint.h>

enum { SAVES_AT = 0x300, SAVES_SIZE = 0x300, SAVE_MAX = 120 };

typedef struct {
    uint32_t id;                   /* CRC-32 of the cart's name (the header's 24 bytes) */
    uint8_t  bytes, zero;
    uint16_t sum;
} cart_save_t;

static unsigned save_size(const cart_save_t *s) { return sizeof *s + ((s->bytes + 3u) & ~3u); }
static unsigned save_sum(const cart_save_t *s)
{
    const uint8_t *p = (const uint8_t *)(s + 1);
    unsigned a = s->id * 31 + s->bytes;
    for (unsigned i = 0; i < s->bytes; i++) a = a * 31 + p[i] + 1;
    return (a ^ a >> 16) & 0xffff;
}
/* The save at `at`, or 0 behind the last one. */
static cart_save_t *save_at(uint8_t *area, unsigned at)
{
    cart_save_t *s = (cart_save_t *)(area + at);
    return at + sizeof *s < SAVES_SIZE && s->bytes - 1u < SAVE_MAX && !s->zero && at + save_size(s) <= SAVES_SIZE ? s : 0;
}
/* Where a cart's save begins, or the end of them all. */
static __attribute__((noinline)) unsigned save_find(uint8_t *area, uint32_t id)
{
    unsigned at = 0;
    for (cart_save_t *s; (s = save_at(area, at)) && s->id != id; ) at += save_size(s);
    return at;
}
/* Copies it out and returns its bytes; 0 if there is none, or it is damaged. */
static __attribute__((noinline)) unsigned save_get(uint8_t *area, uint32_t id, uint8_t *to)
{
    cart_save_t *s = save_at(area, save_find(area, id));
    if (!s || s->sum != save_sum(s)) return 0;
    for (unsigned i = 0; i < s->bytes; i++) to[i] = ((uint8_t *)(s + 1))[i];
    return s->bytes;
}
/* Puts it in front, in place of the cart's older one. */
static __attribute__((noinline)) void save_put(uint8_t *area, uint32_t id, const uint8_t *from, unsigned bytes)
{
    unsigned room = sizeof(cart_save_t) + ((bytes + 3) & ~3u), at = save_find(area, id), end = at, last = 0;
    cart_save_t *s = save_at(area, at);
    /* What comes behind the old one moves up over it; then what still fits stays. */
    if (s) {
        unsigned gone = save_size(s);
        while ((s = save_at(area, end))) end += save_size(s);
        for (unsigned i = at; i + gone < end; i++) area[i] = area[i + gone];
        for (unsigned i = end - gone; i < end; i++) area[i] = 0xff;
    }
    for (end = 0; (s = save_at(area, last)) && last + save_size(s) + room <= SAVES_SIZE; end = last) last += save_size(s);
    for (unsigned i = end; i--; ) area[i + room] = area[i];
    for (unsigned i = end + room; i < SAVES_SIZE; i++) area[i] = 0xff;
    s = (cart_save_t *)area;
    s->id = id;
    s->bytes = (uint8_t)bytes;
    s->zero = 0;
    for (unsigned i = 0; i < room - sizeof *s; i++) ((uint8_t *)(s + 1))[i] = i < bytes ? from[i] : 0;
    s->sum = (uint16_t)save_sum(s);
}
#endif
