# Writes Tests/PerformancePlayed.h from the piece that notes.py and lines.py made: python3 -I write.py piece.json
import sys, os, json
def fl(v):
    t = '%g' % v
    return t + ('' if '.' in t or 'e' in t else '.0') + 'f'
d = json.load(open(sys.argv[1])); name = 'Dissonance'
HEAD = '''/*
  ==============================================================================
    A piece for the Performance Strings (PerformancePhrases.h) as four people
    played it: the notes of the score, and for every one of them the moment
    its player began it, how long it was held and how loud it was, measured on
    a recording in which every player has a track of their own. The line of
    each part's level (Level) is what makes that part of the plugin as loud,
    tenth of a second by tenth, as its player was.

    Mozart, string quartet K. 465 ("Dissonance"), second movement (Andante
    cantabile), bars 75 to 84. The music is in the public domain; the notes are
    those of the edition of the Mutopia Project (www.mutopiaproject.org),
    proofread against the printed score. The playing was measured on
    "Streichquartett-Aufnahme zur Verwendung in der Virtuellen Akustik"
    (Hochschule Duesseldorf, 2017, zenodo.org/records/3601097, CC BY 4.0).
    Only these measurements are here: no sound of the recording is in the
    plugin or in this repository.

    at, len: seconds (the piece is played at 60 beats to the minute).
    This file is written by a program (tools/bench/scores/players/write.py): change
    it there.
  ==============================================================================
*/
#pragma once

namespace jousimies::phrases::played
{

'''
def rows(cells):
    s = ''; row = ''
    for c in cells:
        if len(row) + len(c) > 150: s += '    ' + row + '\n'; row = ''
        row += c + ' '
    return s + '    ' + row + '\n'
s = 'inline constexpr Note k%s[] = {\n' % name + rows(['{%g,%g,%d,%s,%d},' % (n[0], n[1], n[2], fl(n[3]), n[4]) for n in d['notes']]) + '};\n'
s += 'inline constexpr Level k%sLevels[] = {\n' % name + rows(['{%g,%d,%s},' % (l[0], l[1], fl(l[2])) for l in d['levels']] or ['{0,0,1.0f},']) + '};\n'
s += 'inline constexpr double k%sSeconds = %g;\n' % (name, max(n[0] + n[1] for n in d['notes']))
open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..', '..', '..', 'Tests', 'PerformancePlayed.h'), 'w').write(HEAD + s + '\n}\n')
