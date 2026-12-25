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

    std::printf ("\n%s\n", bad == 0 ? "ALL MIDI CHECKS PASSED" : "SOME MIDI CHECKS FAILED");
    return bad == 0 ? 0 : 1;
}
