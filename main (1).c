#include <pspkernel.h>
#include <pspdisplay.h>
#include <pspctrl.h>
#include <pspgu.h>
#include <pspgum.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <pspaudiolib.h>
#include <math.h>
PSP_MODULE_INFO("NeonRewind",0,1,0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER|PSP_THREAD_ATTR_VFPU);
#define DT (1.f/30)
#define N(a) (int)(sizeof(a)/sizeof(*a))
static unsigned int __attribute__((aligned(16))) list[262144];
static volatile int running=1,sfx;
static int exitcb(int a,int b,void*c){running=0;return 0;}
static int cbthread(SceSize s,void*p){sceKernelRegisterExitCallback(sceKernelCreateCallback("exit",exitcb,0));sceKernelSleepThreadCB();return 0;}

/* original breakbeat + bass, synthesized live */
static void audio(void*buf,unsigned int n,void*u){
 static unsigned t,r=1; static float ph; static const float bass[4]={55,55,65.4f,49};
 short*o=buf;
 for(unsigned i=0;i<n;i++,t++){
  unsigned step=(t/5512)&15,s=t%5512; float e=1-s/5512.f;
  r=r*1103515245+12345; int z=(int)((r>>16)&0x7fff)-16384,v=0;
  if(0x0481>>step&1) v+=sinf(s*e*.02f)*9000*e;
  if(0x1010>>step&1) v+=z*e*e*.5f;
  v+=z*e*e*e*e*.12f;
  ph+=bass[(t/88192)&3]/44100; ph-=(int)ph;
  if(0x6D6D>>step&1) v+=ph<.5f?2200:-2200;
  if(sfx==1) v+=z/4;
  if(sfx==2) v+=z/10+((t/12)&1?1500:-1500);
  if(v>32000)v=32000; if(v<-32000)v=-32000;
  o[2*i]=o[2*i+1]=v;
 }
}

