"""Writes Tests/PerformanceScores.h. SCORES=<folder> python3 tools/bench/scores/gen.py, where the folder holds the MIDI files (mid/) and
LilyPond sources (ly/) of the pieces as the Mutopia Project (www.mutopiaproject.org) gives them; they are not kept in this repository."""
import sys; import os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); ROOT=os.environ.get('SCORES','scores')+'/'
from conv import *
A=ROOT
out=[]
def piece(name,src,beats,parts): 
    notes=[n for p in parts for n in p]
    out.append(emit(name,notes,beats,src)); print(name,len(notes),'notes',beats,'beats')
MUT='engraved for the Mutopia Project'
# Haydn, quartet op. 76 no. 3, second movement: the theme, bars 1 to 8
h=M+'op76-n3-mids/score-1.mid'; hl=L+'op76-n3/op76-n3-lys/3/ii-%s.ily'
piece('Emperor','Haydn, string quartet op. 76 no. 3 ("Emperor"), second movement, the theme: bars 1 to 8, all four parts ('+MUT+').',32,
  [part(h,i,hl%f,v,0,32,i,72,default='p') for i,(f,v) in enumerate([('violin1','violinISecondMov'),('violin2','violinIISecondMov'),('viola','violaSecondMov'),('violoncello','celloSecondMov')])])
# Vivaldi, Winter, first movement, bars 1 to 7
w=M+'winter-mids/winter-score.mid'; wl=L+'winter/winter-lys/winter1%s.ly'
piece('Winter','Vivaldi, "Winter" (op. 8 no. 4), first movement: bars 1 to 7, the four parts of the orchestra as they come in ('+MUT+').',28,
  [part(w,ti,wl%f,v,0,28,c,56,default='mp') for ti,f,v,c in [(1,'a','ViolinoPrimoWinterOne',0),(2,'b','ViolinoSecondoWinterOne',3),(3,'c','AltoViolaWinterOne',4),(4,'d','VioloncelloWinterOne',5)]])
# Vivaldi, Spring, first movement, bars 1 to 13
sp=M+'spring-mids/spring-score.mid'; sl=L+'spring/spring-lys/spring1%s.ly'
SD=[(0,'f'),(0.5,'f'),(12,'p'),(12.5,'p'),(24,'f'),(24.5,'f'),(38,'p'),(38.5,'p')]
def spring(scale=1.0,shift=0.0,cs=(0,1,2,3)):
    return [part(sp,ti,sl%f,v,0,52,c,100,default='f',dynAt=SD,loose=True,scale=scale,shift=shift) for ti,f,v,c in [(1,'a','ViolinoPrimoSpringOne',cs[0]),(2,'b','ViolinoSecondoSpringOne',cs[1]),(3,'c','AltoViolaSpringOne',cs[2]),(4,'d','VioloncelloSpringOne',cs[3])]]
# Mozart, Eine kleine Nachtmusik, first movement, bars 1 to 10
n1=M+'kv525/MozartWA-KV525-mov-01.mid'; nl=L+'kv525/MozartWA-KV525-lys/01_allegro/%s.ily'
def nacht(scale=1.0,shift=0.0,cs=(0,1,2,3)):
    return [part(n1,i,nl%f,None,0,40,cs[i],132,default='f',scale=scale,shift=shift) for i,f in enumerate(['violin1','violin2','viola','cello'])]
piece('Nachtmusik','Mozart, Eine kleine Nachtmusik (K. 525), first movement: bars 1 to 10, all four parts ('+MUT+').',40,nacht())
k=100.0/132.0
piece('SpringAndNachtmusik','Vivaldi, "Spring" (op. 8 no. 1), first movement, bars 1 to 13, and after a rest Mozart, Eine kleine Nachtmusik, first movement, bars 1 to 10 (its beats are written at 100 to the minute so that it sounds at 132): all four parts of each, in the first colour and three of the colours that are read as it is ('+MUT+').',56+40*k,
  spring(cs=(0,10,11,12))+nacht(k,56.0,cs=(0,10,11,12)))
# Vivaldi, Summer, third movement, bars 1 to 19
su=M+'summer-mids/summer-score-2.mid'; sul=L+'summer/summer-lys/summer3%s.ly'
piece('Summer','Vivaldi, "Summer" (op. 8 no. 2), third movement: bars 1 to 19, violins, violas and basses ('+MUT+').',57,
  [part(su,ti,sul%f,v,0,57,c,150,default='f') for ti,f,v,c in [(1,'a','ViolinoPrimoSummerThree',0),(3,'c','AltoViolaSummerThree',2),(4,'d','VioloncelloSummerThree',3)]])
# Mozart, Eine kleine Nachtmusik, fourth movement, bars 1 to 16
n4=M+'kv525/MozartWA-KV525-mov-04.mid'; n4l=L+'kv525/MozartWA-KV525-lys/04_allegro/%s.ily'
piece('Rondo','Mozart, Eine kleine Nachtmusik (K. 525), fourth movement (Rondo): the upbeat and bars 1 to 16, all four parts ('+MUT+').',32,
  [part(n4,i,n4l%f,None,0,32,c,208,default='p') for i,(f,c) in enumerate([('violin1',0),('violin2',2),('viola',3),('cello',4)])])
