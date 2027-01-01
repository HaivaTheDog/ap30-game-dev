/* Drawing straight into the picture: dots, lines, discs, skies, pictures made of letters, and PNG pictures.
 * Everything may hang over the edge of the screen. Call these from draw().
 *
 * In a picture made of letters each letter is one dot:
 *   . or space  nothing      k black    w white     s silver    a grey      d dark grey
 *   r red       o orange     y yellow   g green     e evergreen t teal      c light blue
 *   b blue      n night blue p purple   m pink      u brown     h sand
 *   0 to 9      your own colours: kit_paint[0] = KIT_RGB(250, 120, 40); */
#ifndef KIT_DRAW_H
#define KIT_DRAW_H
#include "cart.h"
#define KIT_RGB(r, g, b) ((unsigned)(((r) >> 3) << 11 | ((g) >> 2) << 5 | (b) >> 3))
enum { KIT_CLEAR = 0xf81f };                                             /* a dot of a PNG that isn't drawn */
static uint16_t kit_paint[10];

/* Two kinds of memory hold the picture. The compiler must not work the address out beforehand: tools/cart.py would refuse the cart. */
static inline uint16_t *kit_row(int y)
{
    uint16_t *p = cart_row((unsigned)y);
    __asm__("" : "+r"(p));
    return p;
}
static inline void kit_dot(int x, int y, unsigned colour)
{
    if ((unsigned)x < CART_W && (unsigned)y < CART_H) kit_row(y)[x ^ 1] = (uint16_t)colour;
}
/* n pairs of dots, two at a time and eight in a turn: this is where most of a picture's time goes. */
static void kit_pairs(uint16_t *at, int n, uint32_t two)
{
    uint32_t *p = (uint32_t *)(void *)at;
    for (; n >= 4; n -= 4, p += 4) { p[0] = two; p[1] = two; p[2] = two; p[3] = two; }
    for (; n > 0; n--) *p++ = two;
}
static void kit_span(int x0, int x1, int y, unsigned colour)             /* both ends included */
{
    if ((unsigned)y >= CART_H) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= CART_W) x1 = CART_W - 1;
    uint16_t *p = kit_row(y);
    if (x0 <= x1 && x0 & 1) { p[x0 ^ 1] = (uint16_t)colour; x0++; }
    if (x0 <= x1 && !(x1 & 1)) { p[x1 ^ 1] = (uint16_t)colour; x1--; }
    kit_pairs(p + x0, (x1 - x0 + 1) / 2, (colour & 0xffff) * 0x10001u);
}
static void kit_disc(int x, int y, int r, unsigned colour)
{
    int w = r;
    for (int j = 0; j <= r; j++) {
        while (w * w + j * j > r * r + r) w--;
        kit_span(x - w, x + w, y - j, colour);
        if (j) kit_span(x - w, x + w, y + j, colour);
    }
}
static void kit_line(int x0, int y0, int x1, int y1, unsigned colour)
{
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        kit_dot(x0, y0, colour);
        if (x0 == x1 && y0 == y1) return;
        int two = 2 * e;
        if (two >= dy) { e += dy; x0 += sx; }
        if (two <= dx) { e += dx; y0 += sy; }
    }
}
/* Between two colours: 0 gives the first, 256 the second. */
static unsigned kit_mix(unsigned a, unsigned b, int part)
{
    int r = (int)(a >> 11), g = (int)(a >> 5 & 63), l = (int)(a & 31);
    r += ((int)(b >> 11) - r) * part / 256;
    g += ((int)(b >> 5 & 63) - g) * part / 256;
    l += ((int)(b & 31) - l) * part / 256;
    return (unsigned)(r << 11 | g << 5 | l);
}
static unsigned kit_shade(unsigned a, unsigned b, int part, int more)    /* kit_mix() that rounds up sometimes; kit_sky() hides its steps with it */
{
    int r = (int)(a >> 11) * 256 + ((int)(b >> 11) - (int)(a >> 11)) * part + more, g = (int)(a >> 5 & 63) * 256 + ((int)(b >> 5 & 63) - (int)(a >> 5 & 63)) * part + more,
        l = (int)(a & 31) * 256 + ((int)(b & 31) - (int)(a & 31)) * part + more;
    return (unsigned)(r >> 8 << 11 | g >> 8 << 5 | l >> 8);
}
/* Rows y0 to y1 from one colour to another: a sky, the sea. */
static void kit_sky(int y0, int y1, unsigned top, unsigned bottom)
{
    for (int y = y0 < 0 ? 0 : y0; y <= y1 && y < CART_H; y++) {
        int part = (y - y0) * 256 / (y1 > y0 ? y1 - y0 : 1);
        kit_pairs(kit_row(y), CART_W / 2, kit_shade(top, bottom, part, y & 1 ? 224 : 32) | kit_shade(top, bottom, part, y & 1 ? 96 : 160) << 16);
    }
}
static int kit_ink(char c)                                               /* -1: nothing */
{
    static const uint16_t colours[26] = {
        ['a' - 'a'] = KIT_RGB(136, 140, 148), ['b' - 'a'] = KIT_RGB(56, 104, 216), ['c' - 'a'] = KIT_RGB(128, 208, 248), ['d' - 'a'] = KIT_RGB(64, 68, 80),
        ['e' - 'a'] = KIT_RGB(32, 96, 56), ['g' - 'a'] = KIT_RGB(88, 184, 72), ['h' - 'a'] = KIT_RGB(232, 200, 144), ['k' - 'a'] = KIT_RGB(16, 16, 24),
        ['m' - 'a'] = KIT_RGB(248, 136, 184), ['n' - 'a'] = KIT_RGB(24, 32, 80), ['o' - 'a'] = KIT_RGB(240, 136, 40), ['p' - 'a'] = KIT_RGB(136, 80, 184),
        ['r' - 'a'] = KIT_RGB(216, 56, 56), ['s' - 'a'] = KIT_RGB(200, 204, 212), ['t' - 'a'] = KIT_RGB(40, 160, 152), ['u' - 'a'] = KIT_RGB(128, 80, 48),
        ['w' - 'a'] = KIT_RGB(255, 255, 255), ['y' - 'a'] = KIT_RGB(248, 216, 72) };
    if (c >= '0' && c <= '9') return kit_paint[c - '0'];
    return c >= 'a' && c <= 'z' && colours[c - 'a'] ? colours[c - 'a'] : -1;
}
/* A picture made of letters, `wide` of them in each row. size 2 makes every dot 2 x 2. flip: looking the other way. */
static void kit_art(int x, int y, const char *dots, int wide, int size, int flip)
{
    for (; *dots; y += size, dots += wide)
        for (int i = 0; i < wide; i++) {
            if (!dots[i]) return;                                        /* the last row is too short */
            int c = kit_ink(dots[i]), at = x + (flip ? wide - 1 - i : i) * size;
            if (c >= 0) for (int j = 0; j < size; j++) kit_span(at, at + size - 1, y + j, (unsigned)c);
        }
}
#ifdef KIT_ASSETS_H
/* A PNG picture ("pictures" in the game's CART block). frame: 0 for the first. Returns 0 if it could not be read: draw something simpler. */
static int kit_picture(unsigned asset, int frame, int x, int y, int flip)
{
    const uint16_t *p = kit_get(asset);
    if (!p) return 0;
    int w = p[0], h = p[1];
    if (frame < 0 || frame >= p[2]) frame = 0;
    p += 4 + frame * w * h;
    for (int j = 0; j < h; j++, p += w) {
        if ((unsigned)(y + j) >= CART_H) continue;
        uint16_t *to = kit_row(y + j);
        int from = x < 0 ? -x : 0, end = x + w > CART_W ? CART_W - x : w;
        for (int i = from; i < end; i++) {
            unsigned c = p[flip ? w - 1 - i : i];
            if (c != KIT_CLEAR) to[(x + i) ^ 1] = (uint16_t)c;
        }
    }
    return 1;
}
/* A PNG of the whole screen ("backdrops"). It is read from the card each time, which takes about a fifth of a second:
 * draw it when the scene changes, and only the rows you need after that. */
static int kit_backdrop(unsigned asset, int top, int bottom)
{
    static uint16_t strip[CART_W * 16];
    int good = 1;
    for (int s = top / 16; s <= bottom / 16 && s < CART_H / 16; s++) {
        if (!kit_load(asset + (unsigned)s, strip, sizeof strip)) { good = 0; continue; }
        for (int y = s * 16; y < s * 16 + 16; y++) {
            if (y < top || y > bottom) continue;
            uint16_t *to = kit_row(y);
            for (int x = 0; x < CART_W; x++) to[x ^ 1] = strip[(y & 15) * CART_W + x];
        }
    }
    return good;
}
#endif
#endif
