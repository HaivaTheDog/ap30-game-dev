/* The game cart interface, version 3.
 *
 * A cart is one file, NAME.GAM, in the GAMES folder of the player's own
 * storage or the SD card. The Game menu lists it, and games/cart_host.c loads
 * it, checks it and runs it. tools/cart.py builds one (docs/carts.md).
 *
 * A cart uses nothing of the player but the functions in ap30_t, so it goes
 * on working when the firmware changes. Functions are only ever added at the
 * end, with a higher CART_API; none is moved or changed.
 *
 * There is nothing to stop a cart from writing where it shouldn't. A bad one
 * can freeze the player (hold Power to switch it off), so keep to your own
 * memory, the screen and these functions. */
#ifndef AP30_CART_H
#define AP30_CART_H
#include <stdint.h>

#define CART_FORMAT 1          /* the file's layout */
#define CART_API    3          /* this list of functions */

/* Where a cart runs. Its code and constants have 32 KB, and its variables
 * 73 KB. While music plays the rest of the memory belongs to the player. */
#define CART_CODE      0x03081a94u
#define CART_CODE_END  0x03089a94u
#define CART_DATA      0x03025ba4u
#define CART_DATA_END  0x03038128u

/* The screen: 296 x 240, RGB565. Rows 0-189 are in one block of memory and
 * 190-239 in another, and each pair of pixels is swapped: the pixel at x is
 * at row[x ^ 1]. The glass has round corners, so keep text 20 pixels from the
 * sides near the top and bottom (tools/glass.py). */
enum { CART_W = 296, CART_H = 240, CART_SPLIT = 190 };
#define CART_FB_A 0x030066c8u
#define CART_FB_B 0x03070220u
static inline __attribute__((always_inline)) uint16_t *cart_row(unsigned y)
{
    return y < CART_SPLIT ? (uint16_t *)CART_FB_A + y * CART_W : (uint16_t *)CART_FB_B + (y - CART_SPLIT) * CART_W;
}

/* Buttons, and what happened to one. */
enum { CART_RIGHT = 4, CART_LEFT = 8, CART_UP = 0x10, CART_DOWN = 0x20, CART_B = 0x40, CART_A = 0x80,
       CART_START = 0x100, CART_VOLUME_DOWN = 0x200, CART_VOLUME_UP = 0x400 };
enum { CART_PRESS = 1, CART_HOLD = 2, CART_REPEAT = 3, CART_TAP = 4 };   /* TAP: let go after a short press */

/* Colours, following Settings -> Display -> Appearance. */
enum { CART_ACCENT, CART_BRIGHT, CART_MID, CART_DIM, CART_FOCUS, CART_INK, CART_PAPER, CART_RIM };
/* Text: from x, ending at x1, or centred between them. */
enum { CART_TEXT_LEFT, CART_TEXT_RIGHT, CART_TEXT_CENTRE };
enum { CART_SAVE = 120, CART_GIVE = 64, CART_PARTS = 31 };
enum { CART_NO_MUSIC, CART_MUSIC, CART_MUSIC_PAUSED };

typedef struct { uint8_t hour, minute, second, unused; uint16_t year; uint8_t month, day; } cart_clock_t;

