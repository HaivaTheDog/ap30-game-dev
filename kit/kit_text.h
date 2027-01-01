/* Text that stays in its box. The letters' widths are measured on the player
 * itself, the first time each is used: so call these only from draw(). (With
 * the firmware project at hand, tools/kit.py builds their widths in instead.)
 *
 *   kit_text(x0, y, x1, "Hold A for a hint", ink, CART_TEXT_CENTRE)   one line; "..." if it is too long
 *   kit_paragraph(x0, y0, x1, y1, words, ink, 14)                      as many lines as fit; returns what is left
 *
 * Both corners belong to the box. They use the letters of 16 pixels, as
 * draw() starts. kit_letters(1) changes to those of 12, kit_letters(2) back. Go
 * back before draw() ends.
 *
 * Why it matters: the player goes on in a second line when a centred text is too
 * wide. Below row 239 that spoils the whole picture: it lands at the top. */
#ifndef KIT_TEXT_H
#define KIT_TEXT_H
#include "cart.h"
#include "kit_widths.h"
enum { KIT_LINE = 47 };                                                  /* the player draws no more letters at once */
static unsigned kit_font = 2;
static inline void kit_letters(unsigned font) { AP30->font(font); kit_font = font; }
#ifdef KIT_MEASURE
/* Where the last lit dot of these letters is. They are written over a corner of the picture, which is put back. */
static int kit_reach(char a, char b)
{
    enum { X = 100, Y = 100, WIDE = 48, HIGH = 16 };
    static uint16_t kept[HIGH][WIDE];
    char s[3] = { a, b, 0 };
    int last = -1;
    uint16_t *row = cart_row(Y);
    __asm__("" : "+r"(row));
    for (int y = 0; y < HIGH; y++) for (int x = 0; x < WIDE; x++) { kept[y][x] = row[y * CART_W + X + x]; row[y * CART_W + X + x] = 0; }
    AP30->text(X, Y, CART_W - 1, s, 0xffff, CART_TEXT_LEFT);
    for (int y = 0; y < HIGH; y++) for (int x = 0; x < WIDE; x++) {
        if (row[y * CART_W + X + (x ^ 1)] && x > last) last = x;
    }
    for (int y = 0; y < HIGH; y++) for (int x = 0; x < WIDE; x++) row[y * CART_W + X + x] = kept[y][x];
    return last;
}
static int kit_letter(char c)
{
    static uint8_t wide[2][95];                                          /* 1 more than it is; 0: not measured yet */
    unsigned i = (unsigned char)c - 32u;
    if (i > 94) i = '?' - 32;
    uint8_t *w = &wide[kit_font == 1][i];
    if (!*w) {
        int n = kit_reach((char)(i + 32), '|') - kit_reach('|', 0);
        *w = (uint8_t)(1 + (n > 1 && n < 17 ? n : 10));                  /* should it ever not work: a safe guess */
    }
    return *w - 1;
}
#else
static int kit_letter(char c)
{
    unsigned i = (unsigned char)c - 32u;
    if (i > 94) i = '?' - 32;
    return kit_font == 1 ? kit_wide_small[i] : kit_wide_large[i];
}
#endif
static int kit_width(const char *s) { int w = 0; while (*s) w += kit_letter(*s++); return w; }
static unsigned kit_height(void) { return kit_font == 1 ? 12 : 16; }

static void kit_text(int x0, int y, int x1, const char *s, unsigned ink, unsigned align)
{
    char line[KIT_LINE + 1];
    int room = x1 - x0 + 1, w = 0, dots = 3 * kit_letter('.'), safe = 0;
    unsigned n = 0, cut = 0;
    for (; s[n] && n < KIT_LINE; n++) {
        int next = w + kit_letter(s[n]);
        if (next > room) break;
        if (next + dots <= room && n + 1 <= KIT_LINE - 3) { cut = n + 1; safe = next; }
        line[n] = s[n];
        w = next;
    }
    if (s[n]) {
        if (dots > room) return;
        while (cut && line[cut - 1] == ' ') safe -= kit_letter(line[--cut]);
        for (n = cut; n < cut + 3; n++) line[n] = '.';
        w = safe + dots;
    }
    line[n] = 0;
    /* Always from the left: the place is known here, and can't differ. */
    int x = align == CART_TEXT_RIGHT ? x1 + 1 - w : align == CART_TEXT_CENTRE ? x0 + (room - w) / 2 : x0;
    if (n) AP30->text(x, y, x1, line, ink, CART_TEXT_LEFT);
}
/* Breaks between words, and inside one only if it is wider than the box. */
static const char *kit_paragraph(int x0, int y0, int x1, int y1, const char *s, unsigned ink, unsigned step)
{
    for (int y = y0; *s && y + (int)kit_height() - 1 <= y1; y += (int)step) {
        char line[KIT_LINE + 1];
        unsigned n = 0, end = 0;
        int w = 0;
        while (*s == ' ') s++;
        for (; s[n] && s[n] != '\n' && n < KIT_LINE; n++) {
            if (s[n] == ' ') end = n;
            if ((w += kit_letter(s[n])) > x1 - x0 + 1) break;
            line[n] = s[n];
        }
        if (!s[n] || s[n] == '\n' || s[n] == ' ') end = n;               /* all of it, or a word that ends right here */
        else if (!end) end = n;
        if (!end && s[0] != '\n') return s;                              /* not even one letter fits */
        line[end] = 0;
        if (end) AP30->text(x0, y, x1, line, ink, CART_TEXT_LEFT);
        s += end;
        if (*s == '\n') s++; else while (*s == ' ') s++;
    }
    return s;
}
/* A number as text. */
static const char *kit_number(char to[12], unsigned n)
{
    char *p = to + 11;
    *p = 0;
    do *--p = (char)('0' + n % 10); while (n /= 10);
    return p;
}
#endif
