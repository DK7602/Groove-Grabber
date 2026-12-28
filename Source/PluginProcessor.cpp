#include "PluginProcessor.h"
#include "core/KitNames.h"
#include "core/MyGrooves.h"
#include "PluginEditor.h"
#include <grabber_cloud/grabber_cloud.h>

namespace
{
    // "Groove Grabber is on this computer" (the Grabber Audio Cloud's "only what you have": Song Savant offers its
    // Groove Grabber options, Koolaid Man its Sync, only where the app is installed)
    void markGrooveGrabberInstalled (juce::AudioProcessor::WrapperType type)
    {
        auto format = ga::Format::standalone;
        auto file = juce::File::getSpecialLocation (juce::File::currentApplicationFile);
        if (type != juce::AudioProcessor::wrapperType_Standalone && type != juce::AudioProcessor::wrapperType_Undefined)
        {
            format = type == juce::AudioProcessor::wrapperType_AudioUnit ? ga::Format::au
                   : type == juce::AudioProcessor::wrapperType_LV2 ? ga::Format::lv2 : ga::Format::vst3;
            // the plug-in's own file, or the bundle (Groove Grabber.vst3) it's inside
            file = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
            for (auto f = file; f.getParentDirectory() != f; f = f.getParentDirectory())
                if (f.hasFileExtension ("vst3;component;lv2")) { file = f; break; }
        }
        ga::markInstalled (ga::apps::grooveGrabber, GG_VERSION, format, file);
    }
}

GrooveGrabberProcessor::GrooveGrabberProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    markGrooveGrabberInstalled (wrapperType);
    options.character = options.center();
    seed = (juce::uint32) juce::Time::currentTimeMillis();
    player.setGroove (&gg::grooveFor (grooveId));
    player.setTempo (options.style().bpm);
    library->addChangeListener (this);
    fxCatalog->addChangeListener (this);     // (FX sorted: they can be tuned to the key)
    addChangeListener (this);       // keeps the state snapshot up to date
    cloud->addListener (this);

    // the last line written when the DAW unloads the plug-in (at quit): if it hangs there, the log says so
    struct UnloadNote { ~UnloadNote() { gg::log::write ("unloading the plug-in (the DAW is quitting or letting go of it)"); } };
    static UnloadNote unloadNote;
    (void) unloadNote;
    gg::log::write ("Groove Grabber " GG_VERSION " opened" + juce::String (isStandalone() ? " (app)" : ""));
}

GrooveGrabberProcessor::~GrooveGrabberProcessor()
{
    alive->store (false);
    library->removeChangeListener (this);
    fxCatalog->removeChangeListener (this);
    removeChangeListener (this);
    cloud->removeListener (this);
    // wait for background work (rendering, exporting, harvesting) to finish: a thread stopped by force can leave
    // Windows' memory locks held, and the DAW freezes later (at quit)
    const auto t0 = juce::Time::getMillisecondCounter();
    const bool done = worker.removeAllJobs (true, 30000);
    gg::log::write (done ? "closed (background work finished in " + juce::String (juce::Time::getMillisecondCounter() - t0) + " ms)"
                         : juce::String ("closed, but background work was still running after 30 seconds"));
}

bool GrooveGrabberProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void GrooveGrabberProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const bool rateChanged = std::abs (player.getSampleRate() - sampleRate) > 1.0;
    player.prepare (sampleRate, samplesPerBlock);
    monoScratch.setSize (2, juce::jmax (1, samplesPerBlock), false, false, true);
    if (rateChanged && (! kits.empty() || sauceKit != nullptr))
        juce::MessageManager::callAsync ([this, a = alive] { if (a->load()) { renderKits(); renderSauceKit(); } });
}

void GrooveGrabberProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    gg::KitPlayer::HostInfo host;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            host.valid = ! isStandalone();
            host.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) host.ppq = *ppq;
            if (auto bpm = pos->getBpm()) host.bpm = *bpm;
            if (host.valid && host.bpm > 0) hostBpm.store (host.bpm);
        }

    if (buffer.getNumChannels() >= 2)
        player.process (buffer, midi, host);
    else
    {
        // no allocation here: the scratch buffer was sized in prepareToPlay (and only grows if a host
        // sends a bigger block than it promised)
        monoScratch.setSize (2, buffer.getNumSamples(), false, false, true);
        auto& stereo = monoScratch;
        player.process (stereo, midi, host);
        buffer.clear();
        buffer.addFrom (0, 0, stereo, 0, 0, buffer.getNumSamples(), 0.5f);
        buffer.addFrom (0, 0, stereo, 1, 0, buffer.getNumSamples(), 0.5f);
    }
    midi.clear();
}

juce::AudioProcessorEditor* GrooveGrabberProcessor::createEditor()
{
    return new GrooveGrabberEditor (*this);
}

//==============================================================================
void GrooveGrabberProcessor::notify (const juce::String& message)
{
    if (message.isNotEmpty()) statusMessage = message;
    // the selected pad is one the kit has (a 17-sound kit has no Kick 2)
    if (auto* k = getActiveKit(); k != nullptr && ! gg::slotInKit (selectedSlot, k->size)) selectedSlot = gg::slotKind (selectedSlot);
    sendChangeMessage();
}

void GrooveGrabberProcessor::changeListenerCallback (juce::ChangeBroadcaster* source)
{
    if (source == &library.get())
    {
        fxCatalog->update (library->getSounds());     // (new FX get sorted in the background)
        publishLibraryToCloud();
        tuneUntunedPads();
        sendChangeMessage();     // the library changed: pages refresh
        return;
    }
    if (source == &fxCatalog.get())
    {
        retuneFx();              // an effect's pitch is known now
        if (! fxCatalog->isBusy()) publishLibraryToCloud();
        return;
    }
    const auto s = makeState();
    const juce::ScopedLock sl (snapshotLock);
    stateSnapshot = s;
}

//==============================================================================
// the cloud

gg::SoundListPtr GrooveGrabberProcessor::soundsForKits() const
{
    if (gg::cloud::Link::isAway())
        if (auto away = cloud->awayLibrary(); away != nullptr && away->sounds != nullptr && ! away->sounds->empty())
            return away->sounds;
    return library->getSounds();
}

bool GrooveGrabberProcessor::pickingFromHome() const
{
    if (! gg::cloud::Link::isAway()) return false;
    const auto away = cloud->awayLibrary();
    return away != nullptr && away->sounds != nullptr && ! away->sounds->empty();
}

std::optional<gg::SoundInfo> GrooveGrabberProcessor::findSound (const juce::String& path) const
{
    if (auto s = library->find (path)) return s;
    if (path.isEmpty() || ! gg::cloud::Link::isAway()) return {};
    if (auto away = cloud->awayLibrary(); away != nullptr && away->sounds != nullptr)
        for (auto& s : *away->sounds)
            if (s.path == path) return s;
    return {};
}

void GrooveGrabberProcessor::startCloud()
{
    if (! gg::cloud::Link::isOn()) return;
    cloud->start();
    homeLibraryChanged();          // (away: a home list kept from last time is there at once)
    publishLibraryToCloud();
}

void GrooveGrabberProcessor::publishLibraryToCloud()
{
    if (! gg::cloud::Link::isHome() || library->isScanning() || publishQueued.exchange (true)) return;
    runInBackground ([this, a = alive]
    {
        if (! a->load()) return;
        publishQueued = false;
        const auto sounds = library->getSounds();
        if (sounds != nullptr) cloud->publishLibrary (*sounds, library->notConnected(), &fxCatalog.get());
    });
}

void GrooveGrabberProcessor::homeLibraryChanged()
{
    // the home computer's FX sorting, for its effects on this computer (none when this one isn't away)
    const auto away = gg::cloud::Link::isAway() ? cloud->awayLibrary() : nullptr;
    if (away != remoteFxFrom)
    {
        remoteFxFrom = away;
        fxCatalog->setRemote (away != nullptr ? away->fx : std::map<juce::String, juce::var>());
        if (! kits.empty()) renderKits();        // (sounds not on this computer: stand-ins now)
    }
    sendChangeMessage();
}

