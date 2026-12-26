"""Writes Tests/PerformanceScores.h: the bars of each piece, note for note, from the engraved files of the Mutopia Project."""
import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); ROOT=os.environ.get('SCORES','scores')+'/'
import midi,ly
L=ROOT+'ly/'; M=ROOT+'mid/'
DYN={'ppp':.25,'pp':.35,'p':.5,'mp':.64,'mf':.78,'f':.9,'ff':1.0,'fff':1.0,'fp':.5,'sfp':.5}
ACC={'sf','sfz','fz','rf','rfz'}
def part(mid,ti,lf,var,b0,b1,colour,bpm,default='mf',up=0,least=0,most=128,byMidi=False,legato=False,dynAt=(),slurAt=(),loose=False,scale=1.0,shift=0.0):
    tr,te,si=midi.read(mid); tr=[t for t in tr if t[1]]
    notes=tr[ti][1]
    if lf: fl=ly.flags(ly.body(lf,var)); res,ok,n=ly.align(fl,notes)
    else: res=[(nt,dict(slur=legato,dot=False,dyn=None,acc=False,g=False,port=False)) for nt in notes]
    sel=[(nt,f) for nt,f in res if b0-1e-6<=nt[0]<b1-1e-6]
    allin=[nt for nt in notes if b0-1e-6<=nt[0]<b1-1e-6]
    if loose:
        have=set(id(nt) for nt,_ in sel)
        sel+= [(nt,dict(slur=False,dot=False,dyn=None,acc=False,g=False,port=False)) for nt in allin if id(nt) not in have]
        sel.sort(key=lambda x:x[0])
    assert len(sel)==len(allin), ('not all notes of the bars agree with the engraving',mid,ti,len(sel),len(allin))
    over=0.05*bpm/60.0
    onsets=sorted(set(round(nt[0],4) for nt,_ in sel))
    vs=[nt[3] for nt in notes]; vlo,vhi=min(vs),max(vs)
    out=[]; dyn=default
    for k,(nt,f) in enumerate(res):          # the dynamic that stands when the bars begin
        if nt[0]>=b0-1e-6: break
        if f['dyn'] and f['dyn'] not in ACC: dyn=f['dyn']
    for nt,f in sel:
        at,ln,pitch,v=nt[0],nt[1],nt[2]+up,nt[3]
        if pitch<least or pitch>most: continue
        d=f['dyn']; acc=f['acc']
        for b,dd in dynAt:
            if abs(at-b)<1e-3: d=dd
        slur=(f['slur'] and not f['port']) or any(abs(at-b0-b)<1e-3 for b in slurAt)
        if d in ACC: acc=True
        elif d: dyn=d
        vel=DYN.get('f' if (d=='fp' or d=='sfp') else dyn,.78)
        if d in('fp','sfp'): dyn='p'
        if byMidi and vhi>vlo: vel=.38+(1.0-.38)*(v-vlo)/(vhi-vlo)
        if acc: vel=min(1.0,vel+.12)
        nxt=[o for o in onsets if o>at+1e-4]
        if f['dot']: ln=min(ln,max(0.5*ln,0.0))
        elif slur and nxt and nxt[0]-(at+ln)<0.26: ln=(nxt[0]-at)+over
        out.append((round((at-b0)*scale+shift,4),round(ln*scale,4),pitch,round(vel,2),colour))
    return out
def emit(name,notes,beats,src):
    notes=sorted(notes)
    s='/** %s */\ninline constexpr Note k%s[] = {\n'%(src,name)
    row=''
    for a,l,p,v,c in notes:
        cell='{%g,%g,%d,%gf,%d},'%(a,l,p,v,c)
        if len(row)+len(cell)>150: s+='    '+row+'\n'; row=''
        row+=cell+' '
    s+='    '+row+'\n};\ninline constexpr double k%sBeats = %g;\n\n'%(name,beats)
    return s
