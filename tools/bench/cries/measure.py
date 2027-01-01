# Recorded singers and shouters in figures: python3 -I measure.py belt metal shout game   writes fig_<group>.pkl beside the recordings (REF)
import numpy as np, glob, os, re, subprocess, pickle, sys, warnings
from multiprocessing import Pool
warnings.simplefilter("ignore"); R=32000; REF=os.environ.get("REF","/home/user/ref/")
def load(f):
    b=subprocess.run(['ffmpeg','-loglevel','error','-i',f,'-ac','1','-ar',str(R),'-f','f32le','-'],capture_output=True).stdout; return np.frombuffer(b,np.float32).astype(float)
TH=np.array([80*2**(k/3) for k in range(23)])                     # thirds, 80 Hz .. 12.7 kHz
def f0s(x,lo,hi,win=.05,hop=.01):
    W=int(win*R)//2*2; H=int(hop*R); y=np.pad(x,(W//2,W)); n=len(x)//H; idx=np.arange(n)[:,None]*H+np.arange(W); w=np.hanning(W); s=y[idx]; s=(s-s.mean(1,keepdims=True))*w
    S=np.abs(np.fft.rfft(s,2*W,axis=1))**2; f=np.fft.rfftfreq(2*W,1/R); S=S*(f<4500); ac=np.fft.irfft(S,axis=1)[:,:W]; e=np.correlate(w,w,'full')[W-1:]; ac=ac/(ac[:,:1]+1e-12)/(e/e[0]+1e-3)
    a,b=int(R/hi),min(int(R/lo)+1,int(.8*W)); g=ac[:,a:b]; m=g.max(1,keepdims=True); p=np.zeros_like(g,bool); p[:,1:-1]=(g[:,1:-1]>=g[:,:-2])&(g[:,1:-1]>=g[:,2:])&(g[:,1:-1]>.88*m); j=np.where(p.any(1),p.argmax(1),g.argmax(1)); i=np.arange(n); t=j+a
    l,c,r=ac[i,t-1],ac[i,t],ac[i,np.minimum(t+1,W-1)]; d=l-2*c+r; t=t+np.where(abs(d)>1e-9,.5*(l-r)/np.where(abs(d)>1e-9,d,1),0); return R/t,np.clip(c,0,1),10*np.log10((s**2).mean(1)+1e-12)
