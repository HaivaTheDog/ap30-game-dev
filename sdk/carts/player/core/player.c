/* The AP30 as a game cart sees it, for the Cart Player: the memory a cart may
 * use, the functions of carts/cart.h, and the rules of games/cart_host.c,
 * which this follows. It opens the same .GAM files. What the player can't do
 * is done here: a cart that uses memory that isn't its own, never returns or
 * fills the stack is stopped.
 *
 * Built for the page (WebAssembly) and for the tests (a shared library). It
 * keeps no files and plays no sound itself. */
#include "thumb.h"
#include <stddef.h>
#include "../../cart_save.h"
/* The dolphin's record, laid out as in the firmware. */
#define COVE_CART
#include "../../../dolphin/shared.h"
#undef FWA_persist_ram
#undef ticks
#undef active
#undef playing
#undef flush_idle
#undef shared
#include "assets.h"      /* written by build.py: letters, colours and the title bar */
#define OUT __attribute__((visibility("default"),used))

enum { W=CART_W, H=CART_H, ROW=W*2, FB_A_SIZE=CART_SPLIT*ROW, FB_B_SIZE=(H-CART_SPLIT)*ROW,
       CODE_MAX=CART_CODE_END-CART_CODE, DATA_MAX=CART_DATA_END-CART_DATA,
       STACK_TOP=0x03004000, STACK=4096, RAM=0x0304ff00, RAM_SIZE=0x60, TABLE=CART_CODE_END, CALLS=23,
       TRAPS=0x00f00000, ENTRY_LR=0x00fe0001, FILE_MAX=8<<20, LOGS=64, START_HOLD_TICKS=80,
       RECORD_BYTES=16+offsetof(Shared,fraction) };

static u8 file[FILE_MAX], code[CODE_MAX], data[DATA_MAX], stack[STACK], ram[RAM_SIZE] __attribute__((aligned(4))),
          table[CALLS*4], fb_a[FB_A_SIZE], fb_b[FB_B_SIZE];
static u32 panel[W*H];
static cart_head_t head;
static u32 file_n, ncode, ndata, extra_at, extra_n, parts, parts_at, names_at, names_n;
static u32 next, given_n; static u8 given[CART_GIVE];
static u32 now, budget, used, peak, low_sp, shown;
static cpu_t cpu;
/* The host's own state (games/cart_host.c). */
static u32 on, leaving, all, some, last, beat, font=2, dark, music;
static int show_top, show_bottom;
static u32 start_down, raw_state, start_since, raw_since, raw_last;
static u8 rtc[8];
/* AP30CFG.BIN and AP30DOL.BIN. */
static u8 files[2][512]; static u32 file_there[2], written;
/* The carts' saves, which the player keeps with its settings (carts/cart_save.h). */
static u8 saves[SAVES_SIZE] __attribute__((aligned(4))), kept[SAVE_MAX]; static u32 kept_n, unsaved, saved_n;
static short pcm[2*4096]; static u32 pcm_pairs, level_, bass_;
static struct { s32 number; u32 at; char text[56]; } logs[LOGS]; static u32 log_n;

void *memset(void *d,int c,size_t n){ u8 *p=d; while(n--) *p++=(u8)c; return d; }
void *memcpy(void *d,const void *s,size_t n){ u8 *p=d; const u8 *q=s; while(n--) *p++=*q++; return d; }
typedef struct __attribute__((packed)) { u32 v; } any32;
typedef struct __attribute__((packed)) { u16 v; } any16;
#define U32(p) (((any32 *)(p))->v)
#define U16(p) (((any16 *)(p))->v)
#define record ((Shared *)(ram+16))

static void note(const char *s,s32 number){
    u32 i=log_n++%LOGS, k=0;
    for(;k<55&&s[k];k++) logs[i].text[k]=s[k];
    logs[i].text[k]=0; logs[i].number=number; logs[i].at=now;
}

/* ---- Memory ---- */

