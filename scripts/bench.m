// macOS engine only, no microphone, hotkey, window or typing. PCM16 WAV via AVFoundation.
#import <AVFoundation/AVFoundation.h>
#include <sys/resource.h>
extern void initialize(const char*, void(*)(int,const char*));
extern void begin_session(bool,bool),samples(const float*,size_t),end_session(void);
static dispatch_semaphore_t done;
static void result(int code,const char *s){
 if(code==2||code==3)return;
 if(code<0||!*s){fprintf(stderr,"Engine error or empty result: %s\n",s);exit(2);}
 dispatch_semaphore_signal(done);
}
static void waitResult(void){
 if(dispatch_semaphore_wait(done,dispatch_time(DISPATCH_TIME_NOW,30*NSEC_PER_SEC)))exit(3);
}
int main(int argc,char **argv){@autoreleasepool{
 if(argc!=2)return 1;
 done=dispatch_semaphore_create(0);
 initialize("models",result);waitResult();
 BOOL paced=getenv("PEPEKEY_REALTIME")!=NULL;
 for(int lang=0;lang<2;lang++){
  NSString *path=[@(argv[1]) stringByAppendingPathComponent:lang?@"test-en.wav":@"test-ru.wav"];
  AVAudioFile *file=[[AVAudioFile alloc]initForReading:[NSURL fileURLWithPath:path] error:nil];
  if(!file||file.processingFormat.sampleRate!=16000||file.processingFormat.channelCount!=1)return 4;
  AVAudioPCMBuffer *b=[[AVAudioPCMBuffer alloc]initWithPCMFormat:file.processingFormat frameCapacity:file.length];
  if(![file readIntoBuffer:b error:nil])return 5;
  for(int n=0;n<=(paced?3:7);n++){
   clock_t cpu=clock();
   double start=NSProcessInfo.processInfo.systemUptime;
   begin_session(lang,true);
   for(size_t i=0;i<b.frameLength;i+=640){
    size_t count=MIN(640,b.frameLength-i);
    if(paced){
     double delay=start+(i+count)/16000.-NSProcessInfo.processInfo.systemUptime;
     if(delay>0)[NSThread sleepForTimeInterval:delay];
    }
    samples(b.floatChannelData[0]+i,count);
   }
   end_session();waitResult();
   double wall=NSProcessInfo.processInfo.systemUptime-start;
   if(n)printf("%s %.4f %.5f %.5f\n",lang?"EN":"RU",b.frameLength/16000.,wall,(double)(clock()-cpu)/CLOCKS_PER_SEC);
  }
 }
 struct rusage usage;getrusage(RUSAGE_SELF,&usage);
 printf("peak RSS %.1f MB\n",usage.ru_maxrss/1e6);
}}