void GrooveGrabberProcessor::soundsArrived()
{
    renderKits();                  // (a packed kit's real sounds in place of stand-ins)
    renderSauceKit();
    sendChangeMessage();
}

void GrooveGrabberProcessor::kitsArrived()
{
    sendChangeMessage();           // (MY KITS lists them)
}

void GrooveGrabberProcessor::groovesArrived (std::vector<std::shared_ptr<const gg::Groove>> replaced)
{
    for (auto& old : replaced)
    {
        const auto id = old->id;
        retireGroove (std::move (old));
        if (grooveId == id && gg::mygrooves::find (id) == nullptr) setGrooveId (firstGroove());
        repointPlayer (id);
    }
    notify();
}

void GrooveGrabberProcessor::onPurposeArrived (const juce::String& json)
{
    if (juce::JSON::parse (json).isObject()) getSettings().set ("coachOnPurpose", json);
    sendChangeMessage();
}

void GrooveGrabberProcessor::runInBackground (std::function<void()> job)
{
    worker.addJob (std::move (job));
}

//==============================================================================
void GrooveGrabberProcessor::applyDescription (const juce::String& text)
{
    description = text;
    if (text.trim().isEmpty()) genreByHand = false;
    understood = gg::parseDescription (text);
    // an artist or song is read inside the genre you picked (or the current one, if they have a take in it)
    gg::resolveDescription (understood, (int) options.genre, genreByHand, false);
    gg::applyDescription (understood, options);
    if (understood.bpm > 0) setBpm (understood.bpm);
    else if (understood.hasGenre) setBpm (options.style().bpm);
    if (understood.hasGenre)
        setGrooveId (firstGroove());
    notify();
}

juce::String GrooveGrabberProcessor::firstGroove() const
{
    return options.style().directions[(size_t) options.directionFor (0)].groove;
}

void GrooveGrabberProcessor::resetCharacter()
{
    options.character = options.center();
    for (int i = 0; i < gg::Traits::num; ++i)
        options.character[i] = juce::jlimit (0.0f, 1.0f, options.character[i] + understood.nudge[(size_t) i]);
}

void GrooveGrabberProcessor::setGenre (gg::Genre g)
{
    options.genre = g;
    genreByHand = true;
    // re-read the description in this genre: a style you typed for it ("g-funk") stays, an artist's
    // take for it is used ("Post Malone" in Country), else the era's style ("80s" + Pop -> Synth Pop / 80s)
    gg::resolveDescription (understood, (int) g, true, true);
    if (understood.subStyle >= 0 && ! understood.styleFromEra) options.subStyle = understood.subStyle;
    else options.subStyle = gg::styleForEra (g, options.era);
    options.leadDirection = options.subStyle == understood.subStyle ? understood.lead : -1;
    options.secondaryGenre = understood.secondaryGenre;
    resetCharacter();
    setGrooveId (firstGroove());
    notify();
}

void GrooveGrabberProcessor::setStyle (int sub)
{
    options.subStyle = juce::jlimit (0, (int) gg::stylesOf (options.genre).size() - 1, sub);
    // the artist's kit 1 only when it's their style
    options.leadDirection = understood.hasGenre && understood.genre == options.genre && understood.subStyle == options.subStyle
                              ? understood.lead : -1;
    resetCharacter();
    setGrooveId (firstGroove());
    if (understood.bpm <= 0) setBpm (options.style().bpm);
    notify();
}

void GrooveGrabberProcessor::setEra (int era)
{
    // move the sliders by the difference between the eras, keeping your own tweaks
    const auto before = gg::eraDelta (options.era);
    options.era = juce::jlimit (-1, gg::numEras - 1, era);
    const auto after = gg::eraDelta (options.era);
    for (int i = 0; i < gg::Traits::num; ++i)
        options.character[i] = juce::jlimit (0.0f, 1.0f, options.character[i] + after[(size_t) i] - before[(size_t) i]);
    notify();
}

bool GrooveGrabberProcessor::tuneUntunedPads (bool render)
{
    // A kick, 808 or tom left as it was because its note wasn't known (an 808 swapped in before 1.0.43 read "808 - D#"):
    // tuned to the key now that it is. A pad already tuned keeps its tuning.
    bool any = false;
    for (int k = 0; k < (int) kits.size(); ++k)
    {
        auto& kit = kits[(size_t) k];
        if (kit.key < 0 || ! kit.tuneToKey) continue;
        for (int i = 0; i < gg::numSlots; ++i)
        {
            const auto slot = (gg::Slot) i;
            auto& st = kit.slots[(size_t) i];
            const auto kind = gg::slotKind (slot);
            if (st.isEmpty() || std::abs (st.autoTune) > 0.01f || gg::isBankSlot (slot)
                 || ! (kind == gg::Slot::kick || kind == gg::Slot::bass808 || gg::slotCat (slot) == gg::Cat::tom)) continue;
            if (auto info = findSound (st.path); info.has_value() && info->noteFromName())
                if (const float t = gg::KitGenerator::autoTuneFor (*info, slot, kit.key); std::abs (t) > 0.01f)
                {
                    st.autoTune = t;
                    any = true;
                }
        }
    }
    if (any && render) { renderKits(); notify(); }
    return any;
}

void GrooveGrabberProcessor::setKey (int key)
{
    options.key = juce::jlimit (-1, 23, key);
    // retune what's there now (each kit keeps its sounds)
    auto gen = makeGenerator();
    for (auto& k : kits)
        gen.tuneToKey (k, options.key);     // (no key: just the kick to the 808)
    retuneFx (false);
    renderKits();
    notify();
}

void GrooveGrabberProcessor::setBpm (double bpm)
{
    options.bpm = juce::jlimit (40.0, 250.0, bpm);
    player.setTempo (options.bpm);
    for (auto& k : kits) k.bpm = options.bpm;
    // FX with a FIT: made again at the new tempo
    bool fitted = false;
    for (auto& st : songFx) fitted = fitted || (! st.isEmpty() && st.fitBars > 0);
    for (auto& k : kits)
        for (auto s : { gg::Slot::fx1, gg::Slot::fx2, gg::Slot::fx3, gg::Slot::fx4 })
            fitted = fitted || (! k[s].isEmpty() && k[s].fitBars > 0);
    if (fitted) renderKits();
    notify();
}

void GrooveGrabberProcessor::useSongSavantSong (const gg::SongSavantSong& s)
{
    songName = s.name;
    genreByHand = false;
    applyDescription (s.description);               // the words: an artist, the feel, the character
    if (s.era >= 0 && s.era != options.era) setEra (s.era);
    if (s.genre >= 0) setGenre ((gg::Genre) s.genre);   // the genre and style Song Savant used win
    gg::Genre g = options.genre;
    int sub = 0;
    if (s.styleId.isNotEmpty() && gg::findStyle (s.styleId, g, sub) && g == options.genre && sub != options.subStyle)
        setStyle (sub);
    if (s.bpm > 0) setBpm (s.bpm);
    options.key = s.key;                            // the kick, 808 and toms are tuned to it as the kits are built
    generate (false);
    const auto built = statusMessage;
    juce::String msg = "From Song Savant: " + s.name;
    if (const auto sum = s.summary(); sum.isNotEmpty()) msg << " (" << sum << ")";
    notify (msg + ". " + built);
}

//==============================================================================
void GrooveGrabberProcessor::importSongFile (const juce::File& file)
{
    if (importing.exchange (true)) return;          // (one at a time)
    notify ("Reading \"" + file.getFileName() + "\"...");
    runInBackground ([this, a = alive, file]
    {
        auto song = gg::importSong (file, [] { auto* job = juce::ThreadPoolJob::getCurrentThreadPoolJob(); return job != nullptr && job->shouldExit(); });
        juce::MessageManager::callAsync ([this, a, song, file]
        {
            if (! a->load()) return;
            importing = false;
            if (! song.ok)
            {
                notify ("\"" + file.getFileName() + "\": " + song.error);
                return;
            }
            // a Key Compass song picked by hand: its folder is where the recent ones are
            if (song.from == gg::ImportedSong::From::keyCompass && file.getParentDirectory() != getSettings().getKeyCompassDir())
                getSettings().setKeyCompassDir (file.getParentDirectory());
            offerImport (song);
        });
    });
}