/* Where an address of the player's is kept here; 0 where a cart has no business. */
static inline u8 *place(u32 a,u32 n,int write){
    u32 o;
    if((o=a-CART_DATA)<ndata && n<=ndata-o) return data+o;
    if((o=a-CART_FB_A)<FB_A_SIZE && n<=FB_A_SIZE-o) return fb_a+o;
    if((o=a-(STACK_TOP-STACK))<STACK && n<=STACK-o) return stack+o;
    if((o=a-CART_FB_B)<FB_B_SIZE && n<=FB_B_SIZE-o) return fb_b+o;
    if((o=a-RAM)<RAM_SIZE && n<=RAM_SIZE-o) return ram+o;
    if(write) return 0;
    if((o=a-CART_CODE)<ncode && n<=ncode-o) return code+o;
    if((o=a-TABLE)<sizeof table && n<=sizeof table-o) return table+o;
    return 0;
}
static void stop_at(u32 f,u32 a){
    if(cpu.fault) return;
    if((f==F_READ||f==F_WRITE) && a<STACK_TOP-STACK && a>=STACK_TOP-STACK-0x10000) f=F_STACK;
    cpu.fault=f; cpu.at=a;
}
u32 cpu_read(cpu_t *c,u32 a,int n){
    u8 *p=place(a,(u32)n,0); (void)c;
    if(!p){ stop_at(F_READ,a); return 0; }
    return n==4?U32(p):n==2?U16(p):*p;
}
void cpu_write(cpu_t *c,u32 a,u32 v,int n){
    u8 *p=place(a,(u32)n,1); (void)c;
    if(!p){ stop_at(F_WRITE,a); return; }
    if(n==4) U32(p)=v; else if(n==2) U16(p)=(u16)v; else *p=(u8)v;
}
u32 cpu_fetch(cpu_t *c,u32 a){
    u32 o=a-CART_CODE; (void)c;
    if(o>=ncode||ncode-o<2){ stop_at(F_FETCH,a); return 0; }
    return U16(code+o);
}

/* ---- Drawing, with the firmware's own menu code ---- */

static u16 FW_COLOUR;
static inline void dot(int x,int y,u32 c){
    U16((y<CART_SPLIT?fb_a+y*ROW:fb_b+(y-CART_SPLIT)*ROW)+(x^1)*2)=(u16)c;
}
static void fw_fill_rect(int x0,int y0,int x1,int y1){
    if(x0<0) x0=0;
    if(y0<0) y0=0;
    if(x1>=W) x1=W-1;
    if(y1>=H) y1=H-1;
    for(int y=y0;y<=y1;y++) for(int x=x0;x<=x1;x++) dot(x,y,FW_COLOUR);
}
static void draw_strip(u32 image,int x,int y,int from,int rows){
    (void)image; (void)x; (void)from;
    for(int r=0;r<rows;r++) for(int i=0;i<W;i++) dot(i,y+from+r,title_bar[r*W+i]);
}
#define MENU_DRAW draw_strip
#include "../../../common/menu_style.h"

/* A note that isn't made again while it is the last one. */
static void once(const char *s,s32 number){
    const char *l=logs[(log_n-1)%LOGS].text; u32 k=0;
    if(log_n){ while(s[k]&&s[k]==l[k]) k++; if(s[k]==l[k]) return; }
    note(s,number);
}
/* As lang_text() in English: from x, or ending at x1, or centred between. */
static void text(int x,int y,int x1,u32 s,u32 colour,u32 align){
    char line[48]; u32 n=0;
    for(;n<47;n++){
        const u8 *p=place(s+n,1,0);
        if(!p){ stop_at(F_POINTER,s+n); return; }
        if(!*p) break;
        line[n]=(char)(*p>=32&&*p<127?*p:'?');
    }
    if((u32)x>=W||(u32)y>H-16){ once("Text outside the screen, at y",y); return; }
    if(x1>=W) x1=W-1;
    if(n>3&&line[n-1]=='.'&&line[n-2]=='.'&&line[n-3]=='.'){ char what[56]="Cut short: "; for(u32 i=0;i<44&&i<=n;i++) what[11+i]=i<n?line[i]:0; what[55]=0; once(what,(s32)n); }
    int small=font==1, rows=small?12:16, wide=0, from=0, to=W-1;
    /* The player breaks such a text into lines, or refuses it. Both look wrong, so say so. */
    const u8 *letters=small?&font_small[0][0]:&font_large[0][0]; u32 size=(u32)rows*2+1;
    for(u32 i=0;i<n;i++) wide+=letters[(u32)(line[i]-32)*size+size-1];
    if(align==CART_TEXT_LEFT||align==4? x+wide>W : wide>x1-x+1){ char what[56]="Too wide: "; for(u32 i=0;i<45&&i<=n;i++) what[10+i]=i<n?line[i]:0; what[55]=0; once(what,wide); }
    if(align!=CART_TEXT_LEFT&&align!=4){ from=x; to=x1; x=align==CART_TEXT_RIGHT?x1-wide:(x+x1-wide)>>1; }
    for(u32 i=0;i<n;i++){
        const u8 *g=letters+(u32)(line[i]-32)*size;
        for(int r=0;r<rows;r++){
            u32 bits=(u32)g[r*2]<<8|g[r*2+1];
            for(int c=0;bits;c++,bits=bits<<1&0xffff)
                if(bits&0x8000 && x+c>=from && x+c<=to && x+c>=0 && x+c<W && y+r<H) dot(x+c,y+r,colour);
        }
        x+=g[size-1];
    }
    FW_COLOUR=(u16)colour;
}
static u32 colour(u32 which){
    switch(which){
    case CART_ACCENT: return TH_ACCENT; case CART_BRIGHT: return TH_BRIGHT; case CART_MID: return TH_MID; case CART_DIM: return TH_DIM;
    case CART_FOCUS: return MENU_FOCUS; case CART_INK: return MENU_INK; case CART_RIM: return MENU_RIM; default: return MENU_PAPER;
    }
}

