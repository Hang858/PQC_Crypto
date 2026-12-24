// Tier-1 two-slot fixed-window candidate with register-sliding endpoints (100% bit-exact).
#define FIXED_GATE_Q48 UINT32_C(0x80000)
#include "coarse.h"
_Static_assert(BIT_MODE==128 && BIT_DIRECT_DIM==1792 && BIT_DIRECT_RADIUS2==65610448 &&
    BIT_DIRECT_COARSE_ANGLE_BITS==48 && BIT_DIRECT_FINE_ANGLE_BITS==90 &&
    BIT_DIRECT_KEYS==897 && BIT_DIRECT_PAIRS==896 && sizeof(polyvecy)==3584,
    "requires the standard BiT-128 parameters");
typedef bit_u128 Wide;
static inline Wide wide_sel(Wide a,Wide b,U bit){
    return bit_u128_xor(a,bit_u128_and(bit_u128_xor(a,b),bit_u128_mask(bit)));
}
static Wide inv90(Wide m){
    W a60=bit_u128_lo(bit_u128_shr_1_63(m,30));
    U a30=a60>>30;
    W r=(W)inv31(a30)<<29;
    W p=bit_fine_mul60(a60,bit_fine_mul60(r,r));
    r=(bit_fine_mul60(r,3*BIT_FINE_Q60-p)+1)>>1;
    Wide h=bit_u128_shl_1_63(bit_u128_from_u64(r),30);
    Wide e=bit_fine_mul90(m,bit_fine_mul90(h,h));
    return bit_u128_shr_1_63(bit_u128_add_u64(bit_fine_mul90(h,
        bit_u128_sub(bit_u128_from_parts(UINT64_C(3)<<26,0),e)),1),1);
}
typedef struct{W lo[2],angle[2];U hi[2],index[2],count;} Repair2;
static __attribute__((noinline)) U fine_slot(U raw_hi,W raw_lo,W raw_angle,U live,W suffix,int32_t out[2]){
    U keep=mask32(live);
    U hi=pick32(4,raw_hi,live);
    Wide gap=bit_u128_from_parts(hi,raw_lo);
    U s=scale_shift(hi)+1;
    Wide m=bit_u128_shr_1_63(bit_u128_shl_1_63(gap,2*s),6);
    Wide gain=bit_fine_mul90(m,inv90(m));
    U oct=raw_angle>>45;
    Wide angle=bit_u128_add_u64(bit_u128_shl_1_63(bit_u128_from_u64(raw_angle),42),suffix);
    Wide mask=bit_u128_from_parts((UINT64_C(1)<<23)-1,UINT64_MAX);
    Wide fold=bit_u128_and(bit_u128_xor(angle,bit_u128_mask(oct&1)),mask);
    Wide u=bit_u128_add_u64(bit_u128_shl_1_63(fold,3),4);
    Wide z=bit_fine_mul90(u,u);
    Wide x=bit_fine_mul90(bit_fine_alternating(cos90,13,z),gain);
    Wide y=bit_fine_mul90(bit_fine_mul90(u,bit_fine_alternating(sin90,12,z)),gain);
    U flip=(oct^(oct>>1))&1u,err=0;
    for(U i=0;i<2;i++){
        U neg=i?(oct>>2):(((oct+2)>>2)&1);
        Wide a=wide_sel(x,y,i^flip);
        Wide b=bit_fine_round_lt64(a,neg,13+s);
        W delta=bit_u128_lo(b)-BIT_FINE_HALF_Q64;
        err|=bit_ct_le_u64(delta+4,8);
        int32_t v=bit_fine_round_64(b,neg);
        out[i]=(int32_t)((U)(v*(1-2*(int32_t)neg))&keep);
    }
    return live&err;
}
static __attribute__((noinline)) void endpoints(const U *hi,W *lo){
    U prev_h=hi[0];
    U acc0=(U)lo[0],acc1=(U)(lo[0]>>32);
    for(U i=1;i<=896;i++){
        U cur_h=hi[i];
        W cur=lo[i];
        U cur0=(U)cur,cur1=(U)(cur>>32);
        U b0=bit_ct_barrier_u32(cur0<acc0);
        U d_hi=cur1-acc1;
        U lt=bit_ct_barrier_u32(cur1<acc1)|bit_ct_barrier_u32(d_hi<b0);
        U m=mask32(ct_eq(cur_h,prev_h)&lt);
        U x0=(cur0^acc0)&m,x1=(cur1^acc1)&m;
        lo[i-1]=((W)(acc1^x1)<<32)|(acc0^x0);
        acc0=cur0^x0;acc1=cur1^x1;
        prev_h=cur_h;
    }
    lo[896]=((W)acc1<<32)|acc0;
    U h2=hi[896],h1=hi[895];
    U min0=(U)lo[895],min1=(U)(lo[895]>>32);
    for(int i=894;i>=0;i--){
        U h0=hi[i];
        W cur=lo[i];
        U cur0=(U)cur,cur1=(U)(cur>>32);
        U b0=bit_ct_barrier_u32(min0<cur0);
        U d_hi=min1-cur1;
        U lt=bit_ct_barrier_u32(min1<cur1)|bit_ct_barrier_u32(d_hi<b0);
        U m=mask32(ct_eq(h0,h2)&lt);
        min0=cur0^((cur0^min0)&m);
        min1=cur1^((cur1^min1)&m);
        lo[i]=((W)min1<<32)|min0;
        h2=h1;h1=h0;
    }
}
static __attribute__((noinline)) Wide produce2(polyvecy *y,bit_direct_ref_workspace *ws,Repair2 *r,W *T){
    _Static_assert(sizeof(poly)==512 && sizeof(polyvecy)==3584, "contiguous polyvecy layout");
    U a=0,b=0,c=0;
    W T_acc=0;
    int32_t cross_acc=0;
    U slot=1u,r_cnt=0;
    U idx0=0,idx1=0,hi0=0,hi1=0;
    W lo0=0,lo1=0,ang0=0,ang1=0;
    const U *hp=ws->high;
    const W *lp=ws->low;
    const uint8_t *ap=ws->packed_angles;
    int16_t *dst=y->vec[0].coeffs;
    for(U i=0;i<896u;i++,hp++,lp++,ap+=6,dst+=2){
        U h=hp[0],hn=hp[1];
        W l=lp[0],ln=lp[1];
        W diff;
        U borrow=bit_ct_sub64_borrow(ln,l,&diff);
        U gh=(hn-h-borrow)&mask32(ct_eq(hn,h)^1u);
        U good=mask32(ct_lt(gh,4)^1u); gh&=good;
        U g0=(U)diff&good,g1=(U)(diff>>32)&good;
        W gl=((W)g1<<32)|g0;
        U s0=a+g0,carry=bit_ct_barrier_u32(s0<a);
        U p1=b+g1,s1=p1+carry;
        c+=gh+(bit_ct_barrier_u32(p1<b)|bit_ct_barrier_u32(s1<p1));
        a=s0;b=s1;
        W ang=load_angle48_h16(ap);
        U f=fixed_pair(gl,ang,gh,good,dst,&T_acc,&cross_acc);
        U m0=mask32(f&(slot&1u));
        U m1=mask32(f&((slot>>1)&1u));
        W w0=((W)m0<<32)|m0, w1=((W)m1<<32)|m1;
        idx0|=i&m0; hi0|=gh&m0; lo0|=gl&w0; ang0|=ang&w0;
        idx1|=i&m1; hi1|=gh&m1; lo1|=gl&w1; ang1|=ang&w1;
        slot=(slot<<f)&3u;
        r_cnt+=f;
    }
    *T=T_acc+(W)(int64_t)cross_acc;
    r->index[0]=idx0; r->index[1]=idx1; r->hi[0]=hi0; r->hi[1]=hi1;
    r->lo[0]=lo0; r->lo[1]=lo1; r->angle[0]=ang0; r->angle[1]=ang1; r->count=r_cnt;
    return bit_u128_from_parts(c,((W)b<<32)|a);
}
static __attribute__((noinline)) W apply_two(polyvecy *y,const Repair2 *r,const int32_t f0[2],const int32_t f1[2]){
    U ok=ct_lt(r->count,3);
    U idx0=pick32(896,r->index[0],ok&ct_lt(0,r->count));
    U idx1=pick32(896,r->index[1],ct_eq(r->count,2));
    U norm=0;
    int16_t *dst=y->vec[0].coeffs;
    const U f00=(U)f0[0], f01=(U)f0[1], f10=(U)f1[0], f11=(U)f1[1];
    for(U k=0;k<896u;k++,dst+=2){
        U m0=mask32(ct_eq(k,idx0));
        U m1=mask32(ct_eq(k,idx1));
        int32_t a=(int32_t)bit_ct_select32((U)(int32_t)dst[0],f00,m0);
        int32_t b=(int32_t)bit_ct_select32((U)(int32_t)dst[1],f01,m0);
        a=(int32_t)bit_ct_select32((U)a,f10,m1);
        b=(int32_t)bit_ct_select32((U)b,f11,m1);
        dst[0]=(int16_t)a;dst[1]=(int16_t)b;
        norm+=(U)(a*a)+(U)(b*b);
    }
    return norm;
}
typedef struct{W norm,T;Wide active,span;U count,ambiguous;} Evidence;
__attribute__((noinline)) int fixed_attempt(polyvecy *y,bit_direct_ref_workspace *ws,const W coin[2],Evidence *e){
    sort_high(ws->high);
    endpoints(ws->high,ws->low);
    e->span=bit_u128_sub(bit_u128_from_parts(ws->high[896],ws->low[896]),
                         bit_u128_from_parts(ws->high[0],ws->low[0]));
    Repair2 r={0};
    e->T=0;e->active=produce2(y,ws,&r,&e->T);
    int32_t f0[2],f1[2];
    e->count=r.count;
    U ok=ct_lt(e->count,3);
    U err0=fine_slot(r.hi[0],r.lo[0],r.angle[0],ok&ct_lt(0,e->count),ws->suffix[0],f0);
    U err1=fine_slot(r.hi[1],r.lo[1],r.angle[1],ct_eq(e->count,2),ws->suffix[1],f1);
    e->ambiguous=err0|err1;
    e->norm=apply_two(y,&r,f0,f1);
    bit_zeroize(&r,sizeof r);bit_zeroize(f0,sizeof f0);bit_zeroize(f1,sizeof f1);
    return bit_direct_accept(e->norm,e->T,e->span,e->active,e->count,e->ambiguous,ok,coin);
}
