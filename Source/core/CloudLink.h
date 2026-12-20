// Groove Grabber - the Grabber Audio Cloud (working away from home). No UI: the CLOUD panel (ui/CloudPanel) shows it.
//
// The home computer (with the samples) puts what it measured about every sound in the cloud (kind "gg.library", a
// gzipped file: the SoundInfo fields the kit generator reads, your marks and the FX sorting; no audio). The laptop
// ("away") picks kits from that list with the same rules, so a kit picked on the trip is made of your real sounds at
// home. Saved kits (MY KITS) go up as "gg.kit" and come down into Documents/Groove Grabber/Kits (Song Savant's drum
// card reads them there); My Grooves as "gg.groove", with the coach's ON PURPOSE marks for them. A kit or groove the
// cloud changes is always backed up first. Nothing about the cloud happens until it's turned on
// (ga::loadSettings().isOn()); it works offline and catches up.
#pragma once

#include "Fx.h"
#include "Grooves.h"
#include "Kit.h"
#include "SampleRender.h"
#include <grabber_cloud/grabber_cloud.h>
#include <juce_events/juce_events.h>
#include <map>
#include <memory>
#include <optional>
#include <set>

namespace gg::cloud
{
    // ---- the home computer's sounds
    // Every sound a kit could use (not hidden, not "never use"), where it is in the portable form (found by its drive
    // on any computer), with the FX sorting. Thousands of sounds: a few hundred KB.
    struct HomeLibrary
    {
        SoundList sounds;                                   // paths: the portable form
        std::map<juce::String, juce::var> fx;               // portable path -> the FX sorting (fx::Catalog::toCloud)
        juce::String computer;                              // "Home PC"
        juce::Time made;
        const SoundInfo* find (const juce::String& portablePath) const;     // (after index())
        void index();
    private:
        std::map<juce::String, size_t> byPath;
    };
    juce::MemoryBlock packLibrary (const HomeLibrary&);
    // `here`: the library's sounds (this computer's paths) and those on drives that aren't plugged in (portable)
    HomeLibrary homeLibraryOf (const SoundList& here, const SoundList& notConnected, const fx::Catalog*,
                               const juce::String& computer, const std::vector<ga::Volume>&);
    std::optional<HomeLibrary> unpackLibrary (const juce::MemoryBlock&);

    // Away: the home computer's sounds where they are on this computer (the drive plugged in: the file; otherwise
    // the portable form, played by a stand-in)
    struct AwayLibrary
    {
        SoundListPtr sounds;
        std::map<juce::String, juce::var> fx;               // path here -> the FX sorting
        int notHere = 0;                                    // sounds whose drive isn't plugged in here
        juce::String computer;
        juce::Time made;
    };
    AwayLibrary placeHere (const HomeLibrary&, const std::vector<ga::Volume>&);

    // ---- kits and grooves: keeping a folder and the cloud in step (a pure step, so the tests can check it)
    struct ItemState                                        // what this computer last knew of an item in the cloud
    {
        int rev = 0;
        juce::String hash;                                  // its text's SHA-256 then (the file's, and the cloud's)
    };
    using ItemStates = std::map<juce::String, ItemState>;
    juce::String hashOf (const juce::String& text);

    struct Plan
    {
        std::vector<ga::Item> download;                     // write here (new, or changed on the other computer)
        juce::StringArray upload;                           // ids changed here (or new here): send them
        juce::StringArray keepBoth;                         // changed on both: yours becomes a copy, theirs comes down
        juce::StringArray removeHere;                       // deleted on the other computer (and not changed here since)
    };
    // `cloud`: the cloud's items (ga::Sync::items); `here`: id -> the file's text; `clashing`: ids waiting for the owner
    Plan plan (const std::vector<ga::Item>& cloud, const std::map<juce::String, juce::String>& here,
               const ItemStates&, const juce::StringArray& clashing);

    inline constexpr const char* kitKind = "gg.kit";
    inline constexpr const char* grooveKind = "gg.groove";
    inline constexpr const char* libraryKind = "gg.library";
    inline constexpr const char* packedKind = "gg.packed";
    inline constexpr const char* onPurposeId = "on-purpose";    // (a gg.groove: the coach's marks for My Grooves)

    // ---- the link (one per program: juce::SharedResourcePointer<Link>)
    class Link
    {
    public:
        Link();
        ~Link();

        static bool isOn()                        { return ga::loadSettings().isOn(); }
        static bool isHome()                      { const auto s = ga::loadSettings(); return s.isOn() && s.role == ga::Role::home; }
        static bool isAway()                      { const auto s = ga::loadSettings(); return s.isOn() && s.role == ga::Role::away; }

        void start();                             // when the cloud is on: syncs now and every few minutes (more than once is fine)

        // Turning it on and off (they talk to the cloud: call them off the message thread). "" or what went wrong.
        juce::String turnOn (ga::Role, juce::String& codeOut);
        juce::String join (const juce::String& typedCode, ga::Role);
        void turnOff();                           // this computer only: the cloud keeps everything
        void setRole (ga::Role);

