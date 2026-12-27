#include "core.h"
#include "voices.h"
#include "fx.h"
// ── The mix
static Ec*sE;static Rm*sR;static f32 mvT=.85f,mv_=.85f,lfT=20000,lfC=20000,rSz=.55f,rDc=2.4f,eD=.5f,eF=.42f,eT=3200;static S2 lfS[2];static int mfx[64],nm,tapT=-1;static f32 clk=9,clkF;static int sFresh=1;
// The record under your finger: a sample played at whatever speed the hand moves
static struct{int trk,sid;f64 q;f32 sp,spT,g,gT;S2 dc;}scx;
typedef struct{f32 l[KQ],r[KQ];int w;f32 f,q,lo;int rep,on;f32 pl;int s0,ph;f32 rg;f32 thr,thT;Ec*e;f32 sp;f64 rp;int stop;f32 sx;S2 a[2],b[2];f32 fc,hc,q1;}Hd;static Hd*hd;
#define LAH 96
static f32 laL[256],laR[256],lg_=1;static int law;static f32 mpk[NT+1];static f32 meter[NT*2+4+NX];static f32 outL[512],outR[512],tapB[512];
// Tracks can sit inside other tracks. What feeds a track is always worked out before the track itself.
static u8 oq[NT];static void order(){int k=0;for(int d=5;d>=0;d--)for(int i=0;i<NT-1;i++){int q=0,p=i;while(tk[p].up>0&&q<6){p=tk[p].up-1;q++;}if((q<5?q:5)==d)oq[k++]=i;}}
EX(init)void init(f32 sr){SR=sr;ISR=1/sr;for(int i=0;i<2048;i++){fC[i]=cs(TAU*i/4096);fS[i]=sn(TAU*i/4096);}for(int i=0;i<=1024;i++)hann[i]=.5f-.5f*cs(TAU*i/1024);hbinit();for(int i=0;i<8192;i++)nz_[i]=rb();
  static f32 a[1025],b[1025];memset(a,0,sizeof a);memset(b,0,sizeof b);b[1]=1;wbuild(&W[0],a,b,1);b[1]=0;for(int k=1;k<=1024;k++){int o=k&1;b[k]=o?8/(PI*PI*k*k)*((k>>1)&1?-1:1):0;}wbuild(&W[1],a,b,1024);for(int k=1;k<=1024;k++)b[k]=2/(PI*k)*(k&1?1:-1)*.92f;wbuild(&W[2],a,b,1024);for(int k=1;k<=1024;k++)b[k]=k&1?4/(PI*k)*.9f:0;wbuild(&W[3],a,b,1024);
  sE=al(sizeof(Ec));sR=al(sizeof(Rm));for(int i=0;i<NT;i++){tk[i].vol=tk[i].tv=.75f;tk[i].on=tk[i].ton=1;tk[i].aut=tk[i].ta=1;}for(int i=0;i<NT-1;i++)oq[i]=i;}
