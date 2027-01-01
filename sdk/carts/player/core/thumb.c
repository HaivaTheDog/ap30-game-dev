#include "thumb.h"
#define R c->r
#define BIT(x,n) ((x)>>(n)&1u)
#define SX(x,n) ((s32)((u32)(x)<<(32-(n)))>>(32-(n)))
static u32 ror(u32 x,u32 n){ n&=31; return n?x>>n|x<<(32-n):x; }
static void nz(cpu_t *c,u32 x){ c->n=x>>31; c->z=!x; }
static u32 adc(cpu_t *c,u32 a,u32 b,u32 carry,int s){
    u64 u=(u64)a+b+carry; u32 x=(u32)u;
    if(s){ nz(c,x); c->c=(u32)(u>>32); c->v=((a^x)&(b^x))>>31; }
    return x;
}
/* type 0 LSL, 1 LSR, 2 ASR, 3 ROR; n may be 0..255. *k is the carry. */
static u32 shift(u32 x,int type,u32 n,u32 *k){
    if(!n) return x;
    switch(type){
    case 0: *k=n<=32?BIT(x,32-n>31?0:32-n)&(n<=32):0; if(n==32)*k=x&1; return n<32?x<<n:0;
    case 1: *k=n<=32?BIT(x,n-1):0; return n<32?x>>n:0;
    case 2: if(n>=32){ *k=x>>31; return (u32)((s32)x>>31); } *k=BIT(x,n-1); return (u32)((s32)x>>n);
    default: x=ror(x,n); *k=x>>31; return x;
    }
}
static u32 shift_imm(cpu_t *c,u32 x,int type,u32 n,u32 *k){
    if(!n){
        if(type==0) return x;
        if(type==3){ u32 o=*k; *k=x&1; return o<<31|x>>1; }   /* RRX */
        n=32;
    }
    (void)c; return shift(x,type,n,k);
}
static int cond(cpu_t *c,u32 k){
    int t;
    switch(k>>1){
    case 0: t=c->z; break; case 1: t=c->c; break; case 2: t=c->n; break; case 3: t=c->v; break;
    case 4: t=c->c&&!c->z; break; case 5: t=c->n==c->v; break; case 6: t=c->n==c->v&&!c->z; break;
    default: return 1;
    }
    return (k&1)?!t:t;
}
static void fail(cpu_t *c,u32 f,u32 at){ if(!c->fault){ c->fault=f; c->at=at; } }
static void jump(cpu_t *c,u32 a){ if(!(a&1)) fail(c,F_FETCH,a); R[15]=a&~1u; }
static u32 rd32(cpu_t *c,u32 a){ if(a&3){ fail(c,F_ALIGN,a); return 0; } return cpu_read(c,a,4); }
static void wr32(cpu_t *c,u32 a,u32 v){ if(a&3) fail(c,F_ALIGN,a); else cpu_write(c,a,v,4); }

/* The sixteen data operations of the 32-bit encodings. */
static void data_op(cpu_t *c,u32 op,int s,u32 rn,u32 rd,u32 b,u32 k){
    u32 a=rn==15?0:R[rn], x; int logic=1;
    switch(op){
    case 0: x=a&b; break;
    case 1: x=a&~b; break;
    case 2: x=(rn==15?0:a)|b; break;
    case 3: x=(rn==15?0:a)|~b; break;
    case 4: x=a^b; break;
    case 8: x=adc(c,a,b,0,s); logic=0; break;
    case 10: x=adc(c,a,b,c->c,s); logic=0; break;
    case 11: x=adc(c,a,~b,c->c,s); logic=0; break;
    case 13: x=adc(c,a,~b,1,s); logic=0; break;
    case 14: x=adc(c,~a,b,1,s); logic=0; break;
    default: fail(c,F_UNDEFINED,0); return;
    }
    if(logic&&s){ nz(c,x); c->c=k; }
    if(rd==15){ if(!s||!(op==0||op==4||op==8||op==13)) fail(c,F_UNDEFINED,0); return; }
    R[rd]=x;
}
static u32 mod_imm(cpu_t *c,u32 i,u32 *k){
    u32 b=i&255; (void)c;
    if(!(i>>10)) switch(i>>8&3){ case 0: return b; case 1: return b|b<<16; case 2: return b<<8|b<<24; default: return b*0x01010101u; }
    b=ror((i&127)|128,i>>7); *k=b>>31; return b;
}
static void block(cpu_t *c,u32 a,u32 list,int load,int base,u32 after,int wb){
    if(a&3){ fail(c,F_ALIGN,a); return; }
    u32 pc=0,has=0;
    for(int i=0;i<16&&!c->fault;i++) if(BIT(list,i)){
        if(load){ u32 v=rd32(c,a); if(c->fault) return; if(i==15){ pc=v; has=1; } else R[i]=v; }
        else wr32(c,a,R[i]);
        a+=4;
    }
    if(c->fault) return;
    if(wb&&!(load&&BIT(list,base))) R[base]=after;
    if(has) jump(c,pc);
}
static u32 count(u32 x){ u32 n=0; while(x){ x&=x-1; n++; } return n; }

