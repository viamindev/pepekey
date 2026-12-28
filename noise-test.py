import array, math, random, wave, pathlib
import sys
root=pathlib.Path(sys.argv[1])
for lang in ('ru','en'):
 name=f'test-{lang}.wav'
 with wave.open(str(root/name)) as f:
  assert (f.getframerate(),f.getsampwidth(),f.getnchannels())==(16000,2,1)
  data=array.array('h',f.readframes(f.getnframes()))
  params=f.getparams()
 rng=random.Random(137)
 rms=math.sqrt(sum(x*x for x in data)/len(data))
 for db in (12,6,0):
  folder=pathlib.Path('target')/f'noise-{db}'
  folder.mkdir(exist_ok=True)
  mix=array.array('h')
  for i,s in enumerate(data):
   noise=rms*(10**(-db/20))*(math.sin(math.tau*120*i/16000)+math.sqrt(1.5)*rng.uniform(-1,1))
   mix.append(max(-32768,min(32767,round(s+noise))))
  with wave.open(str(folder/name),'wb') as f:
   f.setparams(params);f.writeframes(mix.tobytes())
