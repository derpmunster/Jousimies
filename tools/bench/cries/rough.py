# The distorted voices, measured without asking for their pitch (a tracker finds one in a scream for a third of a second at most): half-second windows of the held sound,
# the same figures for people and for ours.
#   python3 -I needs no pitch:  rough.py theirs | show <kind> [kName=v] | tell <kind> [kName=v] | settle <kind> [steps] [kName=v] kName ..       env SEX KEPT VOICE CRY
import os; os.environ.setdefault('OPENBLAS_NUM_THREADS','1'); os.environ.setdefault('OMP_NUM_THREADS','1')
import sys,pickle,csv,re,subprocess,hashlib,numpy as np,warnings
warnings.simplefilter('ignore'); H=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H]
import measure as M, near as N
from multiprocessing import Pool
R=M.R; KIND=dict(scream='HardcoreScream',growl='DeathGrowl',shriek='BlackShriek',clear='ClearVoice',edge='ClearVoice_High'); CACHE=M.REF+'fig_rough.pkl'
BANDS=((300,1000),(1000,2500),(2500,6000)); SPEEDS=((8,20),(20,40),(40,80),(80,160))
NAMES=['%d Hz'%(80*2**(a/3)) for a,b in N.G]+['tone %s'%b for b in('low','mid','high')]+['moves %d-%d at %d'%(*s,b[0]) for b in BANDS for s in SPEEDS]+['clear','flat mid','flat high','sways']
W=int(.5*R)
def one(s):
    s=s-s.mean(); s=s/(np.sqrt((s**2).mean())+1e-9); F=np.fft.rfft(s*np.hanning(len(s))); P=np.abs(F)**2; f=np.fft.rfftfreq(len(s),1/R); tot=P[(f>80)&(f<11000)].sum(); v=[10*np.log10(P[(f>=80*2**((a-.5)/3))&(f<80*2**((b-.5)/3))].sum()/tot+1e-6) for a,b in N.G]
    n=2048; Z=np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(s,n)[::512]*np.hanning(n),axis=1))**2; q=np.fft.rfftfreq(n,1/R)
    for l,h in BANDS:                                                                # how far the tone stands out of the noise: peaks over valleys, 45 ms windows
        n2=1440; Y=np.log10(np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(s,n2)[::480]*np.blackman(n2),4096,axis=1))**2+1e-9)[:,int(l*4096/R):int(h*4096/R)]; v.append(10*float(np.mean(np.percentile(Y,90,axis=1)-np.percentile(Y,20,axis=1))))
    X=np.fft.fft(s); g=np.fft.fftfreq(len(s),1/R)
    for l,h in BANDS:
        e=np.abs(np.fft.ifft(np.where((g>l)&(g<h),2*X,0))); m=e.mean(); E=np.abs(np.fft.rfft((e-m)*np.hanning(len(e))))**2*2/(np.hanning(len(e))**2).sum()/len(e); fe=np.fft.rfftfreq(len(e),1/R)
        v+=[20*np.log10(np.sqrt(2*E[(fe>=a)&(fe<b)].sum())/m+1e-4) for a,b in SPEEDS]
    ac=np.fft.irfft(np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(s,1600)[::800]*np.hanning(1600),3200,axis=1))**2*(np.fft.rfftfreq(3200,1/R)<4500),axis=1); w=np.correlate(np.hanning(1600),np.hanning(1600),'full')[1599:]; ac=ac[:,:900]/ac[:,:1]/(w[:900]/w[0]); v.append(100*float(np.median(ac[:,27:800].max(1))))
    for l,h in BANDS[1:]: y=Z[:,(q>l)&(q<h)]+1e-12; v.append(10*np.log10(float(np.median(np.exp(np.log(y).mean(1))/y.mean(1)))))
    L=10*np.log10(Z.sum(1)); v.append(float(np.std(L))); return np.array(v)
