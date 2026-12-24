/*
  ==============================================================================
    Jousimies - MidiExpressionRouter.h

    Turns incoming MIDI / MPE into per-note engine calls.

      MPE ON  (default): lower zone, master channel 1, member channels 2-16.
                         Member-channel pitch bend / pressure / CC74 reach only
                         the note on that channel. Per-note bend range defaults
                         to 48 semitones (the MPE standard).
                         MPE Configuration Messages (RPN 6) from the host or
                         controller are honoured by juce::MPEInstrument.
      MPE OFF          : classic MIDI. Pitch bend / channel pressure apply per
                         MIDI channel (that is what the MIDI spec defines).
                         So it is too while the MIDI channel of a note says
                         which word of a chant it sings.

    Polyphonic aftertouch is always routed to the pressure of that one note
    (this is how FL Studio's "Send MOD X as polyphonic aftertouch" option and
    many controllers deliver per-note pressure).

    Every note is identified by MPENote::noteID, which becomes the engine's
    NoteKey. VST3 Note Expression and the FL Studio native wrapper bypass this
    class and talk to the engine's NoteKey API directly (Stage 3).
  ==============================================================================
*/
#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include "../DSP/JousimiesEngine.h"

namespace jousimies
{

class MidiExpressionRouter : private juce::MPEInstrument::Listener
{
public:
    explicit MidiExpressionRouter (dsp::JousimiesEngine& e) : engine (e)
    {
        instrument.addListener (this);
        configure (true, 48, 2);
    }

    ~MidiExpressionRouter() override { instrument.removeListener (this); }

    /** Cheap to call every block: only reconfigures when something changed
        (reconfiguring releases held notes, as the MPE spec requires). */
    void configure (bool mpeOn, int perNoteBendRange, int masterBendRange)
    {
        if (configured && mpeOn == mpe && perNoteBendRange == perNoteRange && masterBendRange == masterRange)
            return;

        configured   = true;
        mpe          = mpeOn;
        perNoteRange = perNoteBendRange;
        masterRange  = masterBendRange;

        if (mpe)
        {
            juce::MPEZoneLayout layout;
            layout.setLowerZone (15, perNoteRange, masterRange);
            instrument.setZoneLayout (layout);
        }
        else
        {
            instrument.enableLegacyMode (masterRange);
        }
    }

    void handle (const juce::MidiMessage& m)
    {
        if (m.isAftertouch())   // polyphonic key pressure -> that note only
        {
            const auto note = instrument.getNote (m.getChannel(), m.getNoteNumber());
            if (note.isValid())
                engine.setNotePressure ((dsp::NoteKey) note.noteID, (float) m.getAfterTouchValue() / 127.0f);
            return;
        }

        if (m.isControllerOfType (1))   // mod wheel: global mod-matrix source
        {
            engine.setModWheel ((float) m.getControllerValue() / 127.0f);
            return;
        }

        if (m.isAllSoundOff())
        {
            panic();
            return;
        }

        if (m.isAllNotesOff())
        {
            instrument.releaseAllNotes();
            return;
        }

        instrument.processNextMidiEvent (m);
    }

    void panic()
    {
        instrument.releaseAllNotes();
        engine.panic();
    }

private:
    static dsp::NoteKey keyFor (const juce::MPENote& n) noexcept { return (dsp::NoteKey) n.noteID; }

    void noteAdded (juce::MPENote n) override
    {
        dsp::NoteExpression ex;
        ex.pitchBendSemis = (float) n.totalPitchbendInSemitones;
        ex.pressure       = n.pressure.asUnsignedFloat();
        ex.timbre         = n.timbre.asUnsignedFloat();
        // (one word of a chant for each channel, where the words go by them, and one part of a desk that plays legato. Under MPE
        // a channel is one note's own and says nothing of the kind.)
        ex.colour         = mpe ? -1 : n.midiChannel - 1;
        engine.noteOn (keyFor (n), n.initialNote, n.noteOnVelocity.asUnsignedFloat(), ex);
    }

    void noteReleased (juce::MPENote n) override
    {
        engine.noteOff (keyFor (n), n.noteOffVelocity.asUnsignedFloat());
    }

    void notePitchbendChanged (juce::MPENote n) override
    {
        engine.setNotePitchBend (keyFor (n), (float) n.totalPitchbendInSemitones);
    }

    void notePressureChanged (juce::MPENote n) override { engine.setNotePressure (keyFor (n), n.pressure.asUnsignedFloat()); }
    void noteTimbreChanged (juce::MPENote n) override   { engine.setNoteTimbre (keyFor (n), n.timbre.asUnsignedFloat()); }

    dsp::JousimiesEngine& engine;
    juce::MPEInstrument instrument;
    bool configured = false, mpe = true;
    int perNoteRange = 48, masterRange = 2;
};

} // namespace jousimies
