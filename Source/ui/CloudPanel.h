// Groove Grabber - the CLOUD panel (the cloud button in the header): working away from home.
// Off: turn it on here (this is my home computer, with my samples) or type the code from it (this is my laptop).
// On: this computer, how the syncing is going, the home list of sounds, your other computers, the code, kits and
// grooves changed on both computers (keep this one / the other / both), SYNC NOW, switching home / laptop, TURN OFF HERE.
// Song Savant has the same panel (the same words and buttons), so the apps feel like one.
#pragma once

#include "Widgets.h"
#include "../PluginProcessor.h"

namespace ggui
{
    class CloudPanel : public juce::Component, private gg::cloud::Link::Listener, private juce::Timer
    {
    public:
        explicit CloudPanel (GrooveGrabberProcessor&);
        ~CloudPanel() override;
        void show();
        std::function<void()> onChanged;           // turned on / off, home / laptop, a clash settled: the pages refresh

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;
        void mouseDown (const juce::MouseEvent&) override;

        // (the tests and the screenshots)
        void showCodeForTests (bool b)            { codeShown = b; refresh(); }
        void typeCodeForTests()                   { typingCode = true; refresh(); }
        juce::String statusLine() const;
        juce::String syncNowForTests()            { syncBtn.triggerClick(); return message; }
        void tickForTests()                       { timerCallback(); }
        juce::String messageForTests() const      { return message; }
        static juce::String problemText (const juce::String& error);
        juce::StringArray infoLines() const;
        juce::Rectangle<int> tutorialArea (const juce::String& what) const;

    private:
        GrooveGrabberProcessor& proc;
        gg::cloud::Link& link;
        juce::TextButton homeBtn { "THIS IS MY HOME COMPUTER: TURN IT ON" }, laptopBtn { "THIS IS MY LAPTOP: I HAVE A CODE" },
                         joinBtn { "JOIN" }, codeBtn { "SHOW MY CODE" }, syncBtn { "SYNC NOW" }, roleBtn { "SWITCH" },
                         offBtn { "TURN OFF HERE" }, closeBtn { "CLOSE" },
                         keepMineBtn { "KEEP THIS COMPUTER'S" }, keepTheirsBtn { "KEEP THE OTHER ONE" }, keepBothBtn { "KEEP BOTH" };
        juce::TextEditor codeBox;
        juce::Rectangle<int> card, textArea, codeArea, clashArea;
        bool typingCode = false, codeShown = false, busy = false, offArmed = false;
        juce::String message;                       // what just happened ("Couldn't reach the cloud...")
        juce::int64 syncAskedAt = 0;                // SYNC NOW was clicked then (ms): the message says how it went
        juce::String counts;                        // "Kits: 12 in the cloud, 12 here. My Grooves: ..." (worked out now and then)
        std::vector<gg::cloud::Link::Clash> clashList;

        void refresh();
        void close();
        void startHome();
        void startJoin();
        void changed()                             { if (onChanged) onChanged(); }
        void cloudChanged() override               { updateCounts(); refresh(); }
        void homeLibraryChanged() override         { refresh(); }
        void timerCallback() override;
        void updateCounts();
        juce::String offText() const;
    };
}
