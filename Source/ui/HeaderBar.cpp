#include "HeaderBar.h"
#include "core/SongAnalysis.h"
#include "core/Settings.h"
#include "GGBinaryData.h"
#include "../StandaloneBridge.h"

namespace ggui
{
    //==============================================================================
    DragNumber::DragNumber()
    {
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        editor.setEditable (false, true, false);
        editor.setJustificationType (juce::Justification::centred);
        editor.onTextChange = [this]
        {
            const double v = editor.getText().getDoubleValue();
            if (v >= 40 && v <= 250 && onChange) onChange (v);
            editor.setVisible (false);
        };
        editor.onEditorHide = [this] { editor.setVisible (false); };
        addChildComponent (editor);
        setTooltip ("Song tempo: drag up / down, scroll, or double-click to type");
    }

    void DragNumber::resized()   { editor.setBounds (getLocalBounds()); }

    void DragNumber::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (p.sunken);
        g.fillRoundedRectangle (r, 7.0f);
        g.setColour (isMouseOverOrDragging() ? p.blue : p.line);
        g.drawRoundedRectangle (r, 7.0f, 1.0f);
        if (! editor.isVisible())
        {
            g.setColour (p.text);
            g.setFont (uiFont (21.0f));
            g.drawText (juce::String (value, std::abs (value - std::round (value)) > 0.01 ? 1 : 0), r, juce::Justification::centred);
        }
    }

    void DragNumber::mouseDown (const juce::MouseEvent&)    { dragStartValue = value; }

    void DragNumber::mouseDrag (const juce::MouseEvent& e)
    {
        const double v = juce::jlimit (40.0, 250.0, std::round (dragStartValue - e.getDistanceFromDragStartY() * 0.25));
        if (std::abs (v - value) > 0.001 && onChange) onChange (v);
    }

    void DragNumber::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
    {
        const double v = juce::jlimit (40.0, 250.0, std::round (value + (w.deltaY > 0 ? 1 : -1)));
        if (onChange) onChange (v);
    }

    void DragNumber::mouseDoubleClick (const juce::MouseEvent&)
    {
        editor.setColour (juce::Label::textColourId, pal().text);
        editor.setColour (juce::TextEditor::backgroundColourId, pal().sunken);
        editor.setColour (juce::TextEditor::textColourId, pal().text);
        editor.setFont (headFont (15.0f));
        editor.setText (juce::String (value, 0), juce::dontSendNotification);
        editor.setVisible (true);
        editor.showEditor();
    }

    //==============================================================================
    HeaderBar::HeaderBar (GrooveGrabberProcessor& p) : proc (p)
    {
        const char* names[] = { "BUILD", "LIBRARY", "MY KITS", "SAUCE", "FX" };
        for (int i = 0; i < 5; ++i)
        {
            auto* b = tabs.add (new juce::TextButton (names[i]));
            b->getProperties().set ("style", "tab");
            b->onClick = [this, i] { setTab (i); if (onTab) onTab (i); };
            addAndMakeVisible (b);
        }
        tabs[0]->setTooltip ("Describe the song, generate and edit kits");
        tabs[1]->setTooltip ("Your sound folders, scanning, and every analysed sound");
        tabs[2]->setTooltip ("Kits you saved, and recent ones");
        tabs[3]->setTooltip ("How the drums go in your genre, style and decade: patterns to play and drag into your DAW");
        tabs[4]->setTooltip ("Your effects by kind (risers, impacts, sweeps, scratches...): where each fits, and how it sounds in time");

        key.addItem ("No key", 1);
        for (int k = 0; k < 24; ++k)
        {
            if (k == 0) key.addSectionHeading ("Minor keys");                // (first: more common in these genres)
            if (k == 12) key.addSectionHeading ("Major keys");
            key.addItem (gg::keyName (k < 12 ? k + 12 : k - 12), k + 2);   // black keys by both names: "C#/Db Minor"
        }
        key.onChange = [this]
        {
            const int id = key.getSelectedId();
            if (id <= 1) { proc.setKey (-1); return; }
            const int idx = id - 2;
            proc.setKey (idx < 12 ? idx + 12 : idx - 12);
        };
        key.setTooltip ("The song's key: the kick, 808 and toms are tuned to it");
        addAndMakeVisible (key);

        bpm.onChange = [this] (double v) { proc.setBpm (v); };
        addAndMakeVisible (bpm);

        importSong.setLabel ("IMPORT SONG");
        importSong.setTooltip ("Import a song: a bounce or rough mix (its key and tempo), a MIDI file from your DAW (its key, tempo "
                               "and drums), or a song from Song Savant or Key Compass. Or drop the file here.");
        importSong.onClick = [this] { showImportMenu(); };
        addAndMakeVisible (importSong);

        theme.setTooltip ("Light / dark (or click the logo)");
        theme.onClick = [this] { toggleTheme(); };
        addAndMakeVisible (theme);
        help.setTooltip ("The manual (F1)");
        help.onClick = [this] { if (onHelp) onHelp (0); };
        addAndMakeVisible (help);
        cloud.onClick = [this] { if (onCloud) onCloud(); };
        addAndMakeVisible (cloud);
        gear.setTooltip ("Settings: audio / MIDI (app), export format and folder, the manual, About");
        gear.onClick = [this] { showSettingsMenu(); };
        addAndMakeVisible (gear);
        setTab (0);
    }

    void HeaderBar::toggleTheme()
    {
        proc.getSettings().setLightTheme (! isLight());
        setLight (! isLight());
        if (onThemeChanged) onThemeChanged();
    }

    void HeaderBar::mouseUp (const juce::MouseEvent& e)
    {
        if (e.mouseWasClicked() && logoArea.contains (e.getPosition())) toggleTheme();
    }

    void HeaderBar::mouseMove (const juce::MouseEvent& e)
    {
        setMouseCursor (logoArea.contains (e.getPosition()) ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }

    void HeaderBar::setTab (int t)
    {
        tab = t;
        for (int i = 0; i < tabs.size(); ++i) tabs[i]->setToggleState (i == t, juce::dontSendNotification);
    }

    void HeaderBar::refresh()
    {
        const int k = proc.options.key;
        key.setSelectedId (k < 0 ? 1 : (k >= 12 ? k - 12 + 2 : k + 12 + 2), juce::dontSendNotification);
        bpm.setValue (proc.options.bpm > 0 ? proc.options.bpm : proc.player.getTempo());
        theme.setIcon (isLight() ? Icon::moon : Icon::sun);
        importSong.setAccent (pal().blue);
        // the cloud: lit when it's on here; amber while something changed on both computers waits for you
        const auto cs = ga::loadSettings();
        const bool clashing = cs.isOn() && ! proc.cloud->clashes().empty();
        cloud.setFilled (cs.isOn());
        cloud.setAccent (clashing ? pal().amber : pal().blue);
        cloud.setTooltip (! cs.isOn() ? juce::String ("Work away from home: your kits, grooves and sounds on your laptop too (off)")
                          : clashing ? juce::String ("Cloud: something changed on both computers. Click to choose which to keep.")
                          : cs.role == ga::Role::home ? juce::String ("Cloud: on (this is the home computer)")
                                                      : juce::String ("Cloud: on (this is the laptop)"));
        repaint();
    }

    void HeaderBar::resized()
    {
        auto r = getLocalBounds().reduced (14, 9);
        const bool narrow = getWidth() < 1400;

        // the logo: the badge nearly as tall as the bar (above the brand line), and only as wide as GROOVE needs
        const int badge = narrow ? 76 : 80;
        titleH = narrow ? 44.0f : 46.0f;
        grabberH = narrow ? 19.0f : 20.0f;
        const float grooveW = juce::GlyphArrangement::getStringWidth (titleFont (titleH).withExtraKerningFactor (0.04f), "GROOVE");
        logoArea = { 14, (getHeight() - 2 - badge) / 2, badge + 14 + (int) std::ceil (grooveW) + 8, badge };
        r.setLeft (logoArea.getRight() + (narrow ? 6 : 14));

        // the tabs, each as wide as its name: shown BUILD, SAUCE, FX, MY KITS, LIBRARY; each keeps its page's
        // number (0 BUILD, 1 LIBRARY, 2 MY KITS, 3 SAUCE, 4 FX)
        // (they get a little smaller when the window is too narrow for them and the controls on the right)
        const int controlsW = 46 * 4 + 4 * 3 + 10 + (narrow ? 46 : 158) + 10 + 64 + 36 + 6 + (narrow ? 124 : 140) + 34 + 8;
        const int room = r.getWidth() - controlsW;
        float textH = narrow ? 16.0f : 17.0f;
        int pad = narrow ? 26 : 32;
        auto widthOf = [this] (float h, int padding)
        {
            const auto f = headFont (h).withExtraKerningFactor (0.1f);
            int w = 0;
            for (const int page : tabOrder)
                w += (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, tabs[page]->getButtonText())) + padding;
            return w;
        };
        while (widthOf (textH, pad) > room && (pad > 14 || textH > 13.0f))
        {
            if (pad > 14) pad -= 2;
            else textH -= 0.5f;
        }
        const auto tabFont = headFont (textH).withExtraKerningFactor (0.1f);
        auto tabRow = r.withSizeKeepingCentre (r.getWidth(), 44);
        for (const int page : tabOrder)
        {
            auto* t = tabs[page];
            t->getProperties().set ("textH", textH);
            const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (tabFont, t->getButtonText())) + pad;
            t->setBounds (tabRow.removeFromLeft (w).reduced (2, 2));
        }
        r = r.withLeft (tabRow.getX());

        // right to left: light / dark, settings, IMPORT SONG, BPM, key
        auto row = r.withSizeKeepingCentre (r.getWidth(), 46);
        theme.setBounds (row.removeFromRight (46));
        row.removeFromRight (4);
        gear.setBounds (row.removeFromRight (46));
        row.removeFromRight (4);
        help.setBounds (row.removeFromRight (46));
        row.removeFromRight (4);
        cloud.setBounds (row.removeFromRight (46));
        row.removeFromRight (10);
        importSong.setLabel (narrow ? juce::String() : juce::String ("IMPORT SONG"));
        importSong.setBounds (row.removeFromRight (narrow ? 46 : 158).reduced (0, 3));
        r = row;
        r.removeFromRight (10);
        bpm.setBounds (r.removeFromRight (64).reduced (0, 3));
        bpmLabel = r.removeFromRight (36);
        r.removeFromRight (6);
        key.setBounds (r.removeFromRight (narrow ? 124 : 140).reduced (0, 3));
        keyLabel = r.removeFromRight (34);
    }

    void HeaderBar::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        auto bounds = getLocalBounds().toFloat();
        juce::ColourGradient bg (p.light ? juce::Colours::white : juce::Colour (0xff0b0e16), 0, 0,
                                 p.light ? p.bg.brighter (0.02f) : juce::Colour (0xff06070b), 0, bounds.getBottom(), false);
        g.setGradientFill (bg);
        g.fillRect (bounds);
        // the brand line under the bar
        g.setGradientFill (brandGradient (bounds, p.light ? 0.9f : 1.0f));
        g.fillRect (bounds.removeFromBottom (2.0f));

        // logo: the claw badge + GROOVE GRABBER
        auto la = logoArea;
        auto badge = la.removeFromLeft (la.getHeight()).toFloat();
        {
            // the badge has its own glowing rounded border and clear corners: drawn as it is
            juce::Graphics::ScopedSaveState s (g);
            g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            g.drawImage (badgeImage(), badge, juce::RectanglePlacement::centred);
        }
        la.removeFromLeft (14);
        // GROOVE over GRABBER, the pair centred on the badge (Orbitron's capitals are 0.574 of its font height)
        const float grooveCap = titleH * 0.574f, grabberCap = grabberH * 0.574f, gap = titleH * 0.24f;
        const float grooveBase = (float) la.getY() + ((float) la.getHeight() - (grooveCap + gap + grabberCap)) * 0.5f + grooveCap;
        const float grabberBase = grooveBase + gap + grabberCap;
        {
            const auto font = titleFont (titleH).withExtraKerningFactor (0.04f);
            juce::GlyphArrangement ga;
            ga.addLineOfText (font, "GROOVE", (float) la.getX(), grooveBase);
            juce::Path text;
            ga.createPath (text);
            const auto tb = text.getBounds();
            juce::ColourGradient chrome (p.light ? juce::Colour (0xff3a4052) : juce::Colour (0xffffffff), 0, tb.getY(),
                                         p.light ? juce::Colour (0xff10131c) : juce::Colour (0xff8e9ab3), 0, tb.getBottom(), false);
            chrome.addColour (0.5, p.light ? juce::Colour (0xff6d7590) : juce::Colour (0xffdfe6f3));
            chrome.addColour (0.56, p.light ? juce::Colour (0xff1a1e2a) : juce::Colour (0xff6c7790));
            if (! p.light)
            {
                g.setColour (p.blue.withAlpha (0.25f));
                g.strokePath (text, juce::PathStrokeType (2.5f));
            }
            g.setGradientFill (chrome);
            g.fillPath (text);
        }
        g.setColour (p.orange);
        g.setFont (headFont (grabberH).withExtraKerningFactor (0.7f));
        g.drawSingleLineText ("GRABBER", la.getX() + 3, juce::roundToInt (grabberBase));

        g.setColour (p.dim);
        g.setFont (headFont (10.0f).withExtraKerningFactor (0.12f));
        g.drawText ("KEY", keyLabel, juce::Justification::centredRight);
        g.drawText ("BPM", bpmLabel, juce::Justification::centredRight);
    }

    //==============================================================================
    bool HeaderBar::isInterestedInFileDrag (const juce::StringArray& files)
    {
        return files.size() == 1 && gg::canImport (juce::File (files[0]));
    }

    void HeaderBar::filesDropped (const juce::StringArray& files, int, int)
    {
        dropHover = false;
        repaint();
        if (files.size() == 1) proc.importSongFile (juce::File (files[0]));
    }

    void HeaderBar::paintOverChildren (juce::Graphics& g)
    {
        if (! dropHover) return;
        g.setColour (pal().orange);
        g.drawRoundedRectangle (importSong.getBounds().toFloat().expanded (3.0f), 9.0f, 2.0f);
    }

    void HeaderBar::showImportMenu()
    {
        juce::PopupMenu m;
        m.addSectionHeader ("IMPORT A SONG");
        m.addItem (1, "Song file...   (a bounce, a MIDI file, a Song Savant or Key Compass song)");
        // the plug-in: the DAW's own tempo (DAWs don't tell plug-ins the key)
        const double daw = proc.dawBpm();
        if (! gg::standalone::isStandalone() && daw > 0)
            m.addItem (2, "Use my DAW's tempo (" + juce::String (daw, std::abs (daw - std::round (daw)) < 0.05 ? 0 : 1) + " BPM)",
                       std::abs (daw - proc.songBpm()) > 0.05);

        // songs Song Savant sent: genre, style, key and tempo, and four kits built for them (only when there are some)
        const auto ssSongs = gg::listSongSavantSongs (gg::paths::songSavantSongs(), 8);
        if (! ssSongs.empty())
        {
            m.addSeparator();
            m.addSectionHeader ("FROM SONG SAVANT");
            for (size_t i = 0; i < ssSongs.size(); ++i)
            {
                const auto& s = ssSongs[i];
                const auto sum = s.summary();
                m.addItem (200 + (int) i, s.name + (sum.isNotEmpty() ? "    " + sum : juce::String()));
            }
        }
        // Key Compass's songs (only when its songs folder is on this computer)
        const auto folder = proc.getSettings().getKeyCompassDir();
        const auto kcSongs = folder.isDirectory() ? gg::listKeyCompassSongs (folder, 12) : std::vector<gg::KeyCompassSong>();
        if (folder.isDirectory())
        {
            m.addSeparator();
            m.addSectionHeader ("FROM KEY COMPASS");
            if (kcSongs.empty()) m.addItem (-1, "No songs in Key Compass's My Songs yet", false);
            for (size_t i = 0; i < kcSongs.size(); ++i)
            {
                const auto& s = kcSongs[i];
                juce::String text = s.name + "    " + (s.key >= 0 ? gg::keyName (s.key) : juce::String ("no key"));
                if (s.bpm > 0) text << "  -  " << juce::String (s.bpm, 0) << " BPM";
                m.addItem (300 + (int) i, text);
            }
            m.addItem (101, "Choose the Key Compass songs folder...");
        }

        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&importSong),
                         [this, kcSongs, ssSongs, daw, safe = juce::Component::SafePointer<HeaderBar> (this)] (int r)
        {
            if (safe == nullptr || r <= 0) return;
            // a song picked from a list: the menu showed what it sets, so it's used at once
            if (r >= 200 && r < 200 + (int) ssSongs.size())
            {
                proc.offerImport (gg::songFromSongSavant (ssSongs[(size_t) r - 200]));
                proc.useImport();
                return;
            }
            if (r >= 300 && r < 300 + (int) kcSongs.size())
            {
                proc.offerImport (gg::songFromKeyCompass (kcSongs[(size_t) r - 300]));
                proc.useImport();
                return;
            }
            if (r == 2 && daw > 0)
            {
                proc.setBpm (daw);
                return;
            }
            if (r == 1)
            {
                chooser = std::make_unique<juce::FileChooser> ("Import a song: a bounce, a MIDI file, or a Song Savant or Key Compass song",
                                                               juce::File(), gg::importPatterns());
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this, safe] (const juce::FileChooser& fc)
                {
                    if (safe != nullptr && fc.getResult() != juce::File()) proc.importSongFile (fc.getResult());
                });
            }
            if (r == 101)
            {
                chooser = std::make_unique<juce::FileChooser> ("Key Compass's songs folder", proc.getSettings().getKeyCompassDir());
                chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this, safe] (const juce::FileChooser& fc)
                {
                    if (safe != nullptr && fc.getResult().isDirectory()) proc.getSettings().setKeyCompassDir (fc.getResult());
                });
            }
        });
    }

    void HeaderBar::showSettingsMenu()
    {
        auto& s = proc.getSettings();
        juce::PopupMenu m;
        if (gg::standalone::isStandalone())
        {
            m.addItem (10, "Audio / MIDI settings...");
            m.addSeparator();
        }
        m.addSectionHeader ("EXPORT");
        m.addItem (1, "Export folder: " + s.getExportDir().getFullPathName());
        m.addItem (2, "24-bit WAV", true, s.getExportBitDepth() == 24);
        m.addItem (3, "16-bit WAV (MPC and older samplers)", true, s.getExportBitDepth() == 16);
        m.addItem (4, "44.1 kHz", true, s.getExportSampleRate() < 46000);
        m.addItem (5, "48 kHz", true, s.getExportSampleRate() > 46000);
        m.addSeparator();
        m.addItem (6, "Open the Groove Grabber folder");
        m.addSeparator();
        m.addItem (8, "Manual (F1)");
        m.addItem (7, "About Groove Grabber " GG_VERSION);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&gear), [this, safe = juce::Component::SafePointer<HeaderBar> (this)] (int r)
        {
            if (safe == nullptr) return;
            auto& st = proc.getSettings();
            switch (r)
            {
                case 1:
                    chooser = std::make_unique<juce::FileChooser> ("Where exported kits go", st.getExportDir());
                    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this, safe] (const juce::FileChooser& fc)
                    {
                        if (safe != nullptr && fc.getResult().isDirectory()) proc.getSettings().setExportDir (fc.getResult());
                    });
                    break;
                case 2: st.setExportBitDepth (24); break;
                case 3: st.setExportBitDepth (16); break;
                case 4: st.setExportSampleRate (44100.0); break;
                case 5: st.setExportSampleRate (48000.0); break;
                case 6: gg::paths::documentsDir().revealToUser(); break;
                case 10: gg::standalone::showAudioSettings(); break;
                // inside the window, not a separate system dialog (one of those froze the app on Windows)
                case 7: if (onHelp) onHelp (1); break;
                case 8: if (onHelp) onHelp (0); break;
                default: break;
            }
        });
    }
}
