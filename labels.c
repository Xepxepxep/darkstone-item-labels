/* Darkstone GOG 1.0.5B: names of items on the ground while Alt is held, larger target areas. */
typedef unsigned char u8; typedef short s16; typedef unsigned u32;
#define TC __attribute__((thiscall))
#define SC __attribute__((stdcall))
#define I(a) (*(int*)(a))
#define F(a) (*(float*)(a))
#define FN(t,a) ((t)(a))

#define GRID      0x9bd860
#define ITEMS     0x728fc0
#define ITEM_SIZE 0x19c
#define TEXTS     ((void*)0x8cb878)
#define FONT      0x8d0890
#define CELL      170.6666717529297f
#define RADIUS    12
#define MAXL      255
#define SCALE     0.8f                /* font scale on a 480-line screen, grows with the screen height */
#define PX(v)     ((int)((v)*zoom+0.5f))
__attribute__((used)) volatile float hook_textsize=1.0f;   /* user setting, written by the patcher */
static float zoom,scale;

typedef struct { float v[32]; } Vtx;
typedef struct { u32 item; int x1,y1,x2,y2,d; float wx,wz; char s[80]; } Label;
static Label L[MAXL]; static u8 ord[MAXL]; static int n;

typedef void (TC *hud_t)(void*,int);
typedef void (TC *v_t)(void*);
typedef int  (TC *i_t)(void*);
typedef int  (TC *use_t)(void*,void*);
typedef char*(TC *txt_t)(void*,const char*,int);
typedef void (TC *proj_t)(void*,Vtx*);
typedef void (TC *print_t)(void*,void*,const char*,float,float,float,float,u32);
typedef float(TC *width_t)(void*,const char*,float);
typedef void (TC *rect_t)(void*,int,int,int,int,u32);
typedef int  (__attribute__((cdecl)) *spf_t)(char*,const char*,...);
typedef s16  (SC *key_t)(int);
typedef int  (SC *dwp_t)(void*,u32,u32,int);

static int same(const char*a,const char*b){ while(*a&&*a==*b){a++;b++;} return *a==*b; }

static void name(Label*l){
  u32 it=l->item; const char*s; char tmp[256]; int i;
  if(*(s16*)(it+0x62)==3){
    int g=I(it+0xac);
    s=FN(txt_t,0x479b20)(TEXTS,g==1?"STR121":"STR122",1);
    FN(spf_t,0x4f5706)(tmp,s,g); s=tmp;
  } else s=FN(txt_t,0x479b20)(TEXTS,(char*)it+(FN(i_t,0x472af0)((void*)it)?0x20:0x40),1);
  for(i=0;i<79&&s&&s[i];i++) l->s[i]=s[i];
  l->s[i]=0;
}
static u32 color(u32 it,void*pl){          /* same rules as the game's own hover text */
  if(!FN(use_t,0x472bc0)((void*)it,pl)) return 0x40967878;
  if(*(u8*)(it+0x108)&0x20) return 0x40789678;
  if(I(it+0xfc)) return 0x40967896;
  if(!I(it+0x100)&&!I(it+0xf8)) return 0x40808080;
  return 0x40787896;
}

