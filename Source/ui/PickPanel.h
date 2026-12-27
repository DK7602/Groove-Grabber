// Groove Grabber - MANUALLY PICK (a pad's right-click menu): every sound in your library of the pad's kind, the best
// fit for the kit (its genre, style, decade and the sounds around it) first. Click one and it goes on the pad and plays,
// so you can click down the list; PUT BACK returns the sound the pad had, DONE (or Esc) closes it.
#pragma once

#include "Widgets.h"
#include "../PluginProcessor.h"

namespace ggui
{
    class PickPanel : public juce::Component, private juce::ListBoxModel, private juce::TextEditor::Listener
    {
    public:
        explicit PickPanel (GrooveGrabberProcessor&);
        ~PickPanel() override;
        void show (gg::Slot);
        void close();
        std::function<void()> onChanged;           // a sound went on the pad: the pages refresh

        void paint (juce::Graphics&) override;
        void resized() override;
        bool keyPressed (const juce::KeyPress&) override;
        void mouseDown (const juce::MouseEvent&) override;

        // (the tests and the screenshots)
        int numShown() const noexcept             { return (int) shown.size(); }
        int numAll() const noexcept               { return (int) rows.size(); }
        juce::String pathAt (int i) const         { return juce::isPositiveAndBelow (i, (int) shown.size()) ? rows[(size_t) shown[(size_t) i]].path : juce::String(); }
        void pickForTests (int i)                 { if (juce::isPositiveAndBelow (i, (int) shown.size())) pick (shown[(size_t) i]); }
        void searchForTests (const juce::String& t)  { search.setText (t, true); }
        void putBackForTests()                    { putBack(); }

        struct Row
        {
            juce::String path, name, folder, detail, onPad;   // onPad: "On Kick" (already on another pad)
            float fit = 0;
            int rank = 0;
            bool favourite = false;
        };

    private:
        GrooveGrabberProcessor& proc;
        gg::Slot slot = gg::Slot::kick;
        juce::String original, current;            // the sound the pad had when this opened, and has now
        std::vector<Row> rows;                     // all of them, best first
        std::vector<int> shown;                    // the ones the search leaves, in order
        juce::ListBox list { "sounds", this };
        juce::TextEditor search;
        juce::TextButton putBackBtn { "PUT BACK" }, doneBtn { "DONE" };
        juce::Rectangle<int> card, header;
        juce::String subtitle;
        bool quiet = false, justSelected = false;

        void rebuild();
        void filter();
        void pick (int rowIndex);
        void putBack();
        int rowOf (const juce::String& path) const;

        int getNumRows() override                  { return (int) shown.size(); }
        void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
        void selectedRowsChanged (int lastRowSelected) override;
        void listBoxItemClicked (int row, const juce::MouseEvent&) override;
        void returnKeyPressed (int lastRowSelected) override;
        void textEditorTextChanged (juce::TextEditor&) override     { filter(); }
        void textEditorEscapeKeyPressed (juce::TextEditor&) override { close(); }
    };
}
