import struct,sys
def vlq(d,i):
    v=0
    while True:
        b=d[i]; i+=1; v=(v<<7)|(b&127)
        if b<128: return v,i
def read(path):
    d=open(path,'rb').read()
    assert d[:4]==b'MThd'
    fmt,ntr,div=struct.unpack('>HHH',d[8:14]); i=14
    tracks=[]; tempos=[]; sigs=[]
    for t in range(ntr):
        assert d[i:i+4]==b'MTrk'; n=struct.unpack('>I',d[i+4:i+8])[0]; j=i+8; end=j+n; i=end
        tick=0; run=0; on={}; notes=[]; name=''
        while j<end:
            dt,j=vlq(d,j); tick+=dt; b=d[j]
            if b==0xFF:
                ty=d[j+1]; ln,j2=vlq(d,j+2); data=d[j2:j2+ln]; j=j2+ln
                if ty==0x51: tempos.append((tick/div,60e6/int.from_bytes(data,'big')))
                elif ty==0x58: sigs.append((tick/div,data[0],2**data[1]))
                elif ty==0x03 and not name: name=data.decode('latin1')
            elif b in(0xF0,0xF7):
                ln,j2=vlq(d,j+1); j=j2+ln
            else:
                if b&0x80: run=b; j+=1
                st=run&0xF0; ch=run&15
                if st in(0xC0,0xD0): j+=1; continue
                a,v=d[j],d[j+1]; j+=2
                if st==0x90 and v>0:
                    on.setdefault((ch,a),[]).append((tick,v))
                elif st==0x80 or (st==0x90 and v==0):
                    if on.get((ch,a)):
                        t0,v0=on[(ch,a)].pop(0)
                        if tick>t0: notes.append((t0/div,(tick-t0)/div,a,v0,ch))
        notes.sort()
        tracks.append((name,notes))
    return tracks,tempos,sigs
if __name__=='__main__':
    for p in sys.argv[1:]:
        tr,te,si=read(p)
        print(p.split('/')[-1], 'tempo',[(round(a,1),round(b)) for a,b in te[:4]], 'sig',si[:3])
        for name,notes in tr:
            if notes:
                print('   %-22s n=%4d first %.2f last %.1f range %d..%d vel %s'%(name[:22],len(notes),notes[0][0],notes[-1][0],min(n[2] for n in notes),max(n[2] for n in notes),sorted(set(n[3] for n in notes))[:8]))