def seg(x,a,b,F,C,T):
    """figures of the stretch a..b (s) with pitch F over times T"""
    s=x[int(a*R):int(b*R)]; r={}; ok=(T>=a)&(T<=b)&(C>.35); hz=float(np.median(F[ok])) if ok.sum()>3 else float(np.median(F[(T>=a)&(T<=b)])); r['hz']=hz; r['len']=b-a; r['clear']=float(np.median(C[(T>=a)&(T<=b)]))
    c=1200*np.log2(F[ok]/hz) if ok.sum()>5 else np.zeros(6); c=np.clip(c,-250,250); r['strays']=float(c.std()); r['shakes']=float(np.abs(np.diff(c)).mean())
    # colour in thirds
    W=2048; S=np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(s,W)[::W//4]*np.hanning(W),axis=1))**2; f=np.fft.rfftfreq(W,1/R); P=S.mean(0); r['th']=np.array([10*np.log10(P[(f>=k*2**(-1/6))&(f<k*2**(1/6))].sum()/P[f>60].sum()+1e-7) for k in TH])
    # overtones and what lies between: pitch-straightened, 90 ms windows
    W=int(.09*R); N=16384; w=np.blackman(W); H=[];Z=[];B2=[];B3=[]; df=R/N; top=min(40,int(9000/hz))
    for t0 in np.arange(a,b-.09,.03):
        i=int(t0*R); sp=np.abs(np.fft.rfft(x[i:i+W]*w,N))**2; k=(T>=t0)&(T<=t0+.09)&(C>.35); q=float(np.median(F[k])) if k.any() else hz
        if abs(np.log2(q/hz))>.35: q=hz
        g=lambda m,wd: sp[max(0,int((m*q-wd)/df)):int((m*q+wd)/df)+1]
        wd=min(.13*q,20); H.append([g(m,wd).max() for m in range(1,top+1)]); B2.append([g(m+.5,wd).max() for m in range(0,top)]); B3.append([max(g(m+1/3,wd).max(),g(m+2/3,wd).max()) for m in range(0,top)]); Z.append([np.median(sp[int((m+.2)*q/df):int((m+.8)*q/df)+1]) for m in range(0,top)])
    if H:
        H,Z,B2,B3=(np.array(v) for v in(H,Z,B2,B3)); hm=np.arange(1,top+1)*hz; r['H']=10*np.log10(H.mean(0)/H.mean(0).max()+1e-9)
        for nm,lo,hi in(('low',80,1000),('mid',1000,2500),('high',2500,5000),('top',5000,9000)):
            u=(hm>=lo)&(hm<hi)
            if not u.any(): continue
            h=H[:,u].sum(1)+1e-12; r['noise '+nm]=float(np.median(10*np.log10(Z[:,u].sum(1)/h+1e-7))); r['half '+nm]=float(np.median(10*np.log10(B2[:,u].sum(1)/h+1e-7))); r['third '+nm]=float(np.median(10*np.log10(B3[:,u].sum(1)/h+1e-7)))
    # how the loudness of 1 to 5 kHz trembles: 20 to 160 Hz, against its mean
    F_=np.fft.rfft(s); fr=np.fft.rfftfreq(len(s),1/R); y=np.fft.irfft(F_*((fr>1000)&(fr<5000)),len(s)); X=np.fft.fft(y); h=np.zeros(len(y)); h[0]=1; h[1:len(y)//2]=2; e=np.abs(np.fft.ifft(X*h)); e=e-e.mean()*0; E=np.abs(np.fft.rfft((e-e.mean())*np.hanning(len(e))))**2; fe=np.fft.rfftfreq(len(e),1/R)
    u=(fe>20)&(fe<min(.8*hz,160)); r['tremble']=float(np.sqrt(2*E[u].sum()/(np.hanning(len(e))**2).sum()/len(e)*2)/e.mean()) if u.any() else 0.; r['tremble hz']=float(fe[u][np.argmax(E[u])]) if u.any() else 0.
    return r
def one(a):
    f,lo,hi,who,kind=a; x=load(f)
    if len(x)<.25*R or np.abs(x).max()<1e-3: return []
    x=x/np.abs(x).max(); F,C,L=f0s(x,lo,hi); T=np.arange(len(F))*.01; need=.5 if kind in('BlackShriek','DeathGrowl','HardcoreScream','GrindInhale','game') else .6; loud=L>L.max()-22; good=loud&(C>(.3 if need==.5 else .6))
    out=[]; i=0; n=len(F)
    while i<n:                                                                    # stretches that stay near one pitch
        if not good[i]: i+=1; continue
        j=i+1; m=F[i]
        while j<n and loud[j] and (abs(np.log2(F[j]/m))<.12 or (j+2<n and abs(np.log2(F[j+2]/m))<.12)): m=.85*m+.15*(F[j] if abs(np.log2(F[j]/m))<.12 else m); j+=1
        if (j-i)*.01>=.22:
            q=.04 if (j-i)*.01<.5 else .08; r=seg(x,i*.01+q/2,j*.01-q/2,F,C,T); r.update(file=os.path.basename(f),who=who,kind=kind,at=i*.01,first=not loud[max(0,i-12):i].any() if i>12 else True); pk=np.median(L[i:j])
            k=i
            while k>0 and L[k]>pk-20: k-=1
            r['rises']=float((np.argmax(L[k:j]>pk-3))*.01); e=j-1
            while e<n-1 and L[e]>pk-20: e+=1
            r['falls']=float((e-j)*.01); r['from']=float(1200*np.log2(np.median(F[i:i+3])/r['hz'])); r['to']=float(1200*np.log2(np.median(F[max(i,j-3):j])/r['hz'])); out.append(r)
        i=j
    w=L>L.max()-25; W=2048; sp=np.abs(np.fft.rfft(np.lib.stride_tricks.sliding_window_view(np.pad(x,(0,W)),W)[::320]*np.hanning(W),axis=1))**2; f_=np.fft.rfftfreq(W,1/R); k=min(len(w),len(sp)); P=sp[:k][w[:k]].mean(0)
    whole=dict(whole=True,file=os.path.basename(f),who=who,kind=kind,len=float(w.sum()*.01),clear=float(np.median(C[w])),hz=float(np.median(F[w])),hz90=float(np.percentile(F[w],90)),th=np.array([10*np.log10(P[(f_>=q*2**(-1/6))&(f_<q*2**(1/6))].sum()/P[f_>60].sum()+1e-7) for q in TH])); return [whole]+out
def files(g):
    J=[]
    if g=='belt':
        for d in('w','w2'):
            for f in glob.glob(REF+'vocalset/'+d+'/*.wav'):
                m=re.match(r'([mf])(\d+)_',os.path.basename(f)); k=next((q for q in('belt','forte','straight','messa') if q in f),None)
                if m and k: J.append((f,70 if m[1]=='m' else 130,700 if m[1]=='m' else 1100,m[1]+m[2],k))
    if g=='metal':
        import csv; sex={r['singer_id']:r['gender'] for r in csv.DictReader(open(REF+'emvd/metadata_singers.csv'))}
        for r in csv.DictReader(open(REF+'emvd/metadata_files.csv')):
            f=REF+'emvd/x/audio/'+r['file_name']
            if os.path.exists(f) and r['name'] in('ClearVoice','BlackShriek','DeathGrowl','HardcoreScream','GrindInhale'): J.append((f,40 if r['name']!='ClearVoice' else 70,1200,sex[r['singer_id']].lower()+r['singer_id'],r['name']+'_'+r['range']+'_'+r['vowel']))
    if g=='shout':
        for f in glob.glob(REF+'avid/w/*veryloud.wav'): J.append((f,70,900,re.match(r'sp(\d+)',os.path.basename(f))[0],'veryloud'))
    if g=='game':
        for f in glob.glob(REF+'games/**/*',recursive=True):
            if f.lower().endswith(('.wav','.ogg','.mp3','.flac')) and '__MACOSX' not in f: J.append((f,60,1500,os.path.relpath(f,REF+'games').split('/')[1 if '/more/' in f else 0],'game'))
    return J
def names(a):
    try: return one(a)
    except Exception as e: return [dict(bad=str(e),file=a[0],kind=a[4],who=a[3])]
if __name__=='__main__':
    for g in sys.argv[1:]:
        J=files(g)
        with Pool(4) as p: r=[q for v in p.imap_unordered(names,J,4) for q in v]
        pickle.dump(r,open(REF+f'fig_{g}.pkl','wb')); print(g,len(J),'files',len([q for q in r if 'H' in q]),'stretches',len([q for q in r if 'bad' in q]),'bad',[q['bad'] for q in r if 'bad' in q][:2])
