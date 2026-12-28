// Feed the production renderer a synthetic speech envelope; stdout is raw BGRA.
#include "../Motion.h"
#include <stdio.h>
#include <assert.h>
int main(void){
 Motion m=newMotion(0),reduced=newMotion(1);
 uint32_t pixels[336*96];
 for(int i=0;i<180;i++){
  double t=i/30.;
  double input=t<0.7||t>5?0:pow(fabs(sin(t*4.5)),2)*0.63+0.29*fabs(sin(13*t));
  advanceMotion(&m,1./30,input,t<5.6);
  advanceMotion(&reduced,1./30,input,t<5.6);
  assert(reduced.phase==0.9 && reduced.reveal==(t<5.6));
  drawRibbon(pixels,336,96,m.phase,m.level,m.reveal);
  for(int j=0;j<336*96;j++){
   uint32_t c=pixels[j],bg=(255-(c>>24))*28/255;
   pixels[j]=0xff000000|((c&0xffffff)+bg*0x010101);
  }
  fwrite(pixels,sizeof pixels,1,stdout);
 }
 assert(m.reveal==0);
}
