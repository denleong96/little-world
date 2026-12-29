"""world/clips/NAME.(wav|mp3) -> world/clips.h: 4-bit ADPCM at 16000 Hz. A missing clip leaves its slot empty and the
synth plays instead. Pitched clips get their own note measured, so the keys can tune them."""
import subprocess,glob,os,numpy as np
D='/home/claude/little-world/world/'; SR=16000
SFX='elephant cow truck car dog frog duck bird engine splash crunch wave bells giggle'.split()
WORDS='w_elephant w_cow w_truck w_car w_dog w_frog w_duck w_bird w_moon w_rain w_splash w_yummy w_uhoh w_hello w_come w_beach w_snow w_home w_night'.split()
ST=[7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767]
IX=[-1,-1,-1,-1,2,4,6,8]
def enc(x):
    p=i=0; o=[]
    for s in (x*32000).astype(int):
        d=s-p; c=0
        if d<0: c=8; d=-d
        st=ST[i]; q=st>>3
        if d>=st: c|=4; d-=st; q+=st
        if d>=st>>1: c|=2; d-=st>>1; q+=st>>1
        if d>=st>>2: c|=1; q+=st>>2
        p=max(-32768,min(32767,p-q if c&8 else p+q)); i=max(0,min(88,i+IX[c&7])); o.append(c)
    if len(o)%2: o.append(0)
    return bytes(o[k]|o[k+1]<<4 for k in range(0,len(o),2))
def load(f):
    r=subprocess.run(['ffmpeg','-v','error','-i',f,'-ac','1','-ar',str(SR),'-f','s16le','-'],capture_output=True,check=True).stdout
    return np.frombuffer(r,'<i2')/32768
def pitch(x):                            # the middle of what it sings, from its loud and steady parts
    o=[]
    for c in range(512,len(x)-512,160):
        s=x[c-512:c+512]
        if abs(s).max()<.35*abs(x).max(): continue
        s=s-s.mean(); a=np.correlate(s,s,'full')[len(s)-1:]; lo,hi=int(SR/2600),int(SR/80); k=lo+int(a[lo:hi].argmax()); q=a[k]/a[0]
        if 0<k<len(a)-1: d=(a[k-1]-a[k+1])/(2*(a[k-1]-2*a[k]+a[k+1])+1e-12); k=k+max(-1,min(1,d))
        o.append((69+12*np.log2(SR/k/440),q))
    o=[v for v in o if v[1]>.72]
    return (float(np.median([v[0] for v in o])),float(np.mean([v[1] for v in o]))) if len(o)>4 else (0,0)
MAX=dict(cow=1.1,elephant=1.0,engine=1.6,wave=2.0,giggle=1.1)
out=[];tab=[];off=0;have=[]
for n in SFX+WORDS:
    f=next(iter(glob.glob(os.environ.get('CLIPS',D+'clips')+f'/{n}.*')),None)
    if not f: tab.append(f'{{0, 0, 0.0f}}, /* {n} */'); continue
    x=load(f); pk=abs(x).max(); on=np.where(abs(x)>.04*pk)[0]; x=x
    x=x[:int(2.4*SR)]
    k=min(len(x)//4,500); x=x.copy(); 
    m,q=pitch(x) if n in ('elephant','cow','truck','car','dog','bird') else (0,0)
    if q<.35: m=0
    b=enc(x); tab.append(f'{{{off}, {len(x)}, {m:.2f}f}}, /* {n} {len(x)/SR:.2f} s, pitch sureness {q:.2f} */'); out.append(b); off+=len(b); have.append(n)
data=b''.join(out) or b'\0'
h='/* made by make_clips.py: do not edit */\nenum { '+', '.join('C_'+n.upper()+('' ) for n in [s if s[:2]!='w_' else s for s in SFX+WORDS])+', C_NCLIP };\n'
h+='typedef struct { uint32_t off, n; float midi; } clip_t;\nstatic const clip_t CLIP[C_NCLIP] = {\n    '+'\n    '.join(tab)+'\n};\nstatic const uint8_t CLIP_D[] = {'+','.join(str(v) for v in data)+'};\n'
open(D+'clips.h','w').write(h); print('clips:',have or 'none yet',f'{off/1024:.1f} KB')