EX(buf_out)f32*buf_out(){return outL;} EX(buf_tap)f32*buf_tap(){return tapB;} EX(buf_meter)f32*buf_meter(){return meter;} EX(meter_len)int meter_len(){return NT*2+4+NX;}
static f32 scr[4096];EX(scratch)f32*scratch(){return scr;}
EX(smp_new)void*smp_new(int id,int len,int fmt,f32 sr){Smp*s=&sm[id&255];if(s->d){for(int i=0;i<NV;i++)if(vv[i].on&&vv[i].sid==id&&(vv[i].type==GRAIN||vv[i].type==TAPE||vv[i].type==SKINS))vv[i].on=0;fr(s->d);}s->ready=0;s->d=al(len*(fmt?2:4)+16);s->len=len;s->fmt=fmt;s->sr=sr;s->id=id;return s->d;}
EX(smp_ok)void smp_ok(int id){sm[id&255].ready=1;} EX(smp_free)void smp_free(int id){Smp*s=&sm[id&255];for(int i=0;i<NV;i++)if(vv[i].on&&vv[i].sid==id&&(vv[i].type==GRAIN||vv[i].type==TAPE||vv[i].type==SKINS))vv[i].on=0;fr(s->d);s->d=0;s->ready=0;}
static V*vid(int id){for(int i=0;i<NV;i++)if(vv[i].on&&vv[i].id==id)return&vv[i];return 0;}
static void xfree(int i){X*x=&fx[i];if(!x->used)return;fr(x->s);x->s=0;x->used=0;}
EX(ev)void ev(int o,int a,int b,int c,f32 x,f32 y,f32 z,f32 w){switch(o){
  case 0:note(a,b,c,x,(int)y,z,w);break;
  case 27:if(a<NT-1){tk[a].up=b+1;order();}break;
  case 1:{V*v=vid(b);if(v&&v->type!=SKINS){v->stage=3;v->sT=c?.009f:x>0?x:0;}else if(v)v->stage=9;break;}
  case 2:{V*v=vid(b);if(v)v->bdT=x;break;} case 3:{V*v=vid(b);if(v)v->exT=x;break;}
  case 4:if(a<NT&&b<128)tk[a].p[b]=x;break;
  case 5:{Trk*t=&tk[a];f32 k=y>0?y:.012f;switch(b){case 0:t->tv=x;break;case 1:t->tp=x;break;case 2:t->tr=x;break;case 3:t->te=x;break;case 4:t->ton=x;break;case 5:t->ta=x;t->ka=k;break;}if(z>0){t->vol=t->tv;t->pan=t->tp;t->room=t->tr;t->echo=t->te;t->on=t->ton;t->aut=t->ta;}break;}
  case 6:{X*q=&fx[a];xfree(a);memset(q,0,sizeof(X));q->type=b;q->used=1;q->tail=c;q->fresh=1;q->gk=.005f;break;}
  case 7:xfree(a);break;
  case 8:if(b<16){fx[a].t[b]=x;if(c)fx[a].p[b]=fx[a].q[b]=x;}else fx[a].st[(b-16)&15]=x;break;
  case 9:fx[a].gt=x;fx[a].gk=y>0?y:.005f;if(c)fx[a].g=x;break;
  case 11:if(a<NT-1){if(c<0)tk[a].nfx=0;else if(tk[a].nfx<40)tk[a].fx[tk[a].nfx++]=c;}else{if(c<0)nm=0;else if(nm<64)mfx[nm++]=c;}break;
  case 13:beat=(f64)x+(f64)y;bps=mx(.2f,z/60);playing=b;if(w>0)barB=w;break;
  case 14:switch(b){case 0:mvT=x;if(c)mv_=x;break;case 1:lfT=x;break;case 2:rSz=x;break;case 3:rDc=x;break;case 4:eD=x;break;case 5:eF=x;break;case 6:eT=x;break;}break;
  case 15:if(!hd){hd=al(sizeof(Hd));if(!hd)break;hd->f=.5f;hd->fc=20000;hd->hc=15;hd->sp=1;hd->q1=1;}if(b==0)hd->f=x;else if(b==1)hd->q=x;else if(b==2){int r=(int)x;if(r&&!hd->rep){hd->on=0;hd->s0=-1;}hd->rep=r;}else if(b==3)hd->thT=x>.5f;else if(b==4)hd->stop=x>.5f;else hd->lo=x;break;
  case 16:clk=0;clkF=b?1760:1180;break;
  case 17:{Trk*t=&tk[a];t->used=b>=0;if(b>=0)t->type=b;if(b<0){t->nfx=0;t->up=0;order();for(int i=0;i<NV;i++)if(vv[i].on&&(vv[i].trk==a||vv[i].out==a))vv[i].on=0;fr(t->w[0].d);fr(t->w[1].d);t->w[0].d=t->w[1].d=0;t->w[0].lv=t->w[1].lv=0;}t->quiet=0;break;}
  case 18:tk[a].smps[b&7]=c;break;
  case 19:tapT=a;break;
  case 20:for(int i=0;i<NV;i++)if(vv[i].on&&(a<0||vv[i].trk==a)&&(!b||!vv[i].ch)){vv[i].stage=vv[i].type==SKINS?9:3;vv[i].sT=.009f;}break;
  case 21:xx[a]=x;if(b>0)xx[a+1]=y;if(b>1)xx[a+2]=z;if(b>2)xx[a+3]=w;break;
  case 22:{static f32 A[65],B[65];memset(A,0,sizeof A);memset(B,0,sizeof B);for(int k=1;k<c;k++){A[k]=scr[k];B[k]=scr[64+k];}wbuild(&tk[a].w[b],A,B,c-1);break;}// harmonics of a drawn wave
  case 26:if(c>=0){scx.trk=a;scx.sid=b;if(c==1){scx.q=x;scx.sp=y;}}scx.spT=y;scx.gT=c<0?0:z;break;
  case 24:drum(a,b,c,x,y,(int)z);break;
  case 25:nvMax=a<16?16:a>NV?NV:a;for(int i=nvMax;i<NV;i++)if(vv[i].on){vv[i].stage=vv[i].type==SKINS?9:3;vv[i].sT=.01f;}break;
  case 23:sd=(u32)a|1;for(int i=0;i<8192;i++)nz_[i]=rb();nzi=0;break;}}
