// Tactful Digits sound engine. One block of code makes every sound: instruments, effects, mixing, master.
typedef float f32; typedef double f64; typedef unsigned char u8; typedef short i16; typedef unsigned u32;
#define EX(n) __attribute__((export_name(#n)))
#define I static inline
#define CH 32
#define NT 25
#define NV 96
#define NX 400
#define PI 3.14159265358979f
#define TAU 6.28318530717958f
static f32 SR=48000,ISR=1/48000.f;
I f32 cl(f32 x,f32 a,f32 b){return x<a?a:x>b?b:x;} I f32 mn(f32 a,f32 b){return a<b?a:b;} I f32 mx(f32 a,f32 b){return a>b?a:b;} I f32 ab(f32 x){return __builtin_fabsf(x);} I f32 fl(f32 x){return __builtin_floorf(x);} I f32 sq(f32 x){return __builtin_sqrtf(x);} I f32 mixf(f32 a,f32 b,f32 t){return a+(b-a)*t;}
void*memset(void*d,int c,unsigned long n){u8*p=d;while(n--)*p++=c;return d;} void*memcpy(void*d,const void*s,unsigned long n){u8*p=d;const u8*q=s;while(n--)*p++=*q++;return d;}
// 2^x and log2, good to about seven digits
I f32 pw2(f32 x){x=cl(x,-60,60);f32 i=fl(x),f=x-i;union{int i;f32 f;}u;u.i=((int)i+127)<<23;return u.f*(1+f*(.693147181f+f*(.240226507f+f*(.0555041087f+f*(.00961812911f+f*(.00133335581f+f*.000154035304f))))));}
I f32 lg2(f32 x){union{f32 f;int i;}u;u.f=x<1e-30f?1e-30f:x;int e=(u.i>>23)-127;u.i=(u.i&0x7fffff)|0x3f800000;f32 m=u.f;if(m>1.41421356f){m*=.5f;e++;}f32 y=(m-1)/(m+1),z=y*y;return e+2.88539008f*y*(1+z*(.333333333f+z*(.2f+z*(.142857143f+z*.111111111f))));}
I f32 ex(f32 x){return pw2(x*1.44269504f);} I f32 pw(f32 a,f32 b){return a<=0?0:pw2(b*lg2(a));} I f32 dB(f32 x){return pw2(x*.166096405f);}
I f32 sn(f32 x){x*=.159154943f;x-=fl(x+.5f);x*=TAU;if(x>PI*.5f)x=PI-x;else if(x<-PI*.5f)x=-PI-x;f32 z=x*x;return x*(1+z*(-.166666667f+z*(.00833333333f+z*(-.000198412698f+z*2.75573192e-6f))));}
I f32 cs(f32 x){return sn(x+PI*.5f);} I f32 tn(f32 x){return sn(x)/mx(1e-6f,cs(x));} I f32 sn1(f32 p){return sn(p*TAU);}
I f32 th(f32 x){x=cl(x,-4.9f,4.9f);f32 z=x*x;return x*(135135+z*(17325+z*(378+z)))/(135135+z*(62370+z*(3150+z*28)));}
static u32 sd=12345; I u32 rnu(){sd^=sd<<13;sd^=sd>>17;sd^=sd<<5;return sd;} I f32 rn(){return (rnu()>>8)*(1/16777216.f);} I f32 rb(){return rn()*2-1;}
I f32 kof(f32 sec,int n){return sec<1e-5f?1:1-ex(-n*ISR/sec);} I f32 mtof(f32 n){return 440*pw2((n-69)*(1/12.f));}
// ── Memory: blocks in powers of two, given back and reused
extern u8 __heap_base; static u32 hp; static void*fre[32];
static void*al(u32 n){n+=16;int k=6;while((1u<<k)<n)k++;u32*p=fre[k];if(p)fre[k]=*(void**)(p+2);else{if(!hp)hp=((u32)&__heap_base+15)&~15u;p=(u32*)hp;hp+=1u<<k;u32 have=__builtin_wasm_memory_size(0)*65536u;if(hp>have){u32 need=(hp-have+65535)/65536;if((int)__builtin_wasm_memory_grow(0,need<64?64:need)<0){if((int)__builtin_wasm_memory_grow(0,need)<0){hp-=1u<<k;return 0;}}}}
  p[0]=k;memset(p+4,0,(1u<<k)-16);return p+4;}