# Beethoven, symphony 7, second movement, bars 3 to 18
b=M+'Symphony7_2.mid'; bl=L+'Symphony7_2/%s.ly'
piece('Allegretto','Beethoven, symphony no. 7, second movement (Allegretto): bars 3 to 18, violas, cellos and basses ('+MUT+').',32,
  [part(b,ti,bl%f,None,4,36,c,76,default='p') for ti,f,c in [(9,'viola',0),(10,'violoncello',1),(11,'basso',2)]])
# Grieg, Aase's Death, bars 1 to 8
a=M+'02-lamortdase-strings-mids/aasesdeath.mid'; al=L+'02-lamortdase-strings/02-lamortdase-strings-lys/%s.ly'
AP=[(0,'violiniI','violinioneI'),(1,'violiniII','violinitwoI'),(2,'viole','violeI'),(3,'violoncelli','violoncelliI'),(4,'contrabassi','contrabassi')]
piece('Aase','Grieg, "Aase\'s Death" (Peer Gynt, op. 46 no. 2): bars 1 to 8, all five parts of the string orchestra ('+MUT+').',32,
  [part(a,ti,al%f,v,0,32,ti,50,default='p',byMidi=True) for ti,f,v in AP])
piece('AaseViolins','The same bars, first and second violins only.',32,[part(a,ti,al%f,v,0,32,ti,50,default='p',byMidi=True) for ti,f,v in AP[:2]])
# Gounod, Ave Maria, the melody
piece('AveMaria','Gounod, "Ave Maria" (meditation on Bach\'s first prelude): the first eight bars of the violin\'s melody ('+MUT+').',32,
  [part(A+'ave_AveMaria-PianoViolin.mid',0,A+'ave_AveMaria-PianoViolin.ly','violin',16,48,0,66,default='p',byMidi=True)])
# Bach, Air
air=M+'bach_air_bmv_1068.mid'
bass=[(i*0.5,0.5,p,0.64,0) for i,p in enumerate([50,62,61,49,47,59,57,45,43,55,56,44])]
bass+=[(n[0],n[1],n[2],0.64,0) for n in midi.read(M+'air-tromb.mid')[0][-1][1] if 6-1e-6<=n[0]<24]
piece('Air','Bach, Air from the orchestral suite no. 3 (BWV 1068): bars 1 to 6, the first violin and the bass (both '+MUT+'; the octaves of the first twelve bass notes are set as the continuo has them).',24,
  [part(air,0,L+'bach_air_bmv_1068/bach_air_bmv_1068.ly','flute',0,24,1,50,default='mp'),bass])
# Bach, cello suite 1, prelude
piece('Prelude','Bach, suite no. 1 for cello alone (BWV 1007), Prelude: bars 1 to 8 ('+MUT+').',32,
  [part(M+'bwv1007-mids/bwv1007.mid',0,L+'bwv1007/bwv1007-lys/bwv1007_prelude.ly','prelude',0,32,0,70,default='mf')])
# Bach, partita 3, gavotte
piece('Gavotte','Bach, partita no. 3 for violin alone (BWV 1006), Gavotte en rondeau: the upbeat and bars 1 to 8 ('+MUT+'; the trill of bar 1 is left out).',32,
  [part(M+'bwv1006/3.mid',0,None,None,0,32,0,144,default='f',slurAt=(8,9,10,10.5,12,13,14,14.5,15,18.5,19))])
# Vivaldi, Spring and then the storm of Summer, for the one sound that reads everything
ks=100.0/150.0
piece('SpringAndSummer','Vivaldi, "Spring" (op. 8 no. 1), first movement, bars 1 to 13, and after a rest "Summer" (op. 8 no. 2), third movement, bars 1 to 19 (its beats are written at 100 to the minute so that it sounds at 150): the parts of each, in the first colour and three of the colours that are read as it is ('+MUT+').',56+57*ks,
  spring(cs=(0,10,11,12))+[part(su,ti,sul%f,v,0,57,c,150,default='f',scale=ks,shift=56.0) for ti,f,v,c in [(1,'a','ViolinoPrimoSummerThree',0),(3,'c','AltoViolaSummerThree',11),(4,'d','VioloncelloSummerThree',12)]])
# Beethoven, symphony 7, second movement, bars 27 to 42: the second violins have the theme, violas and cellos sing against it
piece('AllegrettoSung','Beethoven, symphony no. 7, second movement (Allegretto): bars 27 to 42, second violins, violas, cellos and basses ('+MUT+').',32,
  [part(b,ti,bl%f,None,52,84,c,76,default='p',loose=True) for ti,f,c in [(8,'violinotwo',0),(9,'viola',1),(10,'violoncello',2),(11,'basso',3)]])
open(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','..','..','Tests','PerformanceScores.h'),'w').write('''/*
  ==============================================================================
    Bars of well-known pieces for the Performance Strings (PerformancePhrases.h),
    note for note: every part as its composer wrote it, a slur as two notes that
    overlap, a staccato dot as half the note, the dynamics as key velocities.
    All of the music is in the public domain. The notes, slurs, dots and
    dynamics were read from the editions of the Mutopia Project
    (www.mutopiaproject.org), which are in the public domain or under Creative
    Commons licences (the Vivaldi concertos and the Bach partita: CC BY-SA 3.0).
    Hairpins, trills and figured bass are not in here.

    at, len: quarter notes. This file is written by a program: change it there.
  ==============================================================================
*/
#pragma once

namespace jousimies::phrases::scores
{

'''+''.join(out)+'}\n')
