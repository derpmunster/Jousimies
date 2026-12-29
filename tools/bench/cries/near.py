# How near the voices of Cries.h are to recorded people: the same figures (measure.py) from both.
#   python3 near.py show belt [kName=value ...]        every figure, theirs and ours
#   python3 near.py settle belt [steps] kName kName .. turns those constants until ours are as near as they get
#   python3 near.py tell belt [kName=value ...]        can a program tell ours from people it has not met, against one of them from the others
import os; os.environ.setdefault('OPENBLAS_NUM_THREADS','1'); os.environ.setdefault('OMP_NUM_THREADS','1')
import sys,pickle,re,subprocess,hashlib,numpy as np,warnings
warnings.simplefilter('ignore'); H=os.path.dirname(os.path.abspath(__file__)); sys.path[:0]=[H]
import measure as M
CRY=os.environ.get('CRY',H+'/../../../build/cry'); SAYS=dict(a=0,e=1,o=2,i=3)
KEPT={'m':('m7','m11','m4','m12','m17'),'f':('f4','f9','f20')}                                  # never settled on
KIND=dict(belt=(1,.92,.0),edge=(1,1.,.45),scream=(2,1.,.8),growl=(3,1.,.8),shriek=(4,1.,.8))
KEYS=dict(belt=(45,52,57,61,64),edge=(52,57,61,64),scream=(55,62,67,70),growl=(38,43,48,52),shriek=(58,63,68,73)); HER=dict(belt=(57,62,67,71),edge=(60,65,70),scream=(64,69,72),growl=(45,50,55),shriek=(70,76,82))
FIG=[a+' '+b for a in('noise','half','third') for b in('low','mid','high')]+['tremble','strays','shakes','clear']
G=[(4,7),(7,9),(9,11),(11,13),(13,15),(15,17),(17,19),(19,21)]                                   # colour: 200-400, -630, -1000, -1600, -2500, -4000, -6300, -10000 Hz
HELD=(1.55,.7,1.5)                                                                                    # how long ours are held, and from where to where they are measured: in the middle of the note, as theirs are, with the vibrato there
def row(r,sex='m'):
    v=[r.get(k,np.nan) for k in FIG]; v[9]*=100; v[12]=100*v[12]; e=10**(r['th']/10); return np.array(v+[10*np.log10(e[a:b].sum()+1e-6) for a,b in G]+[12*np.log2(r['hz']/440)+69])
NAMES=FIG+['%d Hz'%(80*2**(a/3)) for a,b in G]
def theirs(what,sex,kept=None):
    D=pickle.load(open(M.REF+'fig_belt.pkl','rb'))+pickle.load(open(M.REF+'fig_metal.pkl','rb')); out=[]
    for r in D:
        if 'H' not in r or r['who'][0]!=sex or r['len']<.4: continue
        if kept is not None and (r['who'] in KEPT[sex])!=kept: continue
        k=r['kind']; v=re.search(r'_([aeiou])(?:_\d)?\.wav$',r['file']); v=v[1] if v else k.split('_')[-1]
        ok={'belt':k in('belt','forte') or k.startswith(('ClearVoice_High','ClearVoice_Mid')),'edge':k=='belt' or k.startswith('ClearVoice_High'),'scream':k.startswith('HardcoreScream'),'growl':k.startswith('DeathGrowl'),'shriek':k.startswith('BlackShriek')}[what]
        if not ok or (what in('belt','edge') and (r['clear']<.8 or r['strays']>110 or v not in SAYS or v=='i')): continue
        out.append((r['who'],v if v in SAYS else 'a',row(r)))
    return out
