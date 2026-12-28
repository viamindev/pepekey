#pragma once
#include "Ribbon.h"

typedef struct {
 double phase, level, reveal;
 int reduced;
} Motion;

static Motion newMotion(int reduced){
 return (Motion){.phase=0.9, .reveal=reduced?1:0, .reduced=reduced};
}

// Integrate elapsed time, so pauses in the UI thread don't advance the wave by a whole cycle.
static void advanceMotion(Motion *m,double dt,double input,int listening){
 double target=listening?ribbonClamp((input-0.045)*1.13):0;
 dt=fmin(fmax(dt,0),0.125);
 m->level+=(target-m->level)*(1-exp(-dt/(target>m->level?0.065:0.23)));
 if(m->reduced){m->reveal=listening;return;}
 m->phase=fmod(m->phase+dt*(0.8+1.5*m->level),RIBBON_TAU);
 m->reveal=ribbonClamp(m->reveal+dt*(listening?1/0.26:-1/0.16));
}