static void handRun(f32*L,f32*R,int n){Hd*h=hd;int M=KQ-1;f32 u=h->f;int free_=ab(u-.5f)<1e-3f;f32 fc=free_||u>.5f?20000:120*pw2(u*14.6f),hc=mx(h->lo>0?60+h->lo*900:15,u>.5f&&!free_?15*pw2((u-.5f)*16):15),k=kof(free_?.06f:.02f,n);h->fc*=pw(fc/h->fc,k);h->hc*=pw(hc/h->hc,k);SC a=svc(h->fc,free_?.75f:dB(1+h->q*14)),b=svc(h->hc,free_?.75f:dB(1+h->q*10));int byA=h->fc>19000,byB=h->hc<16;static const f32 RB[4]={.5f,.25f,.125f,.0625f};
  for(int j=0;j<n;j++){int w=h->w;h->l[w&M]=L[j];h->r[w&M]=R[j];
    if(h->rep){f32 le=mx(200,mn(KQ/2-9,RB[(h->rep-1)&3]/bps*SR));if(h->s0<0){f64 b4=beat+j*bps*ISR;b4*=4;if(!playing||b4-(int)b4<.02||h->on++>(int)(SR*.25f/bps)){h->s0=w;h->ph=0;h->pl=le;}}if(h->s0>=0){if(h->ph>=(int)le&&w-h->s0>=(int)le){int p=h->ph%(int)le;f32 g=mn(1,mn(p/60.f,((int)le-p)/60.f));L[j]=h->l[(h->s0+p)&M]*g;R[j]=h->r[(h->s0+p)&M]*g;}h->ph++;}}
    if(h->stop||h->sp<.999f){if(h->stop){if(h->sp>=1){h->rp=w-2;h->sp=.9999f;}h->sp=mx(0,h->sp-1/(SR*.85f));h->rp+=h->sp;f32 g=mn(1,h->sp*3);L[j]=l2(h->l,M,h->rp)*g;R[j]=l2(h->r,M,h->rp)*g;h->sx=0;}else{h->sx+=1/(SR*.06f);f32 g=mn(1,h->sx);L[j]*=g;R[j]*=g;if(g>=1)h->sp=1;}}
    h->w++;if(!byA){L[j]=svlp(&h->a[0],&a,L[j]);R[j]=svlp(&h->a[1],&a,R[j]);}if(!byB){L[j]=svhp(&h->b[0],&b,L[j]);R[j]=svhp(&h->b[1],&b,R[j]);}}
  if(h->thT>0||h->thr>1e-4f||h->e){if(!h->e)h->e=al(sizeof(Ec));if(h->e){static f32 a_[CH],b_[CH];f32 g0=h->thr;h->thr+=((h->thT>0?.9f:0)-h->thr)*kof(.02f,n);for(int j=0;j<n;j++){f32 g=mixf(g0,h->thr,(j+1.f)/n);a_[j]=L[j]*g;b_[j]=R[j]*g;}echoRun(h->e,a_,b_,n,.75f/bps,.72f,.72f,2600,.7f,.05f,0);for(int j=0;j<n;j++){L[j]+=a_[j]*.8f;R[j]+=b_[j]*.8f;}}}}
