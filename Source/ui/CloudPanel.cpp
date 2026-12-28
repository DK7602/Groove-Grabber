#include "CloudPanel.h"
#include "../core/MyGrooves.h"
#include <set>

namespace ggui
{
    namespace
    {
        juce::String ago (juce::int64 ms)
        {
            if (ms <= 0) return "not yet";
            const auto mins = (juce::Time::currentTimeMillis() - ms) / 60000;
            if (mins < 1) return "just now";
            if (mins < 60) return juce::String (mins) + (mins == 1 ? " minute ago" : " minutes ago");
            if (mins < 60 * 24) return juce::String (mins / 60) + (mins / 60 == 1 ? " hour ago" : " hours ago");
            return juce::Time (ms).formatted ("%b %d");
        }

        juce::String withCommas (int n)
        {
            auto s = juce::String (n);
            for (int i = s.length() - 3; i > 0; i -= 3) s = s.substring (0, i) + "," + s.substring (i);
            return s;
        }

        void style (juce::TextButton& b, const char* s, juce::Colour accent = {})
        {
            b.getProperties().set ("style", s);
            if (! accent.isTransparent()) b.getProperties().set ("accent", accent.toString());
        }
    }

    CloudPanel::CloudPanel (GrooveGrabberProcessor& p) : proc (p), link (*p.cloud)
    {
        setWantsKeyboardFocus (true);
        for (auto* b : { &homeBtn, &joinBtn, &syncBtn, &keepMineBtn }) style (*b, "accent", pal().blue);
        for (auto* b : { &laptopBtn, &codeBtn, &roleBtn, &offBtn, &closeBtn, &keepTheirsBtn, &keepBothBtn }) style (*b, "ghost");
        homeBtn.onClick = [this] { startHome(); };
        laptopBtn.onClick = [this] { typingCode = true; message.clear(); refresh(); codeBox.grabKeyboardFocus(); };
        joinBtn.onClick = [this] { startJoin(); };
        codeBtn.onClick = [this] { codeShown = ! codeShown; refresh(); };
        syncBtn.onClick = [this]
        {
            syncAskedAt = juce::Time::currentTimeMillis();
            link.syncNow();
            message = "Syncing...";
            refresh();
        };
        roleBtn.onClick = [this]
        {
            link.setRole (gg::cloud::Link::isHome() ? ga::Role::away : ga::Role::home);
            message = gg::cloud::Link::isHome() ? "This is your home computer now: it sends what it knows about your sounds."
                                                : "This is your laptop now: kits are picked from your home computer's sounds.";
            proc.startCloud();
            changed();
            refresh();
        };
        offBtn.onClick = [this]
        {
            if (! offArmed) { offArmed = true; message = "Click again to stop syncing on this computer (the cloud keeps everything)."; refresh(); return; }
            offArmed = false;
            link.turnOff();
            codeShown = typingCode = false;
            message = "The cloud is off on this computer. Your kits and grooves here and in the cloud are kept.";
            changed();
            refresh();
        };
        closeBtn.onClick = [this] { close(); };
        auto keep = [this] (gg::cloud::Link::Keep k)
        {
            if (clashList.empty()) return;
            const auto c = clashList.front();
            link.keep (c.kind, c.id, k);
            const auto where = c.kind == gg::cloud::kitKind ? juce::String ("Kit Backups") : juce::String ("My Grooves' Backups");
            message = k == gg::cloud::Link::Keep::mine ? "Kept this computer's \"" + c.name + "\"."
                    : k == gg::cloud::Link::Keep::theirs ? "Kept the other computer's \"" + c.name + "\" (yours is in " + where + ")."
                    : "Kept both: yours is now \"" + c.name + " (" + ga::loadSettings().deviceName + ")\".";
            changed();
            refresh();
        };
        keepMineBtn.onClick = [keep] { keep (gg::cloud::Link::Keep::mine); };
        keepTheirsBtn.onClick = [keep] { keep (gg::cloud::Link::Keep::theirs); };
        keepBothBtn.onClick = [keep] { keep (gg::cloud::Link::Keep::both); };
        for (auto* b : { &homeBtn, &laptopBtn, &joinBtn, &codeBtn, &syncBtn, &roleBtn, &offBtn, &closeBtn, &keepMineBtn, &keepTheirsBtn, &keepBothBtn })
            addChildComponent (b);
        codeBox.setFont (uiFont (22.0f));
        codeBox.setJustification (juce::Justification::centred);
        codeBox.setTextToShowWhenEmpty ("ABCD-EFGH-JKLM-NPQR-STUV", pal().dim);
        codeBox.setInputRestrictions (40);
        codeBox.setBorder (juce::BorderSize<int> (4, 10, 4, 10));
        codeBox.onReturnKey = [this] { startJoin(); };
        addChildComponent (codeBox);
        link.addListener (this);
    }

