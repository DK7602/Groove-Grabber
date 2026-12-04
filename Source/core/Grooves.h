// Groove Grabber - two-bar preview grooves for hearing kits in context, one or more per genre.
#pragma once

#include "SoundTypes.h"
#include <vector>

namespace gg
{
    struct Kit;
    struct GrooveHit
    {
        double beat;       // from the start of the groove (quarter notes)
        Slot slot;
        float velocity;    // 0..1
    };

    struct Groove
    {
        juce::String id, name;
        double bpm = 100;
        int bars = 2;
        float swing = 0;
        bool swingEighths = false;       // swing moves the off-beat 8ths (a shuffle), not the 16ths
        // HALF SPEED (1.0.36): each step plays as an 8th, not a 16th (a beat written on a half-time grid), so the
        // pattern takes twice as long at the tempo. The hits stay where the grid has them (grid beats); the
        // player, the MIDI and the export stretch them.
        bool halfSpeed = false;
        std::vector<GrooveHit> hits;     // sorted by time, swing NOT applied
        double lengthBeats() const noexcept   { return bars * 4.0; }                        // on the grid
        double speedFactor() const noexcept   { return halfSpeed ? 2.0 : 1.0; }             // grid beats -> played beats
        double playedBeats() const noexcept   { return lengthBeats() * speedFactor(); }     // how long it plays
    };

    const std::vector<Groove>& allGrooves();
    const Groove& grooveFor (const juce::String& id);          // falls back to the first
    double swungBeat (double beat, float swing, bool eighths = false) noexcept;   // delays the off-beat 16ths (or 8ths)
    // Swing runs from 0 (straight) to maxSwing (a full triplet) everywhere: the grooves, SAUCE's and BUILD's
    // sliders and the player. Shown the way MPCs show it: 50% = straight, 66% = a full triplet (exactly).
    inline constexpr float maxSwing = 0.5f;
    int swingToPercent (float swing) noexcept;           // 50 .. 66
    float swingFromPercent (int percent) noexcept;       // 50 .. 66 -> 0 .. maxSwing (66 is a full triplet)
    int swingPercent (const Groove&) noexcept;

    // A Standard MIDI File of the groove on GM drum notes, repeated 'times'. Channel 1, which every sampler
    // listens to (the old GM drum channel 10 left Groove Agent silent on a plain MIDI track).
    // The file says which drum layout it uses, in a text event "drums: Groove Grabber's pads" (Song Savant writes
    // "drums: <its kit's drum map>" too), so a pattern dragged between the two apps lands on the right drums.
    // With a kit: a sound that kit has no pad file for (a smaller kit's Kick 2, FX 4...) goes on the note of what it
    // falls back to there, so the kit exported for your sampler plays every hit (Groove Grabber plays them that way).
    juce::MemoryBlock grooveToMidi (const Groove&, double bpm, float swing, int times = 2, const Kit* kit = nullptr);
    inline constexpr const char* midiDrumsTag = "drums: Groove Grabber's pads";

    // A MIDI pattern dropped on SAUCE (from Song Savant, a DAW, or Groove Grabber itself), as a groove: each note
    // goes to its drum (Groove Grabber's pads when the file says so or came from here, General MIDI otherwise),
    // starts from the first bar with a note, is lined up to the grid's 16ths (two or three hits in one step stay a
    // quick double or a triplet burst), and its swing is found (16ths, or 8ths for a shuffle). Up to 4 bars; a
    // pattern that plays the same two bars twice (what SAUCE's own drag gives) comes back as those two bars.
    struct MidiGroove
    {
        Groove groove;                    // id empty; name from the file; bpm 0 when the file has no tempo
        int barsLeftOut = 0;              // bars past the 4th
        int notesLeftOut = 0;             // notes that aren't drums Groove Grabber has
        juce::String why;                 // when it can't be read: what's wrong, in plain words
    };
    MidiGroove grooveFromMidi (const juce::MemoryBlock&, const juce::String& fileName);

    //==============================================================================
    // Editing a groove a step at a time (the SAUCE grid). A step of one lane holds 0 hits, 1, 2 (a quick
    // double) or 3 (a triplet burst); the first hit's velocity is the step's level.
    struct StepHits { int count = 0; float velocity = 0; };
    constexpr float hardHit = 1.0f, mediumHit = 0.72f, softHit = 0.42f;
    StepHits stepHits (const Groove&, Slot, int step);
    std::vector<GrooveHit> withStep (const Groove&, Slot, int step, int count, float velocity);   // count 0 empties it
    float nextLevel (float velocity) noexcept;                       // hard -> medium -> soft -> hard
    void sortHits (std::vector<GrooveHit>&);
    bool sameHits (std::vector<GrooveHit>, std::vector<GrooveHit>);
    juce::var hitsToVar (const std::vector<GrooveHit>&);             // [[beat, "kick", velocity], ...]

    //==============================================================================
    // A pattern's length and feel (SAUCE's - BAR / + BAR and HALF TIME / DOUBLE TIME, BUILD's TIME)
    inline constexpr int maxBars = 4;
    // The fewest bars the pattern repeats in (A B A B: 2; A B C: 3)
    int barPeriod (const Groove&);
    // 1 .. maxBars: a new bar carries the pattern on from its start (A B -> A B A -> A B A B); a bar taken off goes
    Groove withBars (const Groove&, int bars);
    // The hats and the ride keep their pace in half and double time
    bool keepsPace (Slot) noexcept;
    // Half time: kick, snare and the rest spread out over twice the length (the snare from 2 and 4 to 3), the hats and
    // ride as they were, all the way through. Double time: the rest squeezed into half the length and played twice
    // (the same number of bars), the hats and ride as they were. The hits stay on the grid (a step holds 1, a quick
    // double or a triplet burst; more than 3 in a step keep the first 3).
    Groove halfTime (const Groove&);
    Groove doubleTime (const Groove&);
    Groove withTimeFeel (const Groove&, int feel);                   // -1 half, 0 as it is, 1 double
    // A step's hits spread evenly in it, as the grid has them (1, 2 or 3; the rest left out), within `lengthBeats`
    std::vector<GrooveHit> onGrid (std::vector<GrooveHit>, double lengthBeats);
    std::vector<GrooveHit> hitsFromVar (const juce::var&, const Groove& original);   // checked: on the grid, known drums
}
