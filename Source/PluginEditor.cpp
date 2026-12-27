#include "PluginEditor.h"
#include "StandaloneBridge.h"

GrooveGrabberEditor::GrooveGrabberEditor (GrooveGrabberProcessor& p)
    : AudioProcessorEditor (p), proc (p), header (p), build (p), library (p), kitsPage (p), sauce (p), fxPage (p), exporter (p), help (p), cloudPanel (p), pickPanel (p)
{
    ggui::setLight (proc.getSettings().isLightTheme());
    lnf->refreshColours();
    setLookAndFeel (&lnf.get());
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf.get());

    addAndMakeVisible (content);
    content.addAndMakeVisible (header);
    content.addChildComponent (build);
    content.addChildComponent (library);
    content.addChildComponent (kitsPage);
    content.addChildComponent (sauce);
    content.addChildComponent (fxPage);
    content.addChildComponent (exporter);
    content.addChildComponent (help);
    content.addChildComponent (cloudPanel);
    content.addChildComponent (pickPanel);

    header.onTab = [this] (int t) { showTab (t); };
    header.onThemeChanged = [this] { themeChanged(); };
    header.onHelp = [this] (int page) { help.show (page); };
    header.onCloud = [this] { cloudPanel.show(); };
    cloudPanel.onChanged = [this] { refreshAll(); };
    build.onManualPick = [this] (gg::Slot slot) { pickPanel.show (slot); };
    pickPanel.onChanged = [this] { refreshAll(); };
    build.onExport = [this] { if (auto* k = proc.getActiveKit()) exporter.show (*k); };
    build.onEditGroove = [this] { showTab (3); sauce.openGroove (proc.grooveId); };
    kitsPage.onExport = [this] (const gg::Kit& k) { exporter.show (k); };
    kitsPage.onLoaded = [this] { showTab (0); };
    sauce.onUseOnBuild = [this] { showTab (0); };
    kitsPage.onOpenGroove = [this] (const juce::String& id, bool original) { showTab (3); sauce.pickMine (id, original); };
    kitsPage.onUseGroove = [this] { showTab (0); };

    proc.addChangeListener (this);
    proc.library->beginWatching();      // only now: never while a DAW is just scanning plug-ins
    proc.startCloud();                  // (the same: and only when the cloud is turned on)
    setWantsKeyboardFocus (true);

    // first time, with nothing to build from: start on the library
    const bool empty = proc.library->getSounds()->empty() && ! proc.library->isScanning();
    showTab (empty && proc.kits.empty() ? 1 : 0);

    setResizable (true, true);
    setResizeLimits (1180, 780, 7680, 4320);      // (big enough for a maximised window on any screen)
    setSize (1440, 920);
    refreshAll();
}

GrooveGrabberEditor::~GrooveGrabberEditor()
{
    proc.removeChangeListener (this);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void GrooveGrabberEditor::parentHierarchyChanged()
{
    // the app's window: a maximise button, and no tiny "Options" button (our settings gear does that job)
    juce::MessageManager::callAsync ([safe = juce::Component::SafePointer<GrooveGrabberEditor> (this)]
    {
        if (safe != nullptr) gg::standalone::tidyTitleBar (*safe);
    });
}

void GrooveGrabberEditor::showTab (int t)
{
    tab = juce::jlimit (0, 4, t);
    header.setTab (tab);
    build.setVisible (tab == 0);
    library.setVisible (tab == 1);
    kitsPage.setVisible (tab == 2);
    sauce.setVisible (tab == 3);
    fxPage.setVisible (tab == 4);
    if (tab == 1) library.refresh();
    if (tab == 2) kitsPage.refresh();
    if (tab == 3) sauce.refresh();
    if (tab == 4) fxPage.refresh();
}

void GrooveGrabberEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    triggerAsyncUpdate();
}

void GrooveGrabberEditor::handleAsyncUpdate()
{
    refreshAll();
}

void GrooveGrabberEditor::refreshAll()
{
    header.refresh();
    if (tab == 0) build.refresh();
    if (tab == 1) library.refresh();
    if (tab == 2) kitsPage.refresh();
    if (tab == 3) sauce.refresh();
    if (tab == 4) fxPage.refresh();
}

void GrooveGrabberEditor::themeChanged()
{
    lnf->refreshColours();
    sendLookAndFeelChange();
    build.refresh();
    library.refresh();
    kitsPage.refresh();
    sauce.refresh();
    fxPage.refresh();
    header.refresh();
    repaint();
}

bool GrooveGrabberEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey && tab == 3)
    {
        sauce.togglePlay();
        return true;
    }
    if (k == juce::KeyPress::spaceKey && tab == 4)
    {
        fxPage.playSelected();
        return true;
    }
    if (k == juce::KeyPress::spaceKey)
    {
        proc.player.setGroovePlaying (! proc.player.isGroovePlaying());
        proc.sendChangeMessage();
        return true;
    }
    if (k == juce::KeyPress::F1Key)
    {
        help.show (0);
        return true;
    }
    if (k == juce::KeyPress::escapeKey && pickPanel.isVisible())
    {
        pickPanel.close();
        return true;
    }
    if (k == juce::KeyPress::escapeKey && cloudPanel.isVisible())
    {
        cloudPanel.setVisible (false);
        return true;
    }
    if (k == juce::KeyPress::escapeKey && help.isVisible())
    {
        help.setVisible (false);
        return true;
    }
    if (k == juce::KeyPress::escapeKey && exporter.isVisible())
    {
        exporter.setVisible (false);
        return true;
    }
    return false;
}

void GrooveGrabberEditor::paint (juce::Graphics& g)
{
    const auto& p = ggui::pal();
    g.fillAll (p.bg);
    if (! p.light)
    {
        // a faint glow behind the content, like the logo's stage light
        auto r = getLocalBounds().toFloat();
        juce::ColourGradient glow (p.purple.withAlpha (0.10f), r.getCentreX(), r.getY() + 60,
                                   juce::Colours::transparentBlack, r.getCentreX(), r.getBottom(), true);
        g.setGradientFill (glow);
        g.fillRect (r);
    }
}

void GrooveGrabberEditor::resized()
{
    // a window bigger than the one it opens at draws everything bigger, the words too
    const float zoom = ggui::zoomFor (getWidth(), getHeight());
    content.setTransform (zoom > 1.0f ? juce::AffineTransform::scale (zoom) : juce::AffineTransform());
    content.setBounds (0, 0, (int) std::ceil ((float) getWidth() / zoom), (int) std::ceil ((float) getHeight() / zoom));

    const auto all = content.getLocalBounds();
    auto r = all;
    header.setBounds (r.removeFromTop (88));
    for (auto* page : std::initializer_list<juce::Component*> { &build, &library, &kitsPage, &sauce, &fxPage })
        page->setBounds (r);
    exporter.setBounds (all);
    help.setBounds (all);
    cloudPanel.setBounds (all);
    pickPanel.setBounds (all);
}
