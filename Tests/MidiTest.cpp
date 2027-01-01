/*
  ==============================================================================
    Jousimies - Tests/MidiTest.cpp

    Plays MIDI into the processor as a host of the VST3, the Audio Unit or the
    standalone app does, and checks which note hears what: a bend of one MPE
    note, the words of a chant by MIDI channel (MPE rests meanwhile, and a bend
    on one channel leaves the others alone), the low keys that call for a
    word without sounding themselves, and the parts of a desk that plays legato.
    And what a host can do wrong: a damaged project or sound file, a value or a
    place in the song that is no number.

      JousimiesMidiTest

    Exit code 0 = every check passed.
  ==============================================================================
*/
#include <juce_audio_processors/juce_audio_processors.h>
#include "../Source/Plugin/PluginProcessor.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <memory>
#include <vector>

using jousimies::JousimiesProcessor;
namespace dsp = jousimies::dsp;
namespace ids = jousimies::ParamIDs;

namespace
{
constexpr double kRate = 48000.0;
constexpr int    kBlock = 256;
int bad = 0;

void check (bool ok, const char* what)
{
    std::printf ("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (! ok) ++bad;
}

int numberOf (const char* chant)
{
    for (int i = 0; i < dsp::kNumChants; ++i) if (juce::String::fromUTF8 (dsp::kChants[i].name) == chant) return i + 1;
    return 0;
}

struct Player
{
    std::unique_ptr<juce::AudioProcessor> processor { createPluginFilter() };
    JousimiesProcessor& synth = dynamic_cast<JousimiesProcessor&> (*processor);
    std::vector<float> out;

    Player() { synth.prepareToPlay (kRate, kBlock); }

    void set (const juce::String& id, float value)
    {
        auto* p = synth.getState().getParameter (id);
        if (p == nullptr) { std::printf ("      (no parameter \"%s\")\n", id.toRawUTF8()); ++bad; return; }
        p->setValueNotifyingHost (p->convertTo0to1 (value));
    }

    /** Nothing but the sound of the notes: no effects, nobody who wanders. */
    void plain()
    {
        for (const auto& [id, value] : { std::pair<const char*, float> { ids::detune, 0.0f }, { ids::drift, 0.0f }, { ids::subLevel, 0.0f }, { ids::ensMix, 0.0f }, { ids::granMix, 0.0f },
                                         { ids::choirOn, 0.0f }, { ids::ampAttack, 0.005f }, { ids::ampRelease, 0.1f }, { ids::ampSustain, 1.0f } })
            set (id, value);
        for (const char* mix : { "fxDlOn", "fxRvOn" }) if (synth.getState().getParameter (mix) != nullptr) set (mix, 0.0f);
    }

    /** A choir of four that sings the words in their places. */
    void words (std::initializer_list<const char*> chants, dsp::WordsBy by)
    {
        set (ids::choirEngine, 1.0f); set (ids::voiceModel, 1.0f); set (ids::xyY, 1.0f); set (ids::voiceSingers, 4.0f);
        set (ids::voiceChantLength, 1.0f); set (ids::voiceWordsBy, (float) by);
        int place = 0;
        for (const char* chant : chants) set (ids::voiceChantAt (place++), (float) numberOf (chant));
    }

    /** Plays for so long; the messages come with the first sample, in their order. */
    void play (double seconds, std::initializer_list<juce::MidiMessage> messages = {})
    {
        juce::AudioBuffer<float> buffer (2, kBlock);
        juce::MidiBuffer midi;
        for (const auto& m : messages) midi.addEvent (m, 0);
        for (int left = (int) (seconds * kRate); left > 0; left -= kBlock)
        {
            buffer.clear();
            synth.processBlock (buffer, midi);
            midi.clear();
            for (int i = 0; i < kBlock; ++i) out.push_back (0.5f * (buffer.getSample (0, i) + buffer.getSample (1, i)));
        }
    }

    int sings (int place) const { return synth.getEngine().getSungNow (place); }

    JousimiesProcessor& get() { return synth; }

    /** The level around a pitch over the last so many seconds, in dB. */
    double level (double note, double seconds = 0.35) const
    {
        const size_t n = (size_t) (seconds * kRate), from = out.size() - n;
        double sum = 0.0;
        for (double cents = -40.0; cents <= 40.0; cents += 10.0)
        {
            const double hz = 440.0 * std::exp2 ((note - 69.0 + cents / 100.0) / 12.0);
            double re = 0.0, im = 0.0;
            for (size_t i = 0; i < n; ++i)
            {
                const double w = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / (double) n), p = juce::MathConstants<double>::twoPi * hz * (double) i / kRate;
                re += out[from + i] * w * std::cos (p);
                im += out[from + i] * w * std::sin (p);
            }
            sum += (re * re + im * im) / ((double) n * (double) n);
        }
        return 10.0 * std::log10 (sum + 1.0e-20);
    }
    double loud (double seconds = 0.35) const
    {
        const size_t n = (size_t) (seconds * kRate);
        double sum = 0.0;
        for (size_t i = out.size() - n; i < out.size(); ++i) sum += (double) out[i] * (double) out[i];
        return 10.0 * std::log10 (sum / (double) n + 1.0e-20);
    }
};

juce::MidiMessage on (int channel, int note)   { return juce::MidiMessage::noteOn (channel, note, 0.8f); }
juce::MidiMessage off (int channel, int note)  { return juce::MidiMessage::noteOff (channel, note); }
juce::MidiMessage bend (int channel, float ofRange) { return juce::MidiMessage::pitchWheel (channel, juce::jlimit (0, 16383, 8192 + (int) std::lround (ofRange * 8191.0f))); }
juce::MidiMessage controller (int channel, int number, int value) { return juce::MidiMessage::controllerEvent (channel, number, value); }
} // namespace

