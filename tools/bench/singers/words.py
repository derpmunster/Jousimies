# Sung words against sixteen recorded singers: Locus iste (Choral Singing Dataset 1286570, CC BY 4.0), syllable by syllable.
# Every syllable has a key of its own, as in the motet. Printed for everything that stands between two vowels: eight bands around the moment the vowel
# comes, the median of the singers and ours less that (* = further away than they are from each other).
#   python3 tools/bench/singers/words.py --patch <copy of the repository>       our word list has none of these words: the first seventeen are replaced there
#   g++ -std=c++20 -O2 -I<copy> '-Dstatic_assert(...)=' tools/bench/scores/players/match.cpp -o build/words -lpthread
#   PROGRAM=build/words python3 tools/bench/singers/words.py [parameter=value,...]      CHOIR=<the recordings>  CACHE=<a folder>
import os, re, sys, glob, struct, subprocess, pickle, numpy as np, soundfile
from multiprocessing import Pool
R=48000; H=.005; ROOT=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','..'); C=os.environ.get('CHOIR','/home/user/ref/csd')+'/'; CACHE=os.environ.get('CACHE','/home/user/work/cache'); PROG=os.environ.get('PROGRAM',ROOT+'/build/words')
PART=dict(soprano=('Soprano',7),alto=('ContraAlt',5),tenor=('tenor',3),bajo=('Bajos',1))
P=[([1,2,3,4,5,6],'lo kus is te a de o fak tus est',[5.94,9.03,10.04,11.89,14.46,15.39,16.38,17.39,18.77,19.23]),
   ([1,2,3,4,5,6],'lo kus is te a de o fak tus est',[21.24,24.23,25.04,26.86,29.47,30.46,31.36,32.26,33.64,34.09]),
   ([3,4,4,5,6],'a de o de o fak tus est',[36.84,37.74,38.59,40.32,42.11,43.12,46.11,46.96]),
   ([7,8,9,10],'in e sti ma bi le sa kra',[51.54,52.33,53.26,54.18,55.59,56.04,56.99,57.84]),
   ([7,8,9,10],'in e sti ma bi le sa kra',[65.71,66.56,67.39,68.21,69.62,70.04,70.91,71.69]),
   ([12,13,14,15,6],'i re pre en si bi lis est',[82.41,83.35,84.21,85.18,86.13,86.78,86.98,87.86]),
   ([12,13,14,15,6],'i re pre en si bi lis est',[89.61,90.63,91.44,92.40,93.36,94.04,94.26,95.13])]
EDGE=[100,300,600,1000,1600,2500,3800,6000,10000]; NAMES=['.1-.3','.3-.6','.6-1','1-1.6','1.6-2.5','2.5-3.8','3.8-6','6-10k']; V='aeiou'
W=int(.02*R); han=np.hanning(W); fr=np.fft.rfftfreq(1024*2,1/R)
def mid(p):
    b=open(p,'rb').read(); div=struct.unpack('>H',b[12:14])[0]; i=14; tempo=[(0,500000)]; ev=[]
    while i<len(b):
        L=struct.unpack('>I',b[i+4:i+8])[0]; j=i+8; e=j+L; i=e; t=0; st=0
        while j<e:
            d=0
            while 1:
                c=b[j]; j+=1; d=d*128+(c&127)
                if c<128: break
            t+=d; c=b[j]
            if c&128: st=c; j+=1
            if st==255:
                ty=b[j]; n=b[j+1]; 
                if ty==81: tempo.append((t,int.from_bytes(b[j+2:j+5],'big')))
                j+=2+n; continue
            if st in(240,247): n=b[j]; j+=1+n; continue
            h=st>>4
            if h in(12,13): j+=1; continue
            k,v=b[j],b[j+1]; j+=2
            if h in(8,9): ev.append((t,k,v if h==9 else 0))
    tempo.sort()
    def sec(t):
        s=0
        for (a,u),(c,_) in zip(tempo,tempo[1:]+[(1e18,0)]):
            s+=max(0,min(t,c)-a)*u/1e6/div
        return s
    on={}; N=[]
    for t,k,v in sorted(ev,key=lambda x:(x[0],x[2])):
        if v: on[k]=t
        elif k in on: a=on.pop(k); N.append((sec(a),sec(t)-sec(a),k))
    return sorted(N),len(tempo)
