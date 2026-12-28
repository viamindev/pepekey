// Portable listening animation: a silk ribbon inside a dark glass capsule.
// Plain C, no allocation, no global state. Safe to include from C, C++ and ObjC.
#ifndef VOXKEY_RIBBON_H
#define VOXKEY_RIBBON_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define RIBBON_POINT_WIDTH 168
#define RIBBON_POINT_HEIGHT 48
#define RIBBON_TAU 6.28318530717958647692
#define RIBBON_FOLDS 3
#define RIBBON_THREADS 13
#define RIBBON_TILE 256

static float ribbonClamp(double v){return v>0?(v<1?(float)v:1.f):0.f;} // NaN becomes 0
static float ribbonSmooth(float v){return v*v*(3.f-2.f*v);}

// Turquoise, lavender, rose, coral. t runs from 0 to 1.
static void ribbonColor(float t,float *rgb){
 static const float stops[4][3]={{0.02f,0.95f,0.88f},{0.53f,0.43f,1.00f},{1.00f,0.29f,0.66f},{1.00f,0.46f,0.33f}};
 int i,k;float f;
 t=ribbonClamp(t)*3.f;
 i=t<1.f?0:t<2.f?1:2;
 f=ribbonSmooth(t-(float)i);
 for(k=0;k<3;k++)rgb[k]=stops[i][k]+(stops[i+1][k]-stops[i][k])*f;
}