/* ---- The dolphin's record and the listening time (dolphin/listening.c) ---- */

static void flush_record(void){
    for(int f=0;f<2;f++){ memset(files[f],0,512); memcpy(files[f],ram,RECORD_BYTES); file_there[f]=1; }
    record->dirty=0; written++;
    note("The dolphin was saved",(s32)written);
}
static u32 record_read(u32 copy,u8 *to,u32 bytes){
    const u8 *f=files[copy?1:0];
    if(!file_there[copy?1:0]) return 0;
    if(!copy && U32(ram)!=0x41503330 && U32(f)==0x41503330) memcpy(ram,f,16);
    if(bytes>512-16) bytes=512-16;
    memcpy(to,f+16,bytes);
    return bytes;
}
/* Once a tick, whatever is open. */
OUT void set_time(u32 t){ now=t; }
OUT void every_tick(u32 t){
    now=t;
    if(record->signature!=COOKIE){
        record->signature=COOKIE;
        record->g_pending_play_sec=record->fraction=record->dirty=record->loaded=0;
        record->last_tick=now;
    }
    u32 dt=now-record->last_tick;
    if(!dt) return;
    record->last_tick=now;
    if(music==CART_MUSIC){
        dt+=record->fraction;
        record->fraction=dt%100;
        record->g_pending_play_sec+=dt/100;
        if(record->loaded==LOADED) record->dirty=1;
    }else if(!music && !on && record->dirty==1) flush_record();
}
OUT void save_now(void){ if(record->loaded==LOADED) flush_record(); }
OUT void add_listening(u32 seconds){
    record->g_pending_play_sec+=seconds;
    if(record->loaded==LOADED) record->dirty=1;
}

/* ---- The cart's own save ---- */

static u32 crc(u32 sum,const u8 *p,u32 n);
static u32 save_id(void){ return crc(0,(const u8 *)head.name,sizeof head.name); }
/* After every call into the cart, as in the host. */
static void after(void){
    u8 there[SAVE_MAX]; u32 n, i=0;
    if(!unsaved) return;
    unsaved=0; n=save_get(saves,save_id(),there);
    while(i<n&&there[i]==kept[i]) i++;
    if(n==kept_n&&i==n) return;
    save_put(saves,save_id(),kept,kept_n); saved_n++;
    note("The game was saved, bytes",(s32)kept_n);
}
static int in_data(u32 a,u32 bytes){ return a>=CART_DATA&&a<=CART_DATA_END&&bytes<=CART_DATA_END-a; }

/* ---- What a cart can call ---- */

