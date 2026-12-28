#include "SoundInfo.h"
#include <cstring>
#include <cmath>

namespace gg
{
    float& Traits::operator[] (int i) noexcept
    {
        switch (i)
        {
            case 0: return punch;   case 1: return warmth;  case 2: return bright;
            case 3: return room;    case 4: return vintage; case 5: return aggr;
            default: return organic;
        }
    }

    float Traits::operator[] (int i) const noexcept   { return const_cast<Traits&> (*this)[i]; }

    juce::String Traits::name (int i)
    {
        static const char* n[] = { "Punch", "Warmth", "Brightness", "Room", "Vintage", "Aggression", "Live Feel" };
        return n[juce::jlimit (0, num - 1, i)];
    }

    juce::var Traits::toVar() const
    {
        juce::Array<juce::var> a;
        for (int i = 0; i < num; ++i) a.add ((double) (*this)[i]);
        return a;
    }

    Traits Traits::fromVar (const juce::var& v)
    {
        Traits t;
        if (auto* a = v.getArray())
            for (int i = 0; i < juce::jmin (num, a->size()); ++i)
                t[i] = juce::jlimit (0.0f, 1.0f, (float) (double) a->getReference (i));
        return t;
    }

    juce::String sourceName (Source s)
    {
        switch (s)
        {
            case Source::packs:         return "Drum Packs";
            case Source::oneShots:      return "One Shots";
            case Source::recordings:    return "My Recordings";
            case Source::sampleSnagger: return "Sample Snagger";
            case Source::harvested:     return "Harvested";
            case Source::count:         break;
        }
        return {};
    }

    float SoundInfo::noteHz() const noexcept
    {
        if (nameHz > 0) return nameHz;
        return pitchHz > 0 && pitchConf >= 0.45f ? pitchHz : 0.0f;
    }

    float SoundInfo::midiPitch() const noexcept
    {
        const float hz = noteHz();
        return hz > 0 ? 69.0f + 12.0f * std::log2 (hz / 440.0f) : 0.0f;
    }

    int noteInName (const juce::String& name, bool& strong, bool lastWordToo)
    {
        strong = false;
        const int n = name.length();
        auto at = [&name, n] (int i) -> juce::juce_wchar { return i >= 0 && i < n ? name[i] : 0; };
        auto isAlnum = [] (juce::juce_wchar c) { return juce::CharacterFunctions::isLetterOrDigit (c); };
        auto wordBefore = [&] (int i)
        {
            int e = i - 1;
            while (e >= 0 && at (e) == ' ') --e;
            int b = e;
            while (b >= 0 && juce::CharacterFunctions::isLetter (at (b))) --b;
            return name.substring (b + 1, e + 1).toLowerCase();
        };
        int best = -1, bestWeak = -1;
        for (int i = 0; i < n; ++i)
        {
            const auto c = at (i);
            const bool upper = c >= 'A' && c <= 'G', lower = c >= 'a' && c <= 'g';
            if (! upper && ! lower) continue;
            const auto before = at (i - 1);
            if (juce::CharacterFunctions::isLetter (before)) continue;
            static const int pcs[] = { 9, 11, 0, 2, 4, 5, 7 };       // A B C D E F G
            int pc = pcs[(upper ? c - 'A' : c - 'a')];
            int j = i + 1;
            bool accidental = false;
            if (at (j) == '#' || at (j) == 0x266F) { pc += 1; accidental = true; ++j; }
            else if (upper && (at (j) == 'b' || at (j) == 0x266D) && ! juce::CharacterFunctions::isLetter (at (j + 1)))
                { pc -= 1; accidental = true; ++j; }
            else if (upper && at (j) == 'b' && at (j + 1) == 'm' && ! isAlnum (at (j + 2)))
                { pc -= 1; accidental = true; ++j; }                    // "Bbm", "Ebm"
            if (! upper && ! accidental) continue;                       // ("d#" yes, "a" no)
            bool octave = false;
            if (at (j) == '-' && juce::CharacterFunctions::isDigit (at (j + 1)) && ! isAlnum (at (j + 2))) { j += 2; octave = true; }
            else if (juce::CharacterFunctions::isDigit (at (j)) && ! juce::CharacterFunctions::isDigit (at (j + 1))) { ++j; octave = true; }
            bool quality = false;
            for (auto* q : { "minor", "major", "min", "maj", "m" })
            {
                const int len = (int) std::strlen (q);
                if (name.substring (j, j + len).equalsIgnoreCase (q) && ! isAlnum (at (j + len))
                     && (len > 1 || at (j) == 'm'))                        // ("m" small: "Am"; "M" alone could be anything)
                {
                    j += len;
                    quality = true;
                    break;
                }
            }
            if (isAlnum (at (j))) continue;                              // part of a word or a number ("Cymatics", "C40")
            if (juce::CharacterFunctions::isDigit (before) && ! accidental) continue;   // ("808C" is a take)
            if (octave && quality) continue;
            auto word = wordBefore (i);
            if (word == "of")                                            // ("Key of G")
            {
                int e = i - 1;
                while (e >= 0 && at (e) == ' ') --e;
                word = wordBefore (e - 1) == "key" ? juce::String ("key") : word;
            }
            const bool said = word == "key" || word == "note" || word == "in";
            if (accidental || quality || said)
            {
                if (quality && ! accidental && ! said && word == "i") continue;   // ("I Am")
                best = (pc + 12) % 12;
                strong = true;
                continue;
            }
            // a plain letter (with an octave or not): only where a note is clearly meant ("Kick A1" could be a pad's name)
            int k = i - 1;
            while (k >= 0 && at (k) == ' ') --k;
            const auto open = at (k);
            const bool bracketed = open == '(' || open == '[';
            const bool afterDash = open == '-';
            const bool last = name.substring (j).trim().isEmpty();
            if (bracketed || afterDash || (lastWordToo && last && k >= 0))
                bestWeak = (pc + 12) % 12;
        }
        if (best >= 0) return best;
        return bestWeak;
    }