    CloudPanel::~CloudPanel()
    {
        link.removeListener (this);
    }

    void CloudPanel::show()
    {
        message.clear();
        syncAskedAt = 0;
        typingCode = offArmed = codeShown = false;      // (the code works like a password: shown only when asked)
        updateCounts();
        codeBox.setColour (juce::TextEditor::backgroundColourId, pal().sunken);
        setVisible (true);
        toFront (true);
        refresh();
        grabKeyboardFocus();
        startTimer (1000);
    }

    void CloudPanel::close()
    {
        stopTimer();
        typingCode = codeShown = offArmed = false;
        setVisible (false);
    }

    bool CloudPanel::keyPressed (const juce::KeyPress& k)
    {
        if (k == juce::KeyPress::escapeKey) { close(); return true; }
        return false;
    }

    void CloudPanel::mouseDown (const juce::MouseEvent& e)
    {
        if (! card.contains (e.getPosition())) close();      // (a click outside the card)
    }

    void CloudPanel::startHome()
    {
        if (busy) return;
        busy = true;
        message = "Turning it on...";
        refresh();
        juce::Component::SafePointer<CloudPanel> safe (this);
        auto* l = &link;
        juce::Thread::launch ([safe, l]
        {
            juce::String code;
            const auto problem = l->turnOn (ga::Role::home, code);
            juce::MessageManager::callAsync ([safe, problem]
            {
                if (safe == nullptr) return;
                safe->busy = false;
                safe->codeShown = problem.isEmpty();
                safe->message = problem.isEmpty() ? juce::String ("It's on. Your list of sounds, kits and grooves are going up now.") : problem;
                if (problem.isEmpty()) safe->proc.startCloud();
                safe->changed();
                safe->refresh();
            });
        });
    }

    void CloudPanel::startJoin()
    {
        if (busy) return;
        if (ga::normaliseCode (codeBox.getText()).isEmpty())
        {
            message = "The code is 20 letters and numbers (dashes and spaces don't matter). It's on your home computer: CLOUD > SHOW MY CODE.";
            refresh();
            return;
        }
        busy = true;
        message = "Joining...";
        refresh();
        juce::Component::SafePointer<CloudPanel> safe (this);
        auto* l = &link;
        const auto typed = codeBox.getText();
        juce::Thread::launch ([safe, l, typed]
        {
            const auto problem = l->join (typed, ga::Role::away);
            juce::MessageManager::callAsync ([safe, problem]
            {
                if (safe == nullptr) return;
                safe->busy = false;
                if (problem.isEmpty()) { safe->typingCode = false; safe->codeBox.clear(); safe->proc.startCloud(); }
                safe->message = problem.isEmpty() ? juce::String ("Joined. Your kits, grooves and your home computer's list of sounds are coming down now.") : problem;
                safe->changed();
                safe->refresh();
            });
        });
    }

    // What a sync problem means, in plain words
    juce::String CloudPanel::problemText (const juce::String& err)
    {
        if (err == "offline" || err == "server-error") return "Couldn't reach the cloud (no internet?). It keeps trying by itself.";
        if (err == "unknown-code")
            return "The cloud doesn't know this computer's code. Compare it with your home computer's (SHOW MY CODE on both): "
                   "if they differ, TURN OFF HERE and join again with the home computer's code.";
        if (err == "bad-code") return "This computer's code isn't a whole code. TURN OFF HERE and join again with your home computer's code.";
        if (err == "busy") return "Another Groove Grabber on this computer (in your DAW, or the app) is syncing: this one tries again in a moment.";
        if (err == "cloud-full") return "Your cloud is full (8 GB). Nothing new goes up until there's room.";
        if (err.startsWith ("The cloud refused")) return err;
        return "The cloud's answer wasn't what Groove Grabber expected (" + err + "). It tries again every few minutes.";
    }