static u8 *own(u32 a,u32 n,u32 align,int write){
    u8 *p=a%align?0:place(a,n,write);
    if(!p) stop_at(F_POINTER,a);
    return p;
}
static void call(u32 n){
    u32 *r=cpu.r, s0=0, s1=0;
    if(n==1||n==2) s0=cpu_read(&cpu,r[13],4);
    if(n==2) s1=cpu_read(&cpu,r[13]+4,4);
    if(cpu.fault) return;
    switch(n){
    case 1: FW_COLOUR=(u16)s0; if((int)r[0]<W&&(int)r[1]<H) fw_fill_rect((int)r[0],(int)r[1],(int)r[2],(int)r[3]); break;
    case 2: text((int)r[0],(int)r[1],(int)r[2],r[3],s0,s1); break;
    case 3: { u32 old=font; font=r[0]&255; r[0]=old; break; }
    case 4: menu_header(11); break;
    case 5: if(r[0]>4){ stop_at(F_VALUE,r[0]); break; } r[0]=(u32)menu_item_row((int)r[0],(int)r[1]); break;
    case 6: r[0]=colour(r[0]); break;
    case 7: show_top=(int)r[0]<0?0:(int)r[0]; show_bottom=(int)r[1]>=H?H-1:(int)r[1]; break;
    case 8: if(r[0]) all=1; else some=1; break;
    case 9: r[0]=now; break;
    case 10: { u8 *p=own(r[0],8,2,1); if(p) memcpy(p,rtc,8); break; }
    case 11: r[0]=dark; break;
    case 12: r[0]=music; break;
    case 13: { u32 pairs=r[1]>32?32:r[1]; u8 *p=own(r[0],pairs*4,2,1);
        if(!p) break;
        if(music!=CART_MUSIC||pcm_pairs<32){ r[0]=0; break; }
        memcpy(p,pcm+2*(beat*173%(pcm_pairs-31)),pairs*4); r[0]=pairs; break; }
    case 14: { u32 at=r[0], to=r[1], bytes=r[2];
        if(at>extra_n||bytes>extra_n-at||to<CART_DATA||to>CART_DATA_END||bytes>CART_DATA_END-to){ note("read() refused, at",(s32)at); r[0]=0; break; }
        u8 *p=bytes?own(to,bytes,1,1):data;
        if(p){ memcpy(p,file+extra_at+at,bytes); r[0]=bytes; } break; }
    case 15: leaving=1; break;
    case 17: { u8 *p=own(r[1],r[2],1,1); if(p) r[0]=record_read(r[0],p,r[2]); break; }
    case 18: if(!music) flush_record(); else note("The dolphin is saved when the music stops",0); break;
    case 19: { u32 bytes=r[1]>kept_n?kept_n:r[1];
        if(!in_data(r[0],bytes)){ note("load() refused, at",(s32)r[0]); r[0]=0; break; }
        u8 *p=bytes?own(r[0],bytes,1,1):data;
        if(p){ memcpy(p,kept,bytes); r[0]=bytes; } break; }
    case 20: { u32 bytes=r[1];
        if(!bytes||bytes>SAVE_MAX||!in_data(r[0],bytes)){ note("save() refused, bytes",(s32)bytes); r[0]=0; break; }
        u8 *p=own(r[0],bytes,1,0);
        if(p){ memcpy(kept,p,bytes); kept_n=bytes; unsaved=1; r[0]=bytes; } break; }
    case 21: { u32 bytes=r[2];
        if(!on||r[0]>parts||bytes>CART_GIVE||(bytes&&!in_data(r[1],bytes))){ note("part() refused, part",(s32)r[0]); r[0]=0; break; }
        u8 *p=bytes?own(r[1],bytes,1,0):data;
        if(p){ memcpy(given,p,bytes); given_n=bytes; next=r[0]+1; r[0]=1; } break; }
    case 22: { u32 bytes=next?0:r[1]>given_n?given_n:r[1];
        if(!in_data(r[0],bytes)){ note("given() refused, at",(s32)r[0]); r[0]=0; break; }
        u8 *p=bytes?own(r[0],bytes,1,1):data;
        if(p){ memcpy(p,given,bytes); r[0]=bytes; } break; }
    default: stop_at(F_FETCH,TRAPS+n*2);
    }
    /* As a real call would, leave rubbish in the registers it may use. */
    if(!cpu.fault){ r[1]=0xdead0001; r[2]=0xdead0002; r[3]=0xdead0003; r[12]=0xdead000c; }
}

