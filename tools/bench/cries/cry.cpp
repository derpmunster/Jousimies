// One note after the other by the voices of Cries.h, without the rest of the synth:  cry out.f32 < lines
//   line: seconds held  key  velocity  kind  says  people  force  grit  woman  scoop  fall  air  vibrato  tail     constants: kName=value or kName2=value (the third of a row) as arguments
#define JOUSIMIES_SETTLING_CRIES 1
#include "../../../Source/DSP/Cries.h"
#include "../../../Tests/DenormalsOff.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <string>
using namespace jousimies::dsp;
int main (int argc, char** argv)
{
    const float sr = std::getenv ("SR") ? (float) std::atof (std::getenv ("SR")) : 48000.0f;
    #define ONE(x) { #x, &CryNote::x }
    #define ROW(x) { #x "0", &CryNote::x[0] }, { #x "1", &CryNote::x[1] }, { #x "2", &CryNote::x[2] }, { #x "3", &CryNote::x[3] }
    std::map<std::string, float*> all { ONE (kBreathy), ONE (kGaspVoice), ONE (kGaspAir), ONE (kGaspLasts), ONE (kLipsOff), ONE (kFirstUp), ONE (kFollows), ONE (kJaw), ONE (kSecondUp), ONE (kCut), ONE (kShelf), ONE (kFalseHz), ONE (kJitter), ONE (kShimmer), ONE (kWanders), ONE (kQuivers), ONE (kGives), ONE (kShut), ONE (kUneven), ONE (kWiden), ONE (kFold), ONE (kAirTop), ONE (kTop), ONE (kSways1), ONE (kPeople), ONE (kApart), ONE (kGritMoves), ONE (kNotes), ONE (kRasp), ONE (kFlutter), ONE (kHiss), ONE (kHissAt), ONE (kHissTop), ONE (kShapes), ONE (kRing), ONE (kRingAt), ONE (kLower), ONE (kHer), ONE (kHerHiss), ONE (kHerHissAt), ONE (kHerTrembles), ONE (kHerRasp), ONE (kHerBreathy), ONE (kHerNotes), ONE (kHerFlutter), ONE (kHerPeople), ONE (kHerFirstUp), ONE (kHerSecondUp), ONE (kHerCut), ONE (kHerShelf), ONE (kHerRing), ONE (kHerRingAt), ONE (kHerFold), ONE (kHerWiden), ONE (kHerUneven), ONE (kHerShimmer), ROW (kRingTo), ROW (kVaries), ROW (kHerJitters), ROW (kHerPresses), ROW (kHerRoughs), ROW (kHerShelves), ROW (kFolds), ROW (kHissFrom), ROW (kWhites), ROW (kRoughs), ROW (kRings), ROW (kShelves), ROW (kLonger), ROW (kHisses), ROW (kPresses), ROW (kPulls), ROW (kLoose), ROW (kRushes), ROW (kJitters) };
    for (int i = 2; i < argc; ++i) { const std::string a = argv[i]; const auto e = a.find ('='); if (all.count (a.substr (0, e)) == 0) { std::fprintf (stderr, "no %s\n", a.c_str()); return 1; } *all[a.substr (0, e)] = (float) std::atof (a.c_str() + e + 1); }
    FILE* out = std::fopen (argv[1], "wb"); static CryNote note; note.prepare (sr, std::getenv ("WHO") ? std::atoi (std::getenv ("WHO")) : 0);
    const float slide = std::getenv ("SLIDE") ? (float) std::atof (std::getenv ("SLIDE")) : 0.0f;                  // the bend goes that far while the key is held
    float held, key, vel, tail; CryParams p;
    while (std::scanf ("%f %f %f %d %d %d %f %f %f %f %f %f %f %f", &held, &key, &vel, &p.kind, &p.says, &p.people, &p.force, &p.grit, &p.woman, &p.scoop, &p.fall, &p.air, &p.vibrato, &tail) == 14)
    {
        static const int who = std::getenv ("WHO") ? std::atoi (std::getenv ("WHO")) : 0; static int lines = 0;
        p.singer = 1000 * who + (std::getenv ("SAME") ? 0 : lines++);          // (another singer for every note, as in the recordings; SAME=1: one)
        note.start (p, key, vel); const int up = (int) (held * sr), n = (int) ((held + tail) * sr);
        for (int i = 0; i < n; i += 16) { if (i >= up) note.letGo(); float l[16] = {}, r[16] = {}; note.render (slide * std::min (1.0f, (float) i / (float) std::max (1, up)), 1.0f, 1.0f, l, r, 16); for (int j = 0; j < 16; ++j) l[j] = 0.5f * (l[j] + r[j]); std::fwrite (l, 4, 16, out); }
        note.stop();
    }
    std::fclose (out);
}
