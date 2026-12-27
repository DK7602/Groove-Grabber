// Groove Grabber - BUILD: describe the song, shape the character, generate four kits, edit them, listen.
#pragma once

#include "KitViews.h"

namespace ggui
{
    class SongPanel : public juce::Component, public juce::FileDragAndDropTarget, private juce::Timer
    {
    public:
        explicit SongPanel (GrooveGrabberProcessor&);
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;
        std::function<void()> onGenerate;
        void checkSongSavant();                 // a song Song Savant just sent: offered like an import (also the tests)
        bool isOfferingSongSavant() const       { const auto& o = proc.getOfferedImport(); return o.has_value() && o->songSavant.has_value(); }
        bool isOfferingImport() const           { return proc.getOfferedImport().has_value(); }
        // (the tests) the strip's buttons
        void clickUseImport (bool otherTempo)   { tempoB.setToggleState (otherTempo, juce::dontSendNotification); if (useImport.onClick) useImport.onClick(); }
        juce::Rectangle<int> getImportArea() const   { return understoodArea; }
        // a song file dropped on YOUR SONG
        bool isInterestedInFileDrag (const juce::StringArray&) override;
        void fileDragEnter (const juce::StringArray&, int, int) override     { dropHover = true; repaint(); }
        void fileDragExit (const juce::StringArray&) override                 { dropHover = false; repaint(); }
        void filesDropped (const juce::StringArray&, int, int) override;
        void paintOverChildren (juce::Graphics&) override;

    private:
        void timerCallback() override           { checkSongSavant(); }
        void updateImportStrip();
        void pushOptions();
        void syncDescription();
        GrooveGrabberProcessor& proc;
        // IMPORT SONG's "what I found" strip (under the description): USE IT, the tempo (or double / half), the drums, X
        juce::TextButton useImport { "USE IT" }, tempoA, tempoB, keepDrums { "DRUMS TO MY GROOVES" }, skipImport { "X" };
        bool stripShown = false, dropHover = false;
        juce::TextEditor description;
        juce::ComboBox genre, styleBox, era;
        gg::Genre stylesShownFor = gg::Genre::count;
        juce::OwnedArray<juce::Slider> traits;
        Segmented feel { { "AUTO", "LIVE", "HYBRID", "PROG" } }, lowEnd { { "AUTO", "KICK", "KICK + 808" } },
                  perc { { "AUTO", "0", "1", "2", "3" } }, kitSize { { "17", "23", "32" } },
                  timeFeel { { "HALF", "NORMAL", "DOUBLE" } };    // TIME: how BUILD's groove plays and exports
        juce::ToggleButton fx { "FX / sound effects" }, tuneKey { "Tune kick, 808, toms, FX to key" };
        juce::OwnedArray<juce::ToggleButton> sources;
        juce::TextButton generate { "GENERATE KITS" };
        IconButton surprise { "surprise", Icon::dice };
        juce::Rectangle<int> traitsArea, optionsArea, sourcesArea, understoodArea;
        int optRowH = 26, optGap = 4, optToggleH = 22;   // the OPTIONS rows (tighter on a short window)
        bool updating = false;
    };

    class TransportBar : public juce::Component, private juce::Timer
    {
    public:
        explicit TransportBar (GrooveGrabberProcessor&);
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;
        Toast toast;
        std::function<void()> onEditGroove;     // EDIT IN SAUCE: the groove playing here, open on SAUCE
        juce::Slider& getSwingSlider() noexcept { return swing; }     // (for the tests)

    private:
        void timerCallback() override;
        juce::String swingTip() const;
        GrooveGrabberProcessor& proc;
        IconButton play { "play", Icon::play, Icon::stop, true };
        juce::ComboBox groove;
        juce::TextButton editGroove { "EDIT IN SAUCE" };
        juce::Slider swing, volume;
        juce::ToggleButton follow { "Follow DAW" };
        double lastBeat = -1;
        void fillGrooves();                     // the built-in grooves, then MY GROOVES
        juce::StringArray myIds;                // my grooves in the list (item id 1000 + index)
        juce::String grooveListSignature;
    };

    class BuildPage : public juce::Component
    {
    public:
        explicit BuildPage (GrooveGrabberProcessor&);
        void refresh();
        void paint (juce::Graphics&) override;
        void resized() override;
        std::function<void()> onExport;
        std::function<void()> onEditGroove;     // open BUILD's groove on SAUCE
        std::function<void (gg::Slot)> onManualPick;   // a pad's "Manually pick..."
        TransportBar& getTransport() noexcept   { return transport; }     // (for the tests)
        SongPanel& getSongPanel() noexcept      { return song; }

    private:
        GrooveGrabberProcessor& proc;
        SongPanel song;
        juce::OwnedArray<KitCard> cards;
        PadGrid grid;
        PadDetail detail;
        TransportBar transport;
        juce::TextButton regenerate { "REGENERATE" }, lockAll { "LOCK ALL" }, saveKit { "SAVE KIT" }, exportKit { "EXPORT" };
        juce::Rectangle<int> labArea, editorHeader;
    };
}
