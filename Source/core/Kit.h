// Groove Grabber - a kit: which sound sits in each slot and how it's shaped, plus saving kits to disk.
#pragma once

#include "Styles.h"

namespace gg
{
    struct SlotState
    {
        juce::String path;           // empty = no sound
        float autoTune = 0;          // semitones, set by "tune to key"
        float userTune = 0;          // semitones, your TUNE knob
        float startMs = 0;           // skip into the sound
        float lengthPct = 100;       // how much of it plays (fades out at the end)
        float gainDb = 0;
        bool reverse = false;
        bool locked = false;         // kept by REGENERATE
        // FIT (FX pads): 1, 2, 4 or 8 bars at the song's tempo (0 = as it is). What lands on the bar line: 0 its end (a
        // build-up), 1 its loudest point (a whoosh), 2 its start (a hit or a fall); too long, it's trimmed (from the start
        // when the end lands); too short, stretched to fit (fitStretch: a hit is left to ring instead)
        int fitBars = 0;
        int fitAnchor = 0;
        bool fitStretch = true;

        float tune (bool keyTuning) const noexcept   { return (keyTuning ? autoTune : 0.0f) + userTune; }
        bool isEmpty() const noexcept                { return path.isEmpty(); }
        bool sameSound (const SlotState& o) const noexcept;
        juce::var toVar() const;
        static SlotState fromVar (const juce::var&);
    };

    struct Kit
    {
        juce::String id, name, blurb, directionId;
        Genre genre = Genre::boomBap;
        juce::String styleId;        // e.g. "hiphop.west"
        int era = -1;
        Traits target;
        int key = -1;
        double bpm = 0;
        bool tuneToKey = true;
        bool favorite = false;
        bool pickedAway = false;     // picked on a computer away from home (from the home computer's list, in the cloud)
        juce::String description;
        juce::int64 created = 0;
        int size = defaultKitSize;   // KIT SIZE: 17, 23 or 32 sounds (which slots it shows, exports and fills)
        std::array<SlotState, numSlots> slots;

        SlotState& operator[] (Slot s) noexcept               { return slots[(size_t) s]; }
        const SlotState& operator[] (Slot s) const noexcept   { return slots[(size_t) s]; }
        int numFilled() const noexcept;
        bool isValid() const noexcept                         { return numFilled() > 0; }
        const std::vector<Slot>& shownSlots() const           { return kitSlots (size); }
        int padCount() const noexcept                         { return padCountFor (size); }
        // the Song FX bank's pads this kit plays (the processor copies the song's bank in), and how many hold a sound
        // up to the last one used (the files the export writes for them)
        int bankCount() const noexcept                        { return bankSizeFor (size); }
        int bankUsed() const noexcept
        {
            int n = 0;
            for (int i = 0; i < bankCount(); ++i) if (! (*this)[bankSlot (i)].isEmpty()) n = i + 1;
            return n;
        }

        // the sound that plays for a slot: its own; or, for a sound this kit's size doesn't have (a pattern made on
        // a bigger kit) or an empty second sound, the one it falls back to (fallbackSlot: Kick 2 -> Kick, FX 4 ->
        // FX 2 -> FX 1...). A pad the kit has left empty on purpose (PERC, FX off, LOW END) stays silent.
        // Slot::count: nothing sounds.
        bool hasPad (Slot s) const noexcept               { return isBankSlot (s) || slotInKit (s, size); }
        Slot soundingSlot (Slot s) const noexcept
        {
            if (hasPad (s) && ! (*this)[s].isEmpty()) return s;
            if (hasPad (s) && ! isSecondSound (s)) return Slot::count;
            for (int guard = 0; guard < 4 && (s = fallbackSlot (s)) != Slot::count; ++guard)
                if (hasPad (s) && ! (*this)[s].isEmpty()) return s;
            return Slot::count;
        }

        // the sound a pad plays: its own slot's, or (Snare 2 and the second toms in a kit without them) the
        // stand-in's, or the slot it falls back to; `shaped` says whether the pad's own tune / gain / length apply
        struct PadSound { Slot slot; bool shaped; };
        PadSound padSound (const PadDef& pad) const noexcept
        {
            const bool has = hasPad (pad.slot) && ! (*this)[pad.slot].isEmpty();
            if (! has && pad.standIn != Slot::count && ! (*this)[pad.standIn].isEmpty()) return { pad.standIn, true };
            if (! has && ! isBankSlot (pad.slot))
                if (const auto f = soundingSlot (pad.slot); f != Slot::count) return { f, false };
            return { pad.slot, pad.standIn == Slot::count };
        }

        juce::var toVar() const;
        static Kit fromVar (const juce::var&);
        static juce::String newId();
    };

    // Your saved kits (Documents/Groove Grabber/Kits/*.ggkit) and the recent ones (app data)
    namespace kitstore
    {
        // Saved kits live in a folder per genre: Documents/Groove Grabber/Kits/Hip-Hop/90s Westside Classic.ggkit
        juce::File folderFor (Genre);
        juce::File save (const Kit&);                         // returns the file
        std::vector<std::pair<juce::File, Kit>> listSaved();  // every genre folder, newest first (older loose kits are filed first)
        bool remove (const juce::File&);                      // and its genre folder, once empty
        // The cloud: a kit's file as it came (its text kept exactly, so both computers agree it's the same), in its
        // genre's folder in place of the one with its id (a copy of that goes to the app data's Kit Backups first)
        juce::File saveFromCloud (const juce::String& text);
        void backUp (const juce::File&, const juce::String& why);  // a copy in the app data's "Kit Backups" (the newest 200)
        void addToHistory (const std::vector<Kit>&);
        std::vector<Kit> history();
    }
}
