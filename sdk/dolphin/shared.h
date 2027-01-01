#include "dolphin_core.h"
#ifdef COVE_CART
/* As a cart: only what carts/cart.h offers. The host saves the record. */
#include "../carts/cart.h"
#define FWA_persist_ram ((uint32_t)AP30->record-16)
#define ticks AP30->ticks()
#define active() (AP30->music()!=CART_NO_MUSIC)
#define playing() (AP30->music()==CART_MUSIC)
#define flush_idle() AP30->record_save()
#else
#include "fw_addrs.h"
#define CALL(f,t,params) ((t (*) params)(FWA_##f | 1))
#define ticks (*(volatile uint32_t *)FWA_ticks)
#define disk_id (*(volatile uint8_t *)(FWA_fs_disk+1))
#define mount CALL(fs_setup,int,(unsigned))
#define close_file CALL(file_close,int,(int))
#define open_file CALL(file_open,int,(const char*,const char*,const char*))
#define write_file CALL(file_write,unsigned,(const void*,unsigned,unsigned,int))
#define MIRROR "AP30DOL BIN"
#define CFG "AP30CFG BIN"
#define ROOT_DIR "\\"
/* Sweep EQ. The active 31-band curve lives in persist RAM, where the
   AudioControl hook reads it; each entry is EQ_KEY+level (0..24, 12 flat).
   Any other value plays flat, so cleared or stale RAM is harmless. */
#define EQ_FILE "AP30EQ  BIN"
#define EQ_KEY 0x5a00u
#define EQ_RAM ((volatile uint16_t *)(FWA_persist_ram+0x60))
#endif
typedef struct {
    DolphinState pet;
    DolphinLog log; /* saved right after the dolphin record */
    /* Saved with the records up to and including g_pending_play_sec, so
       listening that Cove has not applied yet survives a power-off. */
    uint32_t signature, last_tick, g_pending_play_sec, fraction, dirty;
    /* LOADED once Cove has put the saved dolphin in RAM this boot. Until then
       the resident service must not save, or it would write an empty record. */
    uint32_t loaded;
} Shared;
#define shared ((Shared *)(FWA_persist_ram+16))
#define COOKIE 0x50d018ca
#define LOADED 0x10adc0de
#ifndef COVE_CART
static int active(void){
    uint32_t head=*(volatile uint32_t*)FWA_thread_head;
    return head>=0x03000000 && head<0x03080000 &&
        CALL(thread_check,int,(uint32_t,uint32_t))(head,FWA_audio_thread_obj)==1;
}
static int playing(void){
    return active() && !*(volatile uint16_t*)FWA_audio_state && !*(volatile uint16_t*)FWA_play_state;
}
static void flush_idle(void){
    unsigned old=disk_id;
    if(old!=2 && mount(2)) return;
    /* Firmware transfers an entire sector even for a short record. */
    uint8_t *sector=(uint8_t *)(FWA_persist_ram-0x300);
    unsigned length=16+__builtin_offsetof(Shared,fraction);
    for(unsigned i=0;i<512;i++)
        sector[i]=i<length?((const uint8_t *)FWA_persist_ram)[i]:0;
    /* Legacy settings writers replace sector zero with a 16-byte prefix.
       Keep a second copy of the checksummed record for that case. */
    unsigned saved=0;
    for(unsigned i=0;i<2;i++){
        const char *name=i?MIRROR:CFG;
        int f=open_file(ROOT_DIR,name,"W");
        if(f<0) f=CALL(file_create,int,(const char*,const char*))(ROOT_DIR,name);
        if(f>=0){
            saved+=write_file(sector,0,length,f)>=length;
            close_file(f);
        }
    }
    if(saved==2) shared->dirty=0;
    if(old!=2) mount(old);
}
#endif