def ours(what,sex,consts=(),n=1,force=None,seed=0,keys=None):
    kind,f,g=KIND[what]; f=force or f; L=[]; at=0; W=[]; g_=np.random.default_rng(seed)
    for key in keys or (KEYS if sex=='m' else HER)[what]:
        for v in 'aeo':
            for _ in range(n): k=key+g_.integers(-2,3); L.append('%g %d 1 %d %d 1 %g %g %d .15 .15 .2 %g .25'%(HELD[0],k,kind,SAYS[v],f*g_.uniform(.9,1.05),g*g_.uniform(.8,1.2),sex=='f',g_.choice([0,60,75,90] if sex=='f' else [0,60,90,120]) if what=='belt' else 0)); W.append((v,k))
    t='/dev/shm/cry%d_%s'%(os.getpid(),hashlib.md5(repr((what,sex,consts,seed)).encode()).hexdigest()[:8]); subprocess.run([CRY,t,*consts],input='\n'.join(L),text=True,check=True,env=dict(os.environ,SR='32000',WHO=str(seed))); x=np.fromfile(t,np.float32).astype(float); os.remove(t)
    N=int((HELD[0]+.25)*32000); N=(N+15)//16*16; out=[]
    room=np.random.default_rng(5).standard_normal(N)
    for i,(v,k) in enumerate(W):
        s=x[i*N:(i+1)*N]; s=s/np.abs(s).max()+room*3e-4; hz=440*2**((k-69)/12); F,C,_=M.f0s(s,max(40,.6*hz),1.7*hz); T=np.arange(len(F))*.01; r=M.seg(s,HELD[1],HELD[2],F,C,T); q=row(r); out.append(('us',v,q))
    return out
def middle(R): return np.nanmedian(np.array([np.nanmedian([r[2] for r in R if r[0]==w],0) for w in sorted(set(r[0] for r in R))]),0)
def near_keys(R,O,wide=4):
    """theirs, as many of each height as ours have"""
    k=np.array([o[2][-1] for o in O]); return [r for r in R if np.abs(k-r[2][-1]).min()<wide]
def loss(R,O):
    e=0; n=0
    ks=sorted(set(round(o[2][-1]/6) for o in O))
    for kk in ks:
        o=np.array([q[2] for q in O if round(q[2][-1]/6)==kk]); r=np.array([q[2] for q in R if abs(q[2][-1]/6-kk)<.75])
        if len(r)<8 or len(o)<3: continue
        mr,mo=np.nanmedian(r,0),np.nanmedian(o,0); s=(np.nanpercentile(r,84,0)-np.nanpercentile(r,16,0))/2+1e-6; so=(np.nanpercentile(o,84,0)-np.nanpercentile(o,16,0))/2+1e-6
        d=np.clip(np.abs(mr-mo)/s,0,3)[:-1]; w=np.ones(len(d)); w[13:]=1.3; w[10:12]=.1; w[9]=2.5; e+=np.nansum(w*d**2)/w.sum()+.4*np.nanmean(np.clip(np.abs(np.log(so/s))[:-1],0,2)); n+=1
    return e/max(n,1)
def _b(a): return _both(a)
def _s(a): return _score(a)
def fit(X,y,c=.3):
    w=np.zeros(X.shape[1]+1); Z=np.hstack([X,np.ones((len(X),1))]); v=np.where(y==1,.5/(y==1).mean(),.5/(y==0).mean())
    for _ in range(25): q=1/(1+np.exp(-np.clip(Z@w,-30,30))); P=np.eye(len(w))*c*len(X)/20; P[-1,-1]=0; w-=np.linalg.solve((Z*(v*q*(1-q))[:,None]).T@Z+P+1e-9*np.eye(len(w)),Z.T@(v*(q-y))+P@w)
    return w
def tell(A,B):
    """how often right on a person and a vowel not met"""
    X=np.array([np.delete(q[2][:-1],[10,11]) for q in A+B]); y=np.array([0]*len(A)+[1]*len(B)); who=np.array([q[0] for q in A+B]); vo=np.array([q[1] for q in A+B]); m=np.nanmedian(X,0); X=np.where(np.isfinite(X),X,m); s=np.percentile(X,84,0)-np.percentile(X,16,0)+1e-6; X=np.clip((X-m)/s*2,-4,4); X=np.hstack([X,np.abs(X)-1]); ok=[[],[]]
    for w in sorted(set(who[y==0])):
        for v in 'aeo':
            te=(vo==v)&((who==w)|(y==1)); tr=(vo!=v)&(who!=w)
            if (te&(y==0)).sum()<2 or (te&(y==1)).sum()<2 or len(set(y[tr]))<2: continue
            W=fit(X[tr],y[tr]); q=(X[te]@W[:-1]+W[-1]>0)==y[te]; [ok[l].append(q[y[te]==l].mean()) for l in(0,1)]
    W=fit(X,y)[:-1]; N_=[n for n in NAMES if n not in('strays','shakes')]; K=N_+['spread '+k for k in N_]; return 50*(np.mean(ok[0])+np.mean(ok[1])),[(K[j],round(W[j],1)) for j in np.argsort(-np.abs(W))[:6]]