static void wide(cpu_t *c,u32 h,u32 l,u32 pc){
    u32 rn=h&15, rd=l>>8&15, rt=l>>12, rm=l&15;
    u32 k=c->c;
    if((h&0xfe40)==0xe800){                              /* LDM STM */
        u32 op=h>>7&3, n=count(l)*4, a=R[rn];
        if(op==1) block(c,a,l,BIT(h,4),rn,a+n,BIT(h,5));
        else if(op==2) block(c,a-n,l,BIT(h,4),rn,a-n,BIT(h,5));
        else fail(c,F_UNDEFINED,0);
    }else if((h&0xfe40)==0xe840){
        if((h&0xfff0)==0xe8d0&&(l&0xffe0)==0xf000){      /* TBB TBH */
            u32 b=rn==15?pc+4:R[rn], half=BIT(l,4);
            u32 v=half?cpu_read(c,b+R[rm]*2,2):cpu_read(c,b+R[rm],1);
            if(!c->fault) R[15]=pc+4+v*2;
        }else if(BIT(h,8)||BIT(h,5)){                    /* LDRD STRD */
            u32 b=rn==15?(pc+4)&~3u:R[rn], o=(l&255)*4, m=BIT(h,7)?b+o:b-o, a=BIT(h,8)?m:b;
            if(BIT(h,4)){ u32 x=rd32(c,a),y=c->fault?0:rd32(c,a+4); if(!c->fault){ R[rt]=x; R[rd]=y; } }
            else { u32 x=R[rt],y=R[rd]; wr32(c,a,x); if(!c->fault) wr32(c,a+4,y); }
            if(BIT(h,5)&&!c->fault) R[rn]=m;
        }else fail(c,F_UNDEFINED,0);
    }else if((h&0xfe00)==0xea00){                        /* data, shifted register */
        u32 b=shift_imm(c,R[rm],l>>4&3,(l>>10&28)|(l>>6&3),&k);
        data_op(c,h>>5&15,BIT(h,4),rn,rd,b,k);
    }else if((h&0xf800)==0xf000&&BIT(l,15)){             /* branches */
        u32 s=BIT(h,10), j1=BIT(l,13), j2=BIT(l,11);
        if((l&0xd000)==0x8000){
            u32 cc=h>>6&15;
            if(cc>=14){ if((h&0xfff0)!=0xf3a0&&(h&0xfff0)!=0xf3b0) fail(c,F_UNDEFINED,0); return; }  /* hints, barriers */
            if(cond(c,cc)) R[15]=pc+4+(u32)SX(s<<20|j2<<19|j1<<18|(h&63)<<12|(l&2047)<<1,21);
        }else{
            if(!BIT(l,12)){ fail(c,F_UNDEFINED,0); return; }   /* BLX to ARM code */
            u32 i1=!(j1^s), i2=!(j2^s);
            if(BIT(l,14)) R[14]=(pc+4)|1;
            R[15]=pc+4+(u32)SX(s<<24|i1<<23|i2<<22|(h&1023)<<12|(l&2047)<<1,25);
        }
    }else if((h&0xfa00)==0xf000){                        /* data, constant */
        u32 b=mod_imm(c,BIT(h,10)<<11|(l>>4&0x700)|(l&255),&k);
        data_op(c,h>>5&15,BIT(h,4),rn,rd,b,k);
    }else if((h&0xfa00)==0xf200){                        /* plain constants, bit fields */
        u32 i12=BIT(h,10)<<11|(l>>4&0x700)|(l&255), lsb=(l>>10&28)|(l>>6&3), w=l&31;
        switch(h>>4&31){
        case 0: R[rd]=(rn==15?(pc+4)&~3u:R[rn])+i12; break;
        case 10: R[rd]=(rn==15?(pc+4)&~3u:R[rn])-i12; break;
        case 4: R[rd]=(h&15)<<12|i12; break;
        case 12: R[rd]=(R[rd]&0xffff)|((h&15)<<12|i12)<<16; break;
        case 16: case 18: case 24: case 26: {            /* SSAT USAT */
            s32 x=(s32)((h&0x20)?(u32)((s32)R[rn]>>(lsb?lsb:31)):R[rn]<<lsb);
            if((h&0x20)&&!lsb){ fail(c,F_UNDEFINED,0); break; }

            long long lo,hi; if(BIT(h,7)){ lo=0; hi=(1ll<<w)-1; } else { hi=(1ll<<w)-1; lo=-hi-1; }
            R[rd]=(u32)(x<lo?lo:x>hi?hi:x); break; }
        case 20: R[rd]=(u32)SX(R[rn]>>lsb,w+1); if(lsb+w>31) fail(c,F_UNDEFINED,0); break;
        case 28: R[rd]=R[rn]>>lsb&(w==31?~0u:(1u<<(w+1))-1); break;
        case 22: { if(w<lsb){ fail(c,F_UNDEFINED,0); break; }
            u32 m=(w-lsb==31?~0u:(1u<<(w-lsb+1))-1)<<lsb;
            R[rd]=(R[rd]&~m)|((rn==15?0:R[rn])<<lsb&m); break; }
        default: fail(c,F_UNDEFINED,0);
        }
    }else if((h&0xfe00)==0xf800){                        /* one load or store */
        int size=1<<(h>>5&3), load=BIT(h,4), sign=BIT(h,8); u32 a,m=0; int wb=0;
        if(size>4||(sign&&(!load||size==4))){ fail(c,F_UNDEFINED,0); return; }
        if(rn==15){ if(!load){ fail(c,F_UNDEFINED,0); return; } a=((pc+4)&~3u); a=BIT(h,7)?a+(l&4095):a-(l&4095); }
        else if(BIT(h,7)) a=R[rn]+(l&4095);
        else if(BIT(l,11)){
            u32 i=l&255; m=BIT(l,9)?R[rn]+i:R[rn]-i; a=BIT(l,10)?m:R[rn]; wb=BIT(l,8);
            if(!BIT(l,10)&&!wb){ fail(c,F_UNDEFINED,0); return; }
        }else{ if(l&0x7c0){ fail(c,F_UNDEFINED,0); return; } a=R[rn]+(R[rm]<<(l>>4&3)); }
        if(load){
            if(rt==15&&size<4) return;                   /* PLD: a hint */
            u32 v=cpu_read(c,a,size); if(c->fault) return;
            if(sign) v=(u32)SX(v,size*8);
            if(wb) R[rn]=m;
            if(rt==15) jump(c,v); else R[rt]=v;
        }else{ cpu_write(c,a,R[rt],size); if(wb&&!c->fault) R[rn]=m; }
    }else if((h&0xff00)==0xfa00&&(l&0xf000)==0xf000){
        if(!BIT(h,7)&&!(l&0xf0)){                        /* shift by register */
            u32 x=shift(R[rn],h>>5&3,R[rm]&255,&k); R[rd]=x; if(BIT(h,4)){ nz(c,x); c->c=k; }
        }else if(!BIT(h,7)&&(l&0xc0)==0x80){             /* extend */
            u32 x=ror(R[rm],(l>>4&3)*8), a=rn==15?0:R[rn];
            switch(h>>4&7){ case 0: x=(u32)SX(x,16); break; case 1: x&=0xffff; break; case 4: x=(u32)SX(x,8); break; case 5: x&=255; break;
            default: fail(c,F_UNDEFINED,0); return; }
            if(rn!=15){ fail(c,F_UNDEFINED,0); return; } /* the adding kind isn't in the M3 */
            R[rd]=a+x;
        }else if((h&0xfff0)==0xfa90&&(l&0xc0)==0x80){
            u32 x=R[rm],y;
            switch(l>>4&3){
            case 0: x=x<<24|(x&0xff00)<<8|(x>>8&0xff00)|x>>24; break;
            case 1: x=(x&0xff00ff)<<8|(x>>8&0xff00ff); break;
            case 2: y=0; for(int i=0;i<32;i++) y|=BIT(x,i)<<(31-i); x=y; break;
            default: x=(u32)SX((x&255)<<8|(x>>8&255),16);
            }
            R[rd]=x;
        }else if((h&0xfff0)==0xfab0&&(l&0xf0)==0x80){
            u32 x=R[rm],n=0; if(!x) n=32; else while(!(x>>31)){ x<<=1; n++; } R[rd]=n;
        }else fail(c,F_UNDEFINED,0);
    }else if((h&0xfff0)==0xfb00){
        u32 x=R[rn]*R[rm];
        if((l&0xf0)==0) R[rd]=x+(rt==15?0:R[rt]);
        else if((l&0xf0)==0x10) R[rd]=R[rt]-x;
        else fail(c,F_UNDEFINED,0);
    }else if((h&0xff80)==0xfb80){
        u32 op=h>>4&7, a=R[rn], b=R[rm], t=l>>4&15; u64 x;
        if((op==1||op==3)&&t==15){
            if(!b) R[rd]=0;                              /* as the hardware does; the page can warn */
            else if(op==3) R[rd]=a/b;
            else R[rd]=a==0x80000000u&&b==~0u?a:(u32)((s32)a/(s32)b);
            return;
        }
        if(t){ fail(c,F_UNDEFINED,0); return; }
        switch(op){
        case 0: x=(u64)((long long)(s32)a*(s32)b); break;
        case 2: x=(u64)a*b; break;
        case 4: x=(u64)((long long)(s32)a*(s32)b)+((u64)R[rd]<<32|R[rt]); break;
        case 6: x=(u64)a*b+((u64)R[rd]<<32|R[rt]); break;
        default: fail(c,F_UNDEFINED,0); return;
        }
        R[rt]=(u32)x; R[rd]=(u32)(x>>32);
    }else fail(c,F_UNDEFINED,0);
}

