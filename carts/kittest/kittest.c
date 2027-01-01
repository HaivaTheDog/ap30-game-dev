/* Kit Test: shows on a real AP30 what a computer can't.
 * Left and right turn the pages. The last one has all results, for one photo. */
#include "cart.h"
#include "assets.h"
#define KIT_RING 512
#include "kit_load.h"
#include "kit_text.h"
#include "kit_save.h"
enum { SCREEN, LOADING, SAVES, TEXT, BUTTONS, RESULTS, PAGES };
enum { HIGH = 190, INK = 0xff9b, DIM = 0x94b2, GOLD = 0xfe49, GOOD = 0x6f2d, BAD = 0xfb0c, PAPER = 0x10c4, TOPS = 0x21d1 };
static const char *const names[] = { "1  Screen", "2  Loading", "3  Saves", "4  Text", "5  Buttons", "6  Results" };
static unsigned page, whole;                                     /* whole: the page must be drawn anew */
static struct { uint8_t kit, seen, tried, spare; uint32_t count; } kept;
static unsigned found, asked, answer;                            /* found: the count at the start; asked: to look whether it was kept */
/* Screen */
static const uint8_t gaps[] = { 0, 2, 4, 6, 8, 10, 14, 20 };     /* ticks between the two parts; 0: both in one picture */
enum { GAPS = sizeof gaps, LULL = 60 };
static unsigned gap, phase, sent, turns, watched, due;                    /* due: which part draw() sends: 1 the upper, 2 the foot, 3 both */
/* Loading */
static uint32_t pool[1024];
static unsigned tests, wrong, refused, luck = 1, bytes_read;
static struct { uint32_t at, from, bytes; } first;               /* the first wrong read: asked for, and where it really came from */
/* Buttons */
static unsigned button_now, how_now, slowest, loud, last;