    juce::String CloudPanel::statusLine() const
    {
        if (! gg::cloud::Link::isOn()) return "Off";
        auto err = link.lastError();
        if (err == "off") err.clear();
        const int waiting = link.waiting();
        const bool neverSynced = link.lastSynced() <= 0;
        if (err == "offline" || err == "server-error")
            return waiting > 0 ? "No internet right now: " + juce::String (waiting) + (waiting == 1 ? " change waits" : " changes wait") + " to go up (it catches up by itself)"
                               : "No internet right now: it catches up by itself";
        if (err.startsWith ("The cloud refused") || err == "cloud-full" || (err.isNotEmpty() && neverSynced)) return problemText (err);
        if (link.isPacking()) return "Packing a kit's sounds for the trip...";
        if (waiting > 0) return juce::String (waiting) + (waiting == 1 ? " change" : " changes") + " going up...";
        if (neverSynced) return "Syncing for the first time...";
        return "Up to date (synced " + ago (link.lastSynced()) + ")";
    }

    void CloudPanel::updateCounts()
    {
        if (! gg::cloud::Link::isOn()) { counts.clear(); return; }
        auto inCloud = [this] (const char* kind)
        {
            int n = 0;
            for (auto& item : link.sync.items (kind)) if (! item.deleted) ++n;
            return n;
        };
        std::set<juce::String> kitIds;
        for (auto& [file, kit] : gg::kitstore::listSaved()) kitIds.insert (kit.id);
        const int grooves = (int) gg::mygrooves::list().size();
        counts = "Kits: " + juce::String (inCloud (gg::cloud::kitKind)) + " in the cloud, " + juce::String ((int) kitIds.size())
               + " here. My Grooves: " + juce::String (inCloud (gg::cloud::grooveKind)) + " in the cloud, " + juce::String (grooves) + " here.";
    }

    void CloudPanel::timerCallback()
    {
        if (! isVisible()) return;
        if (syncAskedAt > 0)
        {
            const auto now = juce::Time::currentTimeMillis();
            const auto err = link.lastError();
            if (link.lastSynced() >= syncAskedAt)
            {
                updateCounts();
                message = "Synced just now. " + counts;
                syncAskedAt = 0;
            }
            else if (now - syncAskedAt > 6000 && err.isNotEmpty() && err != "off")
            {
                message = "Couldn't sync: " + problemText (err);
                syncAskedAt = 0;
            }
            else if (now - syncAskedAt > 90000)
            {
                message = "No answer from the cloud yet. It keeps trying by itself; check the internet connection.";
                syncAskedAt = 0;
            }
        }
        refresh();
    }

    juce::String CloudPanel::offText() const
    {
        if (typingCode)
            return "Type the code your home computer shows (CLOUD > SHOW MY CODE). This laptop then gets your saved kits and My Grooves, "
                   "and BUILD picks kits from your home computer's sounds, so a kit you make here is made of your real samples at home.";
        return "Keep your kits and grooves in your own cloud (on your Cloudflare account), so you can make beats on your laptop and "
               "carry on at home.\n\nStart on your home computer, the one with your samples: it sends what it measured about each "
               "sound (never the sounds themselves) and shows a code. Type that code on your laptop. Away, BUILD picks from your home "
               "sounds: with your sample drive plugged in you hear the real ones, without it stand-ins made to match. No internet? "
               "It keeps working and catches up later.";
    }

    juce::StringArray CloudPanel::infoLines() const
    {
        juce::StringArray lines;
        const auto s = ga::loadSettings();
        lines.add ("This computer: " + s.deviceName + (s.role == ga::Role::home ? ", your home computer (with your samples)"
                                                                                  : ", your laptop (away from home)"));
        lines.add (statusLine());
        if (counts.isNotEmpty()) lines.add (counts);
        if (s.role == ga::Role::home)
        {
            if (auto item = link.sync.item (gg::cloud::libraryKind, "home"))
                lines.add ("Your list of sounds is in the cloud (" + withCommas ((int) juce::JSON::parse (item->data).getProperty ("count", 0)) + " sounds)");
            else
                lines.add ("Your list of sounds goes up once the LIBRARY has read your folders");
            int packed = 0;
            for (auto& [f, k] : gg::kitstore::listSaved()) if (link.isPacked (k.id)) ++packed;
            lines.add (packed > 0 ? juce::String (packed) + (packed == 1 ? " kit is" : " kits are") + " packed for the trip (their real sounds play on the laptop)"
                                  : juce::String ("Want a kit's real sounds on the laptop without the drive? MY KITS > TAKE ON TRIP"));
        }
        else if (auto away = const_cast<gg::cloud::Link&> (link).awayLibrary())
        {
            lines.add ("Picking kits from " + (away->computer.isNotEmpty() ? away->computer : juce::String ("your home computer")) + "'s sounds ("
                       + withCommas (away->sounds != nullptr ? (int) away->sounds->size() : 0) + " sounds, sent " + away->made.formatted ("%b %d") + ")");
            lines.add (away->notHere == 0 ? juce::String ("Every one of them is on this computer: the pads play your real samples")
                                          : withCommas (away->notHere) + " of them are on a drive that isn't plugged in here: stand-ins play them (a sketch kit)");
        }
        else
            lines.add ("Waiting for your home computer's list of sounds: open Groove Grabber there once with the cloud on");
        juce::StringArray others;
        for (auto& d : link.computers())
            if (d.id != s.deviceId)
            {
                const auto role = juce::JSON::parse (d.data).getProperty ("role", {}).toString();
                others.add (d.name + (role == "home" ? " (home)" : role == "away" ? " (laptop)" : "") + ", seen " + ago (d.modified));
            }
        lines.add (others.isEmpty() ? juce::String ("Your other computers: none yet (type the code on your laptop)")
                                    : "Your other computers: " + others.joinIntoString ("; "));
        return lines;
    }

