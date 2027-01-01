/* For tools/check.py only: measures every letter as a game does (kit_text.h). */
#include "kit.h"
uint8_t found[2][95]; int done;
static void start(void) { AP30->redraw(1); }
static void draw(int all)
{
    (void)all;
    for (int font = 1; font < 3; font++) {
        kit_letters((unsigned)font);
        for (int i = 0; i < 95; i++) found[font == 2][i] = (uint8_t)kit_letter((char)(32 + i));
    }
    done = 1;
}
CART = { start, 0, draw, 0, 0 };
