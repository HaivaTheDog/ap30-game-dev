/* The toolkit by itself, on this computer: a card that lies, and text in boxes of every size. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "cart.h"
#undef AP30
static uint8_t card[70000]; static int bad, big, dead, calls; static uint32_t clock_;
static unsigned rd(uint32_t at, void *to, unsigned n)
{ calls++; if (dead) return 0; memcpy(to, card + at, n); if (bad > 0 || (big && n > 2048)) { bad--; ((uint8_t *)to)[n / 2] ^= 64; } return n; }
static uint32_t ticks(void) { return clock_; }
static uint8_t kept_[120]; static unsigned kept_n;
static unsigned ld(void *to, unsigned n) { if (n > kept_n) n = kept_n; memcpy(to, kept_, n); return kept_n; }
static unsigned sv(const void *from, unsigned n) { memcpy(kept_, from, n); return kept_n = n; }
static int bx0, by0, bx1, by1, texts; static char seen[4000]; static unsigned font_;
static void tx(int x, int y, int x1, const char *s, unsigned c, unsigned align);
static ap30_t host = { .version = 2, .read = rd, .ticks = ticks, .load = ld, .save = sv, .text = tx };
#define AP30 (&host)
#define KIT_ON_HOST
#define KIT_ASSETS_H
enum { A_0, A_1, A_2, A_3, A_4, A_5, A_6, A_7, KIT_ASSETS = 8 };
static struct { uint32_t at, bytes, sum; } kit_assets[KIT_ASSETS];
#define KIT_RING 3000
#include "kit_load.h"
#include "kit_text.h"
#include "kit_save.h"
static void tx(int x, int y, int x1, const char *s, unsigned c, unsigned align)
{
    (void)c; (void)x1; texts++;
    assert(align == CART_TEXT_LEFT && strlen(s) && strlen(s) <= KIT_LINE);
    if (x < bx0 || x + kit_width(s) - 1 > bx1 || y < by0 || y + (int)kit_height() - 1 > by1) { printf("out of the box: '%s' at %d,%d in %d-%d %d-%d\n", s, x, y, bx0, bx1, by0, by1); assert(0); }
    strcat(seen, s); font_ = c;
}
static unsigned luck = 7;
static unsigned roll(unsigned n) { luck ^= luck << 13; luck ^= luck >> 17; luck ^= luck << 5; return luck % n; }
int main(void)
{
    static uint8_t to[60000];
    for (unsigned i = 0; i < sizeof card; i++) card[i] = (uint8_t)(i * 73 ^ i >> 7);
    unsigned sizes[] = { 1, 256, 8881, 48544 };
    for (int k = 0; k < 4; k++) {
        unsigned n = sizes[k]; uint32_t sum = kit_sum(card + 300, n);
        for (int b = 0; b < 4; b++) { bad = b; memset(to, 0, n); assert(kit_read(300, to, n, sum) == (n > 2048 || b < 4) && !memcmp(to, card + 300, n)); }
        bad = 0; big = 1; assert(kit_read(300, to, n, sum) && !memcmp(to, card + 300, n)); big = 0;
        bad = 1 << 30; assert(!kit_read(300, to, n, sum)); bad = 0;
        dead = 1; calls = 0; assert(!kit_read(300, to, n, sum) && calls == 1); dead = 0;
    }
    /* The ring: whatever is asked for, in any order, with a bad card in between, is right or 0. */
    unsigned at = 0, none = 0;
    for (int i = 0; i < KIT_ASSETS; i++) { unsigned n = i == 7 ? 3001 : 300 + 211 * (unsigned)i; kit_assets[i].at = at; kit_assets[i].bytes = n; kit_assets[i].sum = kit_sum(card + at, n); at += (n + 3) & ~3u; }
    assert(!kit_load(A_0, to, 299) && kit_load(A_0, to, 300) && !kit_load(99, to, 9999));
    for (int i = 0; i < 200000; i++) {
        unsigned a = roll(9); clock_ += roll(3); dead = i % 1000 > 900; bad = i % 777 == 0 ? 4 : 0;
        const void *p = kit_get(a);
        if (!p) { none++; assert(a > 6 || dead || kit_sulk[a]); continue; }
        assert(a < 7 && (const uint8_t *)p >= kit_ring && (const uint8_t *)p + kit_assets[a].bytes <= kit_ring + KIT_RING && !memcmp(p, card + kit_assets[a].at, kit_assets[a].bytes));
    }
    assert(none < 120000); dead = bad = 0;
    clock_ += 100; assert(kit_get(A_1)); calls = 0; assert(kit_get(A_1) && !calls);      /* kept: not read again */
    /* Text. */
    for (int i = 0; i < 300000; i++) {
        char s[120]; unsigned n = roll(119); for (unsigned k = 0; k < n; k++) s[k] = (char)(roll(6) ? 33 + roll(94) : ' '); s[n] = 0;
        kit_font = 1 + roll(2); bx0 = (int)roll(250); bx1 = bx0 + (int)roll(295 - (unsigned)bx0); by0 = (int)roll(200); by1 = by0 + (int)roll(40);
        seen[0] = 0; by1 = by0 + 15; kit_text(bx0, by0, bx1, s, 1, roll(3));
        if (kit_width(s) <= bx1 - bx0 + 1 && n <= KIT_LINE) assert(!strcmp(seen, s)); else assert(!seen[0] || !strcmp(seen + strlen(seen) - 3, "..."));
        /* A paragraph loses nothing but spaces, and always ends. */
        by1 = by0 + (int)roll(200); if (roll(2) && n > 9) s[n / 2] = '\n'; seen[0] = 0;
        const char *rest = kit_paragraph(bx0, by0, bx1, by1, s, 1, 12 + roll(9)); char a[200] = "", *q = a;
        for (const char *p = s; p < rest; p++) if (*p != ' ' && *p != '\n') *q++ = *p;
        *q = 0; q = seen; for (const char *p = seen; *p; p++) if (*p != ' ') *q++ = *p;
        *q = 0; assert(rest >= s && rest <= s + n && !strcmp(a, seen));
    }
    kit_font = 2; bx0 = 0; bx1 = 295; by0 = 0; by1 = 239; seen[0] = 0;
    assert(!*kit_paragraph(0, 0, 295, 100, "one two", 1, 14) && !strcmp(seen, "one two"));
    char b[12]; assert(!strcmp(kit_number(b, 0), "0") && !strcmp(kit_number(b, 4294967295u), "4294967295"));
    /* Saves: an older, shorter one is read and the rest is 0; another number or none is not. */
    struct { uint8_t kit, a, b, c; } v1 = { 0, 5, 6, 7 }, w1; struct { uint8_t kit, a, b, c, d[8]; } v2;
    assert(!kit_recall(&v2, sizeof v2, 1) && kit_keep(&v1, sizeof v1, 1));
    memset(&v2, 255, sizeof v2); assert(kit_recall(&v2, sizeof v2, 1) == 4 && v2.a == 5 && v2.c == 7 && !v2.d[0] && !v2.d[7]);
    assert(!kit_recall(&v2, sizeof v2, 2) && !v2.a);
    assert(kit_keep(&v2, sizeof v2, 1) && !kit_recall(&w1, sizeof w1, 1) && !w1.a);       /* a newer game's save isn't half read */
    static uint8_t much[121]; assert(!kit_keep(much, 121, 1)); host.version = 1; assert(!kit_keep(&v1, 4, 1) && !kit_recall(&v1, 4, 1));
    puts("Toolkit: bad reads are read again or refused, the ring is always right, 600,000 texts stay in their boxes, older saves are read");
    return 0;
}