// Writes every pixel: premultiplied 0xAARRGGBB, top row first, stride == width.
// phase is in radians and loops seamlessly every 2*pi. level and reveal are 0..1.
static void drawRibbon(uint32_t *pixels,int width,int height,double phase,double level,double reveal){
 // Per fold: waves across the capsule, whole turns per phase loop, start angle, weight.
 static const float wave[RIBBON_FOLDS]={1.18f,1.46f,0.94f};
 static const float ripple[RIBBON_FOLDS]={2.05f,1.72f,2.38f};
 static const float turn[RIBBON_FOLDS]={-1.f,1.f,-2.f};
 static const float turn2[RIBBON_FOLDS]={2.f,-1.f,1.f};
 static const float start[RIBBON_FOLDS]={0.f,2.15f,4.1f};
 static const float weight[RIBBON_FOLDS]={1.f,0.86f,0.72f};
 const float tau=(float)RIBBON_TAU;
 float sinA[RIBBON_THREADS],cosA[RIBBON_THREADS],sinB[RIBBON_THREADS],cosB[RIBBON_THREADS];
 float offset[RIBBON_THREADS],bright[RIBBON_THREADS],last[RIBBON_FOLDS][RIBBON_THREADS];
 float light[RIBBON_TILE][3];
 float ph,lv,open,fade,pt,radius,half,mid,centre,swell,sway,fan,thick,gain;
 int x,y,top,rows,i,j,linked;
 if(!pixels||width<=0||height<=0)return;

 ph=(float)fmod(phase,RIBBON_TAU);
 if(!(ph>-7.f&&ph<7.f))ph=0.f;
 lv=ribbonClamp(level);
 open=1.f-ribbonClamp(reveal);
 open=1.f-open*open*open;
 fade=ribbonSmooth(ribbonClamp(reveal*1.8));
 pt=(float)height/RIBBON_POINT_HEIGHT;
 centre=(float)width*0.5f;
 mid=(float)height*0.5f;
 // The capsule grows from a bead to its full width while it fades in.
 radius=(mid-pt)*(0.72f+0.28f*open);
 if(radius<0.5f)radius=0.5f;
 half=(centre-pt)*(0.30f+0.70f*open);
 if(half<radius)half=radius;

 swell=pt*(3.1f+9.6f*lv)*open;  // height of the main wave
 sway=pt*(1.5f+4.3f*lv)*open;   // height of the ripple crossing it
 fan=0.34f+0.86f*lv;            // how far the threads of a fold spread
 thick=pt*0.80f;
 if(thick<1.05f)thick=1.05f;
 gain=(0.33f+0.37f*lv)*(0.80f*pt/thick);
 for(i=0;i<RIBBON_THREADS;i++){
  float u=2.f*(float)i/(RIBBON_THREADS-1)-1.f;
  sinA[i]=sinf(u*fan);cosA[i]=cosf(u*fan);
  sinB[i]=sinf(u*fan*1.55f);cosB[i]=cosf(u*fan*1.55f);
  offset[i]=u*pt*(1.5f+1.3f*lv);
  bright[i]=0.62f+0.38f*u*u*u*u; // crisp selvedges
 }

 for(top=0;top<height;top+=RIBBON_TILE){
  rows=height-top<RIBBON_TILE?height-top:RIBBON_TILE;
  linked=0;                        // the previous column holds thread positions
  for(x=0;x<width;x++){
   float px=(float)x+0.5f-centre;
   float t=px/half;                 // -1..1 along the capsule
   float ax=fabsf(px)-(half-radius);
   float env=1.f-t*t*1.10f;
   uint32_t *out=pixels+(size_t)top*(size_t)width+x;
   if(ax>radius+1.f||fade<=0.f){
    for(y=0;y<rows;y++,out+=width)*out=0;
    continue;
   }
   for(y=0;y<rows;y++)light[y][0]=light[y][1]=light[y][2]=0.f;
   if(env>0.f){
    env=env*(0.62f+0.38f*env);
    for(j=0;j<RIBBON_FOLDS;j++){
     float a=t*wave[j]*tau*0.5f+turn[j]*ph+start[j];
     float b=t*ripple[j]*tau*0.5f+turn2[j]*ph+start[j]*1.7f;
     float sa=sinf(a),ca=cosf(a),sb=sinf(b),cb=cosf(b);
     float twist=sinf(t*2.6f+turn[j]*ph+start[j]*0.6f);
     float glint=0.5f+0.5f*sinf(t*4.2f-2.f*ph+start[j]);
     float rgb[3],lo=1e9f,hi=-1e9f,power,body;
     ribbonColor(0.5f+t*0.60f+0.10f*twist+0.07f*(float)(j-1),rgb);
     glint*=glint;glint*=glint;
     power=gain*weight[j]*env*(1.75f-0.75f*env); // keep the tips luminous
     for(i=0;i<RIBBON_THREADS;i++){
      float wa=sa*cosA[i]+ca*sinA[i];
      float depth=ca*cosA[i]-sa*sinA[i];
      float wb=sb*cosB[i]+cb*sinB[i];
      float yy=mid+env*(swell*wa+sway*wb+offset[i]*twist);
      float slope=linked?yy-last[j][i]:0.f;
      float r=thick*sqrtf(1.f+slope*slope);
      float inv=1.f/r,sheen=0.5f+0.5f*depth;
      float p,white,c0,c1,c2;
      int y0,y1;
      last[j][i]=yy;
      if(yy<lo)lo=yy;
      if(yy>hi)hi=yy;
      // Threads facing the viewer catch the light, a glint slides along them.
      p=power*bright[i]*(0.22f+0.98f*sheen*sheen);
      white=glint*sheen*0.42f;
      p*=1.f+glint*sheen*0.9f;
      c0=p*(rgb[0]+(1.f-rgb[0])*white);
      c1=p*(rgb[1]+(1.f-rgb[1])*white);
      c2=p*(rgb[2]+(1.f-rgb[2])*white);
      y0=(int)ceilf(yy-r-0.5f)-top;if(y0<0)y0=0;
      y1=(int)floorf(yy+r-0.5f)-top;if(y1>=rows)y1=rows-1;
      for(y=y0;y<=y1;y++){
       float q=((float)(y+top)+0.5f-yy)*inv,k=1.f-q*q;
       if(k<=0.f)continue;
       k*=k;
       light[y][0]+=c0*k;light[y][1]+=c1*k;light[y][2]+=c2*k;
      }
     }
     // A translucent body and a soft halo hold the threads of a fold together.
     body=(hi-lo)*0.5f+pt*(7.f+3.f*lv);
     power=(0.125f+0.095f*lv)*weight[j]*env*(1.75f-0.75f*env);
     {
      float cy=(hi+lo)*0.5f,inv=1.f/body;
      int y0=(int)ceilf(cy-body-0.5f)-top,y1=(int)floorf(cy+body-0.5f)-top;
      if(y0<0)y0=0;
      if(y1>=rows)y1=rows-1;
      for(y=y0;y<=y1;y++){
       float q=((float)(y+top)+0.5f-cy)*inv,k=1.f-q*q;
       if(k<=0.f)continue;
       k*=k*power;
       light[y][0]+=rgb[0]*k;light[y][1]+=rgb[1]*k;light[y][2]+=rgb[2]*k;
      }
     }
    }
    linked=1;
   }
   for(y=0;y<rows;y++,out+=width){
    float py=(float)(y+top)+0.5f-mid,ay=fabsf(py);
    float d=ax>0.f?sqrtf(ax*ax+py*py)-radius:ay-radius; // distance to the glass edge
    float cover=0.5f-d,v,rim,gloss,alpha,noise,c[3];
    uint32_t h,rgbOut[3],aOut;
    int k;
    if(cover<=0.f){*out=0;continue;}
    if(cover>1.f)cover=1.f;
    v=py/radius;                                  // -1 top, 1 bottom
    rim=1.f+(d+0.5f*pt)/(pt*0.95f);               // hairline along the edge
    if(rim>1.f)rim=1.f;
    if(rim<0.f)rim=0.f;
    rim*=0.13f+0.17f*(v<0.f?-v:v*0.35f);
    gloss=1.f+(d+pt)/(pt*8.f);                    // light pooling under the upper edge
    if(gloss<0.f)gloss=0.f;
    if(gloss>1.f)gloss=1.f;
    gloss=gloss*gloss*(v<0.f?-v*0.085f:v*0.030f);
    alpha=0.90f+0.07f*rim;
    c[0]=0.040f-0.012f*v+rim+gloss*0.85f;
    c[1]=0.046f-0.014f*v+rim+gloss*0.92f;
    c[2]=0.088f-0.022f*v+rim*1.10f+gloss*1.15f;
    // Fixed grain hides banding in the dark gradient.
    h=(uint32_t)x*374761393u+(uint32_t)(y+top)*668265263u;
    h=(h^(h>>13))*1274126177u;
    noise=(float)(h>>24)*(1.f/255.f);
    alpha*=cover*fade;
    aOut=(uint32_t)(alpha*255.f+0.5f);
    for(k=0;k<3;k++){
     float e=light[y][k];
     float s=e*(1.f+0.30f*e)/(1.f+e*(0.55f+0.30f*e)); // roll off instead of clipping
     float z=(c[k]+(1.f-c[k])*(s<1.f?s:1.f))*cover*fade*255.f+noise;
     rgbOut[k]=(uint32_t)z;
     if(rgbOut[k]>255u)rgbOut[k]=255u;
     if(rgbOut[k]>aOut)aOut=rgbOut[k];            // keep the premultiplied invariant
    }
    *out=aOut<<24|rgbOut[0]<<16|rgbOut[1]<<8|rgbOut[2];
   }
  }
 }
}
#endif
