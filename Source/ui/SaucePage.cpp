#include "SaucePage.h"
#include <set>
#include "core/Daws.h"
#include "core/Settings.h"
#include "core/MyGrooves.h"

namespace ggui
{
    //==============================================================================
    PatternGrid::PatternGrid()
    {
        fewerBars.setTooltip ("One bar less (the last bar goes; UNDO brings it back)");
        moreBars.setTooltip ("One bar more, up to 4: it carries the pattern on from its start (A B, A B A, A B A B). "
                             "Then change the last bar into a fill.");
        for (auto* b : { &fewerBars, &moreBars })
        {
            b->setAccent (pal().orange);
            addChildComponent (b);
        }
        fewerBars.onClick = [this] { if (groove != nullptr && onBars) onBars (groove->bars - 1); };
        moreBars.onClick = [this] { if (groove != nullptr && onBars) onBars (groove->bars + 1); };
    }

    void PatternGrid::resized()
    {
        // - and + on each side of "2 BARS", over the drums' names
        const float labelW = juce::jlimit (96.0f, 150.0f, (float) getWidth() * 0.12f);
        const auto header = getLocalBounds().removeFromTop (22).withWidth ((int) labelW - 8);
        fewerBars.setBounds (header.withWidth (22));
        moreBars.setBounds (header.withTrimmedLeft (header.getWidth() - 22));
    }

    juce::String PatternGrid::getTooltip()
    {
        int step = 0;
        if (timelineAt (getMouseXYRelative().toFloat(), step))
            return "Click the count to move the playhead there and play from there. Drag along it to scrub. Play and Space start from here too.";
        if (labelAt (getMouseXYRelative().toFloat()) >= 0)
            return "Click a drum's name to hear it. Drag the name into your DAW for just that drum's MIDI (drop it on a track with this kit). "
                   "Shift-click names to light up several, then drag one of them for all of theirs. Shift-click again to turn one off. "
                   "Right-click: Hear it, move its hits, clear the row.";
        return "Click a drum's name to hear it. Click a step to add or take away a hit (drag along a row for several). "
               "Right-click: hard, medium, soft. Ctrl-click (Alt-click on a Mac): 2 quick hits in the step, again for 3 (a triplet roll), again for 1.";
    }

    void PatternGrid::setCue (double beat)
    {
        if (std::abs (beat - cue) < 1.0e-6) return;
        cue = beat;
        repaint();
    }

    bool PatternGrid::timelineAt (juce::Point<float> pos, int& step) const
    {
        const auto geo = geometry();
        if (geo.steps == 0 || pos.x < geo.gridX || pos.x >= geo.area.getRight() || pos.y < geo.header.getY() || pos.y >= geo.view.getY()) return false;
        step = juce::jlimit (0, geo.steps - 1, (int) ((pos.x - geo.gridX) / geo.stepW));
        return true;
    }

    void PatternGrid::clickTimeline (int step)
    {
        if (groove == nullptr || ! juce::isPositiveAndBelow (step, groove->bars * 16)) return;
        if (onSeek) onSeek (step * 0.25);
    }

    void PatternGrid::setGroove (std::shared_ptr<const gg::Groove> g, std::vector<gg::Slot> l)
    {
        groove = std::move (g);
        lanes = std::move (l);
        if (groove != nullptr && cue >= groove->lengthBeats()) cue = 0;     // (a shorter pattern)
        picked.erase (std::remove_if (picked.begin(), picked.end(),
                                      [this] (gg::Slot s) { return std::find (lanes.begin(), lanes.end(), s) == lanes.end(); }), picked.end());
        const bool show = groove != nullptr && ! lanes.empty();
        fewerBars.setVisible (show);
        moreBars.setVisible (show);
        fewerBars.setEnabled (show && groove->bars > 1);
        moreBars.setEnabled (show && groove->bars < gg::maxBars);
        repaint();
    }

    void PatternGrid::setPlayhead (double beat)
    {
        if (std::abs (beat - playhead) < 1.0e-4) return;
        playhead = beat;
        repaint();
    }

    PatternGrid::Geometry PatternGrid::geometry() const
    {
        Geometry geo;
        if (groove == nullptr || lanes.empty()) return geo;
        auto r = getLocalBounds().toFloat();
        geo.labelW = juce::jlimit (96.0f, 150.0f, r.getWidth() * 0.12f);
        geo.header = r.removeFromTop (22.0f);
        geo.view = r;
        geo.steps = groove->bars * 16;
        // rows at least 18 high, so they stay easy to click; more than fit (a 32-sound kit's BLANK) scroll under
        // the timeline, with a thin scroll bar on the right
        const float n = (float) lanes.size();
        geo.laneH = juce::jlimit (18.0f, 34.0f, r.getHeight() / n);
        const float total = geo.laneH * n;
        if (total > r.getHeight() + 0.5f) r.removeFromRight (8.0f);
        geo.gridX = r.getX() + geo.labelW;
        geo.stepW = (r.getWidth() - geo.labelW) / (float) geo.steps;
        const float scroll = juce::jlimit (0.0f, juce::jmax (0.0f, total - geo.view.getHeight()), scrollY);
        geo.area = juce::Rectangle<float> (geo.gridX, geo.view.getY() - scroll, geo.stepW * (float) geo.steps, total);
        return geo;
    }

    juce::Rectangle<float> PatternGrid::cellBounds (int lane, int step) const
    {
        const auto geo = geometry();
        if (geo.steps == 0) return {};
        return { geo.gridX + geo.stepW * (float) step, geo.area.getY() + geo.laneH * (float) lane, geo.stepW, geo.laneH };
    }

    bool PatternGrid::cellAt (juce::Point<float> pos, int& lane, int& step) const
    {
        const auto geo = geometry();
        if (geo.steps == 0 || ! geo.area.contains (pos) || ! geo.view.contains (pos)) return false;
        lane = juce::jlimit (0, (int) lanes.size() - 1, (int) ((pos.y - geo.area.getY()) / geo.laneH));
        step = juce::jlimit (0, geo.steps - 1, (int) ((pos.x - geo.gridX) / geo.stepW));
        return true;
    }

    void PatternGrid::clickStep (int lane, int step, const juce::ModifierKeys& mods)
    {
        if (groove == nullptr || ! juce::isPositiveAndBelow (lane, (int) lanes.size()) || ! juce::isPositiveAndBelow (step, groove->bars * 16)) return;
        const auto slot = lanes[(size_t) lane];
        const auto cur = gg::stepHits (*groove, slot, step);
        std::vector<gg::GrooveHit> next;
        if (mods.isPopupMenu() || mods.isShiftDown())
        {
            // hard -> medium -> soft; an empty step gets a soft ghost note
            next = cur.count == 0 ? gg::withStep (*groove, slot, step, 1, gg::softHit)
                                  : gg::withStep (*groove, slot, step, cur.count, gg::nextLevel (cur.velocity));
        }
        else if (mods.isAltDown() || mods.isCtrlDown())
        {
            // one hit -> a quick double -> a triplet burst -> one hit
            next = cur.count == 0 ? gg::withStep (*groove, slot, step, 2, gg::hardHit)
                                  : gg::withStep (*groove, slot, step, cur.count % 3 + 1, cur.velocity);
        }
        else
        {
            painting = true;
            paintLane = lane;
            lastStep = step;
            paintAdd = cur.count == 0;
            next = gg::withStep (*groove, slot, step, paintAdd ? 1 : 0, gg::hardHit);
        }
        // hear what you put there (a hit added, or made harder / softer / a roll); nothing when you take one away
        const auto after = [&]
        {
            gg::Groove probe;
            probe.bars = groove->bars;
            probe.hits = next;
            return gg::stepHits (probe, slot, step);
        }();
        if (after.count > 0 && onAudition) onAudition (slot, after.velocity);
        if (onEdit) onEdit (std::move (next));
    }

    void PatternGrid::auditionLane (int lane)
    {
        if (juce::isPositiveAndBelow (lane, (int) lanes.size()) && onAudition) onAudition (lanes[(size_t) lane], gg::hardHit);
    }

    int PatternGrid::labelAt (juce::Point<float> pos) const
    {
        const auto geo = geometry();
        if (geo.steps == 0 || lanes.empty() || pos.x >= geo.gridX || pos.y < geo.area.getY() || pos.y >= geo.area.getBottom() || ! geo.view.contains (pos))
            return -1;
        return juce::jlimit (0, (int) lanes.size() - 1, (int) ((pos.y - geo.area.getY()) / geo.laneH));
    }

    void PatternGrid::togglePick (int lane)
    {
        if (! juce::isPositiveAndBelow (lane, (int) lanes.size())) return;
        const auto slot = lanes[(size_t) lane];
        if (auto it = std::find (picked.begin(), picked.end(), slot); it != picked.end()) picked.erase (it);
        else picked.push_back (slot);
        repaint();
    }

    std::vector<gg::Slot> PatternGrid::lanesToDrag (int lane) const
    {
        if (! juce::isPositiveAndBelow (lane, (int) lanes.size())) return {};
        const auto slot = lanes[(size_t) lane];
        if (std::find (picked.begin(), picked.end(), slot) == picked.end()) return { slot };
        std::vector<gg::Slot> out;
        for (auto l : lanes)
            if (std::find (picked.begin(), picked.end(), l) != picked.end()) out.push_back (l);
        return out;
    }

    void PatternGrid::laneDragFinished()
    {
        laneDragging = false;
        pressedLabel = -1;
        repaint();
    }

    void PatternGrid::mouseDown (const juce::MouseEvent& e)
    {
        painting = false;
        seekStep = -1;
        // the timeline (the count over the steps): the playhead goes there and plays from there
        if (int step = 0; timelineAt (e.position, step))
        {
            seekStep = step;
            clickTimeline (step);
            return;
        }
        // a drum's name: hear it (Shift- or Ctrl-click lights it up too; dragging it drags its MIDI, see mouseDrag)
        if (const int label = labelAt (e.position); label >= 0)
        {
            pressedLabel = label;
            laneDragging = false;
            if (e.mods.isPopupMenu() && onLaneMenu)
            {
                const auto slot = lanes[(size_t) pressedLabel];
                pressedLabel = -1;
                repaint();
                onLaneMenu (slot);
                return;
            }
            if (e.mods.isShiftDown() || e.mods.isCommandDown()) togglePick (pressedLabel);
            auditionLane (pressedLabel);
            repaint();
            return;
        }
        int lane = 0, step = 0;
        if (! cellAt (e.position, lane, step)) return;
        if (onEditStart) onEditStart();
        clickStep (lane, step, e.mods);
    }

    void PatternGrid::mouseDrag (const juce::MouseEvent& e)
    {
        if (pressedLabel >= 0)
        {
            // a drum's name dragged out: its MIDI (or every lit drum's), to drop on a DAW track with this kit
            if (! laneDragging && e.getDistanceFromDragStart() >= 6 && onDragLanes && groove != nullptr)
            {
                laneDragging = true;
                onDragLanes (lanesToDrag (pressedLabel));
            }
            return;
        }
        if (seekStep >= 0)
        {
            // scrubbing along the timeline: on from each step the mouse reaches
            const auto geo = geometry();
            if (geo.steps == 0) return;
            const int step = juce::jlimit (0, geo.steps - 1, (int) ((e.position.x - geo.gridX) / geo.stepW));
            if (step != seekStep) { seekStep = step; clickTimeline (step); }
            return;
        }
        if (! painting || groove == nullptr) return;
        // along the row you started on, wherever the mouse wanders up or down
        const auto geo = geometry();
        if (geo.steps == 0) return;
        const int step = juce::jlimit (0, geo.steps - 1, (int) ((e.position.x - geo.gridX) / geo.stepW));
        if (step == lastStep || ! juce::isPositiveAndBelow (paintLane, (int) lanes.size())) return;
        lastStep = step;
        const auto slot = lanes[(size_t) paintLane];
        const auto cur = gg::stepHits (*groove, slot, step);
        if (paintAdd == (cur.count == 0) && onEdit)
            onEdit (gg::withStep (*groove, slot, step, paintAdd ? 1 : 0, gg::hardHit));
    }