static void fill(int x, int y, int w, int h, unsigned c) { AP30->fill(x, y, x + w - 1, y + h - 1, c); }
static void line(int y, const char *what, unsigned n, unsigned ink)
{
    char s[12];
    kit_text(24, y, 190, what, INK, CART_TEXT_LEFT);
    kit_text(192, y, 271, kit_number(s, n), ink, CART_TEXT_RIGHT);
}
static void top_bar(void)
{
    fill(0, 0, CART_W, 30, TOPS);
    kit_text(30, 10, 265, names[page], INK, CART_TEXT_CENTRE);
}
static void foot(void)
{
    static const char *const hints[] = { "Up, down: pause    A: I saw it", "", "A: save    B: leave", "B: leave", "B (tap): leave", "B: leave" };
    fill(0, HIGH, CART_W, CART_H - HIGH, page == SCREEN ? turns & 1 ? 0x2b25 : 0x3ba7 : PAPER);
    kit_text(24, 198, 271, page == SCREEN ? "This green belongs down here" : hints[page], INK, CART_TEXT_CENTRE);
    kit_text(24, 216, 271, page == SCREEN ? hints[0] : "Left, right: next page", page == SCREEN ? INK : DIM, CART_TEXT_CENTRE);
}
static void gap_list(int y)
{
    for (unsigned i = 0; i < GAPS; i++) {
        char s[12];
        int x = 24 + 31 * (int)i;
        if (i == gap && page == SCREEN) fill(x, y - 3, 30, 30, 0x31a8);
        kit_text(x, y, x + 29, i ? kit_number(s, gaps[i]) : "one", i == gap && page == SCREEN ? GOLD : INK, CART_TEXT_CENTRE);
        kit_text(x, y + 13, x + 29, kept.seen >> i & 1 ? "BAD" : kept.tried >> i & 1 ? "ok" : "-", kept.seen >> i & 1 ? BAD : kept.tried >> i & 1 ? GOOD : DIM, CART_TEXT_CENTRE);
    }
}
static void body(void)
{
    char s[12];
    fill(0, 30, CART_W, HIGH - 30, PAPER);
    if (page == SCREEN) {
        kit_paragraph(24, 38, 271, 90, "Watch the blue bar at the very top. Does green flash there, or stay? Then press A. Look at each pause for a few seconds.", INK, 17);
        gap_list(104);
        fill(24 + (int)(turns * 16 % 232), 156, 16, 16, GOLD);
    } else if (page == LOADING) {
        line(40, "Reads", tests, INK);
        line(56, "Wrong", wrong, wrong ? BAD : GOOD);
        line(72, "Refused", refused, refused ? GOLD : GOOD);
        line(88, "KB read", bytes_read / 1024, INK);
        kit_text(24, 108, 271, AP30->music() == CART_MUSIC ? "Music plays" : "No music. Try it with music, too", DIM, CART_TEXT_LEFT);
        const char *note = kit_get(A_NOTE);
        kit_text(24, 124, 271, note ? note : "The checked text didn't come", note ? GOOD : BAD, CART_TEXT_LEFT);
        if (wrong) {
            line(144, "First wrong: asked for", first.at, BAD);
            line(160, first.from == ~0u ? "came from nowhere, bytes" : "came from", first.from == ~0u ? first.bytes : first.from, BAD);
        }
    } else if (page == SAVES) {
        line(40, "Saved so far", kept.count, INK);
        line(56, "Found at the start", found, found ? GOOD : DIM);
        kit_text(24, 76, 271, answer == 1 ? "Kept" : answer == 2 ? "NOT kept" : AP30->version > 1 ? "Press A to save" : "This firmware has no saves", answer == 2 ? BAD : GOOD, CART_TEXT_LEFT);
        kit_paragraph(24, 100, 271, 180, "Press A a few times, switch the player off and on and come back. The second number must then be the first one you saw.", INK, 17);
    } else if (page == TEXT) {
        static const char *const words[] = { "Short", "Hold A for a hint", "The badger went home and slept", "WWWWWWWWWWWWWWWWWWWW" };
        for (int i = 0; i < 4; i++) {
            fill(24, 38 + 19 * i, 92, 18, 0x31a8);
            kit_text(26, 39 + 19 * i, 113, words[i], INK, (unsigned)i % 3);
        }
        fill(130, 38, 142, 70, 0x31a8);
        kit_paragraph(132, 40, 269, 105, "Long words break only when they must: Donaudampfschifffahrtsgesellschaft. Then it goes on and on until there is no more room in here at all.", INK, 17);
        AP30->font(1); kit_font = 1;
        fill(24, 118, 200, 16, 0x31a8);
        kit_text(26, 120, 221, "Small letters are measured, too, in this box here", INK, CART_TEXT_CENTRE);
        AP30->font(2); kit_font = 2;
        kit_paragraph(24, 148, 271, 188, "No letter may touch the edge of its box or go beyond it.", DIM, 17);
    } else if (page == BUTTONS) {
        static const char *const how[] = { "-", "press", "hold", "repeat", "tap", "let go" };
        static const struct { uint16_t b; const char *n; } b[] = { { 4, "Right" }, { 8, "Left" }, { 16, "Up" }, { 32, "Down" }, { 64, "B" }, { 128, "A" }, { 256, "Start" } };
        const char *n = "-";
        for (unsigned i = 0; i < 7; i++) if (b[i].b == button_now) n = b[i].n;
        kit_text(24, 40, 150, "Button", INK, CART_TEXT_LEFT); kit_text(152, 40, 271, n, GOLD, CART_TEXT_RIGHT);
        kit_text(24, 56, 150, "What it did", INK, CART_TEXT_LEFT); kit_text(152, 56, 271, how[how_now < 6 ? how_now : 0], GOLD, CART_TEXT_RIGHT);
        line(72, "Longest wait, in ticks", slowest, slowest > 20 ? GOLD : GOOD);
        line(88, "Music level", loud, INK);
        fill(24, 108, 248, 8, 0x31a8); fill(24, 108, 1 + (int)loud * 247 / 255, 8, GOLD);
        kit_paragraph(24, 128, 271, 188, "Hold right or left here to see hold and repeat; a short press turns the page.", DIM, 17);
    } else {
        kit_text(24, 38, 271, "Pauses on the screen page:", INK, CART_TEXT_LEFT);
        gap_list(54);
        line(88, "Reads", tests, INK);
        line(103, "Wrong", wrong, wrong ? BAD : GOOD);
        line(118, "Refused", refused, refused ? GOLD : GOOD);
        line(133, "Found in the save", found, INK);
        line(148, "Longest wait, in ticks", slowest, INK);
        kit_text(24, 166, 190, "Kit Test 0.2, functions", INK, CART_TEXT_LEFT); kit_text(192, 166, 271, kit_number(s, AP30->version), INK, CART_TEXT_RIGHT);
    }
}
/* One read from anywhere in the field, and each word is looked at. */
static void try_read(void)
{
    static const uint16_t sizes[] = { 4, 60, 256, 512, 2048, 4096 };
    luck ^= luck << 13; luck ^= luck >> 17; luck ^= luck << 5;
    unsigned bytes = sizes[luck % 6], at = (luck >> 8) % ((kit_assets[A_FIELD].bytes - bytes) / 4 + 1) * 4;
    for (unsigned i = 0; i < bytes / 4; i++) pool[i] = 0;
    tests++;
    if (AP30->read(kit_assets[A_FIELD].at + at, pool, bytes) != bytes) { refused++; return; }
    bytes_read += bytes;
    for (unsigned i = 0; i < bytes / 4; i++) {
        unsigned from = (pool[i] - 0x3c6ef372u) * 0x0e8b2f51u;       /* undoes what assets.py did; tools/check.py checks the number */
        if (from == at / 4 + i) continue;
        if (!wrong++) { first.at = at + 4 * i; first.bytes = pool[i]; first.from = from < kit_assets[A_FIELD].bytes / 4 ? 4 * from : ~0u; }
        return;
    }
}
static void turn_to(unsigned to)
{
    if (page == SCREEN) kit_keep(&kept, sizeof kept, 1);         /* which pauses were looked at */
    watched = 0;
    page = to;
    whole = 1;
    phase = 0;
    AP30->redraw(0);
}
static void start(void)
{
    found = kit_recall(&kept, sizeof kept, 1) ? kept.count : 0;
    luck = AP30->ticks() | 1;
    last = AP30->ticks();
    whole = 1;
}
static void tick(unsigned passed)
{
    unsigned now = AP30->ticks();
    static unsigned waited;
    waited += passed;
    if (passed > slowest && now - last < 1000) slowest = passed;
    last = now;
    if (asked) {
        static uint8_t back[sizeof kept];
        asked = 0;
        answer = AP30->load(back, sizeof back) == sizeof back && kit_sum(back, sizeof back) == kit_sum(&kept, sizeof kept) ? 1 : 2;
        whole = 1;
    }
    if (whole) { AP30->redraw(0); return; }
    if (page == SCREEN) {
        unsigned rest = now - sent;
        if (!phase && rest >= LULL) { turns++; if (++watched == 5) kept.tried |= (uint8_t)(1u << gap); due = gap ? 1 : 3; phase = gap ? 1 : 0; }
        else if (phase == 1 && rest >= gaps[gap]) { due = 2; phase = 2; }
        else if (phase == 2 && rest >= gaps[gap]) { due = 1; phase = 0; }
        if (due) AP30->redraw(0);
        return;
    }
    if (page == LOADING) try_read();
    if (page == BUTTONS) {
        int16_t s[64];
        unsigned n = 2 * AP30->sound(s, 32), most = 0;
        for (unsigned i = 0; i < n; i++) { unsigned v = (unsigned)(s[i] < 0 ? -s[i] : s[i]); if (v > most) most = v; }
        most /= 129;
        loud = most > loud ? most : loud * 7 / 8;
    }
    if (waited >= 20 && (page == LOADING || page == BUTTONS)) { waited = 0; due = 1; AP30->redraw(0); }
}
static void draw(int all)
{
    unsigned parts = all || whole ? 3 : due;
    whole = due = 0;
    if (parts & 1) { top_bar(); body(); }
    if (parts & 2) foot();
    if (parts) sent = AP30->ticks();
    if (parts == 3) AP30->show(0, CART_H - 1);
    else if (parts == 1) AP30->show(0, HIGH - 1);
    else if (parts == 2) AP30->show(HIGH, CART_H - 1);
    else AP30->show(1, 0);                                       /* nothing */
}
static int key(unsigned button, unsigned how)
{
    button_now = button; how_now = how;
    if (button == CART_LEFT || button == CART_RIGHT) {
        /* On the buttons' page a hold is shown, and only a tap turns. */
        static unsigned turned;                                  /* letting go of the press that led here is no tap */
        if (how == CART_PRESS) turned = 0;
        if (!turned && how == (page == BUTTONS ? CART_TAP : CART_PRESS)) turned = 1, turn_to((page + (button == CART_RIGHT ? 1 : PAGES - 1)) % PAGES);
        return 1;
    }
    if (button == CART_B) return 0;
    if (how != CART_PRESS) return 1;
    if (page == SCREEN && (button == CART_UP || button == CART_DOWN)) {
        gap = (gap + (button == CART_UP ? 1 : GAPS - 1)) % GAPS;
        whole = 1; phase = watched = 0;
    } else if (page == SCREEN && button == CART_A) {
        kept.seen ^= (uint8_t)(1u << gap);
        kit_keep(&kept, sizeof kept, 1);
        whole = 1; phase = 0;
    } else if (page == SAVES && button == CART_A) {
        kept.count++;
        answer = 0;
        asked = (unsigned)kit_keep(&kept, sizeof kept, 1);
        whole = 1;
    }
    if (whole) AP30->redraw(0);
    return 1;
}
CART = { start, tick, draw, key, 0 };