    void SoundInfo::findNoteInName()
    {
        nameHz = 0;
        if (cat != Cat::kick && cat != Cat::bass808 && cat != Cat::tom) return;
        auto file = path.fromLastOccurrenceOf ("/", false, false).fromLastOccurrenceOf ("\\", false, false);
        if (file.isEmpty()) file = path;
        if (file.containsChar ('.')) file = file.upToLastOccurrenceOf (".", false, false);
        bool strong = false;
        const int pc = noteInName (file, strong, cat == Cat::bass808);
        if (pc < 0) return;
        const bool sure = pitchHz > 0 && pitchConf >= 0.45f;
        const float measured = pitchHz > 0 ? 69.0f + 12.0f * std::log2 (pitchHz / 440.0f) : 0.0f;
        if (sure)
        {
            // the ear is sure: the name wins only when it says another note outright (a sharp, a flat, a key...)
            const float apart = std::abs (std::remainder (measured - (float) pc, 12.0f));
            if (! strong || apart <= 1.0f) return;
        }
        // in the octave nearest what was measured; or where a kick or an 808 (C1 to B1) or a tom (C2 to B2) usually sits
        int midi;
        if (measured > 0)
        {
            midi = (int) std::round (measured);
            const int d = ((pc - midi) % 12 + 12) % 12;
            midi += d > 6 ? d - 12 : d;
        }
        else
            midi = (cat == Cat::tom ? 36 : 24) + pc;          // (scientific octaves: MIDI 24 = C1, 32.7 Hz)
        nameHz = 440.0f * std::pow (2.0f, ((float) midi - 69.0f) / 12.0f);
    }

    //==============================================================================
    void SoundInfo::write (juce::OutputStream& o) const
    {
        o.writeString (path);
        o.writeString (pack);
        o.writeByte ((char) source);
        o.writeInt64 (fileSize);
        o.writeInt64 (modTime);
        o.writeByte ((char) cat);
        o.writeFloat (catConfidence);
        o.writeBool (catByUser);
        o.writeByte ((char) percKind);
        o.writeInt ((int) genreTags);
        for (float f : { duration, (float) sampleRate, peakDb, loudDb, leadSilenceMs, attackMs, decayMs,
                         centroidHz, rolloffHz, flatness, subShare, lowShare, midShare, highShare,
                         pitchHz, pitchConf, crestDb, tailFloorDb })
            o.writeFloat (f);
        o.writeShort ((short) channels);
        o.writeShort ((short) onsets);
        o.writeShort ((short) burstCount);
        o.writeBool (clipped);
        for (int i = 0; i < Traits::num; ++i)
            o.writeFloat (traits[i]);
        o.writeByte ((char) rating);
        o.writeBool (hidden);
        // version 4
        o.writeFloat (airFlatness);
        o.writeFloat (ringMs);
        o.writeFloat (pitchGlide);
        o.writeByte ((char) measureVersion);
    }