void GrooveGrabberProcessor::offerImport (gg::ImportedSong song)
{
    importedDrumsId = {};
    offeredImport = std::move (song);
    notify (offeredImport->title() + ": " + offeredImport->summary() + ". USE IT on BUILD sets it.");
}

void GrooveGrabberProcessor::useImport (bool otherTempo)
{
    if (! offeredImport) return;
    const auto s = *offeredImport;
    offeredImport.reset();
    if (s.songSavant)
    {
        getSettings().set ("songSavantSeen", s.songSavant->sent.toISO8601 (true));
        useSongSavantSong (*s.songSavant);
        return;
    }
    songName = s.name;
    const double bpm = otherTempo && s.otherBpm > 0 ? s.otherBpm : s.bpm;
    juce::StringArray set;
    if (bpm > 0) { setBpm (bpm); set.add (juce::String (bpm, std::abs (bpm - std::round (bpm)) < 0.05 ? 0 : 1) + " BPM"); }
    if (s.key >= 0) { setKey (s.key); set.add (gg::keyName (s.key)); }
    notify ("Using " + s.title() + (set.isEmpty() ? juce::String (" (it had no key or tempo to set)") : ": " + set.joinIntoString (", ")) + ".");
}

void GrooveGrabberProcessor::dismissImport()
{
    if (offeredImport && offeredImport->songSavant)
        getSettings().set ("songSavantSeen", offeredImport->songSavant->sent.toISO8601 (true));
    offeredImport.reset();
    importedDrumsId = {};
    notify();
}

juce::String GrooveGrabberProcessor::saveImportedDrums()
{
    if (! offeredImport || ! offeredImport->hasDrums()) return {};
    if (importedDrumsId.isNotEmpty()) return importedDrumsId;
    const auto& s = *offeredImport;
    importedDrumsId = importMyGroove (s.drums, s.name + " drums.mid", options.genre, options.style().id, s.bpm > 0 ? s.bpm : songBpm());
    sendChangeMessage();
    return importedDrumsId;
}

void GrooveGrabberProcessor::setGrooveId (const juce::String& wanted)
{
    // one of my grooves that's gone (deleted, or a song from another computer): the style's own groove
    const auto id = gg::mygrooves::isMine (wanted) && gg::mygrooves::find (wanted) == nullptr ? firstGroove() : wanted;
    grooveId = id;
    const auto g = getGroove (id);
    if (sauceShowing) player.setGroove (g.get());       // (SAUCE plays patterns as they are)
    else playBuildGroove();
    player.setSwing (g->swing);
    notify();
}

//==============================================================================
std::shared_ptr<const gg::Groove> GrooveGrabberProcessor::getGroove (const juce::String& id) const
{
    // your changes (not saved yet, for one of your grooves) come first
    if (const auto it = grooveEdits.find (id); it != grooveEdits.end()) return it->second;
    if (gg::mygrooves::isMine (id))
    {
        if (auto mine = gg::mygrooves::find (id)) return mine;
        return getGroove (firstGroove());
    }
    return std::shared_ptr<const gg::Groove> (std::shared_ptr<const gg::Groove>(), &gg::grooveFor (id));   // built in: not owned
}

bool GrooveGrabberProcessor::isGrooveEdited (const juce::String& id) const
{
    return grooveEdits.find (id) != grooveEdits.end();
}

void GrooveGrabberProcessor::editGroove (const juce::String& id, std::vector<gg::GrooveHit> hits)
{
    editGroove (id, std::move (hits), getGroove (id)->swing);
}

void GrooveGrabberProcessor::setGrooveSwing (const juce::String& id, float swing)
{
    editGroove (id, getGroove (id)->hits, swing);
    // whatever is playing it swings that way now (BUILD's preview, or SAUCE)
    if (const auto* playing = player.getGroove(); playing != nullptr && playing->id == id) player.setSwing (getGroove (id)->swing);
}

void GrooveGrabberProcessor::editGroove (const juce::String& id, std::vector<gg::GrooveHit> hits, float swing, int bars, int halfSpeed)
{
    bars = juce::jlimit (1, gg::maxBars, bars > 0 ? bars : getGroove (id)->bars);      // (0: the length it has now)
    const bool half = halfSpeed < 0 ? getGroove (id)->halfSpeed : halfSpeed > 0;   // (-1: as it is now)
    // what the change is made to: one of your grooves as it's saved (the change waits, with the song, until you
    // SAVE it, so the saved groove never changes behind your back), or a built-in groove
    std::shared_ptr<const gg::Groove> base;
    if (gg::mygrooves::isMine (id)) base = gg::mygrooves::find (id);
    else if (gg::grooveFor (id).id == id) base = std::shared_ptr<const gg::Groove> (std::shared_ptr<const gg::Groove>(), &gg::grooveFor (id));
    if (base == nullptr) return;
    hits.erase (std::remove_if (hits.begin(), hits.end(), [bars] (const gg::GrooveHit& h) { return h.beat >= bars * 4.0 - 1.0e-6; }), hits.end());
    gg::sortHits (hits);
    swing = juce::jlimit (0.0f, 0.5f, swing);
    if (gg::sameHits (hits, base->hits) && std::abs (swing - base->swing) < 1.0e-4f && bars == base->bars && half == base->halfSpeed)
    {
        resetGroove (id);
        return;
    }
    auto g = std::make_shared<gg::Groove> (*base);
    g->hits = std::move (hits);
    g->swing = swing;
    g->bars = bars;
    g->halfSpeed = half;
    swapGroove (id, std::move (g));
}

void GrooveGrabberProcessor::setGrooveHalfSpeed (const juce::String& id, bool on)
{
    const auto g = getGroove (id);
    if (g->halfSpeed == on) return;
    editGroove (id, g->hits, g->swing, g->bars, on ? 1 : 0);
}

void GrooveGrabberProcessor::setGrooveBars (const juce::String& id, int bars)
{
    const auto g = getGroove (id);
    const auto r = gg::withBars (*g, bars);
    editGroove (id, r.hits, g->swing, r.bars);
}

bool GrooveGrabberProcessor::setGrooveFeel (const juce::String& id, int feel)
{
    const auto g = getGroove (id);
    if (feel == 0 || (feel < 0 && g->bars * 2 > gg::maxBars)) return false;
    const auto r = gg::withTimeFeel (*g, feel);
    editGroove (id, r.hits, g->swing, r.bars);
    return true;
}

std::shared_ptr<const gg::Groove> GrooveGrabberProcessor::buildGroove() const
{
    const auto g = getGroove (grooveId);
    if (timeFeel == 0) return g;
    return std::make_shared<const gg::Groove> (gg::withTimeFeel (*g, timeFeel));
}

void GrooveGrabberProcessor::playBuildGroove()
{
    if (feelGroove != nullptr) retireGroove (std::move (feelGroove));
    feelGroove = nullptr;
    if (timeFeel != 0) feelGroove = buildGroove();
    player.setGroove (feelGroove != nullptr ? feelGroove.get() : getGroove (grooveId).get());
}

void GrooveGrabberProcessor::setTimeFeel (int feel)
{
    feel = juce::jlimit (-1, 1, feel);
    if (feel == timeFeel) return;
    timeFeel = feel;
    if (! sauceShowing) playBuildGroove();
    notify();
}

void GrooveGrabberProcessor::resetGroove (const juce::String& id)
{
    if (! isGrooveEdited (id)) return;
    swapGroove (id, nullptr);
}

