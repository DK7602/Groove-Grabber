#include "PickPanel.h"

namespace ggui
{
    namespace
    {
        // "Pack / Folder" (the last two folders above the file; a sound on another drive keeps its drive's name off)
        juce::String foldersOf (const juce::String& path)
        {
            auto parts = juce::StringArray::fromTokens (path.replaceCharacter ('\\', '/'), "/", {});
            parts.removeEmptyStrings();
            if (parts.size() <= 1) return {};
            parts.remove (parts.size() - 1);
            while (parts.size() > 2) parts.remove (0);
            for (auto& p : parts) if (p.contains ("|")) p = p.fromLastOccurrenceOf ("|", false, false);
            parts.removeEmptyStrings();
            return parts.joinIntoString (" / ");
        }

        juce::String fitLabel (float fit)
        {
            return fit >= 0.9f ? "Top fit" : fit >= 0.7f ? "Good fit" : fit >= 0.45f ? "OK" : "Far off";
        }

        bool tuned (gg::Slot s)
        {
            const auto k = gg::slotKind (s);
            return k == gg::Slot::kick || k == gg::Slot::bass808 || k == gg::Slot::tomLow || k == gg::Slot::tomMid || k == gg::Slot::tomHigh;
        }
    }

    PickPanel::PickPanel (GrooveGrabberProcessor& p) : proc (p)
    {
        setWantsKeyboardFocus (true);
        list.setRowHeight (40);
        list.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        list.setOutlineThickness (0);
        addAndMakeVisible (list);
        search.setFont (uiFont (16.0f, false));
        search.setTextToShowWhenEmpty ("Search names and folders", pal().dim);
        search.setBorder (juce::BorderSize<int> (2, 10, 2, 10));
        search.setJustification (juce::Justification::centredLeft);
        search.addListener (this);
        addAndMakeVisible (search);
        putBackBtn.getProperties().set ("style", "ghost");
        doneBtn.getProperties().set ("style", "accent");
        doneBtn.getProperties().set ("accent", pal().blue.toString());
        putBackBtn.setTooltip ("Put back the sound the pad had when you opened this list");
        putBackBtn.onClick = [this] { putBack(); };
        doneBtn.onClick = [this] { close(); };
        addAndMakeVisible (putBackBtn);
        addAndMakeVisible (doneBtn);
    }

    PickPanel::~PickPanel()
    {
        search.removeListener (this);
    }

    void PickPanel::show (gg::Slot s)
    {
        auto* kit = proc.getActiveKit();
        if (kit == nullptr) return;
        slot = s;
        original = current = (*kit)[slot].path;
        search.setColour (juce::TextEditor::backgroundColourId, pal().sunken);
        search.setColour (juce::TextEditor::textColourId, pal().text);
        search.setText ({}, false);
        rebuild();
        setVisible (true);
        toFront (true);
        list.grabKeyboardFocus();
    }

    void PickPanel::close()
    {
        setVisible (false);
        if (onChanged) onChanged();
    }

    void PickPanel::rebuild()
    {
        rows.clear();
        auto* kit = proc.getActiveKit();
        if (kit == nullptr) return;
        auto sounds = proc.soundsForKits();
        std::unordered_map<juce::String, const gg::SoundInfo*> byPath;
        if (sounds != nullptr) for (auto& snd : *sounds) byPath[snd.path] = &snd;

        int rank = 0;
        for (auto& r : proc.rankedFor (proc.activeKit, slot))
        {
            Row row;
            row.path = r.path;
            row.name = r.path.replaceCharacter ('\\', '/').fromLastOccurrenceOf ("/", false, false);
            if (row.name.isEmpty()) row.name = r.path;
            if (row.name.containsChar ('.')) row.name = row.name.upToLastOccurrenceOf (".", false, false);
            row.folder = foldersOf (r.path);
            row.fit = r.fit;
            row.rank = ++rank;
            if (auto it = byPath.find (r.path); it != byPath.end())
            {
                const auto& info = *it->second;
                juce::StringArray bits;
                if (tuned (slot) && info.hasPitch()) bits.add (gg::noteName ((int) std::round (info.midiPitch())));
                bits.add (info.duration < 1.0f ? juce::String (juce::roundToInt (info.duration * 1000.0f)) + " ms"
                                               : juce::String (info.duration, 1) + " s");
                row.detail = bits.joinIntoString ("  ");
                row.favourite = info.rating > 0;
            }
            if (r.inKit)
                for (int i = 0; i < gg::numSlots; ++i)
                    if ((gg::Slot) i != slot && kit->slots[(size_t) i].path == r.path) { row.onPad = "On " + gg::slotName ((gg::Slot) i); break; }
            rows.push_back (std::move (row));
        }

        // what the list is ranked for
        juce::String style = gg::genreName (kit->genre);
        if (const int si = gg::styleIndex (kit->genre, kit->styleId); si > 0) style << ": " << gg::styleFor (kit->genre, si).name;
        if (kit->era >= 0) style << ", " << gg::eraName (kit->era);
        subtitle = "For " + kit->name + " (" + style + "). Best fit first, with the sounds around it on the kit. "
                   "Click one to put it on the pad and hear it.";
        filter();
    }

