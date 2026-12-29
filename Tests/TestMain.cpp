// Groove Grabber test runner: engine tests on a synthesised drum library, then UI screenshots.
//   GGTests              run everything
//   GGTests --engine     engine tests only
//   GGTests --shots DIR  also write screenshots to DIR (default: build folder)
//   GGTests --host <.vst3> load the built plug-in like a DAW would (scan, play, state, window, close)
//   GGTests --tutorial DIR the video tutorial's pictures and beat (tools/tutorial/make.sh)
#include <set>
#include "TestSounds.h"
#include "core/Analyzer.h"
#include "core/Library.h"
#include "core/KitGenerator.h"
#include "core/KitNames.h"
#include "core/SongContext.h"
#include "core/Exporter.h"
#include "core/KitPlayer.h"
#include "core/Harvester.h"
#include "core/SongAnalysis.h"
#include "core/MpcTemplate.h"
#include "core/Sauce.h"
#include "core/Coach.h"
#include "core/Daws.h"
#include "core/MyGrooves.h"
#include "core/Fx.h"
#include "core/SampleRender.h"
#include "core/SongImport.h"
#include "core/Drives.h"
#include "core/CloudLink.h"
#include "core/StandIn.h"
#include "PluginProcessor.h"
#include <grabber_cloud/grabber_cloud.h>
#include <juce_events/juce_events.h>
#include <cmath>
#include <iostream>
#include <limits>

int runScreenshots (const juce::File& outDir);   // TestScreens.cpp

namespace
{
    int failures = 0, checks = 0;

    void check (bool ok, const juce::String& what)
    {
        ++checks;
        if (! ok) { ++failures; std::cout << "  FAIL: " << what << std::endl; }
    }

    void section (const char* name)   { std::cout << "\n== " << name << std::endl; }

    juce::File testRoot()
    {
        static auto root = [] {
            auto r = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GrooveGrabberTests");
            r.deleteRecursively();
            r.createDirectory();
            return r;
        }();
        return root;
    }

    //==============================================================================
    // A small library: named packs plus anonymous files the audio alone has to classify
    struct Expected { juce::File file; gg::Cat cat; };
    std::vector<Expected> makeLibrary (const juce::File& root)
    {
        ggtest::Synth s;
        std::vector<Expected> out;
        auto add = [&] (const juce::String& rel, juce::AudioBuffer<float> b, gg::Cat cat, bool vintage = false)
        {
            if (vintage) s.vintage (b);
            auto f = root.getChildFile (rel);
            ggtest::Synth::write (f, b, s.sr);
            out.push_back ({ f, cat });
        };

        // ---- "Trap Essentials" pack (clean, electronic) ----
        add ("Trap Essentials/Kicks/Kick Hard 01.wav", s.kick (52, 0.22f, 0.8f), gg::Cat::kick);
        add ("Trap Essentials/Kicks/Kick Punch 02.wav", s.kick (60, 0.18f, 1.0f), gg::Cat::kick);
        add ("Trap Essentials/808s/808 Long G.wav", s.bass808 (49, 1.4f), gg::Cat::bass808);
        add ("Trap Essentials/808s/808 Short C.wav", s.bass808 (65.4f, 0.9f), gg::Cat::bass808);
        add ("Trap Essentials/Snares/Snare Crack.wav", s.snare (230, 0.14f, 1.0f), gg::Cat::snare);
        add ("Trap Essentials/Claps/Clap Wide.wav", s.clap (0.14f), gg::Cat::clap);
        add ("Trap Essentials/Hats/HH Closed 1.wav", s.hat (0.03f), gg::Cat::closedHat);
        add ("Trap Essentials/Hats/OH Open 1.wav", s.hat (0.32f), gg::Cat::openHat);
        add ("Trap Essentials/Perc/Snap 1.wav", s.rim(), gg::Cat::perc);
        add ("Trap Essentials/FX/Riser Up.wav", s.riser(), gg::Cat::fx);

        // ---- "Dusty Boom Bap" pack (vintage: dull + hiss) ----
        add ("Dusty Boom Bap/BD Dusty 1.wav", s.kick (58, 0.3f, 0.3f), gg::Cat::kick, true);
        add ("Dusty Boom Bap/BD Dusty 2.wav", s.kick (50, 0.36f, 0.25f), gg::Cat::kick, true);
        add ("Dusty Boom Bap/SD Dusty 1.wav", s.snare (180, 0.22f, 0.7f), gg::Cat::snare, true);
        add ("Dusty Boom Bap/SD Dusty 2.wav", s.snare (200, 0.18f, 0.9f), gg::Cat::snare, true);
        add ("Dusty Boom Bap/Hat Dusty.wav", s.hat (0.04f), gg::Cat::closedHat, true);
        add ("Dusty Boom Bap/Open Hat Dusty.wav", s.hat (0.4f), gg::Cat::openHat, true);
        add ("Dusty Boom Bap/Rim Dusty.wav", s.rim(), gg::Cat::rim, true);
        add ("Dusty Boom Bap/Tamb Dusty.wav", s.shaker(), gg::Cat::perc, true);
        add ("Dusty Boom Bap/Crash Dusty.wav", s.crash (2.0f), gg::Cat::crash, true);

        // ---- "Live Rock Kit" pack (acoustic-ish) ----
        add ("Live Rock Kit/Kick Room.wav", s.kick (62, 0.38f, 0.7f), gg::Cat::kick);
        add ("Live Rock Kit/Snare Room.wav", s.snare (210, 0.3f, 0.85f), gg::Cat::snare);
        add ("Live Rock Kit/Tom Floor.wav", s.tom (90), gg::Cat::tom);
        add ("Live Rock Kit/Tom Mid.wav", s.tom (130), gg::Cat::tom);
        add ("Live Rock Kit/Tom High.wav", s.tom (185), gg::Cat::tom);
        add ("Live Rock Kit/Ride Bell.wav", s.ride(), gg::Cat::ride);
        add ("Live Rock Kit/Crash 18.wav", s.crash(), gg::Cat::crash);
        add ("Live Rock Kit/Hihat Closed.wav", s.hat (0.045f), gg::Cat::closedHat);
        add ("Live Rock Kit/Hihat Open.wav", s.hat (0.45f), gg::Cat::openHat);
        add ("Live Rock Kit/Cowbell.wav", s.cowbell(), gg::Cat::perc);
        add ("Live Rock Kit/Shaker.wav", s.shaker(), gg::Cat::perc);

        // ---- anonymous sounds: the audio has to decide ----
        add ("Mystery/Sound 01.wav", s.kick (55, 0.25f, 0.6f), gg::Cat::kick);
        add ("Mystery/Sound 02.wav", s.bass808 (44, 1.5f), gg::Cat::bass808);
        add ("Mystery/Sound 03.wav", s.snare (200, 0.18f, 0.9f), gg::Cat::snare);
        add ("Mystery/Sound 04.wav", s.clap (0.15f), gg::Cat::clap);
        add ("Mystery/Sound 05.wav", s.hat (0.03f), gg::Cat::closedHat);
        add ("Mystery/Sound 06.wav", s.hat (0.2f), gg::Cat::openHat);     // rings ~0.9 s (much longer and it is a crash)
        add ("Mystery/Sound 07.wav", s.tom (120), gg::Cat::tom);
        add ("Mystery/Sound 08.wav", s.crash (2.6f), gg::Cat::crash);
        add ("Mystery/Sound 09.wav", s.rim(), gg::Cat::rim);
        add ("Mystery/Sound 10.wav", s.riser (2.5f), gg::Cat::fx);

        // a loop whose hits run together (no gaps to count) is still a loop when its name says so
        add ("Loops/BerserkTrap_Full_Drum_Loop_140_06_Am.wav", s.riser (5.0f), gg::Cat::loop);

        // vocals and instruments never go in a kit
        add ("Vocal - Loops/ChantsShouts_Adlibs_Dry_C#m_140_Hey.wav", s.riser (1.4f), gg::Cat::melodic);
        add ("Vocal - One Shots/ChantsShouts_Shouts_Saturated_Yo_3.wav", s.snare (300, 0.06f, 0.5f), gg::Cat::melodic);
        add ("Synth - Loops/BerserkTrap_Synth_Loop_15_150_Gm_Synth.wav", s.riser (2.7f), gg::Cat::melodic);
        {
            juce::AudioBuffer<float> note (2, (int) (s.sr * 2.5));
            for (int i = 0; i < note.getNumSamples(); ++i)
            {
                const float t = (float) (i / s.sr);
                const float v = (std::sin (juce::MathConstants<float>::twoPi * 330.0f * t) + 0.3f * std::sin (juce::MathConstants<float>::twoPi * 660.0f * t))
                              * 0.5f * std::exp (-t / 1.5f) * juce::jmin (1.0f, t / 0.01f);
                note.setSample (0, i, v);
                note.setSample (1, i, v);
            }
            add ("Mystery/Sound 11.wav", note, gg::Cat::melodic);     // a held instrument note, no name
        }
        return out;
    }

    //==============================================================================
    void testNames()
    {
        section ("Names");
        using namespace gg::analysis;
        struct C { const char* name; const char* folders; gg::Cat cat; };
        const C cases[] = {
            { "BD_Dusty_03", "", gg::Cat::kick },          { "Kick Hard 01", "", gg::Cat::kick },
            { "KickPunch", "", gg::Cat::kick },             { "808 Long G", "", gg::Cat::bass808 },
            { "SD Crack", "", gg::Cat::snare },             { "Snare_Top_3", "", gg::Cat::snare },
            { "OH Open 2", "", gg::Cat::openHat },          { "HH_Closed", "", gg::Cat::closedHat },
            { "Hi-Hat Open", "", gg::Cat::openHat },        { "Clap 3", "", gg::Cat::clap },
            { "Rimshot", "", gg::Cat::rim },                { "Side Stick 1", "", gg::Cat::rim },
            { "Ride Bell", "", gg::Cat::ride },             { "Crash 18", "", gg::Cat::crash },
            { "Floor Tom", "", gg::Cat::tom },              { "Shaker 2", "", gg::Cat::perc },
            { "Tambourine Hit", "", gg::Cat::perc },        { "Riser Up", "", gg::Cat::fx },
            { "Sound 12", "Kicks", gg::Cat::kick },         { "001", "Drums/Snares", gg::Cat::snare },
            { "808 Snare", "", gg::Cat::snare },            { "808 Clap", "", gg::Cat::clap },
            { "ChantsShouts_Chants2_Ambient_Gm_140_Hey", "", gg::Cat::melodic },  { "Amen06_CreamFilling_Keys_94bpm_Db_25", "", gg::Cat::melodic },
            { "BerserkTrap_Bass_Loop_01_140_E", "", gg::Cat::melodic },          { "Rhodes Chord Cm", "", gg::Cat::melodic },
            { "Hey 01", "Vocal - One Shots", gg::Cat::melodic },                 { "Vocal Snare 2", "", gg::Cat::snare },
            { "Synth Kick 3", "", gg::Cat::kick },                               { "Kick 1", "Synth Drums", gg::Cat::kick },
            { "Guitar Hit", "", gg::Cat::melodic },                              { "808 Synth Bass C", "", gg::Cat::bass808 },
        };
        for (auto& c : cases)
        {
            const auto g = guessFromName (c.name, c.folders);
            check (g.cat == c.cat, juce::String ("name '") + c.name + "' -> " + gg::catName (g.cat) + ", wanted " + gg::catName (c.cat));
        }
        const auto v = guessFromName ("BD Dusty Vinyl", "SP1200 Classics");
        check (v.vintage > 0.3f, "vintage words raise vintage");
        const auto o = guessFromName ("Kick", "Acoustic Live Drums/Ludwig");
        check (o.organic > 0.3f, "acoustic words raise live feel");
        check (gg::genreTagsForPath ("trap essentials vol 2/kicks/kick 1") & (1u << (int) gg::Genre::trap), "trap tag from path");
        check ((gg::genreTagsForPath ("trapeze/kick") & (1u << (int) gg::Genre::trap)) == 0, "no trap tag inside another word");
    }