static void narrow(cpu_t *c,u32 i,u32 pc,int s){
    u32 d=i&7, n=i>>3&7, m=i>>6&7, k=c->c, x;
    switch(i>>11){
    case 0: case 1: case 2: x=shift_imm(c,R[n],i>>11,i>>6&31,&k); R[d]=x; if(s){ nz(c,x); c->c=k; } break;
    case 3: x=BIT(i,10)?m:R[m]; R[d]=BIT(i,9)?adc(c,R[n],~x,1,s):adc(c,R[n],x,0,s); break;
    case 4: R[i>>8&7]=i&255; if(s) nz(c,i&255); break;
    case 5: adc(c,R[i>>8&7],~(i&255),1,1); break;
    case 6: R[i>>8&7]=adc(c,R[i>>8&7],i&255,0,s); break;
    case 7: R[i>>8&7]=adc(c,R[i>>8&7],~(i&255),1,s); break;
    case 8:
        if(!BIT(i,10)){
            u32 a=R[d], b=R[n]; int w=1, l=1;
            switch(i>>6&15){
            case 0: x=a&b; break; case 1: x=a^b; break;
            case 2: case 3: case 4: x=shift(a,(i>>6&15)-2,b&255,&k); break;
            case 5: x=adc(c,a,b,c->c,s); l=0; break;
            case 6: x=adc(c,a,~b,c->c,s); l=0; break;
            case 7: x=shift(a,3,b&255,&k); break;
            case 8: x=a&b; w=0; s=1; break;
            case 9: x=adc(c,~b,0,1,s); l=0; break;
            case 10: x=adc(c,a,~b,1,1); w=l=0; break;
            case 11: x=adc(c,a,b,0,1); w=l=0; break;
            case 12: x=a|b; break; case 13: x=a*b; break; case 14: x=a&~b; break; default: x=~b;
            }
            if(w) R[d]=x;
            if(l&&s){ nz(c,x); c->c=k; }
        }else{
            u32 rm=i>>3&15, rd=(i&7)|(i>>4&8), a=rd==15?pc+4:R[rd], b=rm==15?pc+4:R[rm];
            switch(i>>8&3){
            case 0: if(rd==15) R[15]=(a+b)&~1u; else R[rd]=a+b; break;
            case 1: adc(c,a,~b,1,1); break;
            case 2: if(rd==15) R[15]=b&~1u; else R[rd]=b; break;
            default: if(BIT(i,7)) R[14]=(pc+2)|1; jump(c,b);
            }
        }
        break;
    case 9: x=rd32(c,((pc+4)&~3u)+(i&255)*4); if(!c->fault) R[i>>8&7]=x; break;
    case 10: case 11: {
        static const u8 size[8]={4,2,1,1,4,2,1,2}; u32 op=i>>9&7, a=R[n]+R[m];
        if(op<3) cpu_write(c,a,R[d],size[op]);
        else { x=cpu_read(c,a,size[op]); if(!c->fault) R[d]=op==3?(u32)SX(x,8):op==7?(u32)SX(x,16):x; }
        break; }
    case 12: cpu_write(c,R[n]+(i>>6&31)*4,R[d],4); break;
    case 13: x=cpu_read(c,R[n]+(i>>6&31)*4,4); if(!c->fault) R[d]=x; break;
    case 14: cpu_write(c,R[n]+(i>>6&31),R[d],1); break;
    case 15: x=cpu_read(c,R[n]+(i>>6&31),1); if(!c->fault) R[d]=x; break;
    case 16: cpu_write(c,R[n]+(i>>6&31)*2,R[d],2); break;
    case 17: x=cpu_read(c,R[n]+(i>>6&31)*2,2); if(!c->fault) R[d]=x; break;
    case 18: cpu_write(c,R[13]+(i&255)*4,R[i>>8&7],4); break;
    case 19: x=cpu_read(c,R[13]+(i&255)*4,4); if(!c->fault) R[i>>8&7]=x; break;
    case 20: R[i>>8&7]=((pc+4)&~3u)+(i&255)*4; break;
    case 21: R[i>>8&7]=R[13]+(i&255)*4; break;
    case 22: case 23:
        if((i&0xff00)==0xb000){ x=(i&127)*4; R[13]=BIT(i,7)?R[13]-x:R[13]+x; }
        else if((i&0xf500)==0xb100){ if((R[d]==0)!=BIT(i,11)) R[15]=pc+4+((i>>3&31)|BIT(i,9)<<5)*2; }
        else if((i&0xff00)==0xb200){ x=R[n]; switch(i>>6&3){ case 0: x=(u32)SX(x,16); break; case 1: x=(u32)SX(x,8); break; case 2: x&=0xffff; break; default: x&=255; } R[d]=x; }
        else if((i&0xfe00)==0xb400){ u32 list=(i&255)|BIT(i,8)<<14, a=R[13]-count(list)*4; block(c,a,list,0,13,a,1); }
        else if((i&0xfe00)==0xbc00){ u32 list=(i&255)|BIT(i,8)<<15, a=R[13]; block(c,a,list,1,13,a+count(list)*4,1); }
        else if((i&0xff00)==0xba00){ x=R[n]; switch(i>>6&3){
            case 0: x=x<<24|(x&0xff00)<<8|(x>>8&0xff00)|x>>24; break; case 1: x=(x&0xff00ff)<<8|(x>>8&0xff00ff); break;
            case 3: x=(u32)SX((x&255)<<8|(x>>8&255),16); break; default: fail(c,F_UNDEFINED,0); } R[d]=x; }
        else if((i&0xff00)==0xbf00){ if(i&15) c->it=i&255; }   /* IT, or a hint */
        else fail(c,F_UNDEFINED,0);
        break;
    case 24: { u32 b=i>>8&7,a=R[b]; block(c,a,i&255,0,b,a+count(i&255)*4,1); break; }
    case 25: { u32 b=i>>8&7,a=R[b]; block(c,a,i&255,1,b,a+count(i&255)*4,1); break; }
    case 26: case 27:
        if((i>>8&15)>=14) fail(c,F_UNDEFINED,0);
        else if(cond(c,i>>8&15)) R[15]=pc+4+(u32)SX((i&255)<<1,9);
        break;
    case 28: R[15]=pc+4+(u32)SX((i&2047)<<1,12); break;
    }
}

void cpu_step(cpu_t *c){
    u32 pc=R[15], h=cpu_fetch(c,pc);
    if(c->fault) return;
    int run=1, in=c->it!=0;
    if(in){ run=cond(c,c->it>>4); c->it=(c->it&7)?(c->it&0xe0)|(c->it<<1&31):0; }
    if(h>=0xe800){
        u32 l=cpu_fetch(c,pc+2); if(c->fault) return;
        R[15]=pc+4;
        if(run) wide(c,h,l,pc);
    }else{
        R[15]=pc+2;
        if(run) narrow(c,h,pc,!in);
    }
    if(c->fault) R[15]=pc;
}