static void chunk(f32*oL,f32*oR,f32*tp,int n){static Buf bus,rs,es;memset(&bus,0,sizeof bus);memset(&rs,0,sizeof rs);memset(&es,0,sizeof es);f32 in=1.f/n;
  static u8 act[NT];memset(act,0,sizeof act);for(int i=0;i<NV;i++)if(vv[i].on){int t=vv[i].out;if(!act[t]){act[t]=1;memset(&tk[t].b,0,sizeof(Buf));}vrender(&vv[i],n);}
  if(scx.gT>0||scx.g>1e-4f){Smp*s=smp(scx.sid);int t=scx.trk;if(s&&tk[t].used){if(!act[t]){act[t]=1;memset(&tk[t].b,0,sizeof(Buf));}f32 kg=opk(30),ks=opk(24);for(int j=0;j<n;j++){scx.g+=(scx.gT-scx.g)*kg;scx.sp+=(scx.spT-scx.sp)*ks;scx.q+=scx.sp*ISR;f64 D=(f64)s->len/s->sr;if(scx.q<0)scx.q=0;if(scx.q>D)scx.q=D;f32 y=srd(s,scx.q*s->sr)*scx.g*mn(1,ab(scx.sp)*14);tk[t].b.l[j]+=y;tk[t].b.r[j]+=y;}}else scx.g=0;}
  if(tapT>=0)memset(tp,0,n*4);
  for(int o_=0;o_<NT-1;o_++){int i=oq[o_];Trk*t=&tk[i];if(!t->used)continue;f32 v0=t->vol*t->aut*t->on,p0=t->pan,r0=t->room,e0=t->echo;f32 k=kof(.012f,n);t->vol+=(t->tv-t->vol)*k;t->pan+=(t->tp-t->pan)*k;t->room+=(t->tr-t->room)*k;t->echo+=(t->te-t->echo)*k;t->on+=(t->ton-t->on)*k;if(ab(t->ton-t->on)<1e-4f)t->on=t->ton;t->aut+=(t->ta-t->aut)*kof(t->ka>0?t->ka:.012f,n);
    if(!act[i]){t->quiet+=n;if(t->quiet>(int)(SR*7)||!t->nfx){t->peak*=.9f;continue;}memset(&t->b,0,sizeof(Buf));}else t->quiet=0;
    f32*L=t->b.l,*R=t->b.r;f32 pk=0;for(int j=0;j<n;j++)pk+=ab(L[j])+ab(R[j]);if(!(pk<200*CH)){for(int q=0;q<NV;q++)if(vv[q].on&&vv[q].out==i)vv[q].on=0;memset(&t->b,0,sizeof(Buf));t->bad++;}
    for(int q=0;q<t->nfx;q++){f32 z=xrun(&fx[t->fx[q]],L,R,n);if(z>1e-5f&&t->quiet>(int)SR)t->quiet=(int)SR;}
    f32 v1=t->vol*t->aut*t->on;if(tapT==i)for(int j=0;j<n;j++)tp[j]=(L[j]+R[j])*.5f;pk=0;f32 a0=cs((p0+1)*PI*.25f)*1.41421f,a1=cs((t->pan+1)*PI*.25f)*1.41421f,b0=sn((p0+1)*PI*.25f)*1.41421f,b1=sn((t->pan+1)*PI*.25f)*1.41421f;if(p0==0&&t->pan==0)a0=a1=b0=b1=1;
    f32*OL=bus.l,*OR=bus.r,sg=1;if(t->up>0&&tk[t->up-1].used){int p=t->up-1;if(!act[p]){act[p]=1;memset(&tk[p].b,0,sizeof(Buf));}OL=tk[p].b.l;OR=tk[p].b.r;for(int q=0;q<5&&p>=0;q++){sg*=tk[p].vol*tk[p].aut*tk[p].on;p=tk[p].up-1;}}
    for(int j=0;j<n;j++){f32 u=(j+1)*in,v=mixf(v0,v1,u),l=L[j]*v*mixf(a0,a1,u),r=R[j]*v*mixf(b0,b1,u);OL[j]+=l;OR[j]+=r;f32 q=mixf(r0,t->room,u);q*=sg;rs.l[j]+=l*q;rs.r[j]+=r*q;q=mixf(e0,t->echo,u)*sg;es.l[j]+=l*q;es.r[j]+=r*q;pk=mx(pk,mx(ab(l),ab(r)));}t->peak=mx(pk,t->peak*.985f);}
  roomRun(sR,rs.l,rs.r,n,rSz,rDc,.45f,sFresh);echoRun(sE,es.l,es.r,n,eD/bps,eF,eF,eT,.8f,.1f,sFresh);sFresh=0;for(int j=0;j<n;j++){bus.l[j]+=rs.l[j]+es.l[j];bus.r[j]+=rs.r[j]+es.r[j];}
  f32*L=bus.l,*R=bus.r;f32 pk=0;for(int j=0;j<n;j++)pk+=ab(L[j])+ab(R[j]);if(!(pk<500*CH)){memset(&bus,0,sizeof bus);memset(sR,0,sizeof(Rm));memset(sE,0,sizeof(Ec));sFresh=1;}
  for(int q=0;q<nm;q++){if(mfx[q]==-1)continue;xrun(&fx[mfx[q]],L,R,n);}
  lfC*=pw(lfT/lfC,kof(.03f,n));if(lfC<19000){SC c=svc(lfC,.9f);for(int j=0;j<n;j++){L[j]=svlp(&lfS[0],&c,L[j]);R[j]=svlp(&lfS[1],&c,R[j]);}}
  if(hd)handRun(L,R,n);if(tapT==NT-1)for(int j=0;j<n;j++)tp[j]=(L[j]+R[j])*.5f;
  f32 m0=mv_;mv_+=(mvT-mv_)*kof(.012f,n);f32 m1=mv_,kr=kof(.09f,1);
  // Look a moment ahead, so peaks are eased down before they arrive
  for(int j=0;j<n;j++){f32 g=mixf(m0,m1,(j+1)*in),l=L[j]*g,r=R[j]*g,p=mx(ab(l),ab(r)),t=p>.89f?.89f/p:1;laL[law&255]=l;laR[law&255]=r;law++;static f32 hold=1;static int hc;if(t<hold){hold=t;hc=LAH;}else if(hc>0)hc--;else hold+=(t-hold)*kr;lg_+=(hold-lg_)*.045f;l=laL[(law-1-LAH)&255]*lg_;r=laR[(law-1-LAH)&255]*lg_;f32 a=ab(l);if(a>.89f)l=(l<0?-1:1)*(.89f+.1f*th((a-.89f)*10));a=ab(r);if(a>.89f)r=(r<0?-1:1)*(.89f+.1f*th((a-.89f)*10));if(clk<.12f){f32 c=.18f*sn(TAU*clkF*clk)*ex(-clk/.015f)*mn(1,clk*2000);l+=c;r+=c;clk+=ISR;}if(l!=l)l=0;if(r!=r)r=0;oL[j]=l;oR[j]=r;mpk[NT]=mx(mpk[NT]*.9995f,mx(ab(l),ab(r)));}
  kickT+=n*ISR;if(playing)beat+=(f64)n*bps*ISR;}
EX(run)void run(int n){int i=0;while(i<n){int m=n-i<CH?n-i:CH;chunk(outL+i,outR+i,tapB+i,m);i+=m;}}
EX(right)f32*right(){return outR;}
EX(meters)int meters(){int nv=0;for(int i=0;i<NV;i++)nv+=vv[i].on;for(int i=0;i<NT;i++){meter[i]=tk[i].peak;meter[NT+i]=tk[i].bad;}meter[NT*2]=mpk[NT];meter[NT*2+1]=nv;meter[NT*2+2]=lg_;int b=0;for(int i=0;i<NX;i++){meter[NT*2+4+i]=fx[i].mt;b+=fx[i].bad;}meter[NT*2+3]=b;return nv;}
EX(mem)u32 mem(){return hp;}