    void testDescriptions()
    {
        section ("Descriptions and keys");
        check (gg::parseKey ("A minor") == 21, "parseKey A minor");
        check (gg::parseKey ("Am") == 21, "parseKey Am");
        check (gg::parseKey ("F#") == 6, "parseKey F#");
        check (gg::parseKey ("Bbm") == 22, "parseKey Bbm");
        check (gg::parseKey ("Eb major") == 3, "parseKey Eb major");
        check (gg::keyName (13) == "C#/Db Minor" && gg::keyName (10) == "A#/Bb Major" && gg::keyName (21) == "A Minor",
               "the KEY list names a black key by its sharp and its flat (C#/Db Minor)");
        bool roundTrip = true;
        juce::String missed;
        for (int k = 0; k < 24; ++k)
            if (gg::parseKey (gg::keyName (k)) != k) { roundTrip = false; missed << " " << gg::keyName (k); }
        check (roundTrip, "every key's name reads back as that key" + missed);
        check (gg::parseKey ("Db minor") == 13 && gg::parseKey ("Gb") == 6 && gg::parseKey ("Ebm") == 15 && gg::parseKey ("Ab major") == 8,
               "flats typed or picked: Db minor, Gb, Ebm, Ab major");
        check (gg::parseDescription ("dark trap in C#/Db minor, 140 bpm").key == 13, "a description with \"C#/Db minor\" in it");

        auto p = gg::parseDescription ("Dark 90s boom bap, punchy but warm, vinyl vibe, 88 BPM in A minor");
        check (p.hasGenre && p.genre == gg::Genre::boomBap, "boom bap genre");
        check (std::abs (p.bpm - 88) < 0.1, "88 BPM, got " + juce::String (p.bpm));
        check (p.key == 21, "A minor key, got " + juce::String (p.key));
        check (p.nudge[2] < 0, "dark lowers brightness");
        check (p.nudge[0] > 0 && p.nudge[1] > 0 && p.nudge[4] > 0, "punchy, warm, vinyl");

        p = gg::parseDescription ("Modern country rock, 108 BPM, driving electric guitars, powerful live drums with a little hip-hop influence");
        check (p.genre == gg::Genre::country, "country first, got " + gg::genreName (p.genre));
        check (p.secondaryGenre == (int) gg::Genre::boomBap, "hip-hop influence as flavour, got " + juce::String (p.secondaryGenre) + " [" + p.understood.joinIntoString (", ") + "]");
        check (p.feel == 1, "live drums -> live feel");
        check (std::abs (p.bpm - 108) < 0.1, "108 BPM");
        check (p.key < 0, "no key in that text (the word 'a' is not A major)");

        p = gg::parseDescription ("hard trap beat with 808 slides and risers, 140bpm, key of F# minor");
        check (p.genre == gg::Genre::trap && p.lowEnd == 1 && p.fx == 1, "trap + 808 + fx");
        check (std::abs (p.bpm - 140) < 0.1, "140bpm without a space");
        check (p.key == 18, "F# minor, got " + juce::String (p.key));

        // styles and eras
        {
            struct S { const char* text; gg::Genre genre; const char* style; int era; };
            const S cases[] = {
                { "90s g-funk", gg::Genre::boomBap, "hiphop.west", 3 },
                { "90's west coast with a talkbox", gg::Genre::boomBap, "hiphop.west", 3 },
                { "80s pop rock", gg::Genre::pop, "pop.rock", 2 },
                { "80s pop", gg::Genre::pop, "pop.synth", 2 },
                { "uk drill 142 bpm", gg::Genre::trap, "trap.ukdrill", -1 },
                { "modern country rap with 808s", gg::Genre::country, "country.rap", 6 },
                { "modern rap", gg::Genre::boomBap, nullptr, 6 },
                { "new country", gg::Genre::country, nullptr, 6 },
                { "a modern take on 90s boom bap", gg::Genre::boomBap, "hiphop.east", 3 },
                { "new york boom bap", gg::Genre::boomBap, "hiphop.east", -1 },
                { "new jack swing", gg::Genre::rnb, "rnb.newjack", -1 },
                { "70s classic rock", gg::Genre::rock, "rock.classic", 1 },
                { "dark 90s boom bap, punchy but warm", gg::Genre::boomBap, "hiphop.east", 3 },
                { "memphis phonk with cowbells", gg::Genre::boomBap, "hiphop.memphis", -1 },
                { "honky tonk shuffle", gg::Genre::country, "country.classic", -1 },
                { "90s r&b", gg::Genre::rnb, "rnb.newjack", 3 },
                { "deep house", gg::Genre::edm, "edm.house", -1 },
                { "dark alt R&B, 70 bpm", gg::Genre::rnb, "rnb.alt", -1 },
                { "trap", gg::Genre::trap, "trap", -1 },
            };
            for (auto& c : cases)
            {
                auto q = gg::parseDescription (c.text);
                const auto& st = gg::styleFor (q.genre, juce::jmax (0, q.subStyle));
                check (q.genre == c.genre && (c.style == nullptr || st.id == c.style) && q.era == c.era,
                       juce::String ("\"") + c.text + "\" -> " + gg::genreName (q.genre) + " / " + st.id + " / era " + juce::String (q.era)
                       + " (wanted " + (c.style != nullptr ? c.style : "any style") + ", era " + juce::String (c.era) + ")");
            }
            auto g = gg::parseDescription ("90s g-funk");
            check (g.secondaryGenre < 0, "g-funk isn't also R&B (funk)");
            gg::KitOptions any, eighties;
            eighties.era = 2;
            check (eighties.center().room > any.center().room + 0.1f && eighties.center().organic < any.center().organic, "80s: roomier, more drum machine");
        }

        // artists and songs
        {
            const auto problems = gg::referenceTableProblems();
            check (problems.isEmpty(), "reference table: " + problems.joinIntoString (" | "));
            check (gg::allReferences().size() > 250, "lots of artists and songs (" + juce::String ((int) gg::allReferences().size()) + ")");

            struct R { const char* text; gg::Genre genre; const char* style; int era; const char* lead; };
            const R cases[] = {
                { "like Dr. Dre",                      gg::Genre::boomBap,   "hiphop.west",       3, "west.knock" },
                { "Still D.R.E. vibe, 93 bpm",         gg::Genre::boomBap,   "hiphop.west",       3, "west.knock" },
                { "something like Dre's old stuff",    gg::Genre::boomBap,   "hiphop.west",       3, "west.knock" },
                { "80s Dr. Dre",                       gg::Genre::boomBap,   "hiphop.west",       2, "west.knock" },
                { "Dr. Dre but boom bap",              gg::Genre::boomBap,   "hiphop.east",       3, "" },
                { "Metro Boomin type beat",            gg::Genre::trap,      "trap.atlanta",      5, "atl.house" },
                { "dark Future type beat",             gg::Genre::trap,      "trap.atlanta",      5, "atl.house" },
                { "Pop Smoke",                         gg::Genre::trap,      "trap.nydrill",      6, "ny.brooklyn" },
                { "Daft Punk",                         gg::Genre::edm,       "edm.house",         3, "house.disco" },
                { "Bon Jovi drums",                    gg::Genre::rock,      "rock.hard",         2, "hard.arena" },
                { "Livin' on a Prayer",                gg::Genre::rock,      "rock.hard",         2, "hard.arena" },
                { "hard rock",                         gg::Genre::rock,      "rock.hard",        -1, "" },
                { "Morgan Wallen",                     gg::Genre::country,   "country.modern",    6, "mc.radio" },
                { "In the Air Tonight",                gg::Genre::pop,       "pop.synth",         2, "synth.gated" },
                { "Hillsong",                          gg::Genre::worship,   "worship.modern",    5, "mw.anthem" },
                { "Kirk Franklin",                     gg::Genre::worship,   "worship.gospel",    3, "gos.chops" },
                { "Mötley Crüe",                       gg::Genre::rock,      "rock.hard",         2, "hard.glam" },
                { "AC/DC",                             gg::Genre::rock,      "rock.hard",         1, "hard.crunch" },
            };
            for (auto& c : cases)
            {
                auto q = gg::parseDescription (juce::String::fromUTF8 (c.text));
                const auto& st = gg::styleFor (q.genre, juce::jmax (0, q.subStyle));
                const juce::String lead = q.lead >= 0 ? st.directions[(size_t) q.lead].id : juce::String();
                check (q.genre == c.genre && st.id == c.style && q.era == c.era && lead == c.lead,
                       juce::String ("\"") + juce::String::fromUTF8 (c.text) + "\" -> " + gg::genreName (q.genre) + " / " + st.id + " / era "
                       + juce::String (q.era) + " / kit 1 " + lead + " [" + q.understood.joinIntoString (", ") + "]");
            }

            // common words are only names with a cue
            for (auto* text : { "future bass drop", "punchy kick for a prince", "queens hip hop", "a common snare", "dmx drum machine" })
                check (gg::parseDescription (text).refs.empty(), juce::String ("no artist in \"") + text + "\"");
            check (gg::parseDescription ("future bass drop").genre == gg::Genre::edm, "future bass is still EDM");
            check (! gg::parseDescription ("like Prince").refs.empty(), "\"like Prince\" is an artist");

            // names don't count as genres or character words
            auto ps = gg::parseDescription ("Pop Smoke type beat");
            check (ps.secondaryGenre < 0 && ps.said.hasGenre == false, "Pop Smoke isn't Pop");
            auto bd = gg::parseDescription ("Big Daddy Kane");
            check (std::abs (bd.said.nudge[(size_t) 3]) < 1.0e-6f, "Big Daddy Kane isn't 'big'");

            // the genre you picked decides which take: Post Malone in Country, Trap by default
            auto pm = gg::parseDescription ("Post Malone");
            check (pm.genre == gg::Genre::trap, "Post Malone alone -> Trap");
            gg::resolveDescription (pm, (int) gg::Genre::country, true, false);
            check (pm.genre == gg::Genre::country && gg::styleFor (pm.genre, pm.subStyle).id == "country.modern" && pm.referenceInGenre,
                   "Post Malone with Country picked -> Modern Nashville");

            // an artist from another genre: their era and feel on your genre
            auto dr = gg::parseDescription ("like Dr. Dre");
            gg::resolveDescription (dr, (int) gg::Genre::rock, true, false);
            check (dr.genre == gg::Genre::rock && ! dr.referenceInGenre && dr.era == 3 && dr.secondaryGenre == (int) gg::Genre::boomBap
                   && gg::styleFor (dr.genre, dr.subStyle).id == "rock.alt" && dr.lead < 0,
                   "Dr. Dre on Rock -> 90s Alt rock with a little hip-hop [" + dr.understood.joinIntoString (", ") + "]");
            check (dr.understood.contains ("Dr. Dre feel"), "shows 'Dr. Dre feel'");

            // a genre typed in the text wins over the artist's own
            auto rk = gg::parseDescription ("Dr. Dre style rock song");
            check (rk.genre == gg::Genre::rock && ! rk.referenceInGenre, "typed Rock wins over Dr. Dre's genre");

            // picking the genre keeps a style you typed for it
            auto gf = gg::parseDescription ("90s g-funk");
            gg::resolveDescription (gf, (int) gg::Genre::boomBap, true, true);
            check (gg::styleFor (gf.genre, gf.subStyle).id == "hiphop.west" && ! gf.styleFromEra, "90s g-funk + Hip-Hop picked stays West Coast");

            // kit 1 is the artist's direction, the other three follow
            gg::KitOptions o;
            gg::applyDescription (gg::parseDescription ("like Dr. Dre"), o);
            check (o.leadDirection == gg::directionIndex (o.style(), "west.knock") && o.directionFor (0) == o.leadDirection, "kit 1 = Westside Knock");
            std::set<int> dirs;
            for (int i = 0; i < 4; ++i) dirs.insert (o.directionFor (i));
            check (dirs.size() == 4, "all four directions still used");
            check (o.character.punch > o.center().punch, "Dr. Dre: punchier than the style's center");
            check (gg::KitOptions::fromVar (o.toVar()).leadDirection == o.leadDirection, "kit-1 direction saved with the options");
        }

        check (gg::keyFromChords (juce::StringArray::fromTokens ("Am F C G", " ", "")) == 21, "Am F C G -> A minor");
        check (gg::keyFromChords (juce::StringArray::fromTokens ("C G Am F", " ", "")) == 0, "C G Am F -> C major");
        check (gg::keyFromChords (juce::StringArray::fromTokens ("Em7 Cmaj7 G D", " ", "")) == 16, "Em7 Cmaj7 G D -> E minor");

        // Key Compass song file
        auto f = testRoot().getChildFile ("kc/abc.kcsong");
        f.getParentDirectory().createDirectory();
        f.replaceWithText (R"(<?xml version="1.0"?><KeyCompassSong version="1.5.0" id="abc" name="My Song" modified="1700000000000" rev="0" dirty="1" deleted="0" device="PC"><SongMap name="My Song" keyOverride="-1" lastSetKey="-1" bpm="94"><Section name="Verse" bars="8" barsPerChord="1" chords="Dm Bb F C"/><Section name="Chorus" bars="8" barsPerChord="1" chords="Bb F C Dm"/></SongMap></KeyCompassSong>)");
        auto songs = gg::listKeyCompassSongs (f.getParentDirectory());
        check (songs.size() == 1, "one Key Compass song");
        if (! songs.empty())
        {
            check (songs[0].name == "My Song" && std::abs (songs[0].bpm - 94) < 0.1, "song name and BPM");
            check (songs[0].key == 14, "key from chords Dm Bb F C -> D minor, got " + gg::keyName (songs[0].key));
            check (songs[0].sections.size() == 2, "two sections");
        }

        // a song sent from Song Savant
        auto ss = testRoot().getChildFile ("ss/Back Roads.sssong");
        ss.getParentDirectory().createDirectory();
        ss.replaceWithText (R"({"app": "Song Savant", "format": 1, "version": "0.10.0", "name": "Back Roads",
            "description": "modern country like Morgan Wallen, warm", "genre": "country", "style": "country.modern", "era": 6,
            "key": 21, "bpm": 92, "sections": [{"name": "Intro", "bars": 4}, {"name": "Verse", "bars": 8}, {"name": "Chorus", "bars": 8}],
            "drums": "Nashville Kit", "sent": "2026-11-02T10:00:00.000Z"})");
        ss.getSiblingFile ("older.sssong").replaceWithText (R"({"app": "Song Savant", "name": "Older", "genre": "boombap", "key": 99, "bpm": 9000,
            "sent": "2026-10-01T10:00:00.000Z"})");
        ss.getSiblingFile ("not ours.sssong").replaceWithText (R"({"app": "Something Else", "name": "Nope"})");
        const auto ssSongs = gg::listSongSavantSongs (ss.getParentDirectory());
        check (ssSongs.size() == 2, "two Song Savant songs (one file isn't Song Savant's), got " + juce::String ((int) ssSongs.size()));
        if (ssSongs.size() == 2)
        {
            const auto& b = ssSongs[0];
            check (b.name == "Back Roads", "newest Song Savant song first");
            check (b.genre == (int) gg::Genre::country && b.styleId == "country.modern" && b.era == 6, "genre, style and era");
            check (b.key == 21 && std::abs (b.bpm - 92) < 0.1, "key and BPM");
            check (b.sections.size() == 3 && b.sections[1] == "Verse (8 bars)", "sections");
            check (b.summary() == "Country - Modern Nashville, A Minor, 92 BPM", "summary: " + b.summary());
            check (ssSongs[1].genre == (int) gg::Genre::boomBap && ssSongs[1].key == -1 && ssSongs[1].bpm == 0, "a bad key and tempo are ignored");
        }
    }

    //==============================================================================
    //==============================================================================
    // The Grabber Audio Cloud's drive rule: a SanDisk that's E: at home, D: on the laptop, unplugged, then F:
    void testDrives (const std::vector<Expected>& expected)
    {
        section ("The drive rule: sounds found by their drive, not its letter");
        const auto root = testRoot().getChildFile ("Drives");
        const auto e = root.getChildFile ("E"), d = root.getChildFile ("D"), f = root.getChildFile ("F");
        const auto pack = e.getChildFile ("Samples/Dusty Pack");
        pack.createDirectory();
        int copied = 0;
        for (auto& x : expected)
            if (copied < 3 && x.file.getParentDirectory().getFileName() != "Mystery" && gg::catIsKitSound (x.cat))
                if (x.file.copyFileTo (pack.getChildFile (x.file.getFileName()))) ++copied;
        ga::setHomeForTests (root.getChildFile ("Home"));
        auto plugIn = [] (const juce::File& at)
        {
            ga::setVolumesForTests ([at] { return std::vector<ga::Volume> { { "1A2B-3C4D", "SanDisk Extreme", at, false, true } }; });
            gg::drives::forget();
        };
        auto unplug = [] { ga::setVolumesForTests ([] { return std::vector<ga::Volume> {}; }); gg::drives::forget(); };
        auto setHome = [] (const juce::String& h)
        {
           #if JUCE_WINDOWS
            _putenv_s ("GG_TEST_HOME", h.toRawUTF8());
           #else
            setenv ("GG_TEST_HOME", h.toRawUTF8(), 1);
           #endif
        };
        const auto oldHome = juce::SystemStats::getEnvironmentVariable ("GG_TEST_HOME", {});
        setHome (root.getChildFile ("GGHome").getFullPathName());
        auto scan = [] (gg::Library& lib)
        {
            lib.startScan();
            for (int i = 0; i < 600 && lib.isScanning(); ++i) juce::Thread::sleep (50);
        };
        auto under = [] (const gg::Library& lib, const juce::File& folder)
        {
            int n = 0;
            for (auto& snd : *lib.getSounds()) if (juce::File (snd.path).isAChildOf (folder)) ++n;
            return n;
        };
        auto favourites = [] (const gg::Library& lib)
        {
            int n = 0;
            for (auto& snd : *lib.getSounds()) if (snd.rating == 1) ++n;
            return n;
        };

        plugIn (e);
        {
            juce::SharedResourcePointer<gg::Library> lib;
            lib->addSource (e.getChildFile ("Samples"), gg::Source::packs);
            for (int i = 0; i < 100 && ! lib->isScanning() && lib->getSounds()->empty(); ++i) juce::Thread::sleep (20);
            for (int i = 0; i < 600 && lib->isScanning(); ++i) juce::Thread::sleep (50);
            check (copied == 3 && under (*lib, e) == 3, "at home: the SanDisk (E:) has 3 sounds");
            if (! lib->getSounds()->empty()) lib->setRating (lib->getSounds()->front().path, 1);
            const auto src = lib->getSources();
            check (src.size() >= 1 && src.back().where == "vol|1A2B-3C4D|SanDisk Extreme|Samples", "the folder is kept by its drive: " + (src.empty() ? juce::String() : src.back().where));
        }
        e.moveFileTo (d);
        plugIn (d);
        {
            juce::SharedResourcePointer<gg::Library> lib;
            check (under (*lib, d) == 3 && favourites (*lib) == 1, "the same SanDisk as D: (the laptop, or another day): every sound and your favourite, nothing read again");
            scan (*lib);
            check (under (*lib, d) == 3 && favourites (*lib) == 1 && ! lib->getStatus().contains ("new"), "and a scan finds nothing new: " + lib->getStatus());
            check (! lib->getSources().empty() && lib->getSources().back().folder == d.getChildFile ("Samples"), "the folder is found on D:");
        }
        const auto gone = root.getChildFile ("Unplugged");
        d.moveFileTo (gone);
        unplug();
        {
            juce::SharedResourcePointer<gg::Library> lib;
            scan (*lib);
            const auto src = lib->getSources();
            check (lib->getSounds()->empty() && lib->countNotConnected() == 3 && lib->drivesNotConnected().contains ("SanDisk Extreme"),
                   "unplugged: its sounds are set aside, not removed (" + juce::String (lib->countNotConnected()) + ")");
            check (! src.empty() && ! src.back().connected && src.back().drive == "SanDisk Extreme", "the folder says its drive isn't plugged in");
            check (lib->getStatus().contains ("SanDisk Extreme"), "the LIBRARY says where they are: " + lib->getStatus());
        }
        gone.moveFileTo (f);
        plugIn (f);
        {
            juce::SharedResourcePointer<gg::Library> lib;
            check (under (*lib, f) == 3 && favourites (*lib) == 1 && lib->countNotConnected() == 0, "plugged in again as F:: every sound back, with your favourite");
            scan (*lib);
            check (under (*lib, f) == 3 && favourites (*lib) == 1 && ! lib->getStatus().contains ("new"), "nothing analysed again");
        }

        // a kit's sounds: found by their drive too
        {
            gg::SlotState st;
            st.path = f.getChildFile ("Samples/Dusty Pack").findChildFiles (juce::File::findFiles, false)[0].getFullPathName();
            const auto saved = st.toVar();
            check (saved.getProperty ("where", {}).toString().startsWith ("vol|1A2B-3C4D|SanDisk Extreme|Samples/Dusty Pack/"), "a kit keeps each sound's drive");
            const auto atF = st.path;
            f.moveFileTo (e);
            plugIn (e);
            const auto back = gg::SlotState::fromVar (saved);
            check (back.path == e.getChildFile ("Samples/Dusty Pack").getChildFile (juce::File (atF).getFileName()).getFullPathName(),
                   "a saved kit opened with the SanDisk on another letter finds its sounds: " + back.path);
            gg::AudioCache cache;
            check (cache.get (saved.getProperty ("where", {}).toString()) != nullptr, "a sound kept by its drive plays");
            unplug();
            const auto away = gg::SlotState::fromVar (saved);
            gg::AudioCache fresh;
            check (ga::isPortable (away.path) && fresh.get (away.path) == nullptr, "its drive not plugged in: the kit keeps the sound by its drive (silent until it's back)");
        }
        ga::setVolumesForTests (nullptr);
        ga::setHomeForTests ({});
        gg::drives::forget();
        setHome (oldHome);
    }

    gg::SoundListPtr scanLibrary (const std::vector<Expected>& expected)
    {
        section ("Analysis and classification");
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        int right = 0, anonRight = 0, anonTotal = 0;
        for (auto& e : expected)
        {
            gg::SoundInfo s;
            const auto folders = e.file.getParentDirectory().getRelativePathFrom (testRoot().getChildFile ("Library"));
            const bool ok = gg::analysis::analyzeFile (e.file, folders, fm, s);
            check (ok, "analyse " + e.file.getFileName());
            const bool anon = e.file.getParentDirectory().getFileName() == "Mystery";
            if (s.cat == e.cat) { ++right; if (anon) ++anonRight; }
            else std::cout << "  (" << e.file.getParentDirectory().getFileName() << "/" << e.file.getFileName() << " -> "
                           << gg::catName (s.cat) << ", wanted " << gg::catName (e.cat)
                           << "; cen " << (int) s.centroidHz << " decay " << (int) s.decayMs << " flat " << s.flatness
                           << " low " << s.subShare + s.lowShare << " high " << s.highShare << " pitch " << (int) s.pitchHz
                           << " conf " << s.pitchConf << " bursts " << s.burstCount << ")" << std::endl;
            if (anon) ++anonTotal;
        }
        std::cout << "  " << right << " / " << expected.size() << " right, anonymous " << anonRight << " / " << anonTotal << std::endl;
        check (right >= (int) expected.size() - 2, "classification: at most 2 wrong overall");
        check (anonRight >= anonTotal - 2, "audio-only classification: at most 2 wrong");

        // pitch
        ggtest::Synth syn;
        auto b = syn.bass808 (49.0f, 1.2f);
        gg::SoundInfo s808;
        gg::analysis::measure (b.getReadPointer (0), b.getNumSamples(), syn.sr, s808);
        check (std::abs (s808.midiPitch() - 31.0f) < 0.2f, "808 pitch G1 (31), got " + juce::String (s808.midiPitch(), 2));

        // 808s that drop from an octave up, or slide into the note, are tuned by the note they land on
        {
            auto make808 = [&] (float f0, float drop, float dropTau, float slideSt, float slideTime)
            {
                juce::AudioBuffer<float> buf (1, (int) (syn.sr * 1.4));
                double phase = 0;
                for (int i = 0; i < buf.getNumSamples(); ++i)
                {
                    const double t = i / syn.sr;
                    const double st = t < slideTime ? slideSt * (1.0 - t / slideTime) : 0.0;
                    const double f = f0 * (1.0 + drop * std::exp (-t / dropTau)) * std::pow (2.0, st / 12.0);
                    phase += 2.0 * juce::MathConstants<double>::pi * f / syn.sr;
                    const double env = std::exp (-t / 0.6) * juce::jmin (1.0, t / 0.002);
                    buf.setSample (0, i, (float) (std::tanh (std::sin (phase) * env * 1.8) * 0.85));
                }
                return buf;
            };
            struct Case { const char* what; float f0, drop, tau, slide, slideTime; };
            for (auto c : { Case { "punchy drop (+1 oct, 30 ms)", 41.2f, 1.0f, 0.03f, 0, 0 }, Case { "long drop (+1 oct, 60 ms)", 49.0f, 1.0f, 0.06f, 0, 0 },
                            Case { "slide in (+5, 120 ms)", 36.7f, 0, 0.02f, 5.0f, 0.12f }, Case { "big slide (+12, 200 ms)", 55.0f, 0, 0.02f, 12.0f, 0.2f } })
            {
                auto b = make808 (c.f0, c.drop, c.tau, c.slide, c.slideTime);
                gg::SoundInfo s;
                gg::analysis::measure (b.getReadPointer (0), b.getNumSamples(), syn.sr, s);
                const float want = 69.0f + 12.0f * std::log2 (c.f0 / 440.0f);
                check (std::abs (s.midiPitch() - want) < 0.3f, juce::String ("808 ") + c.what + ": tuned by its landing note (off by "
                       + juce::String (s.midiPitch() - want, 2) + " semitones)");
            }
        }

        // traits: the vintage pack reads as more vintage than the trap pack
        gg::SoundInfo dusty, clean;
        gg::analysis::analyzeFile (testRoot().getChildFile ("Library/Dusty Boom Bap/SD Dusty 1.wav"), "Dusty Boom Bap", fm, dusty);
        gg::analysis::analyzeFile (testRoot().getChildFile ("Library/Trap Essentials/Snares/Snare Crack.wav"), "Trap Essentials/Snares", fm, clean);
        check (dusty.traits.vintage > clean.traits.vintage + 0.15f, "dusty snare more vintage (" + juce::String (dusty.traits.vintage, 2) + " vs " + juce::String (clean.traits.vintage, 2) + ")");
        check (dusty.traits.bright < clean.traits.bright, "dusty snare darker");

        // the library memory: new measurements saved; an older memory is used until it's measured again
        {
            gg::SoundInfo a;
            a.path = "/x/kick.wav";
            a.ringMs = 321; a.pitchGlide = 4.5f; a.airFlatness = 0.25f; a.measureVersion = gg::SoundInfo::currentMeasure; a.decayMs = 100;
            juce::MemoryOutputStream out;
            a.write (out);
            gg::SoundInfo b;
            juce::MemoryInputStream in (out.getData(), out.getDataSize(), false);
            check (b.read (in, 4) && b.ringMs == 321.0f && b.pitchGlide == 4.5f && ! b.needsMeasure(), "new measurements saved and read back");
            gg::SoundInfo c;
            juce::MemoryInputStream in3 (out.getData(), out.getDataSize() - 13, false);     // the same sound in the version-3 layout
            check (c.read (in3, 3) && c.needsMeasure() && c.ringMs > 0, "a sound from an older library memory is measured again on the next scan");
        }

        // no key: the kick goes on the 808's note (or its fifth)
        {
            gg::SoundInfo k, b;
            k.pitchHz = 55.0f; k.pitchConf = 0.9f;                  // A1 (33)
            b.pitchHz = 41.2f * std::pow (2.0f, 0.3f / 12.0f); b.pitchConf = 0.9f;    // E1 (28) + 0.3
            const float t = gg::KitGenerator::kickTo808 (k, b);
            check (std::abs (k.midiPitch() + t - (b.midiPitch() + 12.0f - 5.0f)) < 0.02f || std::abs (k.midiPitch() + t - (b.midiPitch() + 7.0f)) < 0.02f,
                   "no key: kick tuned onto the 808's fifth (" + juce::String (t, 2) + " st)");
        }

        // ---- the Library class (background scan) ----
        section ("Library scan");
        auto lib = std::make_unique<gg::Library>();
        lib->addSource (testRoot().getChildFile ("Library"), gg::Source::packs);
        for (int i = 0; i < 400 && (lib->isScanning() || lib->getSounds()->empty()); ++i)
            juce::Thread::sleep (50);
        const auto sounds = lib->getSounds();
        check ((int) sounds->size() == (int) expected.size(), "scanned " + juce::String ((int) sounds->size()) + " of " + juce::String ((int) expected.size()));
        check (lib->getCacheFile().existsAsFile(), "cache written");

        // a second library (another plug-in window / the app) reads the cache without re-analysing
        auto lib2 = std::make_unique<gg::Library>();
        check (lib2->getSounds()->size() == sounds->size(), "cache read back");
        lib->setCategory (expected.front().file.getFullPathName(), gg::Cat::perc);
        check (lib->find (expected.front().file.getFullPathName())->cat == gg::Cat::perc, "user category sticks");
        lib->setCategory (expected.front().file.getFullPathName(), gg::Cat::kick);
        return lib->getSounds();
    }

    void testGenerator (gg::SoundListPtr sounds)
    {
        section ("Kit generator");
        gg::KitOptions o;
        o.genre = gg::Genre::boomBap;
        o.character = gg::genreCenter (o.genre);
        o.key = 21;            // A minor
        o.lowEnd = 1;          // with 808
        o.percCount = 2;
        o.fx = true;
        gg::KitGenerator gen (sounds, o);
        auto kits = gen.generateAll (7);
        check (kits.size() == 4, "four kits");
        for (auto& k : kits)
        {
            std::cout << "  " << k.name << ":";
            for (auto sl : { gg::Slot::kick, gg::Slot::snare, gg::Slot::closedHat, gg::Slot::bass808, gg::Slot::clap })
                std::cout << " " << gg::slotName (sl) << "=" << juce::File (k[sl].path).getFileNameWithoutExtension();
            std::cout << std::endl;
        }
        for (auto& k : kits)
        {
            check (! k[gg::Slot::kick].isEmpty() && ! k[gg::Slot::snare].isEmpty() && ! k[gg::Slot::closedHat].isEmpty(), k.name + ": kick, snare, hat");
            check (! k[gg::Slot::bass808].isEmpty(), k.name + ": 808");
            check (! k[gg::Slot::fx1].isEmpty(), k.name + ": fx");
            // every sound once
            juce::StringArray used;
            for (auto& s : k.slots) if (! s.isEmpty()) { check (! used.contains (s.path), k.name + ": no sound twice"); used.add (s.path); }
            // categories right
            for (int i = 0; i < gg::numSlots; ++i)
                if (! k.slots[(size_t) i].isEmpty())
                    check (gen.find (k.slots[(size_t) i].path)->cat == gg::slotCat ((gg::Slot) i), k.name + ": " + gg::slotName ((gg::Slot) i) + " has the right kind of sound");
        }
        // the four kits shouldn't all share the same kick and snare
        juce::StringArray kicks, snares;
        for (auto& k : kits) { kicks.addIfNotAlreadyThere (k[gg::Slot::kick].path); snares.addIfNotAlreadyThere (k[gg::Slot::snare].path); }
        check (kicks.size() >= 3, "kits use different kicks (" + juce::String (kicks.size()) + ")");
        check (snares.size() >= 3, "kits use different snares (" + juce::String (snares.size()) + ")");

        // Dusty Vinyl should lean on the dusty pack
        const auto& dusty = kits[1];      // "Dusty Hip-Hop"
        int dustyCount = 0;
        for (auto sl : { gg::Slot::kick, gg::Slot::snare, gg::Slot::closedHat })
            if (gen.find (dusty[sl].path)->pack == "Dusty Boom Bap") ++dustyCount;
        check (dustyCount >= 2, dusty.name + " picks the dusty pack (" + juce::String (dustyCount) + "/3)");

        // lock + regenerate
        auto locked = kits;
        locked[0][gg::Slot::kick].locked = true;
        const auto keptKick = locked[0][gg::Slot::kick].path;
        auto again = gen.generateAll (99, 0.2f, &locked);
        check (again[0][gg::Slot::kick].path == keptKick, "locked kick kept");

        // tune to key: the 808 lands on A
        const auto& k0 = kits[0];
        const auto* s808 = gen.find (k0[gg::Slot::bass808].path);
        if (s808 != nullptr)
        {
            const float tuned = s808->midiPitch() + k0[gg::Slot::bass808].autoTune;
            check (std::abs (tuned - std::round (tuned)) < 0.05f && ((int) std::round (tuned)) % 12 == 9,
                   "808 tuned to A (from " + juce::String (s808->midiPitch(), 2) + " by " + juce::String (k0[gg::Slot::bass808].autoTune, 2) + ")");
            // and it really sounds there: render it and measure
            auto audio = gg::renderSlotPreview (k0, gg::Slot::bass808, 44100.0);
            check (audio != nullptr && audio->getNumSamples() > 1000, "808 renders");
            if (audio != nullptr)
            {
                gg::SoundInfo m;
                gg::analysis::measure (audio->getReadPointer (0), audio->getNumSamples(), 44100.0, m);
                check (((int) std::round (m.midiPitch()) % 12) == 9, "rendered 808 measures as an A (" + juce::String (m.midiPitch(), 2) + ")");
            }
        }

        auto alts = gen.alternatives (k0, gg::Slot::snare, 5);
        check (alts.size() >= 3 && ! alts.contains (k0[gg::Slot::snare].path), "alternatives exclude the current snare");

        // a style + era: names and the style's directions
        {
            gg::KitOptions w;
            w.genre = gg::Genre::boomBap;
            w.subStyle = gg::styleIndex (w.genre, "hiphop.west");
            w.era = 3;
            w.character = w.center();
            gg::KitGenerator wg (sounds, w);
            auto wk = wg.generateAll (5);
            check (wk.size() == 4 && wk[0].name == "90s Westside Classic" && wk[0].styleId == "hiphop.west" && wk[0].era == 3,
                   "90s G-Funk kits are named and tagged (" + (wk.empty() ? juce::String() : wk[0].name) + ")");
            check (! wk[0][gg::Slot::bass808].isEmpty(), "G-Funk kits have an 808");
            for (auto& st : gg::stylesOf (gg::Genre::boomBap)) check (st.directions.size() == 4, st.name + " has 4 directions");

            gg::KitOptions d;
            gg::applyDescription (gg::parseDescription ("like Dr. Dre"), d);
            gg::KitGenerator dg (sounds, d);
            auto dk = dg.generateAll (5);
            check (dk.size() == 4 && dk[0].name == "90s Westside Knock" && dk[1].name == "90s Westside Classic",
                   "Dr. Dre: kit 1 is 90s Westside Knock (" + (dk.empty() ? juce::String() : dk[0].name + ", " + dk[1].name) + ")");
            std::set<juce::String> names;
            for (auto& k : dk) names.insert (k.name);
            check (names.size() == 4, "four different kit names");

            // fresh names on every build: from the style, what you typed, and each kit's character
            check (gg::nameWordsIn ("trap, westcoast, late night").joinIntoString ("|") == "Late Night|Westside", "place and mood words read from the description");
            for (auto desc : { "trap, westcoast", "dusty 90s boom bap", "rainy lofi", "worship", "like Dr. Dre", "metal", "country summer" })
            {
                gg::KitOptions no;
                gg::applyDescription (gg::parseDescription (desc), no);
                gg::KitGenerator ng (sounds, no);
                juce::StringArray all;
                std::set<juce::String> words;
                bool repeated = false;
                for (juce::uint32 sd : { 11u, 12u })
                {
                    auto nk = ng.generateAll (sd);
                    gg::nameKits (nk, desc, sd);
                    juce::StringArray these;
                    for (auto& k : nk)
                    {
                        these.add (k.name);
                        if (sd == 11u)
                            for (auto& w : juce::StringArray::fromTokens (k.name.toLowerCase(), " ", ""))
                                if (w.length() > 2 && ! words.insert (w).second) repeated = true;
                    }
                    std::cout << "  " << desc << ": " << these.joinIntoString (" / ") << std::endl;
                    all.addArray (these);
                }
                check (! repeated, juce::String (desc) + ": no word twice across the four names");
                check (all[0] != all[4] || all[1] != all[5], juce::String (desc) + ": a new build gets new names");
                if (juce::String (desc) == "trap, westcoast")
                    check (all[0].contains ("Westside"), "trap, westcoast: kit 1 is named for the west coast (" + all[0] + ")");
            }
        }
        for (int gi = 0; gi < gg::numGenres; ++gi)
            for (auto& st : gg::stylesOf ((gg::Genre) gi))
            {
                check (st.directions.size() == 4, st.id + ": 4 directions");
                for (auto& dir : st.directions) check (gg::grooveFor (dir.groove).id == dir.groove, st.id + ": groove " + dir.groove + " exists");
            }

        // rock: toms low -> high, no 808 by default
        gg::KitOptions r;
        r.genre = gg::Genre::rock;
        r.character = gg::genreCenter (r.genre);
        gg::KitGenerator rg (sounds, r);
        auto rk = rg.generate (0, 3, 0.0f, nullptr, {});
        check (rk[gg::Slot::bass808].isEmpty(), "rock: no 808 by default");
        const auto* lo = rg.find (rk[gg::Slot::tomLow].path);
        const auto* hi = rg.find (rk[gg::Slot::tomHigh].path);
        check (lo != nullptr && hi != nullptr && lo->pitchHz < hi->pitchHz, "rock: toms low to high");

        // kit file round trip
        auto v = gg::Kit::fromVar (juce::JSON::parse (juce::JSON::toString (kits[2].toVar())));
        check (v.name == kits[2].name && v[gg::Slot::snare].path == kits[2][gg::Slot::snare].path
                && v[gg::Slot::bass808].autoTune == kits[2][gg::Slot::bass808].autoTune, "kit saves and loads");

        // KIT SIZE: 23 and 32 sounds (a second sound of each kind, more percussion and FX)
        {
            check (gg::kitSlots (17).size() == 17 && gg::kitSlots (23).size() == 23 && gg::kitSlots (32).size() == 32
                   && gg::padCountFor (17) == 22 && gg::padCountFor (23) == 27 && gg::padCountFor (32) == 33 && gg::validKitSize (20) == 17,
                   "kit sizes: 17, 23 and 32 sounds on 22, 27 and 33 pads");
            bool layout = (int) gg::padLayout().size() == gg::numPads;
            for (int i = 0; i < gg::numPads; ++i) layout = layout && gg::padLayout()[(size_t) i].note == gg::firstPadNote + i;
            for (int size : { 17, 23, 32 })
                for (auto sl : gg::kitSlots (size))
                    layout = layout && gg::mainNoteForSlot (sl) >= gg::firstPadNote && gg::mainNoteForSlot (sl) - gg::firstPadNote < gg::padCountFor (size);
            juce::StringArray ids;
            for (int i = 0; i < gg::numSlots; ++i)
            {
                ids.addIfNotAlreadyThere (gg::slotId ((gg::Slot) i));
                layout = layout && gg::slotFromId (gg::slotId ((gg::Slot) i)) == (gg::Slot) i;
            }
            check (layout && ids.size() == gg::numSlots, "every size's sounds have a pad inside its files; slot ids unique");
            check (gg::mainNoteForSlot (gg::Slot::snare2) == 40 && gg::mainNoteForSlot (gg::Slot::tomLow2) == 41 && gg::mainNoteForSlot (gg::Slot::tomHigh2) == 48
                   && gg::mainNoteForSlot (gg::Slot::kick2) == 58 && gg::mainNoteForSlot (gg::Slot::fx3) == 62 && gg::mainNoteForSlot (gg::Slot::fx4) == 68
                   && gg::mainNoteForSlot (gg::Slot::snare) == 38 && gg::mainNoteForSlot (gg::Slot::tomLow) == 43,
                   "Snare 2 and the second toms on General MIDI's own pads, the rest from note 58 up");
            {
                gg::KitOptions ko;
                check (ko.kitSize == 17 && gg::KitOptions::fromVar (ko.toVar()).kitSize == 17, "KIT SIZE: 17 by default");
                ko.kitSize = 32;
                check (gg::KitOptions::fromVar (ko.toVar()).kitSize == 32 && ko.wantedPerc() == 4, "KIT SIZE 32: saved; AUTO percussion fills 4 pads");
                ko.kitSize = 23;
                check (ko.wantedPerc() == 3, "KIT SIZE 23: AUTO percussion fills 3 pads");
                ko.percCount = 1;
                check (ko.wantedPerc() == 1, "PERC still caps a bigger kit's percussion");
            }

            for (int size : { 23, 32 })
            {
                auto bo = o;                // boom bap, with 808, FX on
                bo.kitSize = size;
                bo.percCount = -1;
                gg::KitGenerator bg (sounds, bo);
                auto bk = bg.generateAll (11);
                const auto tag = "KIT SIZE " + juce::String (size) + ": ";
                bool sized = true, inside = true, once = true, kinds = true, seconds = true, extras = true, toms = true;
                for (auto& k : bk)
                {
                    sized = sized && k.size == size;
                    juce::StringArray used;
                    for (int i = 0; i < gg::numSlots; ++i)
                    {
                        const auto sl = (gg::Slot) i;
                        if (k[sl].isEmpty()) continue;
                        inside = inside && gg::slotInKit (sl, size);
                        once = once && ! used.contains (k[sl].path);
                        used.add (k[sl].path);
                        kinds = kinds && bg.find (k[sl].path)->cat == gg::slotCat (sl);
                    }
                    // a second sound wherever the library has two of the kind (the toms spread over their pads instead)
                    for (auto sl : gg::kitSlots (size))
                        if (gg::isSecondSound (sl) && gg::slotCat (sl) != gg::Cat::tom && ! k[gg::slotKind (sl)].isEmpty()
                            && bg.usableCount (gg::slotCat (sl)) >= 2)
                            seconds = seconds && ! k[sl].isEmpty();
                    if (bg.usableCount (gg::Cat::fx) >= (size == 32 ? 4 : 3))
                        extras = extras && ! k[size == 32 ? gg::Slot::fx4 : gg::Slot::fx3].isEmpty();
                    if (size == 32 && bg.usableCount (gg::Cat::perc) >= 4)
                        extras = extras && ! k[gg::Slot::perc4].isEmpty();
                    // the main toms fill first (General MIDI grooves use them most), the second toms only after
                    int mainToms = 0, allToms = 0;
                    for (auto sl : { gg::Slot::tomLow, gg::Slot::tomMid, gg::Slot::tomHigh, gg::Slot::tomLow2, gg::Slot::tomMid2, gg::Slot::tomHigh2 })
                        if (! k[sl].isEmpty()) { ++allToms; if (! gg::isSecondSound (sl)) ++mainToms; }
                    toms = toms && mainToms == juce::jmin (3, allToms);
                    // the kit's toms rise in pitch from the lowest pad up
                    float last = -1000;
                    for (auto sl : { gg::Slot::tomLow2, gg::Slot::tomLow, gg::Slot::tomMid2, gg::Slot::tomMid, gg::Slot::tomHigh2, gg::Slot::tomHigh })
                        if (gg::slotInKit (sl, size) && ! k[sl].isEmpty())
                            if (auto* t = bg.find (k[sl].path); t != nullptr && t->hasPitch())
                            {
                                toms = toms && t->midiPitch() >= last - 0.01f;
                                last = t->midiPitch();
                            }
                }
                std::cout << "  " << bk[0].name << " (" << size << "): kick 2 = " << juce::File (bk[0][gg::Slot::kick2].path).getFileNameWithoutExtension()
                          << ", snare 2 = " << juce::File (bk[0][gg::Slot::snare2].path).getFileNameWithoutExtension() << ", " << bk[0].numFilled() << " sounds" << std::endl;
                check (sized && inside, tag + "kits of that size, nothing outside it");
                check (once && kinds, tag + "every sound once, the right kind on every pad");
                check (seconds, tag + "a second kick, 808, snare, hat... wherever the library has two");
                check (extras, tag + "its extra FX and percussion pads filled");
                check (toms, tag + "the main toms first, all of them low to high across the tom pads");

                // saved and opened again: the size and the second sounds come back
                const auto back = gg::Kit::fromVar (juce::JSON::parse (juce::JSON::toString (bk[0].toVar())));
                check (back.size == size && back[gg::Slot::kick2].path == bk[0][gg::Slot::kick2].path && back.numFilled() == bk[0].numFilled(),
                       tag + "saved and loaded with its size and second sounds");

                // the player: the kit's own pads play, a smaller kit's don't
                auto pk = gg::buildPlayable (bk[0], 44100.0);
                check (pk->pads[(size_t) (gg::mainNoteForSlot (gg::Slot::kick2) - gg::firstPadNote)] != nullptr || bk[0][gg::Slot::kick2].isEmpty(),
                       tag + "Kick 2 plays on note 58");

                // a kit regenerated at 17: no leftovers on the pads it doesn't have, even locked ones
                auto lockedBig = bk[0];
                for (auto& st : lockedBig.slots) st.locked = ! st.isEmpty();
                auto so = bo;
                so.kitSize = 17;
                gg::KitGenerator sg (sounds, so);
                const auto small = sg.generate (0, 5, 0.0f, &lockedBig, {});
                bool leftovers = false;
                for (int i = 0; i < gg::numSlots; ++i)
                    if (! gg::slotInKit ((gg::Slot) i, 17) && ! small.slots[(size_t) i].isEmpty()) leftovers = true;
                check (small.size == 17 && ! leftovers && small[gg::Slot::kick].path == lockedBig[gg::Slot::kick].path,
                       tag + "made 17 again: locked sounds kept, nothing beyond its pads");
            }
            {
                // an older kit (no size) is a 17-sound kit; a stray second sound in its file is left out
                auto old = kits[0].toVar();
                if (auto* ob = old.getDynamicObject())
                {
                    ob->removeProperty ("size");
                    if (auto* sl = ob->getProperty ("slots").getDynamicObject()) sl->setProperty ("kick2", kits[0][gg::Slot::kick].toVar());
                }
                const auto ok = gg::Kit::fromVar (old);
                check (ok.size == 17 && ok[gg::Slot::kick2].isEmpty() && ok.numFilled() == kits[0].numFilled(), "an older kit opens as 17 sounds");
                // a 17-sound kit: Snare 2's pad plays the snare, a little quieter; note 58 (Kick 2, a bigger kit's) plays
                // the kick (1.0.37: a sound the kit hasn't got falls back), the very same sound as note 36
                auto pk = gg::buildPlayable (kits[0], 44100.0);
                const auto kick2 = pk->pads[(size_t) (58 - gg::firstPadNote)], kick = pk->pads[0];
                check (pk->pads[4] != nullptr && kick2 != nullptr && kick2 == kick && kits[0].padSound (gg::padLayout()[4]).slot == gg::Slot::snare,
                       "17 sounds: Snare 2's pad plays the snare, note 58 (Kick 2) plays the kick");
            }
        }

        // ---- export ----
        section ("Export");
        gg::ExportOptions eo;
        eo.destination = testRoot().getChildFile ("Exports");
        eo.grooveId = "boombap1";
        auto res = gg::exportKit (kits[0], eo);
        check (res.ok, "export ok " + res.error);
        check (res.padFiles.size() == 22 && kits[0].padCount() == 22, "22 pad files (a 17-sound kit)");
        check (res.bankFiles.isEmpty() && ! res.folder.getChildFile ("Song FX").exists(), "no Song FX: the export is exactly as before");

        // ---- the Song FX bank: notes 69 up, every kit, its own folder on export ----
        {
            using S = gg::Slot;
            bool layout = gg::bankSizeFor (17) == 4 && gg::bankSizeFor (23) == 6 && gg::bankSizeFor (32) == 8 && gg::numPads == 41;
            for (int i = 0; i < gg::numBankSlots; ++i)
            {
                const auto sl = gg::bankSlot (i);
                layout = layout && gg::isBankSlot (sl) && gg::bankIndex (sl) == i && gg::mainNoteForSlot (sl) == 69 + i
                         && gg::padForNote (69 + i)->slot == sl && gg::slotCat (sl) == gg::Cat::fx && gg::slotFromId (gg::slotId (sl)) == sl
                         && ! gg::slotInKit (sl, 32) && gg::slotInBank (sl, 32) == true && gg::slotInBank (sl, 17) == (i < 4);
            }
            check (layout && ! gg::isBankSlot (S::fx4) && gg::mainNoteForSlot (S::fx4) == 68, "Song FX pads: notes 69 to 76, 4 / 6 / 8 by kit size");

            auto k = kits[0];
            const auto fxFile = testRoot().getChildFile ("Library/Trap Essentials/FX/Riser Up.wav").getFullPathName();
            const auto fxFile2 = testRoot().getChildFile ("Mystery/Sound 10.wav").getFullPathName();
            k[S::sfx1].path = fxFile;
            k[S::sfx3].path = testRoot().getChildFile ("Library/Mystery/Sound 10.wav").getFullPathName();
            k[S::sfx6].path = fxFile;        // (past a 17-sound kit's 4: not played, not exported)
            (void) fxFile2;
            const auto again = gg::Kit::fromVar (k.toVar());
            check (again[S::sfx1].path == fxFile && again.bankUsed() == 3 && k.bankCount() == 4, "a kit keeps its Song FX when saved and opened");
            auto pk = gg::buildPlayable (k, 44100.0);
            check (pk->pads[33] != nullptr && pk->pads[34] == nullptr && pk->pads[35] != nullptr && pk->pads[38] == nullptr,
                   "Song FX play on notes 69 up, only the ones the kit's size has");
            auto er = gg::exportKit (k, eo);
            const auto bankDir = er.folder.getChildFile ("Song FX");
            const bool files = er.ok && er.padFiles.size() == 22 && er.bankFiles.size() == 3 && bankDir.getChildFile ("01 Song FX 1.wav").existsAsFile()
                               && bankDir.getChildFile ("02 Empty.wav").existsAsFile() && bankDir.getChildFile ("03 Song FX 3.wav").existsAsFile()
                               && ! bankDir.getChildFile ("04 Empty.wav").exists();
            const auto info = er.infoFile.loadFileAsString();
            check (files, "export: the kit's 22 files as before, the Song FX in their own folder (1 to the last used, gaps silent)");
            check (info.contains ("SONG FX") && info.contains ("Song FX/01 Song FX 1.wav") && info.contains ("Song FX: put Song FX 1 on note 69")
                   && ! info.contains ("**"), "Kit Info lists the Song FX and the step for them");
            // the MPC program names their pads (34 and up = notes 69 up)
            if (er.programFile.existsAsFile())
            {
                juce::MemoryBlock pgm;
                er.programFile.loadFileAsData (pgm);
                const auto* d = static_cast<const char*> (pgm.getData());
                check (juce::String::fromUTF8 (d + 24 + 33 * 164, 16).startsWith ("01 Song FX 1"), "the MPC program has the Song FX on its pads for notes 69 up");
            }
            // every DAW says where the Song FX go
            bool steps = true;
            for (const auto& daw : gg::dawGuides())
            {
                const auto withFx = gg::guideSteps (daw, 22, "22 FX 2", 3);
                const auto without = gg::guideSteps (daw, 22, "22 FX 2", 0);
                int fxSteps = 0;
                for (const auto& st : withFx) if (st.startsWith ("Song FX:") && (st.contains ("69") || st.contains (gg::dawNoteName (69, daw)))) ++fxSteps;
                steps = steps && withFx.size() == without.size() + 1 && fxSteps == 1 && ! without.joinIntoString (" ").contains ("Song FX");
                if (fxSteps != 1) std::cout << "  (" << daw.id << ": no Song FX step with its note)" << std::endl;
            }
            check (steps && gg::dawGuidesMarkdown().contains ("**Song FX** (when the kit has them)"), "every DAW's steps say where the Song FX files go");
            // a pattern with a Song FX hit goes out on note 69 and comes back on its row
            gg::Groove g = gg::grooveFor ("boombap1");
            g.hits.push_back ({ 7.0, S::sfx1, 1.0f });
            gg::sortHits (g.hits);
            const auto back = gg::grooveFromMidi (gg::grooveToMidi (g, g.bpm, g.swing, 2), "x.mid").groove;
            bool fxBack = false;
            for (const auto& h : back.hits) if (h.slot == S::sfx1 && std::abs (h.beat - 7.0) < 0.01) fxBack = true;
            check (fxBack, "a Song FX hit in a pattern: note 69 in the MIDI, its own row again when dropped back");
        }
        for (int i = 0; i < res.padFiles.size(); ++i)
            check (res.padFiles[i].getFileName().startsWith (juce::String (i + 1).paddedLeft ('0', 2) + " "), "file " + juce::String (i + 1) + " numbered");
        check (res.padFiles[0].getFileName() == "01 Kick.wav" && res.padFiles[2].getFileName() == "03 Snare.wav", "kick first, snare third");
        check (res.programFile.getSize() == gg::mpc::templateSize, "MPC program is 10756 bytes");
        {
            juce::MemoryBlock mb;
            res.programFile.loadFileAsData (mb);
            auto* d = static_cast<const juce::uint8*> (mb.getData());
            check (juce::String::fromUTF8 ((const char*) d + 4, 16) == "MPC1000 PGM 1.00", "MPC header");
            check (juce::String::fromUTF8 ((const char*) d + 24, 7) == "01 Kick", "pad 1 = 01 Kick");
            check (d[24 + 64 * 164] == 36 && d[24 + 64 * 164 + 2] == 38, "pad notes 36, 37, 38...");
            check (d[24 + 64 * 164 + 64 + 38] == 2, "note 38 -> pad 3");
        }
        juce::FileInputStream mis (res.midiFile);
        juce::MidiFile mf;
        check (mf.readFrom (mis) && mf.getNumTracks() == 1 && mf.getTrack (0)->getNumEvents() > 20, "groove MIDI readable");
        {
            // format 1, so Cubase doesn't split it into the notes and an empty "SysEx Data" track
            int exportType = -1, dragType = -1;
            juce::FileInputStream again (res.midiFile);
            juce::MidiFile a, b;
            a.readFrom (again, true, &exportType);
            const auto mb = gg::grooveToMidi (gg::grooveFor ("trap1"), 140, 0, 1);
            juce::MemoryInputStream dragged (mb, false);
            b.readFrom (dragged, true, &dragType);
            check (exportType == 1 && dragType == 1 && b.getNumTracks() == 1,
                   "pattern MIDI (DRAG MIDI and the export's Groove MIDI) is a one-track format 1 file, not format 0");
        }
        check (res.infoFile.loadFileAsString().contains ("LOAD INTO YOUR SAMPLER"), "kit info written (no DAW found: any sampler)");
        {
            // the loading steps and note names follow the DAW it's for
            auto forLive = eo;
            forLive.daw = "ableton";
            forLive.destination = testRoot().getChildFile ("ExportsLive");
            const auto info = gg::exportKit (kits[0], forLive).infoFile.loadFileAsString();
            check (info.contains ("LOAD INTO DRUM RACK (ABLETON LIVE)") && info.contains ("onto the C1 pad") && ! info.contains ("**"),
                   "kit info for Ableton: Drum Rack steps, no markdown");
            auto forFL = eo;
            forFL.daw = "fl";
            forFL.destination = testRoot().getChildFile ("ExportsFL");
            const auto flRes = gg::exportKit (kits[0], forFL);
            const auto flInfo = flRes.infoFile.loadFileAsString();
            const auto suffix = " - " + flRes.folder.getFileName() + ".wav";
            check (flInfo.contains ("\nC3   36   01 Kick" + suffix) && flInfo.contains ("FPC"), "kit info for FL Studio: note 36 is C3, FPC steps");
            bool allNamed = flRes.padFiles.size() == 22;
            for (int i = 0; i < flRes.padFiles.size(); ++i)
                if (! flRes.padFiles[i].getFileName().startsWith (juce::String (i + 1).paddedLeft ('0', 2) + " ") || ! flRes.padFiles[i].getFileName().endsWith (suffix))
                    allNamed = false;
            check (allNamed && flRes.padFiles[0].getFileName() == "01 Kick" + suffix, "FL Studio: every file carries the kit name (" + flRes.padFiles[0].getFileName() + ")");
            check (! flRes.programFile.existsAsFile() && flRes.folder.findChildFiles (juce::File::findFiles, false, "*.pgm").isEmpty(),
                   "FL Studio: no MPC program (it can't name files that long)");
            auto forCubase = eo;
            forCubase.daw = "cubase";
            forCubase.destination = testRoot().getChildFile ("ExportsCubase");
            const auto gaInfo = gg::exportKit (kits[0], forCubase).infoFile.loadFileAsString();
            check (gaInfo.contains ("LOAD INTO GROOVE AGENT SE") && gaInfo.contains ("lowest") && gaInfo.contains ("pad group 3")
                   && gaInfo.contains ("Files 13 to 22 land in pad group 4 (C2 to A2).") && ! gaInfo.contains ("Closed Hat 2"),
                   "kit info for Cubase: Groove Agent, the lowest drop icon, pad group 3, files 13 to 22 in group 4");

            // the bigger kits: every pad a file, the steps count them
            for (int size : { 23, 32 })
            {
                auto bo = gg::KitOptions();
                bo.genre = gg::Genre::boomBap;
                bo.character = gg::genreCenter (bo.genre);
                bo.lowEnd = 1;
                bo.fx = true;
                bo.kitSize = size;
                gg::KitGenerator bg (sounds, bo);
                const auto big = bg.generate (0, 21, 0.0f, nullptr, {});
                auto ce = forCubase;
                ce.destination = testRoot().getChildFile ("ExportsBig" + juce::String (size));
                const auto br = gg::exportKit (big, ce);
                const auto info = br.infoFile.loadFileAsString();
                const int n = gg::padCountFor (size);
                bool numbered = br.padFiles.size() == n;
                for (int i = 0; i < br.padFiles.size(); ++i)
                    numbered = numbered && br.padFiles[i].getFileName().startsWith (juce::String (i + 1).paddedLeft ('0', 2) + " ");
                // (an empty pad's file says so: the test library has only two FX)
                const auto lastSlot = size == 32 ? gg::Slot::fx4 : gg::Slot::fx3;
                const auto lastName = juce::String (n) + (big[lastSlot].isEmpty() ? " Empty.wav" : " " + gg::slotName (lastSlot) + ".wav");
                const bool names = br.padFiles.size() == n && ! big[gg::Slot::kick2].isEmpty() && br.padFiles[22].getFileName() == "23 Kick 2.wav"
                                   && br.padFiles[n - 1].getFileName() == lastName && br.padFiles[4].getFileName() == "05 Snare 2.wav";
                const bool steps = info.contains ("Drag all " + juce::String (n) + " files") && info.contains ("Closed Hat 2")
                                   && (size == 32 ? info.contains ("Files 13 to 28 land in pad group 4 (C2 to D#3) and files 29 to 33 in pad group 5 (E3 to G#3).")
                                                  : info.contains ("Files 13 to 27 land in pad group 4 (C2 to D3)."));
                juce::MemoryBlock mb;
                br.programFile.loadFileAsData (mb);
                const auto* d = static_cast<const juce::uint8*> (mb.getData());
                const bool mpc = mb.getSize() == (size_t) gg::mpc::templateSize && juce::String::fromUTF8 ((const char*) d + 24 + 22 * 164, 9) == "23 Kick 2"
                                 && d[24 + 64 * 164 + 22] == 58 && d[24 + 64 * 164 + 33] == 69 && d[24 + 64 * 164 + 64 + 58] == 22;
                check (br.ok && numbered && names, "KIT SIZE " + juce::String (size) + ": " + juce::String (n) + " files, 23 Kick 2 ... " + br.padFiles.getLast().getFileName());
                check (steps, "KIT SIZE " + juce::String (size) + ": Groove Agent's steps count the files and the second hats");
                check (mpc, "KIT SIZE " + juce::String (size) + ": the MPC program has the second sounds (23 Kick 2 on note 58)");
            }
            const auto& impact = gg::dawGuide ("studioone");
            check (gg::guideSteps (impact, 22, "22 FX 2").joinIntoString (" ").contains ("files 17 to 22 are in bank B")
                   && gg::guideSteps (impact, 33, "33 FX 4").joinIntoString (" ").contains ("files 17 to 32 are in bank B and file 33 in bank C"),
                   "Impact's banks follow the file count");
            // the DAWs where you pick the first pad yourself end their loading steps with the check: 01 Kick on C1
            bool checks = true;
            for (auto* id : { "cubase", "ableton", "studioone", "other" })
            {
                const auto& guide = gg::dawGuide (id);
                const auto& own = guide.steps;           // (the loading steps; Song FX and hats come after)
                const auto last = own.isEmpty() ? juce::String() : own[own.size() - 1];
                const bool has = last.startsWith ("Check:") && last.contains ("01 Kick") && gg::guideSteps (guide, 22, "22 FX 2").contains (last);
                if (! has) std::cout << "    (" << id << ": no check step)" << std::endl;
                checks = checks && has;
            }
            check (checks, "Groove Agent, Drum Rack, Impact and any other sampler: the loading steps end by checking 01 Kick sits on C1 (note 36)");
        }
        check (res.folder.getParentDirectory() == eo.destination.getChildFile (gg::genreFolderName (kits[0].genre)),
               "export lands in its genre folder (" + res.folder.getParentDirectory().getFileName() + ")");
        {
            auto flat = eo;
            flat.genreFolder = false;
            flat.destination = testRoot().getChildFile ("ExportsFlat");
            auto fr = gg::exportKit (kits[0], flat);
            check (fr.ok && fr.folder.getParentDirectory() == flat.destination, "genre folder off: straight into the export folder");
        }

        // saved kits: a folder per genre; older loose kits get filed; empty genre folders go away
        {
            auto rockKit = kits[0];
            rockKit.id = juce::Uuid().toString();
            rockKit.genre = gg::Genre::rock;
            rockKit.name = "Folder Test Rock";
            const auto saved = gg::kitstore::save (rockKit);
            check (saved.getParentDirectory() == gg::paths::kitsDir().getChildFile ("Rock"), "saved in Kits/Rock");

            auto loose = rockKit;
            loose.id = juce::Uuid().toString();
            loose.genre = gg::Genre::country;
            loose.name = "Loose Country";
            gg::paths::kitsDir().getChildFile ("Loose Country.ggkit").replaceWithText (juce::JSON::toString (loose.toVar()));
            bool foundLoose = false, foundRock = false;
            juce::File looseNow;
            for (auto& [file, kit] : gg::kitstore::listSaved())
            {
                if (kit.id == loose.id) { foundLoose = true; looseNow = file; }
                if (kit.id == rockKit.id) foundRock = true;
            }
            check (foundLoose && foundRock && looseNow.getParentDirectory().getFileName() == "Country"
                   && ! gg::paths::kitsDir().getChildFile ("Loose Country.ggkit").exists(), "an older loose kit is filed under Country");

            rockKit.genre = gg::Genre::pop;            // saved again in another genre: it moves
            const auto moved = gg::kitstore::save (rockKit);
            check (moved.getParentDirectory().getFileName() == "Pop" && ! saved.exists(), "re-saved kit moves to its new genre folder");
            check (! gg::paths::kitsDir().getChildFile ("Rock").exists(), "the empty Rock folder is gone");
            gg::kitstore::remove (moved);
            gg::kitstore::remove (looseNow);
            check (! gg::paths::kitsDir().getChildFile ("Country").exists(), "deleting the last kit removes its genre folder");
        }
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            std::unique_ptr<juce::AudioFormatReader> rd (fm.createReaderFor (res.padFiles[0]));
            check (rd != nullptr && rd->bitsPerSample == 24 && (int) rd->sampleRate == 44100 && rd->lengthInSamples > 1000, "kick WAV 24-bit 44.1k");
        }
    }

    void testCoach()
    {
        section ("Coach my beat");
        namespace co = gg::coach;
        // a style's own grooves: next to nothing to fix
        juce::StringArray noisy;
        int styles = 0, refFixes = 0;
        for (int gi = 0; gi < gg::numGenres; ++gi)
            for (int si = 0; si < (int) gg::stylesOf ((gg::Genre) gi).size(); ++si)
            {
                const auto& st = gg::stylesOf ((gg::Genre) gi)[(size_t) si];
                for (const auto* ref : gg::sauceGrooves (st))
                {
                    ++styles;
                    const auto rep = co::coachBeat (*ref, { (gg::Genre) gi, si, -1, st.bpm });
                    for (const auto& t : rep.fixes)
                    {
                        ++refFixes;
                        if (std::getenv ("GG_COACH_DEBUG") != nullptr) std::cout << "    " << st.id << " / " << ref->id << ": " << t.id << "  " << t.title << std::endl;
                        if (t.weight >= 20) noisy.add (st.id + "/" + ref->id + ":" + t.id);
                    }
                }
            }
        std::cout << "  " << refFixes << " tips over " << styles << " of the styles' own grooves" << std::endl;
        check (noisy.isEmpty(), "the styles' own grooves get no big fixes: " + noisy.joinIntoString (", "));

        const auto east = gg::styleIndex (gg::Genre::boomBap, "hiphop.east");
        const co::Context bbCtx { gg::Genre::boomBap, east, 3, 92 };
        const auto has = [] (const co::Report& r, const juce::String& id) -> const co::Tip*
        {
            for (auto& t : r.fixes) if (t.id == id) return &t;
            return nullptr;
        };
        const auto applied = [] (const gg::Groove& g, const co::Tip& t)
        {
            auto out = g;
            out.hits = t.fixHits;
            if (t.fixSwing >= 0) out.swing = t.fixSwing;
            return out;
        };
        const auto without = [] (gg::Groove g, std::initializer_list<gg::Slot> slots)
        {
            g.hits.erase (std::remove_if (g.hits.begin(), g.hits.end(), [&] (const gg::GrooveHit& h)
                          { return std::find (slots.begin(), slots.end(), h.slot) != slots.end(); }), g.hits.end());
            return g;
        };

        // a blank pad: lay down the style's skeleton
        {
            const auto blank = gg::grooveFor ("blank");
            const auto r = co::coachBeat (blank, bbCtx);
            const auto* t = has (r, "skeleton");
            check (t != nullptr && t->hasFix && r.ratings.size() == 4 && r.ratings[0].word == "Empty", "BLANK: start with the kick and the snare, with a TRY IT");
            if (t != nullptr)
            {
                const auto r2 = co::coachBeat (applied (blank, *t), bbCtx);
                check (has (r2, "skeleton") == nullptr && has (r2, "backbeat") == nullptr && has (r2, "kick.one") == nullptr,
                       "BLANK + TRY IT: a beat to build on (" + juce::String ((int) r2.fixes.size()) + " tips left)");
            }
        }
        // the snare off 2 and 4
        {
            auto g = without (gg::grooveFor ("boombap1"), { gg::Slot::snare, gg::Slot::clap });
            g.hits.push_back ({ 1.5, gg::Slot::snare, 1.0f });
            g.hits.push_back ({ 3.5, gg::Slot::snare, 1.0f });
            const auto r = co::coachBeat (g, bbCtx);
            const auto* t = has (r, "backbeat");
            check (t != nullptr && t->title == "Put the snare on 2 and 4." && t->why.contains ("steps 5 and 13") && t->hasFix,
                   "boom bap, snare off the backbeat: put it on 2 and 4 (and why)");
            if (t != nullptr) check (has (co::coachBeat (applied (g, *t), bbCtx), "backbeat") == nullptr, "TRY IT puts the snare on 2 and 4");
        }
        // trap: the clap on 2 and 4 instead of 3
        {
            const auto atl = gg::styleIndex (gg::Genre::trap, "trap.atlanta");
            const co::Context trapCtx { gg::Genre::trap, atl, 6, 140 };
            auto g = without (gg::grooveFor ("trap1"), { gg::Slot::snare, gg::Slot::clap });
            for (double b : { 1.0, 3.0, 5.0, 7.0 }) g.hits.push_back ({ b, gg::Slot::clap, 1.0f });
            const auto r = co::coachBeat (g, trapCtx);
            const auto* t = has (r, "halftime");
            check (t != nullptr && t->title.startsWith ("Move the clap to beat 3") && t->why.containsIgnoreCase ("half-time"), "trap, clap on 2 and 4: move it to beat 3");
            if (t != nullptr) check (has (co::coachBeat (applied (g, *t), trapCtx), "halftime") == nullptr, "TRY IT moves the clap to beat 3");
            auto swung = gg::grooveFor ("trap1");
            swung.swing = gg::maxSwing;
            const auto sr = co::coachBeat (swung, trapCtx);
            const auto* s = has (sr, "swing.less");
            check (s != nullptr && s->fixSwing >= 0 && gg::swingToPercent (s->fixSwing) <= 52, "trap at 66% swing: straighten it");
        }
        // boom bap played straight: swing it, into the SAUCE table's range
        {
            auto g = gg::grooveFor ("boombap1");
            g.swing = 0.0f;
            const auto sr = co::coachBeat (g, bbCtx);
            const auto* t = has (sr, "swing.more");
            const auto table = gg::sauceTable (gg::styleFor (gg::Genre::boomBap, east));
            check (t != nullptr && t->fixSwing > 0 && gg::swingToPercent (t->fixSwing) >= table.swingLo && gg::swingToPercent (t->fixSwing) <= table.swingHi
                   && t->why.contains (juce::String (table.swingLo) + " to " + juce::String (table.swingHi) + "%"),
                   "boom bap played straight: swing it into " + juce::String (table.swingLo) + "-" + juce::String (table.swingHi) + "% (from SAUCE's table)");
        }
        // bar 2 a copy of bar 1
        {
            auto g = gg::grooveFor ("boombap1");
            std::vector<gg::GrooveHit> hits;
            for (auto& h : g.hits) if (h.beat < 4.0) { hits.push_back (h); hits.push_back ({ h.beat + 4.0, h.slot, h.velocity }); }
            g.hits = hits;
            const auto br = co::coachBeat (g, bbCtx);
            const auto* t = has (br, "bar2");
            check (t != nullptr && t->hasFix, "the same two bars: change something in bar 2");
            if (t != nullptr) check (has (co::coachBeat (applied (g, *t), bbCtx), "bar2") == nullptr, "TRY IT changes bar 2");
        }
        // house: the kick on every beat
        {
            const auto house = gg::styleIndex (gg::Genre::edm, "edm.house");
            const co::Context hCtx { gg::Genre::edm, house, -1, 124 };
            const auto* ref = gg::sauceGrooves (gg::styleFor (gg::Genre::edm, house)).front();
            auto g = *ref;
            g.hits = gg::withStep (g, gg::Slot::kick, 4, 0, 0);
            const auto hr = co::coachBeat (g, hCtx);
            const auto* t = has (hr, "kick.floor");
            check (house > 0 && t != nullptr && t->steps.size() >= 1 && t->steps[0].step == 4, "house, a kick missing: keep the kick on every beat (step 5 lit)");
        }
        // ON PURPOSE: the tip stays away, and doesn't count against the rating
        {
            auto g = gg::grooveFor ("boombap1");
            g.swing = 0.0f;
            const auto before = co::coachBeat (g, bbCtx);
            const auto after = co::coachBeat (g, bbCtx, { "swing.more" });
            check (has (after, "swing.more") == nullptr && after.onPurpose == 1 && after.ratings[1].score > before.ratings[1].score,
                   "ON PURPOSE: the swing tip is gone, and Feel goes up (" + juce::String (before.ratings[1].score) + " -> " + juce::String (after.ratings[1].score) + ")");
        }

        if (std::getenv ("GG_COACH_DEBUG") != nullptr)
        {
            const auto show = [] (const co::Report& r)
            {
                std::cout << "  -- " << r.coachedAs << std::endl;
                for (auto& rt : r.ratings) std::cout << "     " << rt.name << ": " << rt.score << " " << rt.word << std::endl;
                for (auto& t : r.fixes) std::cout << "     * " << t.title << (t.hasFix ? "  [TRY IT]" : "") << "\n       " << t.why << std::endl;
                for (auto& t : r.working) std::cout << "     + " << t.title << "\n       " << t.why << std::endl;
            };
            auto g = without (gg::grooveFor ("boombap1"), { gg::Slot::snare });
            g.swing = 0;
            g.hits.push_back ({ 1.25, gg::Slot::snare, 1.0f });
            show (co::coachBeat (g, bbCtx));
            const auto atl = gg::styleIndex (gg::Genre::trap, "trap.atlanta");
            auto t = without (gg::grooveFor ("trap1"), { gg::Slot::bass808 });
            for (auto& h : t.hits) if (h.slot == gg::Slot::closedHat) h.velocity = 1.0f;
            show (co::coachBeat (t, { gg::Genre::trap, atl, 6, 100 }));
            auto c = gg::grooveFor ("country1");
            for (int st = 0; st < 32; st += 2) c.hits = gg::withStep (c, gg::Slot::kick, st, 1, 1.0f);
            show (co::coachBeat (c, { gg::Genre::country, gg::styleIndex (gg::Genre::country, "country.modern"), 6, 112 }));
        }

        // every style's grooves, broken the usual ways: every TRY IT fixes its own tip, and every tip reads right
        {
            juce::StringArray notFixed, badText;
            int tried = 0;
            const auto hatsFlat = [] (gg::Groove g) { for (auto& h : g.hits) if (h.slot == gg::Slot::closedHat) h.velocity = 1.0f; return g; };
            const auto busyKick = [] (gg::Groove g) { for (int st = 0; st < g.bars * 16; st += 2) g.hits = gg::withStep (g, gg::Slot::kick, st, 1, 1.0f); return g; };
            const auto sameBars = [] (gg::Groove g)
            {
                std::vector<gg::GrooveHit> hits;
                for (auto& h : g.hits) if (h.beat < 4.0) for (int b = 0; b < g.bars; ++b) hits.push_back ({ h.beat + 4.0 * b, h.slot, h.velocity });
                g.hits = hits;
                return g;
            };
            const auto offKick808 = [] (gg::Groove g) { for (int st = 1; st < g.bars * 16; st += 4) g.hits = gg::withStep (g, gg::Slot::bass808, st, 1, 1.0f); return g; };
            for (int gi = 0; gi < gg::numGenres; ++gi)
                for (int si = 0; si < (int) gg::stylesOf ((gg::Genre) gi).size(); ++si)
                {
                    const auto& st = gg::stylesOf ((gg::Genre) gi)[(size_t) si];
                    const co::Context ctx { (gg::Genre) gi, si, -1, st.bpm };
                    for (const auto* ref : gg::sauceGrooves (st))
                    {
                        auto straight = *ref; straight.swing = 0.0f;
                        auto swung = *ref; swung.swing = gg::maxSwing;
                        std::vector<gg::Groove> broken { without (*ref, { gg::Slot::snare, gg::Slot::clap, gg::Slot::rim }),
                                                         without (*ref, { gg::Slot::closedHat }), without (*ref, { gg::Slot::kick }),
                                                         hatsFlat (*ref), busyKick (*ref), sameBars (*ref), offKick808 (*ref), straight, swung,
                                                         gg::grooveFor ("blank") };
                        for (const auto& b : broken)
                        {
                            const auto r = co::coachBeat (b, ctx);
                            for (const auto* list : { &r.fixes, &r.working })
                                for (const auto& t : *list)
                                {
                                    bool clean = t.title.isNotEmpty() && t.why.isNotEmpty() && t.title.endsWithChar ('.') && t.why.endsWithChar ('.');
                                    for (auto c : t.title + t.why) if (c > 126 || c < 32) clean = false;
                                    for (auto* w : { "damn", "hell ", "shit", "fuck", "gang", "kill" }) if ((t.title + t.why).containsIgnoreCase (w)) clean = false;
                                    if (! clean) badText.addIfNotAlreadyThere (st.id + ":" + t.id + " \"" + t.title + "\"");
                                }
                            for (const auto& t : r.fixes)
                            {
                                if (! t.hasFix) continue;
                                ++tried;
                                if (has (co::coachBeat (applied (b, t), ctx), t.id) != nullptr) notFixed.addIfNotAlreadyThere (st.id + "/" + ref->id + ":" + t.id);
                            }
                        }
                    }
                }
            std::cout << "  " << tried << " TRY ITs tried" << std::endl;
            check (notFixed.isEmpty(), "every TRY IT fixes its own tip: " + notFixed.joinIntoString (", "));
            check (badText.isEmpty(), "every tip: a direct line and why, plain and clean: " + badText.joinIntoString (", "));
        }
    }

    //==============================================================================
    void testFx()
    {
        section ("FX");
        using T = gg::fx::Type;
        // ---- names ----
        struct N { const char* file; const char* folders; T want; };
        const N names[] = {
            { "Riser 4 Bars 128", "FX Pack/Risers", T::riser }, { "Long Uplifter 02", "", T::riser },
            { "Rev Cymbal 1", "", T::reverseCymbal }, { "Reverse Crash Long", "Transitions", T::reverseCymbal },
            { "Reversed Snare", "", T::swell }, { "Snare Swell", "", T::swell },
            { "Cinematic Impact 3", "", T::impact }, { "Sub Drop G", "", T::subDrop }, { "808 Boom", "FX", T::subDrop },
            { "Downlifter White", "", T::downlifter }, { "Noise Sweep Up", "", T::riser }, { "Filter Sweep", "", T::sweep },
            { "Whoosh Fast", "", T::whoosh }, { "Tape Stop 02", "", T::tapeStop }, { "Vinyl Stop", "", T::tapeStop },
            { "DJ Rewind", "", T::rewind }, { "Spinback 1", "", T::rewind }, { "Vinyl Crackle Loop", "", T::crackle },
            { "Dust", "Textures", T::crackle }, { "Room Tone", "", T::noise }, { "Scratch Chirp 3", "", T::scratch },
            { "Zap 01", "", T::zap }, { "Laser Pew", "", T::laser }, { "UI Blip", "", T::blip }, { "Glitch Stutter 4", "", T::glitch },
            { "Air Horn", "", T::horn }, { "Dub Siren", "", T::horn }, { "Untitled 4", "Downloads", T::count },
            { "FX 12", "Transitions", T::count }, { "01", "Risers", T::riser },
        };
        int nameRight = 0;
        for (const auto& n : names)
        {
            const auto got = gg::fx::fromName (n.file, n.folders);
            if (got == n.want) ++nameRight;
            else std::cout << "  (name \"" << n.file << "\" -> " << (got == T::count ? juce::String ("none") : gg::fx::typeName (got))
                           << ", wanted " << (n.want == T::count ? juce::String ("none") : gg::fx::typeName (n.want)) << ")" << std::endl;
        }
        check (nameRight == (int) (sizeof (names) / sizeof (names[0])), "FX types from names (" + juce::String (nameRight) + " right)");

        // ---- the sound alone ----
        ggtest::Synth syn;
        struct A { const char* what; juce::AudioBuffer<float> audio; T want; };
        std::vector<A> sounds;
        sounds.push_back ({ "riser", syn.riser (3.0f), T::riser });
        sounds.push_back ({ "long riser", syn.riser (8.0f), T::riser });
        sounds.push_back ({ "reverse cymbal", syn.reverseCymbal (2.0f), T::reverseCymbal });
        sounds.push_back ({ "swell", syn.swell (0.8f), T::swell });
        sounds.push_back ({ "impact", syn.impact (2.5f), T::impact });
        sounds.push_back ({ "sub drop", syn.subDrop (1.8f), T::subDrop });
        sounds.push_back ({ "downlifter", syn.downlifter (2.5f), T::downlifter });
        sounds.push_back ({ "whoosh", syn.whoosh (1.2f), T::whoosh });
        sounds.push_back ({ "tape stop", syn.tapeStop (1.2f), T::tapeStop });
        sounds.push_back ({ "crackle", syn.crackle (4.0f), T::crackle });
        sounds.push_back ({ "noise bed", syn.noiseBed (4.0f), T::noise });
        sounds.push_back ({ "scratch", syn.scratch (1.0f), T::scratch });
        sounds.push_back ({ "zap", syn.zap (0.25f), T::zap });
        sounds.push_back ({ "laser", syn.laser (0.4f), T::laser });
        sounds.push_back ({ "blip", syn.blip (0.12f), T::blip });
        sounds.push_back ({ "glitch", syn.glitch (1.2f), T::glitch });
        sounds.push_back ({ "horn", syn.horn (1.4f), T::horn });
        int audioRight = 0;
        for (auto& a : sounds)
        {
            const auto sh = gg::fx::measureShape (a.audio.getReadPointer (0), a.audio.getNumSamples(), syn.sr);
            const auto got = gg::fx::fromShape (sh, {});
            if (got == a.want) { ++audioRight; continue; }
            std::cout << "  (" << a.what << " -> " << gg::fx::typeName (got) << ": dur " << sh.duration << " peak " << sh.peakPos
                      << " start " << sh.startRelDb << " end " << sh.endRelDb << " hold " << sh.holdPos << " bright " << sh.brightTrend
                      << " (" << (int) sh.brightHz << " Hz) pitch " << sh.pitchShare << " " << (int) sh.pitchHz << " Hz " << sh.pitchTrend
                      << " st, wobble " << sh.wobble << " clicks " << sh.clicks << " gaps " << sh.gaps << " steady " << sh.steadyDb
                      << " low " << sh.lowShare << ")" << std::endl;
        }
        std::cout << "  " << audioRight << " / " << sounds.size() << " FX told apart by their sound" << std::endl;
        check (audioRight >= (int) sounds.size() - 1, "FX types from the sound alone (at most one wrong)");

        // ---- every type: a name, a tip, a fit; clean, plain words ----
        bool covered = true, clean = true;
        const juce::StringArray banned { "damn", "hell", "shit", "fuck", "bitch", "ass" };
        for (int i = 0; i < gg::fx::numTypes; ++i)
        {
            const auto t = (T) i;
            const auto text = gg::fx::tip (t);
            covered = covered && gg::fx::typeName (t).isNotEmpty() && text.length() > 80 && gg::fx::typeFromId (gg::fx::typeId (t)) == t
                      && gg::fx::bestFor (t).isNotEmpty();
            for (auto& w : juce::StringArray::fromTokens (text.toLowerCase(), " .,;:()\"'-", ""))
                if (banned.contains (w)) clean = false;
            for (auto c : text) if (c > 126) clean = false;
        }
        check (covered && gg::fx::tipKeys().size() == gg::fx::numTypes, "every FX type has its tip (Resources/Fx.md), name and fit");
        check (clean, "FX tips are clean, plain ASCII");
        const auto riserTrap = gg::fx::fitFor (T::riser, gg::Genre::edm, 6);
        const auto scratchBoomBap = gg::fx::fitFor (T::scratch, gg::Genre::boomBap, 3);
        const auto crackleCountry60 = gg::fx::fitFor (T::subDrop, gg::Genre::country, 0);
        check (riserTrap.level == 2 && scratchBoomBap.level == 2 && crackleCountry60.level == 0 && crackleCountry60.why.contains ("Country"),
               "fit: a riser in EDM today and a scratch in 90s boom bap are great, a sub drop in 60s country unusual");

        // ---- bars and where it goes ----
        check (std::abs (gg::fx::barsAt (5.454545, 88.0) - 2.0) < 0.001, "an FX's length in bars at the song's tempo");
        {
            const auto p = gg::fx::place (T::riser, 60.0 / 88.0 * 6.0, 0, 88.0);       // a riser 6 beats long
            const auto h = gg::fx::place (T::impact, 2.0, 0.01, 88.0);
            const auto w = gg::fx::place (T::whoosh, 1.0, 0.5, 120.0);                  // peaks at beat 1
            check (std::abs (p.startBeat + 6.0 - p.downbeat) < 1.0e-6 && std::fmod (p.downbeat, 4.0) == 0 && p.startBeat >= 4.0
                   && h.startBeat == 4.0 && h.downbeat == 4.0 && std::abs (w.startBeat + 1.0 - w.downbeat) < 1.0e-6 && std::fmod (w.downbeat, 4.0) == 0,
                   "in time: a riser ends on a downbeat, an impact starts on one, a whoosh peaks on one");
        }

        // ---- FIT: so many bars at the song's tempo; a build-up's end on the bar line ----
        {
            const double sr = syn.sr, bpm = 120.0, bar = 2.0;      // (a bar at 120 BPM: 2 s)
            auto at = [sr] (const juce::AudioBuffer<float>& b, int anchor) { return gg::render::anchorSample (b, anchor) / sr; };
            auto longRiser = syn.riser (3.0f);
            gg::render::fitTo (longRiser, sr, bar, 0, true);
            auto shortRiser = syn.riser (1.2f);
            const double factor = gg::render::fitTo (shortRiser, sr, bar, 0, true);
            auto tooShortHit = syn.impact (1.0f);
            const int hitBefore = tooShortHit.getNumSamples();
            gg::render::fitTo (tooShortHit, sr, bar, 2, false);
            auto longHit = syn.impact (3.5f);
            gg::render::fitTo (longHit, sr, bar, 2, false);
            auto whoosh = syn.whoosh (1.2f);
            gg::render::fitTo (whoosh, sr, bar, 1, true);
            const bool landed = std::abs (at (longRiser, 0) - bar) < 0.002 && std::abs (at (shortRiser, 0) - bar) < 0.002 && factor > 1.5
                                && tooShortHit.getNumSamples() == hitBefore && std::abs (longHit.getNumSamples() / sr - bar) < 0.002
                                && std::abs (at (whoosh, 1) - bar) < 0.01;
            check (landed, "FIT: a riser too long is trimmed and one too short stretched so its end is on the bar; a hit is cut to the bar; "
                           "a whoosh peaks on it (" + juce::String (at (longRiser, 0), 3) + " " + juce::String (at (shortRiser, 0), 3) + " x"
                           + juce::String (factor, 2) + " " + juce::String (at (whoosh, 1), 3) + ")");
            // a stretch keeps the pitch: a steady 1046 Hz tone, twice as long, is still 1046 Hz
            juce::AudioBuffer<float> tone = syn.horn (0.8f);
            const auto before = gg::fx::measureShape (tone.getReadPointer (0), tone.getNumSamples(), sr);
            gg::render::fitTo (tone, sr, 1.6, 2, true);
            const auto after = gg::fx::measureShape (tone.getReadPointer (0), tone.getNumSamples(), sr);
            check (std::abs (tone.getNumSamples() / sr - 1.6) < 0.01 && std::abs (12.0 * std::log2 (after.pitchHz / before.pitchHz)) < 0.3,
                   "FIT: a stretch keeps the pitch (" + juce::String (before.pitchHz, 1) + " Hz -> " + juce::String (after.pitchHz, 1) + " Hz)");
            // tuning to the key: a held note to the nearest note of the scale, a boom to the root; noise and slides not at all
            gg::fx::Shape held;
            held.valid = true; held.pitchShare = 1.0f; held.pitchHz = 466.16f;          // A#4
            gg::fx::Shape boom = held;
            boom.pitchHz = 55.0f;                                                     // A1
            gg::fx::Shape slide = held;
            slide.pitchTrend = -14.0f;
            const float horn = gg::fx::keyTune (held, T::horn, 21);                  // A minor: A or B, a semitone away
            check (std::abs (std::abs (horn) - 1.0f) < 0.02f && gg::fx::keyTune (boom, T::subDrop, 21) == 0.0f
                   && std::abs (gg::fx::keyTune (boom, T::subDrop, 0) - 3.0f) < 0.02f && gg::fx::keyTune (slide, T::laser, 21) == 0.0f
                   && gg::fx::keyTune (held, T::horn, -1) == 0.0f,
                   "tune to key: a held note to the scale, a boom to the root (A to C: +3), a slide and no key: none");
            // the fit is kept with a pad
            gg::SlotState st;
            st.path = "x.wav"; st.fitBars = 2; st.fitAnchor = 1; st.fitStretch = false;
            const auto back = gg::SlotState::fromVar (st.toVar());
            check (back.fitBars == 2 && back.fitAnchor == 1 && ! back.fitStretch && back.sameSound (st), "a pad keeps its FIT");
            const auto rs = gg::fx::fitSettings (T::riser), im = gg::fx::fitSettings (T::impact), wh = gg::fx::fitSettings (T::whoosh);
            check (rs.anchor == 0 && rs.stretch && im.anchor == 2 && ! im.stretch && wh.anchor == 1, "FIT per kind: a riser's end, an impact's start, a whoosh's peak");
        }

        // ---- a long riser with no name to go by is an effect, not a loop; the catalog types the library's FX ----
        {
            const auto dir = testRoot().getChildFile ("FX Test");
            dir.deleteRecursively();
            ggtest::Synth::write (dir.getChildFile ("Downloads/Untitled 21.wav"), syn.riser (14.0f), syn.sr);
            ggtest::Synth::write (dir.getChildFile ("Risers/Up 01.wav"), syn.riser (3.0f), syn.sr);
            ggtest::Synth::write (dir.getChildFile ("Downloads/Untitled 22.wav"), syn.tapeStop (1.2f), syn.sr);
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            auto list = std::make_shared<gg::SoundList>();
            for (const auto& [rel, folders] : { std::pair<const char*, const char*> { "Downloads/Untitled 21.wav", "FX Test/Downloads" },
                                                 { "Risers/Up 01.wav", "FX Test/Risers" }, { "Downloads/Untitled 22.wav", "FX Test/Downloads" } })
            {
                gg::SoundInfo si;
                if (gg::analysis::analyzeFile (dir.getChildFile (rel), folders, fm, si))
                {
                    si.cat = gg::Cat::fx;        // (as the library has them: the catalog only looks at FX)
                    list->push_back (si);
                }
            }
            gg::SoundInfo longOne;
            gg::analysis::analyzeFile (dir.getChildFile ("Downloads/Untitled 21.wav"), "FX Test/Downloads", fm, longOne);
            check (longOne.cat == gg::Cat::fx, "a 14-second riser with no name is an effect, not a loop (got " + gg::catName (longOne.cat) + ")");
            gg::fx::Catalog catalog;
            catalog.update (list);
            catalog.waitUntilDone (20000);
            bool typed = list->size() == 3;
            for (const auto& si : *list)
            {
                const auto item = catalog.get (si);
                const auto want = si.path.contains ("22") ? T::tapeStop : T::riser;
                typed = typed && item.analysed && item.type == want;
                if (item.type != want) std::cout << "  (" << si.fileName() << " -> " << gg::fx::typeName (item.type) << ")" << std::endl;
            }
            catalog.setType ((*list)[0].path, T::sweep);
            gg::fx::Catalog reread;
            check (typed && reread.get ((*list)[0]).type == T::sweep && reread.get ((*list)[0]).byUser,
                   "the FX catalog types the library's FX in the background, and keeps what you set by hand");
        }
    }

    void testSauceAndDaws()
    {
        section ("SAUCE and DAWs");
        // every style and decade has its write-up, in the markdown the page can show
        juce::StringArray missing, unclean;
        for (int g = 0; g < gg::numGenres; ++g)
        {
            const auto& list = gg::stylesOf ((gg::Genre) g);
            for (const auto& st : list)
            {
                const auto text = gg::sauceSection (st.id);
                if (! text.startsWith ("**The pocket.**") || ! text.contains ("### Kick") || ! text.contains ("### Sauce tips")) missing.add (st.id);
            }
            for (int e = 0; e < gg::numEras; ++e)
                if (gg::sauceSection ("era." + juce::String (e) + "." + list.front().id).isEmpty()) missing.add ("era." + juce::String (e) + "." + list.front().id);
        }
        for (int e = 0; e < gg::numEras; ++e)
            if (! gg::sauceSection ("era." + juce::String (e)).contains ("### Get it in your DAW")) missing.add ("era." + juce::String (e));
        check (missing.isEmpty(), "every style and decade has its SAUCE: " + missing.joinIntoString (", "));
        for (const auto& k : gg::sauceKeys())
        {
            const auto t = gg::sauceSection (k);
            for (auto c : t) if (c > 126 || (c < 32 && c != '\n' && c != '\t' && c != '\r')) { unclean.add (k); break; }
            for (auto* w : { "damn", "hell ", "drug", "gang", " gun", "kill", "murder", "shit", "fuck" })
                if (t.containsIgnoreCase (w)) unclean.add (k + " (" + w + ")");
        }
        check (unclean.isEmpty(), "SAUCE is plain ASCII and clean: " + unclean.joinIntoString (", "));
        {
            // each style's table agrees with what its patterns play: the swing range holds every groove's swing,
            // the tempo range holds the style's starting tempo
            auto numbersIn = [] (const juce::String& cell, int lo, int hi)
            {
                std::vector<int> v;
                juce::String digits;
                for (auto c : cell + " ")
                {
                    if (juce::CharacterFunctions::isDigit (c)) { digits << juce::String::charToString (c); continue; }
                    if (digits.isNotEmpty()) { const int n = digits.getIntValue(); if (n >= lo && n <= hi) v.push_back (n); digits.clear(); }
                }
                return v;
            };
            juce::StringArray off;
            for (int g = 0; g < gg::numGenres; ++g)
                for (const auto& st : gg::stylesOf ((gg::Genre) g))
                {
                    const auto lines = juce::StringArray::fromLines (gg::sauceSection (st.id));
                    const int sep = lines.indexOf ("| --- | --- | --- | --- |");
                    if (sep < 1 || sep + 1 >= lines.size()) { off.add (st.id + " (no table)"); continue; }
                    auto cells = juce::StringArray::fromTokens (lines[sep + 1], "|", "");
                    cells.removeEmptyStrings (true);
                    if (cells.size() < 2) { off.add (st.id + " (table row)"); continue; }
                    const auto tempo = numbersIn (cells[0], 40, 250), swing = numbersIn (cells[1], 45, 80);
                    if (tempo.empty() || st.bpm < *std::min_element (tempo.begin(), tempo.end()) - 0.5 || st.bpm > *std::max_element (tempo.begin(), tempo.end()) + 0.5)
                        off.add (st.id + " tempo " + juce::String (st.bpm, 0) + " vs \"" + cells[0].trim() + "\"");
                    for (const auto* gr : gg::sauceGrooves (st))
                    {
                        const int pct = gg::swingPercent (*gr);
                        if (swing.empty() || pct < *std::min_element (swing.begin(), swing.end()) || pct > *std::max_element (swing.begin(), swing.end()))
                            off.add (st.id + " swing " + juce::String (pct) + "% (" + gr->id + ") vs \"" + cells[1].trim() + "\"");
                    }
                }
            check (off.isEmpty(), "every style's tempo and swing ranges hold what its patterns play: " + off.joinIntoString ("; "));
        }
        const auto md = gg::sauceMarkdown (gg::Genre::boomBap, gg::styleIndex (gg::Genre::boomBap, "hiphop.east"), 3);
        check (md.startsWith ("**The pocket.**") && md.contains ("## In the 90s") && md.contains ("**Hip-hop in the 90s.**") && md.contains ("### Gear and sounds"),
               "East Coast in the 90s: the style, then the decade in hip-hop, then the decade");
        check (! gg::sauceMarkdown (gg::Genre::rock, 0, -1).contains ("## In the"), "any era: no decade part");
        check (gg::sauceGrooves (gg::styleFor (gg::Genre::boomBap, 0)).size() == 2, "Hip-Hop General shows its two grooves");
        for (int g = 0; g < gg::numGenres; ++g)
            for (const auto& st : gg::stylesOf ((gg::Genre) g))
                if (gg::sauceGrooves (st).empty()) check (false, "no groove for " + st.id);

        // the shuffle swings its 8ths; 16th swing leaves 8ths alone
        check (std::abs (gg::swungBeat (0.5, 0.5f, true) - 2.0 / 3.0) < 1.0e-9 && std::abs (gg::swungBeat (0.5, 0.5f, false) - 0.5) < 1.0e-9
               && std::abs (gg::swungBeat (0.25, 0.5f, false) - (0.25 + 0.5 / 6.0)) < 1.0e-9 && std::abs (gg::swungBeat (1.0, 0.5f, true) - 1.0) < 1.0e-9,
               "swing: 8ths for a shuffle, 16ths otherwise");
        check (gg::grooveFor ("country2").swingEighths && ! gg::grooveFor ("boombap1").swingEighths, "the Shuffle groove swings its 8ths");
        {
            bool roundTrip = true, inRange = true;
            for (int p = 50; p <= 66; ++p) roundTrip = roundTrip && gg::swingToPercent (gg::swingFromPercent (p)) == p;
            for (const auto& gr : gg::allGrooves()) inRange = inRange && gr.swing >= 0.0f && gr.swing <= gg::maxSwing;
            check (roundTrip && gg::swingFromPercent (50) == 0.0f && gg::swingFromPercent (66) == gg::maxSwing && gg::swingToPercent (gg::maxSwing) == 66
                   && gg::swingToPercent (0.7f) == 66 && gg::swingFromPercent (90) == gg::maxSwing && gg::swingToPercent (-1.0f) == 50,
                   "swing: 50% (straight) to 66% (a full triplet), both ways");
            check (inRange, "every groove swings between straight and a full triplet");
        }
        check (gg::grooveFor ("blank").id == "blank" && gg::grooveFor ("blank").hits.empty() && gg::grooveFor ("blank").bars == 2
               && gg::grooveFor ("blank").swing == 0.0f, "BLANK: two empty bars, straight");
        check (gg::swingPercent (gg::grooveFor ("boombap1")) == 60 && gg::swingPercent (gg::grooveFor ("boombap2")) == 62
               && gg::swingPercent (gg::grooveFor ("lofi1")) == 62 && gg::swingPercent (gg::grooveFor ("newjack1")) == 65
               && gg::swingPercent (gg::grooveFor ("country2")) == 62 && gg::swingPercent (gg::grooveFor ("trap1")) == 50,
               "swing in MPC terms: boom bap 60%, dusty 62%, lo-fi 62%, new jack 65%, shuffle 62%, trap straight");
        {
            // no groove swings past a full triplet
            juce::StringArray tooMuch;
            for (const auto& g : gg::allGrooves()) if (gg::swingPercent (g) > 66) tooMuch.add (g.id);
            check (tooMuch.isEmpty(), "no groove swings past a triplet: " + tooMuch.joinIntoString (", "));
        }

        // the pattern MIDI is on channel 1 (channel 10 left Groove Agent silent on a plain MIDI track)
        {
            const auto mb = gg::grooveToMidi (gg::grooveFor ("trap1"), 140, 0, 1);
            juce::MemoryInputStream in (mb, false);
            juce::MidiFile mf;
            int notes = 0, offChannel = 0;
            if (mf.readFrom (in))
                for (auto* ev : *mf.getTrack (0))
                    if (ev->message.isNoteOn()) { ++notes; if (ev->message.getChannel() != 1) ++offChannel; }
            check (notes == (int) gg::grooveFor ("trap1").hits.size() && offChannel == 0, "pattern MIDI: every note on channel 1");
        }

        // editing a step
        {
            const auto& bb = gg::grooveFor ("boombap1");
            const auto kick0 = gg::stepHits (bb, gg::Slot::kick, 0);
            check (kick0.count == 1 && std::abs (kick0.velocity - 1.0f) < 1.0e-6f && gg::stepHits (bb, gg::Slot::kick, 1).count == 0, "boom bap: kick on step 1, not step 2");
            auto edited = bb;
            edited.hits = gg::withStep (bb, gg::Slot::kick, 1, 1, gg::hardHit);
            check (gg::stepHits (edited, gg::Slot::kick, 1).count == 1 && edited.hits.size() == bb.hits.size() + 1, "click an empty step: a hit");
            edited.hits = gg::withStep (edited, gg::Slot::kick, 1, 0, 0);
            check (gg::sameHits (edited.hits, bb.hits), "click it again: gone, the original again");
            edited.hits = gg::withStep (bb, gg::Slot::snare, 4, 2, gg::hardHit);
            const auto roll = gg::stepHits (edited, gg::Slot::snare, 4);
            bool second = false;
            for (const auto& h : edited.hits) if (h.slot == gg::Slot::snare && std::abs (h.beat - 1.125) < 1.0e-9 && h.velocity < 0.8f) second = true;
            check (roll.count == 2 && second, "a roll: two hits in the step, the second softer");
            edited.hits = gg::withStep (edited, gg::Slot::snare, 4, 3, roll.velocity);
            check (gg::stepHits (edited, gg::Slot::snare, 4).count == 3, "a triplet burst: three hits");
            check (std::abs (gg::nextLevel (gg::hardHit) - gg::mediumHit) < 1.0e-6f && std::abs (gg::nextLevel (gg::mediumHit) - gg::softHit) < 1.0e-6f
                   && std::abs (gg::nextLevel (gg::softHit) - gg::hardHit) < 1.0e-6f && std::abs (gg::nextLevel (0.85f) - gg::softHit) < 1.0e-6f,
                   "right-click: hard, medium, soft, hard");
            check (gg::withStep (bb, gg::Slot::kick, 999, 1, 1.0f).size() == bb.hits.size(), "a step off the grid changes nothing");
            const auto back = gg::hitsFromVar (gg::hitsToVar (edited.hits), bb);
            check (gg::sameHits (back, edited.hits), "edited hits survive saving");
            const auto junk = gg::hitsFromVar (juce::JSON::parse (R"([[1e9,"kick",1],["x","kick",1],[0.5,"nope",1],[0.5,"snare",5],"bad",[-1,"kick",1],[7.75,"clap",0.5]])"), bb);
            check (junk.size() == 2 && junk[0].slot == gg::Slot::snare && std::abs (junk[0].velocity - 1.0f) < 1.0e-6f, "saved hits are checked: junk left out");
        }

        // a MIDI pattern dropped on SAUCE (from Song Savant, a DAW, or SAUCE's own drag) becomes a groove
        {
            // SAUCE's own drag, dropped back: every groove comes back the same (hits, swing, length, name)
            juce::StringArray differ;
            for (const auto& g : gg::allGrooves())
            {
                if (g.hits.empty()) continue;
                const auto back = gg::grooveFromMidi (gg::grooveToMidi (g, g.bpm, g.swing, 2), "whatever.mid");
                const auto& b = back.groove;
                // (a swing with no hit on a late place can't be heard, or found)
                bool swingShows = false;
                for (const auto& h : g.hits) if (gg::swungBeat (h.beat, g.swing, g.swingEighths) - h.beat > 1.0e-6) swingShows = true;
                const float wantSwing = swingShows ? g.swing : 0.0f;
                bool same = back.why.isEmpty() && b.bars == g.bars && b.name == g.name && b.hits.size() == g.hits.size()
                            && std::abs (b.swing - wantSwing) < 0.008f && (wantSwing < 0.01f || b.swingEighths == g.swingEighths)
                            && std::abs (b.bpm - g.bpm) < 0.5 && back.notesLeftOut == 0;
                if (same)
                {
                    auto x = g.hits, y = b.hits;
                    gg::sortHits (x);
                    gg::sortHits (y);
                    for (size_t i = 0; i < x.size() && same; ++i)
                        same = std::abs (x[i].beat - y[i].beat) < 1.0e-6 && x[i].slot == y[i].slot && std::abs (x[i].velocity - y[i].velocity) < 0.006f;
                }
                if (! same) differ.add (g.id + " (swing " + juce::String (g.swing, 2) + " -> " + juce::String (b.swing, 2) + ", hits "
                                        + juce::String ((int) g.hits.size()) + " -> " + juce::String ((int) b.hits.size()) + ")");
            }
            check (differ.isEmpty(), "SAUCE's drag dropped back on SAUCE: every groove the same: " + differ.joinIntoString (", "));
            {
                const auto mb = gg::grooveToMidi (gg::grooveFor ("trap1"), 140, 0, 1);
                const std::string want = "drums: Groove Grabber's pads";
                const auto* bytes = static_cast<const char*> (mb.getData());
                check (std::search (bytes, bytes + mb.getSize(), want.begin(), want.end()) != bytes + mb.getSize(),
                       "SAUCE's drag says it's on Groove Grabber's pads (for Song Savant)");
            }

            // a file made by hand: notes at these beats
            struct N { double beat; int note; int vel; };
            auto midi = [] (const std::vector<N>& notes, const juce::String& text, double bpm)
            {
                juce::MidiMessageSequence seq;
                if (text.isNotEmpty()) seq.addEvent (juce::MidiMessage::textMetaEvent (1, text), 0);
                if (bpm > 0) seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60000000.0 / bpm)), 0);
                for (const auto& n : notes)
                {
                    seq.addEvent (juce::MidiMessage::noteOn (1, n.note, (juce::uint8) n.vel), n.beat * 480.0);
                    seq.addEvent (juce::MidiMessage::noteOff (1, n.note), n.beat * 480.0 + 60.0);
                }
                seq.updateMatchedPairs();
                juce::MidiFile mf;
                mf.setTicksPerQuarterNote (480);
                mf.addTrack (seq);
                juce::MemoryOutputStream out;
                mf.writeTo (out);
                return out.getMemoryBlock();
            };
            auto slotAt = [] (const gg::Groove& g, double beat, gg::Slot slot)
            {
                for (const auto& h : g.hits) if (h.slot == slot && std::abs (h.beat - beat) < 1.0e-6) return true;
                return false;
            };

            // General MIDI (a DAW, or Song Savant with a Groove Agent kit): 52 is a cymbal, 54 a tambourine, 70 maracas
            const auto gm = gg::grooveFromMidi (midi ({ { 0, 36, 120 }, { 1, 38, 110 }, { 0, 42, 90 }, { 1.5, 46, 80 }, { 0, 49, 100 }, { 2, 51, 90 },
                                                         { 3, 45, 90 }, { 2.5, 54, 80 }, { 3.5, 70, 70 }, { 3.75, 56, 70 }, { 4, 52, 90 }, { 2, 44, 60 },
                                                         { 6, 100, 90 }, { 7, 37, 80 } }, "drums: General MIDI", 92), "Verse Beat 92 BPM.mid").groove;
            check (slotAt (gm, 0, gg::Slot::kick) && slotAt (gm, 1, gg::Slot::snare) && slotAt (gm, 0, gg::Slot::closedHat) && slotAt (gm, 1.5, gg::Slot::openHat)
                   && slotAt (gm, 0, gg::Slot::crash) && slotAt (gm, 2, gg::Slot::ride) && slotAt (gm, 3, gg::Slot::tomMid) && slotAt (gm, 2.5, gg::Slot::perc1)
                   && slotAt (gm, 3.5, gg::Slot::perc2) && slotAt (gm, 3.75, gg::Slot::perc3) && slotAt (gm, 4, gg::Slot::crash)
                   && slotAt (gm, 2, gg::Slot::closedHat) && slotAt (gm, 7, gg::Slot::rim) && gm.hits.size() == 13,
                   "a General MIDI pattern: each note on its drum (the pedal hat on the closed hat)");
            const auto gmIn = gg::grooveFromMidi (midi ({ { 0, 36, 120 }, { 6, 100, 90 } }, "drums: General MIDI", 92), "Verse Beat 92 BPM.mid");
            check (gmIn.notesLeftOut == 1 && gm.bars == 2 && std::abs (gm.bpm - 92.0) < 0.01 && gm.name == "Verse Beat" && gm.swing == 0.0f,
                   "a General MIDI pattern: a note that isn't a drum left out; its tempo, bars and name (without the BPM)");

            // Groove Grabber's pads (Song Savant with a Groove Grabber kit): the 808 on 52, perc on 53..55, FX on 56
            const auto ours = gg::grooveFromMidi (midi ({ { 0, 36, 124 }, { 0, 52, 110 }, { 1, 53, 90 }, { 2, 54, 90 }, { 3, 56, 90 }, { 3.5, 43, 90 } },
                                                        "drums: Groove Grabber's pads", 0), "Drums (Chorus).mid").groove;
            check (slotAt (ours, 0, gg::Slot::bass808) && slotAt (ours, 1, gg::Slot::perc1) && slotAt (ours, 2, gg::Slot::perc2) && slotAt (ours, 3, gg::Slot::fx1)
                   && slotAt (ours, 3.5, gg::Slot::tomLow) && ours.bpm == 0.0 && ours.name == "Drums (Chorus)" && ours.bars == 1
                   && std::abs (ours.hits.front().velocity - 1.0f) < 0.01f,
                   "Groove Grabber's pads: the 808, the percussion and the FX on their own pads; no tempo in the file: none");

            // from bar 3 of a DAW's clip, 8 bars long: from its first bar, the first 4 bars kept; a 32nd roll, an early hit
            std::vector<N> long8;
            for (int b = 0; b < 8; ++b) long8.push_back ({ 8.0 + b * 4.0, 36, 110 });
            long8.push_back ({ 9.0, 42, 100 });
            long8.push_back ({ 9.125, 42, 70 });
            long8.push_back ({ 9.97, 38, 100 });                   // a hair early for beat 3
            const auto clip = gg::grooveFromMidi (midi (long8, {}, 0), "clip.mid");
            check (clip.groove.bars == 4 && clip.barsLeftOut == 4 && slotAt (clip.groove, 0, gg::Slot::kick) && slotAt (clip.groove, 12, gg::Slot::kick)
                   && slotAt (clip.groove, 1, gg::Slot::closedHat) && slotAt (clip.groove, 1.125, gg::Slot::closedHat) && slotAt (clip.groove, 2, gg::Slot::snare)
                   && gg::stepHits (clip.groove, gg::Slot::closedHat, 4).count == 2 && clip.groove.hits.size() == 7,
                   "a long clip: from its first bar, 4 bars kept; a 32nd roll stays a quick double; a slightly early hit on its beat");

            // a DAW's swung hats (16ths at 62%) and a shuffle (8ths at 62%) come in with their swing
            std::vector<N> swung, shuffle;
            for (int i = 0; i < 32; ++i) swung.push_back ({ i * 0.25 + (i % 2 == 1 ? 0.36 / 6.0 : 0.0), 42, 90 });
            for (int i = 0; i < 16; ++i) shuffle.push_back ({ i * 0.5 + (i % 2 == 1 ? 0.36 / 3.0 : 0.0), 51, 90 });
            const auto sw = gg::grooveFromMidi (midi (swung, {}, 0), "swung.mid").groove;
            const auto sh = gg::grooveFromMidi (midi (shuffle, {}, 0), "shuffle.mid").groove;
            check (std::abs (sw.swing - 0.36f) < 0.011f && ! sw.swingEighths && sw.hits.size() == 32 && slotAt (sw, 0.25, gg::Slot::closedHat)
                   && std::abs (sh.swing - 0.36f) < 0.011f && sh.swingEighths && sh.hits.size() == 16 && slotAt (sh, 0.5, gg::Slot::ride),
                   "swung 16ths and a shuffle come in with their swing, on the grid");
            // a loose straight beat (a few hits a little late) stays straight
            const auto loose = gg::grooveFromMidi (midi ({ { 0, 36, 100 }, { 0.27, 42, 90 }, { 1, 38, 100 }, { 2.52, 42, 90 } }, {}, 0), "loose.mid").groove;
            check (loose.swing == 0.0f && slotAt (loose, 0.25, gg::Slot::closedHat) && slotAt (loose, 2.5, gg::Slot::closedHat),
                   "a loose straight beat stays straight");
            // what can't be read says why
            check (gg::grooveFromMidi (juce::MemoryBlock ("not midi", 8), "x.mid").why.isNotEmpty()
                   && gg::grooveFromMidi (midi ({}, "drums: General MIDI", 120), "x.mid").why.isNotEmpty()
                   && gg::grooveFromMidi (midi ({ { 0, 100, 90 } }, {}, 0), "x.mid").why.isNotEmpty(),
                   "not MIDI, no notes, no drums: a reason, no groove");
        }

        // my grooves: saved on this computer, for every song
        {
            namespace mg = gg::mygrooves;
            mg::folder().getChildFile ("junk.gggroove").replaceWithText ("{ not json");
            mg::folder().getChildFile ("not mine.gggroove").replaceWithText (R"({"id": "boombap1", "name": "Sneaky"})");
            mg::reloadForTests();
            const auto before = mg::list().size();
            auto start = gg::grooveFor ("boombap1");
            start.hits = gg::withStep (start, gg::Slot::kick, 2, 1, gg::hardHit);
            const auto id = mg::save (start, "  Late Kick Bounce  ", gg::Genre::boomBap, "hiphop.east");
            const auto* e = mg::entry (id);
            check (mg::isMine (id) && e != nullptr && e->file.existsAsFile() && e->groove->name == "Late Kick Bounce" && e->from == "boombap1"
                   && e->styleId == "hiphop.east" && mg::list().size() == before + 1, "SAVE AS MY GROOVE: a file under your name");
            const auto old = mg::update (id, gg::withStep (*mg::find (id), gg::Slot::snare, 7, 1, gg::softHit), 0.2f);
            check (old != nullptr && old->hits.size() == start.hits.size() && mg::find (id)->hits.size() == start.hits.size() + 1,
                   "editing my groove: a new version, the old one handed back");
            check (mg::rename (id, "Bounce Two") != nullptr && mg::find (id)->name == "Bounce Two" && mg::entry (id)->file.getFileName() == "Bounce Two.gggroove",
                   "renaming my groove renames its file");
            mg::reloadForTests();
            const auto back = mg::find (id);
            check (back != nullptr && back->name == "Bounce Two" && gg::sameHits (back->hits, old->hits) == false && back->hits.size() == start.hits.size() + 1
                   && std::abs (back->bpm - start.bpm) < 0.01 && mg::list().size() == before + 1,
                   "my groove reads back from disk (junk files and non-'my.' ids left out)");
            const auto backupsBefore = mg::backups().size();
            const auto gone = mg::remove (id);
            check (gone != nullptr && mg::find (id) == nullptr && ! mg::folder().getChildFile ("Bounce Two.gggroove").exists()
                   && mg::backups().size() == backupsBefore + 1 && mg::backups().front().name == "Bounce Two" && mg::backups().front().why == "deleted",
                   "deleting my groove keeps a copy in Backups");
            check (mg::backups().size() >= 3, "saving over and renaming keep copies in Backups too");
            const auto restoredId = mg::restore (mg::backups().front().file);
            check (mg::isMine (restoredId) && restoredId != id && mg::find (restoredId) != nullptr && mg::find (restoredId)->name == "Bounce Two"
                   && mg::find (restoredId)->hits.size() == start.hits.size() + 1, "a backup comes back as a groove of its own");
            mg::remove (restoredId);
            check (mg::find ("boombap1") == nullptr && ! mg::isMine ("boombap1"), "built-in grooves aren't mine");
            mg::folder().getChildFile ("junk.gggroove").deleteFile();
            mg::folder().getChildFile ("not mine.gggroove").deleteFile();
        }

        // DAWs: names for note 36, guides, picking one
        check (gg::dawNoteName (36, gg::dawGuide ("cubase")) == "C1" && gg::dawNoteName (36, gg::dawGuide ("fl")) == "C3"
               && gg::dawNoteName (36, gg::dawGuide ("reaper")) == "C2" && gg::dawNoteName (57, gg::dawGuide ("ableton")) == "A2"
               && gg::dawNoteName (42, gg::dawGuide ("logic")) == "F#1", "note names: C1 in Cubase, C3 in FL Studio, C2 in REAPER");
        check (gg::dawGuide ("nope").id == "other" && gg::dawGuides().back().id == "other", "an unknown DAW gets the general guide");
        check (gg::chosenDaw ("bitwig") == "bitwig" && gg::chosenDaw ("") == (gg::detectedDaw().isNotEmpty() ? gg::detectedDaw() : juce::String ("other")),
               "the setting picks the DAW; automatic falls back to the host, then any sampler");
        juce::StringArray thin;
        std::set<juce::String> ids;
        for (const auto& d : gg::dawGuides())
        {
            ids.insert (d.id);
            if (d.steps.size() < 2 || d.dragLabel.isEmpty() || d.dragHint.isEmpty() || d.name.isEmpty()) thin.add (d.id);
        }
        check (thin.isEmpty() && ids.size() == gg::dawGuides().size() && gg::dawGuides().size() >= 10, "every DAW guide is filled in: " + thin.joinIntoString (", "));
        const auto manual = gg::dawGuidesMarkdown();
        check (manual.contains ("**Ableton Live: Drum Rack**") && manual.contains ("**FL Studio: FPC**") && ! manual.contains ("{FIRST}"),
               "the manual lists every DAW's steps");
    }

    void testPlayer (gg::SoundListPtr sounds)
    {
        section ("Player");
        gg::KitOptions o;
        o.genre = gg::Genre::trap;
        o.character = gg::genreCenter (o.genre);
        gg::KitGenerator gen (sounds, o);
        auto kit = gen.generate (0, 1, 0.0f, nullptr, {});
        auto pk = gg::buildPlayable (kit, 48000.0);
        check (pk->pads[0] != nullptr && pk->pads[0]->getNumSamples() > 0, "kick pad rendered");

        gg::KitPlayer player;
        player.prepare (48000.0, 512);
        player.setKit (pk);
        juce::AudioBuffer<float> out (2, 512);
        juce::MidiBuffer midi;
        midi.addEvent (juce::MidiMessage::noteOn (10, 36, (juce::uint8) 110), 10);
        float peak = 0;
        for (int b = 0; b < 8; ++b)
        {
            player.process (out, midi, {});
            midi.clear();
            peak = juce::jmax (peak, out.getMagnitude (0, 0, 512));
        }
        check (peak > 0.05f, "MIDI note 36 plays the kick (" + juce::String (peak, 3) + ")");

        player.setGroove (&gg::grooveFor ("trap1"));
        player.setTempo (140);
        player.setGroovePlaying (true);
        double energy = 0;
        for (int b = 0; b < 200; ++b)
        {
            player.process (out, midi, {});
            energy += out.getRMSLevel (0, 0, 512);
        }
        check (energy > 1.0, "groove plays");

        // locked to the host transport
        gg::KitPlayer::HostInfo host;
        host.valid = true; host.playing = true; host.bpm = 120; host.ppq = 3.999;
        player.allNotesOff();
        player.process (out, midi, host);
        check (player.isHostDriving(), "host drives the groove while playing");
        check (out.getMagnitude (0, 0, 512) > 0.01f, "the downbeat (bar 2) plays on time");

        // SAUCE's timeline: the playhead jumps to the beat you click, and the groove plays on from there
        player.allNotesOff();
        player.seekGroove (4.0);
        check (std::abs (player.getGrooveBeat() - 4.0) < 1.0e-9, "the playhead moves as soon as you click the timeline");
        player.process (out, midi, {});
        check (std::abs (player.getGrooveBeat() - (4.0 + 512.0 * 140.0 / (48000.0 * 60.0))) < 1.0e-6 && out.getMagnitude (0, 0, 512) > 0.01f,
               "the groove plays on from the beat you clicked, starting with the hit on it");
        player.seekGroove (std::numeric_limits<double>::quiet_NaN());
        player.process (out, midi, {});
        check (std::isfinite (player.getGrooveBeat()) && player.getGrooveBeat() < 0.1, "a damaged position plays from the top");
        player.seekGroove (6.0);
        player.setGroovePlaying (false);
        player.setGroovePlaying (true);
        player.process (out, midi, {});
        check (player.getGrooveBeat() < 0.1, "stopping drops a position that was waiting");
        player.setSwing (0.7f);
        check (player.getSwing() == gg::maxSwing, "the player swings no further than a full triplet");
        player.setSwing (std::numeric_limits<float>::quiet_NaN());
        check (player.getSwing() == 0.0f, "a damaged swing plays straight");

        // level matching: two different kicks render at about the same loudness
        auto a = gg::render::sound (testRoot().getChildFile ("Library/Trap Essentials/Kicks/Kick Hard 01.wav").getFullPathName(), gg::Cat::kick, {}, 44100);
        auto b = gg::render::sound (testRoot().getChildFile ("Library/Dusty Boom Bap/BD Dusty 2.wav").getFullPathName(), gg::Cat::kick, {}, 44100);
        const float* ca[2] = { a.getReadPointer (0), a.getReadPointer (1) };
        const float* cb[2] = { b.getReadPointer (0), b.getReadPointer (1) };
        const float la = gg::analysis::shortTermLoudnessDb (ca, 2, a.getNumSamples(), 44100);
        const float lb = gg::analysis::shortTermLoudnessDb (cb, 2, b.getNumSamples(), 44100);
        check (std::abs (la - lb) < 1.5f, "kicks level-matched (" + juce::String (la, 1) + " vs " + juce::String (lb, 1) + " dB)");

        // damaged values never crash the renderer or poison the mix
        {
            gg::RenderParams wild;
            wild.tune = 400; wild.gainDb = 1.0e6f; wild.startMs = -50;
            auto w1 = gg::render::sound (testRoot().getChildFile ("Library/Live Rock Kit/Crash 18.wav").getFullPathName(), gg::Cat::crash, wild, 44100);
            wild.tune = -400; wild.gainDb = std::numeric_limits<float>::infinity();
            auto w2 = gg::render::sound (testRoot().getChildFile ("Library/Live Rock Kit/Crash 18.wav").getFullPathName(), gg::Cat::crash, wild, 44100);
            bool finite = true;
            for (auto* b : { &w1, &w2 })
                for (int c = 0; c < b->getNumChannels(); ++c)
                    for (int i = 0; i < b->getNumSamples(); ++i)
                        if (! std::isfinite (b->getSample (c, i))) finite = false;
            check (finite, "extreme tune / gain render safely");
            auto st = gg::SlotState::fromVar (juce::JSON::parse (R"({"path":"x.wav","tune":400,"autoTune":-1e300,"gain":1e999,"start":-5,"length":0})"));
            check (st.userTune == 12.0f && st.autoTune == -12.0f && st.gainDb == 0.0f && st.startMs == 0.0f && st.lengthPct == 5.0f, "kit file values clamped");
        }

        // render: length and reverse
        gg::RenderParams half;
        half.lengthPct = 40;
        auto c = gg::render::sound (testRoot().getChildFile ("Library/Live Rock Kit/Crash 18.wav").getFullPathName(), gg::Cat::crash, half, 44100);
        auto full = gg::render::sound (testRoot().getChildFile ("Library/Live Rock Kit/Crash 18.wav").getFullPathName(), gg::Cat::crash, {}, 44100);
        check (c.getNumSamples() < full.getNumSamples() * 0.5, "LENGTH shortens");
        gg::RenderParams up;
        up.tune = 12;
        auto octave = gg::render::sound (testRoot().getChildFile ("Library/Live Rock Kit/Crash 18.wav").getFullPathName(), gg::Cat::crash, up, 44100);
        check (std::abs (octave.getNumSamples() - full.getNumSamples() / 2) < full.getNumSamples() * 0.06, "an octave up is half as long");
    }

    void testHarvest()
    {
        section ("Harvest hits from a drum bounce");
        ggtest::Synth s;
        const double sr = 44100;
        const double bpm = 100, spb = sr * 60.0 / bpm;
        juce::AudioBuffer<float> bounce (2, (int) (spb * 16 + sr));
        bounce.clear();
        auto kick = s.kick (55, 0.25f, 0.6f), snare = s.snare (200, 0.16f, 0.9f), hat = s.hat (0.03f);
        auto place = [&] (const juce::AudioBuffer<float>& b, double beat, float gain)
        {
            const int at = (int) (beat * spb);
            const int n = juce::jmin (b.getNumSamples(), bounce.getNumSamples() - at);
            for (int c = 0; c < 2; ++c) bounce.addFrom (c, at, b, c, 0, n, gain);
        };
        // a "sampling pass": kick, snare, hat on their own, each at three loudnesses, with gaps
        const float gains[3] = { 1.0f, 0.5f, 0.22f };
        double beat = 0;
        for (auto* b : { &kick, &snare, &hat })
            for (float g : gains) { place (*b, beat, g); beat += 1.5; }
        auto file = testRoot().getChildFile ("Bounce/My Beat Drums.wav");
        ggtest::Synth::write (file, bounce, sr);

        auto r = gg::harvestHits (file, testRoot().getChildFile ("Harvested"));
        for (auto& f : r.files)
        {
            gg::SoundInfo hi;
            juce::AudioFormatManager fm; fm.registerBasicFormats();
            gg::analysis::analyzeFile (f, {}, fm, hi);
            std::cout << "  " << f.getFileName() << " cen " << (int) hi.centroidHz << " decay " << (int) hi.decayMs << " pitch " << hi.pitchHz << " loud " << hi.loudDb << std::endl;
        }
        check (r.ok, "harvest ok " + r.error);
        check (r.hitsFound == 9, "found 9 hits, got " + juce::String (r.hitsFound));
        juce::StringArray names;
        for (auto& f : r.files) names.add (f.getFileNameWithoutExtension());
        std::cout << "  harvested: " << names.joinIntoString (", ") << std::endl;
        check (names.contains ("Kick 1 (hard)") && names.contains ("Kick 1 (soft)"), "kick in soft and hard");
        check (names.contains ("Snare 1 (medium)"), "snare medium");
        check (names.contains ("Closed Hat 1 (hard)"), "closed hat");
    }

    namespace cloudtest
    {
        juce::String moduleAccount (const juce::String& code)
        {
            return ga::Connection::hashOf (juce::MemoryBlock (code.toRawUTF8(), code.getNumBytesAsUTF8())).substring (0, 16);
        }

        // As if these came down from the cloud: written straight into Groove Grabber's copy (Cloud/gg/sync.json)
        void editCopy (const std::function<void (juce::Array<juce::var>& items, juce::Array<juce::var>& clashes)>& fn)
        {
            const auto file = ga::sharedFolder().getChildFile ("Cloud/gg/sync.json");
            auto v = juce::JSON::parse (file);
            if (! v.isObject()) v = juce::var (new juce::DynamicObject());
            auto* o = v.getDynamicObject();
            o->setProperty ("account", moduleAccount (ga::loadSettings().code));
            juce::Array<juce::var> items, clashes;
            if (auto* a = o->getProperty ("items").getArray()) items = *a;
            if (auto* a = o->getProperty ("clashes").getArray()) clashes = *a;
            fn (items, clashes);
            o->setProperty ("items", items);
            o->setProperty ("clashes", clashes);
            if (! o->getProperty ("outbox").isArray()) o->setProperty ("outbox", juce::Array<juce::var>());
            file.getParentDirectory().createDirectory();
            file.replaceWithText (juce::JSON::toString (v, true));
        }

        void putItem (juce::Array<juce::var>& items, const ga::Item& item)
        {
            for (int i = items.size(); --i >= 0;)
                if (items[i].getProperty ("kind", {}) == item.kind && items[i].getProperty ("id", {}) == item.id) items.remove (i);
            items.add (item.toVar());
        }

        ga::Item item (const juce::String& kind, const juce::String& id, const juce::String& name, int rev, const juce::String& text, bool deleted = false)
        {
            ga::Item i;
            i.kind = kind;
            i.id = id;
            i.name = name;
            i.rev = rev;
            i.device = "the-laptop";
            i.modified = juce::Time::currentTimeMillis();
            i.data = text;
            i.deleted = deleted;
            return i;
        }

        std::optional<gg::Kit> savedKit (const juce::String& id)
        {
            for (auto& [f, k] : gg::kitstore::listSaved()) if (k.id == id) return k;
            return {};
        }

        int kitBackups()
        {
            return gg::paths::appDataDir().getChildFile ("Kit Backups").getNumberOfChildFiles (juce::File::findFiles, "*.ggkit");
        }

        int grooveBackupsWhy (const juce::String& why)
        {
            int n = 0;
            for (auto& b : gg::mygrooves::backups()) if (b.why == why) ++n;
            return n;
        }

        // a groove's file text as the other computer would send it (another name / swing)
        juce::String grooveText (const juce::String& base, const juce::String& id, const juce::String& name, double swing)
        {
            auto v = juce::JSON::parse (base);
            v.getDynamicObject()->setProperty ("id", id);
            v.getDynamicObject()->setProperty ("name", name);
            v.getDynamicObject()->setProperty ("swing", swing);
            return juce::JSON::toString (v);
        }
    }

    // Stand-ins (away from home, the drive left behind): each one made to a real sound's measurements has to sound like
    // that kind of sound to the same analysis that sorted the library, and a kick or 808 at the real one's note
    // "Bass" and "Sub" one-shots: on the 808 pad only when they sound like an 808; a sound its pack calls an 808 first;
    // MANUALLY PICK's list (every sound of the pad's kind, best fit first)
    void testNoteNames()
    {
        section ("Notes in file names (\"808 10 - D#\"): read when the ear isn't sure");
        struct Case { const char* name; int pc; bool strong; bool lastWord; };
        const Case cases[] = {
            { "Cymatics - Signature Series Hip Hop 808 10 - D#", 3, true, true },
            { "Kick_F#1", 6, true, false },        { "808 Bb", 10, true, true },          { "Sub Boom (E)", 4, false, true },
            { "808 - A", 9, false, true },         { "Boom Am", 9, true, true },          { "808 Ebm", 3, true, true },
            { "Deep 808 Key of G", 7, true, true }, { "808 Long G", 7, false, true },     { "Tom - F2", 5, false, false },
            { "Kick A", -1, false, false },        { "Kick B", -1, false, false },        { "808 Long G", -1, false, false },
            { "Cymatics Bass", -1, false, true },  { "Snare -3dB", -1, false, false },    { "BD C40", -1, false, false },
            { "Kit_A01", -1, false, false },       { "I Am 808", -1, false, true },       { "Ebony Kick", -1, false, false },
            { "808C", -1, false, true },           { "DONK Bass 2", -1, false, true },
        };
        int right = 0;
        juce::String wrong;
        for (auto& c : cases)
        {
            bool strong = false;
            const int pc = gg::noteInName (c.name, strong, c.lastWord);
            if (pc == c.pc && (pc < 0 || strong == c.strong)) ++right;
            else wrong << " \"" << c.name << "\" -> " << pc << (strong ? " strong" : "");
        }
        check (right == (int) std::size (cases), "the note in a name: " + juce::String (right) + " of " + juce::String ((int) std::size (cases)) + wrong);

        // an 808 the ear couldn't pin down, its name says D#: tuned to A minor (6 semitones)
        gg::SoundInfo s;
        s.path = "/Samples/Drum One Shots/Cymatics - Signature Series Hip Hop 808 10 - D#.wav";
        s.cat = gg::Cat::bass808;
        s.pitchHz = 40.0f;
        s.pitchConf = 0.2f;
        s.findNoteInName();
        const int pc = ((int) std::round (s.midiPitch()) % 12 + 12) % 12;
        const float t = gg::KitGenerator::autoTuneFor (s, gg::Slot::bass808_2, 21);
        const int lands = (int) std::round (s.midiPitch() + t);
        check (s.noteFromName() && s.hasPitch() && pc == 3 && std::abs (std::abs (t) - 6.0f) < 0.01f && lands == 33,
               "an 808 with no clear note, \"- D#\" in its name: D# (" + gg::noteName ((int) std::round (s.midiPitch())) + "), tuned "
               + juce::String (t, 1) + " st to A minor, up to 55 Hz, not down where speakers can't play it");
        // the ear sure of the same note: what it measured stands (it's more exact)
        s.pitchHz = 77.0f;           // (D#2 is 77.8 Hz)
        s.pitchConf = 0.9f;
        s.findNoteInName();
        check (! s.noteFromName() && std::abs (s.noteHz() - 77.0f) < 0.01f, "the ear sure of that note: its measurement is kept");
        // the ear sure of another note: a name that says a sharp or a flat outright wins, a lone letter doesn't
        s.pitchHz = 55.0f;
        s.findNoteInName();
        check (s.noteFromName() && ((int) std::round (s.midiPitch()) % 12) == 3, "the name says D#, the ear another note: the name wins");
        s.path = "/Samples/808s/808 Long G.wav";
        s.findNoteInName();
        check (! s.noteFromName() && std::abs (s.noteHz() - 55.0f) < 0.01f, "a lone letter doesn't overrule the ear");
        s.pitchConf = 0.1f;
        s.findNoteInName();
        check (s.noteFromName() && ((int) std::round (s.midiPitch()) % 12) == 7, "...but it's used when the ear isn't sure");
        // a kick called "Kick A" (a take, not a note) stays as it was
        s.path = "/Samples/Kicks/Kick A.wav";
        s.cat = gg::Cat::kick;
        s.findNoteInName();
        check (! s.noteFromName() && ! s.hasPitch(), "\"Kick A\" isn't a note");
        // snares and hats never take a note from their name
        s.path = "/Samples/Snares/Snare - C#.wav";
        s.cat = gg::Cat::snare;
        s.findNoteInName();
        check (! s.noteFromName(), "only kicks, 808s and toms take a note from their name");
    }

    void testBassAndPick (gg::SoundListPtr sounds)
    {
        section ("808s called bass, and MANUALLY PICK");
        ggtest::Synth syn;
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        const auto dir = testRoot().getChildFile ("Bass Names/Kit Pack/Bass");
        dir.deleteRecursively();
        auto tone = [&] (float hz, float seconds, float harmonics)
        {
            juce::AudioBuffer<float> b (2, (int) (syn.sr * seconds));
            for (int i = 0; i < b.getNumSamples(); ++i)
            {
                const float t = (float) (i / syn.sr), w = juce::MathConstants<float>::twoPi * hz * t;
                float v = std::sin (w);
                for (int n = 2; n <= 8; ++n) v += harmonics / (float) n * std::sin (w * (float) n);
                v *= 0.4f * std::exp (-t / (seconds * 0.5f)) * juce::jmin (1.0f, t / 0.004f);
                b.setSample (0, i, v);
                b.setSample (1, i, v);
            }
            return b;
        };
        auto analyse = [&] (const juce::String& name, const juce::AudioBuffer<float>& b)
        {
            const auto f = dir.getChildFile (name);
            ggtest::Synth::write (f, b, syn.sr);
            gg::SoundInfo info;
            gg::analysis::analyzeFile (f, "Kit Pack/Bass", fm, info);
            return info;
        };
        const auto sub = analyse ("Bass 01.wav", syn.bass808 (41.2f, 1.6f));
        const auto subWord = analyse ("Sub 02.wav", syn.bass808 (46.2f, 1.2f));
        const auto high = analyse ("Bass 03.wav", tone (220.0f, 1.2f, 0.6f));
        const auto named = analyse ("808 Boom 04.wav", syn.bass808 (41.2f, 1.6f));
        std::cout << "  bass 01: " << gg::catName (sub.cat) << ", sub 02: " << gg::catName (subWord.cat) << ", bass 03 ("
                  << juce::roundToInt (high.pitchHz) << " Hz): " << gg::catName (high.cat) << std::endl;
        check (sub.cat == gg::Cat::bass808 && subWord.cat == gg::Cat::bass808, "a low \"Bass\" or \"Sub\" that sounds like an 808 goes on the 808 pad");
        check (high.cat == gg::Cat::melodic, "a \"Bass\" that's a higher note (an instrument's) doesn't");
        check (named.cat == gg::Cat::bass808, "a sound called 808 is an 808");

        // the same sound: the one its pack calls an 808 is picked first
        {
            auto list = std::make_shared<gg::SoundList>();
            list->push_back (sub);
            list->push_back (named);
            gg::KitOptions opts;
            opts.genre = gg::Genre::trap;
            gg::KitGenerator gen (list, opts);
            gg::Kit kit;
            const auto r = gen.ranked (kit, gg::Slot::bass808);
            check (r.size() == 2 && r[0].path == named.path && r[0].fit == 1.0f && r[1].fit < 1.0f,
                   "the 808 pad likes \"808 Boom\" better than the same sound called \"Bass 01\"");
        }

        // MANUALLY PICK: every snare in the library, best first, the one on the pad too; one on another pad last
        {
            gg::KitOptions opts;
            opts.genre = gg::Genre::boomBap;
            gg::KitGenerator gen (sounds, opts);
            auto kits = gen.generateAll (7);
            if (kits.empty()) { check (false, "a kit to pick for"); return; }
            auto& kit = kits[0];
            int snares = 0;
            for (auto& s : *sounds) if (s.isUsable() && s.cat == gg::Cat::snare) ++snares;
            const auto r = gen.ranked (kit, gg::Slot::snare);
            bool sorted = true, hasCurrent = false;
            for (size_t i = 0; i < r.size(); ++i)
            {
                if (i > 0 && ! r[i - 1].inKit && ! r[i].inKit && r[i].score > r[i - 1].score) sorted = false;
                if (r[i].path == kit[gg::Slot::snare].path) hasCurrent = true;
            }
            std::cout << "  snares to pick from: " << r.size() << " of " << snares << std::endl;
            check ((int) r.size() == snares && sorted && hasCurrent && ! r.empty() && r[0].fit == 1.0f,
                   "MANUALLY PICK lists every snare, best fit first, the one on the pad too");
            // (a sound already on another pad of the kit goes last)
            kit[gg::Slot::snare2].path = r[0].path;
            const auto again = gen.ranked (kit, gg::Slot::snare);
            check (again.back().path == r[0].path && again.back().inKit, "a sound already on another pad comes last");
        }
    }

    void testStandIns (gg::SoundListPtr sounds)
    {
        section ("Stand-ins: sounds made to your sounds' measurements");
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        const auto dir = testRoot().getChildFile ("StandIns/Mystery");
        dir.deleteRecursively();
        dir.createDirectory();
        int same = 0, total = 0, tuned = 0, pitched = 0;
        std::map<gg::Cat, std::pair<int, int>> byCat;
        juce::StringArray misses;
        for (auto& s : *sounds)
        {
            if (! s.isUsable() || s.cat == gg::Cat::fx) continue;
            const auto audio = gg::standin::make (s, 44100.0);
            const auto again = gg::standin::make (s, 44100.0);
            bool identical = audio.getNumSamples() == again.getNumSamples();
            for (int i = 0; identical && i < audio.getNumSamples(); i += 97) identical = audio.getSample (0, i) == again.getSample (0, i);
            check (audio.getNumSamples() > 0 && audio.getMagnitude (0, audio.getNumSamples()) > 0.05f && identical,
                   "a stand-in for " + s.fileName() + " (always the same one)");
            const auto f = dir.getChildFile ("Sound " + juce::String (++total) + ".wav");
            ggtest::Synth::write (f, audio, 44100.0);
            gg::SoundInfo got, real;
            gg::analysis::analyzeFile (f, "Mystery", fm, got);
            // (what the real one is heard as without its name: a long room kick can sound like an 808 too)
            const auto realCopy = dir.getChildFile ("Real " + juce::String (total) + "." + juce::File (s.path).getFileExtension().removeCharacters ("."));
            juce::File (s.path).copyFileTo (realCopy);
            gg::analysis::analyzeFile (realCopy, "Mystery", fm, real);
            auto& c = byCat[s.cat];
            ++c.second;
            if (got.cat == real.cat) { ++same; ++c.first; }
            else misses.add (s.fileName() + " (" + gg::catName (real.cat) + " by its sound) heard as " + gg::catName (got.cat));
            if ((s.cat == gg::Cat::kick || s.cat == gg::Cat::bass808) && s.hasPitch())
            {
                ++pitched;
                if (got.hasPitch() && std::abs (got.midiPitch() - s.midiPitch()) < 1.0f) ++tuned;
                else std::cout << "    off pitch: " << s.fileName() << " " << s.pitchHz << " (" << s.pitchConf << ") -> " << got.pitchHz << " (" << got.pitchConf << ") decay " << s.decayMs << "/" << got.decayMs << " glide " << s.pitchGlide << "/" << got.pitchGlide << " dur " << s.duration << std::endl;
            }
        }
        for (auto& [cat, c] : byCat) std::cout << "  " << gg::catName (cat) << ": " << c.first << " / " << c.second << std::endl;
        for (auto& x : misses) std::cout << "    " << x << std::endl;
        check (total > 20 && same * 10 >= total * 8, "stand-ins sound like what they stand in for (" + juce::String (same) + " of " + juce::String (total)
                                                         + " heard as the same kind as the real one, by sound alone)");
        check (pitched > 0 && tuned == pitched, "kicks and 808s are at the real one's note (" + juce::String (tuned) + " of " + juce::String (pitched) + ")");
    }

    // The Grabber Audio Cloud: the home computer's sounds go up, the laptop picks kits from them; kits and My Grooves
    // go both ways, never lost (offline here: nothing reaches a real cloud)
    void testCloud (gg::SoundListPtr sounds)
    {
        section ("The Grabber Audio Cloud: working away from home");
        namespace cl = gg::cloud;
        namespace mg = gg::mygrooves;
        using cloudtest::item;
        gg::Kit tripKit;

        check (! cl::Link::isOn() && ! cl::Link::isAway(), "the cloud starts off");
        check (! ga::isInstalled (ga::apps::songSavant) && ! ga::isInstalled (ga::apps::koolaidMan),
               "apps that aren't on this computer aren't installed (so nothing offers them)");

        // ---- the home list: what was measured about every sound a kit could use, by its drive
        const auto root = testRoot().getChildFile ("CloudDrive");
        const auto sanDisk = root.getChildFile ("E");
        ga::setHomeForTests (root.getChildFile ("Home"));
        auto plugIn = [] (const juce::File& at)
        {
            ga::setVolumesForTests ([at] { return std::vector<ga::Volume> { { "1A2B-3C4D", "SanDisk Extreme", at, false, true } }; });
            gg::drives::forget();
        };
        auto unplug = [] { ga::setVolumesForTests ([] { return std::vector<ga::Volume> {}; }); gg::drives::forget(); };
        plugIn (sanDisk);
        testRoot().getChildFile ("Library").copyDirectoryTo (sanDisk.getChildFile ("Samples"));
        // the library as if it were on the SanDisk (E:), one sound hidden
        gg::SoundList here;
        for (auto s : *sounds)
        {
            s.path = sanDisk.getChildFile ("Samples").getChildFile (juce::File (s.path).getRelativePathFrom (testRoot().getChildFile ("Library"))).getFullPathName();
            here.push_back (s);
        }
        int usable = 0;
        for (auto& s : here) if (s.isUsable()) ++usable;
        gg::SoundInfo* hideMe = nullptr;
        for (auto& s : here) if (s.isUsable() && s.cat == gg::Cat::snare && hideMe == nullptr) hideMe = &s;
        hideMe->hidden = true;
        const auto hiddenPath = hideMe->path;
        gg::SoundInfo gone;                      // on a drive that isn't plugged in at home today (kept aside)
        gone = here.front();
        gone.path = "vol|9999-0000|Old Drive|Kicks/Far Kick.wav";
        gone.cat = gg::Cat::kick;
        gone.hidden = false;
        gone.rating = 0;
        const auto home = cl::homeLibraryOf (here, { gone }, nullptr, "Home PC", gg::drives::now());
        const auto bytes = cl::packLibrary (home);
        const auto back = cl::unpackLibrary (bytes);
        bool portable = true, same = back.has_value();
        if (back)
            for (size_t i = 0; i < back->sounds.size() && same; ++i)
            {
                const auto& b = back->sounds[i];
                portable = portable && b.path.startsWith ("vol|");
                for (auto& s : here)
                    if (gg::drives::portable (s.path) == b.path)
                        same = same && s.cat == b.cat && s.pitchHz == b.pitchHz && s.ringMs == b.ringMs && s.traits.punch == b.traits.punch
                                    && s.rating == b.rating && s.pack == b.pack && s.measureVersion == b.measureVersion;
            }
        check (back.has_value() && (int) back->sounds.size() == usable - 1 + 1 && back->computer == "Home PC",
               "the home list: every sound a kit could use (" + juce::String (back ? (int) back->sounds.size() : -1) + "), with what was measured");
        check (same, "each sound's measurements and marks come through as they were");
        check (portable, "each sound is kept by its drive (another letter on the laptop is fine)");
        bool hiddenOut = true;
        if (back) for (auto& b : back->sounds) if (b.path == gg::drives::portable (hiddenPath)) hiddenOut = false;
        check (hiddenOut, "a sound you hid isn't in the home list");
        check (cl::packLibrary (home).getSize() == bytes.getSize() && cl::packLibrary (home) == bytes, "the same sounds make the same list (an unchanged list isn't sent again)");
        check (bytes.getSize() < 64 * 1024, "the list is small (" + juce::String ((int) bytes.getSize()) + " bytes)");

        // ---- the laptop: the same sounds, wherever the SanDisk is
        const auto laptopDrive = root.getChildFile ("D");
        plugIn (laptopDrive);
        const auto away = cl::placeHere (*back, gg::drives::now());
        bool onD = true;
        for (auto& s : *away.sounds)
            if (! s.path.startsWith ("vol|9999")) onD = onD && juce::File (s.path).isAChildOf (laptopDrive);
        check (onD && away.notHere == 1, "away with the SanDisk as D:: every sound is found on D: (the one on a drive left at home isn't)");
        unplug();
        const auto unplugged = cl::placeHere (*back, gg::drives::now());
        check (unplugged.notHere == (int) back->sounds.size() && ga::isPortable (unplugged.sounds->front().path),
               "away without the SanDisk: the sounds are kept by their drive (played by stand-ins)");

        // picked from the home list: the very same samples it picks at home
        {
            gg::KitOptions o;
            o.genre = gg::Genre::trap;
            o.character = gg::genreCenter (o.genre);
            o.key = 21;
            plugIn (sanDisk);
            gg::SoundList atHomeList;
            for (auto& s : here) if (! s.hidden) atHomeList.push_back (s);
            const auto atHome = gg::KitGenerator (std::make_shared<const gg::SoundList> (atHomeList), o).generateAll (11);
            plugIn (laptopDrive);
            plugIn (sanDisk);
            const auto list = *cl::unpackLibrary (cl::packLibrary (cl::homeLibraryOf (here, {}, nullptr, "Home PC", gg::drives::now())));
            plugIn (laptopDrive);
            const auto onLaptop = gg::KitGenerator (cl::placeHere (list, gg::drives::now()).sounds, o).generateAll (11);
            bool sameKits = atHome.size() == 4 && onLaptop.size() == 4;
            for (size_t k = 0; sameKits && k < 4; ++k)
                for (int s = 0; s < gg::numSlots; ++s)
                {
                    const auto& a = atHome[k].slots[(size_t) s];
                    const auto& b = onLaptop[k].slots[(size_t) s];
                    auto inPack = [] (const juce::String& p) { return p.fromFirstOccurrenceOf ("Samples/", false, false); };   // (E: at home, D: away)
                    sameKits = sameKits && a.path.isEmpty() == b.path.isEmpty() && inPack (a.path) == inPack (b.path)
                                        && std::abs (a.autoTune - b.autoTune) < 0.001f;
                }
            check (sameKits, "the laptop picks the very same samples (and tuning) from the home list as the home computer does");
        }

        // ---- the step that keeps a folder and the cloud the same (both computers' changes, nothing lost)
        {
            std::vector<ga::Item> inCloud { item ("gg.kit", "a", "A", 2, "A2"), item ("gg.kit", "b", "B", 1, "B1"), item ("gg.kit", "c", "C", 3, "C3"),
                                            item ("gg.kit", "d", "D", 1, "D1"), item ("gg.kit", "e", "E", 4, "E4"), item ("gg.kit", "x", "X", 1, "X1") };
            std::map<juce::String, juce::String> mine { { "a", "A1" }, { "b", "B2" }, { "c", "C2" }, { "e", "E4" }, { "f", "F1" },
                                                       { "g", "G1" }, { "h", "H2" }, { "x", "Xmine" } };
            cl::ItemStates st { { "a", { 1, cl::hashOf ("A1") } }, { "b", { 1, cl::hashOf ("B1") } }, { "c", { 2, cl::hashOf ("C1") } },
                                { "e", { 4, cl::hashOf ("E4") } }, { "g", { 1, cl::hashOf ("G1") } }, { "h", { 1, cl::hashOf ("H1") } } };
            const auto p = cl::plan (inCloud, mine, st, { "x" });
            auto downloads = [&p] (const juce::String& id) { for (auto& i : p.download) if (i.id == id) return true; return false; };
            check (downloads ("a"), "changed on the other computer only: it comes down");
            check (p.upload.contains ("b"), "changed here only: it goes up");
            check (p.keepBoth.contains ("c"), "changed on both: both are kept");
            check (downloads ("d"), "new on the other computer: it comes down");
            check (! downloads ("e") && ! p.upload.contains ("e"), "the same on both: nothing to do");
            check (p.upload.contains ("f"), "new here: it goes up");
            check (p.removeHere.contains ("g"), "deleted on the other computer, not changed here: it goes here too");
            check (p.upload.contains ("h") && ! p.removeHere.contains ("h"), "deleted there but changed here: yours is kept (and goes up)");
            check (! downloads ("x") && ! p.upload.contains ("x"), "one waiting for you to choose is left alone");
        }

        // ---- turned on, as the home computer (offline: nothing reaches a real cloud)
        auto settings = ga::loadSettings();
        settings.code = ga::newSyncCode();
        settings.serverUrl = "http://127.0.0.1:9";
        settings.role = ga::Role::home;
        settings.deviceName = "Home PC";
        ga::saveSettings (settings);
        check (cl::Link::isOn() && cl::Link::isHome(), "on, as the home computer");
        plugIn (sanDisk);
        {
            cl::Link link;
            link.publishLibrary (here, { gone }, nullptr);
            const auto lib = link.sync.item ("gg.library", "home");
            check (lib && (int) juce::JSON::parse (lib->data).getProperty ("count", 0) == usable,
                   "the home computer puts its list in the cloud (kept here until it's online)");
            const int waiting = link.waiting();
            link.publishLibrary (here, { gone }, nullptr);
            check (link.waiting() == waiting && link.sync.item ("gg.library", "home")->data == lib->data, "the same list isn't sent twice");

            // ---- kits
            gg::KitOptions o;
            o.genre = gg::Genre::boomBap;
            o.character = gg::genreCenter (o.genre);
            auto kit = gg::KitGenerator (sounds, o).generateAll (3)[0];
            kit.name = "Cloud Kit";
            const auto kitFile = gg::kitstore::save (kit);
            link.kitsChanged();
            auto it = link.sync.item ("gg.kit", kit.id);
            check (it && it->data == kitFile.loadFileAsString() && it->name == "Cloud Kit", "saving a kit puts it in the cloud");

            // a kit picked on the laptop, its sounds on the SanDisk (D: there): opens at home with its sounds on E:
            auto lap = kit;
            lap.id = "lapkit000001";
            lap.name = "Beach Kit";
            lap.pickedAway = true;
            plugIn (laptopDrive);
            for (auto& sl : lap.slots)
                if (! sl.isEmpty())
                    sl.path = laptopDrive.getChildFile ("Samples").getChildFile (juce::File (sl.path).getRelativePathFrom (testRoot().getChildFile ("Library"))).getFullPathName();
            const auto lapText = juce::JSON::toString (lap.toVar());
            plugIn (sanDisk);
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.kit", lap.id, lap.name, 1, lapText)); });
            link.keepInStep();
            auto got = cloudtest::savedKit (lap.id);
            bool onE = got.has_value();
            if (got) for (auto& sl : got->slots) if (! sl.isEmpty()) onE = onE && juce::File (sl.path).isAChildOf (sanDisk);
            check (got.has_value() && got->pickedAway && got->name == "Beach Kit", "a kit saved on the laptop is in MY KITS at home (marked as picked away)");
            check (onE, "at home it's built from the real files (the SanDisk is E: here)");
            check (got && gg::kitstore::folderFor (got->genre).getChildFile ("Beach Kit.ggkit").loadFileAsString() == lapText,
                   "its file is the laptop's exactly (Song Savant's drum card reads it there)");

            // changed there: the new copy comes down, the old one is kept in Kit Backups
            const int kb = cloudtest::kitBackups();
            lap.bpm = 97;
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.kit", lap.id, lap.name, 2, juce::JSON::toString (lap.toVar()))); });
            link.keepInStep();
            got = cloudtest::savedKit (lap.id);
            check (got && std::abs (got->bpm - 97) < 0.01 && cloudtest::kitBackups() == kb + 1, "changed on the laptop: the new copy comes down (the old one is in Kit Backups)");

            // deleted there: gone here too, with a copy kept
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.kit", lap.id, lap.name, 3, {}, true)); });
            link.keepInStep();
            check (! cloudtest::savedKit (lap.id).has_value() && cloudtest::kitBackups() == kb + 2, "deleted on the laptop: deleted here, with a copy in Kit Backups");

            // deleted here: deleted in the cloud
            for (auto& [f, k] : gg::kitstore::listSaved()) if (k.id == kit.id) gg::kitstore::remove (f);
            link.kitDeleted (kit.id);
            link.keepInStep();
            check (! link.sync.item ("gg.kit", kit.id).has_value() && ! cloudtest::savedKit (kit.id).has_value(), "a kit deleted here is deleted in the cloud (and doesn't come back)");

            // ---- My Grooves
            mg::reloadForTests();
            const auto gid = mg::save (gg::grooveFor ("boombap1"), "Cloud Groove", gg::Genre::boomBap, "hiphop.boombap");
            link.groovesChanged();
            auto gi = link.sync.item ("gg.groove", gid);
            check (gid.isNotEmpty() && gi && gi->data == mg::fileText (gid) && gi->name == "Cloud Groove", "saving a My Groove puts it in the cloud");
            const auto base = mg::fileText (gid);

            const auto lapId = "my.laptopgroove00000000000000000001";
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.groove", lapId, "Road Groove", 1, cloudtest::grooveText (base, lapId, "Road Groove", 0.1))); });
            link.keepInStep();
            check (mg::find (lapId) != nullptr && mg::find (lapId)->name == "Road Groove", "a groove saved on the laptop is in MY GROOVES at home");

            const int gb = cloudtest::grooveBackupsWhy ("before the cloud brought a newer copy");
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.groove", lapId, "Road Groove", 2, cloudtest::grooveText (base, lapId, "Road Groove", 0.2))); });
            link.keepInStep();
            check (mg::find (lapId) != nullptr && std::abs (mg::find (lapId)->swing - 0.2f) < 0.001f
                     && cloudtest::grooveBackupsWhy ("before the cloud brought a newer copy") == gb + 1,
                   "changed on the laptop: the new copy comes down (the old one is in Backups)");

            // changed on both before either synced: yours stays as "Name (Home PC)", the laptop's takes its place
            mg::update (lapId, mg::find (lapId)->hits, 0.25f);
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.groove", lapId, "Road Groove", 3, cloudtest::grooveText (base, lapId, "Road Groove", 0.3))); });
            link.keepInStep();
            const gg::Groove* copy = nullptr;
            for (auto& e : mg::list()) if (e.groove->name == "Road Groove (Home PC)") copy = e.groove.get();
            check (copy != nullptr && std::abs (copy->swing - 0.25f) < 0.001f && std::abs (mg::find (lapId)->swing - 0.3f) < 0.001f,
                   "changed on both computers: yours is kept as \"Road Groove (Home PC)\", the laptop's as \"Road Groove\"");

            // a clash the cloud found: you choose, nothing is lost
            {
                const auto cid = "my.clashgroove000000000000000000001";
                const auto mineText = cloudtest::grooveText (base, cid, "Clash Groove", 0.05);
                bool written = false;
                mg::putFromCloud (mineText, written);
                cloudtest::editCopy ([&] (auto& items, auto& clashes)
                {
                    auto t = item ("gg.groove", cid, "Clash Groove", 2, cloudtest::grooveText (base, cid, "Clash Groove", 0.15));
                    cloudtest::putItem (items, t);
                    juce::DynamicObject::Ptr c = new juce::DynamicObject();
                    auto m = item ("gg.groove", cid, "Clash Groove", 1, mineText);
                    m.device = ga::loadSettings().deviceId;
                    c->setProperty ("mine", m.toVar());
                    c->setProperty ("files", juce::Array<juce::var>());
                    c->setProperty ("theirs", t.toVar());
                    clashes.add (juce::var (c.get()));
                });
                link.keepInStep();
                auto list = link.clashes();
                check (list.size() == 1 && list[0].name == "Clash Groove" && std::abs (mg::find (cid)->swing - 0.05f) < 0.001f,
                       "saved on both computers at once: it waits for you (your copy untouched)");
                link.keep ("gg.groove", cid, cl::Link::Keep::both);
                int named = 0;
                for (auto& e : mg::list()) if (e.groove->name.startsWith ("Clash Groove")) ++named;
                check (link.clashes().empty() && named == 2 && std::abs (mg::find (cid)->swing - 0.15f) < 0.001f,
                       "KEEP BOTH: the other computer's copy and yours, side by side");
            }

            // ON PURPOSE marks for My Grooves go across too
            {
                struct Hear : cl::Link::Listener { juce::String got; void onPurposeArrived (const juce::String& j) override { got = j; } } hear;
                link.addListener (&hear);
                cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.groove", cl::onPurposeId, "ON PURPOSE marks", 5, "{\"my.b\": [\"tip2\"]}")); });
                link.keepInStep();
                check (hear.got.contains ("my.b"), "the laptop's ON PURPOSE marks come down");
                hear.got.clear();
                link.onPurposeChanged ("{\"my.a\": [\"tip1\"]}");
                check (link.sync.item ("gg.groove", cl::onPurposeId)->data.contains ("my.a"), "the coach's ON PURPOSE marks go up");
                link.keepInStep();
                check (hear.got.isEmpty(), "(and don't come back as news)");
                link.removeListener (&hear);
            }

            // deleted there: gone here (a copy in Backups)
            cloudtest::editCopy ([&] (auto& items, auto&) { cloudtest::putItem (items, item ("gg.groove", lapId, "Road Groove", 9, {}, true)); });
            link.keepInStep();
            check (mg::find (lapId) == nullptr && mg::backups().front().name == "Road Groove", "deleted on the laptop: deleted here, with a copy in Backups");

            // ---- TAKE ON TRIP: a kit's real sounds go up (the home computer)
            {
                gg::KitOptions ko;
                ko.genre = gg::Genre::trap;
                ko.character = gg::genreCenter (ko.genre);
                gg::SoundList onE;
                for (auto& s2 : here) if (! s2.hidden) onE.push_back (s2);
                auto trip = gg::KitGenerator (std::make_shared<const gg::SoundList> (onE), ko).generateAll (5)[0];
                trip.name = "Trip Kit";
                gg::kitstore::save (trip);
                link.kitsChanged();
                link.takeOnTrip (trip, true);
                for (int i = 0; i < 600 && link.isPacking(); ++i) juce::Thread::sleep (20);
                const auto packed = link.sync.item ("gg.packed", trip.id);
                int sounds = 0, files = 0;
                if (packed)
                    { const auto pv = juce::JSON::parse (packed->data); const auto pl = pv.getProperty ("sounds", {}); if (auto* a2 = pl.getArray()) sounds = a2->size(); }
                int filled = 0;
                for (auto& sl : trip.slots) if (! sl.isEmpty()) ++filled;
                const auto out = link.sync.folder().getChildFile ("packed/out");
                files = out.getNumberOfChildFiles (juce::File::findFiles, "*.flac");
                juce::int64 bytesUp = 0;
                for (auto& f : out.findChildFiles (juce::File::findFiles, false, "*.flac")) bytesUp += f.getSize();
                check (packed.has_value() && sounds == filled && files > 0 && files <= filled,
                       "TAKE ON TRIP packs the kit's real sounds (" + juce::String (sounds) + " sounds, " + juce::String ((int) (bytesUp / 1024)) + " KB)");
                check (link.isPacked (trip.id), "MY KITS shows it as taken on the trip");
                // (as if the laptop had downloaded them: the same files in its "in" folder)
                const auto in = link.sync.folder().getChildFile ("packed/in");
                in.createDirectory();
                for (auto& f : out.findChildFiles (juce::File::findFiles, false, "*.flac")) f.copyFileTo (in.getChildFile (f.getFileName()));
                tripKit = trip;
            }

            // tidy up (the screenshots' MY GROOVES)
            for (auto& e : mg::list()) mg::remove (e.groove->id);
            for (auto& [f, k] : gg::kitstore::listSaved()) gg::kitstore::remove (f);
        }

        // ---- the laptop: Groove Grabber builds from the home computer's list
        settings.role = ga::Role::away;
        settings.deviceName = "Laptop";
        ga::saveSettings (settings);
        {
            plugIn (laptopDrive);
            // the list that came down last time (kept on this computer)
            gg::SoundList few;
            for (auto& s : back->sounds)
                if ((s.pack == back->sounds.front().pack || s.cat != gg::Cat::kick) && ! s.path.startsWith ("vol|9999")) few.push_back (s);
            cl::HomeLibrary h = *back;
            h.sounds = few;
            const auto blob = cl::packLibrary (h);
            juce::SharedResourcePointer<cl::Link> link;
            link->sync.folder().getChildFile ("home-library.gz").replaceWithData (blob.getData(), blob.getSize());
            GrooveGrabberProcessor proc;
            check (ga::isInstalled (ga::apps::grooveGrabber), "Groove Grabber says it's on this computer (so the other apps offer it)");
            proc.startCloud();
            check (proc.pickingFromHome() && proc.soundsForKits()->size() == few.size(), "away: kits are picked from the home computer's list");
            proc.generate (false);
            bool fromList = proc.kits.size() == 4, marked = true;
            std::set<juce::String> listed;
            for (auto& s : *proc.soundsForKits()) listed.insert (s.path);
            for (auto& k : proc.kits)
            {
                marked = marked && k.pickedAway;
                for (auto& sl : k.slots) if (! sl.isEmpty() && ! gg::isBankSlot ((gg::Slot) (&sl - k.slots.data()))) fromList = fromList && listed.count (sl.path) > 0;
            }
            check (fromList, "every sound in the four kits is from the home list (found on the SanDisk as D:)");
            check (marked, "the kits say they were picked away from home");

            // hearing them: the SanDisk plugged in, the real files; unplugged, stand-ins (and a packed kit's real sounds)
            const auto& k0 = proc.kits[0];
            juce::String some;
            for (auto& sl : k0.slots) if (! sl.isEmpty() && ! gg::isBankSlot ((gg::Slot) (&sl - k0.slots.data()))) { some = sl.path; break; }
            const auto onLaptopDrive = laptopDrive;
            sanDisk.copyDirectoryTo (onLaptopDrive);          // (the SanDisk's files, as D: on the laptop)
            plugIn (laptopDrive);
            check (link->heardAs (some) == cl::Link::Heard::file && link->standIns (k0) == 0, "the SanDisk plugged in: every pad plays the real sample");
            unplug();
            link->awayLibrary();
            std::vector<gg::Kit> sketch;
            for (auto& k : proc.kits)
            {
                gg::Kit c = k;
                for (auto& sl : c.slots) if (! sl.isEmpty()) sl.path = gg::drives::portable (sl.path, { { "1A2B-3C4D", "SanDisk Extreme", laptopDrive, false, true } });
                sketch.push_back (c);
            }
            const auto missing = sketch[0][gg::Slot::kick].path;
            check (ga::isPortable (missing) && link->heardAs (missing) == cl::Link::Heard::standIn && link->standIns (sketch[0]) > 0,
                   "the SanDisk left at home: the pads play stand-ins (a sketch kit: " + juce::String (link->standIns (sketch[0])) + " sounds)");
            const auto heard = gg::render::sound (missing, gg::Cat::kick, {}, 44100.0);
            check (heard.getNumSamples() > 0 && heard.getMagnitude (0, heard.getNumSamples()) > 0.1f, "a stand-in plays (the kick pad isn't silent)");
            // the kit taken on the trip: its real sounds, without the drive
            proc.startCloud();
            bool allPacked = tripKit.isValid();
            for (auto& sl : tripKit.slots)
                if (! sl.isEmpty())
                {
                    const auto where = gg::drives::portable (sl.path, { { "1A2B-3C4D", "SanDisk Extreme", sanDisk, false, true } });
                    allPacked = allPacked && link->heardAs (where) == cl::Link::Heard::packed;
                }
            check (allPacked, "a kit taken on the trip plays your real sounds without the drive");
            {
                juce::String where;
                juce::File real;
                for (auto& sl : tripKit.slots)
                    if (! sl.isEmpty()) { where = gg::drives::portable (sl.path, { { "1A2B-3C4D", "SanDisk Extreme", sanDisk, false, true } }); real = sl.path; break; }
                gg::render::forgetSubstitutes();
                gg::RenderParams raw;
                raw.normalise = false;
                const auto a = gg::render::sound (where, gg::Cat::kick, raw, 44100.0);
                juce::AudioFormatManager fm;
                fm.registerBasicFormats();
                std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (real));
                bool sameSound = r != nullptr && a.getNumSamples() > 0;
                if (sameSound)
                {
                    juce::AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples);
                    r->read (&b, 0, b.getNumSamples(), 0, true, true);
                    sameSound = std::abs (a.getMagnitude (0, 0, a.getNumSamples()) - b.getMagnitude (0, 0, b.getNumSamples())) < 0.01f;
                }
                check (sameSound, "(the packed sound is the real one, not a stand-in)");
            }
            link->turnOff();
            check (! cl::Link::isOn() && ! proc.pickingFromHome(), "TURN OFF HERE: back to this computer's own library");
        }

        // ---- kits and My Grooves saved before the cloud was on go up as soon as it starts, not only after the next save
        // (1.0.42: the home computer turned on with an empty cloud sent nothing, so the laptop found nothing)
        {
            gg::KitOptions o;
            o.genre = gg::Genre::rock;
            o.character = gg::genreCenter (o.genre);
            auto kit = gg::KitGenerator (sounds, o).generateAll (5)[0];
            kit.name = "Saved Before";
            const auto kitFile = gg::kitstore::save (kit);
            const auto gid = mg::save (gg::grooveFor ("boombap1"), "Saved Before Groove", gg::Genre::boomBap, "hiphop.boombap");
            auto on = ga::loadSettings();
            on.code = ga::newSyncCode();
            on.serverUrl = "http://127.0.0.1:9";
            on.role = ga::Role::home;
            on.deviceName = "Home PC";
            ga::saveSettings (on);
            cl::Link link;
            link.start();
            const auto until = juce::Time::getMillisecondCounter() + 5000;
            while (juce::Time::getMillisecondCounter() < until && ! (link.sync.item ("gg.kit", kit.id) && link.sync.item ("gg.groove", gid) && link.lastError().isNotEmpty()))
                juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
            const auto k = link.sync.item ("gg.kit", kit.id);
            const auto g = link.sync.item ("gg.groove", gid);
            check (k && k->data == kitFile.loadFileAsString() && g && g->data == mg::fileText (gid),
                   "a kit and a My Groove saved before the cloud was on go up as soon as it starts");
            check (link.lastSynced() <= 0 && link.lastError().isNotEmpty(), "offline, the sync says so (" + link.lastError() + "), it doesn't just wait");
            link.turnOff();
            gg::kitstore::remove (kitFile);
            mg::remove (gid);
        }
        ga::setVolumesForTests (nullptr);
        ga::setHomeForTests ({});
        gg::drives::forget();
    }

    void testSongImport (const juce::File& dir);

    // A smaller kit plays a bigger kit's pattern: a sound it hasn't got falls back (Kick 2 -> Kick, FX 4 -> FX 2...),
    // in the pads and in the MIDI it hands out; pads it left empty on purpose stay silent
    void testFallback()
    {
        section ("Second sounds fall back on a smaller kit");
        using S = gg::Slot;
        gg::Kit k;
        k.size = 17;
        for (auto s : { S::kick, S::snare, S::clap, S::rim, S::closedHat, S::openHat, S::fx1, S::fx2, S::perc1, S::tomLow })
            k[s].path = "/x/" + gg::slotId (s) + ".wav";
        check (k.soundingSlot (S::fx4) == S::fx2 && k.soundingSlot (S::fx3) == S::fx1 && k.soundingSlot (S::clap2) == S::clap
               && k.soundingSlot (S::rim2) == S::rim && k.soundingSlot (S::openHat2) == S::openHat && k.soundingSlot (S::kick2) == S::kick
               && k.soundingSlot (S::perc4) == S::perc1 && k.soundingSlot (S::crash2) == S::count && k.soundingSlot (S::bass808_2) == S::count,
               "a 17-sound kit: FX 4 plays FX 2, FX 3 FX 1, Clap 2 the clap, Perc 4 the first perc; none for a sound it hasn't got either");
        check (k.soundingSlot (S::perc2) == S::count && k.soundingSlot (S::fx2) == S::fx2 && k.soundingSlot (S::kick) == S::kick,
               "its own empty pads stay silent (PERC 1: no Perc 2), its own sounds play");
        const auto* fx4Pad = gg::padForNote (68);
        const auto* snare2Pad = gg::padForNote (40);
        check (fx4Pad != nullptr && snare2Pad != nullptr && k.padSound (*fx4Pad).slot == S::fx2 && ! k.padSound (*fx4Pad).shaped
               && k.padSound (*snare2Pad).slot == S::snare && k.padSound (*snare2Pad).shaped,
               "pad 68 (FX 4) plays FX 2; Snare 2's stand-in is as before (the snare, a little quieter)");
        gg::Kit big = k;
        big.size = 32;
        big[S::fx4].path = "/x/fx4.wav";
        check (big.soundingSlot (S::fx4) == S::fx4 && big.soundingSlot (S::fx3) == S::count,
               "a 32-sound kit plays its own FX 4; its FX 3 left empty (FX) stays silent");
        // the MIDI: notes the kit's files don't cover go on what they fall back to
        gg::Groove g;
        g.bars = 1;
        g.hits = { { 0.0, S::fx4, 1.0f }, { 1.0, S::clap2, 1.0f }, { 2.0, S::snare2, 1.0f }, { 3.0, S::kick, 1.0f } };
        auto notesOf = [] (const juce::MemoryBlock& midi)
        {
            std::vector<int> n;
            juce::MemoryInputStream in (midi, false);
            juce::MidiFile mf;
            if (mf.readFrom (in))
                for (int t = 0; t < mf.getNumTracks(); ++t)
                    for (const auto* e : *mf.getTrack (t))
                        if (e->message.isNoteOn() && e->message.getTimeStamp() < mf.getTimeFormat() * 4.0 - 1) n.push_back (e->message.getNoteNumber());
            std::sort (n.begin(), n.end());
            return n;
        };
        check (notesOf (gg::grooveToMidi (g, 90, 0, 1, &k)) == std::vector<int> { 36, 39, 40, 57 }
               && notesOf (gg::grooveToMidi (g, 90, 0, 1)) == std::vector<int> { 36, 40, 63, 68 }
               && notesOf (gg::grooveToMidi (g, 90, 0, 1, &big)) == std::vector<int> { 36, 40, 63, 68 },
               "the MIDI for a 17-sound kit puts FX 4 on FX 2's note and Clap 2 on the clap's (Snare 2 keeps its pad); a 32-sound kit's keeps them");
    }

    // A pattern's length and feel: - BAR / + BAR, half time, double time
    void testBarsAndFeel()
    {
        section ("Bars, half time, double time");
        using S = gg::Slot;
        auto barHits = [] (const gg::Groove& g, int bar)
        {
            std::vector<gg::GrooveHit> out;
            for (const auto& h : g.hits)
                if (h.beat >= bar * 4.0 - 1e-6 && h.beat < bar * 4.0 + 4.0 - 1e-6) out.push_back ({ h.beat - bar * 4.0, h.slot, h.velocity });
            return out;
        };
        auto onGridOk = [] (const gg::Groove& g)
        {
            std::map<std::pair<int, int>, std::vector<double>> steps;
            for (const auto& h : g.hits)
            {
                if (h.beat < 0 || h.beat >= g.lengthBeats() - 1e-6) return false;
                steps[{ (int) h.slot, (int) std::floor (h.beat * 4.0 + 1e-6) }].push_back (h.beat);
            }
            for (const auto& [k, beats] : steps)
            {
                if (beats.size() > 3) return false;
                for (size_t i = 0; i < beats.size(); ++i)
                    if (std::abs (beats[i] - (k.second * 0.25 + (double) i * 0.25 / (double) beats.size())) > 1e-6) return false;
            }
            return true;
        };
        // A B: a beat, then the same beat with a fill at the end
        gg::Groove ab;
        ab.id = "test.ab";
        ab.bars = 2;
        ab.hits = { { 0.0, S::kick, 1.0f }, { 1.0, S::snare, 1.0f }, { 3.0, S::snare, 1.0f },
                    { 4.0, S::kick, 1.0f }, { 5.0, S::snare, 1.0f }, { 7.0, S::snare, 1.0f }, { 7.5, S::tomLow, 0.9f } };
        const auto aba = gg::withBars (ab, 3), abab = gg::withBars (aba, 4);
        check (aba.bars == 3 && gg::sameHits (barHits (aba, 2), barHits (ab, 0)) && abab.bars == 4 && gg::sameHits (barHits (abab, 3), barHits (ab, 1))
               && gg::barPeriod (abab) == 2, "+ BAR carries the pattern on from its start: A B, A B A, A B A B");
        const auto back = gg::withBars (abab, 2);
        check (back.bars == 2 && gg::sameHits (back.hits, ab.hits) && gg::withBars (ab, 9).bars == gg::maxBars && gg::withBars (ab, 0).bars == 1,
               "- BAR takes the last bar off; 1 to 4 bars");
        gg::Groove a = ab;
        a.bars = 1;
        a.hits = barHits (ab, 0);
        const auto aaaa = gg::withBars (a, 4);
        check (aaaa.bars == 4 && aaaa.hits.size() == a.hits.size() * 4 && gg::barPeriod (aaaa) == 1, "a 1-bar groove, 4 bars of it");

        // half time and double time: the kick and snare spread out or squeeze in, the hats keep their pace
        gg::Groove beat;
        beat.id = "test.beat";
        beat.bars = 1;
        beat.swing = 0.1f;
        beat.hits = { { 0.0, S::kick, 1.0f }, { 2.5, S::kick, 0.9f }, { 1.0, S::snare, 1.0f }, { 3.0, S::snare, 1.0f } };
        for (int e = 0; e < 8; ++e) beat.hits.push_back ({ e * 0.5, S::closedHat, e % 2 == 0 ? 1.0f : 0.5f });
        gg::sortHits (beat.hits);
        auto beatsOf = [] (const gg::Groove& g, S slot) { std::vector<double> b; for (const auto& h : g.hits) if (h.slot == slot) b.push_back (h.beat); return b; };
        const auto half = gg::halfTime (beat);
        check (half.bars == 2 && beatsOf (half, S::snare) == std::vector<double> { 2.0, 6.0 } && beatsOf (half, S::kick) == std::vector<double> { 0.0, 5.0 }
               && beatsOf (half, S::closedHat).size() == 16 && beatsOf (half, S::closedHat)[1] == 0.5 && std::abs (half.swing - 0.1f) < 1e-6f,
               "half time: 2 bars, the snare on 3, the hats still 8ths all the way");
        const auto dbl = gg::doubleTime (beat);
        check (dbl.bars == 1 && beatsOf (dbl, S::snare) == std::vector<double> { 0.5, 1.5, 2.5, 3.5 } && beatsOf (dbl, S::kick) == std::vector<double> { 0.0, 1.25, 2.0, 3.25 }
               && beatsOf (dbl, S::closedHat).size() == 8, "double time: the same bar, the snare on every &, the hats as they were");
        check (gg::sameHits (gg::withTimeFeel (beat, 0).hits, beat.hits) && gg::withTimeFeel (beat, -1).bars == 2, "TIME: as it is, half, double");
        // a roll squeezed into one step stays a step's roll; every built-in groove stays on the grid either way
        gg::Groove roll = beat;
        roll.hits = { { 0.0, S::kick, 1.0f }, { 0.125, S::kick, 0.7f }, { 0.25, S::kick, 0.8f } };
        const auto rd = gg::doubleTime (roll);
        bool allOnGrid = onGridOk (rd) && gg::stepHits (rd, S::kick, 0).count == 3;
        for (const auto& g : gg::allGrooves())
        {
            const auto h = gg::halfTime (g), d = gg::doubleTime (g);
            if (! onGridOk (h) || ! onGridOk (d) || h.bars != g.bars * 2 || d.bars != g.bars)
            {
                allOnGrid = false;
                std::cout << "    (" << g.id << " off the grid)" << std::endl;
            }
        }
        check (allOnGrid, "half and double time stay on the grid (a step holds 1, 2 or 3 hits), for every built-in groove");

        // HALF SPEED: each step plays as an 8th. The MIDI puts the hits twice as far apart; the player takes twice as
        // long over each step, and its playhead stays on the grid's steps
        {
            gg::Groove hs = beat;
            hs.halfSpeed = true;
            const auto midi = gg::grooveToMidi (hs, 140, 0.0f, 1);
            juce::MemoryInputStream in (midi, false);
            juce::MidiFile mf;
            std::vector<double> snareBeats;
            double end = 0;
            if (mf.readFrom (in))
                for (int t = 0; t < mf.getNumTracks(); ++t)
                    for (const auto* e : *mf.getTrack (t))
                    {
                        if (e->message.isNoteOn() && e->message.getNoteNumber() == gg::mainNoteForSlot (S::snare))
                            snareBeats.push_back (e->message.getTimeStamp() / mf.getTimeFormat());
                        if (e->message.isEndOfTrackMetaEvent()) end = juce::jmax (end, e->message.getTimeStamp() / mf.getTimeFormat());
                    }
            check (snareBeats == std::vector<double> { 2.0, 6.0 } && std::abs (end - 8.0) < 1e-6 && std::abs (hs.playedBeats() - 8.0) < 1e-9,
                   "HALF SPEED: the MIDI has the snare on 3 of each bar (steps as 8ths), 1 bar of steps = 2 bars");
            auto beatAfter = [] (const gg::Groove& g, double seconds, double seekTo)
            {
                gg::KitPlayer player;
                player.prepare (44100.0, 512);
                player.setFollowHost (false);
                player.setGroove (&g);
                player.setTempo (120.0);
                player.setGroovePlaying (true);
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer none;
                buf.clear();
                player.process (buf, none, {});          // (the start)
                if (seekTo >= 0) player.seekGroove (seekTo);
                for (int done = 0; done < (int) (seconds * 44100.0); done += 512) { buf.clear(); player.process (buf, none, {}); }
                return player.getGrooveBeat();
            };
            const double normal = beatAfter (beat, 1.0, -1), half = beatAfter (hs, 1.0, -1), seeked = beatAfter (hs, 0.5, 2.0);
            check (std::abs (normal - 2.0) < 0.05 && std::abs (half - 1.0) < 0.05 && std::abs (seeked - 2.5) < 0.05,
                   "HALF SPEED: the player moves through the steps at half speed (" + juce::String (normal, 2) + " / " + juce::String (half, 2)
                   + " grid beats in a second at 120), and a seek lands on the step asked (" + juce::String (seeked, 2) + ")");
        }
    }

    void testSongAnalysis()
    {
        section ("Song tempo and key");
        ggtest::Synth s;
        const double sr = 22050;
        s.sr = sr;
        const double bpm = 120, spb = sr * 60.0 / bpm;
        juce::AudioBuffer<float> song (1, (int) (sr * 20));
        song.clear();
        auto kick = s.kick (50, 0.2f, 0.5f), hat = s.hat (0.03f);
        for (int b = 0; b < 38; ++b)
        {
            const int at = (int) (b * spb);
            song.addFrom (0, at, kick, 0, 0, juce::jmin (kick.getNumSamples(), song.getNumSamples() - at), 0.8f);
            const int at2 = (int) ((b + 0.5) * spb);
            if (at2 < song.getNumSamples())
                song.addFrom (0, at2, hat, 0, 0, juce::jmin (hat.getNumSamples(), song.getNumSamples() - at2), 0.3f);
        }
        // an A minor pad: A C E + a bass A
        for (int i = 0; i < song.getNumSamples(); ++i)
        {
            const float t = (float) (i / sr);
            float v = 0;
            for (float f : { 220.0f, 261.63f, 329.63f, 110.0f, 440.0f })
                v += std::sin (juce::MathConstants<float>::twoPi * f * t) * 0.06f;
            song.addSample (0, i, v);
        }
        const double tempo = gg::detectTempo (song.getReadPointer (0), song.getNumSamples(), sr);
        check (std::abs (tempo - 120) < 1.5, "tempo 120, got " + juce::String (tempo));
        float conf = 0;
        const int key = gg::detectKey (song.getReadPointer (0), song.getNumSamples(), sr, conf);
        check (key == 21, "key A minor, got " + gg::keyName (key));

        // IMPORT SONG: the same song as a bounce
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GrooveGrabberTests").getChildFile ("Import");
        dir.deleteRecursively();
        dir.createDirectory();
        {
            const auto wav = dir.getChildFile ("Late Night Mix.wav");
            ggtest::Synth::write (wav, song, sr);
            const auto r = gg::importSong (wav);
            check (r.ok && r.from == gg::ImportedSong::From::audio && std::abs (r.bpm - 120) < 1.5 && r.key == 21 && r.name == "Late Night Mix",
                   "import a bounce: its tempo and key (" + r.summary() + ")");
        }
        check (std::abs (gg::otherTempo (88) - 176) < 0.01 && std::abs (gg::otherTempo (140) - 70) < 0.01 && gg::otherTempo (120) == 0,
               "a tempo heard in audio offers double (slow) or half (fast)");
        testSongImport (dir);
    }

    // IMPORT SONG from MIDI (a DAW's export, a pattern), Song Savant and Key Compass files
    void testSongImport (const juce::File& dir)
    {
        section ("Import a song");
        auto fileOf = [] (const std::vector<juce::MidiMessageSequence>& tracks)
        {
            juce::MidiFile mf;
            mf.setTicksPerQuarterNote (480);
            for (auto t : tracks) { t.updateMatchedPairs(); mf.addTrack (t); }
            juce::MemoryOutputStream os;
            mf.writeTo (os);
            return juce::MemoryBlock (os.getData(), os.getDataSize());
        };
        auto conductor = [] (double bpm, int sharps, bool minor, bool keySig, int num = 4, int den = 4)
        {
            juce::MidiMessageSequence t;
            t.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60.0e6 / bpm)), 0);
            t.addEvent (juce::MidiMessage::timeSignatureMetaEvent (num, den), 0);
            if (keySig) t.addEvent (juce::MidiMessage::keySignatureMetaEvent (sharps, minor), 0);
            return t;
        };
        auto chords = [] (const juce::String& name, int channel, std::vector<std::vector<int>> bars, int times)
        {
            juce::MidiMessageSequence t;
            t.addEvent (juce::MidiMessage::textMetaEvent (3, name), 0);
            int bar = 0;
            for (int k = 0; k < times; ++k)
                for (const auto& c : bars)
                {
                    for (int n : c)
                    {
                        t.addEvent (juce::MidiMessage::noteOn (channel, n, (juce::uint8) 90), bar * 4 * 480.0);
                        t.addEvent (juce::MidiMessage::noteOff (channel, n), (bar * 4 + 3.9) * 480.0);
                    }
                    ++bar;
                }
            return t;
        };
        // a drum part: an intro bar with only a crash, then a beat with soft hats in between
        auto drumPart = [] (const juce::String& name, int channel, int bars, bool intro)
        {
            juce::MidiMessageSequence t;
            t.addEvent (juce::MidiMessage::textMetaEvent (3, name), 0);
            auto hit = [&] (double beat, int note, int vel)
            {
                t.addEvent (juce::MidiMessage::noteOn (channel, note, (juce::uint8) vel), beat * 480.0);
                t.addEvent (juce::MidiMessage::noteOff (channel, note), (beat + 0.1) * 480.0);
            };
            int first = 0;
            if (intro) { hit (0, 49, 110); first = 1; }
            for (int b = first; b < first + bars; ++b)
            {
                const double at = b * 4.0;
                for (double k : { 0.0, 2.5 }) hit (at + k, 36, 115);
                for (double k : { 1.0, 3.0 }) hit (at + k, 38, 112);
                for (int e = 0; e < 8; ++e) hit (at + e * 0.5, 42, e % 2 == 0 ? 100 : 55);
            }
            return t;
        };
        const std::vector<std::vector<int>> amChords { { 45, 57, 60, 64 }, { 41, 57, 60, 65 }, { 48, 60, 64, 67 }, { 43, 59, 62, 67 } };   // Am F C G

        // a DAW's song export: tempo, A minor key signature, piano, bass, drums on channel 10 after a crash intro
        {
            const auto data = fileOf ({ conductor (92, 0, true, true), chords ("Piano", 1, amChords, 2), drumPart ("Drums", 10, 8, true) });
            const auto r = gg::songFromMidi (data, "Back Porch");
            bool kick = false, snare = false, crash = false, ghost = false;
            if (r.hasDrums())
            {
                const auto g = gg::grooveFromMidi (r.drums, "x").groove;
                for (const auto& h : g.hits)
                {
                    kick = kick || h.slot == gg::Slot::kick;
                    snare = snare || h.slot == gg::Slot::snare;
                    crash = crash || h.slot == gg::Slot::crash;
                    ghost = ghost || (h.slot == gg::Slot::closedHat && h.velocity < 0.6f);
                }
            }
            check (r.ok && std::abs (r.bpm - 92) < 0.01 && r.key == 21 && r.keySure && r.keyFrom == "its key signature",
                   "MIDI: its tempo and key signature (" + r.summary() + ")");
            check (r.hasDrums() && kick && snare && ghost && ! crash && r.drumBars >= 1,
                   "MIDI: its drum part on its own, the beat (not the intro's crash), soft hats kept soft");
        }
        // no key signature: the key from the notes (E major); a DAW's default C major signature on a song in G
        {
            const auto e = gg::songFromMidi (fileOf ({ conductor (120, 0, false, false), chords ("Keys", 1, { { 40, 64, 68, 71 }, { 45, 61, 64, 69 }, { 47, 63, 66, 71 }, { 40, 64, 68, 71 } }, 2) }), "E Song");
            check (e.ok && e.key == 4 && e.keyFrom == "its notes" && ! e.hasDrums(), "MIDI: no key signature, the key from its notes (" + e.summary() + ")");
            const auto g = gg::songFromMidi (fileOf ({ conductor (100, 0, false, true), chords ("Guitar", 1, { { 43, 59, 62, 67 }, { 48, 60, 64, 67 }, { 50, 62, 66, 69 }, { 43, 59, 62, 67 } }, 2) }), "G Song");
            check (g.key == 7 && g.keyFrom == "its notes", "MIDI: a default C major signature on a song in G: the notes win (" + g.summary() + ")");
            const auto c = gg::songFromMidi (fileOf ({ conductor (100, 0, false, true), chords ("Piano", 1, amChords, 2) }), "Am Song");
            check (c.key == 21 && c.keyFrom == "its key signature", "MIDI: C major / A minor signature, the notes pick A minor (" + c.summary() + " from " + c.keyFrom + ")");
        }
        // drums on a channel-1 track named Drums (a drum plug-in's track); a drums-only pattern; 3/4; not MIDI
        {
            const auto r = gg::songFromMidi (fileOf ({ conductor (88, 0, true, true), chords ("Piano", 1, amChords, 1), drumPart ("Groove Agent SE - Drums", 1, 4, false) }), "Track");
            check (r.hasDrums() && r.key == 21, "MIDI: a drum track by its name (channel 1), kept out of the key");
            gg::Groove pat;
            pat.bars = 2;
            pat.hits = { { 0.0, gg::Slot::kick, 1.0f }, { 1.0, gg::Slot::snare, 1.0f }, { 2.5, gg::Slot::bass808, 0.9f }, { 3.0, gg::Slot::snare, 1.0f } };
            const auto p = gg::songFromMidi (gg::grooveToMidi (pat, 90, 0), "Pattern");
            check (p.ok && p.hasDrums() && p.key < 0 && std::abs (p.bpm - 90) < 0.01, "MIDI: a drum pattern (SAUCE's own): its drums, no key (" + p.summary() + ")");
            const auto w = gg::songFromMidi (fileOf ({ conductor (90, 0, true, true, 3, 4), drumPart ("Drums", 10, 4, false) }), "Waltz");
            check (w.ok && ! w.hasDrums() && w.why.contains ("3/4"), "MIDI: drums in 3/4 aren't offered as a groove (" + w.why + ")");
            juce::MemoryBlock junk ("not a midi file at all", 22);
            const auto j = gg::songFromMidi (junk, "Junk");
            check (! j.ok && j.error.isNotEmpty(), "not MIDI: says so");
        }
        // files by kind: a .mid, a Song Savant song, a Key Compass song, something else
        {
            const auto mid = dir.getChildFile ("Back Porch.mid");
            mid.replaceWithData (fileOf ({ conductor (92, 0, true, true), chords ("Piano", 1, amChords, 2) }).getData(),
                                 fileOf ({ conductor (92, 0, true, true), chords ("Piano", 1, amChords, 2) }).getSize());
            const auto m = gg::importSong (mid);
            check (m.ok && m.from == gg::ImportedSong::From::midi && m.key == 21 && m.name == "Back Porch" && m.file == mid, "a .mid file");

            const auto ss = dir.getChildFile ("Back Roads.sssong");
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("app", "Song Savant");
            o->setProperty ("name", "Back Roads");
            o->setProperty ("description", "modern country, warm");
            o->setProperty ("genre", "country");
            o->setProperty ("style", "country.modern");
            o->setProperty ("key", 21);
            o->setProperty ("bpm", 92);
            o->setProperty ("sent", juce::Time::getCurrentTime().toISO8601 (true));
            ss.replaceWithText (juce::JSON::toString (juce::var (o.get())));
            const auto s = gg::importSong (ss);
            check (s.ok && s.songSavant.has_value() && s.songSavant->styleId == "country.modern" && s.key == 21 && s.title().startsWith ("Song Savant sent"),
                   "a Song Savant song: everything (" + s.summary() + ")");

            const auto kc = dir.getChildFile ("Night Drive.kcsong");
            kc.replaceWithText ("<KeyCompassSong name=\"Night Drive\"><SongMap bpm=\"76\"><Section name=\"Verse\" chords=\"Dm Bb F C\"/></SongMap></KeyCompassSong>");
            const auto k = gg::importSong (kc);
            check (k.ok && k.from == gg::ImportedSong::From::keyCompass && std::abs (k.bpm - 76) < 0.01 && k.key == 14,
                   "a Key Compass song: its tempo, and its key from the chords (" + k.summary() + ")");

            const auto txt = dir.getChildFile ("notes.txt");
            txt.replaceWithText ("hello");
            const auto t = gg::importSong (txt);
            check (! t.ok && t.error.isNotEmpty() && ! gg::canImport (txt) && gg::canImport (mid) && gg::canImport (ss) && gg::canImport (kc),
                   "another kind of file: says what it can read");
        }
    }
}