    void CloudPanel::refresh()
    {
        const bool on = gg::cloud::Link::isOn();
        clashList = on ? link.clashes() : std::vector<gg::cloud::Link::Clash> {};
        homeBtn.setVisible (! on && ! typingCode);
        laptopBtn.setVisible (! on && ! typingCode);
        codeBox.setVisible (! on && typingCode);
        joinBtn.setVisible (! on && typingCode);
        joinBtn.setEnabled (! busy);
        homeBtn.setEnabled (! busy);
        for (auto* b : { &codeBtn, &syncBtn, &roleBtn, &offBtn }) b->setVisible (on);
        codeBtn.setButtonText (codeShown ? "HIDE MY CODE" : "SHOW MY CODE");
        roleBtn.setButtonText (gg::cloud::Link::isHome() ? "MAKE THIS MY LAPTOP" : "MAKE THIS MY HOME COMPUTER");
        offBtn.setButtonText (offArmed ? "YES, TURN IT OFF" : "TURN OFF HERE");
        for (auto* b : { &keepMineBtn, &keepTheirsBtn, &keepBothBtn }) b->setVisible (on && ! clashList.empty());
        closeBtn.setVisible (true);
        resized();
        repaint();
    }

    juce::Rectangle<int> CloudPanel::tutorialArea (const juce::String& what) const
    {
        if (what == "code") return codeArea;
        if (what == "clash") return clashArea;
        if (what == "home") return homeBtn.getBounds();
        if (what == "laptop") return laptopBtn.getBounds();
        return card;
    }

    void CloudPanel::resized()
    {
        const int cardH = gg::cloud::Link::isOn() ? 640 : 480;
        card = getLocalBounds().withSizeKeepingCentre (juce::jmin (900, getWidth() - 60), juce::jmin (cardH, getHeight() - 60));
        auto r = card.reduced (36, 26);
        r.removeFromTop (84);                                // the title
        auto bottom = r.removeFromBottom (42);
        closeBtn.setBounds (bottom.removeFromRight (110));
        if (gg::cloud::Link::isOn())
        {
            bottom.removeFromRight (10);
            offBtn.setBounds (bottom.removeFromRight (170));
            bottom.removeFromRight (10);
            roleBtn.setBounds (bottom.removeFromRight (260));
            syncBtn.setBounds (bottom.removeFromLeft (140));
            r.removeFromBottom (14);
            clashArea = clashList.empty() ? juce::Rectangle<int>() : r.removeFromBottom (106);
            if (! clashList.empty())
            {
                auto row = clashArea.reduced (16, 12).removeFromBottom (38);
                keepMineBtn.setBounds (row.removeFromLeft (230));
                row.removeFromLeft (10);
                keepTheirsBtn.setBounds (row.removeFromLeft (210));
                row.removeFromLeft (10);
                keepBothBtn.setBounds (row.removeFromLeft (130));
                r.removeFromBottom (12);
            }
            codeArea = r.removeFromBottom (codeShown ? 96 : 52);
            codeBtn.setBounds (codeArea.withTrimmedLeft (codeArea.getWidth() - 186).removeFromTop (40).reduced (0, 4).translated (-10, 6));
            r.removeFromBottom (8);
            textArea = r;
        }
        else
        {
            textArea = r.removeFromTop (juce::jmin (r.getHeight() - 120, 250));
            auto buttons = r.removeFromTop (110);
            if (typingCode)
            {
                auto row = buttons.removeFromTop (48);
                joinBtn.setBounds (row.removeFromRight (110));
                row.removeFromRight (12);
                codeBox.setBounds (row);
            }
            else
            {
                homeBtn.setBounds (buttons.removeFromTop (44).withWidth (440));
                buttons.removeFromTop (12);
                laptopBtn.setBounds (buttons.removeFromTop (44).withWidth (440));
            }
            codeArea = clashArea = {};
        }
    }