def bands(x):
    n=int(len(x)/R/H); y=np.pad(x,(W//2,W)); S=np.abs(np.fft.rfft(y[np.arange(n)[:,None]*int(H*R)+np.arange(W)]*han,2048,axis=1))**2
    return np.array([S[:,(fr>=a)&(fr<b)].sum(1) for a,b in zip(EDGE,EDGE[1:])]).T/(han**2).sum()
def joins(ph):
    """(what stands between, the vowel before, the vowel after) for every syllable but the first."""
    y=P[ph][1].split(); out=[]
    for i,s in enumerate(y):
        v=next(k for k,c in enumerate(s) if c in V); tail=''
        if i: p=y[i-1]; u=next(k for k,c in enumerate(p) if c in V); tail=p[u+1:]; out.append((tail+s[:v],p[u],s[v]))
        else: out.append(('#'+s[:v],'',s[v]))
    return out
def cut(E,N,ph):
    """One row for every syllable: 8 bands, 5 ms steps, .30 s before to .20 after the vowel comes, in dB under that vowel (the whole of it)."""
    rows=[]; J=joins(ph)
    for i,(on,off) in enumerate(N):
        a=int(on/H); L=10*np.log10(E[:,1:6].sum(1)+1e-9); m=slice(a+int(.12/H),max(a+int(.20/H),int((off-.12)/H))); v=E[m].mean(0); top=10*np.log10(E[m][:,1:6].sum(1).mean()+1e-9)
        # the vowel comes: the last time before .12 s in that the middle is 6 dB under it (or the beat, where nothing goes down)
        z=L[a-int(.30/H):a+int(.16/H)]-top; u=np.nonzero(z<-6)[0]; c=a-int(.30/H)+(u[-1]+1 if len(u) else int(.30/H))
        if c<int(.32/H) or c+int(.22/H)>len(E): continue
        rows.append(dict(what=J[i][0],pre=J[i][1],vowel=J[i][2],long=off-on,B=10*np.log10(E[c-int(.30/H):c+int(.20/H)]+1e-9)-10*np.log10(v.sum()+1e-9),v=10*np.log10(v+1e-9)-10*np.log10(v.sum()+1e-9),at=(c*H-on)))
    return rows
def notes(part,ph):
    M=[n[:3] for n in mid(C+'locus_%s_midi.mid'%part)[0]]; out=[]
    for t in P[ph][2]:
        n=[m for m in M if abs(m[0]-t)<.12]
        if not n: return None
        out.append((n[0][0],n[0][0]+n[0][1],n[0][2]))
    if len([m for m in M if P[ph][2][0]-.1<m[0]<P[ph][2][-1]+.1])!=len(out): return None
    return out
def rec(a):
    part,f=a; y,sr=soundfile.read(f,always_2d=True); y=y.mean(1); n=int(len(y)*R/sr); Y=np.fft.rfft(y); y=np.fft.irfft(np.r_[Y,np.zeros(max(0,n//2+1-len(Y)))][:n//2+1],n)*n/len(y); q=[]
    for ph in range(len(P)):
        N=notes(part,ph)
        if N: E=bands(y[int((N[0][0]-1)*R):int((N[-1][1]+1)*R)]); q+=[dict(r,part=part,who=os.path.basename(f)) for r in cut(E,[(b-N[0][0]+1,c-N[0][0]+1) for b,c,k in N],ph)]
    return q
SET=dict(voiceSingers=1,voiceSection=0,voiceStage=0,voiceBreath=.2,voiceHuman=.5,voiceMouth=.55,voiceEffort=.5,voiceChantLength=1,voiceChantKeys=1,velSens=0,choirVibrato=3,fxRvOn=0,fxDlOn=0,fxEOn=0,fxCompOn=0,voiceRegister=0,voiceWordsBy=0,voiceAlive=1,voiceVibBuild=.7)
def our(a):
    part,ph,who,kv=a; N=notes(part,ph)
    if not N: return []
    f='/tmp/wd_%s_%d_%d_%d'%(part,ph,who,os.getpid()); t0=N[0][0]-(12 if who else 1)      # (a note long before gives another singer; the words begin anew after nine beats)
    with open(f+'.txt','w') as h:
        for k in range(who): h.write('n 0 0.05 %d 0.0005\n'%(40+k))
        for i,(b,c,k) in enumerate(N): h.write('n %.4f %.4f %d 0.75\n'%(b-t0,(N[i+1][0] if i+1<len(N) and N[i+1][0]-c<.4 else c)-b,k))
        h.write('e %.3f\n'%(N[-1][1]-t0+1.2))
    words=P[ph][0]; v={**SET,'voiceType':PART[part][1],'voiceChant':words[0],**{'voiceChant%d'%(i+1):(words[i] if i<len(words) else 0) for i in range(1,16)},**kv}
    subprocess.run([PROG,ROOT+'/Presets/Factory.jbank','Dona Solo',f+'.txt',f+'.f32']+['%s=%g'%x for x in v.items()],check=True,stdout=subprocess.DEVNULL)
    x=np.fromfile(f+'.f32',np.float32).astype(float); os.remove(f+'.txt'); os.remove(f+'.f32')
    return [dict(r,part=part,who='ours %d'%who) for r in cut(bands(x),[(b-t0,c-t0) for b,c,k in N],ph)]
def all_rec():
    f=CACHE+'/words_rec.pkl'
    if os.path.exists(f) and os.path.getmtime(f)>os.path.getmtime(__file__): return pickle.load(open(f,'rb'))
    with Pool(4) as p: q=sum(p.map(rec,[(k,g) for k,(n,_) in PART.items() for g in sorted(glob.glob(C+'locus_%s*.wav'%n))],chunksize=1),[])
    pickle.dump(q,open(f,'wb')); return q
def all_ours(kv,many=3):
    with Pool(4) as p: return sum(p.map(our,[(k,ph,w,kv) for w in range(many) for k in PART for ph in range(len(P))],chunksize=1),[])
def patch(where):
    p=where+'/Source/DSP/Chants.h'; s=open(p).read(); a='inline constexpr Chant kChants[] = {'; i=s.index(a)+len(a); j=s.index('// Elvish: a language of our own',i)
    E=re.findall(r'\{ "[^}]*\}',s[i:j]); assert len(E)==48
    for k,w in enumerate('lo-kus is-te a de-o fak-tus est in-e sti-ma bi-le sa-kra men-tum i-re pre-en si-bi lis no-bis pa-Cem'.split()): E[k]='{ "%s", "%s", %d, "x" }'%(w.replace('-','x'),w,w.index('-') if '-' in w else 0)
    open(p,'w').write(s[:i]+'\n    '+', '.join(E)+',\n    '+s[j:])
if __name__=='__main__':
    if sys.argv[1:2]==['--patch']: patch(sys.argv[2]); sys.exit()
    kv=dict((a.split('=')[0],float(a.split('=')[1])) for a in (sys.argv[1] if len(sys.argv)>1 else '').split(',') if a)
    A=all_rec(); B=all_ours(kv); pickle.dump(B,open(CACHE+'/words_ours.pkl','wb')); print(len(A),len(B))
    for w in sorted({r['what'] for r in A}):
        a=np.array([r['B'] for r in A if r['what']==w]); b=np.array([r['B'] for r in B if r['what']==w])
        if len(b)<2: continue
        print('\n%-5s rec %d ours %d   comes %+.0f ms (ours %+.0f)'%(w,len(a),len(b),1000*np.median([r['at'] for r in A if r['what']==w]),1000*np.median([r['at'] for r in B if r['what']==w])))
        for k,(u,v) in enumerate(((-.16,-.12),(-.12,-.08),(-.08,-.05),(-.05,-.025),(-.025,-.005),(0,.02),(.02,.05),(.05,.10))):
            s=slice(int(round((u+.30)/H)),int(round((v+.30)/H))); x=a[:,s].mean(1); y=b[:,s].mean(1); m=np.median(x,0); d=np.median(y,0)-m; sd=(np.percentile(x,84,0)-np.percentile(x,16,0))/2
            print('  %4d..%4d ms '%(u*1000,v*1000),' '.join('%4.0f'%q for q in m),' | ',' '.join(('%+4.0f'%q)+('*' if abs(q)>1.5*max(z,2) else ' ') for q,z in zip(d,sd)))
