// Draws the whole window (dark and light, every page) to PNGs, so the look can be checked without a DAW.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "StandaloneBridge.h"
#include "core/Settings.h"
#include "core/MyGrooves.h"
#include "core/Coach.h"
#include "core/SampleRender.h"
#include "TestSounds.h"
#include <iostream>

namespace
{
    void save (juce::Component& c, const juce::File& f)
    {
        auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
        f.deleteFile();
        juce::FileOutputStream out (f);
        juce::PNGImageFormat png;
        png.writeImageToStream (img, out);
        std::cout << "  wrote " << f.getFullPathName() << std::endl;
    }

    void pump (int ms)
    {
        const auto end = juce::Time::getMillisecondCounter() + (juce::uint32) ms;
        while (juce::Time::getMillisecondCounter() < end)
            juce::MessageManager::getInstance()->runDispatchLoopUntil (20);
    }
}

int runScreenshots (const juce::File& outDir)
{
    std::cout << "\n== Screenshots" << std::endl;
    outDir.createDirectory();
    int failures = 0;

    GrooveGrabberProcessor proc;
    proc.prepareToPlay (44100.0, 512);
    // the library the engine tests built lives in the test home
    for (int i = 0; i < 400 && proc.library->isScanning(); ++i) pump (25);
    if (proc.library->getSounds()->empty())
    {
        std::cout << "  (no sounds in the test library - screenshots will be empty)" << std::endl;
        ++failures;
    }
    proc.applyDescription ("Dark 90s boom bap, punchy but warm, vinyl vibe, 88 BPM in A minor");
    proc.options.lowEnd = 1;
    proc.options.percCount = 2;
    proc.generate (false);
    proc.selectedSlot = gg::Slot::bass808;
    for (int i = 0; i < 3 && i < (int) proc.kits.size(); ++i) { auto k = proc.kits[(size_t) i]; k.favorite = i == 0; gg::kitstore::save (k); }
    if (! proc.kits.empty())
    {
        // a few more genres, so MY KITS shows its genre chips
        struct G { gg::Genre genre; const char* style; const char* name; };
        for (const auto& x : { G { gg::Genre::rock, "rock.hard", "Rock Hard Hitter" }, G { gg::Genre::country, "country.classic", "Honky Tonk Classic" },
                               G { gg::Genre::trap, "trap.atlanta", "ATL Trap House" }, G { gg::Genre::rock, "rock.hard", "80s Arena Hard Rock" } })
        {
            auto k = proc.kits.front();
            k.id = juce::Uuid().toString();
            k.genre = x.genre;
            k.styleId = x.style;
            k.name = x.name;
            k.favorite = false;
            gg::kitstore::save (k);
        }
    }
    pump (1500);

    for (bool light : { false, true })
    {
        proc.getSettings().setLightTheme (light);
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (proc.createEditor()));
        ed->setSize (1440, 900);
        ed->showTab (0);
        ed->refreshAll();
        pump (900);
        ed->refreshAll();
        pump (300);
        const juce::String suffix = light ? "-light" : "";
        save (*ed, outDir.getChildFile ("build" + suffix + ".png"));
        if (! light)
        {
            // the tabs, left to right: BUILD, SAUCE, MY KITS, LIBRARY (each still opens its own page)
            {
                auto& hb = ed->getHeader();
                const auto x = [&hb] (int page) { return hb.getTabButton (page).getX(); };
                const bool order = x (0) < x (3) && x (3) < x (4) && x (4) < x (2) && x (2) < x (1)
                                   && hb.getTabButton (3).getButtonText() == "SAUCE" && hb.getTabButton (4).getButtonText() == "FX"
                                   && hb.getTabButton (1).getButtonText() == "LIBRARY";
                std::cout << (order ? "  ok: " : "  FAIL: ") << "the tabs read BUILD, SAUCE, FX, MY KITS, LIBRARY" << std::endl;
                if (! order) ++failures;
                // the bigger logo and tab names still fit the bar, from the smallest window up
                bool fits = true;
                for (const int w : { 1440, 1180, 1399, 2000, 3840 })
                {
                    ed->setSize (w, 900);
                    const auto logo = hb.getLogoArea();
                    fits = fits && logo.getHeight() >= 76 && logo.getBottom() <= hb.getHeight() - 2 && logo.getRight() < hb.getTabButton (0).getX()
                                && hb.getTabButton (1).getRight() + 8 <= hb.getControlsLeft();
                }
                ed->setSize (1440, 900);
                pump (100);
                std::cout << (fits ? "  ok: " : "  FAIL: ") << "the logo and tabs fit the header at every window width" << std::endl;
                if (! fits) ++failures;
                // maximised on a big screen (3840 x 2160 at 100%)
                ed->setSize (3840, 2120);
                pump (300);
                save (*ed, outDir.getChildFile ("build-huge.png"));
                const bool huge = ed->getWidth() == 3840 && ed->getHeight() == 2120;
                ed->setSize (1440, 900);
                pump (200);
                std::cout << (huge ? "  ok: " : "  FAIL: ") << "the window can fill a 4K screen" << std::endl;
                if (! huge) ++failures;
                // maximised on the owner's screen (1920 x 1080): everything is drawn bigger, the words too
                ed->setSize (1920, 1010);
                pump (300);
                save (*ed, outDir.getChildFile ("build-full.png"));
                const float fullZoom = ed->getZoom();
                const auto laidOut = ed->getContent().getLocalBounds();
                ed->setSize (1440, 900);
                pump (200);
                const bool zoomed = fullZoom > 1.2f && laidOut.getWidth() >= ggui::zoomBaseWidth && laidOut.getHeight() >= ggui::zoomBaseHeight
                                    && laidOut.getHeight() <= ggui::zoomBaseHeight + 1 && std::abs (ed->getZoom() - 1.0f) < 0.001f
                                    && ed->getContent().getWidth() == 1440;
                std::cout << (zoomed ? "  ok: " : "  FAIL: ") << "a maximised window (1920 x 1010) draws everything bigger (zoom "
                          << juce::String (fullZoom, 2) << ", laid out at " << laidOut.getWidth() << " x " << laidOut.getHeight()
                          << "); the opening size isn't zoomed" << std::endl;
                if (! zoomed) ++failures;
            }
            // the app's window: minimise, maximise, close, in that order on the right
            {
                juce::DocumentWindow w ("Groove Grabber", juce::Colours::black, juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, false);
                w.setSize (1440, 960);
                gg::standalone::addMaximiseButton (w);
                gg::standalone::addMaximiseButton (w);      // (twice is harmless)
                auto* mn = w.getMinimiseButton();
                auto* mx = w.getMaximiseButton();
                auto* cl = w.getCloseButton();
                const bool buttons = mn != nullptr && mx != nullptr && cl != nullptr && mn->getX() < mx->getX() && mx->getX() < cl->getX();
                // on screen, the system's window is told it can be maximised too (Windows and Mac: Linux needs
                // nothing more, and the test's X server has no window manager to take the hint)
                bool system = true;
               #if JUCE_WINDOWS || JUCE_MAC
                {
                    juce::DocumentWindow onScreen ("Groove Grabber", juce::Colours::black, juce::DocumentWindow::minimiseButton | juce::DocumentWindow::closeButton, true);
                    onScreen.setSize (900, 600);
                    onScreen.setVisible (true);
                    pump (100);
                    gg::standalone::addMaximiseButton (onScreen);
                    pump (100);
                    system = onScreen.getPeer() != nullptr && onScreen.isVisible() && onScreen.getMaximiseButton() != nullptr
                             && (onScreen.getPeer()->getStyleFlags() & juce::ComponentPeer::windowHasMaximiseButton) != 0;
                    onScreen.setVisible (false);
                }
               #endif
                std::cout << (buttons && system ? "  ok: " : "  FAIL: ") << "the app's window has minimise, maximise and close" << std::endl;
                if (! (buttons && system)) ++failures;
            }
            // KIT SIZE 23 and 32: the pads in rows of 8, each second sound beside its first
            {
                const auto keptKits = proc.kits;
                const auto keptOptions = proc.options;
                const auto countTiles = [] (juce::Component& root)
                {
                    int n = 0;
                    std::function<void (juce::Component&)> walk = [&] (juce::Component& c)
                    {
                        if (auto* t = dynamic_cast<ggui::PadTile*> (&c); t != nullptr && t->isVisible() && t->getWidth() > 20
                                                                          && ! gg::isBankSlot (t->getSlot())) ++n;     // (the kit's own: not its Song FX row)
                        for (auto* child : c.getChildren()) walk (*child);
                    };
                    walk (root);
                    return n;
                };
                bool sized = true;
                for (int size : { 23, 32 })
                {
                    proc.options.kitSize = size;
                    proc.generate (false);
                    ed->refreshAll();
                    pump (400);
                    save (*ed, outDir.getChildFile ("build-" + juce::String (size) + ".png"));
                    sized = sized && proc.getActiveKit() != nullptr && proc.getActiveKit()->size == size && countTiles (ed->getBuild()) == size;
                    if (size == 32)
                    {
                        // SAUCE's BLANK: a row for every sound of the 32-sound kit, scrolling under the timeline
                        int sounds = 0;
                        for (auto sl : proc.getActiveKit()->shownSlots()) if (! (*proc.getActiveKit())[sl].isEmpty()) ++sounds;
                        ed->showTab (3);
                        auto& sp = ed->getSauce();
                        sp.openGroove ("blank");
                        pump (300);
                        const bool rows = sp.getGrid().numLanes() == sounds && sounds > 17 && sp.getGrid().rowsScroll();
                        sp.getGrid().scrollRows (120.0f);
                        pump (100);
                        save (*ed, outDir.getChildFile ("sauce-blank-32.png"));
                        std::cout << (rows ? "  ok: " : "  FAIL: ") << "a 32-sound kit's BLANK: all " << sounds << " sounds as rows, scrolling" << std::endl;
                        if (! rows) ++failures;
                        sp.getGrid().scrollRows (-1000.0f);
                        ed->showTab (0);
                        pump (100);
                    }
                }
                proc.kits = keptKits;
                proc.options = keptOptions;
                proc.kitChanged (proc.activeKit);
                ed->refreshAll();
                pump (300);
                sized = sized && countTiles (ed->getBuild()) == 17;
                std::cout << (sized ? "  ok: " : "  FAIL: ") << "KIT SIZE 23 and 32 show 23 and 32 pads (and 17 again after)" << std::endl;
                if (! sized) ++failures;
            }
            // BUILD's swing: the same 50% to 66% (a full triplet) as SAUCE's
            auto& sw = ed->getBuild().getTransport().getSwingSlider();
            const double before = sw.getValue();
            sw.setValue (66.0, juce::sendNotificationSync);
            const bool top = sw.getMinimum() == 50.0 && sw.getMaximum() == 66.0 && proc.player.getSwing() == gg::maxSwing;
            sw.setValue (60.0, juce::sendNotificationSync);
            const bool sixty = std::abs (proc.player.getSwing() - 0.3f) < 1.0e-6f;
            sw.setValue (before, juce::sendNotificationSync);
            std::cout << (top && sixty ? "  ok: " : "  FAIL: ") << "BUILD's swing runs 50% to 66% (a full triplet), like SAUCE's" << std::endl;
            if (! (top && sixty)) ++failures;
        }
        if (! light)
        {
            // a song Song Savant just sent: BUILD offers it under the description
            auto f = gg::paths::songSavantSongs().getChildFile ("Back Roads.sssong");
            f.getParentDirectory().createDirectory();
            f.replaceWithText (R"({"app": "Song Savant", "name": "Back Roads", "genre": "country", "style": "country.modern", "key": 21, "bpm": 92, "sent": ")"
                               + juce::Time::getCurrentTime().toISO8601 (true) + "\"}");
            pump (2300);
            save (*ed, outDir.getChildFile ("build-songsavant.png"));
            f.deleteFile();
            pump (2300);
        }
        ed->showTab (1);
        pump (300);
        save (*ed, outDir.getChildFile ("library" + suffix + ".png"));
        ed->showTab (2);
        pump (200);
        save (*ed, outDir.getChildFile ("kits" + suffix + ".png"));
        ed->showTab (3);
        pump (300);
        save (*ed, outDir.getChildFile ("sauce" + suffix + ".png"));
        if (! ed->getSauce().isFollowingBuild()) { std::cout << "  FAIL: SAUCE didn't open on BUILD's style" << std::endl; ++failures; }
        if (! light)
        {
            // tap a drum's name: you hear it (with the kit picked on BUILD, or with the KIT buttons here)
            auto& sauce = ed->getSauce();
            {
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer none;
                buf.clear();
                proc.processBlock (buf, none);
                const auto before = proc.player.getPadFlash (0);
                sauce.getGrid().auditionLane (0);                    // the kick
                buf.clear();
                proc.processBlock (buf, none);
                const bool heard = proc.player.getPadFlash (0) != before && buf.getMagnitude (0, buf.getNumSamples()) > 0.0001f;
                std::cout << (heard ? "  ok: " : "  FAIL: ") << "tapping a drum's name on SAUCE plays it" << std::endl;
                if (! heard) ++failures;
            }
            {
                // 1.0.46: drag a drum's name for just its MIDI; Shift-click names to light several, drag one for all of theirs
                auto expectLit = [&failures] (bool ok, const juce::String& what)
                {
                    std::cout << (ok ? "  ok: " : "  FAIL: ") << what << std::endl;
                    if (! ok) ++failures;
                };
                auto& grid = sauce.getGrid();
                // (on a pattern with a kick, a snare and closed hats; the one shown goes back after)
                const auto shownBefore = sauce.getGrooveId();
                for (auto& gv : gg::allGrooves())
                {
                    auto has = [&gv] (gg::Slot s) { return std::any_of (gv.hits.begin(), gv.hits.end(), [s] (const gg::GrooveHit& h) { return h.slot == s; }); };
                    if (has (gg::Slot::kick) && has (gg::Slot::snare) && has (gg::Slot::closedHat)) { sauce.openGroove (gv.id); break; }
                }
                pump (200);
                int kickLane = -1, snareLane = -1, hatLane = -1;
                for (int i = 0; i < grid.numLanes(); ++i)
                {
                    const auto s = grid.lanesToDrag (i).front();
                    if (s == gg::Slot::kick) kickLane = i;
                    if (s == gg::Slot::snare) snareLane = i;
                    if (s == gg::Slot::closedHat) hatLane = i;
                }
                expectLit (kickLane >= 0 && snareLane >= 0 && hatLane >= 0, "SAUCE's rows have the kick, snare and closed hat");
                if (kickLane >= 0 && snareLane >= 0 && hatLane >= 0)
                {
                    grid.togglePick (hatLane);
                    grid.togglePick (snareLane);
                    const auto lit = grid.lanesToDrag (snareLane);
                    expectLit (lit.size() == 2 && lit[0] == (snareLane < hatLane ? gg::Slot::snare : gg::Slot::closedHat),
                               "dragging a lit name drags every lit drum, in row order");
                    expectLit (grid.lanesToDrag (kickLane) == std::vector<gg::Slot> { gg::Slot::kick }, "dragging a name that isn't lit drags just it");
                    pump (100);
                    save (*ed, outDir.getChildFile ("sauce-lit.png"));

                    auto readBack = [] (const juce::File& f)
                    {
                        juce::MemoryBlock mb;
                        f.loadFileAsData (mb);
                        return gg::grooveFromMidi (mb, f.getFileName()).groove;
                    };
                    const auto kickFile = sauce.writeMidi ({ gg::Slot::kick });
                    const auto kickOnly = readBack (kickFile);
                    const bool allKicks = ! kickOnly.hits.empty()
                        && std::all_of (kickOnly.hits.begin(), kickOnly.hits.end(), [] (const gg::GrooveHit& h) { return h.slot == gg::Slot::kick; });
                    expectLit (allKicks && kickFile.getFileName().contains ("Kick"), "the kick's MIDI has only kicks: " + kickFile.getFileName());
                    const auto litFile = sauce.writeMidi (lit);
                    const auto litOnly = readBack (litFile);
                    const bool onlyLit = ! litOnly.hits.empty()
                        && std::all_of (litOnly.hits.begin(), litOnly.hits.end(), [] (const gg::GrooveHit& h) { return h.slot == gg::Slot::snare || h.slot == gg::Slot::closedHat; })
                        && std::any_of (litOnly.hits.begin(), litOnly.hits.end(), [] (const gg::GrooveHit& h) { return h.slot == gg::Slot::snare; });
                    expectLit (onlyLit && litFile.getFileName().contains (" + "), "the lit drums' MIDI has just them: " + litFile.getFileName());
                    const auto whole = readBack (sauce.writeMidi());
                    expectLit (whole.hits.size() > kickOnly.hits.size() + litOnly.hits.size() - 1, "DRAG MIDI still drags the whole pattern");
                    // 1.0.47: let go over Groove Grabber itself (the owner's slip): nothing happens, the pattern stays
                    {
                        const auto shown = sauce.getGrooveId();
                        const auto mineBefore = gg::mygrooves::list().size();
                        sauce.startDragOut (kickFile);
                        const bool refused = ! sauce.isInterestedInFileDrag ({ kickFile.getFullPathName() });
                        sauce.filesDropped ({ kickFile.getFullPathName() }, 10, 10);
                        sauce.endDragOut();
                        sauce.filesDropped ({ kickFile.getFullPathName() }, 10, 10);     // (and just after the drag ends)
                        expectLit (refused && sauce.getGrooveId() == shown && gg::mygrooves::list().size() == mineBefore,
                                   "a drum's MIDI let go over Groove Grabber isn't taken in as a new pattern (the pattern shown stays)");
                        expectLit (sauce.isInterestedInFileDrag ({ litFile.getFullPathName() }), "another MIDI file still drops on SAUCE");
                    }
                    grid.togglePick (snareLane);
                    expectLit (grid.getPicked() == std::vector<gg::Slot> { gg::Slot::closedHat }, "Shift-click a lit name again: it goes off");
                    grid.clearPicks();
                }
                sauce.openGroove (shownBefore);
                pump (200);
            }
            // edit the pattern on the grid: BUILD's preview groove changes with it
            const auto id = sauce.getGrooveId();
            const auto before = proc.getGroove (id)->hits.size();
            sauce.getGrid().clickStep (0, 2, {});                                          // a kick on the & of 1
            sauce.getGrid().clickStep (0, 2, juce::ModifierKeys (juce::ModifierKeys::rightButtonModifier));   // ...medium
            sauce.getGrid().clickStep (2, 15, juce::ModifierKeys (juce::ModifierKeys::ctrlModifier));        // a roll at the end of bar 1
            pump (200);
            save (*ed, outDir.getChildFile ("sauce-edited.png"));
            const bool edited = proc.isGrooveEdited (id) && proc.getGroove (id)->hits.size() == before + 3
                                && (id != proc.grooveId || proc.player.getGroove() == proc.getGroove (id).get());
            std::cout << (edited ? "  ok: " : "  FAIL: ") << "pattern edited on SAUCE (" << id << "), and the preview plays the edit" << std::endl;
            if (! edited) ++failures;

            // SAVE AS MY GROOVE: the name box, then the groove itself. The pattern it started from goes back to
            // its original; BUILD keeps playing whatever it played.
            const auto editedHits = proc.getGroove (id)->hits;
            const auto buildGroove = proc.grooveId;
            sauce.startNaming();
            pump (150);
            save (*ed, outDir.getChildFile ("sauce-naming.png"));
            sauce.finishNaming (true, "Late Kick Bounce");
            pump (200);
            const auto mine = sauce.getGrooveId();
            save (*ed, outDir.getChildFile ("sauce-mine.png"));
            const auto mg = gg::mygrooves::find (mine);
            const bool saved = gg::mygrooves::isMine (mine) && mg != nullptr && mg->name == "Late Kick Bounce" && gg::sameHits (mg->hits, editedHits)
                               && ! proc.isGrooveEdited (id) && gg::sameHits (proc.getGroove (id)->hits, gg::grooveFor (id).hits)
                               && proc.grooveId == buildGroove;
            std::cout << (saved ? "  ok: " : "  FAIL: ") << "saved under its new name; the original is back to the original, BUILD unchanged" << std::endl;
            if (! saved) ++failures;
            // changing your groove: nothing is saved into it until SAVE
            sauce.getGrid().clickStep (0, 5, {});
            const bool waits = proc.isGrooveEdited (mine) && gg::mygrooves::find (mine)->hits.size() == mg->hits.size()
                               && proc.getGroove (mine)->hits.size() == mg->hits.size() + 1;
            save (*ed, outDir.getChildFile ("sauce-mine-changed.png"));
            // SAVE AS COPY: the copy gets the changes, your groove stays exactly as it was saved
            sauce.startNaming();
            sauce.finishNaming (true, "Late Kick Copy");
            pump (100);
            const auto copy = sauce.getGrooveId();
            const bool copied = gg::mygrooves::isMine (copy) && copy != mine && gg::mygrooves::find (copy)->hits.size() == mg->hits.size() + 1
                                && ! proc.isGrooveEdited (mine) && gg::sameHits (gg::mygrooves::find (mine)->hits, mg->hits);
            // SAVE: the changes go into it, and the version before is kept in Backups
            const auto backupsBefore = gg::mygrooves::backups().size();
            sauce.pickMine (mine);
            sauce.getGrid().clickStep (0, 6, {});
            sauce.setSwingPercent (56);
            const bool savedChanges = proc.saveGrooveChanges (mine) && ! proc.isGrooveEdited (mine)
                                      && gg::mygrooves::find (mine)->hits.size() == mg->hits.size() + 1
                                      && gg::swingPercent (*gg::mygrooves::find (mine)) == 56
                                      && gg::mygrooves::backups().size() == backupsBefore + 1;
            proc.deleteMyGroove (copy);
            const bool savesAsYouGo = waits && copied && savedChanges;
            std::cout << (waits ? "  ok: " : "  FAIL: ") << "changing your groove waits for SAVE" << std::endl;
            std::cout << (copied ? "  ok: " : "  FAIL: ") << "SAVE AS COPY: a new groove with the changes, yours stays as saved" << std::endl;
            std::cout << (savedChanges ? "  ok: " : "  FAIL: ") << "SAVE: the changes go into your groove, the version before into Backups" << std::endl;
            // BUILD can play it; deleting it sends BUILD back to the style's groove
            proc.setGrooveId (mine);
            const bool plays = proc.grooveId == mine && proc.player.getGroove() == gg::mygrooves::find (mine).get();
            proc.deleteMyGroove (mine);
            pump (100);
            const bool fellBack = proc.grooveId == proc.firstGroove() && proc.player.getGroove() != nullptr
                                  && ! gg::mygrooves::isMine (proc.player.getGroove()->id) && ! gg::mygrooves::isMine (sauce.getGrooveId());
            proc.setGrooveId ("my.gone-for-good");
            const bool missing = proc.grooveId == proc.firstGroove();
            proc.setGrooveId (buildGroove);
            // deleting kept a copy in Backups; restoring it brings it back as a groove of its own
            const auto backs = gg::mygrooves::backups();
            const auto restored = backs.empty() ? juce::String() : proc.restoreMyGroove (backs.front().file);
            const bool restoredOk = gg::mygrooves::isMine (restored) && restored != mine && gg::mygrooves::find (restored) != nullptr
                                    && backs.front().why == "deleted";
            if (restoredOk) proc.deleteMyGroove (restored);
            std::cout << (restoredOk ? "  ok: " : "  FAIL: ") << "a deleted groove is kept in Backups and comes back with RESTORE" << std::endl;

            // a groove keeps the kit it was saved with. Loaded "with its original kit" that kit plays on SAUCE only:
            // BUILD's four kits and the one picked there stay exactly as they were, and BUILD plays BUILD's kit.
            if (proc.kits.size() >= 2)
            {
                auto buildKits = [&proc]
                {
                    juce::String s;
                    for (const auto& k : proc.kits) s << juce::JSON::toString (k.toVar(), true);
                    return s + juce::String (proc.activeKit);
                };
                const int activeAtStart = proc.activeKit;
                proc.setActiveKit (0);
                pump (300);
                const auto kit1 = proc.kits.front();
                sauce.openGroove ("boombap1");
                sauce.getGrid().clickStep (0, 3, {});
                sauce.startNaming();
                sauce.finishNaming (true, "Kit Keeper");
                pump (100);
                const auto keeper = sauce.getGrooveId();
                const auto* e = gg::mygrooves::entry (keeper);
                const bool keptKit = e != nullptr && e->kit != nullptr && e->kit->name == kit1.name
                                     && (*e->kit)[gg::Slot::kick].path == kit1[gg::Slot::kick].path;
                // BUILD moves on: kit 2 picked, and kit 1's kick swapped for another sound
                proc.setActiveKit (1);
                const auto otherKick = proc.kits[1][gg::Slot::kick].path;
                proc.setSlotSound (0, gg::Slot::kick, otherKick);
                pump (400);
                const auto before = buildKits();
                sauce.pickMine (keeper, true);
                for (int i = 0; i < 100 && (proc.getSaucePlayable() == nullptr || proc.player.getKit() != proc.getSaucePlayable()); ++i) pump (20);
                save (*ed, outDir.getChildFile ("sauce-original-kit.png"));
                e = gg::mygrooves::entry (keeper);
                const bool original = sauce.playsOriginalKit() && proc.getSauceKit() != nullptr
                                      && (*proc.getSauceKit())[gg::Slot::kick].path == kit1[gg::Slot::kick].path
                                      && proc.player.getKit() == proc.getSaucePlayable() && proc.getSaucePlayable() != nullptr
                                      && buildKits() == before && proc.activeKit == 1 && proc.kits[0][gg::Slot::kick].path == otherKick;
                // BUILD plays BUILD's kit; back on SAUCE the original plays again
                ed->showTab (0);
                pump (100);
                const bool buildPlaysBuild = proc.player.getKit() == proc.getPlayable (1);
                ed->showTab (3);
                pump (100);
                const bool backToOriginal = proc.player.getKit() == proc.getSaucePlayable() && sauce.getGrooveId() == keeper;
                // onto BUILD's current kit, then ORIGINAL again on the kit row
                sauce.pickMine (keeper, false);
                pump (100);
                const bool ontoBuild = ! sauce.playsOriginalKit() && proc.getSauceKit() == nullptr && proc.player.getKit() == proc.getPlayable (1)
                                       && sauce.hasOriginalKit();
                sauce.useOriginalKit (true);
                pump (300);
                const bool rowOriginal = sauce.playsOriginalKit() && proc.player.getKit() == proc.getSaucePlayable();
                // SAVE AS COPY while the original plays: the copy keeps that kit, and it keeps playing
                sauce.getGrid().clickStep (0, 7, {});
                sauce.startNaming();
                sauce.finishNaming (true, "Kit Keeper Copy");
                pump (200);
                const auto keeperCopy = sauce.getGrooveId();
                const auto* ce = gg::mygrooves::entry (keeperCopy);
                const bool copyKit = keeperCopy != keeper && ce != nullptr && ce->kit != nullptr
                                     && (*ce->kit)[gg::Slot::kick].path == kit1[gg::Slot::kick].path && sauce.playsOriginalKit();
                // another pattern: BUILD's kit again
                sauce.openGroove ("boombap1");
                pump (100);
                const bool otherPattern = proc.getSauceKit() == nullptr && proc.player.getKit() == proc.getPlayable (1);
                // the kit is in the file: read from disk again, and in the copy kept in Backups
                gg::mygrooves::reloadForTests();
                e = gg::mygrooves::entry (keeper);
                const bool onDisk = e != nullptr && e->kit != nullptr && (*e->kit)[gg::Slot::kick].path == kit1[gg::Slot::kick].path;
                proc.deleteMyGroove (keeper);
                proc.deleteMyGroove (keeperCopy);
                const auto backs2 = gg::mygrooves::backups();
                const auto back = backs2.empty() ? juce::String() : proc.restoreMyGroove (backs2.front().file);
                const auto* be = gg::mygrooves::entry (back);
                const bool inBackup = be != nullptr && be->kit != nullptr;
                if (be != nullptr) proc.deleteMyGroove (back);
                // a groove saved before 1.0.29 has no kit: it plays on BUILD's kit, and SAVE keeps the one you hear
                const auto oldId = gg::mygrooves::save (gg::grooveFor ("boombap2"), "Old Timer", gg::Genre::boomBap, "hiphop.east");
                sauce.pickMine (oldId, true);
                pump (100);
                const bool oldNoKit = ! sauce.hasOriginalKit() && proc.getSauceKit() == nullptr && sauce.getGrooveId() == oldId;
                sauce.getGrid().clickStep (0, 9, {});
                proc.saveGrooveChanges (oldId);
                const auto* oe = gg::mygrooves::entry (oldId);
                const bool oldGetsKit = oe != nullptr && oe->kit != nullptr && oe->kit->name == proc.kits[1].name;
                proc.deleteMyGroove (oldId);
                proc.setSlotSound (0, gg::Slot::kick, kit1[gg::Slot::kick].path);
                proc.setActiveKit (activeAtStart);
                pump (300);
                const bool all = keptKit && original && buildPlaysBuild && backToOriginal && ontoBuild && rowOriginal && copyKit
                                 && otherPattern && onDisk && inBackup && oldNoKit && oldGetsKit;
                std::cout << (all ? "  ok: " : "  FAIL: ") << "a groove keeps its kit: ORIGINAL plays it on SAUCE only, BUILD's kits untouched ("
                          << keptKit << original << buildPlaysBuild << backToOriginal << ontoBuild << rowOriginal << copyKit
                          << otherPattern << onDisk << inBackup << oldNoKit << oldGetsKit << ")" << std::endl;
                if (! all) ++failures;
            }
            // BLANK: an empty pattern with a row for every sound in the kit you picked; SWING works on it
            sauce.openGroove ("blank");
            int sounds = 0;
            if (auto* k = proc.getActiveKit()) for (auto& sl : k->slots) if (! sl.isEmpty()) ++sounds;
            const bool blankRows = sauce.getGrooveId() == "blank" && sauce.getGrid().numLanes() == sounds && sounds > 0
                                   && proc.getGroove ("blank")->hits.empty();
            sauce.getGrid().clickStep (0, 0, {});
            sauce.getGrid().clickStep (0, 8, {});
            sauce.setSwingPercent (60);
            pump (150);
            save (*ed, outDir.getChildFile ("sauce-blank.png"));
            const bool blankEdits = proc.isGrooveEdited ("blank") && proc.getGroove ("blank")->hits.size() == 2
                                    && gg::swingPercent (*proc.getGroove ("blank")) == 60;
            std::cout << (blankRows && blankEdits ? "  ok: " : "  FAIL: ") << "BLANK: the kit's " << sounds
                      << " sounds as rows, hits and SWING kept with the song" << std::endl;
            if (! (blankRows && blankEdits)) ++failures;
            // what plays it swings with it: a new SWING, and RESET of one, are heard right away
            proc.setGrooveId ("blank");
            const bool swingHeard = std::abs (proc.player.getSwing() - 0.3f) < 1.0e-4f;
            proc.resetGroove ("blank");
            const bool resetHeard = std::abs (proc.player.getSwing()) < 1.0e-4f && proc.getGroove ("blank")->hits.empty();
            proc.setGrooveId (buildGroove);
            std::cout << (swingHeard && resetHeard ? "  ok: " : "  FAIL: ") << "SWING and RESET are heard on the groove playing" << std::endl;
            if (! (swingHeard && resetHeard)) ++failures;
            // COACH MY BEAT: for patterns you changed, BLANK and MY GROOVES
            {
                namespace co = gg::coach;
                const auto fixIds = [] (const co::Report& r) { juce::StringArray ids; for (auto& t : r.fixes) ids.add (t.id); return ids; };
                sauce.openGroove ("boombap1");
                pump (100);
                const bool offUnchanged = ! sauce.canCoach();
                // the snare taken off beat 2 and played straight
                auto hits = proc.getGroove ("boombap1")->hits;
                hits.erase (std::remove_if (hits.begin(), hits.end(), [] (const gg::GrooveHit& h) { return h.slot == gg::Slot::snare && std::abs (h.beat - 1.0) < 1.0e-6; }), hits.end());
                proc.editGroove ("boombap1", hits, 0.0f);
                sauce.openGroove ("boombap1");
                pump (100);
                sauce.coachMyBeat();
                pump (250);
                const auto first = sauce.getCoach().getReport();
                const bool coached = offUnchanged && sauce.canCoach() && sauce.isCoaching() && first.ratings.size() == 4
                                     && fixIds (first).contains ("backbeat") && fixIds (first).contains ("swing.more");
                save (*ed, outDir.getChildFile ("sauce-coach.png"));
                if (! first.fixes.empty() && sauce.getCoach().onHover)
                {
                    sauce.getCoach().onHover (&first.fixes.front());      // pointing at a tip: its steps on the grid
                    pump (100);
                    save (*ed, outDir.getChildFile ("sauce-coach-hover.png"));
                    sauce.getCoach().onHover (nullptr);
                }
                // TRY IT: the change is made (an edit, so UNDO takes it back) and the coaching is fresh
                const auto tried = first.fixes.empty() ? juce::String() : first.fixes.front().id;
                sauce.getCoach().tryTip (0);
                pump (250);
                const bool fixedIt = tried.isNotEmpty() && ! fixIds (sauce.getCoach().getReport()).contains (tried) && ! sauce.getCoach().isStale();
                // ON PURPOSE: that tip stays away
                const auto second = sauce.getCoach().getReport();
                bool purposed = true;
                if (! second.fixes.empty())
                {
                    const auto id = second.fixes.front().id;
                    sauce.getCoach().markOnPurpose (0);
                    pump (200);
                    purposed = ! fixIds (sauce.getCoach().getReport()).contains (id) && sauce.getCoach().getReport().onPurpose == 1;
                }
                save (*ed, outDir.getChildFile ("sauce-coach-after.png"));
                // a change to the beat dates the report; another groove closes it
                sauce.getGrid().clickStep (0, 3, {});
                pump (100);
                const bool stale = sauce.isCoaching() && sauce.getCoach().isStale();
                sauce.openGroove ("boombap2");
                pump (100);
                const bool closed = ! sauce.isCoaching();
                proc.resetGroove ("boombap1");
                // BLANK: the style's skeleton to build on
                sauce.openGroove ("blank");
                pump (100);
                sauce.coachMyBeat();
                pump (200);
                const bool skeleton = sauce.canCoach() && fixIds (sauce.getCoach().getReport()).contains ("skeleton");
                sauce.getCoach().tryTip (0);
                pump (250);
                const bool built = proc.getGroove ("blank")->hits.size() > 4 && ! fixIds (sauce.getCoach().getReport()).contains ("skeleton");
                proc.resetGroove ("blank");
                sauce.openGroove ("boombap1");
                pump (100);
                const bool ok = coached && fixedIt && purposed && stale && closed && skeleton && built;
                std::cout << (ok ? "  ok: " : "  FAIL: ") << "COACH MY BEAT: tips for the beat, TRY IT, ON PURPOSE, a fresh report when it changes, BLANK's skeleton"
                          << " (" << (int) coached << fixedIt << purposed << stale << closed << skeleton << built << ")" << std::endl;
                if (! ok) ++failures;
            }
            // the timeline: click the count and the playhead goes there and plays from there
            {
                auto& sg = sauce.getGrid();
                sauce.openGroove ("boombap1");
                sg.clickTimeline (20);                                      // bar 2, beat 2
                const bool started = sauce.isPlaying() && proc.player.isGroovePlaying() && std::abs (proc.player.getGrooveBeat() - 5.0) < 1.0e-9;
                pump (150);
                save (*ed, outDir.getChildFile ("sauce-playhead.png"));
                sg.clickTimeline (8);                                       // while it plays: on from beat 3
                const bool moved = sauce.isPlaying() && std::abs (proc.player.getGrooveBeat() - 2.0) < 1.0e-9 && sg.getCue() == 2.0;
                sauce.togglePlay();                                         // stop: the playhead rests where you clicked
                const bool rests = ! sauce.isPlaying() && ! proc.player.isGroovePlaying() && sg.getCue() == 2.0;
                sauce.togglePlay();                                         // Play (or Space) starts there
                const bool fromCue = sauce.isPlaying() && std::abs (proc.player.getGrooveBeat() - 2.0) < 1.0e-9;
                sauce.togglePlay();
                sg.clickTimeline (99);                                      // (off the end: nothing)
                const bool offEnd = ! sauce.isPlaying() && sg.getCue() == 2.0;
                sg.clickTimeline (0);                                       // back to the top
                sauce.togglePlay();
                const bool ok = started && moved && rests && fromCue && offEnd && sg.getCue() == 0.0 && ! sauce.isPlaying();
                std::cout << (ok ? "  ok: " : "  FAIL: ") << "the timeline: the playhead goes where you click and plays from there" << std::endl;
                if (! ok) ++failures;
            }
            // EDIT IN SAUCE from BUILD: whatever BUILD plays, even a groove from another style
            sauce.openGroove ("disco1");
            const bool opened = sauce.getGrooveId() == "disco1";
            std::cout << (opened ? "  ok: " : "  FAIL: ") << "EDIT IN SAUCE opens BUILD's groove, even from another style" << std::endl;
            // a drum pattern dragged from Song Savant (on Groove Grabber's pads) and dropped on SAUCE: one of MY GROOVES
            {
                juce::MidiMessageSequence seq;
                seq.addEvent (juce::MidiMessage::textMetaEvent (1, "drums: Groove Grabber's pads"), 0);
                auto hit = [&seq] (double beat, int note, int vel)
                {
                    seq.addEvent (juce::MidiMessage::noteOn (1, note, (juce::uint8) vel), beat * 480.0);
                    seq.addEvent (juce::MidiMessage::noteOff (1, note), beat * 480.0 + 60.0);
                };
                for (int b = 0; b < 8; ++b) { hit (b, 42, 96); hit (b + 0.5, 42, 64); }
                hit (0, 36, 124); hit (0, 52, 110); hit (1, 38, 118); hit (3, 38, 118); hit (2.5, 36, 100); hit (5, 39, 100); hit (7.75, 53, 80);
                seq.updateMatchedPairs();
                juce::MidiFile mf;
                mf.setTicksPerQuarterNote (480);
                mf.addTrack (seq);
                const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("gg-drop-test");
                dir.createDirectory();
                const auto f = dir.getChildFile ("Drums (Chorus).mid");
                f.deleteFile();
                {
                    juce::FileOutputStream out (f);
                    mf.writeTo (out);
                }
                const bool dropped = sauce.dropMidi (f);
                pump (150);
                save (*ed, outDir.getChildFile ("sauce-dropped.png"));
                const auto droppedId = sauce.getGrooveId();
                const auto dg = gg::mygrooves::find (droppedId);
                bool has808 = false;
                if (dg != nullptr) for (const auto& h : dg->hits) if (h.slot == gg::Slot::bass808 && std::abs (h.beat) < 1.0e-9) has808 = true;
                const bool droppedOk = dropped && dg != nullptr && dg->name.startsWith ("Drums (Chorus)") && dg->bars == 2 && has808 && dg->hits.size() == 23
                                       && sauce.getGrid().numLanes() == 6;      // hat, kick, 808, snare, clap, perc 1
                if (dg != nullptr) proc.deleteMyGroove (droppedId);
                const auto junk = dir.getChildFile ("not a pattern.mid");
                junk.replaceWithText ("hello");
                sauce.openGroove ("boombap1");
                const bool refused = ! sauce.dropMidi (junk) && sauce.getGrooveId() == "boombap1";
                dir.deleteRecursively();
                std::cout << (droppedOk && refused ? "  ok: " : "  FAIL: ") << "a pattern dropped on SAUCE becomes one of MY GROOVES (the 808 on its pad); a bad file is refused"
                          << (droppedOk ? juce::String() : " (dropped " + juce::String ((int) dropped) + ", " + (dg != nullptr ? dg->name + ", " + juce::String (dg->bars) + " bars, "
                                                           + juce::String ((int) dg->hits.size()) + " hits" : juce::String ("no groove")) + ", 808 " + juce::String ((int) has808)
                                                           + ", " + juce::String (sauce.getGrid().numLanes()) + " rows)") << std::endl;
                if (! (droppedOk && refused)) ++failures;
            }
            const bool ok = savesAsYouGo && plays && fellBack && missing && restoredOk && opened;
            std::cout << (ok ? "  ok: " : "  FAIL: ") << "my groove plays on BUILD, and deleting it falls back" << std::endl;
            if (! ok) ++failures;

            // SAVE & REPLACE ON BUILD: BUILD plays yours in place of the original (which stays the original)
            ed->getSauce().choose (proc.options.genre, proc.options.subStyle, proc.options.era);
            pump (100);
            const auto from = sauce.getGrooveId();
            sauce.getGrid().clickStep (1, 7, {});                                         // a snare on the & of 2
            const auto replacedHits = proc.getGroove (from)->hits;
            sauce.startNaming();
            sauce.finishNaming (true, "Bounce Two", true);
            pump (200);
            const auto two = sauce.getGrooveId();
            const bool replaced = gg::mygrooves::isMine (two) && proc.grooveId == two && proc.player.getGroove() == gg::mygrooves::find (two).get()
                                  && gg::sameHits (gg::mygrooves::find (two)->hits, replacedHits) && ! proc.isGrooveEdited (from);
            std::cout << (replaced ? "  ok: " : "  FAIL: ") << "SAVE & REPLACE ON BUILD: BUILD plays yours, the original stays the original" << std::endl;
            if (! replaced) ++failures;
        }
        if (! light)
        {
            // another style, read up on from SAUCE: BUILD stays where it was
            ed->getSauce().choose (gg::Genre::trap, gg::styleIndex (gg::Genre::trap, "trap.ukdrill"), 5);
            pump (200);
            save (*ed, outDir.getChildFile ("sauce-drill.png"));
            if (ed->getSauce().isFollowingBuild() || proc.options.genre != gg::Genre::boomBap)
            { std::cout << "  FAIL: picking a style on SAUCE changed BUILD" << std::endl; ++failures; }
            ed->setSize (1180, 760);
            pump (200);
            save (*ed, outDir.getChildFile ("sauce-small.png"));
            ed->getSauce().choose (gg::Genre::boomBap, 0, 4);
            pump (200);
            save (*ed, outDir.getChildFile ("sauce-small-two.png"));
            ed->setSize (1440, 900);
            ed->getSauce().choose (gg::Genre::trap, gg::styleIndex (gg::Genre::trap, "trap.atlanta"), 6);
            pump (200);
            save (*ed, outDir.getChildFile ("sauce-trap.png"));
            if (ed->getSauce().getGrid().numLanes() < 5) { std::cout << "  FAIL: trap pattern grid" << std::endl; ++failures; }
            ed->setSize (1440, 900);

            // the export panel, written for Cubase: before and after exporting
            proc.getSettings().set ("daw", "cubase");
            ed->showTab (0);
            if (auto* k = proc.getActiveKit()) ed->getExporter().show (*k);
            pump (200);
            save (*ed, outDir.getChildFile ("export.png"));
            for (auto* c : ed->getExporter().getChildren())
                if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "EXPORT KIT") b->triggerClick();
            for (int i = 0; i < 200 && ! ed->getExporter().getChildren().isEmpty(); ++i)
            {
                pump (50);
                bool shown = false;
                for (auto* c : ed->getExporter().getChildren())
                    if (auto* b = dynamic_cast<juce::TextButton*> (c); b != nullptr && b->getButtonText() == "SHOW FOLDER" && b->isVisible()) shown = true;
                if (shown) break;
            }
            pump (200);
            save (*ed, outDir.getChildFile ("export-done.png"));
            {
                // the export's Groove .mid is the edited pattern
                juce::File mid;
                if (auto* k = proc.getActiveKit())
                    for (const auto& f : gg::paths::exportsDir().findChildFiles (juce::File::findFiles, true, "*Groove.mid"))
                        if (f.getFileName().startsWith (gg::paths::safeFileName (k->name, 48)) && (mid == juce::File() || f.getLastModificationTime() > mid.getLastModificationTime())) mid = f;
                juce::FileInputStream in (mid);
                juce::MidiFile mf;
                int notes = 0;
                if (in.openedOk() && mf.readFrom (in))
                    for (auto* ev : *mf.getTrack (0)) if (ev->message.isNoteOn()) ++notes;
                const int want = 2 * (int) proc.getGroove (proc.grooveId)->hits.size();
                const bool ok = gg::mygrooves::isMine (proc.grooveId) && notes == want;
                std::cout << (ok ? "  ok: " : "  FAIL: ") << "exported Groove .mid is the groove BUILD plays: yours (" << notes << " notes, want " << want << ")" << std::endl;
                if (! ok) ++failures;
            }
            {
                // MY KITS: your grooves, under MY GROOVES
                ed->getExporter().setVisible (false);
                ed->showTab (2);
                ed->getKitsPage().setView (2);
                pump (200);
                save (*ed, outDir.getChildFile ("kits-grooves.png"));
                const bool listed = ed->getKitsPage().numRows() == (int) gg::mygrooves::list().size() && ed->getKitsPage().numRows() >= 1;
                std::cout << (listed ? "  ok: " : "  FAIL: ") << "MY KITS lists my grooves (" << ed->getKitsPage().numRows() << ")" << std::endl;
                if (! listed) ++failures;
                ed->getKitsPage().setView (0);
                const auto two = proc.grooveId;
                proc.setGrooveId (proc.firstGroove());
                proc.deleteMyGroove (two);
                ed->showTab (0);
            }
            proc.getSettings().set ("daw", "fl");
            if (auto* k = proc.getActiveKit()) ed->getExporter().show (*k);
            pump (200);
            save (*ed, outDir.getChildFile ("export-fl.png"));
            proc.getSettings().set ("daw", {});
            ed->getExporter().setVisible (false);
            ed->setSize (1180, 760);
            ed->showTab (0);
            const int keyWas = proc.options.key;
            proc.setKey (13);                       // (C# minor: the KEY box shows its flat too, even in a narrow window)
            ed->refreshAll();
            pump (300);
            save (*ed, outDir.getChildFile ("build-small.png"));
            const auto keyText = ed->getHeader().getKeyText();
            std::cout << (keyText == "C#/Db Minor" ? "  ok: " : "  FAIL: ") << "the KEY box shows a black key's sharp and flat (" << keyText << ")" << std::endl;
            if (keyText != "C#/Db Minor") ++failures;
            proc.setKey (keyWas);
            ed->refreshAll();
        }
        ed.reset();
        pump (100);
    }
    proc.getSettings().setLightTheme (false);

    // many folders: the list must scroll, not squash the last one
    {
        auto sources = proc.getSettings().getSources();
        for (int i = 0; i < 12; ++i)
            sources.push_back ({ juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GG Pack " + juce::String (i + 1)), gg::Source::packs, true });
        proc.getSettings().setSources (sources);
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (proc.createEditor()));
        ed->setSize (1440, 900);
        ed->showTab (1);
        pump (300);
        save (*ed, outDir.getChildFile ("library-many-folders.png"));
    }

    // the manual and About, inside the window
    for (bool light : { false, true })
    {
        proc.getSettings().setLightTheme (light);
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (proc.createEditor()));
        ed->setSize (1440, 900);
        const auto t0 = juce::Time::getMillisecondCounterHiRes();
        ed->showHelp (0);
        const auto ms = juce::Time::getMillisecondCounterHiRes() - t0;
        pump (300);
        auto& help = ed->getHelp();
        const auto sections = (int) help.getManual().getSections().size();
        std::cout << "  manual: " << sections << " sections, " << help.getManual().numBlocks() << " blocks, opened in " << (int) ms << " ms" << std::endl;
        if (sections < 12 || ! help.isVisible() || ms > 2000) { std::cout << "  FAIL: manual didn't open properly" << std::endl; ++failures; }
        const juce::String suffix = light ? "-light" : "";
        save (*ed, outDir.getChildFile ("manual" + suffix + ".png"));
        help.scrollToSection (8);
        pump (200);
        save (*ed, outDir.getChildFile ("manual-export" + suffix + ".png"));
        if (help.getManual().setSearch ("groove agent") < 5) { std::cout << "  FAIL: manual search" << std::endl; ++failures; }
        help.getManual().setSearch ({});
        ed->showHelp (1);
        pump (200);
        save (*ed, outDir.getChildFile ("about" + suffix + ".png"));
        if (help.getPage() != 1) { std::cout << "  FAIL: About page" << std::endl; ++failures; }
    }
    proc.getSettings().setLightTheme (false);

    // the CLOUD panel (working away from home): off, typing the code, on at home with a clash, on the laptop; and
    // MY KITS' TAKE ON TRIP. Offline: the made-up cloud's copy is written straight into Cloud/gg/sync.json.
    {
        const auto before = ga::loadSettings();
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (proc.createEditor()));
        ed->setSize (1440, 900);
        auto& panel = ed->getCloudPanel();
        panel.show();
        pump (200);
        save (*ed, outDir.getChildFile ("cloud-off.png"));
        if (panel.statusLine() != "Off") { std::cout << "  FAIL: the cloud starts off" << std::endl; ++failures; }
        panel.typeCodeForTests();
        pump (100);
        save (*ed, outDir.getChildFile ("cloud-join.png"));

        auto on = before;
        on.code = ga::newSyncCode();
        on.serverUrl = "http://127.0.0.1:9";
        on.role = ga::Role::home;
        on.deviceName = "Home PC";
        ga::saveSettings (on);
        const auto saved = gg::kitstore::listSaved();
        auto item = [] (const juce::String& kind, const juce::String& id, const juce::String& name, const juce::String& device,
                        const juce::String& data)
        {
            ga::Item i;
            i.kind = kind; i.id = id; i.name = name; i.device = device; i.data = data; i.rev = 3;
            i.modified = juce::Time::currentTimeMillis() - 20 * 60000;
            return i.toVar();
        };
        {
            juce::Array<juce::var> items, clashes;
            items.add (item ("gg.library", "home", "Home PC", ga::loadSettings().deviceId,
                             "{\"blob\": \"x\", \"count\": 4812, \"computer\": \"Home PC\"}"));
            items.add (item ("device", "the-laptop", "Laptop", "the-laptop", "{\"name\": \"Laptop\", \"role\": \"away\"}"));
            if (! saved.empty())
            {
                const auto& k = saved.front().second;
                items.add (item ("gg.packed", k.id, k.name, ga::loadSettings().deviceId, "{}"));
                const auto text = saved.front().first.loadFileAsString();
                juce::DynamicObject::Ptr c = new juce::DynamicObject();
                c->setProperty ("mine", item ("gg.kit", k.id, k.name, ga::loadSettings().deviceId, text));
                c->setProperty ("theirs", item ("gg.kit", k.id, k.name, "the-laptop", text));
                c->setProperty ("files", juce::Array<juce::var>());
                clashes.add (juce::var (c.get()));
            }
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            const auto code = ga::loadSettings().code;
            o->setProperty ("account", ga::Connection::hashOf (juce::MemoryBlock (code.toRawUTF8(), code.getNumBytesAsUTF8())).substring (0, 16));
            o->setProperty ("seq", 0);
            o->setProperty ("items", items);
            o->setProperty ("clashes", clashes);
            o->setProperty ("outbox", juce::Array<juce::var>());
            const auto file = ga::sharedFolder().getChildFile ("Cloud/gg/sync.json");
            file.getParentDirectory().createDirectory();
            file.replaceWithText (juce::JSON::toString (juce::var (o.get()), true));
        }
        ed->refreshAll();
        panel.show();
        panel.showCodeForTests (true);
        pump (200);
        save (*ed, outDir.getChildFile ("cloud-home.png"));
        const auto lines = panel.infoLines().joinIntoString ("\n");
        const bool homeOk = lines.contains ("4,812 sounds") && lines.contains ("Laptop (laptop)") && proc.cloud->clashes().size() == (saved.empty() ? 0u : 1u);
        std::cout << (homeOk ? "  ok: " : "  FAIL: ") << "the CLOUD panel at home: the list, the laptop, a kit changed on both" << std::endl;
        if (! homeOk) { std::cout << lines << std::endl; ++failures; }
        panel.setVisible (false);
        ed->showTab (2);
        pump (200);
        save (*ed, outDir.getChildFile ("kits-cloud.png"));

        on.role = ga::Role::away;
        on.deviceName = "Studio Laptop";
        ga::saveSettings (on);
        ed->refreshAll();
        panel.show();
        pump (200);
        save (*ed, outDir.getChildFile ("cloud-laptop.png"));
        {
            // SYNC NOW says how it went (1.0.42: it said "Syncing..." for good): offline here, so it says it couldn't
            const auto said = panel.syncNowForTests();
            proc.cloud->sync.syncNow();                   // (no cloud at 127.0.0.1:9: it fails at once)
            pump (6600);                                  // (the panel looks each second, and waits 6 for a late answer)
            const auto after = panel.messageForTests();
            save (*ed, outDir.getChildFile ("cloud-sync-failed.png"));
            const bool syncOk = said == "Syncing..." && after.startsWith ("Couldn't sync: Couldn't reach the cloud")
                             && ! panel.statusLine().contains ("first time")
                             && ggui::CloudPanel::problemText ("unknown-code").contains ("SHOW MY CODE")
                             && panel.infoLines().joinIntoString ("\n").contains ("Kits: ");
            std::cout << (syncOk ? "  ok: " : "  FAIL: ") << "SYNC NOW ends by saying what happened (" << after << ")" << std::endl;
            if (! syncOk) { std::cout << panel.statusLine() << "\n" << panel.infoLines().joinIntoString ("\n") << std::endl; ++failures; }
        }
        panel.setVisible (false);
        ed.reset();

        ga::saveSettings (before);
        ga::sharedFolder().getChildFile ("Cloud/gg/sync.json").deleteFile();
    }

    // MANUALLY PICK (a pad's right-click menu, or MANUALLY PICK... beside the alternatives): every snare, best fit first;
    // a click puts it on the pad, PUT BACK returns the old one, the search box narrows the list
    {
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (proc.createEditor()));
        ed->setSize (1440, 900);
        ed->showTab (0);
        pump (200);
        auto& pick = ed->getPickPanel();
        if (auto* kit = proc.getActiveKit())
        {
            const auto was = (*kit)[gg::Slot::snare].path;
            pick.show (gg::Slot::snare);
            pump (300);
            save (*ed, outDir.getChildFile ("pick-snare.png"));
            int other = -1;
            for (int i = 0; i < pick.numShown() && other < 0; ++i)
                if (pick.pathAt (i) != was) other = i;
            bool ok = pick.isVisible() && pick.numAll() >= 2 && pick.numShown() == pick.numAll() && other >= 0;
            if (other >= 0)
            {
                pick.pickForTests (other);
                pump (300);
                ok = ok && proc.getActiveKit() != nullptr && (*proc.getActiveKit())[gg::Slot::snare].path == pick.pathAt (other);
                save (*ed, outDir.getChildFile ("pick-snare-picked.png"));
                pick.putBackForTests();
                pump (100);
                ok = ok && (*proc.getActiveKit())[gg::Slot::snare].path == was;
            }
            std::cout << (ok ? "  ok: " : "  FAIL: ") << "MANUALLY PICK lists the snares, puts one on the pad, and puts the old one back" << std::endl;
            if (! ok) ++failures;
            pick.searchForTests ("dusty");
            pump (100);
            bool narrowed = pick.numShown() > 0 && pick.numShown() < pick.numAll();
            for (int i = 0; i < pick.numShown(); ++i) narrowed = narrowed && pick.pathAt (i).toLowerCase().contains ("dusty");
            std::cout << (narrowed ? "  ok: " : "  FAIL: ") << "the search box narrows the list" << std::endl;
            if (! narrowed) ++failures;
            pick.close();
            pick.show (gg::Slot::bass808);
            pump (300);
            save (*ed, outDir.getChildFile ("pick-808.png"));
            pick.close();
        }
        else { std::cout << "  FAIL: no kit to pick for" << std::endl; ++failures; }
    }

    // saved state: round trip, and a damaged / oversized one doesn't crash
    {
        proc.editGroove ("trap1", gg::withStep (*proc.getGroove ("trap1"), gg::Slot::kick, 3, 2, gg::mediumHit));
        proc.setGrooveSwing ("trap1", 0.24f);
        proc.setCoachOnPurpose ("trap1", { "swing.less", "kick.busy" });
        pump (100);
        juce::MemoryBlock mb;
        proc.getStateInformation (mb);
        GrooveGrabberProcessor other;
        other.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool same = other.kits.size() == proc.kits.size() && other.description == proc.description;
        if (! same) { std::cout << "  FAIL: state round trip" << std::endl; ++failures; }
        const bool keptEdit = other.isGrooveEdited ("trap1") && gg::sameHits (other.getGroove ("trap1")->hits, proc.getGroove ("trap1")->hits)
                              && std::abs (other.getGroove ("trap1")->swing - 0.24f) < 1.0e-4f && ! other.isGrooveEdited ("boombap1")
                              && juce::JSON::parse (mb.toString())["grooveEdits"]["trap1"].isArray();   // (what 1.0.9 to 1.0.18 read)
        std::cout << (keptEdit ? "  ok: " : "  FAIL: ") << "an edited pattern is saved with the song" << std::endl;
        {
            // COACH MY BEAT's ON PURPOSE tips stay after the app closes: the song's patterns with the song,
            // MY GROOVES in the settings (every song), gone with the groove
            const auto kept = other.getCoachOnPurpose ("trap1");
            const auto mineId = gg::mygrooves::save (gg::grooveFor ("boombap1"), "On Purpose Test", gg::Genre::boomBap, "hiphop.east");
            proc.setCoachOnPurpose (mineId, { "ghosts" });
            GrooveGrabberProcessor fresh;
            const bool mineKept = fresh.getCoachOnPurpose (mineId) == juce::StringArray { "ghosts" } && fresh.getCoachOnPurpose ("trap1").isEmpty();
            proc.deleteMyGroove (mineId);
            const bool gone = fresh.getCoachOnPurpose (mineId).isEmpty();
            const bool purposeOk = kept == juce::StringArray { "swing.less", "kick.busy" } && mineKept && gone;
            std::cout << (purposeOk ? "  ok: " : "  FAIL: ") << "ON PURPOSE tips stay after closing: the song's patterns with the song, MY GROOVES in the settings" << std::endl;
            if (! purposeOk) ++failures;
            proc.setCoachOnPurpose ("trap1", {});
        }
        if (! keptEdit) ++failures;
        proc.editGroove ("trap1", gg::grooveFor ("trap1").hits, gg::grooveFor ("trap1").swing);
        if (proc.isGrooveEdited ("trap1")) { std::cout << "  FAIL: the original's hits and swing should reset the edit" << std::endl; ++failures; }
        auto v = juce::JSON::parse (mb.toString());
        if (auto* a = v["kits"].getArray()) { auto copy = *a; for (auto& k : copy) a->add (k); }   // 8 kits
        const auto big = juce::JSON::toString (v);
        other.setStateInformation (big.toRawUTF8(), (int) big.getNumBytesAsUTF8());
        pump (300);
        if (other.kits.size() > 4) { std::cout << "  FAIL: more than 4 kits loaded" << std::endl; ++failures; }
        const char junk[] = "{\"kits\": [ {\"slots\": {\"kick\": {\"path\": 5, \"tune\": \"abc\"}}} ], \"active\": 99, "
                            "\"grooveEdits\": {\"boombap1\": \"junk\", \"nope\": [[0, \"kick\", 1]], \"trap1\": [[0.0, \"kick\", 1], [99, \"snare\", 1]], \"rnb1\": 7}}";
        other.setStateInformation (junk, (int) sizeof (junk) - 1);
        pump (300);
        std::cout << "  state round trip and damaged state ok" << std::endl;
    }

    // a brand-new instance's state restored into itself (what a DAW does when it scans or loads a default preset)
    {
        GrooveGrabberProcessor fresh;
        juce::MemoryBlock mb;
        fresh.getStateInformation (mb);
        fresh.setStateInformation (mb.getData(), (int) mb.getSize());
        pump (200);
        std::cout << "  a new instance's own state restores without kits (no crash)" << std::endl;
    }

    // a song sent from Song Savant: everything set, four kits built, the build page offers it once
    {
        auto expect = [&failures] (bool ok, const juce::String& what)
        {
            std::cout << (ok ? "  ok: " : "  FAIL: ") << what << std::endl;
            if (! ok) ++failures;
        };
        GrooveGrabberProcessor p;
        for (int i = 0; i < 400 && p.library->isScanning(); ++i) pump (25);
        const auto folder = gg::paths::songSavantSongs();
        folder.createDirectory();
        auto f = folder.getChildFile ("Back Roads.sssong");
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("app", "Song Savant");
        o->setProperty ("name", "Back Roads");
        o->setProperty ("description", "modern country like Morgan Wallen, warm");
        o->setProperty ("genre", "country");
        o->setProperty ("style", "country.modern");
        o->setProperty ("key", 21);
        o->setProperty ("bpm", 92);
        o->setProperty ("sent", juce::Time::getCurrentTime().toISO8601 (true));
        f.replaceWithText (juce::JSON::toString (juce::var (o.get())));

        auto song = gg::newestSongSavantSong (folder);
        expect (song.has_value() && song->name == "Back Roads", "the newest Song Savant song is read");
        if (song)
        {
            ggui::SongPanel panel (p);
            panel.setSize (420, 900);
            expect (panel.isOfferingSongSavant(), "the build page offers a song Song Savant just sent (IMPORT SONG's strip)");

            // sent again with a new key and tempo while the first send is still offered: the new one takes its place
            auto sendAgain = [&] (int key, double bpm, int secondsLater)
            {
                o->setProperty ("key", key);
                o->setProperty ("bpm", bpm);
                o->setProperty ("sent", (juce::Time::getCurrentTime() + juce::RelativeTime::seconds (secondsLater)).toISO8601 (true));
                f.replaceWithText (juce::JSON::toString (juce::var (o.get())));
                panel.checkSongSavant();
            };
            sendAgain (17, 142, 2);
            const auto& resent = p.getOfferedImport();
            expect (resent.has_value() && resent->songSavant && resent->key == 17 && std::abs (resent->bpm - 142) < 0.1,
                    "a song sent again (F Minor, 142 BPM) takes the place of the first send");
            sendAgain (21, 92, 4);
            expect (p.getOfferedImport().has_value() && p.getOfferedImport()->key == 21, "and again (back to A Minor, 92 BPM)");
            {
                // a song file the user picked is left alone when Song Savant sends one
                gg::ImportedSong picked;
                picked.ok = true;
                picked.from = gg::ImportedSong::From::midi;
                picked.name = "Picked By Hand";
                picked.key = 0;
                picked.bpm = 100;
                const auto keep = *p.getOfferedImport();
                p.offerImport (picked);
                sendAgain (21, 92, 6);
                expect (p.getOfferedImport().has_value() && ! p.getOfferedImport()->songSavant && p.getOfferedImport()->name == "Picked By Hand",
                        "a song file picked by hand stays offered when Song Savant sends one");
                p.offerImport (keep);
                panel.checkSongSavant();       // (and the latest send takes its place again)
            }
            panel.clickUseImport (false);      // USE IT AND BUILD
            expect (p.options.genre == gg::Genre::country && p.options.style().id == "country.modern", "Song Savant's genre and style: " + p.options.style().id);
            expect (p.options.key == 21 && std::abs (p.options.bpm - 92) < 0.1, "Song Savant's key and tempo");
            expect (p.songName == "Back Roads" && p.description.contains ("Morgan Wallen"), "the song's name and description");
            expect (p.kits.size() == 4, "four kits built for it");
            expect (! p.kits.empty() && p.kits.front().key == 21, "the kits are made in the song's key");
            expect (p.getStatusMessage().startsWith ("From Song Savant: Back Roads"), "says where the song came from: " + p.getStatusMessage());
            panel.checkSongSavant();
            expect (! panel.isOfferingSongSavant() && ! p.getOfferedImport().has_value(), "once used, it isn't offered again");
            p.getSettings().set ("songSavantSeen", {});

            // a style the words don't name ("modern trap" sent as NY Drill): it stays, through the window refreshing
            gg::SongSavantSong drill;
            drill.name = "Modern Trap";
            drill.description = "modern trap";
            drill.genre = (int) gg::Genre::trap;
            drill.styleId = "trap.nydrill";
            drill.key = 21;
            drill.bpm = 142;
            std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (p.createEditor()));
            ed->setSize (1440, 900);
            pump (300);
            p.useSongSavantSong (drill);
            pump (600);
            ed->refreshAll();
            pump (300);
            expect (p.options.style().id == "trap.nydrill" && ! p.kits.empty() && p.kits[0].styleId == "trap.nydrill",
                    "a style sent from Song Savant stays (NY Drill): " + p.options.style().id);
            ed.reset();
        }
        f.deleteFile();
    }

    // BARS and TIME: - / + BAR on SAUCE, HALF TIME / DOUBLE TIME (UNDO takes them back), kept with the song and in
    // MY GROOVES; BUILD's OPTIONS > TIME plays (and exports) the groove half or double time
    {
        auto expect = [&failures] (bool ok, const juce::String& what)
        {
            std::cout << (ok ? "  ok: " : "  FAIL: ") << what << std::endl;
            if (! ok) ++failures;
        };
        GrooveGrabberProcessor p;
        for (int i = 0; i < 400 && p.library->isScanning(); ++i) pump (25);
        p.applyDescription ("90s boom bap, 90 BPM");
        p.generate (false);
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (p.createEditor()));
        ed->setSize (1440, 900);
        ed->showTab (3);
        pump (400);
        auto& sauce = ed->getSauce();
        sauce.openGroove ("boombap1");
        pump (300);
        const auto id = sauce.getGrooveId();
        const auto& orig = gg::grooveFor (id);
        auto snares = [] (const gg::Groove& g) { int n = 0; for (const auto& h : g.hits) n += h.slot == gg::Slot::snare ? 1 : 0; return n; };
        sauce.clickBars (orig.bars + 1);
        const bool three = p.getGroove (id)->bars == orig.bars + 1 && p.isGrooveEdited (id);
        sauce.clickBars (gg::maxBars);
        pump (200);
        save (*ed, outDir.getChildFile ("sauce-bars.png"));
        expect (three && p.getGroove (id)->bars == gg::maxBars && ! sauce.canHalfTime() && sauce.getGrid().numLanes() > 0,
                "SAUCE: + BAR adds bars up to 4 (" + juce::String (p.getGroove (id)->bars) + "); HALF TIME is off past 2 bars");
        sauce.clickUndo();
        sauce.clickUndo();
        expect (p.getGroove (id)->bars == orig.bars && ! p.isGrooveEdited (id), "SAUCE: UNDO takes the bars back");
        sauce.clickHalfTime();
        pump (200);
        save (*ed, outDir.getChildFile ("sauce-halftime.png"));
        const auto half = p.getGroove (id);
        expect (half->bars == orig.bars * 2 && snares (*half) == snares (orig) && p.isGrooveEdited (id),
                "SAUCE: HALF TIME, twice the bars, the same snares spread out");
        sauce.clickUndo();
        sauce.clickDoubleTime();
        const auto dbl = p.getGroove (id);
        expect (dbl->bars == orig.bars && snares (*dbl) >= snares (orig) * 2 - 1, "SAUCE: DOUBLE TIME, the same bars, the snares twice as often");
        sauce.clickUndo();
        expect (! p.isGrooveEdited (id), "SAUCE: UNDO takes half / double time back");
        // HALF SPEED: each step an 8th; the grid stays as it is, the count reads 1 & 2 &
        sauce.clickHalfSpeed();
        pump (200);
        save (*ed, outDir.getChildFile ("sauce-halfspeed.png"));
        const bool halfOn = p.getGroove (id)->halfSpeed && p.isGrooveEdited (id) && gg::sameHits (p.getGroove (id)->hits, orig.hits)
                            && std::abs (p.getGroove (id)->playedBeats() - orig.lengthBeats() * 2) < 1e-9;
        juce::MemoryBlock hsState;
        p.getStateInformation (hsState);
        bool hsKept = false;
        {
            GrooveGrabberProcessor q;
            q.setStateInformation (hsState.getData(), (int) hsState.getSize());
            pump (200);
            hsKept = q.getGroove (id)->halfSpeed;
        }
        sauce.clickBars (orig.bars + 1);                 // (other changes keep it)
        const bool hsStays = p.getGroove (id)->halfSpeed && p.getGroove (id)->bars == orig.bars + 1;
        sauce.clickUndo();
        sauce.clickUndo();
        expect (halfOn && hsKept && hsStays && ! p.isGrooveEdited (id),
                "SAUCE: HALF SPEED plays each step as an 8th (the steps as they are), saved with the song, kept through other changes; UNDO");
        sauce.clickHalfSpeed();
        sauce.startNaming();
        sauce.finishNaming (true, "Half Speed Bounce");
        pump (200);
        const auto hsMine = sauce.getGrooveId();
        expect (gg::mygrooves::find (hsMine) != nullptr && gg::mygrooves::find (hsMine)->halfSpeed, "SAVE AS MY GROOVE keeps HALF SPEED");
        p.deleteMyGroove (hsMine);
        sauce.openGroove (id);
        pump (200);
        if (p.isGrooveEdited (id)) p.resetGroove (id);
        // kept with the song, and in MY GROOVES
        sauce.clickBars (gg::maxBars);
        juce::MemoryBlock state;
        p.getStateInformation (state);
        {
            GrooveGrabberProcessor q;
            q.setStateInformation (state.getData(), (int) state.getSize());
            pump (200);
            expect (q.getGroove (id)->bars == gg::maxBars && q.isGrooveEdited (id), "the bars are saved with the song");
        }
        sauce.startNaming();
        sauce.finishNaming (true, "Four Bar Bounce");
        pump (200);
        const auto mine = sauce.getGrooveId();
        const auto mg = gg::mygrooves::find (mine);
        expect (gg::mygrooves::isMine (mine) && mg != nullptr && mg->bars == gg::maxBars, "SAVE AS MY GROOVE keeps its 4 bars");
        sauce.clickBars (3);
        const bool savedBars = p.saveGrooveChanges (mine) && gg::mygrooves::find (mine)->bars == 3;
        expect (savedBars, "SAVE on one of MY GROOVES saves its new length");
        p.deleteMyGroove (mine);

        // a bigger kit's pattern on a 17-sound kit: the rows it hasn't got say what plays instead; a row's hits move
        // onto another drum (right-click its name), the target's own steps kept; UNDO; clear a row
        {
            using S = gg::Slot;
            const auto* kit = p.kitOnSauce();
            std::vector<gg::GrooveHit> hits = p.getGroove (id)->hits;
            int clapSteps = 0, clapAt0 = 0;
            for (const auto& h : hits) if (h.slot == S::clap) { ++clapSteps; clapAt0 += std::abs (h.beat - 1.0) < 1e-6 ? 1 : 0; }
            hits.push_back ({ 1.0, S::clap2, 0.9f });            // (on a clap the pattern may already have)
            hits.push_back ({ 7.0, S::clap2, 0.9f });
            hits.push_back ({ 6.5, S::kick2, 0.8f });
            p.editGroove (id, hits);
            sauce.openGroove (id);
            pump (300);
            save (*ed, outDir.getChildFile ("sauce-fallback.png"));
            const bool hints = kit != nullptr && kit->size == 17 && (kit->hasPad (S::clap) && ! (*kit)[S::clap].isEmpty())
                               && sauce.laneHintFor (S::clap2) == "plays Clap" && sauce.laneHintFor (S::kick2) == "plays Kick"
                               && sauce.laneHintFor (S::kick).isEmpty();
            expect (hints, "SAUCE: rows a 17-sound kit hasn't got say what plays them (Clap 2: " + sauce.laneHintFor (S::clap2) + ")");
            auto count = [&] (S slot) { int n = 0; for (const auto& h : p.getGroove (id)->hits) n += h.slot == slot ? 1 : 0; return n; };
            const int clapsBefore = count (S::clap);
            sauce.moveLane (S::clap2, S::clap);
            const int added = clapAt0 > 0 ? 1 : 2;
            const bool moved = count (S::clap2) == 0 && count (S::clap) == clapsBefore + added;
            sauce.clickUndo();
            const bool undone = count (S::clap2) == 2 && count (S::clap) == clapsBefore;
            sauce.moveLane (S::kick2, gg::Slot::count);
            const bool cleared = count (S::kick2) == 0;
            expect (moved && undone && cleared && clapSteps >= 0,
                    "SAUCE: Move its hits to... puts Clap 2's hits on the clap (a step the clap has stays one hit), UNDO, Clear this row");
            p.resetGroove (id);
            sauce.openGroove (id);
            pump (200);
        }

        // BUILD: OPTIONS > TIME
        ed->showTab (0);
        p.setGrooveId (id);
        pump (200);
        const double len = p.getGroove (p.grooveId)->lengthBeats();
        p.setTimeFeel (-1);
        pump (200);
        ed->refreshAll();
        pump (300);
        save (*ed, outDir.getChildFile ("build-time.png"));
        const bool halfPlays = p.player.getGroove() != nullptr && std::abs (p.player.getGroove()->lengthBeats() - len * 2) < 1e-6
                               && p.buildGroove()->bars == p.getGroove (p.grooveId)->bars * 2 && ! p.isGrooveEdited (p.grooveId);
        juce::MemoryBlock st;
        p.getStateInformation (st);
        int restored = 0;
        {
            GrooveGrabberProcessor q;
            q.setStateInformation (st.getData(), (int) st.getSize());
            pump (200);
            restored = q.getTimeFeel();
        }
        p.setTimeFeel (1);
        const bool dblPlays = p.player.getGroove() != nullptr && std::abs (p.player.getGroove()->lengthBeats() - len) < 1e-6
                              && snares (*p.player.getGroove()) > snares (*p.getGroove (p.grooveId));
        p.setTimeFeel (0);
        expect (halfPlays && dblPlays && restored == -1 && p.player.getGroove() == p.getGroove (p.grooveId).get(),
                "BUILD: TIME plays the groove half time (twice as long) or double time, the pattern itself untouched; saved with the song");
        ed.reset();
    }

    // IMPORT SONG: a MIDI file from a DAW is offered on BUILD (nothing changes yet); USE IT sets its key and tempo;
    // its drums go to MY GROOVES; a bounce offers its tempo or double / half; X; a file it can't read
    {
        auto expect = [&failures] (bool ok, const juce::String& what)
        {
            std::cout << (ok ? "  ok: " : "  FAIL: ") << what << std::endl;
            if (! ok) ++failures;
        };
        const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GrooveGrabberTests").getChildFile ("Import UI");
        dir.deleteRecursively();
        dir.createDirectory();
        // a song as a DAW exports it: tempo 92, A minor, piano chords, a drum track
        juce::MidiFile mf;
        mf.setTicksPerQuarterNote (480);
        {
            juce::MidiMessageSequence c, piano, drums;
            c.addEvent (juce::MidiMessage::tempoMetaEvent ((int) std::round (60.0e6 / 92.0)), 0);
            c.addEvent (juce::MidiMessage::timeSignatureMetaEvent (4, 4), 0);
            c.addEvent (juce::MidiMessage::keySignatureMetaEvent (0, true), 0);
            piano.addEvent (juce::MidiMessage::textMetaEvent (3, "Piano"), 0);
            const int ch[4][4] = { { 45, 57, 60, 64 }, { 41, 57, 60, 65 }, { 48, 60, 64, 67 }, { 43, 59, 62, 67 } };
            for (int b = 0; b < 8; ++b)
                for (int n : ch[b % 4])
                {
                    piano.addEvent (juce::MidiMessage::noteOn (1, n, (juce::uint8) 90), b * 1920.0);
                    piano.addEvent (juce::MidiMessage::noteOff (1, n), b * 1920.0 + 1800.0);
                }
            drums.addEvent (juce::MidiMessage::textMetaEvent (3, "Drums"), 0);
            for (int b = 0; b < 8; ++b)
                for (auto [beat, note] : { std::pair<double, int> { 0.0, 36 }, { 1.0, 38 }, { 2.5, 36 }, { 3.0, 38 } })
                {
                    drums.addEvent (juce::MidiMessage::noteOn (10, note, (juce::uint8) 110), (b * 4 + beat) * 480.0);
                    drums.addEvent (juce::MidiMessage::noteOff (10, note), (b * 4 + beat + 0.1) * 480.0);
                }
            for (auto* t : { &c, &piano, &drums }) { t->updateMatchedPairs(); mf.addTrack (*t); }
        }
        const auto midi = dir.getChildFile ("Back Porch.mid");
        {
            juce::FileOutputStream os (midi);
            mf.writeTo (os);
        }
        GrooveGrabberProcessor p;
        for (int i = 0; i < 400 && p.library->isScanning(); ++i) pump (25);
        p.applyDescription ("90s boom bap, 90 BPM");
        p.generate (false);
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (p.createEditor()));
        ed->setSize (1440, 900);
        ed->showTab (0);
        pump (300);
        auto& panel = ed->getBuild().getSongPanel();
        auto waitImport = [&] { for (int i = 0; i < 400 && p.isImporting(); ++i) pump (25); pump (200); ed->refreshAll(); pump (300); };

        p.importSongFile (midi);
        waitImport();
        const auto& o = p.getOfferedImport();
        expect (o.has_value() && o->from == gg::ImportedSong::From::midi && o->key == 21 && std::abs (o->bpm - 92) < 0.01 && o->hasDrums()
                && std::abs (p.options.bpm - 90) < 0.01 && panel.isOfferingImport(),
                "IMPORT SONG: a MIDI file is offered (A minor, 92 BPM, its drums); nothing changes until USE IT");
        save (*ed, outDir.getChildFile ("build-import.png"));
        const auto drumsId = p.saveImportedDrums();
        const auto* mine = gg::mygrooves::entry (drumsId);
        expect (mine != nullptr && mine->groove->name == "Back Porch drums" && p.getOfferedImport().has_value(),
                "IMPORT SONG: DRUMS TO MY GROOVES keeps its drum part as one of MY GROOVES");
        panel.clickUseImport (false);
        pump (300);
        expect (p.options.key == 21 && std::abs (p.options.bpm - 92) < 0.01 && p.songName == "Back Porch" && ! p.getOfferedImport().has_value(),
                "IMPORT SONG: USE IT sets the key and tempo (" + gg::keyName (p.options.key) + ", " + juce::String (p.options.bpm) + ")");
        if (drumsId.isNotEmpty()) p.deleteMyGroove (drumsId);

        // a bounce: its tempo, or double / half
        {
            ggtest::Synth s;
            const double sr = 22050, bpm = 88, spb = sr * 60.0 / bpm;
            s.sr = sr;
            juce::AudioBuffer<float> song (1, (int) (sr * 16));
            song.clear();
            auto kick = s.kick (50, 0.2f, 0.5f), snare = s.snare (200, 0.15f, 0.8f);
            for (int b = 0; b * spb < song.getNumSamples(); ++b)
            {
                const int at = (int) (b * spb);
                const auto& hit = b % 2 == 0 ? kick : snare;
                song.addFrom (0, at, hit, 0, 0, juce::jmin (hit.getNumSamples(), song.getNumSamples() - at), 0.8f);
            }
            for (int i = 0; i < song.getNumSamples(); ++i)
            {
                const float t = (float) (i / sr);
                float v = 0;
                for (float f : { 220.0f, 261.63f, 329.63f, 110.0f }) v += std::sin (juce::MathConstants<float>::twoPi * f * t) * 0.06f;
                song.addSample (0, i, v);
            }
            const auto wav = dir.getChildFile ("Rough Mix.wav");
            ggtest::Synth::write (wav, song, sr);
            p.importSongFile (wav);
            waitImport();
            const auto& a = p.getOfferedImport();
            const bool pair = a.has_value() && a->otherBpm > 0 && (std::abs (a->otherBpm - a->bpm * 2) < 0.6 || std::abs (a->otherBpm - a->bpm / 2) < 0.6);
            expect (a.has_value() && a->from == gg::ImportedSong::From::audio && pair && a->key == 21,
                    "IMPORT SONG: a bounce is offered with its tempo or double / half, and its key (" + (a ? a->summary() : juce::String()) + ")");
            save (*ed, outDir.getChildFile ("build-import-audio.png"));
            const double other = a ? a->otherBpm : 0;
            panel.clickUseImport (true);
            pump (300);
            expect (other > 0 && std::abs (p.options.bpm - other) < 0.6, "IMPORT SONG: USE IT with the other tempo picked");
        }
        // X; a file it can't read
        p.importSongFile (midi);
        waitImport();
        p.dismissImport();
        pump (100);
        expect (! p.getOfferedImport().has_value(), "IMPORT SONG: X takes the offer away");
        const auto txt = dir.getChildFile ("notes.txt");
        txt.replaceWithText ("hello");
        p.importSongFile (txt);
        waitImport();
        expect (! p.getOfferedImport().has_value() && p.getStatusMessage().contains ("can't read"), "IMPORT SONG: a file it can't read says so");
        ed.reset();
        dir.deleteRecursively();
    }

    // the genre box and the description together
    {
        GrooveGrabberProcessor p;
        auto expect = [&failures] (bool ok, const juce::String& what)
        {
            std::cout << (ok ? "  ok: " : "  FAIL: ") << what << std::endl;
            if (! ok) ++failures;
        };
        p.applyDescription ("90s g-funk");
        p.setGenre (gg::Genre::boomBap);
        expect (p.options.style().id == "hiphop.west", "typed g-funk, then picked Hip-Hop: still West Coast (" + p.options.style().id + ")");
        p.applyDescription ("");
        p.applyDescription ("like Dr. Dre");
        expect (p.options.genre == gg::Genre::boomBap && p.options.style().id == "hiphop.west" && p.options.era == 3
                && p.options.directionFor (0) == gg::directionIndex (p.options.style(), "west.knock"), "like Dr. Dre: 90s West Coast, kit 1 Westside Knock");
        p.setGenre (gg::Genre::rock);
        expect (p.options.genre == gg::Genre::rock && p.options.leadDirection < 0 && p.options.secondaryGenre == (int) gg::Genre::boomBap,
                "Dr. Dre, then Rock picked: rock with a little hip-hop");
        p.applyDescription ("Post Malone");
        expect (p.options.genre == gg::Genre::rock && p.options.directionFor (0) == gg::directionIndex (p.options.style(), "rock.hybrid"),
                "Post Malone with Rock picked: his rock take");
        p.applyDescription ("");
        p.applyDescription ("Morgan Wallen");
        expect (p.options.genre == gg::Genre::country, "cleared, then Morgan Wallen: Country");
    }

    // ---- FX: a folder of effects (some named, some not), sorted by kind, with their fit, heard in time ----
    {
        auto expect = [&failures] (bool ok, const juce::String& what)
        {
            std::cout << (ok ? "  ok: " : "  FAIL: ") << what << std::endl;
            if (! ok) ++failures;
        };
        const auto fxDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("GrooveGrabberTests").getChildFile ("FX Pack");
        fxDir.deleteRecursively();
        ggtest::Synth syn;
        auto add = [&] (const juce::String& rel, const juce::AudioBuffer<float>& b) { ggtest::Synth::write (fxDir.getChildFile (rel), b, syn.sr); };
        add ("Risers/Riser 4 Bars.wav", syn.riser (10.9f));
        add ("Risers/Noise Uplifter 02.wav", syn.riser (5.4f));
        add ("Transitions/Reverse Crash.wav", syn.reverseCymbal (2.0f));
        add ("Transitions/Snare Swell.wav", syn.swell (0.8f));
        add ("Transitions/Downlifter Dark.wav", syn.downlifter (2.5f));
        add ("Transitions/Whoosh Fast.wav", syn.whoosh (1.2f));
        add ("Hits/Cinematic Impact.wav", syn.impact (2.5f));
        add ("Hits/Sub Drop G.wav", syn.subDrop (1.8f));
        add ("Ear Candy/Tape Stop.wav", syn.tapeStop (1.2f));
        add ("Ear Candy/Vinyl Crackle.wav", syn.crackle (4.0f));
        add ("Ear Candy/Scratch Chirp.wav", syn.scratch (1.0f));
        add ("Ear Candy/Laser 3.wav", syn.laser (0.4f));
        add ("Ear Candy/Air Horn.wav", syn.horn (1.4f));
        add ("Downloads/FX 01.wav", syn.riser (3.0f));
        add ("Downloads/FX 02.wav", syn.impact (2.5f));
        add ("Downloads/FX 03.wav", syn.tapeStop (1.2f));

        GrooveGrabberProcessor p;
        p.prepareToPlay (44100.0, 512);
        for (int i = 0; i < 400 && p.library->isScanning(); ++i) pump (25);
        p.library->addSource (fxDir, gg::Source::packs);
        pump (300);
        for (int i = 0; i < 800 && p.library->isScanning(); ++i) pump (25);
        // (the library's own "is it an effect" rule on these: everything here should be FX)
        juce::StringArray notFx;
        for (const auto& si : *p.library->getSounds())
            if (si.path.startsWith (fxDir.getFullPathName()) && si.cat != gg::Cat::fx) notFx.add (juce::File (si.path).getFileName() + " (" + gg::catName (si.cat) + ")");
        // FX in your 90s boom bap song
        p.applyDescription ("90s boom bap, 90 BPM");
        p.generate (false);
        std::unique_ptr<GrooveGrabberEditor> ed (dynamic_cast<GrooveGrabberEditor*> (p.createEditor()));
        ed->setSize (1440, 900);
        ed->showTab (4);
        auto& fxp = ed->getFxPage();
        p.fxCatalog->waitUntilDone (30000);
        pump (500);
        ed->refreshAll();
        pump (300);
        save (*ed, outDir.getChildFile ("fx.png"));
        const int fxCount = fxp.countOf (-1);
        expect (fxCount == 18 && notFx.isEmpty(), "FX: the pack's 16 effects and the library's 2 in the FX tab (" + juce::String (fxCount) + ")"
                + (notFx.isEmpty() ? juce::String() : ", not FX: " + notFx.joinIntoString (", ")));
        using T = gg::fx::Type;
        // (the test library has two risers of its own: "Riser Up" and the unnamed "Sound 10")
        const bool kinds = fxp.countOf ((int) T::riser) == 5 && fxp.countOf ((int) T::impact) == 2 && fxp.countOf ((int) T::tapeStop) == 2
                           && fxp.countOf ((int) T::reverseCymbal) == 1 && fxp.countOf ((int) T::scratch) == 1 && fxp.countOf ((int) T::crackle) == 1;
        if (! kinds)
            for (const auto& si : *p.library->getSounds())
                if (si.cat == gg::Cat::fx) std::cout << "    " << si.fileName() << ": " << gg::fx::typeName (p.fxCatalog->get (si).type) << std::endl;
        expect (kinds, "FX: sorted by kind, the unnamed ones by their sound (risers " + juce::String (fxp.countOf ((int) T::riser))
                + ", impacts " + juce::String (fxp.countOf ((int) T::impact)) + ", tape stops " + juce::String (fxp.countOf ((int) T::tapeStop)) + ")");
        // the kind picked, then one effect: its detail, its fit for the song
        fxp.showType ((int) T::scratch);
        pump (100);
        fxp.selectRow (0);
        pump (600);
        save (*ed, outDir.getChildFile ("fx-scratch.png"));
        expect (fxp.getNumShown() == 1 && fxp.fitTextOf (0).startsWith ("Great fit for Hip-Hop"), "FX: a scratch is a great fit for 90s hip-hop (" + fxp.fitTextOf (0) + ")");
        fxp.showType ((int) T::riser);
        fxp.setFitsFirst (true);
        pump (100);
        fxp.selectRow (0);
        pump (600);
        save (*ed, outDir.getChildFile ("fx-riser.png"));
        expect (fxp.fitTextOf (0).startsWith ("Unusual") || fxp.fitTextOf (0).startsWith ("Fits"), "FX: a riser is unusual in 90s boom bap (" + fxp.fitTextOf (0) + ")");
        // HEAR IT IN TIME: the groove with the riser on top, ending on a downbeat
        {
            juce::AudioBuffer<float> buf (2, 512);
            juce::MidiBuffer none;
            fxp.hearInTime();
            bool heard = false;
            for (int i = 0; i < 200 && ! heard; ++i)
            {
                pump (20);
                buf.clear();
                p.processBlock (buf, none);
                heard = buf.getMagnitude (0, buf.getNumSamples()) > 0.0005f;
            }
            pump (300);
            save (*ed, outDir.getChildFile ("fx-intime.png"));
            expect (heard && fxp.getSelectedType() == T::riser, "FX: HEAR IT IN TIME plays the riser over the groove");
            fxp.hearInTime();      // (stop)
        }
        // ---- the Song FX bank: ADD TO SONG FX puts it on every kit, PUT ON THIS KIT on the one you're on ----
        {
            using S = gg::Slot;
            fxp.showType ((int) T::impact);
            fxp.selectRow (0);
            pump (200);
            const auto impact = fxp.getSelectedPath();
            fxp.addToSongFx();
            pump (300);
            bool everyKit = p.songFx[0].path == impact && ! p.kits.empty();
            for (auto& k : p.kits) everyKit = everyKit && k[S::sfx1].path == impact;
            save (*ed, outDir.getChildFile ("fx-added.png"));
            fxp.showType ((int) T::riser);
            fxp.selectRow (0);
            pump (200);
            const auto riser = fxp.getSelectedPath();
            const auto free = p.freeKitFx();
            fxp.putOnKit();
            pump (300);
            const bool onKit = free != S::count && (*p.getActiveKit())[free].path == riser && p.songFx[1].isEmpty()
                               && (p.kits.size() < 2 || p.kits[(size_t) (p.activeKit == 0 ? 1 : 0)][free].path != riser);
            expect (everyKit && onKit, "Song FX: ADD TO SONG FX is on every kit's Song FX 1 (note 69), PUT ON THIS KIT only on this kit's FX pad");
            // GENERATE and REGENERATE keep the song's FX; a knob turned on a Song FX pad reaches every kit
            p.generate (false);
            p.regenerateKit (0, false);
            pump (400);
            bool kept = true;
            for (auto& k : p.kits) kept = kept && k[S::sfx1].path == impact;
            p.kits[(size_t) p.activeKit][S::sfx1].gainDb = -6.0f;
            p.kitChanged (p.activeKit);
            bool shaped = std::abs (p.songFx[0].gainDb + 6.0f) < 0.01f;
            for (auto& k : p.kits) shaped = shaped && std::abs (k[S::sfx1].gainDb + 6.0f) < 0.01f;
            // a pad press on note 69 plays it
            {
                juce::AudioBuffer<float> buf (2, 512);
                juce::MidiBuffer midi;
                pump (500);
                const auto before = p.player.getPadFlash (33);
                midi.addEvent (juce::MidiMessage::noteOn (1, 69, (juce::uint8) 110), 0);
                buf.clear();
                p.processBlock (buf, midi);
                shaped = shaped && p.player.getPadFlash (33) != before;
            }
            expect (kept && shaped, "Song FX: kept through GENERATE and REGENERATE, its knobs reach every kit, note 69 plays it");
            // with the song: saved and opened again
            juce::MemoryBlock state;
            p.getStateInformation (state);
            {
                GrooveGrabberProcessor q;
                q.setStateInformation (state.getData(), (int) state.getSize());
                pump (300);
                expect (q.songFx[0].path == impact && ! q.kits.empty() && q.kits[0][S::sfx1].path == impact && std::abs (q.songFx[0].gainDb + 6.0f) < 0.01f,
                        "Song FX: saved with the song, and back when it opens");
            }
            // SAUCE: BLANK has a row for it
            ed->showTab (3);
            ed->getSauce().openGroove ("blank");
            pump (300);
            int filled = 0;
            if (auto* k = p.getActiveKit())
            {
                for (auto sl : k->shownSlots()) filled += (*k)[sl].isEmpty() ? 0 : 1;
                filled += k->bankUsed() > 0 ? 1 : 0;
            }
            save (*ed, outDir.getChildFile ("sauce-songfx.png"));
            expect (ed->getSauce().getGrid().numLanes() == filled, "Song FX: SAUCE's BLANK has a row for it (" + juce::String (ed->getSauce().getGrid().numLanes()) + " rows)");
            // the bank holds 8 whatever the size: a 17-sound kit plays the first 4, the rest wait
            p.options.kitSize = 32;
            p.generate (false);
            for (int i = 1; i < 8; ++i) p.setSongFx (i, riser);
            const bool eight = p.kits[0].bankUsed() == 8 && p.songFxWaiting() == 0;
            p.options.kitSize = 17;
            p.generate (false);
            pump (400);
            ed->showTab (0);
            ed->refreshAll();
            pump (400);
            save (*ed, outDir.getChildFile ("build-songfx.png"));
            expect (eight && p.songFxPads() == 4 && p.songFxWaiting() == 4 && p.kits[0].bankUsed() == 4 && p.kits[0][S::sfx5].isEmpty()
                    && p.songFx[7].path == riser, "Song FX: a 32-sound kit plays all 8; a 17-sound kit the first 4, with 4 waiting (kept)");
            // REMOVE FROM SONG FX
            ed->showTab (4);
            fxp.showType ((int) T::impact);
            fxp.selectRow (0);
            pump (200);
            fxp.addToSongFx();        // (it's there: REMOVE)
            pump (200);
            expect (p.songFx[0].isEmpty() && p.kits[0][S::sfx1].isEmpty(), "Song FX: REMOVE FROM SONG FX takes it off every kit");
            fxp.addToSongFx();
            pump (300);
        }
        // ---- FIT: a riser made 2 bars at the song's tempo ends on the bar line (the pad, the drag file); a pitched
        // effect tuned to the key, noise left alone ----
        {
            using S = gg::Slot;
            for (int i = 0; i < gg::numBankSlots; ++i) p.setSongFx (i, {});
            fxp.showType ((int) T::riser);
            fxp.selectRow (0);
            pump (200);
            const auto riser = fxp.getSelectedPath();
            fxp.setFitBars (2);
            pump (200);
            save (*ed, outDir.getChildFile ("fx-fit.png"));
            const double bpm = p.songBpm(), twoBars = 2 * 240.0 / bpm;
            // the drag file: its end on the bar line, named with its fit
            const auto file = p.fxFileToDrag (riser, T::riser, 2);
            bool dragOk = false;
            {
                juce::AudioFormatManager fm;
                fm.registerBasicFormats();
                if (std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (file)); r != nullptr)
                {
                    juce::AudioBuffer<float> b ((int) r->numChannels, (int) r->lengthInSamples);
                    r->read (&b, 0, (int) r->lengthInSamples, 0, true, true);
                    const double end = gg::render::anchorSample (b, 0) / r->sampleRate;
                    dragOk = std::abs (end - twoBars) < 0.02 * twoBars && file != juce::File (riser);
                    if (! dragOk) std::cout << "    (drag file ends at " << end << " s, 2 bars = " << twoBars << " s)" << std::endl;
                }
            }
            expect (dragOk && file.getFileName().contains ("2 bars at " + juce::String (bpm, 0) + " BPM"),
                    "FIT: DRAG gives a file of the riser 2 bars long at the song's tempo, ending on the bar line (" + file.getFileName() + ")");
            expect (p.fxFileToDrag (riser, T::riser, 0) == juce::File (riser), "FIT: as it is (and nothing to tune), DRAG gives the original file");
            // ADD TO SONG FX with FIT: the pad plays it 2 bars long, its end on the bar line
            fxp.addToSongFx();
            pump (300);
            const bool stored = p.songFx[0].path == riser && p.songFx[0].fitBars == 2 && p.songFx[0].fitAnchor == 0 && p.songFx[0].fitStretch
                                && p.kits[0][S::sfx1].fitBars == 2;
            bool padOk = false;
            for (int i = 0; i < 100 && ! padOk; ++i)
            {
                pump (50);
                if (auto pk = p.getPlayable (p.activeKit))
                {
                    const auto& pad = pk->pads[(size_t) (gg::firstBankNote - gg::firstPadNote)];
                    const double sr = p.player.getSampleRate() > 0 ? p.player.getSampleRate() : 44100.0;
                    const double kb = p.kits[(size_t) p.activeKit].bpm, want = 2 * 240.0 / kb;
                    padOk = pad != nullptr && std::abs (gg::render::anchorSample (*pad, 0) / sr - want) < 0.02 * want;
                }
            }
            expect (stored && padOk, "FIT: ADD TO SONG FX keeps the FIT; Song FX 1 plays the riser 2 bars long, ending on the bar line");
            // a new tempo: fit again
            {
                const double oldBpm = p.options.bpm;
                p.setBpm (120.0);
                bool refit = false;
                for (int i = 0; i < 100 && ! refit; ++i)
                {
                    pump (50);
                    if (auto pk = p.getPlayable (p.activeKit))
                    {
                        const auto& pad = pk->pads[(size_t) (gg::firstBankNote - gg::firstPadNote)];
                        const double sr = p.player.getSampleRate() > 0 ? p.player.getSampleRate() : 44100.0;
                        refit = pad != nullptr && std::abs (gg::render::anchorSample (*pad, 0) / sr - 4.0) < 0.08;    // 2 bars at 120 = 4 s
                    }
                }
                expect (refit, "FIT: a new BPM fits the pad again (2 bars at 120 BPM: 4 s)");
                p.setBpm (oldBpm);
                pump (300);
            }
            // saved with the song
            {
                juce::MemoryBlock state;
                p.getStateInformation (state);
                GrooveGrabberProcessor q;
                q.setStateInformation (state.getData(), (int) state.getSize());
                pump (300);
                expect (q.songFx[0].fitBars == 2 && q.songFx[0].fitAnchor == 0, "FIT: saved with the song");
            }
            // BUILD's pad editor shows it
            ed->showTab (0);
            p.selectedSlot = S::sfx1;
            ed->refreshAll();
            pump (500);
            save (*ed, outDir.getChildFile ("build-fxfit.png"));

            // tuned to the key: the air horn (B flat) moves to A minor's nearest note; the riser and the laser (a slide) stay
            juce::String horn, laser;
            for (const auto& si : *p.library->getSounds())
            {
                if (si.fileName().startsWith ("Air Horn")) horn = si.path;
                if (si.fileName().startsWith ("Laser 3")) laser = si.path;
            }
            p.options.tuneToKey = true;
            p.setKey (21);       // A minor
            p.setSongFx (1, horn);
            pump (300);
            const float inAm = p.fxTuneFor (horn);
            const bool tuned = std::abs (std::abs (inAm) - 1.0f) < 0.15f && std::abs (p.songFx[1].autoTune - inAm) < 0.001f
                               && p.fxTuneFor (riser) == 0.0f && p.fxTuneFor (laser) == 0.0f;
            p.setKey (10);       // B flat major: it's in the key already
            pump (200);
            const bool retuned = std::abs (p.fxTuneFor (horn)) < 0.15f && std::abs (p.songFx[1].autoTune - p.fxTuneFor (horn)) < 0.001f
                                 && std::abs (p.kits[0][S::sfx2].autoTune - p.songFx[1].autoTune) < 0.001f;
            expect (tuned && retuned, "Key: the air horn tuned " + juce::String (inAm, 2) + " st to A minor, none in B flat major (retuned with the key); "
                    "the riser (noise) and the laser (a slide) left alone");
            p.setKey (21);
            ed->showTab (4);
            fxp.showType ((int) T::horn);
            fxp.selectRow (0);
            pump (500);
            save (*ed, outDir.getChildFile ("fx-tuned.png"));
            const auto drag = p.fxFileToDrag (horn, T::horn, 0);
            expect (drag != juce::File (horn) && drag.getFileName().contains ("st to Am"), "Key: DRAG gives the horn tuned to the key (" + drag.getFileName() + ")");
            for (int i = 0; i < gg::numBankSlots; ++i) p.setSongFx (i, {});
            p.setKey (-1);
            pump (200);
        }
        // light
        p.getSettings().setLightTheme (true);
        ed.reset();
        ed.reset (dynamic_cast<GrooveGrabberEditor*> (p.createEditor()));
        ed->setSize (1440, 900);
        ed->showTab (4);
        pump (400);
        ed->getFxPage().showType ((int) T::impact);
        ed->getFxPage().selectRow (0);
        pump (500);
        save (*ed, outDir.getChildFile ("fx-light.png"));
        p.getSettings().setLightTheme (false);
        ed.reset();
        // a small window: everything still fits
        ed.reset (dynamic_cast<GrooveGrabberEditor*> (p.createEditor()));
        ed->setSize (1180, 780);
        ed->showTab (4);
        pump (400);
        ed->getFxPage().selectRow (0);
        pump (400);
        save (*ed, outDir.getChildFile ("fx-small.png"));
        ed.reset();
        p.library->removeSource ((int) p.library->getSources().size() - 1);
        pump (300);
    }
    return failures;
}