/* Run one of the cart's functions to its end. Returns what it returned. */
static u32 run(u32 f,u32 a,u32 b){
    if(cpu.fault||!f) return 0;
    if(!(f&1)){ stop_at(F_FETCH,f); return 0; }
    for(u32 i=0;i<13;i++) cpu.r[i]=0xdead0000u+i;
    cpu.r[0]=a; cpu.r[1]=b; cpu.r[13]=STACK_TOP; cpu.r[14]=ENTRY_LR; cpu.r[15]=f&~1u; cpu.it=0;
    used=0;
    while(!cpu.fault){
        u32 pc=cpu.r[15];
        if(pc-CART_CODE>=ncode){
            if(pc==(ENTRY_LR&~1u)) break;
            if(pc-TRAPS<CALLS*2){
                u32 lr=cpu.r[14]; call((pc-TRAPS)/2); cpu.r[15]=lr&~1u;
                if(!(lr&1)) stop_at(F_FETCH,lr);
                used+=20; continue;
            }
        }
        cpu_step(&cpu);
        if(cpu.r[13]<low_sp) low_sp=cpu.r[13];
        if(++used>budget) stop_at(F_SLOW,0);
    }
    if(used>peak) peak=used;
    return cpu.fault?0:cpu.r[0];
}
#define ENTRY(i) U32(code+(i)*4)      /* cart_t: start, tick, draw, key, stop */

/* ---- The host ---- */

static u32 crc(u32 sum,const u8 *p,u32 n){
    static u32 t[256];
    if(!t[1]) for(u32 i=0;i<256;i++){ u32 c=i; for(int k=0;k<8;k++) c=c>>1^(c&1?0xedb88320u:0); t[i]=c; }
    sum=~sum; while(n--) sum=t[(sum^*p++)&255]^sum>>8; return ~sum;
}
static int text_ok(const char *s,u32 n){ u32 k=0; while(k<n&&s[k]>=32&&s[k]<127) k++; return k&&k<n&&!s[k]; }
static int good_code(u32 f){ return !f||((f&1)&&f>CART_CODE&&f<CART_CODE+head.code); }
enum { GOOD, NOT_A_CART, DAMAGED, TOO_NEW, TOO_BIG, OLD_DRAFT };
OUT u8 *cart_file(void){ return file; }
OUT u32 cart_file_max(void){ return FILE_MAX; }
/* Code and data of the file, or of one of its parts, into their places. */
static u32 load(u32 at,u32 end){
    u32 nc=(head.code+3)&~3u, nd=(head.data+3)&~3u;
    if(head.code<20||head.code>CODE_MAX||head.data>DATA_MAX||head.bss>DATA_MAX-nd) return TOO_BIG;
    if(nc+nd>end-at-sizeof head) return DAMAGED;
    memcpy(code,file+at+sizeof head,nc); memcpy(data,file+at+sizeof head+nc,nd);
    if(crc(crc(0,code,nc),data,nd)!=head.crc) return DAMAGED;
    for(int i=0;i<5;i++) if(!good_code(ENTRY(i))||(!i&&!ENTRY(0))) return DAMAGED;
    ncode=nc; ndata=nd+head.bss;
    memset(data+nd,0,head.bss);
    return GOOD;
}
/* The names of its functions, which only this program reads (tools/cart.py). */
static void find_names(u32 at,u32 end){
    names_n=0;
    if(at<=end&&end-at>=8&&U32(file+at)==0x454d414e&&U32(file+at+4)<=end-at-8){ names_at=at+8; names_n=U32(file+at+4); }
}
/* The same checks as load() in cart_host.c, and the extra data's sum too. */
OUT u32 cart_open(u32 n){
    on=ncode=ndata=names_n=0; memset(&cpu,0,sizeof cpu); cpu.fault=F_FETCH; file_n=n; file[n<FILE_MAX?n:FILE_MAX-1]=0;
    if(n>=4&&U32(file)==0x43335041) return OLD_DRAFT;
    if(n<8||U32(file)!=0x30335041||U32(file+4)!=0x54524143) return NOT_A_CART;
    if(n<sizeof head) return DAMAGED;
    memcpy(&head,file,sizeof head);
    if(crc(0,file,508)!=head.head_crc||!text_ok(head.name,sizeof head.name)) return DAMAGED;
    if(head.format!=CART_FORMAT||head.api>CART_API) return TOO_NEW;
    u32 nc=(head.code+3)&~3u, nd=(head.data+3)&~3u;
    if(head.code<20||head.code>CODE_MAX||head.data>DATA_MAX||head.bss>DATA_MAX-nd) return TOO_BIG;
    extra_at=(u32)(sizeof head+nc+nd+511)&~511u; extra_n=head.extra; parts=head.parts; parts_at=head.parts_at;
    if(n<extra_at||extra_n>n-extra_at||parts>CART_PARTS||parts_at>extra_n||parts*4>extra_n-parts_at) return DAMAGED;
    if(crc(0,file+extra_at,extra_n)!=head.extra_crc) return DAMAGED;
    u32 why=load(0,n);
    if(why){ ncode=ndata=0; return why; }
    find_names(extra_at+extra_n,n);
    memset(stack,0xa5,STACK);
    memset(fb_a,0,FB_A_SIZE); memset(fb_b,0,FB_B_SIZE);
    for(u32 i=0;i<W*H;i++) panel[i]=0xff000000u;
    U32(table)=CART_API; for(u32 i=1;i<CALLS;i++) U32(table+i*4)=(TRAPS+i*2)|1;
    U32(table+16*4)=RAM+16;
    cpu.fault=0; low_sp=STACK_TOP; peak=used=shown=log_n=0; budget=60000000;
    return GOOD;
}
OUT u32 cart_start(void){
    leaving=some=start_down=raw_state=beat=0; all=1; font=2; last=now; on=1;
    unsaved=next=given_n=0; kept_n=save_get(saves,save_id(),kept);
    run(ENTRY(0),0,0); after();
    return cpu.fault;
}
static u32 tell(u32 button,u32 how){ u32 r=run(ENTRY(3),button,how); after(); return r; }
static void start_held(void){ start_down=0; raw_state=2; tell(CART_START,CART_HOLD); }
static void start_poll(u32 adc){
    if(adc<560||adc>=680){ raw_state=0; return; }
    if(raw_state==2) return;
    if(!raw_state||now-raw_last>12){ raw_state=1; raw_since=now; }
    raw_last=now;
    if(now-raw_since>=START_HOLD_TICKS) start_held();
}
/* The cart asked for another part of its file. A part that is missing or wrong
 * is a mistake of whoever made the file, so it is reported like one. */
