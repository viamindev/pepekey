#pragma once
#include <cairo.h>
typedef cairo_t *PepeCanvas;
#define pepeMove cairo_move_to
#define pepeLine cairo_line_to
#define pepeCurve cairo_curve_to
#define pepeClose cairo_close_path
#define pepeSave cairo_save
#define pepeRestore cairo_restore
#define pepeTranslate cairo_translate
#define CHANNELS(rgb) ((rgb)>>16)/255., (((rgb)>>8)&255)/255., ((rgb)&255)/255.

static void pepeQuad(PepeCanvas c,double x,double y,double u,double v){
 double a,b;
 cairo_get_current_point(c,&a,&b);
 cairo_curve_to(c,(a+2*x)/3,(b+2*y)/3,(u+2*x)/3,(v+2*y)/3,u,v);
}
static void pepeStroke(PepeCanvas c,double width,unsigned rgb){
 cairo_set_source_rgb(c,CHANNELS(rgb));
 cairo_set_line_width(c,width);
 cairo_stroke(c);
}
static void pepeShade(PepeCanvas c,unsigned top,unsigned bottom,double width){
 double x,y,u,v;
 cairo_path_extents(c,&x,&y,&u,&v);
 cairo_pattern_t *g=cairo_pattern_create_linear(0,y,0,v);
 cairo_pattern_add_color_stop_rgb(g,0,CHANNELS(top));
 cairo_pattern_add_color_stop_rgb(g,1,CHANNELS(bottom));
 cairo_set_source(c,g);
 cairo_fill_preserve(c);
 cairo_pattern_destroy(g);
 pepeInk(c,width);
}
static void oval(PepeCanvas c,double x,double y,double rx,double ry,unsigned rgb){
 cairo_save(c);
 cairo_translate(c,x,y);
 cairo_scale(c,rx,ry);
 cairo_arc(c,0,0,1,0,2*M_PI);
 cairo_set_source_rgb(c,CHANNELS(rgb));
 cairo_fill(c);
 cairo_restore(c);
}
static void pepeLid(PepeCanvas c,double x,double y){
 cairo_path_t *lid=cairo_copy_path(c);
 cairo_save(c);
 cairo_set_source_rgb(c,CHANNELS(0xfff6e8));
 cairo_fill_preserve(c);
 cairo_clip(c);
 oval(c,x,y,49,45,0x050505);
 oval(c,x+14,y+3,12.5,8,0xfff6e8);
 oval(c,x,y-23,8,6,0xfff6e8);
 cairo_restore(c);
 cairo_append_path(c,lid);
 cairo_path_destroy(lid);
 pepeInk(c,10);
}
static void roundedKey(PepeCanvas c,double x,double y,double w,double h,double r){
 cairo_arc(c,x+w-r,y+r,r,-M_PI_2,0);
 cairo_arc(c,x+w-r,y+h-r,r,0,M_PI_2);
 cairo_arc(c,x+r,y+h-r,r,M_PI_2,M_PI);
 cairo_arc(c,x+r,y+r,r,M_PI,3*M_PI_2);
 cairo_close_path(c);
}
static void pepeKey(PepeCanvas c,int w,int h,double skew,unsigned edge,unsigned cap){
 cairo_matrix_t shear={1,0,skew,1,0,0};
 cairo_transform(c,&shear);
 roundedKey(c,0,0,w,h,10);
 cairo_set_source_rgb(c,CHANNELS(edge));
 cairo_fill(c);
 roundedKey(c,4,3,w-8,h*.56-3,8);
 cairo_set_source_rgb(c,CHANNELS(cap));
 cairo_fill(c);
 roundedKey(c,0,0,w,h,10);
 pepeInk(c,8.5);
}
#undef CHANNELS