static void fr(void*v){if(!v)return;u32*p=(u32*)v-4;int k=p[0];*(void**)(p+2)=fre[k];fre[k]=p;}
// ── Fourier transform, used for building waves and for smearing
static f32 fC[2048],fS[2048];
static void fft(f32*re,f32*im,int n,int inv){for(int i=1,j=0;i<n;i++){int b=n>>1;for(;j&b;b>>=1)j^=b;j^=b;if(i<j){f32 t=re[i];re[i]=re[j];re[j]=t;t=im[i];im[i]=im[j];im[j]=t;}}
  for(int z=2;z<=n;z<<=1){int h=z>>1,st=4096/z;for(int i=0;i<n;i+=z)for(int k=0;k<h;k++){f32 wr=fC[k*st],wi=inv?fS[k*st]:-fS[k*st];int a=i+k,b=a+h;f32 xr=re[b]*wr-im[b]*wi,xi=re[b]*wi+im[b]*wr;re[b]=re[a]-xr;im[b]=im[a]-xi;re[a]+=xr;im[a]+=xi;}}if(inv)for(int i=0;i<n;i++){re[i]/=n;im[i]/=n;}}
// ── Waves: each kept at several levels of detail, so high notes never fold back as harshness
#define WN 2048
typedef struct{int lv,top;f32*d;}Wave; // d: lv tables of WN+4
static Wave W[4];static f32 fr_[4096],fi_[4096];
static void wbuild(Wave*w,const f32*a,const f32*b,int H){int lv=1;while((H>>(lv-1))>1)lv++;if(w->lv!=lv){fr(w->d);w->d=al(lv*(WN+4)*4);w->lv=lv;}w->top=H;if(!w->d){w->lv=0;return;}
  for(int l=0;l<lv;l++){int m=H>>l;memset(fr_,0,WN*4);memset(fi_,0,WN*4);for(int k=1;k<=m&&k<WN/2;k++){f32 s=l||m>64?cs(PI*.5f*k/(m+1)):1;s=m>8?mixf(1,s,.35f):1;fr_[k]=a[k]*.5f*s;fi_[k]=-b[k]*.5f*s;fr_[WN-k]=fr_[k];fi_[WN-k]=-fi_[k];}fft(fr_,fi_,WN,1);f32*o=w->d+l*(WN+4);for(int i=0;i<WN;i++)o[i+1]=fr_[i]*WN;o[0]=o[WN];o[WN+1]=o[1];o[WN+2]=o[2];o[WN+3]=o[3];}}