void GrooveGrabberProcessor::swapGroove (const juce::String& id, std::shared_ptr<const gg::Groove> edit)
{
    const float swingBefore = getGroove (id)->swing;
    if (const auto it = grooveEdits.find (id); it != grooveEdits.end())
    {
        retireGroove (it->second);
        grooveEdits.erase (it);
    }
    if (edit != nullptr) grooveEdits[id] = std::move (edit);
    repointPlayer (id);
    // a new swing (SWING on SAUCE, or UNDO / RESET of one) is heard right away; otherwise BUILD's slider stays as set
    if (const auto* playing = player.getGroove(); playing != nullptr && playing->id == id && std::abs (playing->swing - swingBefore) > 1.0e-4f)
        player.setSwing (playing->swing);
    notify();
}

void GrooveGrabberProcessor::retireGroove (std::shared_ptr<const gg::Groove> g)
{
    const auto now = juce::Time::getMillisecondCounter();
    if (g != nullptr) retiredGrooves.push_back ({ std::move (g), now });
    retiredGrooves.erase (std::remove_if (retiredGrooves.begin(), retiredGrooves.end(), [this, now] (const auto& r)
    {
        return now - r.second > 10000 && r.first.get() != player.getGroove();
    }), retiredGrooves.end());
}

void GrooveGrabberProcessor::repointPlayer (const juce::String& id)
{
    // whatever is playing this groove plays its current version (BUILD's preview, or a pattern on SAUCE)
    if (const auto* playing = player.getGroove(); playing != nullptr && playing->id == id)
    {
        if (feelGroove != nullptr && playing == feelGroove.get()) playBuildGroove();     // (BUILD's, in half / double time)
        else player.setGroove (getGroove (id).get());
    }
}

juce::String GrooveGrabberProcessor::saveMyGroove (const juce::String& fromId, const juce::String& name, gg::Genre genre, const juce::String& styleId)
{
    const auto id = gg::mygrooves::save (*getGroove (fromId), name, genre, styleId, kitOnSauce());   // with the kit you hear it with
    if (id.isNotEmpty()) cloud->groovesChanged();
    notify (id.isNotEmpty() ? "Saved \"" + name.trim() + "\" to MY GROOVES" : "Couldn't save the groove in " + gg::mygrooves::folder().getFullPathName());
    return id;
}

juce::String GrooveGrabberProcessor::importMyGroove (const juce::File& file, gg::Genre genre, const juce::String& styleId, double bpm)
{
    juce::MemoryBlock data;
    if (! file.loadFileAsData (data))
    {
        notify ("Couldn't open \"" + file.getFileName() + "\"");
        return {};
    }
    return importMyGroove (data, file.getFileName(), genre, styleId, bpm);
}

juce::String GrooveGrabberProcessor::importMyGroove (const juce::MemoryBlock& data, const juce::String& fileName, gg::Genre genre,
                                                     const juce::String& styleId, double bpm)
{
    auto in = gg::grooveFromMidi (data, fileName);
    if (in.why.isNotEmpty())
    {
        notify ("\"" + fileName + "\": " + in.why);
        return {};
    }
    auto& g = in.groove;
    if (g.bpm <= 0.0) g.bpm = bpm;
    // a name of its own among your grooves
    juce::StringArray names;
    for (const auto& e : gg::mygrooves::list()) names.add (e.groove->name);
    const auto base = g.name.substring (0, 54);
    auto name = base;
    for (int n = 2; names.contains (name, true); ++n) name = base + " " + juce::String (n);
    const auto id = gg::mygrooves::save (g, name, genre, styleId, kitOnSauce());
    if (id.isEmpty())
    {
        notify ("Couldn't save the groove in " + gg::mygrooves::folder().getFullPathName());
        return {};
    }
    cloud->groovesChanged();
    juce::String note = "Dropped \"" + name + "\" into MY GROOVES (" + juce::String (g.bars) + (g.bars == 1 ? " bar" : " bars");
    if (g.swing > 0.0f) note << ", swing " << gg::swingPercent (g) << "%";
    note << ")";
    if (in.barsLeftOut > 0) note << ". Kept the first 4 bars";
    if (in.notesLeftOut > 0) note << ". Left out " << in.notesLeftOut << (in.notesLeftOut == 1 ? " note" : " notes") << " that aren't drums";
    notify (note);
    return id;
}

bool GrooveGrabberProcessor::saveGrooveChanges (const juce::String& id)
{
    // one of your grooves: what you changed goes into it (the version before is kept in Backups)
    const auto it = grooveEdits.find (id);
    if (! gg::mygrooves::isMine (id) || it == grooveEdits.end()) return false;
    auto hits = it->second->hits;
    auto old = gg::mygrooves::update (id, std::move (hits), it->second->swing, it->second->bars, kitOnSauce(),     // (its own kit stays)
                                      it->second->halfSpeed ? 1 : 0);
    if (old == nullptr) return false;
    retireGroove (std::move (old));
    swapGroove (id, nullptr);                      // no changes waiting any more: it plays the saved groove
    cloud->groovesChanged();
    notify ("Saved your changes to \"" + getGroove (id)->name + "\"");
    return true;
}

void GrooveGrabberProcessor::renameMyGroove (const juce::String& id, const juce::String& name)
{
    if (auto old = gg::mygrooves::rename (id, name))
    {
        retireGroove (std::move (old));
        // changes waiting for it keep waiting, under the new name
        if (const auto it = grooveEdits.find (id); it != grooveEdits.end())
            if (const auto renamed = gg::mygrooves::find (id))
            {
                auto g = std::make_shared<gg::Groove> (*it->second);
                g->name = renamed->name;
                swapGroove (id, std::move (g));
            }
        repointPlayer (id);
        cloud->groovesChanged();
        notify();
    }
}

juce::String GrooveGrabberProcessor::restoreMyGroove (const juce::File& backup)
{
    const auto id = gg::mygrooves::restore (backup);
    if (id.isNotEmpty()) cloud->groovesChanged();
    notify (id.isNotEmpty() ? "Brought back \"" + getGroove (id)->name + "\" from Backups" : "Couldn't read that backup");
    return id;
}

juce::StringArray GrooveGrabberProcessor::getCoachOnPurpose (const juce::String& id)
{
    if (gg::mygrooves::isMine (id))
    {
        juce::StringArray ids;
        const auto all = juce::JSON::parse (getSettings().get ("coachOnPurpose"));     // (kept while its list is read)
        if (auto* a = all[juce::Identifier (id)].getArray())
            for (const auto& x : *a) ids.addIfNotAlreadyThere (x.toString());
        return ids;
    }
    const auto it = coachOnPurpose.find (id);
    return it != coachOnPurpose.end() ? it->second : juce::StringArray();
}

void GrooveGrabberProcessor::setCoachOnPurpose (const juce::String& id, const juce::StringArray& tipIds)
{
    if (id.isEmpty()) return;
    if (gg::mygrooves::isMine (id))
    {
        auto all = juce::JSON::parse (getSettings().get ("coachOnPurpose"));
        if (! all.isObject()) all = juce::var (new juce::DynamicObject());
        if (auto* o = all.getDynamicObject())
        {
            if (tipIds.isEmpty()) o->removeProperty (id);
            else
            {
                juce::Array<juce::var> a;
                for (const auto& t : tipIds) a.add (t);
                o->setProperty (id, a);
            }
        }
        const auto json = juce::JSON::toString (all, true);
        getSettings().set ("coachOnPurpose", json);
        cloud->onPurposeChanged (json);
        return;
    }
    if (tipIds.isEmpty()) coachOnPurpose.erase (id);
    else coachOnPurpose[id] = tipIds;
    notify();      // (saved with the song)
}

void GrooveGrabberProcessor::deleteMyGroove (const juce::String& id)
{
    setCoachOnPurpose (id, {});      // its ON PURPOSE tips go with it
    auto old = gg::mygrooves::remove (id);
    if (old == nullptr) return;
    cloud->grooveDeleted (id);
    retireGroove (std::move (old));
    if (const auto it = grooveEdits.find (id); it != grooveEdits.end())   // changes waiting for it go with it
    {
        retireGroove (it->second);
        grooveEdits.erase (it);
    }
    if (grooveId == id) setGrooveId (firstGroove());       // BUILD's preview goes back to the style's groove
    repointPlayer (id);                                     // (SAUCE playing it: the fallback groove)
    notify();
}

