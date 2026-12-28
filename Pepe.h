#pragma once
#include "Motion.h"

// Each native backend supplies path, clip and fill operations for this artwork.
#define PEPE_INK 0x090806
#define pepeInk(c,w) pepeStroke(c,w,PEPE_INK)
#ifdef __APPLE__
#include "macos/Canvas.h"
#elif defined(_WIN32)
#include "windows/canvas.h"
#else
#include "linux/canvas.h"
#endif

typedef struct {
 double right,space,inner,left;
} PepeKeys;

static PepeKeys pepeKeys(double beat,double gaze){
 // Hand, time of contact. The attack and release straddle the contact.
 static const double times[]={.20,.46,.70,.91,1.14,1.51,1.70,1.97};
 static const unsigned finger[]={0,1,2,3,0,1,2,0};
 double stroke[4]={0};
 for(int i=0;i<8;i++){
  double d=beat-times[i];
  double v=d<0?1+d/.065:1-fmax(0,d-.04)/.095;
  if(v>0)stroke[finger[i]]=v*gaze;
 }
 return (PepeKeys){stroke[0],stroke[1],stroke[2],stroke[3]};
}

// Coordinates follow the approved 842 x 610 artwork, with y increasing down.
static void pepeEye(PepeCanvas c,bool right,double gaze,double blink,double shift){
 // Interpolate each Bezier control point between listening, typing and blink.
 static const double eyes[2][3][18]={
  {{244,421,330,419,458,401,525,418,516,524,286,514,244,421},
   {244,427,325,454,458,461,527,426,514,555,289,542,244,427},
   {244,421,330,446,458,448,525,418,458,448,330,446,244,421}},
  {{520,423,568,410,688,397,756,411,749,502,568,504,506,460,513,448,508,423},
   {528,429,583,455,696,448,762,427,741,548,580,543,509,468,517,449,512,426},
   {520,423,575,444,691,443,756,411,691,443,575,444,508,423,520,423,520,423}}
 };
 double p[18];
 for(int i=0;i<18;i++){
  double open=eyes[right][0][i]*(1-gaze)+eyes[right][1][i]*gaze;
  p[i]=open*(1-blink)+eyes[right][2][i]*blink;
 }
 pepeMove(c,p[0],p[1]);
 pepeCurve(c,p[2],p[3],p[4],p[5],p[6],p[7]);
 pepeCurve(c,p[8],p[9],p[10],p[11],p[12],p[13]);
 if(right)pepeQuad(c,p[14],p[15],p[16],p[17]);
 pepeClose(c);
 double x=(right?671-20*gaze:436-16*gaze)+shift;
 double y=right?410+110*gaze:417+104*gaze;
 pepeLid(c,x,y);
}

static double pepeBlink(double idle){return fmin(1,fmax(0,(.12-fabs(idle-.67))/.085));}
static double pepeGlance(double idle){return fmin(1,fmax(0,(.54-fabs(idle-1.10))/.16));}

