"""Reads the notes of one LilyPond voice in order: pitch names, slurs, dots, dynamics, ties, grace notes."""
import re
PC={'c':0,'d':2,'e':4,'f':5,'g':7,'a':9,'b':11,'h':11}
def pc_en(name):
    n=PC[name[0]]; r=name[1:]
    if name in('as','es'): return (n-1)%12
    if name in('ases','eses'): return (n-2)%12
    if name=='b' and False: pass
    n+= r.count('is') - r.count('es')
    return n%12
NOTE_EN=re.compile(r"(?<![\\A-Za-z])([a-h](?:isis|eses|ises|is|es|s)?)(?![a-zA-Z])[!?]?([,']*)(\d+)?(\.*)")
DYN={'ppp','pp','p','mp','mf','f','ff','fff','fp','sf','sfz','fz','sfp','rf','rfz'}
def strip(t):
    t=re.sub(r'%\{.*?%\}','',t,flags=re.S)
    t=re.sub(r'%[^\n]*','',t)
    t=re.sub(r'\\(set|override|tweak)\s+[\w.]+(\s+#\S+)?\s*=\s*("[^"]*"|\S+)','',t)
    t=re.sub(r'"[^"]*"','',t)
    t=re.sub(r'\\(key)\s+\S+\s+\\\w+','',t)
    t=re.sub(r'\\(relative|clef|partial|transpose|tuplet|times|time|bar|tempo|mark|include|context|new|set|override|once|revert|tweak|ottava|repeat\s+\w+|voltaTwo|voltaOne)\b(\s+[A-Za-z]+\.\w+(\s*=\s*\S+)?|\s+#\S+|\s+[a-h](?:is|es)*[,\']*(?=\s)|\s+\d+/\d+|\s+\d+\.*(\s*=\s*\d+)?|\s+\w+\s*=\s*\S+|\s+[A-Za-z]+(?=\s))?','',t)
    t=re.sub(r'#\'?\(?[^\s]*','',t)
    t=re.sub(r'\\language','',t)
    t=re.sub(r'R\d+\.*(\*\d+)*','r',t)
    return t
IT={'do':0,'re':2,'mi':4,'fa':5,'sol':7,'la':9,'si':11}
NOTE_IT=re.compile(r"(?<![\\A-Za-z])((?:do|re|mi|fa|sol|la|si)(?:dd|bb|d|b)?)(?![a-zA-Z])[!?]?([,']*)(\d+)?(\.*)")
def pc_it(name):
    for k in ('sol','do','re','mi','fa','la','si'):
        if name.startswith(k):
            r=name[len(k):]; return (IT[k]+r.count('d')-r.count('b'))%12
def events(text):
    global NOTE,pc
    if 'italiano' in text: NOTE,pc=NOTE_IT,pc_it
    else: NOTE,pc=NOTE_EN,pc_en
    """-> list of dict(pcs=[...], slur0, slur1, dot, tie, dyn, grace, rest)"""
    t=strip(text); ev=[]; i=0; n=len(t); grace=0; depth=0; gdepth=None; pend=None; chord=None
    def last():
        for e in reversed(ev):
            return e
        return None
    while i<n:
        c=t[i]
        if c.isspace(): i+=1; continue
        if t.startswith('<<',i) or t.startswith('>>',i): i+=2; continue
        if c=='\\':
            m=re.match(r'\\([a-zA-Z]+|[<>!()\\])',t[i:])
            if not m: i+=1; continue
            w=m.group(1); i+=m.end()
            if w in('grace','acciaccatura','appoggiatura','slashedGrace'): grace=1
            elif w in DYN:
                e=last()
                if e is not None and not e['rest'] and chord is None: e['dyn']=w
                else: pend=w
            elif w=='(' :
                e=last();  e and e.__setitem__('ps0',True)
            elif w==')':
                e=last();  e and e.__setitem__('ps1',True)
            elif w in('staccato','staccatissimo'):
                e=last(); e and e.__setitem__('dot',True)
            continue
        if c=='{':
            depth+=1
            if grace==1: grace=2; gdepth=depth
            i+=1; continue
        if c=='}':
            if gdepth==depth: grace=0; gdepth=None
            depth-=1; i+=1; continue
        if c=='<':
            j=t.index('>',i); inner=t[i+1:j]
            pcs=[pc(m.group(1)) for m in NOTE.finditer(inner)]
            m=re.match(r'(\d+)?(\.*)',t[j+1:]); i=j+1+m.end()
            ev.append(dict(pcs=pcs,rest=False,g=grace>0)); 
            if pend: ev[-1]['dyn']=pend; pend=None
            if grace==1: grace=0
            continue
        m=NOTE.match(t,i)
        if m and m.start()==i:
            ev.append(dict(pcs=[pc(m.group(1))],rest=False,g=grace>0)); i=m.end()
            if pend: ev[-1]['dyn']=pend; pend=None
            if grace==1: grace=0
            continue
        m=re.match(r'[rs](\d+)?(\.*)(\*\d+(/\d+)?)*(?![a-zA-Z])',t[i:])
        if m:
            ev.append(dict(pcs=[],rest=True,g=False)); i+=m.end(); continue
        e=last()
        if c=='(' and e: e['s0']=True
        elif c==')' and e: e['s1']=True
        elif c=='~' and e: e['tie']=True
        elif c=='-' and i+1<n and t[i+1] in '.!|' and e: e['dot']=True; i+=1
        elif c=='-' and i+1<n and t[i+1] in '>^' and e: e['acc']=True; i+=1
        elif c=='-' and i+1<n and t[i+1]=='-' and e: e['ten']=True; i+=1
        i+=1
    return ev
def flags(text):
    """One entry per sounding onset (ties merged, rests dropped): pcs, slur (goes on to the next under a slur), dot, dyn, acc, grace."""
    out=[]; ins=False; inp=False; tied=None; dyn=None
    for e in events(text):
        if e['rest']: tied=None; continue
        if e.get('dyn'): dyn=e['dyn']
        if e.get('s0'): ins=True
        if e.get('ps0'): inp=True
        if e.get('s1'): ins=False
        if e.get('ps1'): inp=False
        if tied is not None and set(e['pcs'])&set(tied['pcs']):
            tied['slur']=ins or inp
            if not e.get('tie'): tied=None
            continue
        f=dict(pcs=e['pcs'],slur=(ins or inp),dot=bool(e.get('dot')),dyn=dyn,acc=bool(e.get('acc')),g=e['g'],port=inp and not ins)
        out.append(f); tied=f if e.get('tie') else None
    return out
def align(fl,notes):
    """notes: midi (at,len,pitch,vel,ch) sorted. -> list of (note, flag), and how many onsets agreed."""
    groups=[]; 
    for nt in notes:
        if groups and abs(groups[-1][0][0]-nt[0])<1e-3: groups[-1].append(nt)
        else: groups.append([nt])
    res=[]; ok=0
    for g,f in zip(groups,fl):
        if set(n[2]%12 for n in g)!=set(f['pcs']): break
        ok+=1
        for nt in g: res.append((nt,f))
    return res,ok,len(groups)
def body(path,var):
    t=open(path,errors='ignore').read()
    if var is None: return t
    m=re.search(r'(?m)^\s*'+re.escape(var)+r'\s*=',t)
    i=t.index('{',m.end()); d=0
    for j in range(i,len(t)):
        if t[j]=='{': d+=1
        elif t[j]=='}':
            d-=1
            if d==0: return t[i+1:j]