if __name__=='__main__':
    do,what=sys.argv[1:3]; sex=os.environ.get('SEX','m'); C=[a for a in sys.argv[3:] if '=' in a]; kept=os.environ.get('KEPT')=='1'
    if do=='show':
        O=ours(what,sex,tuple(C),3); R=near_keys(theirs(what,sex),O); print(len(R),'theirs,',len(set(r[0] for r in R)),'people; loss %.3f'%loss(R,O))
        lo,hi=min(o[2][-1] for o in O),max(o[2][-1] for o in O); B=[(lo,lo+(hi-lo)/3),(lo+(hi-lo)/3,lo+2*(hi-lo)/3),(lo+2*(hi-lo)/3,hi+1)]
        print(' '*12,*('| keys %3d to %3d: theirs 15/50/85, ours     '%b for b in B))
        for j,n in enumerate(NAMES):
            print('%-11s'%n,*('|%6.1f%6.1f%6.1f :%6.1f%6.1f%6.1f '%(*np.nanpercentile([r[2][j] for r in R if a<=r[2][-1]<b] or [np.nan],(15,50,85)),*np.nanpercentile([o[2][j] for o in O if a<=o[2][-1]<b] or [np.nan],(15,50,85))) for a,b in B))
    if do=='settle':
        from multiprocessing import Pool
        steps=next((int(a) for a in sys.argv[3:] if a.isdigit()),30); src=open(H+'/../../../Source/DSP/Cries.h').read(); names=[a for a in sys.argv[3:] if a[0]=='k' and '=' not in a]; fixed=dict(a.split('=') for a in C)
        def value(n):
            if n in fixed: return float(fixed.pop(n))
            if n[-1].isdigit() and re.search(n[:-1]+r'\[4\]',src): return float(re.search(n[:-1]+r'\[4\] = \{([^}]*)\}',src)[1].split(',')[int(n[-1])].strip().rstrip('f'))
            return float(re.search(r'\b'+n+r' = (-?[\d.]+)f',src)[1])
        x=np.array([value(n) for n in names]); R=theirs(what,sex,False); g=np.random.default_rng(1); sc=np.maximum(np.abs(x),.02); sig=.12; z=np.zeros(len(x)); cov=np.ones(len(x))
        def job(v,s=0): return [f'{n}={max(0,q):.5g}' if n not in('kFirstUp','kSecondUp') else f'{n}={q:.5g}' for n,q in zip(names,v)]+[f'{a}={b}' for a,b in fixed.items()]
        def score(a): v,s=a; O=ours(what,sex,tuple(job(v)),2,seed=s); return loss(R,O)
        def both(a): v,s=a; O=ours(what,sex,tuple(job(v)),4,seed=20+s); return loss(R,O)+max(0,tell(near_keys(R,O),O)[0]-70)/20      # (what a program that listens blind says counts too)
        globals()['_both']=both; globals()['_score']=score
        with Pool(4) as p:
            best=(np.mean(p.map(_b,[(x,s) for s in range(4)])),z); print('from %.3f'%best[0],flush=True); lam=12
            for k in range(steps):
                Z=[z+sig*cov*g.standard_normal(len(z)) for _ in range(lam)]; S=p.map(_b,[(x+sc*q,k%5) for q in Z]); o=np.argsort(S)[:4]; new=np.mean([Z[i] for i in o],0); cov=.8*cov+.2*np.clip(np.std([Z[i] for i in o],0)/sig*1.6,.3,2); z=new; sig*=.95
                if k%6==5 or k==steps-1:
                    q=np.mean(p.map(_b,[(x+sc*z,s) for s in range(4)])); print(k,'%.3f'%q,flush=True)
                    if q<best[0]: best=(q,z.copy()); print('   ',' '.join(job(x+sc*z)),flush=True)
        print(' '.join(job(x+sc*best[1])))
    if do=='tell':
        O=ours(what,sex,tuple(C),8,seed=int(os.environ.get('VOICE','3'))); R=near_keys(theirs(what,sex,True if kept else None),O); W=[w for w in sorted(set(r[0] for r in R)) if sum(r[0]==w for r in R)>=12]; p,why=tell(R,O)
        y=[(w,tell([r for r in R if r[0]!=w],[r for r in R if r[0]==w])[0]) for w in W]; print('ours told from %d people: %.0f %%   one of them from the others: middle %.0f %% ('%(len(set(r[0] for r in R)),p,np.nanmedian([v for _,v in y]))+' '.join('%s %.0f'%q for q in y)+')'); print('  gives us away:',why)