static void change(void){
    u32 part=next-1, at=0, end=file_n, id=save_id();
    on=0; run(ENTRY(4),0,0); after(); next=0;
    if(cpu.fault) return;
    if(part){ end=extra_at+extra_n; at=U32(file+extra_at+parts_at+4*(part-1));
        if((at&3)||at>extra_n||extra_n-at<sizeof head){ stop_at(F_VALUE,part); return; } at+=extra_at; }
    memcpy(&head,file+at,sizeof head);
    if(crc(0,file+at,508)!=head.head_crc||head.format!=CART_FORMAT||head.api>CART_API||(part&&save_id()!=id)||load(at,end)){ stop_at(F_VALUE,part); return; }
    if(part) find_names(at+sizeof head+ncode+((head.data+3)&~3u),end); else find_names(extra_at+extra_n,end);
    on=1; all=1; last=now; run(ENTRY(0),0,0); after();
}
/* One pass of the player's main loop, less the painting. */
OUT u32 cart_pass(u32 adc){
    u32 passed=now-last;
    if(on&&next&&!cpu.fault){ change(); return cpu.fault; }
    if(!on||passed<2) return cpu.fault;
    last=now; beat++;
    start_poll(adc);
    if(!dark||(head.flags&CART_IN_DARK)) run(ENTRY(1),passed,0);
    after();
    return cpu.fault;
}
/* A key event, as the firmware reports it: what happened in the top four
 * bits, the button below. 1: back to the menu. 2: Home. 4: pause or resume. */
OUT u32 cart_key(u32 k){
    u32 how=k>>28, key=k&0x7ff, out=0;
    if(!on||!k) return 0;
    if(k==0x20000002) return 2;
    if(key&0x600) return 0;                      /* volume */
    if((key&0x1ff)==CART_START){
        if(how==CART_PRESS){ start_since=now; start_down=1; }
        u32 held_for=now-start_since;
        int held=how==CART_HOLD||(start_down&&(how==CART_REPEAT||how==CART_TAP)&&held_for>=START_HOLD_TICKS&&held_for<1000);
        int tap=how==CART_TAP&&start_down&&!held;
        if(how==CART_TAP) start_down=0;
        if(held){ if(raw_state!=2) start_held(); return 0; }
        if(how==CART_TAP&&!tap) return 0;
        if(tap&&music) out=4;
    }else start_down=0;
    u32 mine=tell(key,how);
    if(leaving||(k==0x40000040&&!mine)) out|=1;
    return out;
}
OUT u32 cart_paint(void){
    u32 whole=all, any=all|some;
    if(!on||!any) return cpu.fault;
    all=some=0;
    u32 old=font; font=2; show_top=0; show_bottom=H-1;
    run(ENTRY(2),whole,0); after();
    font=old;
    /* Only the rows it names reach the panel. */
    if(!cpu.fault) for(int y=show_top;y<=show_bottom;y++) for(int x=0;x<W;x++){
        u32 c=U16((y<CART_SPLIT?fb_a+y*ROW:fb_b+(y-CART_SPLIT)*ROW)+(x^1)*2), R=c>>11, G=c>>5&63, B=c&31;
        panel[y*W+x]=0xff000000u|(B<<3|B>>2)<<16|(G<<2|G>>4)<<8|(R<<3|R>>2);
    }
    shown++;
    return cpu.fault;
}
OUT u32 cart_stop(void){ if(on){ on=0; run(ENTRY(4),0,0); after(); } return cpu.fault; }

