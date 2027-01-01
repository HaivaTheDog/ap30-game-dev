#ifndef AP30_MENU_STYLE_H
#define AP30_MENU_STYLE_H

#ifndef MENU_FOCUS
#define MENU_FOCUS TH_SEL_BG
#define MENU_BAND TH_SEL_BG
#define MENU_EDGE TH_BORDER
#endif

/* Rows of a picture in the firmware. The Cart Player has its own way. */
#ifndef MENU_DRAW
#define MENU_DRAW ((void (*)(unsigned,int,int,int,int))(FWA_draw_image|1))
#endif

/* RGB565 from the Moonrise selector and the twilight sky. */
#ifdef MENU_IMAGE
#define MENU_INK 0x08e5u
#define MENU_RIM 0x19c9u
#define MENU_PAPER 0xff7au
#else
#define MENU_INK 0x0883u
#define MENU_RIM 0x10c5u
#define MENU_PAPER 0xffffu
#endif

/* A box with rounded corners, between x and its mirror image. Each hex digit
 * of steps is how far one row steps in, from the top and from the bottom. */
static __attribute__((minsize,noinline)) void menu_round(int y, int h, int x, unsigned steps, unsigned colour)
{
    FW_COLOUR=colour;
    for (int r=0;r<h;r++) {
        int e=r<h-1-r?r:h-1-r, in=x+(e<8?steps>>4*e&15:0);
        fw_fill_rect(in,y+r,295-in,y+r);
    }
}

/* Shared stock Library treatment. */
static __attribute__((minsize,noinline)) void menu_box(int y, int h, unsigned fill, unsigned rim)
{
    menu_round(y,h,21,0x122346,rim);
    menu_round(y+1,h-2,22,0x12235,fill);
}

/* Two LCD pixels per dot. Only the four top-level lists carry symbols. */
static __attribute__((minsize,noinline)) void menu_symbol(int y, int selected, const unsigned char rows[8])
{
    FW_COLOUR = selected ? TH_ACCENT : 0x7df4;
    for (int r = 0; r < 8; ++r)
        for (int x = 0; x < 8; ++x)
            if (rows[r] & (128 >> x))
                fw_fill_rect(37+x*2, y+r*2, 38+x*2, y+r*2+1);
}

static __attribute__((minsize,noinline)) void menu_row_draw(int y, int h, int selected)
{
    menu_box(y,h,selected?MENU_FOCUS:MENU_INK,selected?TH_ACCENT:MENU_RIM);
    int mid=y+h/2;
    if (selected) {
        FW_COLOUR=TH_ACCENT;      /* no marker at the left (user, 2026-12-30) */
        for (int j=-4;j<=4;j++) {
            int x=266-(j<0?-j:j);
            fw_fill_rect(x,mid+j,x+2,mid+j);
        }
    }
}

/* Main lists have up to five rows. Return the top of a 16-pixel label. */
static inline int menu_item_row(int index, int selected)
{
    int y=46+36*index;
    menu_row_draw(y,32,selected);
    return y+8;
}

/* The same for lists of six. */
static inline int menu_item_row6(int index, int selected)
{
    int y=44+30*index;
    menu_row_draw(y,27,selected);
    return y+5;
}

static inline void menu_footer(int y)
{
#ifdef FOOTER_IMAGE
    MENU_DRAW(FOOTER_IMAGE,0,y-FOOTER_TOP,FOOTER_TOP,FOOTER_HEIGHT);
#else
    (void)y;
#endif
}

/* A pill: square ends would be under the glass's round corners. */
static __attribute__((minsize,noinline)) void menu_header(int y)
{
#ifdef MENU_IMAGE
    /* The native strip call updates the LCD window. Only the title bar's
     * own RGB565 rows (tools/moonrise_ui.py HEADER_TOP) are read. */
    MENU_DRAW(MENU_IMAGE,0,y-MENU_TOP,MENU_TOP,MENU_HEIGHT);
#else
    menu_round(y,24,25,0x11234569,MENU_EDGE);
    menu_round(y+1,22,26,0x1123458,MENU_BAND);
    y+=12;
    for (int i=0;i<6;i++) {
        int x=31+4*i, h=0x264863>>4*i&15;
        FW_COLOUR=i==2?0xffff:TH_ACCENT;
        fw_fill_rect(x,y-h,x+2,y+h);
        fw_fill_rect(293-x,y-h,295-x,y+h);
    }
#endif
}
#endif