static void collect(u32 g,u32 pl){
  int cx=(int)((F(pl)+256.f)/CELL), cz=(int)((256.f-F(pl+8))/CELL), x,z,i,j;
  int w=I(0x54cdec), h=I(0x54cde8)-0x4a, lo=0, hi=w, shift=0;
  int left=I(0x9bd850)!=0, right=I(0x9bd85c)||I(0x9bd854)||I(0x9bd84c);
  if(left&&right) return;
  zoom=I(0x54cde8)/480.f*hook_textsize; scale=SCALE*zoom;
  if(left){ lo=w/2; shift=w/4; }
  if(right){ hi=w/2; shift=-(w/4); }
  for(z=cz-RADIUS;z<=cz+RADIUS;z++) for(x=cx-RADIUS;x<=cx+RADIUS;x++){
    int d=(x-cx)*(x-cx)+(z-cz)*(z-cz), id, k; u32 it; Label*l; Vtx v; float p[3],*m=(float*)0xc1a658; float tw,th;
    if(x<0||z<0||x>=192||z>=192||d>RADIUS*RADIUS||n>=MAXL) continue;
    id=*(s16*)(GRID+(z*192+x)*16+0xe);
    if(id<0||id>=4096) continue;
    it=ITEMS+id*ITEM_SIZE;
    if(FN(i_t,0x472dd0)((void*)it)||same((char*)it,"TOWNPORTAL")) continue;
    l=&L[n]; l->item=it; l->d=d; l->wx=(x-1)*CELL; l->wz=(1-z)*CELL;
    p[0]=l->wx-F(0xc1a688); p[1]=-F(0xc1a68c); p[2]=l->wz-F(0xc1a690);
    for(k=0;k<32;k++) v.v[k]=0;
    for(k=0;k<3;k++) v.v[k]=p[0]*m[k]+p[1]*m[k+3]+p[2]*m[k+6]+m[k+9];
    FN(proj_t,0x46a3a0)((void*)I(0xc1ac74),&v);
    if(((int*)&v)[12]) continue;                       /* behind the camera */
    name(l); if(!l->s[0]) continue;
    tw=FN(width_t,0x416400)((void*)FONT,l->s,scale);
    th=I(FONT+'A'*20+0xc)*scale;
    k=((int*)&v)[3]+shift;
    if(k<lo||k>=hi) continue;
    l->x1=k-(int)tw/2-PX(3); l->x2=l->x1+(int)tw+PX(6);
    l->y2=((int*)&v)[4]-PX(8); l->y1=l->y2-(int)th-PX(2);
    if(l->x1<lo||l->x2>hi){                             /* keep the box inside the visible part */
      int s=l->x1<lo?lo-l->x1:hi-l->x2; l->x1+=s; l->x2+=s;
      if(l->x1<lo) l->x1=lo;
      if(l->x2>hi) l->x2=hi;
    }
    if(l->y1<0||l->y2>h) continue;
    for(i=n;i>0&&L[ord[i-1]].d<d;i--) ord[i]=ord[i-1];  /* farthest first, nearest on top */
    ord[i]=n++;
  }
  (void)g;(void)j;
}
static int hit(void){                                   /* topmost label under the cursor */
  int mx=*(s16*)0xc1abc0,my=*(s16*)0xc1abc2,i;
  for(i=n-1;i>=0;i--){ Label*l=&L[ord[i]]; if(mx>=l->x1&&mx<l->x2&&my>=l->y1&&my<l->y2) return ord[i]; }
  return -1;
}

__attribute__((used)) TC void hook_hud(void*game,int arg){
  u32 g=(u32)game,pl; int i,h;
  FN(hud_t,0x4253d0)(game,arg);
  n=0;
  if(!I(0xc1abc4)||(*(key_t*)0x510450)(0x12)>=0) return;
  pl=I(g+0x3aadc);
  if(!pl||!I(0xc1ac74)) return;
  collect(g,pl); h=hit();
  for(i=0;i<n;i++){ Label*l=&L[ord[i]]; void*drv=(void*)I(0xc1ac74);
    FN(rect_t,0x4694e0)(drv,l->x1,l->y1,l->x2,l->y2,ord[i]==h?0x40584830:0x40181410);
    FN(print_t,0x415f20)((void*)FONT,drv,l->s,(float)(l->x1+PX(3)),(float)(l->y1+PX(1)),scale,(float)(l->x2-l->x1),color(l->item,(void*)pl));
  }
}
/* ---- larger target areas (v2) ---- */
#define ENEMIES   0xab04dc          /* 256 records of 0x284 bytes */
#define ENEMY_SIZE 0x284
#define PIXEL_ENEMY 0xae3a5c        /* enemy whose model is exactly under the cursor */
#define REACH     20