def held(x):
    """half-second windows of a take that are loud all through"""
    n=int(.02*R); L=10*np.log10((x[:len(x)//n*n].reshape(-1,n)**2).mean(1)+1e-12); top=np.percentile(L,95); out=[]; i=0
    while i+25<=len(L):
        if L[i:i+25].min()>top-14 and np.abs(np.median(L[i:i+12])-np.median(L[i+13:i+25]))<4: out.append(x[i*n:i*n+W]); i+=25
        else: i+=2
    return out[:4]
def take(r):
    try: x=M.load(M.REF+'emvd/x/audio/'+r[0])
    except Exception: return []
    return [(r[1],r[2],r[3],one(s)) for s in held(x)]
def theirs(kind,sex,kept=None): return [(w,v,q) for w,v,k,q in pickle.load(open(CACHE,'rb')) if k.startswith(KIND[kind]) and w[0]==sex and v in 'aiu' and (kept is None or (w in N.KEPT[sex])==kept)]
SAYS=dict(a=0,i=3,u=4)
def ours(kind,sex,consts=(),n=2,seed=0,keys=None):
    k_,f,g=N.KIND[kind]; r=np.random.default_rng(seed); L=[]; V=[]
    for key in keys or (N.KEYS if sex=='m' else N.HER)[kind]:
        for v in 'aiu':
            for _ in range(n): L.append('0.8 %d 1 %d %d 1 %g %g %d .15 .15 .2 0 .2'%(key+r.integers(-2,3),k_,SAYS[v],f*r.uniform(.9,1.05),g*r.uniform(.75,1.2),sex=='f')); V.append(v)
    t='/dev/shm/rough%d_%s'%(os.getpid(),hashlib.md5(repr((kind,consts,seed)).encode()).hexdigest()[:8]); subprocess.run([N.CRY,t,*consts],input='\n'.join(L),text=True,check=True,env=dict(os.environ,SR=str(R),WHO=str(seed))); x=np.fromfile(t,np.float32).astype(float); os.remove(t); m=len(x)//len(L); a=int(.2*R)
    room=np.random.default_rng(5).standard_normal(W)*1e-3; return [('us',v,one(x[i*m+a:i*m+a+W]/np.abs(x[i*m:(i+1)*m]).max()+room)) for i,v in enumerate(V)]
def tell(A,B):
    """how often right on a person not met"""
    X=np.array([q[2] for q in A+B]); y=np.array([0]*len(A)+[1]*len(B)); who=np.array([q[0] for q in A+B]); s=np.percentile(X,84,0)-np.percentile(X,16,0)+1e-6; X=np.clip((X-np.median(X,0))/s*2,-4,4); X=np.hstack([X,np.abs(X)-1]); ok=[]; g=np.random.default_rng(2); fold=g.integers(0,5,len(y)); wrong=[]
    for w in sorted(set(who[y==0])): tr=(who!=w)&((y==0)|(fold!=0)); W_=N.fit(X[tr],y[tr]); ok.append(np.mean(X[who==w]@W_[:-1]+W_[-1]<=0))
    P=sorted(set(who[y==0])); 
    for k in range(5): out=set(P[k::5]); tr=((y==0)&~np.isin(who,list(out)))|((y==1)&(fold!=k)); W_=N.fit(X[tr],y[tr]); wrong.append(np.mean(X[(y==1)&(fold==k)]@W_[:-1]+W_[-1]>0))
    W_=N.fit(X,y)[:-1]; K=NAMES+['spread '+k for k in NAMES]; return 50*(np.mean(ok)+np.nanmean(wrong)),[(K[j],round(float(W_[j]),1)) for j in np.argsort(-np.abs(W_))[:7]]
def singles(A,least=6):
    P=[w for w in sorted(set(q[0] for q in A)) if sum(q[0]==w for q in A)>=least]; return {w:tell([q for q in A if q[0]!=w],[q for q in A if q[0]==w])[0] for w in P}
def loss(A,B):
    a=np.array([np.median([q[2] for q in A if q[0]==w],0) for w in sorted(set(q[0] for q in A))]); m=np.median(a,0); X=np.array([q[2] for q in A]); s=(np.percentile(X,84,0)-np.percentile(X,16,0))/2+1e-6; Y=np.array([q[2] for q in B]); t=(np.percentile(Y,84,0)-np.percentile(Y,16,0))/2+1e-6
    return float((np.clip(np.abs(np.median(Y,0)-m)/s,0,3)**2).mean()+.3*np.clip(np.abs(np.log(t/s)),0,2).mean())
def _s(a): return _go(a)
if __name__=='__main__':
    do=sys.argv[1]; sex=os.environ.get('SEX','m'); C=tuple(a for a in sys.argv[3:] if '=' in a); seed=int(os.environ.get('VOICE','3')); kept={'1':True,'0':False}.get(os.environ.get('KEPT'))
    if do=='theirs':
        g={r['singer_id']:r['gender'].lower() for r in csv.DictReader(open(M.REF+'emvd/metadata_singers.csv'))}; J=[(r['file_name'],g[r['singer_id']]+r['singer_id'],r['vowel'],r['name']+'_'+r['range']) for r in csv.DictReader(open(M.REF+'emvd/metadata_files.csv')) if r['name'] in KIND.values()]
        with Pool(4) as p: r=[q for v in p.imap_unordered(take,J,4) for q in v]
        pickle.dump(r,open(CACHE,'wb')); print(len(J),'takes',len(r),'windows'); [print(k,s,len(theirs(k,s)),'windows',len(set(q[0] for q in theirs(k,s))),'people') for k in KIND for s in 'mf']; sys.exit()
    kind=sys.argv[2]; A=theirs(kind,sex,kept)
    if do=='show':
        B=ours(kind,sex,C,4,seed); X=np.array([q[2] for q in A]); Y=np.array([q[2] for q in B]); print('loss %.3f'%loss(A,B)); [print('%-22s %6.1f %6.1f %6.1f : %6.1f %6.1f %6.1f'%(n,*np.percentile(X[:,j],(15,50,85)),*np.percentile(Y[:,j],(15,50,85)))) for j,n in enumerate(NAMES)]
    if do=='quick': [print('%-60s'%z,'voice %d: %.0f %%'%(s,tell(A,ours(kind,sex,C+tuple(z.split()),4,s))[0]),tell(A,ours(kind,sex,C+tuple(z.split()),4,s))[1][:4],flush=True) for z in os.environ['TRY'].split(';') for s in (31,)]
    if do=='tell': p,why=tell(A,ours(kind,sex,C,4,seed)); y=singles(A); print('%s %s voice %d: ours told from %d people %.0f %%, one of them from the others %.0f %% (%s)\n   '%(kind,sex,seed,len(set(q[0] for q in A)),p,np.median(list(y.values())) if y else np.nan,' '.join('%s %.0f'%q for q in y.items())),why,flush=True)
    if do=='settle':
        steps=next((int(a) for a in sys.argv[3:] if a.isdigit()),30); src=open(H+'/../../../Source/DSP/Cries.h').read(); names=[a for a in sys.argv[3:] if a[0]=='k' and '=' not in a]; fixed=dict(a.split('=') for a in C); A=theirs(kind,sex,False if sex=='m' else None)                 # (too few women to set any aside)
        def value(n):
            if n in fixed: return float(fixed.pop(n))
            if n[-1].isdigit() and re.search(n[:-1]+r'\[4\]',src): return float(re.search(n[:-1]+r'\[4\] = \{([^}]*)\}',src)[1].split(',')[int(n[-1])].strip().rstrip('f'))
            return float(re.search(r'\b'+n+r' = (-?[\d.]+)f',src)[1])
        x=np.array([value(n) for n in names]); g=np.random.default_rng(1); sc=np.maximum(np.abs(x),.05); sig=float(os.environ.get('SIG','.3')); z=np.zeros(len(x)); cov=np.ones(len(x)); job=lambda v: [f'{n}={max(0,q):.5g}' for n,q in zip(names,v)]+[f'{a}={b}' for a,b in fixed.items()]
        def go(a): v,s=a; B=ours(kind,sex,tuple(job(v)),2,20+s); return loss(A,B)+max(0,tell(A,B)[0]-60)/25
        _go=go
        with Pool(4) as p:
            best=(np.mean(p.map(_s,[(x,s) for s in range(4)])),z); print('from %.3f'%best[0],flush=True)
            for k in range(steps):
                Z=[z+sig*cov*g.standard_normal(len(z)) for _ in range(12)]; S=p.map(_s,[(x+sc*q,k%5) for q in Z]); o=np.argsort(S)[:4]; cov=.8*cov+.2*np.clip(np.std([Z[i] for i in o],0)/sig*1.6,.3,2); z=np.mean([Z[i] for i in o],0); sig*=.96
                if k%6==5 or k==steps-1:
                    q=np.mean(p.map(_s,[(x+sc*z,s) for s in range(4)])); print(k,'%.3f'%q,flush=True)
                    if q<best[0]: best=(q,z.copy()); print('   ',' '.join(job(x+sc*z)),flush=True)
        print(' '.join(job(x+sc*best[1])))