    void PatternGrid::mouseUp (const juce::MouseEvent&)
    {
        painting = false;
        seekStep = -1;
        laneDragging = false;
        if (pressedLabel >= 0) { pressedLabel = -1; repaint(); }
    }

    void PatternGrid::mouseMove (const juce::MouseEvent& e)
    {
        int lane = -1, step = -1;
        const bool over = cellAt (e.position, lane, step);
        const int label = labelAt (e.position);
        int tl = -1;
        if (! timelineAt (e.position, tl)) tl = -1;
        setMouseCursor (over || label >= 0 || tl >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        if (lane != hoverLane || step != hoverStep || label != hoverLabel || tl != hoverTimeline)
        {
            hoverLane = lane; hoverStep = step; hoverLabel = label; hoverTimeline = tl;
            repaint();
        }
    }

    void PatternGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
    {
        // the rows scroll when there are more than fit; otherwise the page gets the wheel
        const auto geo = geometry();
        const float most = juce::jmax (0.0f, geo.area.getHeight() - geo.view.getHeight());
        if (most <= 0.0f) { juce::Component::mouseWheelMove (e, w); return; }
        scrollY = juce::jlimit (0.0f, most, juce::jmin (scrollY, most) - w.deltaY * 90.0f);
        repaint();
    }

    void PatternGrid::scrollRows (float by)
    {
        const auto geo = geometry();
        scrollY = juce::jlimit (0.0f, juce::jmax (0.0f, geo.area.getHeight() - geo.view.getHeight()), scrollY + by);
        repaint();
    }

    void PatternGrid::mouseExit (const juce::MouseEvent&)
    {
        hoverLane = hoverStep = hoverLabel = hoverTimeline = -1;
        repaint();
    }

    void PatternGrid::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        const auto geo = geometry();
        if (geo.steps == 0) return;
        const auto header = geo.header;
        const float labelX = (float) getLocalBounds().getX(), labelW = geo.labelW, gridX = geo.gridX, stepW = geo.stepW, laneH = geo.laneH;
        const float top = geo.area.getY(), gridH = geo.area.getHeight();
        const int steps = geo.steps;

        // ---- the timeline (it stays put) ----
        if (hoverTimeline >= 0)
        {
            // the step under the mouse lit up (click it to play from there)
            g.setColour (p.orange.withAlpha (0.16f));
            g.fillRoundedRectangle (juce::Rectangle<float> (gridX + (float) hoverTimeline * stepW, header.getY(), stepW, header.getHeight()).reduced (1.0f, 1.0f), 4.0f);
        }
        // the count over each beat: 1 e & a (at HALF SPEED each step is an 8th: 1 & 2 &)
        const int perBeat = groove->halfSpeed ? 2 : 4;
        for (int beat = 0; beat * perBeat < steps; ++beat)
        {
            const float x = gridX + (float) (beat * perBeat) * stepW;
            g.setFont (headFont (11.0f));
            g.setColour (beat % 4 == 0 ? p.orange : p.text);
            g.drawText (juce::String (beat % 4 + 1), juce::Rectangle<float> (x, header.getY(), stepW, header.getHeight()), juce::Justification::centred);
            g.setFont (uiFont (12.0f, false));
            g.setColour (p.faint);
            const char* sub[] = { "e", "&", "a" };
            for (int s = 1; s < perBeat; ++s)
                g.drawText (perBeat == 2 ? "&" : sub[s - 1], juce::Rectangle<float> (x + (float) s * stepW, header.getY(), stepW, header.getHeight()),
                            juce::Justification::centred);
        }
        g.setFont (headFont (10.0f).withExtraKerningFactor (0.1f));
        g.setColour (p.dim);
        g.drawText (juce::String (groove->bars) + (groove->bars == 1 ? " BAR" : " BARS"),
                    juce::Rectangle<float> (labelX + 22.0f, header.getY(), labelW - 52.0f, header.getHeight()), juce::Justification::centred);

        // ---- the rows (they scroll under the timeline when there are more than fit) ----
        {
            juce::Graphics::ScopedSaveState clip (g);
            g.reduceClipRegion (geo.view.toNearestInt());

            // beats shaded in turn, bars split by a stronger line (at HALF SPEED a bar is 8 steps)
            for (int beat = 1; beat * perBeat < steps; beat += 2)
            {
                g.setColour (p.text.withAlpha (p.light ? 0.035f : 0.03f));
                g.fillRect (juce::Rectangle<float> (gridX + (float) (beat * perBeat) * stepW, top, stepW * (float) perBeat, gridH));
            }
            for (int i = 0; i <= steps; ++i)
            {
                const float x = gridX + (float) i * stepW;
                const bool bar = i % (perBeat * 4) == 0, beat = i % perBeat == 0;
                g.setColour (bar ? p.dim.withAlpha (0.8f) : beat ? p.line.brighter (0.2f) : p.line.withAlpha (0.45f));
                g.fillRect (juce::Rectangle<float> (x - (bar ? 1.0f : 0.5f), top, bar ? 2.0f : 1.0f, gridH));
            }

            for (size_t li = 0; li < lanes.size(); ++li)
            {
                const auto slot = lanes[li];
                const auto colour = slotColour (slot);
                const juce::Rectangle<float> lane (labelX, top + (float) li * laneH, (float) getWidth() - labelX, laneH);
                if (lane.getBottom() < geo.view.getY() || lane.getY() > geo.view.getBottom()) continue;
                g.setColour (p.line.withAlpha (0.5f));
                g.fillRect (lane.withHeight (1.0f).withY (lane.getBottom() - 0.5f));

                // the lane's name (click it to hear the drum, drag it for its MIDI), and the note it plays on in your DAW
                const bool lit = std::find (picked.begin(), picked.end(), slot) != picked.end();
                if ((int) li == hoverLabel || (int) li == pressedLabel || lit)
                {
                    g.setColour (colour.withAlpha ((int) li == pressedLabel ? 0.30f : lit ? 0.24f : 0.12f));
                    g.fillRoundedRectangle (lane.withWidth (labelW - 6.0f).reduced (0.0f, 2.0f), 5.0f);
                }
                if (lit)
                {
                    // (Shift-clicked: dragging any lit name drags all of them)
                    g.setColour (colour.withAlpha (0.95f));
                    g.drawRoundedRectangle (lane.withWidth (labelW - 6.0f).reduced (0.5f, 2.5f), 5.0f, 1.6f);
                }
                auto label = lane.withWidth (labelW - 8.0f);
                g.setColour (colour);
                g.fillRoundedRectangle (label.removeFromLeft (4.0f).reduced (0.0f, laneH * 0.22f), 2.0f);
                label.removeFromLeft (8.0f);
                g.setFont (uiFont (juce::jmin (15.0f, laneH * 0.66f)));
                g.setColour (p.text);
                const int note = gg::mainNoteForSlot (slot);
                const auto name = slot == gg::Slot::bass808 ? juce::String ("808") : gg::slotName (slot);
                g.drawFittedText (name, label.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
                const auto hint = laneHint ? laneHint (slot) : juce::String();
                if (hint.isNotEmpty() && labelW > 110.0f)
                {
                    // a sound this kit hasn't got: what plays instead, or that it's silent
                    g.setFont (uiFont (11.5f, false));
                    g.setColour (hint.startsWith ("plays") ? p.orange.withAlpha (0.9f) : p.red.withAlpha (0.85f));
                    g.drawFittedText (hint, label.toNearestInt(), juce::Justification::centredRight, 1, 0.7f);
                }
                else if (noteNamer && note >= 0 && labelW > 110.0f)
                {
                    g.setFont (uiFont (12.0f, false));
                    g.setColour (p.faint);
                    g.drawText (noteNamer (note), label, juce::Justification::centredRight);
                }

                // empty steps (the one under the mouse lit up)
                for (int i = 0; i < steps; ++i)
                {
                    auto cell = juce::Rectangle<float> (gridX + (float) i * stepW, lane.getY(), stepW, laneH).reduced (juce::jmin (3.0f, stepW * 0.12f), juce::jmin (4.0f, laneH * 0.14f));
                    const bool hover = (int) li == hoverLane && i == hoverStep;
                    g.setColour (hover ? colour.withAlpha (0.28f) : p.text.withAlpha (p.light ? 0.05f : 0.035f));
                    g.fillRoundedRectangle (cell, 3.0f);
                }

                // hits: a full step each, or a slice of it for rolls; harder hits brighter
                std::vector<const gg::GrooveHit*> mine;
                for (const auto& h : groove->hits)
                    if (h.slot == slot) mine.push_back (&h);
                for (size_t k = 0; k < mine.size(); ++k)
                {
                    const auto& h = *mine[k];
                    double len = 0.25 - std::fmod (h.beat, 0.25);                 // to the end of its step...
                    if (k + 1 < mine.size()) len = juce::jmin (len, mine[k + 1]->beat - h.beat);   // ...or the next hit
                    const float x = gridX + (float) (h.beat * 4.0) * stepW;
                    const float w = (float) (len * 4.0) * stepW;
                    auto cell = juce::Rectangle<float> (x, lane.getY(), w, laneH).reduced (juce::jmin (2.5f, w * 0.12f), juce::jmin (4.0f, laneH * 0.14f));
                    const float alpha = juce::jmap (h.velocity, 0.3f, 1.0f, 0.35f, 1.0f);
                    g.setColour (colour.withAlpha (alpha));
                    g.fillRoundedRectangle (cell, 3.0f);
                    if (h.velocity >= 0.95f)
                    {
                        g.setColour (juce::Colours::white.withAlpha (p.light ? 0.35f : 0.22f));
                        g.fillRoundedRectangle (cell.withHeight (cell.getHeight() * 0.4f), 3.0f);
                    }
                }
            }

            // COACH MY BEAT: the steps the tip you're pointing at is about
            for (const auto& h : highlights)
            {
                const auto it = std::find (lanes.begin(), lanes.end(), h.slot);
                if (h.step < 0 || h.step >= steps || it == lanes.end()) continue;
                const auto li = (float) (it - lanes.begin());
                auto cell = juce::Rectangle<float> (gridX + (float) h.step * stepW, top + li * laneH, stepW, laneH).reduced (1.0f);
                g.setColour (p.blue.withAlpha (0.18f));
                g.fillRoundedRectangle (cell, 4.0f);
                g.setColour (p.blue);
                g.drawRoundedRectangle (cell, 4.0f, 2.0f);
            }

            // the playhead's line
            const bool playing = playhead >= 0;
            const double at = playing ? std::fmod (playhead, groove->lengthBeats()) : juce::jlimit (0.0, groove->lengthBeats(), cue);
            g.setColour (p.orange.withAlpha (playing ? 1.0f : 0.45f));
            g.fillRect (juce::Rectangle<float> (gridX + (float) (at * 4.0) * stepW - 1.0f, top, 2.0f, gridH));
        }

        // ---- on the timeline: the coach's marks for drums with no row yet, the playhead's handle ----
        for (const auto& h : highlights)
            if (h.step >= 0 && h.step < steps && std::find (lanes.begin(), lanes.end(), h.slot) == lanes.end())
            {
                g.setColour (p.blue);
                g.fillRoundedRectangle (juce::Rectangle<float> (gridX + (float) h.step * stepW + 2.0f, header.getBottom() - 4.0f, stepW - 4.0f, 3.0f), 1.5f);
            }
        {
            // where it plays, or (stopped) where play starts
            const bool playing = playhead >= 0;
            const double at = playing ? std::fmod (playhead, groove->lengthBeats()) : juce::jlimit (0.0, groove->lengthBeats(), cue);
            const float x = gridX + (float) (at * 4.0) * stepW;
            juce::Path head;
            const float hy = header.getBottom() - 1.0f, hw = juce::jmin (6.0f, stepW * 0.45f);
            head.addTriangle (x - hw, hy - 8.0f, x + hw, hy - 8.0f, x, hy);
            g.setColour (p.orange.withAlpha (playing ? 1.0f : 0.8f));
            g.fillPath (head);
        }

        // ---- the scroll bar, when the rows scroll ----
        if (gridH > geo.view.getHeight() + 0.5f)
        {
            const float vh = geo.view.getHeight();
            auto track = juce::Rectangle<float> ((float) getWidth() - 5.0f, geo.view.getY() + 2.0f, 4.0f, vh - 4.0f);
            const float thumbH = juce::jmax (24.0f, track.getHeight() * vh / gridH);
            const float pos = (geo.view.getY() - top) / (gridH - vh);
            g.setColour (p.line.withAlpha (0.6f));
            g.fillRoundedRectangle (track, 2.0f);
            g.setColour (p.dim);
            g.fillRoundedRectangle (track.withHeight (thumbH).withY (track.getY() + pos * (track.getHeight() - thumbH)), 2.0f);
        }
    }

    //==============================================================================
    SaucePage::SaucePage (GrooveGrabberProcessor& p) : proc (p)
    {
        for (int i = 0; i < gg::numGenres; ++i) genreBox.addItem (gg::genreName ((gg::Genre) i), i + 1);
        genreBox.onChange = [this]
        {
            if (updating) return;
            genre = (gg::Genre) (genreBox.getSelectedId() - 1);
            subStyle = gg::styleForEra (genre, era);
            grooveIndex = 0;
            showChoice();
        };
        genreBox.setTooltip ("The genre to read up on");
        addAndMakeVisible (genreBox);

        styleBox.onChange = [this]
        {
            if (updating || styleBox.getSelectedId() <= 0) return;
            subStyle = styleBox.getSelectedId() - 1;
            grooveIndex = 0;
            showChoice();
        };
        styleBox.setTooltip ("The style within the genre");
        addAndMakeVisible (styleBox);

        eraBox.addItem ("Any era", 1);
        for (int e = 0; e < gg::numEras; ++e) eraBox.addItem (gg::eraName (e), e + 2);
        eraBox.onChange = [this]
        {
            if (updating) return;
            era = eraBox.getSelectedId() - 2;
            showChoice();
        };
        eraBox.setTooltip ("The decade: adds how drums were made and sounded then");
        addAndMakeVisible (eraBox);

        for (auto* b : { &matchBuild, &useOnBuild })
        {
            b->getProperties().set ("style", "ghost");
            addChildComponent (*b);
        }
        matchBuild.setTooltip ("Back to the genre, style and decade picked on BUILD");
        matchBuild.onClick = [this]
        {
            lastBuildGenre = -99;      // forces a re-sync
            refresh();
        };
        useOnBuild.setTooltip ("Set BUILD's genre, style and decade to this, then go to BUILD to generate kits");
        useOnBuild.onClick = [this]
        {
            stopPreview();
            proc.setGenre (genre);
            proc.setStyle (subStyle);
            proc.setEra (era);
            refresh();
            if (onUseOnBuild) onUseOnBuild();
        };

        play.setTooltip ("Play this pattern with the kit picked here: one of BUILD's, or a groove's ORIGINAL kit (Space)");
        play.onClick = [this] { togglePlay(); };
        addAndMakeVisible (play);

        addAndMakeVisible (grid);
        grid.setNoteNamer ([this] (int note) { return dawNoteName (note); });
        grid.onEditStart = [this] { pushUndo(); };
        grid.onEdit = [this] (std::vector<gg::GrooveHit> hits) { applyHits (std::move (hits)); };
        grid.onAudition = [this] (gg::Slot slot, float velocity)
        {
            if (const int note = gg::mainNoteForSlot (slot); note >= 0) proc.player.trigger (note, velocity);
        };
        grid.onSeek = [this] (double beat) { playFrom (beat); };

        // which of BUILD's four kits plays the pattern
        for (int i = 0; i < 4; ++i)
        {
            auto* b = kitButtons.add (new juce::TextButton (juce::String (i + 1).paddedLeft ('0', 2)));
            b->getProperties().set ("style", "toggle");
            b->onClick = [this, i] { proc.setSauceKit (nullptr); proc.setActiveKit (i); showGroove(); repaint (patternArea); };
            addAndMakeVisible (b);
        }
        originalKit.getProperties().set ("style", "toggle");
        originalKit.onClick = [this] { useOriginalKit (true); };
        addChildComponent (originalKit);

        blankChip.getProperties().set ("style", "toggle");
        blankChip.setTooltip ("A blank pattern: build one from scratch with the sounds of the kit you picked");
        blankChip.onClick = [this] { openGroove ("blank"); };
        addAndMakeVisible (blankChip);

        swingSlider.setSliderStyle (juce::Slider::LinearHorizontal);
        swingSlider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        swingSlider.setRange (50.0, 66.0, 1.0);
        swingSlider.setDoubleClickReturnValue (true, 50.0);
        swingSlider.setTooltip ("Swing: 50% is straight, 54 to 58% light, 60 to 62% heavy, 66% a full triplet. Double-click for straight.");
        swingSlider.getProperties().set ("accent", pal().purple.toString());
        swingSlider.onDragStart = [this] { pushUndo(); };
        swingSlider.onValueChange = [this]
        {
            if (! swingSlider.isMouseButtonDown()) pushUndo();          // (a scroll or a double-click: one step each)
            setSwingPercent ((int) swingSlider.getValue());
        };
        addAndMakeVisible (swingSlider);

        for (auto* b : { &addDrum, &undo, &reset, &halfTime, &doubleTime })
        {
            b->getProperties().set ("style", "ghost");
            addAndMakeVisible (*b);
        }
        halfSpeed.getProperties().set ("style", "toggle");
        halfSpeed.setTooltip ("HALF SPEED: every step plays as an 8th note instead of a 16th, so the pattern plays at half speed at "
                              "your tempo (2 bars of steps take 4 bars). For a beat written on a half-time grid, where each box "
                              "is an 8th: type it in box for box at your song's tempo. The count over the steps reads 1 & 2 &. "
                              "DRAG MIDI, BUILD and the export play it that way. Click again to turn it off; UNDO takes it back.");
        halfSpeed.onClick = [this]
        {
            const auto id = currentId();
            if (id.isEmpty()) return;
            pushUndo();
            proc.setGrooveHalfSpeed (id, ! proc.getGroove (id)->halfSpeed);
            showGroove();
        };
        addAndMakeVisible (halfSpeed);
        grid.onLaneMenu = [this] (gg::Slot s) { showLaneMenu (s); };
        grid.onDragLanes = [this] (std::vector<gg::Slot> slots)
        {
            const auto f = writeMidi (slots);
            if (! f.existsAsFile()) { grid.laneDragFinished(); return; }
            startDragOut (f);
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, &grid,
                                                                        [safe = juce::Component::SafePointer<SaucePage> (this)]
            {
                if (safe != nullptr) { safe->endDragOut(); safe->grid.laneDragFinished(); }
            });
        };
        grid.laneHint = [this] (gg::Slot s) { return laneHintFor (s); };
        grid.onBars = [this] (int bars)
        {
            const auto id = currentId();
            if (id.isEmpty()) return;
            pushUndo();
            proc.setGrooveBars (id, bars);
            showGroove();
        };
        doubleTime.setTooltip ("Double time: the kick, snare and the rest twice as fast, played twice (the same number of bars). "
                               "The hats and ride keep their pace. UNDO takes it back.");
        auto feel = [this] (int f)
        {
            const auto id = currentId();
            if (id.isEmpty()) return;
            pushUndo();
            if (! proc.setGrooveFeel (id, f)) { auto& s = undoSteps[id]; if (! s.empty()) s.pop_back(); return; }
            showGroove();
        };
        halfTime.onClick = [feel] { feel (-1); };
        doubleTime.onClick = [feel] { feel (1); };
        addDrum.setTooltip ("Add a row for a drum this pattern doesn't use yet");
        addDrum.onClick = [this] { showAddDrum(); };
        undo.setTooltip ("Take back your last change to this pattern");
        undo.onClick = [this]
        {
            const auto id = currentId();
            auto& steps = undoSteps[id];
            if (steps.empty()) return;
            auto snap = std::move (steps.back());
            steps.pop_back();
            proc.editGroove (id, std::move (snap.hits), snap.swing, snap.bars, snap.halfSpeed ? 1 : 0);     // (the saved version again clears the change)
            showGroove();
        };
        reset.setTooltip ("Back to the original pattern (UNDO brings your version back)");
        reset.onClick = [this]
        {
            const auto id = currentId();
            if (showingMine())
            {
                // changes not saved yet: REVERT them (UNDO brings them back)
                if (proc.isGrooveEdited (id))
                {
                    pushUndo();
                    addedLanes.erase (id);
                    proc.resetGroove (id);
                    showGroove();
                    return;
                }
                // DELETE, once you've clicked it twice (it's kept in Backups too)
                if (! deleteArmed)
                {
                    deleteArmed = true;
                    showGroove();
                    disarmDelete.start (4000, [this] { if (deleteArmed) { deleteArmed = false; showGroove(); } });
                    return;
                }
                deleteArmed = false;
                disarmDelete.cancel();
                myShown = {};
                undoSteps.erase (id);
                addedLanes.erase (id);
                proc.deleteMyGroove (id);
                pickGroove (0);
                return;
            }
            if (! proc.isGrooveEdited (id) && addedLanes[id].empty()) return;
            pushUndo();
            addedLanes.erase (id);
            proc.resetGroove (id);
            showGroove();
        };

        saveMine.getProperties().set ("style", "accent");
        saveMine.getProperties().set ("accent", pal().blue.toString());
        saveMine.setTooltip ("Keep this pattern as your own, under a name: it's in every song, here and in BUILD's groove list");
        saveMine.onClick = [this] { startNaming(); };
        addAndMakeVisible (saveMine);

        saveChanges.getProperties().set ("style", "accent");
        saveChanges.getProperties().set ("accent", pal().orange.toString());
        saveChanges.setTooltip ("Put your changes into this groove (the version before is kept in Backups)");
        saveChanges.onClick = [this]
        {
            const auto id = currentId();
            if (proc.saveGrooveChanges (id)) addedLanes.erase (id);
            showGroove();
        };
        addChildComponent (saveChanges);
        renameMine.getProperties().set ("style", "ghost");
        renameMine.setTooltip ("Give this groove a new name (nothing else changes)");
        renameMine.onClick = [this] { startNaming (true); };
        addChildComponent (renameMine);

        myChip.getProperties().set ("style", "toggle");
        myChip.setTooltip ("Your own grooves, saved with SAVE AS MY GROOVE");
        myChip.onClick = [this] { showMyGroovesMenu(); };
        addAndMakeVisible (myChip);

        nameEdit.setFont (uiFont (16.0f));
        nameEdit.setBorder (juce::BorderSize<int> (2, 8, 2, 8));
        nameEdit.setInputRestrictions (60);
        nameEdit.onReturnKey = [this] { finishNaming (true); };
        nameEdit.onEscapeKey = [this] { finishNaming (false); };
        addChildComponent (nameEdit);
        nameOk.getProperties().set ("style", "accent");
        nameOk.onClick = [this] { finishNaming (true); };
        nameOk.setTooltip ("Save it in MY GROOVES. The pattern you started from stays as it was on BUILD.");
        nameReplace.getProperties().set ("style", "accent");
        nameReplace.onClick = [this] { finishNaming (true, {}, true); };
        nameReplace.setTooltip ("Save it in MY GROOVES, and BUILD's preview plays it in place of the pattern you started from");
        addChildComponent (nameReplace);
        nameCancel.getProperties().set ("style", "ghost");
        nameCancel.onClick = [this] { finishNaming (false); };
        addChildComponent (nameOk);
        addChildComponent (nameCancel);

        docView.setViewedComponent (&doc, false);
        docView.setScrollBarsShown (true, false);
        docView.setSingleStepSizes (0, 48);
        addAndMakeVisible (docView);

        // COACH MY BEAT: its report takes the write-up's place
        coachBtn.getProperties().set ("style", "accent");
        coachBtn.onClick = [this] { coachMyBeat(); };
        addAndMakeVisible (coachBtn);
        backToSauce.getProperties().set ("style", "ghost");
        backToSauce.setTooltip ("Back to the write-up for this style");
        backToSauce.onClick = [this] { closeCoach(); };
        addChildComponent (backToSauce);
        addChildComponent (coach);
        // (a tip's buttons start a fresh report, which rebuilds them: run after the click is done)
        coach.onTry = [this] (const gg::coach::Tip& t)
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SaucePage> (this), tip = t] { if (safe != nullptr) safe->applyCoachTip (tip); });
        };
        coach.onOnPurpose = [this] (const gg::coach::Tip& t)
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SaucePage> (this), id = t.id]
            {
                if (safe == nullptr) return;
                const auto gid = safe->currentId();
                auto ids = safe->proc.getCoachOnPurpose (gid);
                ids.addIfNotAlreadyThere (id);
                safe->proc.setCoachOnPurpose (gid, ids);        // (kept after the app closes)
                safe->coachMyBeat();
            });
        };
        coach.onBringBack = [this]
        {
            juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<SaucePage> (this)]
            {
                if (safe == nullptr) return;
                safe->proc.setCoachOnPurpose (safe->currentId(), {});
                safe->coachMyBeat();
            });
        };
        coach.onHover = [this] (const gg::coach::Tip* t) { grid.setHighlights (t != nullptr ? t->steps : std::vector<gg::coach::StepRef>()); };
        updateCoachButtons();
    }

    bool SaucePage::canCoach() const
    {
        const auto id = currentId();
        return id.isNotEmpty() && (id == "blank" || proc.isGrooveEdited (id) || gg::mygrooves::isMine (id));
    }

    void SaucePage::coachMyBeat()
    {
        if (! canCoach()) return;
        const auto g = currentGroove();
        if (g == nullptr) return;
        const auto id = currentId();
        const gg::coach::Context ctx { genre, subStyle, era, previewTempo() / g->speedFactor() };     // (HALF SPEED: the grid's own tempo)
        coach.setReport (gg::coach::coachBeat (*g, ctx, proc.getCoachOnPurpose (id)));
        coaching = true;
        coachedId = id;
        coachedHits = g->hits;
        coachedSwing = g->swing;
        coachedGenre = (int) genre;
        coachedStyle = subStyle;
        coachedEra = era;
        coach.setVisible (true);
        docView.setVisible (false);
        updateCoachButtons();
        resized();
        repaint();
    }

    void SaucePage::closeCoach()
    {
        if (! coaching) return;
        coaching = false;
        coachedId = {};
        coach.setVisible (false);
        docView.setVisible (true);
        grid.setHighlights ({});
        updateCoachButtons();
        resized();
        repaint();
    }

    void SaucePage::applyCoachTip (const gg::coach::Tip& tip)
    {
        const auto id = currentId();
        if (id.isEmpty() || id != coachedId || ! tip.hasFix) return;
        pushUndo();
        const auto g = currentGroove();
        proc.editGroove (id, tip.fixHits, tip.fixSwing >= 0 ? tip.fixSwing : (g != nullptr ? g->swing : 0.0f));
        if (playingHere) if (const auto ng = currentGroove()) proc.player.setSwing (ng->swing);
        showGroove();
        repaint (dragArea);
        coachMyBeat();          // what's left to work on
    }

    void SaucePage::updateCoachButtons()
    {
        const bool can = canCoach();
        coachBtn.setEnabled (can);
        coachBtn.setButtonText (coaching ? "COACH AGAIN" : "COACH MY BEAT");
        coachBtn.getProperties().set ("accent", pal().purple.toString());
        const auto& style = gg::styleFor (genre, subStyle);
        coachBtn.setTooltip (can ? "Look at your beat next to " + (subStyle == 0 ? gg::genreName (genre) : style.name) + " and get tips, with TRY IT to make each change"
                                 : "Change the pattern (or start from BLANK, or open one of MY GROOVES) and the coach looks at your beat");
        backToSauce.setVisible (coaching);
    }

    SaucePage::~SaucePage()
    {
        stopTimer();
        if (playingHere) stopPreview();
        proc.setSauceShowing (false);         // BUILD's kit plays again (the groove's own kit was SAUCE's only)
        proc.setSauceKit (nullptr);
        docView.setViewedComponent (nullptr, false);
    }

    juce::String SaucePage::dawNoteName (int note) const
    {
        const auto& daw = gg::dawGuide (gg::chosenDaw (proc.getSettings().get ("daw")));
        return gg::dawNoteName (note, daw) + " (" + juce::String (note) + ")";
    }

    bool SaucePage::isFollowingBuild() const
    {
        const auto& o = proc.options;
        return o.genre == genre && o.subStyle == subStyle && o.era == era;
    }

    void SaucePage::choose (gg::Genre g, int sub, int e)
    {
        genre = g;
        subStyle = juce::jlimit (0, (int) gg::stylesOf (g).size() - 1, sub);
        era = juce::jlimit (-1, gg::numEras - 1, e);
        grooveIndex = 0;
        showChoice();
    }

    void SaucePage::setSwingPercent (int percent)
    {
        const auto id = currentId();
        if (id.isEmpty()) return;
        proc.setGrooveSwing (id, gg::swingFromPercent (percent));
        if (playingHere) if (const auto g = currentGroove()) proc.player.setSwing (g->swing);
        showGroove();
        repaint (dragArea);
    }

    void SaucePage::updateKitButtons()
    {
        const bool original = playsOriginalKit();
        for (int i = 0; i < kitButtons.size(); ++i)
        {
            auto* b = kitButtons[i];
            const bool has = i < (int) proc.kits.size();
            b->setEnabled (has);
            b->setToggleState (has && i == proc.activeKit && ! original, juce::dontSendNotification);
            b->setTooltip (has ? "Kit " + juce::String (i + 1) + ": " + proc.kits[(size_t) i].name + " (plays the pattern; the same as clicking it on BUILD)"
                               : juce::String ("Generate kits on BUILD to hear the pattern with them"));
        }
        // one of my grooves with its kit kept: ORIGINAL plays it with that kit
        const bool show = hasOriginalKit();
        originalKit.setToggleState (original, juce::dontSendNotification);
        if (show)
            if (const auto* e = gg::mygrooves::entry (myShown); e != nullptr && e->kit != nullptr)
                originalKit.setTooltip ("Its original kit: " + e->kit->name + ", the kit it was saved with. It plays here on SAUCE only; "
                                        "BUILD's four kits stay as they are.");
        if (originalKit.isVisible() != show)
        {
            originalKit.setVisible (show);
            resized();
        }
    }

    bool SaucePage::hasOriginalKit() const
    {
        if (! showingMine()) return false;
        const auto* e = gg::mygrooves::entry (myShown);
        return e != nullptr && e->kit != nullptr;
    }

    bool SaucePage::playsOriginalKit() const
    {
        return hasOriginalKit() && proc.getSauceKit() != nullptr;
    }

    void SaucePage::useOriginalKit (bool use)
    {
        const auto* e = showingMine() ? gg::mygrooves::entry (myShown) : nullptr;
        proc.setSauceKit (use && e != nullptr ? e->kit : nullptr);
        showGroove();             // (its rows: the drums that kit has)
        repaint (patternArea);
    }

    void SaucePage::refresh()
    {
        updateKitButtons();
        // BUILD changed since we last looked: follow it. Otherwise keep what you picked here.
        const auto& o = proc.options;
        if ((int) o.genre != lastBuildGenre || o.subStyle != lastBuildStyle || o.era != lastBuildEra)
        {
            lastBuildGenre = (int) o.genre;
            lastBuildStyle = o.subStyle;
            lastBuildEra = o.era;
            if (! (o.genre == genre && o.subStyle == subStyle && o.era == era)) grooveIndex = 0;
            genre = o.genre;
            subStyle = o.subStyle;
            era = o.era;
            showChoice();
            openGroove (proc.grooveId);          // the pattern BUILD is playing
            return;
        }
        fillBoxes();
        showGroove();
        resized();
        repaint();
    }

    void SaucePage::fillBoxes()
    {
        const juce::ScopedValueSetter<bool> busy (updating, true);
        genreBox.setSelectedId ((int) genre + 1, juce::dontSendNotification);
        if (stylesShownFor != genre)
        {
            stylesShownFor = genre;
            styleBox.clear (juce::dontSendNotification);
            const auto& list = gg::stylesOf (genre);
            for (int i = 0; i < (int) list.size(); ++i)
                styleBox.addItem (i == 0 ? "General " + gg::genreName (genre) : list[(size_t) i].name, i + 1);
        }
        styleBox.setSelectedId (subStyle + 1, juce::dontSendNotification);
        eraBox.setSelectedId (era + 2, juce::dontSendNotification);
        const bool following = isFollowingBuild();
        matchBuild.setVisible (! following);
        useOnBuild.setVisible (! following);
    }

    void SaucePage::showChoice()
    {
        fillBoxes();
        myShown = {};
        if (naming) finishNaming (false);
        const auto& style = gg::styleFor (genre, subStyle);
        grooveIds.clear();
        for (const auto* g : gg::sauceGrooves (style)) grooveIds.add (g->id);
        grooveChips.clear();
        for (int i = 0; i < grooveIds.size(); ++i)
        {
            const auto& name = gg::grooveFor (grooveIds[i]).name;
            auto* b = grooveChips.add (new juce::TextButton (name.toUpperCase()));
            b->getProperties().set ("style", "toggle");
            b->setTooltip ("Show the " + name + " pattern");
            b->onClick = [this, i] { pickGroove (i); };
            addAndMakeVisible (b);
        }
        pickGroove (juce::jlimit (0, juce::jmax (0, grooveIds.size() - 1), grooveIndex));

        doc.setMarkdown (gg::sauceMarkdown (genre, subStyle, era));
        resized();
        docView.setViewPosition (0, 0);
        repaint();
    }

    void SaucePage::pickGroove (int index)
    {
        grooveIndex = index;
        myShown = {};
        deleteArmed = false;
        for (int i = 0; i < grooveChips.size(); ++i) grooveChips[i]->setToggleState (i == index, juce::dontSendNotification);
        showGroove();
        if (playingHere)
            if (const auto g = currentGroove())
            {
                proc.player.setGroove (g.get());
                proc.player.setSwing (g->swing);
                proc.player.setTempo (previewTempo());
            }
    }

    juce::String SaucePage::currentId() const
    {
        if (myShown.isNotEmpty()) return myShown;
        return juce::isPositiveAndBelow (grooveIndex, grooveIds.size()) ? grooveIds[grooveIndex] : juce::String();
    }

    bool SaucePage::showingMine() const
    {
        return myShown.isNotEmpty();
    }

    void SaucePage::pickMine (const juce::String& id, bool withOriginalKit)
    {
        const auto* e = gg::mygrooves::entry (id);
        if (e == nullptr) return;
        proc.setSauceKit (withOriginalKit ? e->kit : nullptr);     // (BUILD's kits stay as they are either way)
        myShown = id;
        deleteArmed = false;
        for (auto* c : grooveChips) c->setToggleState (false, juce::dontSendNotification);
        showGroove();
        if (playingHere)
            if (const auto g = currentGroove())
            {
                proc.player.setGroove (g.get());
                proc.player.setSwing (g->swing);
                proc.player.setTempo (previewTempo());
            }
        resized();
    }

    void SaucePage::openGroove (const juce::String& id)
    {
        if (gg::mygrooves::isMine (id)) { pickMine (id); return; }
        if (gg::grooveFor (id).id != id) return;
        int index = grooveIds.indexOf (id);
        if (index < 0 && id == "blank")
        {
            grooveIds.add (id);                  // (the BLANK button stands for it)
            index = grooveIds.size() - 1;
        }
        if (index < 0)
        {
            // a groove from another style: a button for it next to this style's
            grooveIds.add (id);
            const auto& name = gg::grooveFor (id).name;
            auto* b = grooveChips.add (new juce::TextButton (name.toUpperCase()));
            b->getProperties().set ("style", "toggle");
            b->setTooltip ("BUILD's groove: " + name);
            const int i = grooveIds.size() - 1;
            b->onClick = [this, i] { pickGroove (i); };
            addAndMakeVisible (b);
            index = i;
        }
        pickGroove (index);
        resized();
    }

    void SaucePage::showMyGroovesMenu()
    {
        const auto all = gg::mygrooves::list();
        juce::PopupMenu m, others;
        std::array<juce::PopupMenu, gg::numGenres> byGenre;
        int here = 0;
        // each groove: load it with its original kit (the kit it was saved with, on SAUCE only) or onto BUILD's kit.
        // Clicking its name loads it with its original kit, when it has one.
        const auto* buildKit = proc.getActiveKit();
        const auto onBuild = buildKit != nullptr && buildKit->isValid()
                               ? "Onto BUILD's current kit: " + juce::String (proc.activeKit + 1).paddedLeft ('0', 2) + " " + buildKit->name
                               : juce::String ("Onto BUILD's current kit (none built yet)");
        for (int i = 0; i < (int) all.size(); ++i)
        {
            const auto& e = all[(size_t) i];
            const auto text = e.groove->name + "   (" + juce::String (e.groove->bpm, 0) + ")";
            const bool shown = e.groove->id == myShown, original = shown && playsOriginalKit();
            juce::PopupMenu load;
            if (e.kit != nullptr) load.addItem (2 * i + 1, "With its original kit: " + e.kit->name, true, original);
            else load.addItem (-2, "Its original kit wasn't kept (saved before 1.0.29)", false);
            load.addItem (2 * i + 2, onBuild, true, shown && ! original);
            auto& into = e.genre == genre ? m : byGenre[(size_t) e.genre];
            if (e.genre == genre && here++ == 0) m.addSectionHeader ("MY " + gg::genreName (genre).toUpperCase() + " GROOVES");
            into.addSubMenu (text, load, true, nullptr, shown, e.kit != nullptr ? 2 * i + 1 : 2 * i + 2);
        }
        for (int g = 0; g < gg::numGenres; ++g)
            if (byGenre[(size_t) g].getNumItems() > 0) others.addSubMenu (gg::genreName ((gg::Genre) g), byGenre[(size_t) g]);
        if (others.getNumItems() > 0)
        {
            if (here > 0) m.addSeparator();
            m.addSubMenu (here > 0 ? "Other genres" : "From other genres", others);
        }
        if (all.empty()) m.addItem (-1, "None yet. Change a pattern, then press SAVE AS MY GROOVE.", false);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&myChip), [this, all, safe = juce::Component::SafePointer<SaucePage> (this)] (int r)
        {
            // 2i + 1: with its original kit, 2i + 2: onto BUILD's kit
            if (safe == nullptr || r <= 0 || (r - 1) / 2 >= (int) all.size()) return;
            pickMine (all[(size_t) (r - 1) / 2].groove->id, r % 2 == 1);
        });
    }

    void SaucePage::startNaming (bool rename)
    {
        const auto g = currentGroove();
        if (g == nullptr) return;
        renaming = rename && showingMine();
        juce::String name = g->name;
        if (! renaming)
        {
            // a name that isn't taken yet: My Boom Bap, My Boom Bap 2... and for a copy of yours, the next number
            // ("DK Trap 1" -> "DK Trap 2"), or "... 2"
            juce::StringArray taken;
            for (const auto& e : gg::mygrooves::list()) taken.add (e.groove->name);
            juce::String stem = showingMine() ? g->name : "My " + g->name;
            int n = 1;
            const auto digits = stem.getTrailingIntValue();
            if (showingMine() && digits > 0 && stem.endsWith (juce::String (digits)))
            {
                n = digits;
                stem = stem.dropLastCharacters (juce::String (digits).length()).trimEnd();
            }
            name = showingMine() ? stem + " " + juce::String (n + 1) : stem;
            for (int k = n + 1; taken.contains (name, true) && k < n + 200; ++k) name = stem + " " + juce::String (k + (showingMine() ? 1 : 0));
        }
        naming = true;
        nameEdit.setColour (juce::TextEditor::backgroundColourId, pal().sunken);
        nameEdit.setColour (juce::TextEditor::outlineColourId, pal().blue);
        nameEdit.setColour (juce::TextEditor::focusedOutlineColourId, pal().blue);
        nameEdit.setText (name, false);
        nameEdit.applyColourToAllText (pal().text);
        nameOk.setButtonText (renaming ? "RENAME" : "SAVE");
        nameOk.setTooltip (renaming ? "Give this groove its new name"
                                    : "Save it in MY GROOVES. The pattern you started from stays as it was on BUILD.");
        nameOk.getProperties().set ("accent", pal().blue.toString());
        nameReplace.getProperties().set ("accent", pal().orange.toString());
        showGroove();                  // the name box in, the edit buttons out
        resized();
        nameEdit.grabKeyboardFocus();
        nameEdit.selectAll();
        repaint (patternArea);
    }

    void SaucePage::finishNaming (bool save, const juce::String& givenName, bool replaceOnBuild)
    {
        const auto name = (givenName.isNotEmpty() ? givenName : nameEdit.getText()).trim();
        naming = false;
        if (save && name.isNotEmpty())
        {
            if (renaming && showingMine())
                proc.renameMyGroove (myShown, name);
            else if (! renaming)
            {
                const auto from = currentId();
                const auto& style = gg::styleFor (genre, subStyle);
                const auto id = proc.saveMyGroove (from, name, genre, style.id);
                if (id.isNotEmpty())
                {
                    // your version lives on under its new name; the pattern you started from goes back to how it
                    // was saved (UNDO on it brings your changes back)
                    if (proc.isGrooveEdited (from))
                    {
                        auto& steps = undoSteps[from];
                        steps.push_back ({ proc.getGroove (from)->hits, proc.getGroove (from)->swing, proc.getGroove (from)->bars,
                                           proc.getGroove (from)->halfSpeed });
                        proc.resetGroove (from);
                    }
                    if (replaceOnBuild) proc.setGrooveId (id);          // BUILD plays yours in its place
                    pickMine (id, proc.getSauceKit() != nullptr);        // (saved with the kit you hear: it keeps playing)
                }
            }
        }
        resized();
        showGroove();
    }

    //==============================================================================
    // A pattern dropped in: from Song Savant (its drum piano roll, an ARRANGE box, the drum card), a DAW, or SAUCE
    static bool isMidiFile (const juce::File& f)    { return f.hasFileExtension ("mid;midi;smf"); }

    bool SaucePage::isOwnDragOut (const juce::StringArray& files) const
    {
        // the file being dragged out, or just dropped (a few seconds' grace: some systems end the drag before the drop lands)
        if (draggedOut == juce::File()) return false;
        if (draggedOutEnded != juce::Time() && (juce::Time::getCurrentTime() - draggedOutEnded).inSeconds() > 5.0) return false;
        for (const auto& f : files) if (juce::File (f) == draggedOut) return true;
        return false;
    }

    bool SaucePage::isInterestedInFileDrag (const juce::StringArray& files)
    {
        if (isOwnDragOut (files)) return false;           // (let go over Groove Grabber: nothing happens)
        for (const auto& f : files) if (isMidiFile (juce::File (f))) return true;
        return false;
    }

    void SaucePage::filesDropped (const juce::StringArray& files, int, int)
    {
        dropHover = false;
        if (isOwnDragOut (files)) { repaint(); return; }
        for (const auto& f : files)
            if (isMidiFile (juce::File (f))) { dropMidi (juce::File (f)); break; }
        repaint();
    }

    bool SaucePage::dropMidi (const juce::File& file)
    {
        const auto id = proc.importMyGroove (file, genre, gg::styleFor (genre, subStyle).id, previewTempo());
        if (id.isEmpty()) return false;
        pickMine (id, proc.getSauceKit() != nullptr);      // (kept with the kit you hear: it keeps playing)
        return true;
    }

    void SaucePage::paintOverChildren (juce::Graphics& g)
    {
        if (! dropHover) return;
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (10.0f);
        g.setColour (p.bg.withAlpha (0.6f));
        g.fillRoundedRectangle (r, 14.0f);
        juce::Path box, dashed;
        box.addRoundedRectangle (r, 14.0f);
        const float dashes[] = { 10.0f, 7.0f };
        juce::PathStrokeType (2.0f).createDashedStroke (dashed, box, dashes, 2);
        g.setColour (p.orange);
        g.fillPath (dashed);
        g.setColour (p.text);
        g.setFont (headFont (22.0f));
        g.drawText ("DROP A MIDI PATTERN", r.withTrimmedBottom (40.0f), juce::Justification::centred);
        g.setColour (p.dim);
        g.setFont (uiFont (15.0f, false));
        g.drawText ("It becomes one of MY GROOVES (up to 4 bars)", r.withTrimmedTop (40.0f), juce::Justification::centred);
    }

    std::shared_ptr<const gg::Groove> SaucePage::currentGroove() const
    {
        const auto id = currentId();
        return id.isEmpty() ? nullptr : proc.getGroove (id);
    }

    std::vector<gg::Slot> SaucePage::lanesFor (const juce::String& id) const
    {
        // the original's drums, any you've added hits for, and any you added rows for
        std::vector<gg::Slot> lanes;
        auto add = [&lanes] (gg::Slot s) { if (std::find (lanes.begin(), lanes.end(), s) == lanes.end()) lanes.push_back (s); };
        if (! gg::mygrooves::isMine (id)) for (const auto& h : gg::grooveFor (id).hits) add (h.slot);
        if (id == "blank")
        {
            // a blank pad: a row for every sound in the kit you picked, all 32 of a 32-sound kit (the rows scroll
            // when they don't fit), or the usual drums before there are kits
            if (const auto* k = const_cast<GrooveGrabberProcessor&> (proc).kitOnSauce())
            {
                for (auto s : k->shownSlots())
                    if (! (*k)[s].isEmpty()) add (s);
                for (int i = 0; i < k->bankCount(); ++i)          // (and the song's FX, after the kit's sounds)
                    if (! (*k)[gg::bankSlot (i)].isEmpty()) add (gg::bankSlot (i));
            }
            if (lanes.empty())
                for (auto s : { gg::Slot::kick, gg::Slot::snare, gg::Slot::clap, gg::Slot::closedHat, gg::Slot::openHat, gg::Slot::perc1 }) add (s);
        }
        if (const auto g = proc.getGroove (id)) for (const auto& h : g->hits) add (h.slot);
        if (const auto it = addedLanes.find (id); it != addedLanes.end()) for (auto s : it->second) add (s);
        // in the pads' order: Kick, Kick 2, 808, 808 2, Snare...
        std::sort (lanes.begin(), lanes.end(), [] (gg::Slot a, gg::Slot b) { return gg::slotRank (a) < gg::slotRank (b); });
        return lanes;
    }

    juce::String SaucePage::laneHintFor (gg::Slot s) const
    {
        // only when this kit hasn't got the sound: what plays in its place (FX 4 -> FX 2), or that it's silent
        const auto* k = const_cast<GrooveGrabberProcessor&> (proc).kitOnSauce();
        if (k == nullptr || (k->hasPad (s) && ! (*k)[s].isEmpty())) return {};
        if (k->hasPad (s) && ! gg::isSecondSound (s)) return "no sound";
        const auto f = k->soundingSlot (s);
        if (f == gg::Slot::count) return "no sound";
        return "plays " + (f == gg::Slot::bass808 ? juce::String ("808") : gg::slotName (f));
    }

    void SaucePage::showLaneMenu (gg::Slot from)
    {
        const auto id = currentId();
        if (id.isEmpty()) return;
        const auto* k = const_cast<GrooveGrabberProcessor&> (proc).kitOnSauce();
        int used = 0;
        for (const auto& h : proc.getGroove (id)->hits) used += h.slot == from ? 1 : 0;
        const auto name = from == gg::Slot::bass808 ? juce::String ("808") : gg::slotName (from);
        juce::PopupMenu to, m;
        // the drums this kit has a sound on (what plays them now first, when the row falls back to it)
        const auto falls = k != nullptr ? k->soundingSlot (from) : gg::Slot::count;
        std::vector<gg::Slot> slots;
        if (falls != gg::Slot::count && falls != from) slots.push_back (falls);
        for (auto s : addableSlots())
            if (s != from && s != falls && (k == nullptr || ! (*k)[s].isEmpty())) slots.push_back (s);
        for (size_t i = 0; i < slots.size(); ++i)
        {
            const auto n = slots[i] == gg::Slot::bass808 ? juce::String ("808") : gg::slotName (slots[i]);
            to.addItem (100 + (int) i, n + (slots[i] == falls ? "   (what plays it on this kit now)" : juce::String()));
        }
        m.addSectionHeader (name.toUpperCase() + (used > 0 ? "  (" + juce::String (used) + (used == 1 ? " HIT)" : " HITS)") : juce::String()));
        m.addItem (1, "Hear it");
        m.addSubMenu ("Move its hits to...", to, used > 0 && ! slots.empty());
        m.addItem (2, "Clear this row", used > 0);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&grid),
                         [this, from, slots, safe = juce::Component::SafePointer<SaucePage> (this)] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            if (r == 1) { proc.player.trigger (gg::mainNoteForSlot (from), 0.9f); return; }
            if (r == 2) { moveLane (from, gg::Slot::count); return; }
            if (r >= 100 && r < 100 + (int) slots.size()) moveLane (from, slots[(size_t) r - 100]);
        });
    }

    void SaucePage::moveLane (gg::Slot from, gg::Slot to)
    {
        const auto id = currentId();
        if (id.isEmpty() || from == to) return;
        const auto g = proc.getGroove (id);
        // the target's steps stay as they are; the row's other hits move over as they are (a roll stays a roll)
        std::set<int> taken;
        for (const auto& h : g->hits) if (h.slot == to) taken.insert ((int) std::floor (h.beat * 4.0 + 1.0e-6));
        std::vector<gg::GrooveHit> hits;
        int moved = 0;
        for (auto h : g->hits)
        {
            if (h.slot == from)
            {
                if (to == gg::Slot::count || taken.count ((int) std::floor (h.beat * 4.0 + 1.0e-6)) > 0) continue;
                h.slot = to;
                ++moved;
            }
            hits.push_back (h);
        }
        pushUndo();
        if (to != gg::Slot::count)
        {
            auto& added = addedLanes[id];
            if (std::find (added.begin(), added.end(), to) == added.end()) added.push_back (to);
        }
        proc.editGroove (id, std::move (hits));
        showGroove();
        juce::ignoreUnused (moved);
    }

    std::vector<gg::Slot> SaucePage::addableSlots() const
    {
        // the drums of the kit you picked (all 32 pads of a 32-sound kit, the usual 17 before there are kits), then the
        // Song FX it has a sound on
        const auto* k = const_cast<GrooveGrabberProcessor&> (proc).kitOnSauce();
        auto slots = k != nullptr ? k->shownSlots() : gg::kitSlots (17);
        if (k != nullptr)
            for (int i = 0; i < k->bankCount(); ++i)
                if (! (*k)[gg::bankSlot (i)].isEmpty()) slots.push_back (gg::bankSlot (i));
        return slots;
    }

    void SaucePage::showGroove()
    {
        if (showingMine() && gg::mygrooves::find (myShown) == nullptr) { myShown = {}; deleteArmed = false; }   // deleted meanwhile
        if (! hasOriginalKit() && proc.getSauceKit() != nullptr) proc.setSauceKit (nullptr);   // another pattern: BUILD's kit
        updateKitButtons();
        const auto id = currentId();
        const bool mine = showingMine();
        grid.setGroove (currentGroove(), id.isEmpty() ? std::vector<gg::Slot>() : lanesFor (id));
        if ((grid.numLanes() > 10) != manyRows) resized();
        const auto it = undoSteps.find (id);
        undo.setEnabled (it != undoSteps.end() && ! it->second.empty());
        const bool changed = proc.isGrooveEdited (id);
        if (changed) deleteArmed = false;
        reset.setButtonText (mine ? (changed ? "REVERT" : (deleteArmed ? "SURE? DELETE" : "DELETE")) : "RESET");
        reset.getProperties().set ("style", mine && deleteArmed ? "accent" : "ghost");
        reset.setTooltip (mine ? (changed ? "Back to your groove as it's saved (UNDO brings your changes back)"
                                          : "Delete this groove from MY GROOVES (click twice; a copy stays in Backups)")
                               : "Back to the original pattern (UNDO brings your version back)");
        reset.setEnabled (mine || changed || (addedLanes.count (id) > 0 && ! addedLanes.at (id).empty()));
        addDrum.setEnabled (id.isNotEmpty() && [this, &id]
        {
            const auto lanes = lanesFor (id);
            for (auto s : addableSlots()) if (std::find (lanes.begin(), lanes.end(), s) == lanes.end()) return true;
            return false;
        }());
        saveMine.setButtonText (mine ? "SAVE AS COPY" : "SAVE AS MY GROOVE");
        saveMine.setTooltip (mine ? "Save this as a new groove of its own; this one stays as it's saved"
                                  : "Keep this pattern as your own, under a name: it's in every song, here and in BUILD's groove list");
        saveMine.setEnabled (id.isNotEmpty());
        {
            const auto g = id.isEmpty() ? nullptr : proc.getGroove (id);
            const bool fits = g != nullptr && g->bars * 2 <= gg::maxBars;
            halfSpeed.setEnabled (g != nullptr);
            halfSpeed.setToggleState (g != nullptr && g->halfSpeed, juce::dontSendNotification);
            halfTime.setEnabled (fits);
            doubleTime.setEnabled (g != nullptr);
            halfTime.setTooltip (fits ? "Half time: the kick, snare and the rest spread over twice the length (the snare moves to 3), "
                                        "so 1 bar becomes 2 and 2 become 4. The hats and ride keep their pace. UNDO takes it back."
                                      : "Half time doubles the length, and this pattern would go past 4 bars. Take it down to 1 or 2 bars "
                                        "(- beside the bars), or play it half time on BUILD (OPTIONS > TIME: HALF).");
        }
        saveMine.getProperties().set ("accent", pal().blue.toString());

        const auto count = (int) gg::mygrooves::list().size();
        juce::String chip = "MY GROOVES" + (count > 0 ? " (" + juce::String (count) + ")" : juce::String());
        if (mine) if (const auto g = currentGroove()) chip = "MY: " + g->name.toUpperCase();
        myChip.setButtonText (chip);
        myChip.setToggleState (mine, juce::dontSendNotification);
        blankChip.setToggleState (id == "blank", juce::dontSendNotification);
        if (const auto g = currentGroove())
            swingSlider.setValue (gg::swingPercent (*g), juce::dontSendNotification);
        swingSlider.setEnabled (id.isNotEmpty());
        swingSlider.setVisible (! naming);

        for (auto* b : { &saveMine, &addDrum, &undo, &reset, &halfTime, &doubleTime, &halfSpeed }) b->setVisible (! naming);
        const bool relayout = renameMine.isVisible() != (! naming && mine) || saveChanges.isVisible() != (! naming && mine && changed);
        renameMine.setVisible (! naming && mine);
        saveChanges.setVisible (! naming && mine && changed);
        if (relayout) resized();          // SAVE and RENAME come and go: the edit bar makes room for them
        for (auto* c : std::initializer_list<juce::Component*> { &nameEdit, &nameOk, &nameCancel }) c->setVisible (naming);
        nameReplace.setVisible (naming && ! renaming);

        // the coach's report is about one groove as it was, in one style: another groove closes it, a change dates it
        if (coaching)
        {
            if (currentId() != coachedId) closeCoach();
            else
            {
                const auto g = currentGroove();
                coach.setStale (g == nullptr || ! gg::sameHits (g->hits, coachedHits) || std::abs (g->swing - coachedSwing) > 1.0e-4f
                                || coachedGenre != (int) genre || coachedStyle != subStyle || coachedEra != era);
            }
        }
        updateCoachButtons();
        repaint (patternArea);
    }

    void SaucePage::pushUndo()
    {
        const auto id = currentId();
        if (id.isEmpty()) return;
        auto& steps = undoSteps[id];
        const auto g = proc.getGroove (id);
        steps.push_back ({ g->hits, g->swing, g->bars, g->halfSpeed });
        if (steps.size() > 64) steps.erase (steps.begin());
    }

    void SaucePage::applyHits (std::vector<gg::GrooveHit> hits)
    {
        const auto id = currentId();
        if (id.isEmpty()) return;
        proc.editGroove (id, std::move (hits));       // the same as the original resets it
        showGroove();
    }

    void SaucePage::showAddDrum()
    {
        const auto id = currentId();
        if (id.isEmpty()) return;
        const auto lanes = lanesFor (id);
        juce::PopupMenu m;
        m.addSectionHeader ("ADD A ROW FOR");
        for (auto slot : addableSlots())
        {
            if (std::find (lanes.begin(), lanes.end(), slot) != lanes.end()) continue;
            m.addItem ((int) slot + 1, gg::slotName (slot) + "   " + dawNoteName (gg::mainNoteForSlot (slot)));
        }
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&addDrum), [this, id, safe = juce::Component::SafePointer<SaucePage> (this)] (int r)
        {
            if (safe == nullptr || r <= 0 || id != currentId()) return;
            addedLanes[id].push_back ((gg::Slot) (r - 1));
            showGroove();
        });
    }

    double SaucePage::previewTempo() const
    {
        // your song's tempo while it's your song's style; each pattern's own tempo when you're reading up on another
        // (some styles borrow a groove that's played at its own speed: a boom bap groove in country rap)
        if (isFollowingBuild())
            return playingHere ? savedTempo : (proc.options.bpm > 0 ? proc.options.bpm : proc.player.getTempo());
        if (const auto g = currentGroove()) return g->bpm;
        return gg::styleFor (genre, subStyle).bpm;
    }

    juce::String SaucePage::dropHint() const
    {
        const auto& daw = gg::dawGuide (gg::chosenDaw (proc.getSettings().get ("daw")));
        return "DRAG MIDI, then drop it " + daw.groove + ".";
    }

    juce::String SaucePage::getTooltip()
    {
        return dragArea.contains (getMouseXYRelative()) ? dropHint() : juce::String();
    }

    void SaucePage::togglePlay()
    {
        if (playingHere) { stopPreview(); return; }
        const auto g = currentGroove();
        if (g == nullptr) return;
        savedSwing = proc.player.getSwing();
        savedTempo = proc.player.getTempo();
        playingHere = true;
        proc.player.setGroove (g.get());       // (an edit stays alive in the processor while it's the current one)
        proc.player.setSwing (g->swing);
        proc.player.setTempo (previewTempo());
        proc.player.setGroovePlaying (true);
        // from where the playhead rests (the last place you clicked on the timeline)
        const double from = juce::jlimit (0.0, g->lengthBeats() - 0.25, grid.getCue());
        proc.player.seekGroove (from);
        grid.setPlayhead (from);
        play.setToggleState (true, juce::dontSendNotification);
        startTimerHz (30);
        repaint();
    }

    void SaucePage::playFrom (double beat)
    {
        const auto g = currentGroove();
        if (g == nullptr) return;
        beat = juce::jlimit (0.0, g->lengthBeats() - 0.25, beat);
        grid.setCue (beat);
        if (! playingHere) { togglePlay(); return; }
        proc.player.seekGroove (beat);
        grid.setPlayhead (beat);
    }

    void SaucePage::stopPreview()
    {
        if (! playingHere) return;
        playingHere = false;
        proc.player.setGroovePlaying (false);
        proc.playBuildGroove();         // BUILD's preview groove again (in its TIME: half / double)
        proc.player.setSwing (savedSwing);
        proc.player.setTempo (savedTempo);
        play.setToggleState (false, juce::dontSendNotification);
        grid.setPlayhead (-1);
        stopTimer();
        proc.sendChangeMessage();
        repaint();
    }

    void SaucePage::timerCallback()
    {
        if (! playingHere) { stopTimer(); return; }
        if (! proc.player.isGroovePlaying()) { stopPreview(); return; }     // stopped elsewhere (Space on another page...)
        grid.setPlayhead (proc.player.getGrooveBeat());
    }

    void SaucePage::visibilityChanged()
    {
        if (! isVisible()) stopPreview();
        proc.setSauceShowing (isVisible());   // a groove's original kit plays while SAUCE shows it, BUILD's kit elsewhere
    }

    void SaucePage::lookAndFeelChanged()
    {
        layoutDoc();
        repaint();
    }

    void SaucePage::layoutDoc()
    {
        if (docView.getWidth() <= 0) return;
        const int w = docView.getWidth() - docView.getScrollBarThickness() - 4;
        const int h = doc.layoutFor (w);
        doc.setSize (w, juce::jmax (h, docView.getHeight()));
        doc.repaint();
    }

    juce::File SaucePage::writeMidi (const std::vector<gg::Slot>& only) const
    {
        auto g = currentGroove();
        if (g == nullptr) return {};
        const auto& style = gg::styleFor (genre, subStyle);
        const double bpm = previewTempo();
        const auto styleName = subStyle == 0 ? gg::genreName (genre) : style.name;
        const auto folder = gg::paths::documentsDir().getChildFile ("Sauce MIDI");
        folder.createDirectory();
        // only some drums (a name dragged, or the lit ones): just their hits, the drums named in the file and its track
        juce::String parts;
        if (! only.empty())
        {
            auto part = std::make_shared<gg::Groove> (*g);
            part->hits.erase (std::remove_if (part->hits.begin(), part->hits.end(),
                                              [&only] (const gg::GrooveHit& h) { return std::find (only.begin(), only.end(), h.slot) == only.end(); }),
                              part->hits.end());
            juce::StringArray names;
            for (auto s : only) names.add (s == gg::Slot::bass808 ? juce::String ("808") : gg::slotName (s));
            parts = names.size() <= 3 ? names.joinIntoString (" + ") : juce::String (names.size()) + " drums";
            part->name = g->name + " - " + parts;
            g = part;
        }
        const auto f = folder.getChildFile (gg::paths::safeFileName (styleName + " - " + g->name + (proc.isGrooveEdited (g->id) ? " (my edit)" : "")
                                                                     + " " + juce::String (bpm, 0) + " BPM", parts.isEmpty() ? 80 : 110) + ".mid");
        // (a DAW places the notes by beat, at the song's tempo; a sound the kit playing here has no pad file for goes on
        // the note of what it falls back to)
        const auto midi = gg::grooveToMidi (*g, bpm, g->swing, 2, const_cast<GrooveGrabberProcessor&> (proc).kitOnSauce());
        f.replaceWithData (midi.getData(), midi.getSize());
        return f;
    }

    void SaucePage::mouseMove (const juce::MouseEvent& e)
    {
        setMouseCursor (dragArea.contains (e.getPosition()) ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void SaucePage::mouseDrag (const juce::MouseEvent& e)
    {
        if (dragging || ! dragArea.contains (e.getMouseDownPosition()) || e.getDistanceFromDragStart() < 6) return;
        const auto f = writeMidi();
        if (! f.existsAsFile()) return;
        dragging = true;
        startDragOut (f);
        repaint (dragArea);
        juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this,
                                                                    [safe = juce::Component::SafePointer<SaucePage> (this)]
        {
            if (safe != nullptr) { safe->dragging = false; safe->endDragOut(); safe->repaint (safe->dragArea); }
        });
    }

    //==============================================================================
    void SaucePage::resized()
    {
        auto r = getLocalBounds().reduced (10, 8);
        leftArea = r.removeFromLeft (juce::jlimit (300, 360, r.getWidth() / 4));
        r.removeFromLeft (10);
        // a pattern with a lot of rows (a big kit's BLANK) gets more of the page; the write-up below scrolls
        manyRows = grid.numLanes() > 10;
        patternArea = r.removeFromTop (manyRows ? juce::jlimit (290, 560, r.getHeight() * 58 / 100) : juce::jlimit (290, 380, r.getHeight() * 45 / 100));
        r.removeFromTop (8);
        sauceArea = r;

        // left: the recipe
        auto l = leftArea.reduced (14, 12);
        l.removeFromTop (28);
        auto row = l.removeFromTop (32);
        eraBox.setBounds (row.removeFromRight (row.getWidth() * 40 / 100));
        row.removeFromRight (8);
        genreBox.setBounds (row);
        l.removeFromTop (8);
        styleBox.setBounds (l.removeFromTop (32));
        l.removeFromTop (10);
        followArea = l.removeFromTop (40);
        if (matchBuild.isVisible())
        {
            auto b = l.removeFromTop (32);
            matchBuild.setBounds (b.removeFromLeft (b.getWidth() / 2 - 4));
            b.removeFromLeft (8);
            useOnBuild.setBounds (b);
        }
        l.removeFromTop (16);
        factsArea = l.removeFromTop (24 + 4 * 26);
        l.removeFromTop (14);
        legendArea = l.removeFromTop (juce::jmin (l.getHeight(), 176));
        l.removeFromTop (12);
        buildItArea = l;

        // the pattern
        auto pa = patternArea.reduced (14, 10);
        patternHeader = pa.removeFromTop (34);
        auto h = patternHeader;
        h.removeFromLeft (130);
        play.setBounds (h.removeFromRight (40).reduced (0, 1));
        h.removeFromRight (8);
        dragArea = h.removeFromRight (176);
        h.removeFromRight (12);
        kitArea = h.removeFromRight (34 + 4 * 36 + (originalKit.isVisible() ? 84 : 0));
        {
            auto ka = kitArea.withTrimmedLeft (34);
            if (originalKit.isVisible()) originalKit.setBounds (ka.removeFromLeft (84).reduced (2, 3));
            for (auto* b : kitButtons) { b->setBounds (ka.removeFromLeft (36).reduced (2, 3)); }
        }
        h.removeFromRight (12);
        {
            // BLANK, the style's grooves and MY GROOVES share what's left (narrower together on a small window)
            // (BLANK keeps room for its word)
            std::vector<std::pair<juce::Component*, int>> chips;
            for (auto* c : grooveChips) chips.push_back ({ c, 150 });
            chips.push_back ({ &myChip, showingMine() ? 230 : 160 });
            int want = 0;
            for (auto& c : chips) want += c.second;
            const int room = juce::jmax (0, h.getWidth() - 4 * (int) chips.size());
            const double scale = want + 76 > room ? (double) juce::jmax (0, room - 64) / want : 1.0;
            blankChip.setBounds (h.removeFromLeft (scale < 1.0 ? 64 : 76).reduced (2, 3));
            h.removeFromLeft (4);
            for (auto& c : chips)
            {
                c.first->setBounds (h.removeFromLeft (juce::roundToInt (c.second * scale)).reduced (2, 3));
                h.removeFromLeft (4);
            }
        }
        // two rows under the grid: the feel (SWING, HALF TIME, DOUBLE TIME, HALF SPEED), then the edit row (what
        // it's saved as, + ADD DRUM, UNDO, RESET; the name box while naming)
        editBar = pa.removeFromBottom (30);
        pa.removeFromBottom (4);
        timeBar = pa.removeFromBottom (30);
        {
            auto tb = timeBar;
            swingArea = tb.removeFromLeft (210);
            swingSlider.setBounds (swingArea.withTrimmedLeft (52).withTrimmedRight (44).reduced (0, 4));
            tb.removeFromLeft (10);
            halfTime.setBounds (tb.removeFromLeft (92).reduced (0, 1));
            tb.removeFromLeft (6);
            doubleTime.setBounds (tb.removeFromLeft (108).reduced (0, 1));
            tb.removeFromLeft (6);
            halfSpeed.setBounds (tb.removeFromLeft (104).reduced (0, 1));
        }
        {
            auto eb = editBar;
            const bool mine = showingMine();
            reset.setBounds (eb.removeFromRight (mine ? 112 : 84).reduced (0, 1));
            eb.removeFromRight (6);
            undo.setBounds (eb.removeFromRight (70).reduced (0, 1));
            eb.removeFromRight (6);
            addDrum.setBounds (eb.removeFromRight (108).reduced (0, 1));
            eb.removeFromRight (6);
            if (mine)
            {
                renameMine.setBounds (eb.removeFromRight (86).reduced (0, 1));
                eb.removeFromRight (6);
            }
            saveMine.setBounds (eb.removeFromRight (mine ? 124 : 166).reduced (0, 1));
            if (mine && saveChanges.isVisible())
            {
                eb.removeFromRight (6);
                saveChanges.setBounds (eb.removeFromRight (74).reduced (0, 1));
            }

            // naming a groove: the name box in place of the hint and the buttons
            auto nb = editBar;
            nameCancel.setBounds (nb.removeFromRight (90).reduced (0, 1));
            nb.removeFromRight (6);
            if (! renaming)
            {
                nameReplace.setBounds (nb.removeFromRight (206).reduced (0, 1));
                nb.removeFromRight (6);
            }
            nameOk.setBounds (nb.removeFromRight (100).reduced (0, 1));
            nb.removeFromRight (10);
            nb.removeFromLeft (juce::jmin (200, nb.getWidth() / 3));
            nameEdit.setBounds (nb.reduced (0, 1));
        }
        pa.removeFromBottom (8);
        pa.removeFromTop (10);
        grid.setBounds (pa);

        // the write-up
        auto sa = sauceArea.reduced (16, 10);
        sauceTitle = sa.removeFromTop (46);
        {
            auto row = sauceTitle.withHeight (34);
            coachBtn.setBounds (row.removeFromRight (170).reduced (0, 2));
            row.removeFromRight (8);
            backToSauce.setBounds (row.removeFromRight (124).reduced (0, 2));
        }
        sa.removeFromTop (6);
        docView.setBounds (sa);
        coach.setBounds (sa);
        layoutDoc();
    }

    void SaucePage::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        const auto& style = gg::styleFor (genre, subStyle);

        // ---- left: the recipe ----
        drawPanel (g, leftArea.toFloat().reduced (2.0f), 14.0f);
        auto l = leftArea.reduced (14, 12);
        drawSectionTitle (g, l.removeFromTop (20), "The recipe", p.orange);
        {
            auto f = followArea;
            const bool following = isFollowingBuild();
            g.setColour (following ? p.green : p.amber);
            g.fillEllipse (f.removeFromLeft (16).withSizeKeepingCentre (8, 8).toFloat());
            f.removeFromLeft (4);
            g.setFont (uiFont (14.0f, false));
            g.setColour (p.dim);
            juce::String text;
            if (following) text = "Showing your song's genre, style and decade from BUILD.";
            else
            {
                const auto& o = proc.options;
                text = "Reading up on another style. BUILD is on " + gg::genreName (o.genre);
                if (o.subStyle > 0) text << ": " << o.style().name;
                if (o.era >= 0) text << ", " << gg::eraName (o.era);
                text << ".";
            }
            g.drawFittedText (text, f, juce::Justification::centredLeft, 2, 0.9f);
        }

        drawSectionTitle (g, factsArea.withHeight (20), "At a glance", p.blue);
        {
            auto fa = factsArea.withTrimmedTop (26);
            auto fact = [&] (const juce::String& label, const juce::String& value)
            {
                auto line = fa.removeFromTop (26);
                g.setFont (uiFont (14.5f));
                g.setColour (p.dim);
                g.drawText (label, line.removeFromLeft (96), juce::Justification::centredLeft);
                g.setColour (p.text);
                g.drawFittedText (value, line, juce::Justification::centredLeft, 1, 0.75f);
            };
            fact ("Tempo", juce::String (style.bpm, 0) + " BPM to start from");
            fact ("Low end", gg::sauceLowEnd (style));
            fact ("Percussion", gg::saucePercussion (style));
            fact ("Known for", gg::sauceEras (style));
        }

        if (legendArea.getHeight() > 60)
        {
            auto la = legendArea;
            drawSectionTitle (g, la.removeFromTop (20), "Reading the grid", p.purple);
            la.removeFromTop (6);
            const auto& daw = gg::dawGuide (gg::chosenDaw (proc.getSettings().get ("daw")));
            juce::AttributedString as;
            as.setLineSpacing (3.0f);
            as.append ("16 steps a bar. The beats are steps 1, 5, 9 and 13, counted 1 e & a. Brighter = harder hits, faded = soft "
                       "ghost notes, split steps = rolls.\n\nDrag the pattern into your DAW as MIDI. The notes match every Groove Grabber kit: ",
                       uiFont (14.0f, false), p.dim);
            as.append ("kick " + gg::dawNoteName (36, daw) + ", snare " + gg::dawNoteName (38, daw) + ", closed hat " + gg::dawNoteName (42, daw)
                       + ", 808 " + gg::dawNoteName (52, daw), uiFont (14.0f), p.text);
            as.append (daw.id != "other" ? " (as " + daw.name + " names them)." : ".", uiFont (14.0f, false), p.dim);
            as.draw (g, la.toFloat());
        }

        if (buildItArea.getHeight() > 120)
        {
            auto ba = buildItArea;
            drawSectionTitle (g, ba.removeFromTop (20), "Build it in your DAW", p.green);
            ba.removeFromTop (8);
            const auto& daw = gg::dawGuide (gg::chosenDaw (proc.getSettings().get ("daw")));
            const juce::StringArray steps {
                "Put a kit on a drum track: Groove Grabber itself, or your exported kit in " + daw.sampler + ".",
                dropHint(),
                "Set the tempo and swing from the table under THE SAUCE.",
                "Shape the velocities: a strong backbeat, softer hats and ghost notes.",
                "Copy it for the hook and make the changes from Fills and changes." };
            for (int i = 0; i < steps.size() && ba.getHeight() > 20; ++i)
            {
                juce::AttributedString as;
                as.setLineSpacing (2.0f);
                as.append (juce::String (i + 1) + ".  ", uiFont (14.0f), p.green);
                as.append (steps[i], uiFont (14.0f, false), p.dim);
                juce::TextLayout tl;
                tl.createLayout (as, (float) ba.getWidth());
                const int h = (int) std::ceil (tl.getHeight());
                tl.draw (g, ba.removeFromTop (h).toFloat());
                ba.removeFromTop (6);
            }
        }

        // ---- the pattern ----
        drawPanel (g, patternArea.toFloat().reduced (2.0f), 14.0f);
        {
            auto h = patternHeader;
            drawSectionTitle (g, h.removeFromLeft (130).withSizeKeepingCentre (130, 20), "The pattern", p.purple);
            if (grooveIds.isEmpty())
            {
                g.setColour (p.faint);
                g.setFont (uiFont (15.0f, false));
                g.drawText ("No pattern for this style yet", patternHeader.withTrimmedLeft (140), juce::Justification::centredLeft);
            }
            g.setColour (p.dim);
            g.setFont (headFont (10.0f).withExtraKerningFactor (0.12f));
            g.drawText ("KIT", kitArea.withWidth (32), juce::Justification::centredRight);
            // the drag handle
            auto d = dragArea.toFloat().reduced (0.0f, 1.0f);
            g.setColour (dragging ? p.orange.withAlpha (0.2f) : p.sunken);
            g.fillRoundedRectangle (d, 8.0f);
            g.setColour (p.orange.withAlpha (0.8f));
            g.drawRoundedRectangle (d, 8.0f, 1.2f);
            auto in = d.reduced (8.0f, 2.0f);
            drawIcon (g, Icon::drag, in.removeFromLeft (24.0f).withSizeKeepingCentre (20.0f, 20.0f), p.orange);
            in.removeFromLeft (6.0f);
            g.setColour (p.text);
            g.setFont (headFont (11.0f).withExtraKerningFactor (0.08f));
            g.drawText ("DRAG MIDI", in.removeFromTop (in.getHeight() * 0.55f), juce::Justification::bottomLeft);
            g.setColour (p.dim);
            g.setFont (uiFont (12.5f, false));
            const auto cg = currentGroove();
            g.drawText (juce::String (cg != nullptr ? juce::roundToInt (cg->playedBeats() / 4.0) * 2 : 4) + " bars, " + juce::String (previewTempo(), 0) + " BPM" + (cg != nullptr ? ", swing " + juce::String (gg::swingPercent (*cg)) + "%" : juce::String()),
                        in, juce::Justification::topLeft);
        }
        if (naming)
        {
            g.setColour (p.blue);
            g.setFont (headFont (11.0f).withExtraKerningFactor (0.1f));
            g.drawText (renaming ? "NEW NAME FOR THIS GROOVE" : "NAME YOUR GROOVE", editBar.withRight (nameEdit.getX() - 10), juce::Justification::centredLeft);
        }
        else
        {
            // SWING, at the left
            g.setColour (p.dim);
            g.setFont (headFont (10.0f).withExtraKerningFactor (0.12f));
            g.drawText ("SWING", swingArea.withWidth (50), juce::Justification::centredLeft);
            g.setColour (p.text);
            g.setFont (uiFont (14.5f));
            g.drawText (juce::String ((int) swingSlider.getValue()) + "%", swingArea.withTrimmedLeft (swingArea.getWidth() - 42), juce::Justification::centredRight);
            auto eb = editBar.withRight ((saveChanges.isVisible() ? saveChanges.getX() : saveMine.getX()) - 12);
            const auto id = currentId();
            if (showingMine() && eb.getWidth() >= 96)
            {
                // your groove: saved as it is, or with changes waiting for SAVE
                const bool changed = proc.isGrooveEdited (id);
                const auto colour = changed ? p.orange : p.blue;
                auto tag = eb.removeFromLeft (96).withSizeKeepingCentre (96, 22).toFloat();
                g.setColour (colour.withAlpha (0.18f));
                g.fillRoundedRectangle (tag, 6.0f);
                g.setColour (colour);
                g.drawRoundedRectangle (tag, 6.0f, 1.0f);
                g.setFont (headFont (10.5f).withExtraKerningFactor (0.1f));
                g.drawText (changed ? "CHANGED" : "MY GROOVE", tag, juce::Justification::centred);
                eb.removeFromLeft (10);
                if (eb.getWidth() > 150)
                {
                    g.setColour (p.dim);
                    g.setFont (uiFont (14.0f, false));
                    juce::String text = changed ? "Not saved yet. SAVE puts it into this groove, SAVE AS COPY makes a new one, REVERT drops it."
                                                : "Saved. Changes wait here until you press SAVE or SAVE AS COPY.";
                    if (playsOriginalKit())
                        if (const auto k = proc.getSauceKit())
                            text = (changed ? "Not saved yet (SAVE, SAVE AS COPY or REVERT). " : juce::String())
                                 + "Original kit: " + k->name + ". BUILD's kits are unchanged.";
                    g.drawFittedText (text, eb, juce::Justification::centredLeft, 2, 0.8f);
                }
            }
            else if (! showingMine() && proc.isGrooveEdited (id) && eb.getWidth() >= 70)
            {
                auto tag = eb.removeFromLeft (70).withSizeKeepingCentre (70, 22).toFloat();
                g.setColour (p.orange.withAlpha (0.18f));
                g.fillRoundedRectangle (tag, 6.0f);
                g.setColour (p.orange);
                g.drawRoundedRectangle (tag, 6.0f, 1.0f);
                g.setFont (headFont (10.5f).withExtraKerningFactor (0.1f));
                g.drawText ("EDITED", tag, juce::Justification::centred);
                eb.removeFromLeft (10);
                g.setColour (p.dim);
                g.setFont (uiFont (14.0f, false));
                if (eb.getWidth() > 40)
                    g.drawFittedText ("Your version is saved with this song. BUILD's preview and the export's Groove MIDI use it.",
                                      eb, juce::Justification::centredLeft, 1, 0.8f);
            }
            else if (! showingMine() && ! proc.isGrooveEdited (id) && ! id.isEmpty() && eb.getWidth() > 200)
            {
                juce::AttributedString as;
                as.setLineSpacing (1.0f);
                const auto key = uiFont (13.5f), plainText = uiFont (13.5f, false);
                as.append ("Click", key, p.text);
                as.append (" a step: add / take away (drag for several).   ", plainText, p.dim);
                as.append ("Right-click", key, p.text);
                as.append (": hard, medium, soft.   ", plainText, p.dim);
                as.append ("Ctrl-click", key, p.text);
                as.append (": 2 quick hits, again for 3 (a triplet roll).", plainText, p.dim);
                if (proc.kits.empty()) as.append ("   Generate kits on BUILD to hear it with your sounds.", plainText, p.faint);
                as.setJustification (juce::Justification::centredLeft);
                as.draw (g, eb.toFloat());
            }
        }

        // ---- the write-up ----
        drawPanel (g, sauceArea.toFloat().reduced (2.0f), 14.0f);
        {
            auto t = sauceTitle.withTrimmedRight (coaching ? 316 : 184);
            auto top = t.removeFromTop (26);
            if (coaching)
            {
                drawSectionTitle (g, top.removeFromLeft (164).withSizeKeepingCentre (164, 20), "Coach my beat", p.purple);
                g.setColour (p.text);
                g.setFont (headFont (17.0f).withExtraKerningFactor (0.04f));
                g.drawFittedText (coach.getReport().coachedAs.toUpperCase(), top, juce::Justification::centredLeft, 1, 0.6f);
                g.setColour (p.dim);
                g.setFont (uiFont (14.5f, false));
                g.drawFittedText ("Next to the style's own grooves and its SAUCE table. Point at a tip to see its steps on the grid.",
                                  t.withTrimmedLeft (164), juce::Justification::centredLeft, 1, 0.8f);
                return;
            }
            drawSectionTitle (g, top.removeFromLeft (110).withSizeKeepingCentre (110, 20), "The sauce", p.orange);
            g.setColour (p.text);
            g.setFont (headFont (17.0f).withExtraKerningFactor (0.04f));
            g.drawFittedText ((subStyle == 0 ? gg::genreName (genre) : style.name).toUpperCase(), top, juce::Justification::centredLeft, 1, 0.7f);
            g.setColour (p.dim);
            g.setFont (uiFont (14.5f, false));
            juce::String sub = gg::genreName (genre);
            if (subStyle > 0) sub << "  -  " << style.name;
            sub << "  -  " << (era >= 0 ? gg::eraName (era) : juce::String ("any decade (pick one for how drums sounded then)"));
            g.drawFittedText (sub, t.withTrimmedLeft (110), juce::Justification::centredLeft, 1, 0.8f);
        }
    }
}
