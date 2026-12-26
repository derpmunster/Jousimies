# The yardstick of the blind test (tell.py): how often does the same kind of test tell one recorded player from another? It
# learns on all movements but one and judges that one. Beside it each player against the plugin's own rendering of the part.
# Usage: python3 -I pairs.py <match program> <bank> <folder of the movements> [parameter=value,...]     (WHY=1: every figure)
import sys,os,warnings; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__))); warnings.simplefilter('ignore')
from matching import *; from fingerprint import notes, strokes; from tell import fit; from multiprocessing import Pool
PROGRAM, BANK, R = sys.argv[1], sys.argv[2], sys.argv[3] + '/'; N=dict(a.split('=') for a in (sys.argv[4] if len(sys.argv) > 4 else 'acStage=0').split(',')); N={k:float(v) for k,v in N.items()}
def one(a):
    p,i,m,s=a; d=R+m+'/'; P=Part(PROGRAM, BANK,'All-Round Solo Violin',d+p+'.json',d+p+'.npz',d+'front_%s.wav'%p,s)
    for k,n in enumerate(P.notes): n['touched']=k>0 and n['on']-P.notes[k-1]['off']<.05
    x=P.matched(dict(N,acInstrument=i,acStage=0)).astype(float); f0,cl,db=track(x,RATE,60,2400); o={}
    for k,f in (('held',notes),('joins',lambda *a:strokes(*a,joins=True))): o['r'+k]=f(P.rec,P.notes,P.f0,P.cl); o['p'+k]=f(x,P.notes,f0,cl)
    return p,m,o
def neutral(q):
    out=[[dict(r) for r in p] for p in q]
    for k in ('high against low (dB)','middle against low (dB)'):
        v=[r[k] for p in out for r in p if np.isfinite(r.get(k,np.nan))]
        for p in out:
            for r in p:
                if k in r: r[k]-=np.median(v)
    return out
def test(A,B):  # lists by piece
    keys=list(dict.fromkeys(k for q in A+B for r in q for k in r)); X=[];y=[];w=[]
    for lab,Q in ((0,A),(1,B)):
        for i,q in enumerate(Q):
            for r in q: X.append([r.get(k,np.nan) for k in keys]); y.append(lab); w.append(i)
    X,y,w=np.array(X,float),np.array(y),np.array(w); m=np.nanmedian(X,0); X=np.where(np.isfinite(X),X,m); s=np.percentile(X,84,0)-np.percentile(X,16,0)+1e-6; X=np.clip((X-m)/s*2,-4,4); X=np.hstack([X,np.abs(X)-1]); c=np.zeros((2,2))
    for i in set(w):
        t=w!=i; W=fit(X[t],y[t]); q=(X[~t]@W[:-1]+W[-1]>0)==y[~t]
        for l in (0,1): c[l]+=[q[y[~t]==l].sum(),(y[~t]==l).sum()]
    return 50*(c[0,0]/c[0,1]+c[1,0]/c[1,1])
if __name__=='__main__':
    with Pool(4) as pool: g=pool.map(one,[(p,i,m,s) for p,i in (('Violin1',1),('Violin2',1),('Viola',2),('Cello',3)) for m,s in (('.',73),('mov1',94),('trio',36),('mov4',50))])
    G={}
    for p,m,o in g:
        for k,v in o.items(): G.setdefault((p,k),[]).append(v)
    P=('Violin1','Violin2','Viola','Cello')
    for k in ('held','joins'):
        print(k); 
        for i,a in enumerate(P):
            print('  %-8s against'%a, ' '.join('%s %.0f %%'%(b,test(G[a,'r'+k],G[b,'r'+k])) for b in P[i+1:]), '| its plugin %.0f %%'%test(G[a,'r'+k],G[a,'p'+k]))
    n=lambda p,k:neutral(G[p,k])
    print('joins without color: real pairs', ' '.join('%s-%s %.0f'%(a,b,test(n(a,'rjoins'),n(b,'rjoins'))) for i,a in enumerate(P) for b in P[i+1:]), '| ours', ' '.join('%s %.0f'%(a,test(n(a,'rjoins'),n(a,'pjoins'))) for a in P))
    if os.environ.get('WHY'):
        for a in P:
            A=[r for q in G[a,'rjoins'] for r in q]; B=[r for q in G[a,'pjoins'] for r in q]; keys=list(dict.fromkeys(k for r in A+B for k in r)); X=np.array([[r.get(k,np.nan) for k in keys] for r in A+B],float); y=np.array([0]*len(A)+[1]*len(B)); m=np.nanmedian(X,0); X=np.where(np.isfinite(X),X,m); s=np.percentile(X,84,0)-np.percentile(X,16,0)+1e-6; Z=np.clip((X-m)/s*2,-4,4); Z=np.hstack([Z,np.abs(Z)-1]); W=fit(Z,y); K=keys+['spread '+k for k in keys]
            print(a,', '.join('%s %+.1f'%(K[j],W[j]) for j in np.argsort(-np.abs(W[:-1]))[:6]))
            for k in keys: u=np.percentile([r[k] for r in A if k in r and np.isfinite(r[k])],[15,50,85]); v=np.percentile([r[k] for r in B if k in r and np.isfinite(r[k])],[15,50,85]); print('    %-34s player %6.1f %6.1f %6.1f | plugin %6.1f %6.1f %6.1f'%(k,*u,*v))
