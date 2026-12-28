#pragma once
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#define PEPE_WIDTH 116
#define PEPE_HEIGHT 84

// The existing audio meter reports sqrt(9 * RMS). Hysteresis and a short hold
// bridge consonants without making every low-level noise a new keystroke.
typedef struct {
 double hold, gaze, beat, idle;
} PepeMotion;

static void advancePepe(PepeMotion *p,double dt,double level,bool reduced){
 dt=fmin(fmax(dt,0),.125);
 if(level>(p->hold>0?.18:.25))p->hold=reduced?1:.24;
 else p->hold=fmax(0,p->hold-dt);
 if(reduced){p->gaze=p->hold>0;return;}
 if(p->hold>0)p->gaze=fmin(1,p->gaze+dt/.17);
 else p->gaze=fmax(0,p->gaze-dt/.21);
 if(p->gaze>0)p->beat=fmod(p->beat+dt*(.74+.84*level),2.1);
 else p->beat=0;
 p->idle=fmod(p->idle+dt,3.8);
}


typedef struct {
 PepeMotion pose;
 double reveal;
 bool reduced;
} Motion;

static Motion newMotion(bool reduced){
 return (Motion){.reveal=reduced?1:0, .reduced=reduced};
}

static void advanceMotion(Motion *m,double dt,double level,bool listening){
 dt=fmin(fmax(dt,0),.125);
 advancePepe(&m->pose,dt,listening?level:0,m->reduced);
 m->reveal=m->reduced?listening:fmin(1,fmax(0,m->reveal+dt*(listening?1/.26:-1/.16)));
}