static void pepeHead(PepeCanvas c,PepeMotion p,PepeKeys k){
 double g=p.gaze;
 double blink=pepeBlink(p.idle)*(1-g);
 double shift=-20*(1-g)*pepeGlance(p.idle)
              -g*(11-13*cos((p.beat-.20)*6.283185307179586/.525));
 pepeSave(c);
 pepeTranslate(c,0,2*(k.right+k.left+k.space+k.inner));
 pepeMove(c,77,597);
 pepeCurve(c,40,535,58,456,107,392);
 pepeQuad(c,135,344,161,331);
 pepeCurve(c,208,204,353,154,434,243);
 pepeCurve(c,519,156,625,202,652,286);
 pepeQuad(c,698,300,719,334);
 pepeQuad(c,748,350,749,378);
 pepeQuad(c,773,392,757,422);
 pepeQuad(c,751,469,699,504);
 pepeQuad(c,754,510,770,599);
 pepeClose(c);
 pepeShade(c,0x6c9632,0x60882a,11);
 pepeMove(c,161,331);
 pepeQuad(c,153,355,149,377);
 pepeInk(c,8);
 pepeMove(c,433,243);
 pepeQuad(c,451,264,456,299);
 pepeInk(c,10);
 pepeMove(c,248-7*g,323+2*g);
 pepeCurve(c,298,269+4*g,389-6*g,265-g,458-4*g,301);
 pepeQuad(c,541+7*g,256-2*g,652,286);
 pepeQuad(c,698,300,719,334);
 pepeMove(c,456-2*g,300);
 pepeQuad(c,488+g,322+4*g,494+g,337+5*g);
 pepeInk(c,9);
 pepeMove(c,226-4*g,383+g);
 pepeCurve(c,285-g,375+5*g,318+18*g,321+6*g,408+10*g,323+12*g);
 pepeQuad(c,519-13*g,319+15*g,521,366+5*g);
 pepeCurve(c,564+7*g,308+6*g,680-12*g,309+4*g,719,334);
 pepeQuad(c,748,350,749,378);
 pepeMove(c,258-4*g,400+4*g);
 pepeCurve(c,307-3*g,393+3*g,344+11*g,340+19*g,426+4*g,352+15*g);
 pepeQuad(c,516-3*g,361+15*g,529+g,393+5*g);
 pepeCurve(c,590-2*g,332+4*g,696-8*g,336+7*g,749,378);
 pepeQuad(c,769+2*g,393+4*g,757+5*g,418+4*g);
 pepeMove(c,521,365+6*g);
 pepeQuad(c,529-g,379+2*g,527-g,391+4*g);
 pepeQuad(c,533+g,400+7*g,525+2*g,419+7*g);
 pepeInk(c,10);
 pepeEye(c,true,g,blink,shift);
 pepeEye(c,false,g,blink,shift);
 pepeMove(c,215-4*g,415+g);
 pepeQuad(c,229,421+2*g,244,421+6*g);
 pepeInk(c,10);
 pepeMove(c,505+5*g,462+8*g);
 pepeQuad(c,487+2*g,506+13*g,438+12*g,522+14*g);
 pepeInk(c,6);
 pepeRestore(c);
}

static void pepeBoard(PepeCanvas c,PepeKeys k){
 pepeMove(c,80,578);
 pepeQuad(c,89,573,109,574);
 pepeLine(c,738,574);
 pepeQuad(c,775,574,786,610);
 pepeLine(c,811,692);
 pepeQuad(c,823,758,776,760);
 pepeLine(c,62,760);
 pepeQuad(c,11,760,25,692);
 pepeLine(c,50,611);
 pepeQuad(c,57,587,80,578);
 pepeClose(c);
 pepeShade(c,0x52514f,0x323130,10);
 pepeSave(c);
 pepeMove(c,27,700);
 pepeQuad(c,31,731,67,731);
 pepeLine(c,765,731);
 pepeQuad(c,805,731,809,702);
 pepeStroke(c,4,0x696661);
 pepeRestore(c);
 static const struct {int x,y,w,h,skew,color,stroke;} keys[]={
  // The keyboard faces Pepe. Space is on the far edge, Escape on our right.
  {85,583,68,61,-14,0,0},{154,578,69,65,-10,0,0},{224,574,376,68,0,2,2},
  {601,578,72,65,10,0,3},{674,583,77,61,14,0,0},
  {68,637,74,68,-17,0,0},{143,635,72,70,-13,0,0},{216,633,89,72,-9,2,4},
  {306,632,72,73,-5,0,0},{379,632,72,73,0,0,0},{452,632,72,73,5,0,0},
  {525,633,72,72,8,0,0},{598,635,72,70,12,0,0},{671,637,89,68,17,1,1}
 };
 static const unsigned edge[]={0xb4aa9c,0xb37054,0x8e7cba},cap[]={0xf6efdf,0xf29c7b,0xbda8e6};
 double travel[]={0,k.right,k.space,k.inner,k.left};
 for(size_t i=0;i<sizeof(keys)/sizeof(*keys);i++){
  int color=keys[i].color,w=keys[i].w,h=keys[i].h;
  double press=8*fmax(0,(travel[keys[i].stroke]-.65)/.35);
  pepeSave(c);
  pepeTranslate(c,keys[i].x,keys[i].y+press);
  pepeKey(c,w,h,(double)keys[i].skew/h,edge[color],cap[color]);
  pepeRestore(c);
 }
}