//==============================================================================
int runHostScan (const juce::File&);
int runClassify (const juce::File&);
int runTutorial (const juce::File&);      // TestTutorial.cpp

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::StringArray args;
    for (int i = 1; i < argc; ++i) args.add (argv[i]);

    // the Grabber Audio Cloud's shared folder (settings, the installed apps): a made-up one, never the real one. The
    // plug-in --host loads has its own copy of the cloud's code: it reads the environment variable.
    {
        const auto shared = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GrooveGrabberTests-GrabberAudio");
        shared.deleteRecursively();
        shared.createDirectory();
       #if JUCE_WINDOWS
        _putenv_s ("GRABBER_AUDIO_TEST_FOLDER", shared.getFullPathName().toRawUTF8());
       #else
        setenv ("GRABBER_AUDIO_TEST_FOLDER", shared.getFullPathName().toRawUTF8(), 1);
       #endif
        ga::setSharedFolderForTests (shared);
    }

    // GGTests --host <plug-in>: load the built plug-in like a DAW would, and nothing else
    if (const int h = args.indexOf ("--host"); h >= 0 && h + 1 < args.size())
        return runHostScan (juce::File (args[h + 1])) == 0 ? 0 : 1;
    if (const int c = args.indexOf ("--classify"); c >= 0 && c + 1 < args.size())
        return runClassify (juce::File (args[c + 1]));
    // GGTests --tutorial <dir>: the video tutorial's pictures (run with HOME set to a throwaway folder)
    if (const int t = args.indexOf ("--tutorial"); t >= 0 && t + 1 < args.size())
        return runTutorial (juce::File (args[t + 1]));

    // keep the tests out of the real settings / library
    const auto home = testRoot().getChildFile ("Home");
    home.createDirectory();
   #if JUCE_WINDOWS
    _putenv_s ("GG_TEST_HOME", home.getFullPathName().toRawUTF8());
   #else
    setenv ("GG_TEST_HOME", home.getFullPathName().toRawUTF8(), 1);
   #endif

    std::cout << "Groove Grabber tests" << std::endl;
    const auto expected = makeLibrary (testRoot().getChildFile ("Library"));
    testNames();
    testDescriptions();
    testSauceAndDaws();
    testBarsAndFeel();
    testFallback();
    testCoach();
    testFx();
    testDrives (expected);
    auto sounds = scanLibrary (expected);
    if (args.contains ("--standins")) { testStandIns (sounds); return failures == 0 ? 0 : 1; }      // (tuning the stand-ins)
    testGenerator (sounds);
    testPlayer (sounds);
    testStandIns (sounds);
    testBassAndPick (sounds);
    testNoteNames();
    testCloud (sounds);
    testHarvest();
    testSongAnalysis();

    if (! args.contains ("--engine"))
    {
        auto outDir = juce::File::getCurrentWorkingDirectory().getChildFile ("screenshots");
        const int i = args.indexOf ("--shots");
        if (i >= 0 && i + 1 < args.size()) outDir = juce::File (args[i + 1]);
        failures += runScreenshots (outDir);
    }

    std::cout << "\n" << (checks - failures) << " / " << checks << " checks passed" << std::endl;
    return failures == 0 ? 0 : 1;
}