//==============================================================================
gg::KitGenerator GrooveGrabberProcessor::makeGenerator() const
{
    return gg::KitGenerator (soundsForKits(), options);
}

void GrooveGrabberProcessor::generate (bool surprise)
{
    auto gen = makeGenerator();
    if (gen.totalUsable() == 0)
    {
        notify ("Your library is empty: add your drum folders on the LIBRARY page first.");
        return;
    }
    ++seed;
    auto previous = kits;
    for (auto& k : previous) k.description = description;
    kits = gen.generateAll (seed, surprise ? 0.14f : 0.035f, previous.size() == 4 ? &previous : nullptr);
    const bool fromHome = pickingFromHome();
    for (auto& k : kits) { k.description = description; k.pickedAway = fromHome; }
    gg::nameKits (kits, description, seed);     // fresh names every build
    activeKit = juce::jlimit (0, 3, activeKit);
    pushSongFx();                               // (the song's FX on every new kit)
    retuneFx (false);
    gg::kitstore::addToHistory (kits);

    juce::String missing;
    for (auto c : { gg::Cat::kick, gg::Cat::snare, gg::Cat::closedHat })
        if (gen.usableCount (c) == 0) missing << (missing.isEmpty() ? "" : ", ") << gg::catName (c).toLowerCase() << "s";
    renderKits();
    notify (missing.isNotEmpty() ? "No " + missing + " in your library yet - add a pack that has them."
                                 : "4 kits from " + juce::String (gen.totalUsable()) + " sounds. Click a kit to hear it.");
}

void GrooveGrabberProcessor::regenerateKit (int index, bool surprise)
{
    if (! juce::isPositiveAndBelow (index, (int) kits.size())) { generate (surprise); return; }
    auto gen = makeGenerator();
    ++seed;
    std::vector<gg::Kit> others;
    for (int i = 0; i < (int) kits.size(); ++i) if (i != index) others.push_back (kits[(size_t) i]);
    const auto& dirs = options.style().directions;
    int dir = 0;
    for (int d = 0; d < (int) dirs.size(); ++d) if (dirs[(size_t) d].id == kits[(size_t) index].directionId) dir = d;
    auto fresh = gen.generate (dir, seed, surprise ? 0.14f : 0.06f, &kits[(size_t) index], others);
    fresh.description = description;
    fresh.pickedAway = pickingFromHome();
    kits[(size_t) index] = fresh;
    pushSongFx();
    retuneFx (false);
    renderKits();
    notify ("New sounds for " + fresh.name + " (locked pads kept).");
}

void GrooveGrabberProcessor::setActiveKit (int index)
{
    if (! juce::isPositiveAndBelow (index, juce::jmin ((int) kits.size(), (int) playables.size()))) return;
    activeKit = index;
    updatePlayerKit();
    notify();
}

void GrooveGrabberProcessor::updatePlayerKit()
{
    if (sauceShowing && sauceKit != nullptr)
    {
        if (saucePlayable != nullptr) player.setKit (saucePlayable);      // (until it's rendered, what was playing)
        return;
    }
    if (juce::isPositiveAndBelow (activeKit, (int) playables.size()) && playables[(size_t) activeKit] != nullptr)
        player.setKit (playables[(size_t) activeKit]);
}

void GrooveGrabberProcessor::setSauceKit (std::shared_ptr<const gg::Kit> k)
{
    if (k != nullptr && ! k->isValid()) k = nullptr;
    if (k == sauceKit) return;
    sauceKit = std::move (k);
    saucePlayable = nullptr;
    renderSauceKit();
    notify();
}

void GrooveGrabberProcessor::setSauceShowing (bool showing)
{
    if (showing == sauceShowing) return;
    sauceShowing = showing;
    updatePlayerKit();
}

const gg::Kit* GrooveGrabberProcessor::kitOnSauce()
{
    return sauceKit != nullptr ? sauceKit.get() : getActiveKit();
}

void GrooveGrabberProcessor::renderSauceKit()
{
    const int generation = ++sauceGeneration;
    if (sauceKit == nullptr)
    {
        saucePlayable = nullptr;
        updatePlayerKit();          // BUILD's kit again
        return;
    }
    const double sr = player.getSampleRate() > 0 ? player.getSampleRate() : 44100.0;
    runInBackground ([this, a = alive, generation, kit = sauceKit, sr]
    {
        if (! a->load() || sauceGeneration.load() != generation) return;
        auto pk = gg::buildPlayable (*kit, sr);
        juce::MessageManager::callAsync ([this, a, generation, pk]
        {
            if (! a->load() || sauceGeneration.load() != generation) return;
            saucePlayable = pk;
            updatePlayerKit();
            sendChangeMessage();
        });
    });
}

gg::Kit* GrooveGrabberProcessor::getActiveKit()
{
    return juce::isPositiveAndBelow (activeKit, (int) kits.size()) ? &kits[(size_t) activeKit] : nullptr;
}

gg::PlayableKit::Ptr GrooveGrabberProcessor::getPlayable (int i) const
{
    return juce::isPositiveAndBelow (i, 4) ? playables[(size_t) i] : nullptr;
}

void GrooveGrabberProcessor::kitChanged (int index)
{
    pullSongFx (index);
    pushSongFx();
    renderKits();
    notify();
}

void GrooveGrabberProcessor::setSlotSound (int kitIndex, gg::Slot slot, const juce::String& path)
{
    if (gg::isBankSlot (slot)) { setSongFx (gg::bankIndex (slot), path); return; }     // (the song's, not the kit's)
    if (! juce::isPositiveAndBelow (kitIndex, (int) kits.size())) return;
    auto& st = kits[(size_t) kitIndex][slot];
    const bool locked = st.locked;
    st = {};
    st.path = path;
    st.locked = locked;
    if (auto info = findSound (path); info.has_value() && options.key >= 0 && kits[(size_t) kitIndex].tuneToKey)
        st.autoTune = gg::KitGenerator::autoTuneFor (*info, slot, options.key);
    if (options.key < 0 && (slot == gg::Slot::kick || slot == gg::Slot::kick2 || slot == gg::Slot::bass808))
        makeGenerator().tuneToKey (kits[(size_t) kitIndex], -1);     // keep the kick on the 808's note
    if (gg::slotCat (slot) == gg::Cat::fx && kits[(size_t) kitIndex].tuneToKey) st.autoTune = fxTuneFor (path);
    kitChanged (kitIndex);
}

void GrooveGrabberProcessor::setAllLocked (int kitIndex, bool locked)
{
    if (! juce::isPositiveAndBelow (kitIndex, (int) kits.size())) return;
    for (auto& s : kits[(size_t) kitIndex].slots) s.locked = locked && ! s.isEmpty();
    notify();
}

juce::StringArray GrooveGrabberProcessor::alternativesFor (int kitIndex, gg::Slot slot, int count)
{
    if (! juce::isPositiveAndBelow (kitIndex, (int) kits.size())) return {};
    auto opts = options;
    opts.genre = kits[(size_t) kitIndex].genre;
    gg::KitGenerator gen (soundsForKits(), opts);
    return gen.alternatives (kits[(size_t) kitIndex], slot, count);
}

std::vector<gg::KitGenerator::Ranked> GrooveGrabberProcessor::rankedFor (int kitIndex, gg::Slot slot)
{
    if (! juce::isPositiveAndBelow (kitIndex, (int) kits.size())) return {};
    const auto& kit = kits[(size_t) kitIndex];
    // (the kit's own genre, style and decade: one opened from MY KITS may not be BUILD's)
    auto opts = options;
    opts.genre = kit.genre;
    if (kit.styleId.isNotEmpty()) opts.subStyle = gg::styleIndex (kit.genre, kit.styleId);
    if (kit.era >= 0) opts.era = kit.era;
    gg::KitGenerator gen (soundsForKits(), opts);
    return gen.ranked (kit, slot);
}