    bool SoundInfo::read (juce::InputStream& in, int version)
    {
        path = in.readString();
        pack = in.readString();
        source = (Source) juce::jlimit (0, (int) Source::count - 1, (int) in.readByte());
        fileSize = in.readInt64();
        modTime = in.readInt64();
        cat = (Cat) juce::jlimit (0, numCats - 1, (int) in.readByte());
        catConfidence = in.readFloat();
        catByUser = in.readBool();
        percKind = (PercKind) juce::jlimit (0, (int) PercKind::other, (int) in.readByte());
        genreTags = (juce::uint32) in.readInt();
        float* fs[] = { &duration, nullptr, &peakDb, &loudDb, &leadSilenceMs, &attackMs, &decayMs,
                        &centroidHz, &rolloffHz, &flatness, &subShare, &lowShare, &midShare, &highShare,
                        &pitchHz, &pitchConf, &crestDb, &tailFloorDb };
        for (auto* f : fs)
        {
            const float v = in.readFloat();
            if (f != nullptr) *f = v; else sampleRate = v;
        }
        channels = in.readShort();
        onsets = in.readShort();
        burstCount = in.readShort();
        clipped = in.readBool();
        for (int i = 0; i < Traits::num; ++i)
            traits[i] = in.readFloat();
        rating = (signed char) in.readByte();
        hidden = in.readBool();
        if (version >= 4)
        {
            airFlatness = in.readFloat();
            ringMs = in.readFloat();
            pitchGlide = in.readFloat();
            measureVersion = (int) in.readByte();
        }
        else
        {
            // measured by an older version: usable for now, measured again on the next scan
            ringMs = decayMs * 1.8f;
            measureVersion = 1;
        }
        return path.isNotEmpty();
    }

    //==============================================================================
    juce::uint32 genreTagsForPath (const juce::String& p)
    {
        struct Word { const char* w; Genre g; };
        static const Word words[] = {
            { "trap", Genre::trap }, { "drill", Genre::trap }, { "rage", Genre::trap }, { "plugg", Genre::trap },
            { "boom bap", Genre::boomBap }, { "boombap", Genre::boomBap }, { "boom-bap", Genre::boomBap },
            { "hip hop", Genre::boomBap }, { "hiphop", Genre::boomBap }, { "hip-hop", Genre::boomBap },
            { "90s", Genre::boomBap }, { "golden era", Genre::boomBap }, { "sp1200", Genre::boomBap }, { "sp-1200", Genre::boomBap },
            { "r&b", Genre::rnb }, { "rnb", Genre::rnb }, { "soul", Genre::rnb }, { "neo soul", Genre::rnb }, { "motown", Genre::rnb },
            { "pop", Genre::pop }, { "radio", Genre::pop },
            { "rock", Genre::rock }, { "metal", Genre::rock }, { "punk", Genre::rock }, { "grunge", Genre::rock }, { "indie", Genre::rock },
            { "country", Genre::country }, { "nashville", Genre::country }, { "americana", Genre::country },
            { "bluegrass", Genre::country }, { "folk", Genre::country },
            { "worship", Genre::worship }, { "gospel", Genre::worship }, { "church", Genre::worship },
            { "edm", Genre::edm }, { "house", Genre::edm }, { "techno", Genre::edm }, { "dance", Genre::edm },
            { "dubstep", Genre::edm }, { "future bass", Genre::edm }, { "trance", Genre::edm }, { "909", Genre::edm },
            { "lofi", Genre::lofi }, { "lo-fi", Genre::lofi }, { "lo fi", Genre::lofi }, { "chillhop", Genre::lofi }, { "vinyl", Genre::lofi },
            { "cinematic", Genre::cinematic }, { "trailer", Genre::cinematic }, { "epic", Genre::cinematic }, { "score", Genre::cinematic },
        };

        juce::uint32 tags = 0;
        for (const auto& w : words)
        {
            const juce::String word (w.w);
            int from = 0;
            for (;;)
            {
                const int at = p.indexOf (from, word);
                if (at < 0) break;
                const bool startOk = at == 0 || ! juce::CharacterFunctions::isLetter (p[at - 1]);
                const int end = at + word.length();
                const bool endOk = end >= p.length() || ! juce::CharacterFunctions::isLetter (p[end]);
                if (startOk && endOk) { tags |= 1u << (int) w.g; break; }
                from = at + 1;
            }
        }
        return tags;
    }
}