    void PickPanel::filter()
    {
        shown.clear();
        auto words = juce::StringArray::fromTokens (search.getText().toLowerCase(), " ", "\"");
        words.removeEmptyStrings();
        for (int i = 0; i < (int) rows.size(); ++i)
        {
            const auto hay = (rows[(size_t) i].name + " " + rows[(size_t) i].folder).toLowerCase();
            bool all = true;
            for (auto& w : words) if (! hay.contains (w)) { all = false; break; }
            if (all) shown.push_back (i);
        }
        list.updateContent();
        const juce::ScopedValueSetter<bool> q (quiet, true);
        list.deselectAllRows();
        for (int i = 0; i < (int) shown.size(); ++i)
            if (rows[(size_t) shown[(size_t) i]].path == current) { list.selectRow (i, true, true); break; }
        list.scrollToEnsureRowIsOnscreen (0);
        putBackBtn.setEnabled (current != original);
        repaint();
    }

    int PickPanel::rowOf (const juce::String& path) const
    {
        for (int i = 0; i < (int) shown.size(); ++i) if (rows[(size_t) shown[(size_t) i]].path == path) return i;
        return -1;
    }

    void PickPanel::pick (int rowIndex)
    {
        if (! juce::isPositiveAndBelow (rowIndex, (int) rows.size())) return;
        const auto& path = rows[(size_t) rowIndex].path;
        if (path == current) { proc.auditionSlot (slot); return; }      // (on the pad already: hear it again)
        proc.pickSound (slot, path);
        current = path;
        putBackBtn.setEnabled (current != original);
        {
            const juce::ScopedValueSetter<bool> q (quiet, true);
            if (const int r = rowOf (current); r >= 0 && ! list.isRowSelected (r)) list.selectRow (r, true, true);
        }
        list.repaint();
        if (onChanged) onChanged();
    }

    void PickPanel::putBack()
    {
        if (current == original) return;
        proc.pickSound (slot, original);
        current = original;
        const juce::ScopedValueSetter<bool> q (quiet, true);
        if (const int r = rowOf (current); r >= 0) list.selectRow (r);
        else list.deselectAllRows();
        putBackBtn.setEnabled (false);
        list.repaint();
        if (onChanged) onChanged();
    }

    void PickPanel::selectedRowsChanged (int last)
    {
        if (quiet || ! juce::isPositiveAndBelow (last, (int) shown.size())) return;
        // (a click selects and clicks: only one of them puts it on the pad)
        justSelected = true;
        juce::Component::SafePointer<PickPanel> safe (this);
        juce::MessageManager::callAsync ([safe] { if (safe != nullptr) safe->justSelected = false; });
        pick (shown[(size_t) last]);
    }

    void PickPanel::listBoxItemClicked (int row, const juce::MouseEvent&)
    {
        if (justSelected || ! juce::isPositiveAndBelow (row, (int) shown.size())) return;
        pick (shown[(size_t) row]);
    }

    void PickPanel::returnKeyPressed (int row)
    {
        if (juce::isPositiveAndBelow (row, (int) shown.size())) proc.auditionSlot (slot);
    }

