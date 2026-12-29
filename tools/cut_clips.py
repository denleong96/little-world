"""raw/*.mp3 -> world/clips/*.wav: each clip cut tight, level-matched, no click at either end"""
import subprocess,json,numpy as np,wave
R='/home/claude/little-world/raw/'; O='/home/claude/little-world/world/clips/'; SR=16000
def L(f): return np.frombuffer(subprocess.run(['ffmpeg','-v','error','-i',R+f,'-ac','1','-ar',str(SR),'-af','highpass=f=80,lowpass=f=7600','-f','s16le','-'],capture_output=True,check=True).stdout,'<i2')/32768.
def put(n,x,on,fade,level):
    a=abs(x); i=int(np.argmax(a>on*a.max())); x=x[max(0,i-int(.006*SR)):].copy()
    e=np.sqrt(np.convolve(x**2,np.ones(320)/320,'same')); last=np.where(e>.03*e.max())[0][-1]; x=x[:min(len(x),last+int(.03*SR))]
    k=min(int(.004*SR),len(x)); x[:k]*=np.linspace(0,1,k); k=min(int(fade*SR),len(x)); x[-k:]*=np.linspace(1,0,k)**1.5
    loud=np.sort(np.sqrt(np.convolve(x**2,np.ones(800)/800,'same')))[int(-.25*len(x)):].mean(); g=level/loud; x=x*g
    x=np.tanh(x*1.05)/1.05 if abs(x).max()>.9 else x; x=np.clip(x,-.95,.95)
    w=wave.open(O+n+'.wav','w'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((x*32767).astype('<i2').tobytes()); print(f'{n:10s} {len(x)/SR:.2f}s peak {abs(x).max():.2f}')
for n,f,a,b,on,fade,lv in (('elephant','elephant_1',.88,1.85,.08,.15,.28),('cow','cow_1',1.17,2.14,.08,.22,.30),('truck','truck_1',.45,1.15,.2,.12,.28),('car','car_1',.2,.62,.3,.06,.26),
    ('dog','dog_2',.45,1.0,.12,.12,.32),('frog','frog_1',.2,.9,.10,.08,.26),('duck','duck_1',.05,.6,.12,.06,.30),('bird','bird_1',.12,.86,.12,.10,.20),('splash','splash_1',0,1.2,.1,.4,.26),
    ('crunch','crunch_1',.80,1.35,.1,.1,.30),('wave','wave_1',2.0,4.4,.02,.8,.16),('bells','bells_1',.1,.75,.1,.2,.24),('giggle','giggle_1',.15,.70,.06,.12,.26)):
    put(n,L(f+'.mp3')[int(a*SR):int(b*SR)],on,fade,lv)
# the engine: a seamless loop, its end melted into its start at the best match
x=L('engine_1.mp3'); s=int(2*SR); xf=int(.12*SR); ref=x[s:s+xf]; best=max(range(int(1.2*SR),int(1.8*SR),4),key=lambda d:np.dot(ref,x[s+d:s+d+xf])/(np.linalg.norm(x[s+d:s+d+xf])+1e-9))
l=x[s+0:s+best+xf].copy(); r=np.linspace(0,1,xf); l[:xf]=l[:xf]*r+l[best:best+xf]*(1-r); l=l[:best]; l=l/np.sqrt((l**2).mean())*.17; l=np.tanh(l)
w=wave.open(O+'engine.wav','w'); w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR); w.writeframes((l*32767).astype('<i2').tobytes()); print('engine',len(l)/SR,'loop')
W='elephant cow truck car dog frog duck bird moon rain splash yummy uhoh hello come beach snow home night'.split()
G=[1]*13+[2,2,3,2] if 0 else None
v=L('voice_1.mp3'); ws=[(a.get('text') or a.get('word'),a['start'],a['end']) for a in json.load(open(R+'voice_1.json'))]
ws=[a for a in ws[10:] if a[0][0]!='[' and a[0][-1]!=']']; n=[1]*12+[2,1,3,2,1,2,2]; k=0; spans=[]
for name,c in zip(W,n): spans.append((name,' '.join(a[0] for a in ws[k:k+c]),ws[k][1],ws[k+c-1][2])); k+=c
assert k==len(ws); print([(a,b) for a,b,_,_ in spans])
for i,(name,t,a,b) in enumerate(spans):
    nxt=spans[i+1][2] if i+1<len(spans) else len(v)/SR
    put('w_'+name,v[int(max(0,a-.05)*SR):int(min(b+.28,nxt-.08)*SR)],.05,.08,.24 if name!='night' else .19)