    void CloudPanel::paint (juce::Graphics& g)
    {
        const auto& p = pal();
        g.fillAll (juce::Colours::black.withAlpha (p.light ? 0.35f : 0.6f));
        drawPanel (g, card.toFloat(), 16.0f, true);

        auto top = card.reduced (36, 26).removeFromTop (84);
        drawSectionTitle (g, top.removeFromTop (30), "Work away from home", p.blue);
        g.setColour (p.dim);
        g.setFont (uiFont (16.0f, false));
        g.drawText ("Your kits and grooves on your laptop, picked from the samples you have at home", top.removeFromTop (30),
                    juce::Justification::centredLeft, true);

        auto t = textArea.toFloat();
        if (! gg::cloud::Link::isOn())
        {
            juce::AttributedString a;
            a.append (offText(), bodyFont (16.5f), p.dim);
            a.setWordWrap (juce::AttributedString::byWord);
            juce::TextLayout layout;
            layout.createLayout (a, t.getWidth());
            layout.draw (g, t.withHeight (juce::jmin (t.getHeight() - 28.0f, layout.getHeight())));
        }
        else
        {
            g.setFont (uiFont (16.0f, false));
            for (auto& line : infoLines())
            {
                auto row = t.removeFromTop (29.0f);
                g.setColour (p.blue);
                g.fillEllipse (row.getX(), row.getCentreY() - 3.0f, 6.0f, 6.0f);
                g.setColour (p.text);
                g.drawFittedText (line, row.withTrimmedLeft (18.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
            }
            // the code
            auto c = codeArea.toFloat();
            g.setColour (p.sunken);
            g.fillRoundedRectangle (c, 10.0f);
            auto in = c.reduced (16.0f, 10.0f);
            auto first = in.removeFromTop (30.0f);
            g.setColour (p.dim);
            g.setFont (uiFont (15.0f, false));
            g.drawText ("Your sync code", first, juce::Justification::centredLeft, true);
            if (codeShown)
            {
                g.setColour (p.blue);
                g.setFont (headFont (22.0f));
                g.drawText (ga::showCode (ga::loadSettings().code), in.removeFromTop (32.0f), juce::Justification::centredLeft, true);
                g.setColour (p.dim);
                g.setFont (uiFont (14.0f, false));
                g.drawText ("Type it on your other computer. Keep it to yourself: it works like a password.", in, juce::Justification::centredLeft, true);
            }
            // a kit or groove changed on both computers
            if (! clashList.empty())
            {
                const auto& cl = clashList.front();
                const auto area = clashArea.toFloat();
                g.setColour (p.amber.withAlpha (0.14f));
                g.fillRoundedRectangle (area, 10.0f);
                g.setColour (p.amber);
                g.drawRoundedRectangle (area, 10.0f, 1.2f);
                auto in2 = area.reduced (16.0f, 10.0f);
                g.setFont (uiFont (16.0f));
                g.drawText ((cl.kind == gg::cloud::kitKind ? "The kit \"" : "The groove \"") + cl.name + "\" was changed on both computers"
                                + (cl.otherComputer.isNotEmpty() ? " (here and on " + cl.otherComputer + ")" : juce::String())
                                + (clashList.size() > 1 ? "   (+" + juce::String ((int) clashList.size() - 1) + " more)" : juce::String()),
                            in2.removeFromTop (24.0f), juce::Justification::centredLeft, true);
                g.setColour (p.dim);
                g.setFont (uiFont (14.0f, false));
                g.drawText ("Which one do you want? Nothing is lost: the one you don't keep is backed up.", in2.removeFromTop (22.0f),
                            juce::Justification::centredLeft, true);
            }
        }
        if (message.isNotEmpty())
        {
            g.setColour (p.orange);
            g.setFont (uiFont (15.0f));
            g.drawFittedText (message, textArea.withTop (textArea.getBottom() - 26), juce::Justification::centredLeft, 1, 0.8f);
        }
    }
}