typedef struct{unsigned c;float x,y,z;}V;
static void quad(float ox,float oy,float oz,float ux,float uy,float uz,float vx,float vy,float vz,unsigned c){
 int nu=1+(int)((fabsf(ux)+fabsf(uy)+fabsf(uz))/4),nv=1+(int)((fabsf(vx)+fabsf(vy)+fabsf(vz))/4);
 static const char k[6][2]={{0,0},{1,0},{1,1},{0,0},{1,1},{0,1}};
 V*p=sceGuGetMemory(nu*nv*6*sizeof(V)),*q=p;
 for(int i=0;i<nu;i++)for(int j=0;j<nv;j++)for(int n=0;n<6;n++){
  float a=(i+k[n][0])/(float)nu,b=(j+k[n][1])/(float)nv;
  q->c=c; q->x=ox+ux*a+vx*b; q->y=oy+uy*a+vy*b; q->z=oz+uz*a+vz*b; q++;
 }
 sceGumDrawArray(GU_TRIANGLES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_3D,nu*nv*6,0,p);
}
static unsigned shade(unsigned c,float f){return 0xff000000|((int)((c>>16&255)*f)<<16)|((int)((c>>8&255)*f)<<8)|(int)((c&255)*f);}
static void box(float x,float y,float z,float w,float h,float d,unsigned c){
 float a=x-w/2,b=z-d/2;
 quad(a,y+h,b,w,0,0,0,0,d,c);
 quad(a,y,b,w,0,0,0,h,0,shade(c,.75f)); quad(a,y,b+d,w,0,0,0,h,0,shade(c,.75f));
 quad(a,y,b,0,0,d,0,h,0,shade(c,.55f)); quad(a+w,y,b,0,0,d,0,h,0,shade(c,.55f));
}
/* text is drawn by the GPU so emulators show it */
static void text(int col,int row,const char*fmt,...){
 static const char keys[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,:!?-/'()<>[]|+";
 static const unsigned short f[]={025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,055655,044447,057755,065555,025552,065644,025573,065655,034216,072222,055557,055552,055775,055255,055222,071247,
 075557,026227,061247,061216,055711,074616,034757,071222,075757,075716,
 000002,000024,002020,022202,061202,000700,011244,022000,012221,042224,012421,042124,064446,031113,022222,002720};
 char buf[96]; va_list ap; va_start(ap,fmt); vsnprintf(buf,sizeof buf,fmt,ap); va_end(ap);
 for(int i=0;buf[i];i++){
  const char*k=strchr(keys,toupper((unsigned char)buf[i])); if(!k)continue;
  for(int sh=1;sh>=0;sh--)for(int b=0;b<15;b++)if(f[k-keys]>>(14-b)&1){
   V*p=sceGuGetMemory(2*sizeof(V));
   float px=col*7+i*7+b%3*2+sh,py=row*8+b/3*2+sh;
   unsigned c=sh?0xff000000:0xffffffff;
   p[0]=(V){c,px,py,0}; p[1]=(V){c,px+2,py+2,0};
   sceGuDrawArray(GU_SPRITES,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,2,0,p);
  }
 }
}
static void skater(float x,float y,float z,float yaw,float pitch,float roll,unsigned shirt,unsigned hair,float ph,float cr,float grab,int board){
 ScePspFVector3 t={x,y+.8f,z}; float s=sinf(ph)*.25f;
 sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
 sceGumTranslate(&t); sceGumRotateY(yaw); sceGumRotateX(pitch); sceGumRotateZ(roll);
 for(int i=-1;i<=1;i+=2){
  box(i*.18f,-.7f,s*i,.2f,.55f-cr,.22f,0xff503028);
  if(!board) box(i*.18f,-.8f,s*i,.18f,.11f,.45f,0xffffff20);
  box(i*.38f,-.1f-cr-grab*.35f,-s*i,.14f,.5f,.16f,shade(shirt,.8f));
 }
 if(board) box(0,-.8f,0,.5f,.08f,1.3f,0xffc020ff);
 box(0,-.18f-cr,0,.56f,.6f,.32f,shirt);
 box(0,.43f-cr,0,.32f,.32f,.32f,0xff6090d0);
 box(0,-.08f-cr,-.25f,.38f,.42f,.18f,0xff20e0a0);
 box(0,.14f-cr,0,.58f,.07f,.34f,0xffffffff);
 box(0,.84f-cr,.08f,.16f,.14f,.16f,hair);
 for(int i=-1;i<=1;i+=2){
  box(i*.2f,.5f-cr,0,.1f,.2f,.2f,0xffffe000);
  box(i*.08f,.57f-cr,.17f,.06f,.06f,.02f,0xff100810);
  box(i*.18f,-.45f,s*i+.07f,.23f,.13f,.14f,0xff404048);
 }
 box(0,.72f-cr,-.03f,.4f,.15f,.42f,hair);
 sceGumLoadIdentity();
}

static const struct{float x,z,w,d,h;unsigned c;}B[]={
 {-20,14,8,8,9,0xff804030},{-32,20,8,10,12,0xff603848},{-18,32,10,8,7,0xff905028},
 {18,20,14,5,5,0xff7040a0},{18,34,14,5,6,0xff4060b0},{30,-18,10,10,7,0xff405868},{18,-32,8,8,4,0xff506070},
 {-14,-14,4,4,1.2f,0xff707070},{-19,-14,4,4,2.4f,0xff787070},{-26,-14,8,8,3.6f,0xff806868},{-29,-14,1,6,7,0xff403038},
 {6,-10,6,2,.8f,0xff909090}};
static const float R[][5]={{-4,6,-4,20,.9f},{4,-4,18,-4,.9f},{8,27,28,27,1}};
static const float S[5][5]={{-20,.2f,9.9f,0,-1},{18,.2f,17.4f,0,-1},{24.9f,.2f,-18,-1,0},{18,.2f,-27.9f,0,1},{-28.4f,3.8f,-14,1,0}};
static const float P[8][3]={{-4,2,13},{11,2,-4},{6,1.8f,-10},{-26,4.6f,-11},{18,2,27},{38,1,38},{-40,1,-40},{38,1,-36}};
static const float G[3][2]={{30,0},{0,40},{-36,0}};
static const float NP[4][3]={{-10,0,6},{6,0,6},{10,0,-18},{-23,3.6f,-12}};
static const unsigned NC[4]={0xff9040ff,0xff2020d0,0xff00c0ff,0xff303030};
static const char*intro[4]={"MINA: Walls are bare. Tag one. (Square at a glowing frame)",
 "VEX: Talk is cheap. Land a 1500 combo.","JETT: Three gates, 40 seconds. Go!","RUNO: Five walls. One is above the city."};
static const char*outro[4]={"MINA: Now they know your name. Find Vex.","VEX: ...Fine. You skate. Jett wants you.",
 "JETT: Fast! Runo is on the rooftops.","RUNO: The city is yours, Kairo. Find every tape."};
static const unsigned char D[4][8]={{0x0E,0x1C,0x38,0x7E,0x1C,0x38,0x70,0x40},{0x18,0x18,0xFF,0x7E,0x3C,0x7E,0x66,0xC3},
 {0,0x99,0xDB,0xFF,0xFF,0xFF,0x7E,0},{0,0x3C,0x66,0xDB,0xDB,0x66,0x3C,0}};
static const char*DN[4]={"BOLT","STAR","CROWN","EYE"};
static const unsigned PC[4]={0xffff30ff,0xffffe000,0xff20ff60,0xff10c0ff};
static const char*TN[4]={"360 SPIN","BACKFLIP","METHOD GRAB","CORKSCREW"};

static void rect(float x,float y,float w,float h,unsigned t,unsigned b){
 V*p=sceGuGetMemory(4*sizeof(V));
 p[0]=(V){t,x,y,0};p[1]=(V){t,x+w,y,0};p[2]=(V){b,x,y+h,0};p[3]=(V){b,x+w,y+h,0};
 sceGuDrawArray(GU_TRIANGLE_STRIP,GU_COLOR_8888|GU_VERTEX_32BITF|GU_TRANSFORM_2D,4,0,p);
}
static void sky(void){
 static const char hw[]={14,22,28,31,31,28,22};
 sceGuDisable(GU_DEPTH_TEST);sceGuDisable(GU_FOG);sceGuShadeModel(GU_SMOOTH);
 rect(0,0,480,45,0xff401828,0xff8040a0);rect(0,45,480,45,0xff8040a0,0xff6050c0);
 for(int i=0;i<7;i++)rect(370-hw[i],10+i*9,hw[i]*2,8-i,0xff40e0ff-i*0x001800,0xff40e0ff-i*0x001800);
 sceGuEnable(GU_DEPTH_TEST);sceGuEnable(GU_FOG);
}
static void city(void){
 for(int i=0;i<N(B);i++){
  float w=B[i].w,d=B[i].d,h=B[i].h; if(h<4.5f||w<2)continue;
  for(float wy=3.5f;wy<h-1.2f;wy+=1.5f)for(int s=-1;s<=1;s+=2){
   for(float u=-w/2+.8f;u<w/2-1;u+=1.8f)quad(B[i].x+u,wy,B[i].z+s*(d/2+.04f),1,0,0,0,.9f,0,((int)(u*7+wy*3+i)&3)?0xff80e0ff:0xff402830);
   for(float u=-d/2+.8f;u<d/2-1;u+=1.8f)quad(B[i].x+s*(w/2+.04f),wy,B[i].z+u,0,0,1,0,.9f,0,((int)(u*5+wy*7+i)&3)?0xffffd060:0xff402830);
  }
 }
 for(int k=-44;k<=44;k+=8){
  float h=7+((k+44)*5/8)%11;
  for(int s=-1;s<=1;s+=2){
   box(k,0,s*49,6,h,4,0xff502038);box(k,h*.7f,s*49,6.2f,.3f,4.2f,PC[(k+44)/8%4]);
   box(s*49,0,k,4,h,6,0xff582840);box(s*49,h*.5f,k,4.2f,.3f,6.2f,PC[(k+44)/8%4]);
  }
 }
 for(int t=-40;t<40;t+=5){quad(t,.05f,-.12f,2.5f,0,0,0,0,.25f,0xff30d0ff);quad(-.12f,.05f,t,.25f,0,0,0,0,2.5f,0xff30d0ff);}
 static const float L[8][2]={{-8,8},{8,8},{-8,-8},{10,-13},{24,12},{-24,4},{24,-6},{4,36}};
 for(int i=0;i<8;i++){box(L[i][0],0,L[i][1],.15f,4,.15f,0xff302028);box(L[i][0],4,L[i][1],.9f,.25f,.9f,PC[i%4]);}
}
static struct{int magic,rep,mission,tapes,tagged,board;unsigned char des[5],col[5];unsigned long long paint[5];}sv={0x4E454F4E};
static unsigned long long stencil(int d){unsigned long long m=0;for(int j=0;j<8;j++)for(int i=0;i<8;i++)if(D[d][j]&(0x80>>i))m|=1ULL<<(j*8+i);return m;}
static int blocked(float x,float z,float y){for(int i=0;i<N(B);i++)if(fabsf(x-B[i].x)<B[i].w/2+.3f&&fabsf(z-B[i].z)<B[i].d/2+.3f&&y<B[i].h-.35f)return 1;return fabsf(x)>44||fabsf(z)>44;}
static float ground(float x,float z,float y){float g=0;for(int i=0;i<N(B);i++)if(fabsf(x-B[i].x)<B[i].w/2+.3f&&fabsf(z-B[i].z)<B[i].d/2+.3f&&B[i].h<=y+.35f&&B[i].h>g)g=B[i].h;return g;}

static float x,y,z,a,spd,vx,vz,vy,tt,bal,gt,gdir,idle,walls,bail,timer,msgt,phase,camoff,cur[2];
static int air,trick,sel,grind=-1,combo,mult,manual,spray=-1,active,gate,paused,item;
static const char*msg="Find MINA (pink) and press Square.";
static void say(const char*m){msg=m;msgt=6;}
static void fall(void){combo=mult=trick=manual=0;grind=-1;spd=vx=vz=0;bail=1;say("BAIL! Combo lost.");}
static void add(int p){combo+=p;mult++;idle=0;}
static void finish(void){say(outro[sv.mission]);sv.mission++;sv.rep+=500;active=0;}

int main(void){
 msgt=15;
 SceCtrlData pad; unsigned old=0; int frame=0;
 int th=sceKernelCreateThread("cb",cbthread,0x11,0xFA0,0,0); if(th>=0)sceKernelStartThread(th,0,0);
 sceGuInit(); sceGuStart(GU_DIRECT,list);
 sceGuDrawBuffer(GU_PSM_8888,(void*)0,512); sceGuDispBuffer(480,272,(void*)0x88000,512); sceGuDepthBuffer((void*)0x110000,512);
 sceGuOffset(2048-240,2048-136); sceGuViewport(2048,2048,480,272); sceGuScissor(0,0,480,272); sceGuEnable(GU_SCISSOR_TEST);
 sceGuDepthRange(65535,0); sceGuDepthFunc(GU_GEQUAL); sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_CLIP_PLANES);
 sceGuFog(30,75,0xff6050c0); sceGuEnable(GU_FOG);
 sceGuFinish(); sceGuSync(0,0); sceDisplayWaitVblankStart(); sceGuDisplay(GU_TRUE);
 sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
 pspAudioInit(); pspAudioSetChannelCallback(0,audio,0);
 while(running){
  sceCtrlReadBufferPositive(&pad,1); unsigned b=pad.Buttons,hit=b&~old; old=b; frame++; sfx=0;
  float ax=(pad.Lx-128)/128.f,ay=(pad.Ly-128)/128.f; if(fabsf(ax)<.25f)ax=0; if(fabsf(ay)<.25f)ay=0;
  if(hit&PSP_CTRL_START){paused=!paused;item=0;}
  if(paused){
   if(hit&PSP_CTRL_DOWN)item=(item+1)%4; if(hit&PSP_CTRL_UP)item=(item+3)%4;
   if(hit&PSP_CTRL_CROSS){
    if(item==1){int f=sceIoOpen("neon.sav",PSP_O_WRONLY|PSP_O_CREAT|PSP_O_TRUNC,0777);int ok=f>=0&&sceIoWrite(f,&sv,sizeof sv)==sizeof sv;if(f>=0)sceIoClose(f);say(ok?"Game saved.":"Save failed.");}
    if(item==2){typeof(sv) in;int f=sceIoOpen("neon.sav",PSP_O_RDONLY,0);if(f>=0&&sceIoRead(f,&in,sizeof in)==sizeof in&&in.magic==sv.magic){sv=in;active=0;spray=-1;say("Game loaded.");}else say("No save found.");if(f>=0)sceIoClose(f);}
    if(item==3)running=0; paused=0;
   }
  } else if(spray>=0){
   int s=spray; int unlocked=sv.rep>=2000?4:3;
   cur[0]+=ax*7*DT; cur[1]+=ay*7*DT;
   for(int i=0;i<2;i++){if(cur[i]<0)cur[i]=0;if(cur[i]>6)cur[i]=6;}
   if(hit&(PSP_CTRL_LEFT|PSP_CTRL_RIGHT)){sv.des[s]=(sv.des[s]+((hit&PSP_CTRL_RIGHT)?1:unlocked-1))%unlocked;sv.paint[s]=0;}
   if(hit&PSP_CTRL_UP)sv.col[s]=(sv.col[s]+1)%4;
   if(b&PSP_CTRL_SQUARE){sfx=1;for(int j=0;j<2;j++)for(int i=0;i<2;i++)sv.paint[s]|=(1ULL<<(((int)cur[1]+j)*8+(int)cur[0]+i))&stencil(sv.des[s]);}
   if(sv.paint[s]==stencil(sv.des[s])&&!(sv.tagged&1<<s)){sv.tagged|=1<<s;sv.rep+=400;say("PIECE COMPLETE! +400 REP");spray=-1;}
   if(hit&PSP_CTRL_CIRCLE)spray=-1;
  } else {
   if(bail>0){bail-=DT;ax=ay=0;hit=0;b=0;}
   if(hit&PSP_CTRL_LEFT)sel=0; if(hit&PSP_CTRL_UP)sel=1; if(hit&PSP_CTRL_RIGHT)sel=2; if(hit&PSP_CTRL_DOWN)sel=3;
   if((hit&PSP_CTRL_SELECT)&&sv.rep>=1000)sv.board=!sv.board;
   if(grind<0){
    a-=ax*2.8f*DT;
    if(!air){
     manual=(b&PSP_CTRL_TRIANGLE)&&combo>0;
     if(manual){bal+=(bal<0?-.7f:.7f)*DT+ay*2.5f*DT+sinf(frame*.13f)*.02f;combo+=3;idle=0;if(fabsf(bal)>1)fall();}
     else if(ay<0){spd-=ay*11*DT;phase+=.35f;}
     if(b&PSP_CTRL_CIRCLE)spd-=18*DT;
     spd*=.992f; float top=sv.board?16:14; if(spd>top)spd=top; if(spd<0)spd=0;
     vx+=(sinf(a)*spd-vx)*.18f; vz+=(cosf(a)*spd-vz)*.18f;
     if(hit&PSP_CTRL_CROSS){vy=8.5f;air=1;manual=0;}
    }
    int wall=0;
    if(!blocked(x+vx*DT,z,y))x+=vx*DT;else wall=1;
    if(!blocked(x,z+vz*DT,y))z+=vz*DT;else wall=1;
    if(wall&&air&&(b&PSP_CTRL_CROSS)&&spd>5&&walls<1){if(walls==0){add(250);say("WALL RIDE!");}walls+=DT;if(vy<-.5f)vy=-.5f;sfx=2;}
    else{if(walls>0&&walls<9){vy=7;walls=9;} vy-=22*DT; if(wall&&!air)spd*=.6f;}
    y+=vy*DT; float g=ground(x,z,y);
    if(y<=g){
     if(air){if(trick)fall();else if(combo){combo+=100;bal=.05f;}}
     y=g;vy=0;air=0;walls=0;
    } else if(y>g+.05f)air=1;
    if(air&&vy<0)for(int i=0;i<N(R);i++){
     float dx=R[i][2]-R[i][0],dz=R[i][3]-R[i][1],t=((x-R[i][0])*dx+(z-R[i][1])*dz)/(dx*dx+dz*dz);
     if(t>0&&t<1&&fabsf(y-R[i][4])<.6f&&hypotf(x-R[i][0]-dx*t,z-R[i][1]-dz*t)<1){
      if(trick){fall();break;}
      grind=i;gt=t;gdir=(vx*dx+vz*dz)<0?-1:1;a=atan2f(dx*gdir,dz*gdir);if(spd<6)spd=6;bal=.05f;add(200);break;}
    }
   } else {
    const float*r=R[grind]; float dx=r[2]-r[0],dz=r[3]-r[1];
    gt+=gdir*spd*DT/hypotf(dx,dz); x=r[0]+dx*gt; z=r[1]+dz*gt; y=r[4]; sfx=2; combo+=6; idle=0;
    bal+=(bal<0?-.6f:.6f)*DT+ax*2.2f*DT+sinf(frame*.11f)*.02f;
    vx=sinf(a)*spd; vz=cosf(a)*spd;
    if(fabsf(bal)>1)fall();
    else if((hit&PSP_CTRL_CROSS)||gt<0||gt>1){grind=-1;air=1;vy=(hit&PSP_CTRL_CROSS)?8:2;}
   }
   if(air&&!trick&&(hit&PSP_CTRL_TRIANGLE)){trick=sel+1;tt=0;}
   if(trick){tt+=DT/.5f;if(tt>=1){add(300+trick*100);say(TN[trick-1]);trick=0;}}
   if(!air&&grind<0&&!manual&&combo){idle+=DT;if(idle>.7f){int got=combo*mult;sv.rep+=got/10;if(active&&sv.mission==1&&got>=1500)finish();combo=mult=0;}}
   for(int i=0;i<8;i++)if(!(sv.tapes&1<<i)&&hypotf(x-P[i][0],z-P[i][2])<1.2f&&fabsf(y+1-P[i][1])<1.5f){sv.tapes|=1<<i;sv.rep+=150;say("SECRET TAPE FOUND!");}
   if(hit&PSP_CTRL_SQUARE){
    for(int i=0;i<5;i++)if(hypotf(x-S[i][0],z-S[i][2])<4&&fabsf(y-S[i][1])<1.5f){spray=i;spd=vx=vz=0;cur[0]=cur[1]=3;combo=mult=0;}
    int m=sv.mission;
    if(spray<0&&m<4&&!active&&hypotf(x-NP[m][0],z-NP[m][2])<3&&fabsf(y-NP[m][1])<1){active=1;gate=0;timer=40;say(intro[m]);}
   }
   if(active){
    if(sv.mission==0&&sv.tagged)finish();
    else if(sv.mission==3&&sv.tagged==31)finish();
    else if(sv.mission==2){timer-=DT;if(hypotf(x-G[gate][0],z-G[gate][1])<3&&++gate==3){gate=0;finish();}else if(timer<0){active=0;say("JETT: Too slow. Ask me again.");}}
   }
   if(b&PSP_CTRL_LTRIGGER)camoff+=2*DT; else if(b&PSP_CTRL_RTRIGGER)camoff-=2*DT; else camoff*=.93f;
  }
  msgt-=DT;

  sceGuStart(GU_DIRECT,list);
  sceGuClearColor(0xff6050c0); sceGuClearDepth(0); sceGuClear(GU_COLOR_BUFFER_BIT|GU_DEPTH_BUFFER_BIT);
  sky();
  sceGumMatrixMode(GU_PROJECTION); sceGumLoadIdentity(); sceGumPerspective(62,480.f/272,.5f,200);
  sceGumMatrixMode(GU_VIEW); sceGumLoadIdentity();
  ScePspFVector3 eye,at={x,y+1.2f,z},up={0,1,0};
  if(spray>=0){const float*s=S[spray];at.x=s[0];at.y=s[1]+1.4f;at.z=s[2];eye=at;eye.x+=s[3]*5;eye.z+=s[4]*5;}
  else{float ca=a+camoff,d=6.5f;while(d>1.5f&&blocked(x-sinf(ca)*d,z-cosf(ca)*d,y+3))d-=.5f;
   eye.x=x-sinf(ca)*d;eye.y=y+3.2f;eye.z=z-cosf(ca)*d;}
  sceGumLookAt(&eye,&at,&up);
  sceGumMatrixMode(GU_MODEL); sceGumLoadIdentity();
  for(int i=-48;i<48;i+=4)for(int j=-48;j<48;j+=4)if(fabsf(i-x)<36&&fabsf(j-z)<36){
   unsigned c=i<0?(j<0?0xff486048:0xff584038):(j<0?0xff384450:0xff603868);
   quad(i,0,j,4,0,0,0,0,4,((i+j)/4&1)?c:shade(c,.85f));
  }
  for(int i=0;i<N(B);i++){box(B[i].x,0,B[i].z,B[i].w,B[i].h,B[i].d,B[i].c);
   box(B[i].x,B[i].h-.5f,B[i].z,B[i].w+.1f,.2f,B[i].d+.1f,PC[i%4]);}
  city();
  for(int i=0;i<N(R);i++){const float*r=R[i];box((r[0]+r[2])/2,r[4]-.12f,(r[1]+r[3])/2,r[2]-r[0]+.15f,.12f,r[3]-r[1]+.15f,0xffffff80);
   box(r[0],0,r[1],.15f,r[4],.15f,0xff808080);box(r[2],0,r[3],.15f,r[4],.15f,0xff808080);}
  for(int s=0;s<5;s++){const float*q=S[s];float rx=q[4],rz=-q[3];unsigned long long m=stencil(sv.des[s]);
   for(int j=0;j<8;j++)for(int i=0;i<8;i++){int bit=j*8+i;int cursor=spray==s&&i>=(int)cur[0]&&i<=(int)cur[0]+1&&j>=(int)cur[1]&&j<=(int)cur[1]+1;
    unsigned c=(sv.paint[s]>>bit&1)?PC[sv.col[s]]:(m>>bit&1)?0xffa0a0a0:0xff282028;
    if(cursor)c=shade(PC[sv.col[s]],.6f);
    quad(q[0]+rx*(i*.35f-1.4f),q[1]+(7-j)*.35f,q[2]+rz*(i*.35f-1.4f),rx*.34f,0,rz*.34f,0,.34f,0,c);}
  }
  for(int i=0;i<8;i++)if(!(sv.tapes&1<<i))box(P[i][0],P[i][1]+sinf(frame*.1f)*.15f,P[i][2],.6f,.4f,.15f,0xff00ffff);
  for(int i=0;i<4;i++)skater(NP[i][0],NP[i][1],NP[i][2],i*1.7f,0,0,NC[i],PC[(i+1)%4],sinf(frame*.05f+i)*.3f,0,0,0);
  if(sv.mission<4&&!active)box(NP[sv.mission][0],NP[sv.mission][1]+2.5f,NP[sv.mission][2],.3f,.6f,.3f,0xff00ffff);
  if(active&&sv.mission==2)box(G[gate][0],0,G[gate][1],1,8,1,0xff00ffff);
  if(spray<0){
   float yaw=a,pitch=spd*.015f,roll=-ax*spd*.02f,cr=0,gr=0,w=tt*6.2832f;
   if(trick==1)yaw+=w; if(trick==2)pitch=-w; if(trick==3){gr=sinf(tt*3.1416f);roll=gr*.7f;cr=gr*.2f;} if(trick==4){roll=w;yaw+=w/2;}
   if(grind>=0){cr=.2f;roll=bal*.6f;} if(manual)pitch=-.25f+bal*.4f; if(walls>0&&walls<1)roll=.7f; if(bail>0)pitch=-1.5f;
   quad(x-.4f,ground(x,z,y)+.06f,z-.4f,.8f,0,0,0,0,.8f,0xff201420);
   skater(x,y,z,yaw,pitch,roll,sv.mission>=2?0xff20e0ff:0xffe08020,0xff2030e0,phase,cr,gr,sv.board);
  }
  sceGuDisable(GU_DEPTH_TEST); sceGuDisable(GU_FOG);
  text(1,1,"REP %d  CREW LV %d  TAPES %d/8  %s",sv.rep,1+sv.mission,__builtin_popcount(sv.tapes),x<0?(z<0?"ROOFTOPS":"DOWNTOWN"):(z<0?"INDUSTRIAL":"SHOPS"));
  text(1,3,"TRICK: %s",TN[sel]);
  if(combo){text(1,5,"COMBO %d x%d",combo,mult);}
  if(grind>=0||manual){text(24,26,"[----------|----------]");text(35+(int)(bal*10),26,"O");}
  if(active&&sv.mission==2){text(50,4,"TIME %d",(int)timer);}
  if(spray>=0){text(1,30,"%s  <>design  Up:color  Square:spray  O:exit",DN[sv.des[spray]]);}
  if(msgt>0){text(1,32,"%s",msg);}
  if(paused){const char*m[4]={"RESUME","SAVE","LOAD","QUIT"};for(int i=0;i<4;i++){text(29,13+i*2,"%c %s",i==item?'>':' ',m[i]);}}
  sceGuEnable(GU_DEPTH_TEST); sceGuEnable(GU_FOG);
  sceGuFinish(); sceGuSync(0,0);
  sceDisplayWaitVblankStart(); sceDisplayWaitVblankStart(); sceGuSwapBuffers();
 }
 pspAudioEnd(); sceGuTerm(); sceKernelExitGame(); return 0;
}