void GrooveGrabberProcessor::loadKit (const gg::Kit& k, int into)
{
    while (kits.size() < 4)
    {
        gg::Kit empty;
        empty.id = gg::Kit::newId();
        empty.name = "Empty";
        kits.push_back (empty);
    }
    into = juce::jlimit (0, 3, into);
    kits[(size_t) into] = k;
    // the song's FX stay; a song with none takes the ones the kit was saved with
    if (std::all_of (songFx.begin(), songFx.end(), [] (const gg::SlotState& s) { return s.isEmpty(); }))
        for (int i = 0; i < gg::numBankSlots; ++i) songFx[(size_t) i] = k[gg::bankSlot (i)];
    pushSongFx();
    if (k.key >= 0) options.key = k.key;
    if (k.bpm > 0) setBpm (k.bpm);
    activeKit = into;
    renderKits();
    notify ("Loaded " + k.name + ".");
}

//==============================================================================
void GrooveGrabberProcessor::pushSongFx()
{
    for (auto& k : kits)
        for (int i = 0; i < gg::numBankSlots; ++i)
        {
            auto st = i < k.bankCount() ? songFx[(size_t) i] : gg::SlotState {};
            st.locked = false;                   // (nothing to lock: REGENERATE never touches them)
            k[gg::bankSlot (i)] = st;
        }
}

void GrooveGrabberProcessor::pullSongFx (int index)
{
    if (! juce::isPositiveAndBelow (index, (int) kits.size())) return;
    const auto& k = kits[(size_t) index];
    for (int i = 0; i < k.bankCount(); ++i)
        if (k[gg::bankSlot (i)].path == songFx[(size_t) i].path)     // (its knobs: the same sound, shaped)
            songFx[(size_t) i] = k[gg::bankSlot (i)];
}

int GrooveGrabberProcessor::songFxPads() const
{
    const int size = juce::isPositiveAndBelow (activeKit, (int) kits.size()) ? kits[(size_t) activeKit].size : options.kitSize;
    return gg::bankSizeFor (size);
}

int GrooveGrabberProcessor::songFxWaiting() const
{
    int n = 0;
    for (int i = songFxPads(); i < gg::numBankSlots; ++i) n += songFx[(size_t) i].isEmpty() ? 0 : 1;
    return n;
}

void GrooveGrabberProcessor::setFit (gg::SlotState& st, int fitBars) const
{
    st.fitBars = fitBars == 1 || fitBars == 2 || fitBars == 4 || fitBars == 8 ? fitBars : 0;
    gg::SoundInfo s;
    s.path = st.path;
    if (auto info = findSound (st.path)) s = *info;
    const auto fit = gg::fx::fitSettings (fxCatalog->get (s).type);
    st.fitAnchor = fit.anchor;
    st.fitStretch = fit.stretch;
}

float GrooveGrabberProcessor::fxTuneFor (const juce::String& path) const
{
    if (path.isEmpty() || options.key < 0 || ! options.tuneToKey) return 0.0f;
    gg::SoundInfo s;
    s.path = path;
    if (auto info = findSound (path)) s = *info;
    const auto item = fxCatalog->get (s);
    return gg::fx::keyTune (item.shape, item.type, options.key);
}

void GrooveGrabberProcessor::retuneFx (bool render)
{
    bool changed = false;
    auto retune = [this, &changed] (gg::SlotState& st)
    {
        const float t = fxTuneFor (st.path);
        if (std::abs (t - st.autoTune) > 0.001f) { st.autoTune = t; changed = true; }
    };
    for (auto& st : songFx) if (! st.isEmpty()) retune (st);
    for (auto& k : kits)
        for (auto s : { gg::Slot::fx1, gg::Slot::fx2, gg::Slot::fx3, gg::Slot::fx4 })
            if (! k[s].isEmpty()) retune (k[s]);
    pushSongFx();
    if (changed && render) { renderKits(); notify(); }
}

void GrooveGrabberProcessor::setSongFx (int index, const juce::String& path, int fitBars)
{
    if (! juce::isPositiveAndBelow (index, gg::numBankSlots)) return;
    songFx[(size_t) index] = {};
    songFx[(size_t) index].path = path;
    setFit (songFx[(size_t) index], fitBars);
    songFx[(size_t) index].autoTune = fxTuneFor (path);
    pushSongFx();
    renderKits();
    notify (path.isEmpty() ? "Cleared Song FX " + juce::String (index + 1) + "."
                           : "\"" + juce::File (path).getFileNameWithoutExtension() + "\" is on Song FX " + juce::String (index + 1)
                             + (index < songFxPads() ? " (note " + juce::String (gg::firstBankNote + index) + ") on every kit."
                                                     : ": a bigger KIT SIZE plays it."));
}

int GrooveGrabberProcessor::addSongFx (const juce::String& path, int fitBars)
{
    for (int i = 0; i < songFxPads(); ++i)
        if (songFx[(size_t) i].isEmpty()) { setSongFx (i, path, fitBars); return i; }
    return -1;
}

gg::Slot GrooveGrabberProcessor::freeKitFx() const
{
    if (! juce::isPositiveAndBelow (activeKit, (int) kits.size())) return gg::Slot::count;
    const auto& k = kits[(size_t) activeKit];
    for (auto s : { gg::Slot::fx1, gg::Slot::fx2, gg::Slot::fx3, gg::Slot::fx4 })
        if (gg::slotInKit (s, k.size) && k[s].isEmpty()) return s;
    return gg::Slot::count;
}

bool GrooveGrabberProcessor::putOnKit (const juce::String& path, gg::Slot slot, int fitBars)
{
    auto* k = getActiveKit();
    if (k == nullptr || ! gg::slotInKit (slot, k->size) || gg::slotCat (slot) != gg::Cat::fx || gg::isBankSlot (slot)) return false;
    selectedSlot = slot;
    setSlotSound (activeKit, slot, path);
    setFit ((*k)[slot], fitBars);
    if (fitBars > 0) renderKits();
    notify ("\"" + juce::File (path).getFileNameWithoutExtension() + "\" is on " + k->name + "'s " + gg::slotName (slot) + ".");
    return true;
}

//==============================================================================
void GrooveGrabberProcessor::renderKits()
{
    const int generation = ++renderGeneration;
    const double sr = player.getSampleRate() > 0 ? player.getSampleRate() : 44100.0;
    auto copy = kits;
    if (copy.empty()) return;          // nothing to render (a fresh instance, e.g. while a DAW scans plug-ins)
    const int active = juce::jlimit (0, (int) copy.size() - 1, activeKit);
    // the kit you're looking at first, then the others
    std::vector<int> order { active };
    for (int i = 0; i < (int) copy.size(); ++i) if (i != active) order.push_back (i);
    for (int i : order)
    {
        if (i >= (int) playables.size() || i >= (int) copy.size()) continue;
        runInBackground ([this, a = alive, generation, kit = copy[(size_t) i], i, sr]
        {
            if (! a->load() || renderGeneration.load() != generation) return;
            auto pk = gg::buildPlayable (kit, sr);
            juce::MessageManager::callAsync ([this, a, generation, pk, i]
            {
                if (! a->load() || renderGeneration.load() != generation) return;
                playables[(size_t) i] = pk;
                if (i == activeKit) updatePlayerKit();
                // (MANUALLY PICK: the pad plays its new sound as soon as it's ready, tuned and trimmed like the kit's)
                if (i == activeKit && auditionAfterRender >= 0)
                {
                    auditionSlot ((gg::Slot) auditionAfterRender);
                    auditionAfterRender = -1;
                }
                sendChangeMessage();
            });
        });
    }
}

void GrooveGrabberProcessor::auditionSlot (gg::Slot slot)
{
    selectedSlot = slot;
    const int note = gg::mainNoteForSlot (slot);
    if (note >= 0) player.trigger (note, 0.9f);
}