/* ---- What the page sets and reads ---- */

/* The power goes off and on again: memory is lost, the files stay. */
OUT void power(void){
    on=0; memset(ram,0,RAM_SIZE);
    if(file_there[0]&&U32(files[0])==0x41503330) memcpy(ram,files[0],16);
}
OUT u8 *player_file(u32 i){ return files[i&1]; }
OUT void player_file_set(u32 i,u32 there){ file_there[i&1]=there; if(!there) memset(files[i&1],0,512); }
OUT u32 player_file_there(u32 i){ return file_there[i&1]; }
OUT u8 *cart_saves(void){ return saves; }
OUT u32 cart_saves_size(void){ return SAVES_SIZE; }
OUT u32 cart_saved(void){ return saved_n; }
OUT u8 *player_ram(void){ return ram; }
OUT u8 *clock_in(void){ return rtc; }
OUT void set_music(u32 state){ music=state; }
OUT void set_dark(u32 d){ dark=d; }
OUT u32 *screen(void){ return panel; }
OUT u8 *frame(u32 i){ return i?fb_b:fb_a; }
OUT u32 cart_info(u32 i){
    switch(i){
    case 0: return cpu.fault; case 1: return cpu.at; case 2: return cpu.r[15]; case 3: return cpu.r[14];
    case 4: return used; case 5: return peak; case 6: return STACK_TOP-low_sp; case 7: return shown;
    case 8: return record->dirty; case 9: return written; case 10: return ncode; case 11: return ndata;
    case 12: return extra_n; case 13: return level_; case 14: return bass_; case 15: return log_n;
    case 16: return CODE_MAX; case 17: return DATA_MAX; case 18: return STACK; default: return 0;
    }
}
OUT u32 cart_reg(u32 i){ return cpu.r[i&15]; }
OUT const char *log_text(u32 i){ return logs[i%LOGS].text; }
OUT s32 log_number(u32 i){ return logs[i%LOGS].number; }
OUT u32 log_time(u32 i){ return logs[i%LOGS].at; }
/* The function an address is in. */
OUT const char *where(u32 a){
    const u8 *p=file+names_at, *e=p+names_n; const char *best="";
    a&=~1u;
    if(a-CART_CODE>=ncode) return best;
    while(e-p>5){ if(U32(p)<=a) best=(const char*)p+4; p+=4; while(p<e&&*p) p++; if(p==e) return ""; p++; }
    return best;
}

/* The sound being played: samples for both ears in turn, about 48,000 pairs a
 * second. Also its loudness and bass, which the page shows. */
static s32 low; static u32 lev8, bas8;
OUT short *sound_in(void){ return pcm; }
static u32 follow(u32 was,u32 want){ return want>was?was+(want-was+1)/2:was-(was-want+7)/8; }
OUT void sound(u32 pairs){
    u32 a=0,b=0;
    if(!pairs||pairs>4096) return;
    pcm_pairs=pairs;
    for(u32 i=0;i<pairs;i++){
        s32 x=(pcm[2*i]+pcm[2*i+1])/2; a+=(u32)(x<0?-x:x);
        low+=(x*256-low)/64;                    /* keeps what is below about 120 Hz */
        s32 y=low/256; b+=(u32)(y<0?-y:y);
    }
    a=a/pairs/40; b=b/pairs/32; if(a>255) a=255; if(b>255) b=255;
    lev8=follow(lev8,a*16); bas8=follow(bas8,b*16);
    level_=lev8/16; bass_=bas8/16;
}
OUT void sound_off(void){ low=0; lev8=bas8=level_=bass_=pcm_pairs=0; }
