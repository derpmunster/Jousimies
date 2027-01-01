# What has to hold besides the tone (near.py tell): the key is the note, and nothing clicks.
#   python3 gate.py <belt|edge|scream|growl|shriek> [kName=value ...]      env SEX=m/f
import os,sys,subprocess,numpy as np
H=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H]
import measure as M, near as N
R=32000
def sung(lines,who=0,consts=(),slide=0):
    t='/dev/shm/gate%d'%os.getpid(); subprocess.run([N.CRY,t,*consts],input='\n'.join(lines),text=True,check=True,env=dict(os.environ,SR=str(R),WHO=str(who),SLIDE=str(slide))); x=np.fromfile(t,np.float32).astype(float); os.remove(t); return x
def line(held,key,kind,f,g,vel=1,tail=.3,says=0,sex='m',scoop=0,fall=0): return '%g %g %g %d %d 1 %g %g %d %g %g .2 0 %g'%(held,key,vel,kind,says,f,g,sex=='f',scoop,fall,tail)
def cents(x,key,a,b):
    hz=440*2**((key-69)/12); F,C,_=M.f0s(x/np.abs(x).max(),max(40,.7*hz),1.45*hz); T=np.arange(len(F))*.01; u=(T>=a)&(T<b)&(C>.3); return T,1200*np.log2(F/hz),u
def comb(x,key,a,b):
    """cents off the key: where a comb of overtones finds most, over the whole held note (short frames are misled by roughness), the middle of its vibrato and not one of the ends"""
    s=x[int(a*R):int(b*R)]*np.hanning(int(b*R)-int(a*R)); n=1<<18; P=np.abs(np.fft.rfft(s,n)); P=P/(np.convolve(P,np.ones(801)/801,'same')+1e-9); hz=440*2**((key-69)/12); c=np.arange(-150,151); h=np.arange(1,max(3,int(3500/hz))+1); return float(c[np.argmax(np.convolve([np.minimum(P[np.round(hz*2**(q/1200)*h*n/R).astype(int)],12).mean() for q in c],np.hanning(83)/np.hanning(83).sum(),'same'))])
def clicks(x):
    """the largest jump of the top (above 9 kHz) against what is usual around it, dB: a click stands out alone"""
    X=np.fft.rfft(x); X[:int(9000/R*len(x))]=0; y=np.abs(np.fft.irfft(X,len(x))); n=len(y)//32; p=y[:n*32].reshape(n,32).max(1); l=np.array([np.percentile(p[max(0,i-40):i+40],90) for i in range(n)]); k=p>np.abs(x).max()*2e-3; return float((20*np.log10(p[k]/(l[k]+1e-9))).max()) if k.any() else -99.
if __name__=='__main__':
    what=sys.argv[1]; sex=os.environ.get('SEX','m'); C=tuple(a for a in sys.argv[2:] if '=' in a); kind,f,g=N.KIND[what]; keys={'m':(45,57,64),'f':(55,62,69)}[sex]
    if what in('growl',): keys=(33,45,52) if sex=='m' else (40,50,55)
    if what in('scream','shriek'): keys=(55,64,72) if sex=='m' else (62,69,76)
    bad=0
    for key in keys:
        off=[]; land=[]; sway=[]
        for who in range(8):
            x=sung([line(1.4,key,kind,f,g,sex=sex,says=who%3)],who,C); T,c,u=cents(x,key,.15,1.3); off.append(comb(x,key,.15,1.3)); q=(np.abs(c-off[-1])<(40 if what in('belt','edge') else 100)); i=np.where((T>=0)&(T<.6)&q)[0]; land.append(next((T[k] for k in i if q[k:k+6].all()),9)); sway.append(np.std(np.clip(c[u],-200,200)))
        w=max(np.abs(off)); bad+=w>(20 if what in('belt','edge') else 30) or (key>=40 and np.median(land)>.1);          # (below that 50 ms hold too few swings to say)
        print('key %d: off by %s cents (worst %.0f), there after %.2f s (last %.2f), moves %.0f cents'%(key,' '.join('%.0f'%o for o in off),w,np.median(land),max(land),np.median(sway)))
    lo=keys[0]; S=[lo+o+d for o in(0,12) for d in(0,2,4,5,7,9,11)]+[lo+24]; x=sung([line(.28,k,kind,f,g,tail=.42,sex=sex) for k in S],1,C); m=len(x)//len(S); n=int(.3*R); y=np.zeros(n*len(S)+m); w=[]
    for i in range(len(S)): y[i*n:i*n+m]+=x[i*m:(i+1)*m]                          # each note rings out under the next, as in the synth
    for i,k in enumerate(S): T,c,u=cents(x[i*m:(i+1)*m],k,.12,.27); w.append(comb(x[i*m:(i+1)*m],k,.03,.28))
    print('scale over two octaves: '+' '.join('%.0f'%v for v in w)+' cents; largest jump %.1f dB'%clicks(y)); bad+=np.median(np.abs(w))>15
    x=sung([line(1.6,keys[1],kind,f,g,sex=sex)],2,C,slide=7); print('slide over a fifth: largest jump %.1f dB'%clicks(x))
    y=sum(sung([line(1.6,keys[1]+d,kind,f,g,sex=sex)],3+d,C) for d in(0,4,7)); print('triad: largest jump %.1f dB, peak %.2f'%(clicks(y),np.abs(y).max()))
    for v in(.2,.5,1.): x=sung([line(1.,keys[1],kind,f,g,vel=v,sex=sex)],1,C); s=np.abs(np.fft.rfft(x)); q=np.fft.rfftfreq(len(x),1/R); print('velocity %.1f: peak %.3f, over 1 kHz %.1f dB'%(v,np.abs(x).max(),10*np.log10((s[q>1000]**2).sum()/(s**2).sum())))
    print('PASSED' if not bad else 'NOT PASSED: %d'%bad)