int main()
{
    std::setvbuf (stdout, nullptr, _IONBF, 0);
    juce::ScopedJuceInitialiser_GUI juce;

    // 1) MPE, as it is when the plugin opens: every note has a channel of its own, and a bend reaches that one
    {
        Player p;
        p.plain();
        p.play (0.6, { on (2, 60), on (3, 64) });
        const double c = p.level (60.0), e = p.level (64.0);
        p.play (0.6, { bend (3, 7.0f / 48.0f) });                    // (the range of an MPE note is 48 semitones)
        std::printf ("      C4 %.1f dB and E4 %.1f dB; after a bend of the second one C4 %.1f, E4 %.1f, B4 %.1f dB\n", c, e, p.level (60.0), p.level (64.0), p.level (71.0));
        check (p.level (71.0) > p.level (64.0) + 15.0 && p.level (60.0) > c - 6.0, "MPE: a bend moves its own note and leaves the other one alone");
    }

    // 2) Words by MIDI channel: every channel has a word, a chord sings several at once, and one without a word sings the first
    {
        Player p;
        p.plain();
        p.words ({ "Ah", "Ee", "Oo" }, dsp::WordsBy::colour);
        p.play (0.7, { on (1, 57), on (3, 64) });
        const bool two = p.sings (0) != 0 && p.sings (1) == 0 && p.sings (2) != 0;
        check (two, "words by MIDI channel: channels 1 and 3 sing the first and the third word at the same time");

        // (a bend of two semitones up, as far as it goes: the channels are no MPE channels now)
        p.play (0.7, { bend (3, 1.0f) });
        std::printf ("      after a bend on channel 3: A3 %.1f dB, E4 %.1f dB, F#4 %.1f dB\n", p.level (57.0), p.level (64.0), p.level (66.0));
        check (p.level (66.0) > p.level (64.0) + 12.0, "a bend on a channel moves the notes of that channel");
        const double before = p.level (57.0);
        p.play (0.7, { bend (3, 0.0f) });
        check (std::abs (p.level (57.0) - before) < 6.0 && p.level (57.0) > p.level (59.0) + 12.0, "and no other ones");
        p.play (0.7, { off (1, 57), off (3, 64) });

        p.play (0.4, { on (9, 60) });
        check (p.sings (0) != 0 && p.sings (8) == 0, "a channel without a word sings the first one");
        p.play (1.0, { off (9, 60) });
        check (p.get().getWordFor (dsp::WordsBy::colour, 1) == "2 Ee" && p.get().getWordFor (dsp::WordsBy::colour, 8) == "9 Ah" && p.get().getWordFor (dsp::WordsBy::lowKeys, 1).isEmpty(), "and says so by name");
    }

    // 3) Low keys: they are not heard, and what is played after one of them sings its word, whatever the channel
    {
        Player p;
        p.plain();
        p.words ({ "Sanctu", "Domi", "Ah", "Oo" }, dsp::WordsBy::lowKeys);
        p.play (0.4, { on (1, dsp::ChantVerse::kLowKeys + 1) });
        const double silent = p.loud();
        check (silent < -90.0 && p.get().getNumActiveVoices() == 0, "a low key does not sound");
        p.play (0.4, { off (1, dsp::ChantVerse::kLowKeys + 1), on (1, 57), on (1, 64) });
        check (p.sings (1) != 0 && p.sings (0) == 0, "what is played after it sings the word it has called for");
        p.play (0.4, { off (1, 57), off (1, 64) });
        p.play (0.4, { on (1, 60), on (1, dsp::ChantVerse::kLowKeys + 2) });      // (in the same moment, and the note was first)
        check (p.sings (2) != 0 && p.sings (1) == 0, "and so does a note of the same moment, whichever came first");
        p.play (0.6, { off (1, 60), off (1, dsp::ChantVerse::kLowKeys + 2) });
        p.play (0.4, { on (1, 60) });
        check (p.sings (2) != 0, "until another one is played");
    }

    // 4) In turn: the channels mean what they did, and the words follow one another
    {
        Player p;
        p.plain();
        p.words ({ "Ah", "Ee" }, dsp::WordsBy::turn);
        p.play (0.4, { on (3, 57) });
        const bool first = p.sings (0) != 0;
        p.play (0.3, { off (3, 57) });
        p.play (0.4, { on (3, 57) });
        check (first && p.sings (1) != 0, "in turn: the second key sings the second word, whatever its channel");
        p.play (0.6, { bend (3, 7.0f / 48.0f) });
        check (p.level (64.0) > p.level (57.0) + 12.0, "and MPE is as it was");
    }

    // 5) A desk that plays legato: every MIDI channel is a part of its own, so a note goes on from the last one of its channel
    //    and no other. Under MPE a channel is one note's own, and they are all one part.
    {
        double left[2][2];
        for (int mpe = 0; mpe < 2; ++mpe)
            for (int other = 0; other < 2; ++other)
            {
                Player p;
                p.plain();
                p.set (ids::mpeEnabled, (float) mpe); p.set (ids::stringEngine, 1.0f); p.set (ids::acLegato, 1.0f); p.set (ids::ampRelease, 1.2f);
                p.play (0.8, { on (2, 69) });
                const double before = p.level (69.0);
                p.play (0.5, { on (other == 1 ? 3 : 2, 72), off (2, 69) });
                left[mpe][other] = p.level (69.0) - before;
            }
        std::printf ("      of the note before, on the same channel and on another: %.0f and %.0f dB are left without MPE, %.0f and %.0f with it\n", left[0][0], left[0][1], left[1][0], left[1][1]);
        check (left[0][0] < -18.0 && left[0][1] > left[0][0] + 8.0, "Legato: a note goes on from the last one of its MIDI channel, and no other");
        check (left[1][0] < -18.0 && left[1][1] < -18.0, "and under MPE, where every note has a channel of its own, they are all one line");
    }

    // 6) A project or a sound file can be damaged, and a host can send anything. A value that is no number stayed in the
    //    filters and delays of the engine for good: the synth was silent until it was loaded again. No such value gets
    //    as far as a parameter now, and what a host sends past them does not get as far as the engine.
    {
        Player p;
        auto& synth = p.get();
        auto& manager = synth.getPresetManager();
        const float noNumber = std::numeric_limits<float>::quiet_NaN();
        const char* const odd[] = { "nan", "inf", "-inf", "NaN", "-nan", "1e39" };

        const auto allNumbers = [&synth]
        {
            for (auto* param : synth.getParameters())
                if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                    if (! std::isfinite (ranged->getValue()) || ! std::isfinite (synth.getState().getRawParameterValue (ranged->getParameterID())->load()))
                        return false;
            return true;
        };
        const auto chord = [&p, &synth]           // how loud a chord is, with what rang before it out of the way
        {
            synth.requestPanic();
            p.play (0.3);
            p.play (0.9, { on (2, 48), on (3, 60), on (4, 64), on (5, 67) });
            const double loud = p.loud (0.6);
            p.play (0.1, { off (2, 48), off (3, 60), off (4, 64), off (5, 67) });
            return loud;
        };
        const auto give = [&synth] (const juce::MemoryBlock& state) { synth.setStateInformation (state.getData(), (int) state.getSize()); };

        // a sound with a choir and a reverb: there such values stayed
        int at = -1;
        for (int i = 0; i < manager.getPresets().size(); ++i) if (manager.getPresets().getReference (i).name == "Cathedral of Voices") at = i;
        const bool found = at >= 0 && manager.loadPreset (at);
        p.play (0.3);
        juce::MemoryBlock good, damaged;
        synth.getStateInformation (good);
        const double before = chord();

        // a) a project in which no value is a number
        int inProject = 0;
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (good.getData(), (int) good.getSize()))
        {
            for (auto* child : xml->getChildIterator())
                if (child->hasAttribute ("value")) child->setAttribute ("value", odd[inProject++ % 6]);
            juce::AudioProcessor::copyXmlToBinary (*xml, damaged);
        }
        give (damaged);
        const bool numbersInProject = allNumbers();          // (at once: the engine can read them at any moment)
        const double withIt = chord();
        give (good);
        const double back = chord();
        std::printf ("      a chord is %.1f dB loud, %.1f dB with the damaged project (%d values), %.1f dB with the good one back\n", before, withIt, inProject, back);
        check (found && inProject > 300 && numbersInProject && withIt > -60.0 && std::abs (back - before) < 6.0,
               "a damaged project: no value that is no number gets into a parameter, and with the good one the sound is back");

        // b) a sound file of that kind, and such words typed into a value
        int inFile = 0;
        juce::XmlElement file ("JousimiesPreset");
        for (auto* param : synth.getParameters())
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            {
                auto* child = file.createNewChildElement ("Param");
                child->setAttribute ("id", ranged->getParameterID());
                child->setAttribute ("value", odd[inFile++ % 6]);
            }
        const bool taken = manager.loadPresetFromXml (file);
        const bool numbersInFile = allNumbers();
        bool typed = true;
        for (const char* id : { ids::cutoff, ids::ampAttack, ids::detune, ids::velSens, "fxRvMix" })
            for (const char* text : { "nan", "inf", "-inf", "NaN k", "nan ms", "1e39", "-1e39 %" })
                typed = typed && std::isfinite (synth.getState().getParameter (id)->getValueForText (text));
        check (taken && inFile > 300 && numbersInFile && typed, "nor from a damaged sound file, nor from what is typed into a value");

        // c) a host that sends no number for the values that stayed longest, and has lost its place in the song
        //    while the gate and an LFO go by it
        struct Lost : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo info;
                info.setBpm (std::numeric_limits<double>::quiet_NaN());
                info.setPpqPosition (std::numeric_limits<double>::quiet_NaN());
                info.setIsPlaying (true);
                return info;
            }
        } lost;
        give (good);
        chord();
        const char* const sent[] = { "fxRvMix", ids::choirAir, ids::choirTone, ids::choirVibrato, ids::velSens, ids::vibratoRate, ids::cutoff };
        for (const char* id : sent)
        {
            juce::AudioProcessorParameter* param = synth.getState().getParameter (id);
            param->setValue (noNumber);
            param->sendValueChangedMessageToListeners (noNumber);
        }
        p.set (ids::gateOn, 1.0f); p.set (ids::lfoSync (0), 1.0f); p.set (ids::modSrc (0), 1.0f); p.set (ids::modDst (0), 1.0f); p.set (ids::modAmt (0), 0.5f);
        synth.setPlayHead (&lost);
        const double withThem = chord();
        synth.setPlayHead (nullptr);
        bool mended = true;
        for (const char* id : sent) mended = mended && std::isfinite (synth.getState().getRawParameterValue (id)->load());
        give (good);
        mended = mended && allNumbers();
        const double again = chord();
        bool heardNoNumber = false;
        for (const float x : p.out) heardNoNumber = heardNoNumber || ! std::isfinite (x);
        std::printf ("      %.1f dB while a host sends no number for seven values and for its place in the song, %.1f dB after it; the engine started itself clean %d times\n",
                     withThem, again, synth.getEngine().getRecoveryCount());
        check (mended && withThem > -60.0 && std::abs (again - before) < 6.0 && ! heardNoNumber && synth.getEngine().getRecoveryCount() == 0,
               "and what a host sends as no number never reaches the engine");
    }

    // 7) Intelligent strings, where no piano roll colours the notes: the MIDI channel of a note is its colour. MPE rests
    //    meanwhile, as it does for the words of a chant, so a channel is a part: its bend, its mod wheel and its
    //    expression are its notes' own, and a note goes on from the last one of its channel alone.
    {
        // (one player on a note: the level of a note that six play together goes up and down as they beat)
        const auto strings = [] (Player& p)
        {
            p.plain();
            p.set (ids::stringEngine, 1.0f); p.set (ids::acIntelligent, 1.0f); p.set (ids::acFrillAmount, 0.0f); p.set (ids::acPlayers, 1.0f);
        };

        // (the channels as the plugin opens: 2 is bowed, 5 plucked, 1 reads by itself, and a key that is held there is bowed)
        Player p;
        strings (p);
        check (p.synth.getState().getRawParameterValue (ids::mpeEnabled)->load() > 0.5f, "(MPE is switched on, as it is when the plugin opens)");
        p.play (0.3, { on (2, 64), on (5, 69), on (1, 60) });
        const double bowedEarly = p.level (64.0, 0.2), pluckedEarly = p.level (69.0, 0.2);
        p.play (1.1);
        const double bowedLate = p.level (64.0, 0.2), pluckedLate = p.level (69.0, 0.2);
        std::printf ("      three held keys, after 0.3 s and after 1.4 s: E4 on channel 2 %.1f and %.1f dB, A4 on channel 5 %.1f and %.1f dB\n", bowedEarly, bowedLate, pluckedEarly, pluckedLate);
        check (bowedLate > bowedEarly - 6.0 && pluckedLate < pluckedEarly - 20.0 && p.get().getStrokeNow (1) == (int) dsp::AcousticArticulation::sustain,
               "Intelligent strings: channel 2 is bowed and channel 5 plucked, at the same time");
        check (p.get().getColourName (4) == "Pizzicato" && p.get().getColourName (0) == "Auto", "and each says so by name");
        p.play (0.6, { off (5, 69) });

        // a bend (two semitones, as far as it goes) on channel 2 alone
        const double under = p.level (60.0);
        p.play (0.6, { bend (2, 1.0f) });
        std::printf ("      after a bend on channel 2: E4 %.1f dB, F#4 %.1f dB; C4 on channel 1 %.1f dB (before %.1f), D4 %.1f dB\n", p.level (64.0), p.level (66.0), p.level (60.0), under, p.level (62.0));
        check (p.level (66.0) > p.level (64.0) + 12.0 && std::abs (p.level (60.0) - under) < 3.0 && p.level (60.0) > p.level (62.0) + 12.0,
               "a bend moves the notes of its channel and no other ones, though MPE is switched on");
        p.play (0.8, { bend (2, 0.0f) });

        // expression (controller 11): half way is 12 dB under all of it, for the notes of that channel
        const double loud2 = p.level (64.0), loud1 = p.level (60.0);
        p.play (0.6, { controller (2, 11, 64) });
        const double soft2 = p.level (64.0), still1 = p.level (60.0);
        p.play (0.6, { controller (2, 11, 127) });
        const double back2 = p.level (64.0);
        std::printf ("      E4 on channel 2 %.1f dB, with its expression at 64 %.1f dB, at 127 again %.1f dB; C4 on channel 1 %+.1f dB meanwhile\n", loud2, soft2, back2, still1 - loud1);
        check (std::abs (soft2 - 0.5 * (loud2 + back2) + 11.9) < 2.5 && std::abs (still1 - loud1) < 2.5 && std::abs (back2 - loud2) < 3.0,
               "expression makes the notes of its channel softer, and no other ones");

        // the mod wheel (here it bends the pitch by two semitones): that of channel 1 is not that of channel 2
        p.set (ids::modSrc (0), (float) dsp::ModSource::modWheel); p.set (ids::modDst (0), (float) dsp::ModDest::pitch); p.set (ids::modAmt (0), 1.0f / 12.0f);
        p.play (0.6, { controller (1, 1, 127) });
        std::printf ("      the mod wheel of channel 1, set to bend: C4 %.1f dB, D4 %.1f dB; E4 on channel 2 %.1f dB, F#4 %.1f dB\n", p.level (60.0), p.level (62.0), p.level (64.0), p.level (66.0));
        check (p.level (62.0) > p.level (60.0) + 12.0 && p.level (64.0) > p.level (66.0) + 12.0, "the mod wheel of a channel is its notes' own");

        // "reset all controllers" lets go of the channel's notes, as it always has here; the next ones find its wheel down
        // and its expression whole
        p.play (0.3, { controller (1, 11, 40) });
        p.play (1.5, { controller (1, 121, 0) });
        const double gone = p.level (62.0);
        p.play (0.9, { on (1, 60) });
        std::printf ("      after \"reset all controllers\" on channel 1: D4 %.1f dB; a new C4 there %.1f dB (the first one %.1f), D4 %.1f dB\n", gone, p.level (60.0), loud1, p.level (62.0));
        // (two notes of one player are not equally loud: 6 dB are allowed, where an expression left at half would cost 12)
        check (gone < -60.0 && p.level (60.0) > p.level (62.0) + 12.0 && std::abs (p.level (60.0) - loud1) < 6.0,
               "\"reset all controllers\" puts the wheel of its channel down and makes its expression whole");
        p.play (0.3, { off (1, 60), off (2, 64) });

        // a line: the next note of the channel goes on under the same bow, and a note of another channel is somebody else's
        double left[2];
        for (int other = 0; other < 2; ++other)
        {
            Player q;
            strings (q);
            q.set (ids::ampRelease, 1.2f);
            q.play (0.8, { on (2, 69) });
            const double before = q.level (69.0);
            q.play (0.5, { on (other == 1 ? 11 : 2, 72), off (2, 69) });
            left[other] = q.level (69.0) - before;
            q.play (2.5, { off (2, 72), off (11, 72) });
            if (other == 1) check (q.get().getNumActiveVoices() == 0, "(and when the keys are up nothing goes on sounding)");
        }
        std::printf ("      of the note before, half a second on: %.0f dB are left where the next one is on its channel, %.0f dB where it is on another\n", left[0], left[1]);
        check (left[0] < -18.0 && left[1] > left[0] + 8.0, "a note goes on from the last one of its channel, and no other");

        // switched off, the channels are MPE's again
        Player r;
        strings (r);
        r.set (ids::acIntelligent, 0.0f);
        r.play (0.6, { on (2, 60), on (3, 64) });
        r.play (0.6, { bend (3, 7.0f / 48.0f) });
        check (r.level (71.0) > r.level (64.0) + 15.0 && r.get().getColourName (4).isEmpty(), "switched off, MPE is as it was and the channels have no names");
    }

    // 8) The keyboard in the window: heard and shown like any other key, and nothing hangs
    {
        Player p;
        p.plain();
        auto& synth = p.get();
        p.play (0.2);
        synth.pressKey (60, 0.8f);
        p.play (0.5, { on (1, 67) });
        const double held = p.level (60.0);
        check (held > -60.0 && synth.isKeySounding (60) && synth.isKeySounding (67) && ! synth.isKeySounding (64), "a key of the window sounds, and the window knows it and the keys of the host");
        synth.releaseKey (60);
        p.play (1.0, { off (1, 67) });
        std::printf ("      C4 %.1f dB while the key is down, %.1f dB after it\n", held, p.level (60.0));
        check (p.level (60.0) < held - 40.0 && ! synth.isKeySounding (60) && ! synth.isKeySounding (67) && synth.getNumActiveVoices() == 0, "and stops when it is let go");

        synth.pressKey (72, 0.8f); synth.releaseKey (72);            // a click that is over before the next block
        p.play (0.02);
        const bool started = synth.getNumActiveVoices() == 1;
        p.play (1.0);
        check (started && synth.getNumActiveVoices() == 0, "a click shorter than a block is played, and ends");

        for (int i = 0; i < 20; ++i) { synth.pressKey (48 + i, 0.5f); synth.releaseKey (48 + i); synth.pressKey (50, 0.5f); }
        p.play (0.1);
        synth.releaseKey (50);
        p.play (1.0);
        check (synth.getNumActiveVoices() == 0, "many of them while the host asks for no sound leave nothing hanging");

        synth.pressKey (60, 0.8f);
        p.play (0.2);
        synth.requestPanic();
        p.play (0.2);
        check (! synth.isKeySounding (60) && synth.getNumActiveVoices() == 0, "Panic silences it");
        synth.releaseKey (60);
        p.play (0.1);

        // a phrase of Bowshots shows the keys it plays, besides the one that is held
        p.set (ids::bowOn, 1.0f);
        synth.pressKey (57, 0.8f);
        int most = 0;
        for (int i = 0; i < 40; ++i)
        {
            p.play (0.05);
            int now = 0;
            for (int n = 0; n < 128; ++n) now += synth.isKeySounding (n) ? 1 : 0;
            most = juce::jmax (most, now);
        }
        check (synth.isKeySounding (57) && most > 1, "a phrase shows its notes beside the key that plays it");
        synth.releaseKey (57);

        // whether it is shown is kept with the project; one that says nothing of it changes nothing
        juce::MemoryBlock without, with;
        synth.getStateInformation (without);
        synth.setKeyboardShown (true);
        synth.getStateInformation (with);
        synth.setStateInformation (without.getData(), (int) without.getSize());
        const bool hidden = ! synth.isKeyboardShown();
        synth.setStateInformation (with.getData(), (int) with.getSize());
        check (hidden && synth.isKeyboardShown(), "a project remembers whether the keyboard is shown");
        synth.getPresetManager().loadPreset (3);
        check (synth.isKeyboardShown(), "and a preset does not change it");
    }

    // 9) The knobs of a MIDI controller, as the standalone app links them to controls
    {
        Player p;
        auto& state = p.get().getState();
        const juce::TemporaryFile place (".txt");
        const auto file = place.getFile();
        const auto valueOf = [&state] (const char* id) { return state.getParameter (id)->getValue(); };
        {
            jousimies::ControllerMap map (state, file);
            check (! map.takes (controller (1, 21, 64)) && ! map.takes (on (1, 60)), "a controller that is linked to nothing goes on to the synth, and so does a note");

            map.waitFor (ids::cutoff);
            check (! map.takes (on (1, 60)) && ! map.takes (controller (1, 123, 0)) && ! map.takes (controller (1, 101, 0)) && map.getWaiting() == ids::cutoff,
                   "a control that waits takes no note, no \"all notes off\" and no half of another message for a knob");
            check (map.takes (controller (1, 21, 127)), "the first knob that is moved is the one");
            map.deliver();
            check (map.getWaiting().isEmpty() && map.sourceOf (ids::cutoff) == "Controller 21, channel 1" && valueOf (ids::cutoff) > 0.999f, "it is linked, and moves the control");
            map.takes (controller (1, 21, 0)); map.deliver();
            const float low = valueOf (ids::cutoff);
            const bool other = map.takes (controller (2, 21, 127));
            map.deliver();
            check (low < 0.001f && ! other && valueOf (ids::cutoff) < 0.001f, "over its whole way, and the same number on another channel does not");

            map.waitFor (ids::choirOn); map.takes (controller (1, 21, 100)); map.deliver();       // the same knob for a switch, too
            check (valueOf (ids::choirOn) == 1.0f && std::abs (valueOf (ids::cutoff) - 100.0f / 127.0f) < 0.01f, "one knob can move several controls, and a switch is on or off");
            map.takes (controller (1, 21, 30)); map.deliver();
            check (valueOf (ids::choirOn) == 0.0f, "and off again");

            map.waitFor (ids::cutoff); map.takes (controller (3, 74, 10)); map.deliver();
            check (map.getLinks().size() == 2 && map.sourceOf (ids::cutoff) == "Controller 74, channel 3", "another knob takes the place of the one before");
        }
        file.appendText ("\n1 200 cutoff\n0 5 cutoff\n1 22 noSuchThing\nrubbish\n");
        jousimies::ControllerMap again (state, file);
        check (again.getLinks().size() == 2 && again.sourceOf (ids::cutoff) == "Controller 74, channel 3" && again.takes (controller (1, 21, 5)), "the links are there again next time, and a damaged line is left out");
        again.unlink (ids::cutoff);
        check (! again.takes (controller (3, 74, 5)) && again.sourceOf (ids::cutoff).isEmpty(), "a link that is removed is gone");
    }

    // 10) The song stops: so does the player of Bowshots, and it does not start again by itself
    {
        struct Song : juce::AudioPlayHead
        {
            bool runs = false; double at = 0.0;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo info;
                info.setBpm (120.0); info.setPpqPosition (at); info.setIsPlaying (runs);
                return info;
            }
        } song;
        Player p;
        auto& synth = p.get();
        synth.setPlayHead (&song);
        const auto go = [&] (double seconds)
        {
            const double block = (double) kBlock / kRate;
            for (double t = 0.0; t < seconds; t += block) { p.play (block); if (song.runs) song.at += block * 2.0; }
        };
        const auto quietAfter = [&]
        {
            song.runs = false;
            go (0.1);
            const bool ended = synth.getBowshotsPosition() < 0.0f && synth.getBowshotsDeck() == dsp::BowshotsPlayer::kDeckStop;
            go (6.0);
            return ended && synth.getBowshotsPosition() < 0.0f && synth.getNumActiveVoices() == 0;
        };

        // Play on the page, with Bowshots off
        song.runs = true;
        synth.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPlay);
        go (2.0);
        const bool played = synth.getBowshotsPosition() >= 0.0f;
        check (played && quietAfter(), "a phrase tried out with Play stops with the song and stays silent");
        song.runs = true; go (2.0);
        check (synth.getBowshotsPosition() < 0.0f && synth.getNumActiveVoices() == 0, "and the next start of the song does not bring it back");
        song.runs = false; go (0.1);
        synth.requestBowshotsDeck (dsp::BowshotsPlayer::kDeckPlay);
        go (2.0);
        check (synth.getBowshotsPosition() >= 0.0f, "Play tries a phrase out while the song stands still, as before");
        song.runs = true; go (1.0);
        check (synth.getBowshotsPosition() >= 0.0f, "and the phrase goes on when the song starts");
        check (quietAfter(), "until the song stops");

        // A chord kept by Hold, and a key that is still down
        p.set (ids::bowOn, 1.0f); p.set (ids::bowLatch, 1.0f);
        song.runs = true;
        p.play (0.1, { on (1, 57) }); go (1.0); p.play (0.1, { off (1, 57) }); go (1.0);
        const bool held = synth.getBowshotsPosition() >= 0.0f;
        check (held && quietAfter(), "a chord kept by Hold is let go when the song stops");
        song.runs = true;
        p.play (0.1, { on (1, 57) }); go (1.0);
        song.runs = false; go (0.1);
        p.play (0.1, { off (1, 57) }); go (6.0);
        check (synth.getBowshotsPosition() < 0.0f && synth.getNumActiveVoices() == 0, "a key let go after the song has stopped does not leave its phrase behind");
        p.play (0.1, { on (1, 57) }); go (0.5);
        check (synth.getBowshotsPosition() >= 0.0f, "a key pressed after that plays the phrase");
        synth.setPlayHead (nullptr);
    }

    // 11) A preset that is tried in the Browser, and what the Browser says of the presets
    {
        Player p;
        auto& synth = p.get();
        struct Song : juce::AudioPlayHead
        {
            juce::Optional<PositionInfo> getPosition() const override { PositionInfo i; i.setBpm (120.0); i.setPpqPosition (at); i.setIsPlaying (runs); return i; }
            double at = 0.0; bool runs = false;
        } song;
        synth.setPlayHead (&song);
        p.set (ids::ampRelease, 0.05f);
        const auto quiet = [&] { p.play (1.0); return synth.getNumActiveVoices() == 0 && ! synth.isTrying(); };

        synth.tryKeys ({ 60 }, 1.0f);                           // a beat: half a second
        p.play (0.3);
        check (synth.isTrying() && synth.getNumActiveVoices() == 1 && ! synth.isAnyKeyDown(), "a preset that is tried plays a note, and no key counts as held");
        check (quiet(), "which ends by itself");
        synth.tryKeys ({ 48, 55, 60, 63 }, 100.0f);
        p.play (0.3);
        const int four = synth.getNumActiveVoices();
        synth.tryKeys ({});
        check (four == 4 && quiet(), "a chord is let go when asked");
        synth.tryKeys ({ 60 }, 100.0f); p.play (0.2);
        synth.requestPanic();
        check (quiet(), "Panic ends it");
        synth.tryKeys ({ 60 }, 100.0f); p.play (0.2);
        song.runs = true; p.play (0.1);
        check (! synth.isTrying(), "it ends when the song starts");
        synth.tryKeys ({ 60 }, 4.0f);
        check (quiet(), "and nothing is tried while the song plays");
        song.runs = false; p.play (0.1);

        p.set (ids::bowOn, 1.0f); p.set (ids::bowLatch, 1.0f);
        synth.tryKeys ({ 57 }, 4.0f); p.play (1.0);
        const bool phrase = synth.getBowshotsPosition() >= 0.0f;
        p.play (4.0);
        check (phrase && ! synth.isTrying() && synth.getBowshotsPosition() < 0.0f, "a phrase that is tried ends too, even with Hold on");
        synth.tryKeys ({ 57 }, 100.0f); p.play (0.5);
        p.set (ids::bowOn, 0.0f); p.play (0.1);
        synth.tryKeys ({}); p.play (4.0);
        check (synth.getNumActiveVoices() == 0 && synth.getBowshotsPosition() < 0.0f, "also when the next preset has no phrase");
        synth.setPlayHead (nullptr);

        using Plays = jousimies::PresetManager::Plays;
        auto& presets = synth.getPresetManager();
        int count[(int) Plays::count] {}, wrong = 0;
        for (int i = 0; i < presets.getPresets().size(); ++i)
        {
            const auto& one = presets.getPresets().getReference (i);
            ++count[(int) one.plays];
            presets.loadPreset (i);
            const auto on = [&] (const char* id) { return synth.getState().getRawParameterValue (id)->load() > 0.5f; };
            if ((one.plays == Plays::phrase) != on (ids::bowOn) || (one.plays == Plays::gate) != (on (ids::gateOn) && ! on (ids::bowOn))) ++wrong;
        }
        std::printf ("      %d played, %d gates, %d filter patterns, %d phrases\n", count[0], count[1], count[2], count[3]);
        check (wrong == 0 && count[1] > 0 && count[3] > 0, "every preset that plays by itself has the mark of what it does");
        const auto far = presets.distancesFrom (0);
        check (far[0] == 0.0f && *std::min_element (far.begin() + 1, far.end()) > 0.0f, "More like this: nothing is closer to a preset than itself");
    }

    // 12) Where a preset has Cutoff (its home, dsp::NoteFilter) is kept with projects and presets, and one from before 1.3.0 gets it from its Cutoff
    {
        Player p;
        auto& synth = p.synth;
        const auto home = [&synth] { return (double) synth.getState().state.getProperty (jousimies::PresetManager::kCutoffHome, -1.0); };
        const auto cutoff = [&synth] { return (double) synth.getState().getRawParameterValue (ids::cutoff)->load(); };
        auto& presets = synth.getPresetManager();
        for (int i = 0; i < presets.getPresets().size(); ++i) if (presets.getPresets().getReference (i).name == "Soul Choir Oh") presets.loadPreset (i);
        check (std::abs (home() - 12000.0) < 1.0 && std::abs (cutoff() - 12000.0) < 1.0, "a preset is at home where it has Cutoff");
        p.set (ids::cutoff, 700.0f);
        juce::MemoryBlock project, older;
        synth.getStateInformation (project);
        const auto file = juce::File::createTempFile (".preset");
        const bool saved = presets.savePresetFile (file, { "Dark Oh", "User", {}, {}, {} });
        if (auto xml = juce::AudioProcessor::getXmlFromBinary (project.getData(), (int) project.getSize()))
        {
            xml->removeAttribute (jousimies::PresetManager::kCutoffHome);
            juce::AudioProcessor::copyXmlToBinary (*xml, older);
        }
        presets.loadPreset (0);
        const bool elsewhere = std::abs (home() - 12000.0) > 1.0;
        synth.setStateInformation (project.getData(), (int) project.getSize());
        check (elsewhere && std::abs (home() - 12000.0) < 1.0 && std::abs (cutoff() - 700.0) < 1.0, "a project comes back with Cutoff turned, and knows where it was");
        presets.loadPreset (0);
        check (saved && presets.loadPresetFile (file) && std::abs (home() - 12000.0) < 1.0 && std::abs (cutoff() - 700.0) < 1.0, "so does a preset that was saved with Cutoff turned");
        presets.loadPreset (0);
        synth.setStateInformation (older.getData(), (int) older.getSize());
        check (std::abs (home() - cutoff()) < 1.0 && std::abs (cutoff() - 700.0) < 1.0, "a project of 1.2.0 is at home where it has Cutoff, so that it sounds as it did");
        file.deleteFile();
    }

    // 13) Logic lists the parameters by version hint: what 1.3.0 had keeps its 1 and its order, and what came later stands behind it
    {
        Player p;
        const auto& params = p.get().getParameters();
        bool right = params.size() >= 375;
        for (int i = 0; i < params.size(); ++i) right = right && (i < 361 ? params[i]->getVersionHint() == 1 : params[i]->getVersionHint() >= params[i - 1]->getVersionHint() && params[i]->getVersionHint() >= 2);
        check (right, "the 361 parameters of 1.3.0 have version hint 1, and every later one a higher one");
    }

    std::printf ("\n%s\n", bad == 0 ? "ALL MIDI CHECKS PASSED" : "SOME MIDI CHECKS FAILED");
    return bad == 0 ? 0 : 1;
}