    bool PickPanel::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::escapeKey) { close(); return true; }
        // typing goes to the search box
        const auto c = k.getTextCharacter();
        if (c > ' ' && ! k.getModifiers().isCommandDown() && ! search.hasKeyboardFocus (false))
        {
            search.grabKeyboardFocus();
            search.insertTextAtCaret (juce::String::charToString (c));
            return true;
        }
        return false;
    }

    void PickPanel::mouseDown (const juce::MouseEvent& e)
    {
        if (! card.contains (e.getPosition())) close();      // (a click outside the card)
    }

    void PickPanel::resized()
    {
        card = getLocalBounds().withSizeKeepingCentre (juce::jmin (1000, getWidth() - 60), juce::jmin (760, getHeight() - 50));
        auto r = card.reduced (30, 22);
        header = r.removeFromTop (78);
        auto bottom = r.removeFromBottom (42);
        doneBtn.setBounds (bottom.removeFromRight (120));
        bottom.removeFromRight (10);
        putBackBtn.setBounds (bottom.removeFromRight (140));
        r.removeFromBottom (12);
        auto top = r.removeFromTop (38);
        search.setBounds (top.removeFromLeft (juce::jmin (420, top.getWidth() / 2)));
        r.removeFromTop (8);
        list.setBounds (r);
    }

    void PickPanel::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        g.fillAll (juce::Colours::black.withAlpha (p.light ? 0.35f : 0.6f));
        drawPanel (g, card.toFloat(), 16.0f, true);

        auto h = header;
        drawSectionTitle (g, h.removeFromTop (30), "Pick the " + gg::slotName (slot), slotColour (slot));
        g.setColour (p.dim);
        g.setFont (uiFont (15.5f, false));
        g.drawFittedText (subtitle, h.reduced (0, 2), juce::Justification::topLeft, 2, 0.9f);

        // how many, beside the search box
        auto countArea = search.getBounds().withX (search.getRight() + 14).withRight (card.getRight() - 30);
        g.setColour (p.dim);
        g.setFont (uiFont (15.0f, false));
        juce::String count = juce::String ((int) rows.size()) + (rows.size() == 1 ? " sound" : " sounds");
        if (shown.size() != rows.size()) count = juce::String ((int) shown.size()) + " of " + count;
        g.drawText (count, countArea, juce::Justification::centredLeft, true);

        if (rows.empty())
        {
            g.setColour (p.dim);
            g.setFont (bodyFont (17.0f));
            g.drawFittedText ("There are no " + gg::slotName (slot) + " sounds in your library yet, or their folders are switched off "
                              "in BUILD > USE SOUNDS FROM. Add a folder on the LIBRARY page, or drop a file on the pad.",
                              list.getBounds().reduced (10, 40), juce::Justification::centredTop, 3);
        }
    }

    void PickPanel::paintListBoxItem (int index, juce::Graphics& g, int w, int h, bool selected)
    {
        if (! juce::isPositiveAndBelow (index, (int) shown.size())) return;
        const auto& p = pal();
        const auto& row = rows[(size_t) shown[(size_t) index]];
        const auto accent = slotColour (slot);
        const bool onPad = row.path == current;
        auto r = juce::Rectangle<int> (0, 0, w, h).reduced (2, 2).toFloat();
        if (selected || onPad)
        {
            g.setColour (accent.withAlpha (selected ? 0.18f : 0.1f));
            g.fillRoundedRectangle (r, 7.0f);
            g.setColour (accent.withAlpha (0.7f));
            g.drawRoundedRectangle (r.reduced (0.5f), 7.0f, 1.0f);
        }
        else if (index % 2 == 1)
        {
            g.setColour (p.text.withAlpha (0.03f));
            g.fillRoundedRectangle (r, 7.0f);
        }
        auto in = r.toNearestInt().reduced (10, 0);

        // the rank
        g.setColour (p.faint);
        g.setFont (uiFont (14.0f));
        g.drawText (juce::String (row.rank), in.removeFromLeft (38), juce::Justification::centredLeft, false);

        // on the right: the tag, how well it fits, the note and length
        auto tagArea = in.removeFromRight (128);
        const juce::String tag = onPad ? juce::String ("ON THE PAD") : row.path == original && original.isNotEmpty() ? juce::String ("WAS ON THE PAD")
                               : row.onPad.toUpperCase();
        if (tag.isNotEmpty())
        {
            const auto colour = onPad ? accent : p.dim;
            const auto f = headFont (10.5f);
            const int tw = (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, tag)) + 14;
            auto t = tagArea.withSizeKeepingCentre (juce::jmin (tw, tagArea.getWidth()), 20).withX (tagArea.getRight() - juce::jmin (tw, tagArea.getWidth())).toFloat();
            g.setColour (colour.withAlpha (0.14f));
            g.fillRoundedRectangle (t, 5.0f);
            g.setColour (colour);
            g.drawRoundedRectangle (t.reduced (0.5f), 5.0f, 1.0f);
            g.setFont (f);
            g.drawText (tag, t, juce::Justification::centred, false);
        }
        in.removeFromRight (10);
        auto fitArea = in.removeFromRight (150);
        {
            const int dots = 1 + juce::roundToInt (row.fit * 4.0f);
            auto d = fitArea.removeFromLeft (66).toFloat();
            for (int i = 0; i < 5; ++i)
            {
                auto dot = juce::Rectangle<float> (d.getX() + (float) i * 13.0f, d.getCentreY() - 4.5f, 9.0f, 9.0f);
                g.setColour (i < dots ? accent.withAlpha (0.35f + 0.13f * (float) i) : p.line);
                g.fillEllipse (dot);
            }
            g.setColour (row.fit >= 0.7f ? p.text : p.dim);
            g.setFont (uiFont (14.0f));
            g.drawText (fitLabel (row.fit), fitArea.withTrimmedLeft (6), juce::Justification::centredLeft, false);
        }
        in.removeFromRight (10);
        g.setColour (p.dim);
        g.setFont (uiFont (14.0f, false));
        g.drawText (row.detail, in.removeFromRight (110), juce::Justification::centredRight, false);
        in.removeFromRight (14);

        // the name (a heart for a favourite) over its folders
        if (row.favourite)
            drawIcon (g, Icon::heartFilled, in.removeFromLeft (18).toFloat().withSizeKeepingCentre (12, 12), p.red);
        auto nameRow = in.removeFromTop (in.getHeight() / 2 + 2);
        g.setColour (p.text);
        g.setFont (uiFont (16.0f));
        g.drawFittedText (row.name, nameRow, juce::Justification::bottomLeft, 1, 0.8f);
        g.setColour (p.dim);
        g.setFont (uiFont (13.0f, false));
        g.drawFittedText (row.folder, in, juce::Justification::topLeft, 1, 0.8f);
    }
}