/* Screen position of a world point; *px = pixels per 100 world units at that depth. */
static int project(float x,float y,float z,int*sx,int*sy,float*px){
  float p[3],*m=(float*)0xc1a658; Vtx v,q; int k;
  p[0]=x-F(0xc1a688); p[1]=y-F(0xc1a68c); p[2]=z-F(0xc1a690);
  for(k=0;k<32;k++) v.v[k]=q.v[k]=0;
  for(k=0;k<3;k++) v.v[k]=q.v[k]=p[0]*m[k]+p[1]*m[k+3]+p[2]*m[k+6]+m[k+9];
  q.v[0]+=100.f;
  FN(proj_t,0x46a3a0)((void*)I(0xc1ac74),&v); if(((int*)&v)[12]) return 0;
  FN(proj_t,0x46a3a0)((void*)I(0xc1ac74),&q); if(((int*)&q)[12]) return 0;
  *sx=((int*)&v)[3]; *sy=((int*)&v)[4]; k=((int*)&q)[3]-*sx; *px=(float)(k<0?-k:k);
  if(I(0x9bd850)) *sx+=I(0x54cdec)/4;
  else if(I(0x9bd85c)||I(0x9bd854)||I(0x9bd84c)) *sx-=I(0x54cdec)/4;
  return 1;
}
/* Squared distance from the cursor to the centre of the area (0..1 per axis), or 9 if outside. */
static float inside(float x,float y,float z,float hw,float hh){
  int sx,sy; float px,a,b;
  if(!project(x,y,z,&sx,&sy,&px)||px<=0) return 9.f;
  a=(float)(*(s16*)0xc1abc0-sx)*100.f/(px*hw); b=(float)(*(s16*)0xc1abc2-sy)*100.f/(px*hh);
  if(a>1.f||a<-1.f||b>1.f||b<-1.f) return 9.f;
  return a*a+b*b;
}
static void target(u32 g,u32 pl){
  u32 e,best=0,portal=0; float bd=8.f,pd=8.f,d,bx=0,bz=0,qx=0,qz=0; int i,x,z,cx,cz;
  for(i=0,e=ENEMIES;i<256;i++,e+=ENEMY_SIZE){
    /* has a model, was drawn as selectable this frame, not dying */
    if(I(e+8)<0||!I(e+0x1b0)||I(e+0x50)<0) continue;
    d=inside(F(e+0x18),F(e+0x1c)+160.f,F(e+0x20),160.f,240.f);
    if(d<bd){ bd=d; best=e; }
  }
  if(best){ I(g+0x11dc30)=best; F(g+0x1c)=F(best+0x18); F(g+0x24)=F(best+0x20); return; }
  cx=(int)((F(pl)+256.f)/CELL); cz=(int)((256.f-F(pl+8))/CELL);
  for(z=cz-REACH;z<=cz+REACH;z++) for(x=cx-REACH;x<=cx+REACH;x++){
    u32 it; float wx,wz;
    if(x<0||z<0||x>=192||z>=192) continue;
    i=*(s16*)(GRID+(z*192+x)*16+0xe);
    if(i<0||i>=4096) continue;
    it=ITEMS+i*ITEM_SIZE;
    if(FN(i_t,0x472dd0)((void*)it)) continue;
    wx=(x-1)*CELL; wz=(1-z)*CELL;
    if(same((char*)it,"TOWNPORTAL")){
      d=inside(wx,200.f,wz,160.f,230.f);
      if(d<pd){ pd=d; portal=it; qx=wx; qz=wz; }
    } else {
      d=inside(wx,10.f,wz,130.f,120.f);
      if(d<bd){ bd=d; best=it; bx=wx; bz=wz; }
    }
  }
  if(!best){ best=portal; bx=qx; bz=qz; }
  if(!best) return;
  I(g+0x11dc28)=best; F(g+0x1c)=bx; F(g+0x20)=0; F(g+0x24)=bz;
}
__attribute__((used)) TC void hook_pick(void*game){
  u32 g=(u32)game,pl=I(g+0x3aadc),e=I(g+0x11dc30); int h;
  FN(v_t,0x41ca20)(game);
  /* The game prefers a hero whose floor cell is under the cursor, even when the
     cursor is on the model of an enemy. Give the enemy back. */
  if(e&&e==(u32)I(PIXEL_ENEMY)&&!I(g+0x11dc30)){
    I(g+0x11dc28)=0; I(g+0x11dc2c)=0; I(g+0x11dc30)=e; I(g+0x11dc34)=0;
  }
  h=n?hit():-1;
  if(h>=0){
    I(g+0x11dc28)=L[h].item; I(g+0x11dc2c)=0; I(g+0x11dc30)=0; I(g+0x11dc34)=0;
    F(g+0x1c)=L[h].wx; F(g+0x20)=0; F(g+0x24)=L[h].wz;
    return;
  }
  if(pl&&I(0xc1ac74)&&!I(g+0x11dc28)&&!I(g+0x11dc2c)&&!I(g+0x11dc30)&&!I(g+0x11dc34)) target(g,pl);
}
__attribute__((used)) SC int hook_defwnd(void*w,u32 m,u32 wp,int lp){
  if(m==0x112&&(wp&0xfff0)==0xf100) return 0;           /* lone Alt must not open the window menu */
  return (*(dwp_t*)0x51042c)(w,m,wp,lp);
}