void GrooveGrabberProcessor::previewFile (const juce::String& path, gg::Cat cat)
{
    const double sr = player.getSampleRate() > 0 ? player.getSampleRate() : 44100.0;
    runInBackground ([this, a = alive, path, cat, sr]
    {
        auto buf = std::make_shared<juce::AudioBuffer<float>> (gg::render::sound (path, cat, {}, sr));
        juce::MessageManager::callAsync ([this, a, buf] { if (a->load()) player.playPreview (buf); });
    });
}

//==============================================================================
double GrooveGrabberProcessor::songBpm() const
{
    return options.bpm > 0 ? options.bpm : options.style().bpm;
}

void GrooveGrabberProcessor::stopPreview()
{
    player.playPreview (std::make_shared<juce::AudioBuffer<float>> (2, 64));     // (silence takes its place)
}

juce::File GrooveGrabberProcessor::fxFileToDrag (const juce::String& path, gg::fx::Type type, int fitBars)
{
    const float tune = fxTuneFor (path);
    if (fitBars <= 0 && std::abs (tune) < 0.005f) return juce::File (path);      // as it is: the original
    gg::RenderParams p;
    p.tune = tune;
    p.normalise = false;
    const double bpm = songBpm();
    if (fitBars > 0)
    {
        const auto fit = gg::fx::fitSettings (type);
        p.fitBeats = 4.0 * fitBars;
        p.fitBpm = bpm;
        p.fitAnchor = fit.anchor;
        p.fitStretch = fit.stretch;
    }
    const auto audio = gg::render::sound (path, gg::Cat::fx, p, 44100.0);
    if (audio.getNumSamples() == 0) return juce::File (path);
    juce::String name = juce::File (path).getFileNameWithoutExtension() + " (";
    if (fitBars > 0) name << fitBars << (fitBars == 1 ? " bar" : " bars") << " at " << juce::String (bpm, 0) << " BPM";
    if (std::abs (tune) >= 0.005f) name << (fitBars > 0 ? ", " : "") << (tune > 0 ? "+" : "") << juce::String (tune, 1) << " st to " << gg::keyShortName (options.key);
    name << ")";
    const auto dir = gg::paths::documentsDir().getChildFile ("FX Renders");
    dir.createDirectory();
    const auto f = dir.getChildFile (gg::paths::safeFileName (name, 90) + ".wav");
    f.deleteFile();
    if (auto os = std::unique_ptr<juce::OutputStream> (f.createOutputStream().release()))
    {
        juce::WavAudioFormat wav;
        if (std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), 44100.0, 2, 24, {}, 0)); w != nullptr)
        {
            os.release();
            w->writeFromAudioSampleBuffer (audio, 0, audio.getNumSamples());
            return f;
        }
    }
    return juce::File (path);
}

double GrooveGrabberProcessor::hearFxInTime (const juce::String& path, gg::fx::Type type, int fitBars)
{
    const double sr = player.getSampleRate() > 0 ? player.getSampleRate() : 44100.0;
    const double bpm = songBpm();
    auto groove = buildGroove();                     // (as BUILD plays it: half / double time too)
    std::optional<gg::Kit> kit;
    if (auto* k = getActiveKit(); k != nullptr && k->isValid()) kit = *k;
    const float swing = player.getSwing();
    if (player.isGroovePlaying()) { player.setGroovePlaying (false); sendChangeMessage(); }

    // tuned to the key, fit to the bars, as the pads play it
    gg::RenderParams params;
    params.tune = fxTuneFor (path);
    if (fitBars > 0)
    {
        const auto fit = gg::fx::fitSettings (type);
        params.fitBeats = 4.0 * fitBars;
        params.fitBpm = bpm;
        params.fitAnchor = fit.anchor;
        params.fitStretch = fit.stretch;
    }

    // how long it'll run (to say so at once): the file's length is near enough
    double guess = 8.0;
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        if (std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (juce::File (path))); r != nullptr && r->sampleRate > 0)
            guess = gg::fx::place (type, fitBars > 0 ? juce::jmax ((double) r->lengthInSamples / r->sampleRate, fitBars * 240.0 / bpm)
                                                     : (double) r->lengthInSamples / r->sampleRate, 0, bpm).totalBeats * 60.0 / bpm;
    }

    runInBackground ([this, a = alive, path, type, sr, bpm, groove, kit, swing, params]
    {
        if (! a->load()) return;
        const auto fxBuf = gg::render::sound (path, gg::Cat::fx, params, sr);
        if (fxBuf.getNumSamples() == 0) return;
        // where it peaks and where it really ends (tails under -40 dB don't count)
        int peakAt = 0, endAt = fxBuf.getNumSamples();
        float peak = 0;
        for (int i = 0; i < fxBuf.getNumSamples(); ++i)
        {
            const float v = std::abs (fxBuf.getSample (0, i));
            if (v > peak) { peak = v; peakAt = i; }
        }
        while (endAt > peakAt + 1 && std::abs (fxBuf.getSample (0, endAt - 1)) < peak * 0.01f) --endAt;
        const auto place = gg::fx::place (type, endAt / sr, peakAt / sr, bpm);
        const double spb = 60.0 / bpm * sr;
        const int total = (int) (place.totalBeats * spb);
        auto mix = std::make_shared<juce::AudioBuffer<float>> (2, total);
        mix->clear();

        if (kit.has_value() && groove != nullptr)
        {
            // the groove, as BUILD plays it
            gg::KitPlayer offline;
            offline.prepare (sr, 512);
            offline.setFollowHost (false);
            offline.setKit (gg::buildPlayable (*kit, sr));
            offline.setGroove (groove.get());
            offline.setTempo (bpm);
            offline.setSwing (swing);
            offline.setVolume (0.75f);
            offline.setGroovePlaying (true);
            juce::AudioBuffer<float> block (2, 512);
            juce::MidiBuffer none;
            for (int pos = 0; pos < total; pos += 512)
            {
                const int n = juce::jmin (512, total - pos);
                block.setSize (2, n, false, false, true);
                block.clear();
                offline.process (block, none, {});
                for (int ch = 0; ch < 2; ++ch) mix->addFrom (ch, pos, block, ch, 0, n);
            }
        }
        else
        {
            // no kits yet: a click on every beat, louder on the one
            const int clickLen = (int) (sr * 0.03);
            for (int beat = 0; beat < (int) place.totalBeats; ++beat)
            {
                const int at = (int) (beat * spb);
                const float level = beat % 4 == 0 ? 0.35f : 0.18f;
                for (int i = 0; i < clickLen && at + i < total; ++i)
                {
                    const float v = std::sin (juce::MathConstants<float>::twoPi * (beat % 4 == 0 ? 1500.0f : 1000.0f) * (float) (i / sr))
                                  * level * (1.0f - (float) i / (float) clickLen);
                    for (int ch = 0; ch < 2; ++ch) mix->addSample (ch, at + i, v);
                }
            }
        }

        // the effect, where it goes
        const int start = (int) std::round (place.startBeat * spb);
        for (int ch = 0; ch < 2; ++ch)
        {
            const int src = juce::jmin (ch, fxBuf.getNumChannels() - 1);
            const int n = juce::jmin (fxBuf.getNumSamples(), total - start);
            if (n > 0) mix->addFrom (ch, start, fxBuf, src, 0, n, 0.9f);
        }
        const int fade = juce::jmin (total, (int) (sr * 0.3));
        mix->applyGainRamp (total - fade, fade, 1.0f, 0.0f);
        juce::MessageManager::callAsync ([this, a, mix] { if (a->load()) player.playPreview (mix); });
    });
    return guess;
}

//==============================================================================
void GrooveGrabberProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::String text;
    if (juce::MessageManager::existsAndIsCurrentThread())
    {
        text = makeState();
        const juce::ScopedLock sl (snapshotLock);
        stateSnapshot = text;
    }
    else
    {
        // some hosts save from another thread: hand over the last state the message thread made
        const juce::ScopedLock sl (snapshotLock);
        text = stateSnapshot.isNotEmpty() ? stateSnapshot : juce::String ("{}");
    }
    dest.replaceAll (text.toRawUTF8(), text.getNumBytesAsUTF8());
}