typedef struct {
    uint32_t version;                            /* CART_API of this firmware */
    /* Drawing. Call these from draw(). */
    void (*fill)(int x0, int y0, int x1, int y1, unsigned colour);       /* both corners included */
    void (*text)(int x, int y, int x1, const char *s, unsigned colour, unsigned align);
    unsigned (*font)(unsigned font);             /* 2: 16 pixels high, as draw() starts; 1: 12. Returns the old one */
    void (*header)(void);                        /* the menus' title bar; its text goes at y 17 */
    int (*item)(int index, int selected);        /* a menu row, 0-4; returns the y of its text */
    unsigned (*colour)(unsigned which);
    void (*show)(int top, int bottom);           /* only these rows changed; otherwise all are sent */
    void (*redraw)(int all);                     /* ask for draw(all) */
    /* Time. A tick is 10 ms. */
    uint32_t (*ticks)(void);
    void (*clock)(cart_clock_t *now);            /* check it: it may never have been set */
    int (*dark)(void);                           /* the screen is off */
    /* Music. A cart can hear it, and has no sound of its own. */
    unsigned (*music)(void);
    unsigned (*sound)(int16_t *stereo, unsigned pairs);   /* up to 32 samples, left and right; returns how many */
    /* The cart's own extra data (pictures, levels), read from its file.
       Returns the bytes read: 0 if the music is on the other drive. */
    unsigned (*read)(uint32_t at, void *to, unsigned bytes);
    void (*leave)(void);                         /* back to the Game menu; call it from key() */
    /* For Cove: the dolphin and the listening time the firmware counts
       (dolphin/shared.h), kept in AP30CFG.BIN (copy 0) and AP30DOL.BIN (1). */
    void *record;
    unsigned (*record_read)(unsigned copy, void *to, unsigned bytes);
    void (*record_save)(void);                   /* does nothing while music plays */
    /* From version 2. The cart's own save, up to CART_SAVE bytes, which stays
       when the player is switched off. load() returns the bytes there are, 0
       for none. save() may be called at any time, also while music plays: it is
       written when your function returns, if anything in it changed. Save when
       something was achieved, not all the time: storage wears.
       To run on older firmware too, put "api": 1 in cart.json and look at
       AP30->version before you call these. */
    unsigned (*load)(void *to, unsigned bytes);
    unsigned (*save)(const void *from, unsigned bytes);
    /* From version 3. A big game can be made of parts, each with all of the
       room for code and variables ("parts" in cart.json). part() asks for part
       n: 0 is the one the file starts with. This one goes on until the function
       you call it from returns, and may be drawn once more, for a picture to
       look at while the next one loads. Then its stop() is called, the next
       part's code takes its place, all variables are zero, and start() runs.
       Up to CART_GIVE bytes go along, and given() has them there; it returns 0
       in a game that has just been opened. The save and the extra data belong
       to all parts. part() returns 1, or 0 if there is no such part. */
    unsigned (*part)(unsigned n, const void *give, unsigned bytes);
    unsigned (*given)(void *to, unsigned bytes);
} ap30_t;
#define AP30 ((const ap30_t *)CART_CODE_END)

/* What a cart provides, as `CART = { ... };`. Any but start may be 0. */
typedef struct {
    void (*start)(void);
    void (*tick)(unsigned passed);               /* every 20 ms or so; passed is in ticks */
    void (*draw)(int all);                       /* after redraw(); all: the whole screen must be drawn */
    /* Volume and a tap of Start (pause) are dealt with already, and holding
       Select always goes Home. A tap of B leaves, unless this returns 1. */
    int (*key)(unsigned button, unsigned how);
    void (*stop)(void);                          /* leaving, or the player is switching off */
} cart_t;
#define CART __attribute__((section(".cart"), used)) const cart_t cart

/* The first 512 bytes of the file. The code follows, then the data (each
 * padded to 4 bytes), and the extra data at the next multiple of 512. Behind it
 * tools/cart.py leaves "NAME", a length and the address and name of each
 * function. The player ignores them; the Cart Player uses them in its reports.
 *
 * A cart with parts has them in its extra data: `parts` words at `parts_at`,
 * each the place of a part there. A part is a header, code and data like the
 * file's own, with the same name, and nothing in extra, parts and parts_at. */
enum { CART_IN_DARK = 1 };                       /* tick() goes on while the screen is off */
typedef struct {
    char magic[8];                               /* "AP30CART" */
    uint16_t format, api, flags, unused0;
    uint32_t code, data, bss, extra;             /* sizes in bytes */
    uint32_t crc, extra_crc;                     /* CRC-32 of code and data; of the extra data (checked by tools/cart.py) */
    uint32_t parts, parts_at;                    /* from version 3: how many, and where their list is in the extra data */
    uint8_t unused1[16];
    char name[24], version[12], author[28];      /* ASCII, ending in 0 */
    uint8_t icon[8];                             /* 8 x 8 dots, the left one in the top bit */
    uint8_t unused2[372];
    uint32_t head_crc;                           /* CRC-32 of everything above */
} cart_head_t;
_Static_assert(sizeof(cart_head_t) == 512, "one sector");
#endif