        // ---- the home list
        // The home computer, after a scan or a sorting (any thread; the same list again is not sent)
        void publishLibrary (const SoundList& here, const SoundList& notConnected, const fx::Catalog*);
        std::shared_ptr<const HomeLibrary> homeLibrary();       // away: the last one that came down (null: none yet)
        // Away: the home list placed on this computer (placed again when a drive comes or goes); null: none
        std::shared_ptr<const AwayLibrary> awayLibrary();

        // ---- hearing a kit away from home: its own files when the drive is there; else its sounds packed for the trip;
        // else stand-ins made to their measurements (render::setSubstitute: this link is the substitute)
        // TAKE ON TRIP (the home computer, MY KITS): a saved kit's real sounds go up (each one up to 8 s, as FLAC)
        bool isPacked (const juce::String& kitId) const    { return sync.item (packedKind, kitId).has_value(); }
        void takeOnTrip (const Kit&, bool take);          // (reads and packs the sounds in the background)
        bool isPacking() const noexcept                    { return packing.load() > 0; }
        bool isPacking (const juce::String& kitId) const   { const juce::ScopedLock sl (packedLock); return packingIds.count (kitId) > 0; }
        std::optional<render::Substitute> substituteFor (const juce::String& path);
        // How a sound is heard on this computer (quick: nothing is read or made)
        enum class Heard { file, packed, standIn, silent };
        Heard heardAs (const juce::String& path);
        // How many of a kit's sounds are heard by stand-ins here (a "sketch kit"); 0: all real (or packed)
        int standIns (const Kit&);

        // ---- kits and grooves (the message thread)
        void kitsChanged()                        { keepInStep(); }     // a kit saved, renamed, starred
        void kitDeleted (const juce::String& kitId);
        void groovesChanged()                     { keepInStep(); }     // a My Groove saved, changed, renamed, restored
        void grooveDeleted (const juce::String& grooveId);
        void onPurposeChanged (const juce::String& json);              // the settings' "coachOnPurpose"
        void keepInStep();                        // the Kits folder and My Grooves <-> the cloud (after every sync too)

        struct Clash
        {
            juce::String kind, id, name, otherComputer;
            juce::Time mine, theirs;
        };
        std::vector<Clash> clashes();
        enum class Keep { mine, theirs, both };
        void keep (const juce::String& kind, const juce::String& id, Keep);

        // ---- how it's going (for the panel)
        void syncNow()                            { sync.syncSoon(); }
        juce::String lastError() const            { return sync.lastError(); }
        juce::int64 lastSynced() const            { return sync.lastSynced(); }
        int waiting() const                       { return sync.waiting(); }
        std::vector<ga::Item> computers() const   { return sync.items ("device"); }
        juce::String computerName (const juce::String& deviceId) const;

        // Something changed (on the message thread)
        struct Listener
        {
            virtual ~Listener() = default;
            virtual void cloudChanged() {}
            virtual void homeLibraryChanged() {}                               // (away) a new home list, or a drive came or went
            virtual void kitsArrived() {}                                      // the cloud wrote or removed kits in the Kits folder
            virtual void groovesArrived (std::vector<std::shared_ptr<const Groove>> replaced) { (void) replaced; }
            virtual void onPurposeArrived (const juce::String& json) { (void) json; }
            virtual void soundsArrived() {}                                    // (away) a packed kit's sounds came down
        };
        void addListener (Listener* l)            { listeners.add (l); }
        void removeListener (Listener* l)         { listeners.remove (l); }

        ga::Sync sync { "gg", { "gg" } };

    private:
        juce::ListenerList<Listener> listeners;
        juce::CriticalSection libraryLock;
        std::shared_ptr<const HomeLibrary> library;
        std::shared_ptr<const AwayLibrary> away;
        juce::String libraryHash, awayDrives;
        juce::CriticalSection publishLock;
        bool started = false;
        mutable juce::CriticalSection packedLock;
        std::map<juce::String, juce::File> packedSounds;    // away: portable path -> its packed file here
        std::set<juce::String> packingIds;                  // (home) kits being packed now
        std::atomic<int> packing { 0 };
        juce::ThreadPool packer { juce::ThreadPoolOptions{}.withThreadName ("GG pack").withNumberOfThreads (1)
                                                           .withDesiredThreadPriority (juce::Thread::Priority::low) };

        void fetchPacked();                       // (the sync thread, away) packed kits' sounds not here yet: download them
        void packKit (const Kit&);                // (the packer thread) the home computer: a kit's sounds up
        void refreshPacked();                     // (home) a packed kit changed since: pack it again; deleted: unpack

        juce::File stateFile() const              { return sync.folder().getChildFile ("kits-and-grooves.json"); }
        std::map<juce::String, ItemStates> loadStates (const juce::String& account) const;
        void storeStates (const std::map<juce::String, ItemStates>&, const juce::String& account) const;
        void fetchLibrary();                      // (the sync thread) a newer home list: download it
        void changedOnSyncThread();
        void stepKits (ItemStates&);
        void stepGrooves (ItemStates&, std::vector<std::shared_ptr<const Groove>>& replaced, bool& changed);
        bool writeHere (const juce::String& kind, const ga::Item&, std::vector<std::shared_ptr<const Groove>>& replaced);
        void copyAsMine (const juce::String& kind, const juce::String& id, ItemStates&);
        JUCE_DECLARE_WEAK_REFERENCEABLE (Link)
        JUCE_DECLARE_NON_COPYABLE (Link)
    };
}