juce::String GrooveGrabberProcessor::makeState()
{
    auto* o = new juce::DynamicObject();
    o->setProperty ("version", 1);
    o->setProperty ("description", description);
    o->setProperty ("genreByHand", genreByHand);
    o->setProperty ("song", songName);
    o->setProperty ("options", options.toVar());
    juce::Array<juce::var> k;
    for (auto& kit : kits) k.add (kit.toVar());
    o->setProperty ("kits", k);
    o->setProperty ("active", activeKit);
    o->setProperty ("slot", gg::slotId (selectedSlot));
    o->setProperty ("groove", grooveId);
    // the hits as 1.0.9 to 1.0.18 wrote them (so those versions still read a song saved here), the swing beside them
    auto* edits = new juce::DynamicObject();
    auto* swings = new juce::DynamicObject();
    auto* barCounts = new juce::DynamicObject();
    auto* halves = new juce::DynamicObject();
    for (const auto& [id, g] : grooveEdits)
    {
        edits->setProperty (id, gg::hitsToVar (g->hits));
        swings->setProperty (id, (double) g->swing);
        barCounts->setProperty (id, g->bars);
        halves->setProperty (id, g->halfSpeed);
    }
    o->setProperty ("grooveEdits", juce::var (edits));
    o->setProperty ("grooveSwing", juce::var (swings));
    o->setProperty ("grooveBars", juce::var (barCounts));      // (1.0.35: - BAR / + BAR, half / double time)
    o->setProperty ("grooveHalfSpeed", juce::var (halves));    // (1.0.36: HALF SPEED)
    o->setProperty ("timeFeel", timeFeel);
    auto* purposed = new juce::DynamicObject();
    for (const auto& [id, tips] : coachOnPurpose)
    {
        juce::Array<juce::var> a;
        for (const auto& t : tips) a.add (t);
        purposed->setProperty (id, a);
    }
    o->setProperty ("coachOnPurpose", juce::var (purposed));
    {
        juce::Array<juce::var> bank;
        for (const auto& st : songFx) bank.add (st.isEmpty() ? juce::var() : st.toVar());
        o->setProperty ("songFx", bank);
    }
    o->setProperty ("swing", player.getSwing());
    o->setProperty ("volume", player.getVolume());
    o->setProperty ("follow", player.isFollowingHost());
    return juce::JSON::toString (juce::var (o), true);
}

void GrooveGrabberProcessor::setStateInformation (const void* data, int size)
{
    if (data == nullptr || size <= 0) return;
    const auto text = juce::String::fromUTF8 (static_cast<const char*> (data), size);
    if (juce::MessageManager::existsAndIsCurrentThread()) applyState (text);
    else juce::MessageManager::callAsync ([this, a = alive, text] { if (a->load()) applyState (text); });
}

void GrooveGrabberProcessor::applyState (const juce::String& text)
{
    const auto v = juce::JSON::parse (text);
    if (! v.isObject()) return;
    description = v["description"].toString();
    genreByHand = (bool) v.getProperty ("genreByHand", false);
    songName = v["song"].toString();
    options = gg::KitOptions::fromVar (v["options"]);
    understood = gg::parseDescription (description);
    gg::resolveDescription (understood, (int) options.genre, genreByHand, true);
    kits.clear();
    if (auto* a = v["kits"].getArray())
        for (auto& item : *a)
        {
            if (kits.size() >= playables.size()) break;      // four kits, never more
            kits.push_back (gg::Kit::fromVar (item));
        }
    activeKit = juce::jlimit (0, juce::jmax (0, (int) kits.size() - 1), (int) v["active"]);
    const auto s = gg::slotFromId (v["slot"].toString());
    selectedSlot = s == gg::Slot::count ? gg::Slot::kick : s;
    // your edited grooves (a project without any gets the originals back)
    {
        std::map<juce::String, std::shared_ptr<const gg::Groove>> restored;
        if (auto* edits = v["grooveEdits"].getDynamicObject())
            for (const auto& prop : edits->getProperties())
            {
                const auto id = prop.name.toString();
                if (restored.size() >= 64) continue;
                // a built-in groove, or one of your grooves on this computer (changes you hadn't saved into it)
                const auto mine = gg::mygrooves::isMine (id) ? gg::mygrooves::find (id) : nullptr;
                if (gg::mygrooves::isMine (id) && mine == nullptr) continue;
                const auto& original = mine != nullptr ? *mine : gg::grooveFor (id);
                if (original.id != id) continue;
                // its length ("grooveBars", 1.0.35; before that, the original's)
                int bars = original.bars;
                const auto bv = v["grooveBars"][prop.name];
                if (bv.isInt() || bv.isInt64() || bv.isDouble()) bars = juce::jlimit (1, gg::maxBars, (int) bv);
                auto sized = original;
                sized.bars = bars;
                bool half = original.halfSpeed;                // (1.0.36's "grooveHalfSpeed")
                if (const auto hv = v["grooveHalfSpeed"][prop.name]; hv.isBool()) half = (bool) hv;
                // the hits, and the swing beside them in "grooveSwing" (songs from before 1.0.19 have none: the original's)
                auto hits = gg::hitsFromVar (prop.value, sized);
                float swing = original.swing;
                const auto sv = v["grooveSwing"][prop.name];
                if (sv.isDouble() || sv.isInt() || sv.isInt64())
                    if (const double d = sv; std::isfinite (d)) swing = (float) juce::jlimit (0.0, 0.5, d);
                if (gg::sameHits (hits, original.hits) && std::abs (swing - original.swing) < 1.0e-4f && bars == original.bars
                    && half == original.halfSpeed) continue;
                auto g = std::make_shared<gg::Groove> (original);
                g->hits = std::move (hits);
                g->swing = swing;
                g->bars = bars;
                g->halfSpeed = half;
                restored[id] = std::move (g);
            }
        const auto now = juce::Time::getMillisecondCounter();
        for (auto& [id, g] : grooveEdits) retiredGrooves.push_back ({ g, now });
        grooveEdits = std::move (restored);
    }
    {
        // COACH MY BEAT's ON PURPOSE tips for the song's patterns (a few short ids each)
        coachOnPurpose.clear();
        if (auto* o = v["coachOnPurpose"].getDynamicObject())
            for (const auto& prop : o->getProperties())
                if (auto* a = prop.value.getArray(); a != nullptr && coachOnPurpose.size() < 256)
                {
                    juce::StringArray ids;
                    for (const auto& x : *a)
                        if (x.isString() && x.toString().length() <= 40 && ids.size() < 64) ids.addIfNotAlreadyThere (x.toString());
                    if (! ids.isEmpty()) coachOnPurpose[prop.name.toString().substring (0, 80)] = ids;
                }
    }
    // the Song FX bank (a song from before 1.0.31 has none)
    for (auto& st : songFx) st = {};
    if (auto* bank = v["songFx"].getArray())
        for (int i = 0; i < juce::jmin (gg::numBankSlots, bank->size()); ++i)
            if ((*bank)[i].isObject()) songFx[(size_t) i] = gg::SlotState::fromVar ((*bank)[i]);
    pushSongFx();
    timeFeel = juce::jlimit (-1, 1, (int) v.getProperty ("timeFeel", 0));        // (before the groove: it plays that way)
    setGrooveId (v.getProperty ("groove", "boombap1").toString());
    player.setSwing ((float) (double) v.getProperty ("swing", (double) player.getSwing()));
    player.setVolume ((float) (double) v.getProperty ("volume", 0.9));
    player.setFollowHost ((bool) v.getProperty ("follow", true));
    if (options.bpm > 0) player.setTempo (options.bpm);
    tuneUntunedPads (false);
    renderKits();
    notify();
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new GrooveGrabberProcessor();
}