static void pepeHands(PepeCanvas c,PepeKeys k){
 double r=k.right,l=k.space,s=k.left,m=k.inner;
 pepeSave(c);
 pepeTranslate(c,0,3*l);
 pepeMove(c,90,577);
 pepeCurve(c,88,532,118,492,155,514);
 pepeQuad(c,182,486,215,508);
 pepeCurve(c,227,496,230,527,230,566);
 pepeLine(c,224,574);
 pepeQuad(c,169,566,90,577);
 pepeShade(c,0x6c9632,0x60882a,10);
 // Lift the left fingertip on right-hand strikes, reach the violet key on the near row.
 pepeMove(c,211-3*r,511);
 pepeCurve(c,255-29*r,477-39*r-l-s,291-17*r-2*l+7*s,527-43*r+4*l-14*s,283-12*r-4*l-3*s,566-29*r+13*l+77*s);
 pepeCurve(c,281-10*r-3*l-4*s,602-27*r+8*l+96*s,236-6*r-8*s,604-36*r+12*l+91*s,230-8*r+2*s,571-29*r+65*s);
 pepeQuad(c,226-11*r+11*s,536-8*r+14*s,211-3*r,511);
 pepeShade(c,0x6c9632,0x60882a,10);
 pepeMove(c,154,514);
 pepeCurve(c,181,483,231,493+7*m,233+2*m,565+9*m);
 pepeCurve(c,234+m,604+13*m,191,607+8*m,179,579);
 pepeQuad(c,175,536,154,514);
 pepeShade(c,0x6c9632,0x60882a,10);
 pepeMove(c,90,575);
 pepeCurve(c,95,518,134,490,161,521);
 pepeQuad(c,181,542,180,574);
 pepeCurve(c,180,604,143,606,132,583);
 pepeLine(c,122,556);
 pepeShade(c,0x6c9632,0x60882a,10);
 pepeMove(c,90,575);
 pepeQuad(c,104,572,128,574);
 pepeInk(c,8);
 pepeRestore(c);
 pepeSave(c);
 pepeTranslate(c,0,11*m);
 pepeMove(c,582+27*r,570+5*r);
 pepeCurve(c,578+31*r,529+7*r,610+34*r,483+25*r,649+31*r,505+8*r);
 pepeCurve(c,669+34*r,492+19*r,690+33*r,496+19*r,708+30*r,514+10*r);
 pepeCurve(c,749+29*r,492+47*r,784+8*r,552+33*r,772-4*r,589+16*r);
 pepeQuad(c,763-12*r,577+38*r,741-14*r,574+26*r);
 pepeCurve(c,735-10*r,605+68*r,700-27*r,606+72*r,687-16*r,583+34*r);
 pepeCurve(c,677-8*r,603-5*r,642+27*r,607-10*r,632+35*r,580+12*r);
 pepeCurve(c,622+25*r,601+15*r,583+22*r,599+8*r,582+27*r,570+5*r);
 pepeShade(c,0x6c9632,0x60882a,10);
 pepeMove(c,632+35*r,581+11*r);
 pepeQuad(c,625+44*r,535+39*r,650+27*r,506+52*r);
 pepeMove(c,687+39*r,584+28*r);
 pepeQuad(c,680+46*r,537+47*r,708+20*r,515+54*r);
 pepeMove(c,741+27*r,574+31*r);
 pepeLine(c,746+23*r,559+45*r);
 pepeInk(c,10);
 pepeRestore(c);
 if(r>.5){
  pepeMove(c,795,582);pepeLine(c,811,562);
  pepeMove(c,806,593);pepeLine(c,825,583);
  pepeMove(c,811,611);pepeLine(c,831,609);
 }
 if(l>.5){
  pepeMove(c,177,479);pepeLine(c,167,459);
  pepeMove(c,164,492);pepeLine(c,144,483);
 }
 if(s>.5){
  pepeMove(c,290,594);pepeLine(c,303,582);
  pepeMove(c,295,608);pepeLine(c,310,604);
 }
 pepeInk(c,9);
}

static void paintPepe(PepeCanvas c, PepeMotion p){
 PepeKeys keys=pepeKeys(p.beat,p.gaze);
 pepeHead(c,p,keys);
 pepeBoard(c,keys);
 pepeHands(c,keys);
}