I const f32*wlev(const Wave*w,f32 inc){int k=0;f32 h=w->top*inc;while(h>.47f&&k<w->lv-1){h*=.5f;k++;}return w->d+k*(WN+4);}
I f32 rd(const f32*t,f32 ph){f32 x=ph*WN;int i=(int)x;f32 f=x-i;const f32*p=t+i+1;f32 c=(p[1]-p[-1])*.5f,v=p[0]-p[1],w=c+v,a=w+v+(p[2]-p[0])*.5f,b=w+a;return((a*f-b)*f+c)*f+p[0];}
I f32 h4(f32 y0,f32 y1,f32 y2,f32 y3,f32 f){f32 c=(y2-y0)*.5f,v=y1-y2,w=c+v,a=w+v+(y3-y1)*.5f,b=w+a;return((a*f-b)*f+c)*f+y1;}
// ── Filters that stay calm however fast they are moved
typedef struct{f32 a,b;}S2; typedef struct{f32 g,k,a1,a2,a3;}SC;
I SC svc(f32 f,f32 Q){SC c;f32 w=PI*cl(f,8,SR*.47f)*ISR;c.g=tn(w);c.k=1/mx(.05f,Q);c.a1=1/(1+c.g*(c.g+c.k));c.a2=c.g*c.a1;c.a3=c.g*c.a2;return c;}
I void sv(S2*s,const SC*c,f32 x,f32*lp,f32*bp){f32 v3=x-s->b,v1=c->a1*s->a+c->a2*v3,v2=s->b+c->a2*s->a+c->a3*v3;s->a=2*v1-s->a;s->b=2*v2-s->b;*lp=v2;*bp=v1;}
I f32 svlp(S2*s,const SC*c,f32 x){f32 l,b;sv(s,c,x,&l,&b);return l;} I f32 svbp(S2*s,const SC*c,f32 x){f32 l,b;sv(s,c,x,&l,&b);return b*c->k;} I f32 svhp(S2*s,const SC*c,f32 x){f32 l,b;sv(s,c,x,&l,&b);return x-c->k*b-l;}
I f32 op(f32*s,f32 k,f32 x){return *s+=(x-*s)*k;} I f32 opk(f32 f){return 1-ex(-TAU*cl(f,1,SR*.49f)*ISR);}
// Four-pole ladder with a soft top
typedef struct{f32 s[4];}Lad;
I f32 lad(Lad*l,f32 g,f32 r,f32 x){f32 G=g/(1+g),G2=G*G,S=(l->s[0]*G2*G+l->s[1]*G2+l->s[2]*G+l->s[3])/(1+g),u=th((x*(1+r*.35f)-r*S)/(1+r*G2*G2));for(int i=0;i<4;i++){f32 v=(u-l->s[i])*G,y=v+l->s[i];l->s[i]=y+v;u=y;}return u;}
// ── Twice the detail, for anything that bends the wave
#define HBN 23
static f32 hb[HBN]; typedef struct{f32 u[16],d[32];int ui,di;}OS;
static void hbinit(){f32 s=0;for(int i=0;i<HBN;i++){int m=i-HBN/2;f32 w=.42f+.5f*cs(PI*m/(HBN/2+1.f))+.08f*cs(TAU*m/(HBN/2+1.f));hb[i]=m?(m&1?sn(PI*m*.5f)/(PI*m):0)*w:.5f;s+=hb[i];}for(int i=0;i<HBN;i++)hb[i]/=s;}
I void osup(OS*o,f32 x,f32*a,f32*b){o->ui=(o->ui+1)&15;o->u[o->ui]=x;f32 s=0;for(int j=0;j<12;j++)s+=o->u[(o->ui-j)&15]*hb[j*2];*a=s*2;*b=o->u[(o->ui-5)&15]*hb[11]*2;}
I f32 osdn(OS*o,f32 a,f32 b){o->di=(o->di+1)&31;o->d[o->di]=a;o->di=(o->di+1)&31;o->d[o->di]=b;f32 s=o->d[(o->di-11)&31]*hb[11];for(int j=0;j<12;j++)s+=o->d[(o->di-j*2)&31]*hb[j*2];return s;}
// ── Recordings
typedef struct{int id,len,fmt,ready;f32 sr;void*d;}Smp; static Smp sm[256];
I Smp*smp(int id){return id>0&&id<256&&sm[id].d&&sm[id].ready?&sm[id]:0;}
I f32 sat(const Smp*s,int i){if(i<0||i>=s->len)return 0;return s->fmt?((i16*)s->d)[i]*(1/32767.f):((f32*)s->d)[i];}
I f32 srd(const Smp*s,f64 p){int i=(int)p;if(p<0)i--;f32 f=p-i;return h4(sat(s,i-1),sat(s,i),sat(s,i+1),sat(s,i+2),f);}
