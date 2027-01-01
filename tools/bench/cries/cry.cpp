// One note after the other by the voices of Cries.h, without the rest of the synth:  cry out.f32 < lines
//   line: seconds held  key  velocity  kind  says  people  force  grit  woman  scoop  fall  air  vibrato  tail     constants: kName=value, or kName0=his and kName1=hers (where kinds have figures of their own: 0 and 1 who belts, 4 and 5 who growls, 2 and 3 all others), as arguments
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
    #define TWO(x) { #x "0", &CryNote::x[0] }, { #x "1", &CryNote::x[1] }
    #define SIX(x) TWO (x), { #x "2", &CryNote::x[2] }, { #x "3", &CryNote::x[3] }, { #x "4", &CryNote::x[4] }, { #x "5", &CryNote::x[5] }
    std::map<std::string, float*> all { SIX (kPressed), SIX (kTops), TWO (kShorter), SIX (kFirstUp), SIX (kSecondUp), SIX (kWiden), TWO (kBlows), SIX (kRings), TWO (kPast), TWO (kBeside), TWO (kCleanTo), TWO (kSlow), TWO (kSecondTorn), TWO (kDulls), TWO (kChest), TWO (kAnger), SIX (kFronts), TWO (kMostChest), TWO (kChestTorn), TWO (kHead), TWO (kGrowlDull), TWO (kGrowlBeside), TWO (kGrowlCleanTo), TWO (kGrowlSlow), TWO (kGrowlChest), TWO (kGrowlBlows), TWO (kStrays), TWO (kBiteFronts), TWO (kSteady), SIX (kTopHz), SIX (kTopAir), ONE (kFrays), TWO (kFraysStays), TWO (kAitchLouder), ONE (kFraysSlow), ONE (kTopRound), ONE (kTopRush), ONE (kRestlessHz), ONE (kRestlessMost), ONE (kFraysAlive), SIX (kRestless),
        ONE (kJaw), ONE (kFollows), ONE (kPeople), ONE (kApart), ONE (kOff), ONE (kLate), ONE (kAitch), ONE (kAitchClear), ONE (kFewOf), ONE (kFraysSteady), ONE (kFraysShakes), ONE (kStaysClear), ONE (kOpensClear), ONE (kRisesClear), ONE (kLeansClear), ONE (kUnderClear), ONE (kAfter), ONE (kOthers), ONE (kLeansOn), ONE (kSwells), ONE (kAlive), ONE (kShakes), ONE (kPulses), ONE (kWanders), ONE (kQuivers), ONE (kUneven), ONE (kBrightens), ONE (kTints), ONE (kSways), ONE (kLipsOff), ONE (kBreathy),
        ONE (kSidesTo), ONE (kCleanBy), ONE (kCleanMost), ONE (kNeighbours), ONE (kTearsIn), ONE (kAngerFor), ONE (kAngerStays), ONE (kAtOnce), ONE (kTenses), ONE (kTearsMoves), ONE (kSlowHz), ONE (kSlowWanders), ONE (kRingsFrom), ONE (kTornRings), ONE (kHeadFrom), ONE (kBiteClears), ONE (kBiteSnaps), ONE (kBiteTops), ONE (kBiteRings), ONE (kBiteHits), ONE (kBiteAtOnce), ONE (kBiteDrive), ONE (kBiteStills), ONE (kSteadyShakes), ONE (kTogether), ONE (kBehind), ONE (kGaspsIn), ONE (kGaspVoice), ONE (kGaspFalls), ONE (kGaspAfter), ONE (kGaspTrembles), ONE (kGaspShuts), ONE (kGaspRises), ONE (kGaspHolds), ONE (kGaspAir), ONE (kGaspBreathy), ONE (kGaspOpen) };
    for (int i = 2; i < argc; ++i) { const std::string a = argv[i]; const auto e = a.find ('='); if (all.count (a.substr (0, e)) == 0) { std::fprintf (stderr, "no %s\n", a.c_str()); return 1; } *all[a.substr (0, e)] = (float) std::atof (a.c_str() + e + 1); }
    FILE* out = std::fopen (argv[1], "wb"); static CryNote note; note.prepare (sr, std::getenv ("WHO") ? std::atoi (std::getenv ("WHO")) : 0);
    const float slide = std::getenv ("SLIDE") ? (float) std::atof (std::getenv ("SLIDE")) : 0.0f;                  // the bend goes that far while the key is held
    float held, key, vel, tail; CryParams p; if (const char* w = std::getenv ("SIZE")) p.size = (float) std::atof (w); if (const char* b = std::getenv ("BITE")) p.bite = (float) std::atof (b); if (const char* s = std::getenv ("STEADY")) p.steady = (float) std::atof (s); if (const char* s = std::getenv ("DICTION")) p.diction = (float) std::atof (s);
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
