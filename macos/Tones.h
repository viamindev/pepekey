#import <AVFoundation/AVFoundation.h>

static AVAudioPlayer *tone(BOOL rising){
 // Short rising / falling chirps, 16-bit mono PCM. Use the normal audio output.
 const int n=7680;
 NSMutableData *pcm=[NSMutableData dataWithLength:44+n*2];
 uint32_t header[]={0x46464952,36+n*2,0x45564157,0x20746d66,16,0x00010001,48000,96000,0x00100002,0x61746164,n*2};
 memcpy(pcm.mutableBytes,header,44);
 int16_t *p=(int16_t*)pcm.mutableBytes+22;
 double phase=0;
 for(int i=0;i<n;i++){
 double t=(double)i/n;
 phase+=2*M_PI*(rising?570+350*t:840-350*t)/48000;
 p[i]=17500*sin(phase)*fmin(1,t*16)*pow(1-t,1.3);
 }
 AVAudioPlayer *player=[[AVAudioPlayer alloc]initWithData:pcm error:nil];
 player.volume=0.85;return player;
}
static BOOL playTone(AVAudioPlayer *p){
 p.currentTime=0;
 if([p play])return YES;
 NSBeep();return NO;
}
