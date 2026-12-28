#include "CloudLink.h"
#include "Drives.h"
#include "Kit.h"
#include "MyGrooves.h"
#include "KitPlayer.h"
#include "StandIn.h"
#include <set>

namespace gg::cloud
{
    namespace
    {
        constexpr int libraryMagic = 0x47474c31;      // "GGL1"
        constexpr int libraryFormat = 1;
        constexpr int soundStream = 4;                // SoundInfo::write's layout (the library cache reads it as version 4)
        constexpr int biggestItem = 1400000;          // the cloud takes up to about 1.5 MB of text per item

        // the account the saved states belong to (a fingerprint of the code, never the code)
        juce::String accountNow()
        {
            const auto code = ga::loadSettings().code;
            return code.isEmpty() ? juce::String() : hashOf ("grabber-audio-cloud:" + code).substring (0, 16);
        }

        juce::String drivesSignature (const std::vector<ga::Volume>& vols)
        {
            juce::String s;
            for (auto& v : vols) s << v.id << "=" << v.root.getFullPathName() << ";";
            return s;
        }

        juce::String plainError (const ga::Connection::Reply& r)
        {
            if (r.ok) return {};
            if (r.offline()) return "Couldn't reach the cloud. Check the internet connection and try again.";
            if (r.error == "unknown-code" || r.error == "bad-code") return "That code isn't right. Check it on your other computer (CLOUD > SHOW MY CODE).";
            return "The cloud said: " + r.error;
        }

        juce::String copyName (const juce::String& name)
        {
            return (name + " (" + ga::loadSettings().deviceName + ")").substring (0, 60);
        }
    }

    juce::String hashOf (const juce::String& text)
    {
        return juce::SHA256 (text.toRawUTF8(), text.getNumBytesAsUTF8()).toHexString();
    }

    //==============================================================================
    // the home list

    HomeLibrary homeLibraryOf (const SoundList& here, const SoundList& notConnected, const fx::Catalog* catalog,
                               const juce::String& computer, const std::vector<ga::Volume>& vols)
    {
        HomeLibrary h;
        h.computer = computer;
        h.made = juce::Time::getCurrentTime();
        h.sounds.reserve (here.size() + notConnected.size());
        for (auto& s : here)
        {
            if (! s.isUsable()) continue;
            auto c = s;
            c.path = drives::portable (s.path, vols);
            if (c.cat == Cat::fx && catalog != nullptr)
                if (auto v = catalog->toCloud (s.path); v.isObject()) h.fx[c.path] = v;
            h.sounds.push_back (std::move (c));
        }
        for (auto& s : notConnected)
            if (s.isUsable()) h.sounds.push_back (s);         // (already portable)
        return h;
    }

    juce::MemoryBlock packLibrary (const HomeLibrary& h)
    {
        // (no time in it: the same sounds make the same file, so an unchanged list isn't sent again)
        juce::MemoryOutputStream out;
        {
            juce::GZIPCompressorOutputStream zip (out, 6);
            zip.writeInt (libraryMagic);
            zip.writeInt (libraryFormat);
            zip.writeInt (soundStream);
            zip.writeString (h.computer);
            zip.writeInt ((int) h.sounds.size());
            for (auto& s : h.sounds) s.write (zip);
            juce::DynamicObject::Ptr fx = new juce::DynamicObject();
            for (auto& [path, v] : h.fx) fx->setProperty (path, v);
            zip.writeString (juce::JSON::toString (juce::var (fx.get()), true));
        }
        return out.getMemoryBlock();
    }

    std::optional<HomeLibrary> unpackLibrary (const juce::MemoryBlock& bytes)
    {
        juce::MemoryInputStream in (bytes, false);
        juce::GZIPDecompressorInputStream unzip (in);
        if (unzip.readInt() != libraryMagic || unzip.readInt() != libraryFormat) return {};
        const int stream = unzip.readInt();
        if (stream < 4 || stream > soundStream) return {};          // (a newer Groove Grabber at home: update this one)
        HomeLibrary h;
        h.computer = unzip.readString();
        const int count = unzip.readInt();
        if (count < 0 || count > 2000000) return {};
        h.sounds.reserve ((size_t) juce::jmin (count, 200000));
        for (int i = 0; i < count; ++i)
        {
            SoundInfo s;
            if (unzip.isExhausted() || ! s.read (unzip, stream)) return {};
            s.findNoteInName();              // (a note its name gives: not in the list, worked out here)
            h.sounds.push_back (std::move (s));
        }
        const auto fx = juce::JSON::parse (unzip.readString());
        if (auto* o = fx.getDynamicObject())
            for (auto& p : o->getProperties()) h.fx[p.name.toString()] = p.value;
        h.index();
        return h;
    }

    void HomeLibrary::index()
    {
        byPath.clear();
        for (size_t i = 0; i < sounds.size(); ++i) byPath[sounds[i].path] = i;
    }

    const SoundInfo* HomeLibrary::find (const juce::String& portablePath) const
    {
        const auto it = byPath.find (portablePath);
        return it != byPath.end() ? &sounds[it->second] : nullptr;
    }

    AwayLibrary placeHere (const HomeLibrary& h, const std::vector<ga::Volume>& vols)
    {
        AwayLibrary a;
        a.computer = h.computer;
        a.made = h.made;
        auto list = std::make_shared<SoundList>();
        list->reserve (h.sounds.size());
        for (auto& s : h.sounds)
        {
            auto c = s;
            const auto placed = drives::place (s.path, vols);
            c.path = placed.path;
            if (! placed.connected) ++a.notHere;
            if (const auto it = h.fx.find (s.path); it != h.fx.end()) a.fx[c.path] = it->second;
            list->push_back (std::move (c));
        }
        a.sounds = std::move (list);
        return a;
    }

    //==============================================================================
    // kits and grooves

    Plan plan (const std::vector<ga::Item>& cloud, const std::map<juce::String, juce::String>& here,
               const ItemStates& states, const juce::StringArray& clashing)
    {
        Plan p;
        std::set<juce::String> inCloud;
        for (auto& item : cloud)
        {
            inCloud.insert (item.id);
            if (clashing.contains (item.id)) continue;
            const auto cloudHash = hashOf (item.data);
            const auto st = states.find (item.id);
            const auto file = here.find (item.id);
            if (file == here.end())
            {
                // not here: new from the other computer (or, deleted here, not sent yet: kitDeleted / grooveDeleted
                // remove it from the cloud at once, so this is the other computer's)
                p.download.push_back (item);
                continue;
            }
            const auto hereHash = hashOf (file->second);
            if (hereHash == cloudHash) continue;
            const bool knew = st != states.end();
            const bool changedThere = ! knew || st->second.hash != cloudHash;
            const bool changedHere = ! knew || st->second.hash != hereHash;
            if (changedThere && ! changedHere) p.download.push_back (item);
            else if (changedHere && ! changedThere) p.upload.add (item.id);
            else p.keepBoth.add (item.id);              // both (or one this computer never synced, different there)
        }
        for (auto& [id, text] : here)
        {
            if (inCloud.count (id) > 0 || clashing.contains (id)) continue;
            const auto st = states.find (id);
            if (st == states.end()) p.upload.add (id);                          // new here
            else if (st->second.hash == hashOf (text)) p.removeHere.add (id);   // deleted there, unchanged here
            else p.upload.add (id);                                             // deleted there, but changed here: keep it
        }
        return p;
    }

    //==============================================================================
    // the link

    Link::Link()
    {
        sync.onChanged = [this] { changedOnSyncThread(); };
        render::setSubstitute ([this] (const juce::String& path) { return substituteFor (path); });
    }

    Link::~Link()
    {
        render::setSubstitute (nullptr);
        sync.onChanged = nullptr;
        sync.stopBackground();
        packer.removeAllJobs (true, 30000);
    }

    void Link::start()
    {
        if (! isOn()) return;
        if (! started)
        {
            started = true;
            sync.describeThisComputer();
        }
        // a home list that came down earlier (kept on disk) is there straight away
        if (isAway() && homeLibrary() == nullptr)
        {
            const auto cached = sync.folder().getChildFile ("home-library.gz");
            juce::MemoryBlock bytes;
            if (cached.loadFileAsData (bytes))
                if (auto h = unpackLibrary (bytes))
                {
                    if (auto item = sync.item (libraryKind, "home"))
                        h->made = juce::Time ((juce::int64) juce::JSON::parse (item->data).getProperty ("made", 0));
                    const juce::ScopedLock sl (libraryLock);
                    library = std::make_shared<const HomeLibrary> (std::move (*h));
                    libraryHash = ga::Connection::hashOf (bytes);
                    away = nullptr;
                }
        }
        if (isAway()) fetchPacked();              // (only what's here already: downloading waits for the sync thread)
        sync.startBackground();
        sync.syncSoon();
        // kits and My Grooves saved before the cloud was on go up now, not only after the next save
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self] { if (auto* l = self.get()) l->keepInStep(); });
    }

    juce::String Link::computerName (const juce::String& deviceId) const
    {
        for (auto& d : computers()) if (d.id == deviceId) return d.name;
        return {};
    }

    juce::String Link::turnOn (ga::Role role, juce::String& codeOut)
    {
        const auto r = ga::startCloud (role, codeOut);
        if (r.ok) { started = false; start(); }
        return plainError (r);
    }

    juce::String Link::join (const juce::String& typedCode, ga::Role role)
    {
        const auto r = ga::joinCloud (typedCode, role);
        if (r.ok) { started = false; start(); }
        return plainError (r);
    }

    void Link::turnOff()
    {
        sync.stopBackground();
        ga::leaveCloud();
        started = false;
        {
            const juce::ScopedLock sl (libraryLock);
            library = nullptr;
            away = nullptr;
            libraryHash.clear();
        }
        listeners.call ([] (Listener& l) { l.homeLibraryChanged(); });
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }

    void Link::setRole (ga::Role role)
    {
        auto s = ga::loadSettings();
        if (s.role == role) return;
        s.role = role;
        ga::saveSettings (s);
        sync.describeThisComputer();
        listeners.call ([] (Listener& l) { l.homeLibraryChanged(); });
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }

    void Link::changedOnSyncThread()
    {
        if (isAway())
        {
            fetchLibrary();
            fetchPacked();
        }
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self]
        {
            if (auto* l = self.get())
            {
                l->keepInStep();
                l->listeners.call ([] (Listener& x) { x.cloudChanged(); });
            }
        });
    }

    //==============================================================================
    // the home list

    void Link::publishLibrary (const SoundList& here, const SoundList& notConnected, const fx::Catalog* catalog)
    {
        if (! isHome()) return;
        const juce::ScopedLock sl (publishLock);
        const auto settings = ga::loadSettings();
        const auto h = homeLibraryOf (here, notConnected, catalog, settings.deviceName, drives::now());
        if (h.sounds.empty()) return;
        const auto bytes = packLibrary (h);
        const auto hash = ga::Connection::hashOf (bytes);
        if (auto now = sync.item (libraryKind, "home"))
            if (juce::JSON::parse (now->data).getProperty ("blob", {}).toString() == hash) return;   // the same list
        const auto dir = sync.folder().getChildFile ("library");
        dir.createDirectory();
        for (auto& old : dir.findChildFiles (juce::File::findFiles, false, "*.gz")) old.deleteFile();
        const auto file = dir.getChildFile (hash.substring (0, 16) + ".gz");
        if (! file.replaceWithData (bytes.getData(), bytes.getSize())) return;
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("blob", hash);
        o->setProperty ("count", (int) h.sounds.size());
        o->setProperty ("made", h.made.toMilliseconds());
        o->setProperty ("computer", settings.deviceName);
        sync.save (libraryKind, "home", "Sounds on " + settings.deviceName, juce::JSON::toString (juce::var (o.get()), true),
                   { file }, true);
    }

    void Link::fetchLibrary()
    {
        const auto item = sync.item (libraryKind, "home");
        if (! item) return;
        const auto info = juce::JSON::parse (item->data);
        const auto hash = info.getProperty ("blob", {}).toString();
        {
            const juce::ScopedLock sl (libraryLock);
            if (hash.isEmpty() || hash == libraryHash) return;
        }
        const auto cached = sync.folder().getChildFile ("home-library.gz");
        if (! sync.fetchFile (hash, cached)) return;
        juce::MemoryBlock bytes;
        if (! cached.loadFileAsData (bytes)) return;
        auto h = unpackLibrary (bytes);
        if (! h) return;
        h->made = juce::Time ((juce::int64) info.getProperty ("made", 0));
        {
            const juce::ScopedLock sl (libraryLock);
            library = std::make_shared<const HomeLibrary> (std::move (*h));
            libraryHash = hash;
            away = nullptr;
        }
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self]
        {
            if (auto* l = self.get()) l->listeners.call ([] (Listener& x) { x.homeLibraryChanged(); });
        });
    }

    std::shared_ptr<const HomeLibrary> Link::homeLibrary()
    {
        const juce::ScopedLock sl (libraryLock);
        return library;
    }

    std::shared_ptr<const AwayLibrary> Link::awayLibrary()
    {
        const auto vols = drives::now();
        const auto sig = drivesSignature (vols);
        const juce::ScopedLock sl (libraryLock);
        if (library == nullptr) return nullptr;
        if (away == nullptr || sig != awayDrives)
        {
            away = std::make_shared<const AwayLibrary> (placeHere (*library, vols));
            awayDrives = sig;
        }
        return away;
    }

    //==============================================================================
    // kits and grooves

    std::map<juce::String, ItemStates> Link::loadStates (const juce::String& account) const
    {
        std::map<juce::String, ItemStates> out;
        const auto v = juce::JSON::parse (stateFile());
        if (v.getProperty ("account", {}).toString() != account) return out;    // another cloud: start again
        for (auto* kind : { kitKind, grooveKind })
            if (auto* o = v.getProperty (kind, {}).getDynamicObject())
                for (auto& p : o->getProperties())
                    out[kind][p.name.toString()] = { (int) p.value.getProperty ("rev", 0), p.value.getProperty ("hash", {}).toString() };
        return out;
    }

    void Link::storeStates (const std::map<juce::String, ItemStates>& states, const juce::String& account) const
    {
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("account", account);
        for (auto& [kind, items] : states)
        {
            juce::DynamicObject::Ptr list = new juce::DynamicObject();
            for (auto& [id, st] : items)
            {
                juce::DynamicObject::Ptr e = new juce::DynamicObject();
                e->setProperty ("rev", st.rev);
                e->setProperty ("hash", st.hash);
                list->setProperty (id, juce::var (e.get()));
            }
            o->setProperty (kind, juce::var (list.get()));
        }
        stateFile().getParentDirectory().createDirectory();
        stateFile().replaceWithText (juce::JSON::toString (juce::var (o.get()), true));
    }

    namespace
    {
        std::map<juce::String, juce::File> kitFiles()
        {
            std::map<juce::String, juce::File> out;
            for (auto& [file, kit] : kitstore::listSaved())
                if (out.count (kit.id) == 0) out[kit.id] = file;
            return out;
        }

        juce::String kitName (const juce::String& text)
        {
            return juce::JSON::parse (text).getProperty ("name", "Kit").toString();
        }
    }

    bool Link::writeHere (const juce::String& kind, const ga::Item& item, std::vector<std::shared_ptr<const Groove>>& replaced)
    {
        if (kind == kitKind) return kitstore::saveFromCloud (item.data).existsAsFile();
        bool written = false;
        if (auto old = mygrooves::putFromCloud (item.data, written)) replaced.push_back (std::move (old));
        return written;
    }

    // Yours stays, as one of its own ("Dusty Keys (Laptop)", a new id), sent up; the other computer's takes its place
    void Link::copyAsMine (const juce::String& kind, const juce::String& id, ItemStates& states)
    {
        if (kind == kitKind)
        {
            const auto files = kitFiles();
            const auto f = files.find (id);
            if (f == files.end()) return;
            auto k = Kit::fromVar (juce::JSON::parse (f->second));
            if (! k.isValid()) return;
            k.id = Kit::newId();
            k.name = copyName (k.name);
            const auto copy = kitstore::save (k);
            const auto text = copy.loadFileAsString();
            sync.save (kitKind, k.id, k.name, text);
            states[k.id] = { 0, hashOf (text) };
            return;
        }
        const auto* e = mygrooves::entry (id);
        if (e == nullptr) return;
        const auto groove = e->groove;
        const auto genre = e->genre;
        const auto styleId = e->styleId;
        const auto kit = e->kit;
        const auto newId = mygrooves::save (*groove, copyName (groove->name), genre, styleId, kit.get());
        if (newId.isEmpty()) return;
        const auto text = mygrooves::fileText (newId);
        sync.save (grooveKind, newId, copyName (groove->name), text);
        states[newId] = { 0, hashOf (text) };
    }

    void Link::stepKits (ItemStates& states)
    {
        const auto files = kitFiles();
        std::map<juce::String, juce::String> here;
        for (auto& [id, f] : files)
        {
            auto text = f.loadFileAsString();
            if (text.getNumBytesAsUTF8() <= (size_t) biggestItem) here[id] = std::move (text);
        }
        juce::StringArray clashing;
        for (auto& c : sync.clashes()) if (c.mine.kind == kitKind) clashing.add (c.mine.id);
        const auto cloudKits = sync.items (kitKind);
        const auto p = plan (cloudKits, here, states, clashing);
        std::vector<std::shared_ptr<const Groove>> none;
        bool came = false;

        for (auto& item : p.download)
            if (writeHere (kitKind, item, none)) { states[item.id] = { item.rev, hashOf (item.data) }; came = true; }
        for (auto& id : p.upload)
        {
            sync.save (kitKind, id, kitName (here[id]), here[id]);
            states[id].hash = hashOf (here[id]);
        }
        for (auto& id : p.removeHere)
        {
            const auto f = files.at (id);
            kitstore::backUp (f, "deleted on the other computer");
            kitstore::remove (f);
            states.erase (id);
            came = true;
        }
        for (auto& id : p.keepBoth)
            for (auto& item : cloudKits)
                if (item.id == id)
                {
                    copyAsMine (kitKind, id, states);
                    if (writeHere (kitKind, item, none)) states[id] = { item.rev, hashOf (item.data) };
                    came = true;
                }
        // what's the same on both sides now
        for (auto& item : cloudKits)
            if (const auto h = here.find (item.id); h != here.end() && hashOf (h->second) == hashOf (item.data))
                states[item.id] = { item.rev, hashOf (item.data) };
        if (came) listeners.call ([] (Listener& l) { l.kitsArrived(); });
    }

    void Link::stepGrooves (ItemStates& states, std::vector<std::shared_ptr<const Groove>>& replaced, bool& changed)
    {
        std::map<juce::String, juce::String> here;
        for (auto& e : mygrooves::list())
            if (auto text = mygrooves::fileText (e.groove->id); text.isNotEmpty() && text.getNumBytesAsUTF8() <= (size_t) biggestItem)
                here[e.groove->id] = std::move (text);
        juce::StringArray clashing;
        for (auto& c : sync.clashes()) if (c.mine.kind == grooveKind) clashing.add (c.mine.id);
        std::vector<ga::Item> cloudGrooves;
        std::optional<ga::Item> onPurpose;
        for (auto& item : sync.items (grooveKind))
        {
            if (item.id == onPurposeId) onPurpose = item;
            else cloudGrooves.push_back (item);
        }
        const auto p = plan (cloudGrooves, here, states, clashing);

        for (auto& item : p.download)
            if (writeHere (grooveKind, item, replaced)) { states[item.id] = { item.rev, hashOf (item.data) }; changed = true; }
        for (auto& id : p.upload)
        {
            sync.save (grooveKind, id, juce::JSON::parse (here[id]).getProperty ("name", "Groove").toString(), here[id]);
            states[id].hash = hashOf (here[id]);
        }
        for (auto& id : p.removeHere)
        {
            if (auto old = mygrooves::remove (id)) replaced.push_back (std::move (old));     // (a copy goes to Backups)
            states.erase (id);
            changed = true;
        }
        for (auto& id : p.keepBoth)
            for (auto& item : cloudGrooves)
                if (item.id == id)
                {
                    copyAsMine (grooveKind, id, states);
                    if (writeHere (grooveKind, item, replaced)) states[id] = { item.rev, hashOf (item.data) };
                    changed = true;
                }
        for (auto& item : cloudGrooves)
            if (const auto h = here.find (item.id); h != here.end() && hashOf (h->second) == hashOf (item.data))
                states[item.id] = { item.rev, hashOf (item.data) };

        // the coach's ON PURPOSE marks: the newest wins
        if (onPurpose && ! onPurpose->deleted)
        {
            const auto h = hashOf (onPurpose->data);
            if (states[onPurposeId].hash != h)
            {
                states[onPurposeId] = { onPurpose->rev, h };
                const auto json = onPurpose->data;
                listeners.call ([&json] (Listener& l) { l.onPurposeArrived (json); });
            }
        }
    }

    void Link::keepInStep()
    {
        if (! isOn()) return;
        juce::InterProcessLock between ("GrooveGrabberCloudKits");
        const juce::InterProcessLock::ScopedLockType hold (between);
        const auto account = accountNow();
        auto states = loadStates (account);
        stepKits (states[kitKind]);
        std::vector<std::shared_ptr<const Groove>> replaced;
        bool groovesCame = false;
        stepGrooves (states[grooveKind], replaced, groovesCame);
        storeStates (states, account);
        if (groovesCame) listeners.call ([&replaced] (Listener& l) { l.groovesArrived (replaced); });
        if (isHome()) refreshPacked();
    }

    void Link::kitDeleted (const juce::String& id)
    {
        if (! isOn() || id.isEmpty()) return;
        const auto account = accountNow();
        auto states = loadStates (account);
        states[kitKind].erase (id);
        storeStates (states, account);
        if (sync.item (kitKind, id)) sync.remove (kitKind, id);
    }

    void Link::grooveDeleted (const juce::String& id)
    {
        if (! isOn() || id.isEmpty()) return;
        const auto account = accountNow();
        auto states = loadStates (account);
        states[grooveKind].erase (id);
        storeStates (states, account);
        if (sync.item (grooveKind, id)) sync.remove (grooveKind, id);
    }

    void Link::onPurposeChanged (const juce::String& json)
    {
        if (! isOn()) return;
        const auto account = accountNow();
        auto states = loadStates (account);
        states[grooveKind][onPurposeId] = { 0, hashOf (json) };
        storeStates (states, account);
        sync.save (grooveKind, onPurposeId, "ON PURPOSE marks", json, {}, true);
    }

    std::vector<Link::Clash> Link::clashes()
    {
        std::vector<Clash> out;
        for (auto& c : sync.clashes())
            if (c.mine.kind == kitKind || (c.mine.kind == grooveKind && c.mine.id != onPurposeId))
                out.push_back ({ c.mine.kind, c.mine.id, c.mine.name.isNotEmpty() ? c.mine.name : c.theirs.name,
                                 computerName (c.theirs.device), juce::Time (c.mine.modified), juce::Time (c.theirs.modified) });
        return out;
    }

    void Link::keep (const juce::String& kind, const juce::String& id, Keep which)
    {
        std::optional<ga::Sync::Clash> clash;
        for (auto& c : sync.clashes()) if (c.mine.kind == kind && c.mine.id == id) clash = c;
        if (! clash) return;
        const auto account = accountNow();
        auto all = loadStates (account);
        auto& states = all[kind];
        std::vector<std::shared_ptr<const Groove>> replaced;
        bool came = false;
        if (which == Keep::mine)
        {
            sync.resolve (kind, id, ga::Sync::Keep::mine);
            // (what's here goes up as it is: the next step sees it changed here only)
            states[id] = { clash->theirs.rev, hashOf (clash->theirs.data) };
        }
        else
        {
            if (which == Keep::both) copyAsMine (kind, id, states);
            sync.resolve (kind, id, ga::Sync::Keep::theirs);
            if (clash->theirs.deleted)
            {
                // deleted on the other computer: it goes here too (a copy is kept in the backups)
                if (kind == kitKind)
                {
                    const auto files = kitFiles();
                    if (const auto f = files.find (id); f != files.end())
                    {
                        kitstore::backUp (f->second, "deleted on the other computer");
                        kitstore::remove (f->second);
                    }
                }
                else if (auto old = mygrooves::remove (id)) replaced.push_back (std::move (old));
                states.erase (id);
                came = true;
            }
            else if (writeHere (kind, clash->theirs, replaced))
            {
                states[id] = { clash->theirs.rev, hashOf (clash->theirs.data) };
                came = true;
            }
        }
        storeStates (all, account);
        if (came && kind == kitKind) listeners.call ([] (Listener& l) { l.kitsArrived(); });
        if (came && kind == grooveKind) listeners.call ([&replaced] (Listener& l) { l.groovesArrived (replaced); });
        keepInStep();
        listeners.call ([] (Listener& l) { l.cloudChanged(); });
    }

    //==============================================================================
    // hearing a kit away from home

    namespace
    {
        juce::File packedFolder (const ga::Sync& sync)     { return sync.folder().getChildFile ("packed"); }

        struct PackedSound { juce::String where, blob, name; };
        std::vector<PackedSound> packedSoundsOf (const ga::Item& item)
        {
            std::vector<PackedSound> out;
            const auto v = juce::JSON::parse (item.data);
            const auto list = v.getProperty ("sounds", {});          // (kept while it's read)
            if (auto* a = list.getArray())
                for (auto& e : *a)
                    out.push_back ({ e.getProperty ("where", {}).toString(), e.getProperty ("blob", {}).toString(), e.getProperty ("name", {}).toString() });
            return out;
        }

        // the sounds a kit plays (its own pads and the Song FX it was saved with), by where they are
        juce::StringArray soundsOf (const Kit& k)
        {
            juce::StringArray out;
            for (auto& st : k.slots)
                if (! st.isEmpty()) out.addIfNotAlreadyThere (drives::portable (st.path));
            out.sort (false);
            return out;
        }
    }

    void Link::takeOnTrip (const Kit& kit, bool take)
    {
        if (! isOn()) return;
        if (! take)
        {
            if (isPacked (kit.id)) sync.remove (packedKind, kit.id);
            return;
        }
        {
            const juce::ScopedLock sl (packedLock);
            if (! packingIds.insert (kit.id).second) return;     // (already being packed)
        }
        ++packing;
        juce::WeakReference<Link> self (this);
        packer.addJob ([this, kit, self]
        {
            packKit (kit);
            {
                const juce::ScopedLock sl (packedLock);
                packingIds.erase (kit.id);
            }
            --packing;
            juce::MessageManager::callAsync ([self] { if (auto* l = self.get()) l->listeners.call ([] (Listener& x) { x.cloudChanged(); }); });
        });
    }

    void Link::packKit (const Kit& kit)
    {
        juce::AudioFormatManager fm;
        fm.registerBasicFormats();
        juce::FlacAudioFormat flac;
        const auto dir = packedFolder (sync).getChildFile ("out");
        dir.createDirectory();
        juce::Array<juce::var> list;
        juce::Array<juce::File> files;
        for (auto& where : soundsOf (kit))
        {
            const auto file = drives::fileFor (where);
            std::unique_ptr<juce::AudioFormatReader> reader (fm.createReaderFor (file));
            if (reader == nullptr || reader->sampleRate <= 0) continue;
            const int channels = (int) juce::jlimit (1u, 2u, reader->numChannels);
            const int n = (int) juce::jmin ((juce::int64) (reader->sampleRate * 8.0), reader->lengthInSamples);
            if (n <= 0) continue;
            juce::AudioBuffer<float> audio (channels, n);
            reader->read (&audio, 0, n, 0, true, channels > 1);
            const double rate = reader->sampleRate;
            const auto tmp = dir.getNonexistentChildFile ("packing", ".flac", false);
            {
                std::unique_ptr<juce::FileOutputStream> out (tmp.createOutputStream());
                if (out == nullptr) continue;
                std::unique_ptr<juce::AudioFormatWriter> w (flac.createWriterFor (out.get(), juce::jmin (rate, 96000.0), (unsigned int) channels, 16, {}, 0));
                if (w == nullptr) { tmp.deleteFile(); continue; }
                out.release();                     // (the writer owns it now)
                w->writeFromAudioSampleBuffer (audio, 0, n);
            }
            const auto hash = ga::Connection::hashOf (tmp);
            const auto blob = dir.getChildFile (hash.substring (0, 16) + ".flac");
            if (! blob.existsAsFile()) tmp.moveFileTo (blob); else tmp.deleteFile();
            juce::DynamicObject::Ptr o = new juce::DynamicObject();
            o->setProperty ("where", where);
            o->setProperty ("blob", hash);
            o->setProperty ("name", file.getFileNameWithoutExtension());
            list.add (juce::var (o.get()));
            files.add (blob);
        }
        juce::DynamicObject::Ptr o = new juce::DynamicObject();
        o->setProperty ("kit", kit.id);
        o->setProperty ("sounds", list);
        sync.save (packedKind, kit.id, kit.name, juce::JSON::toString (juce::var (o.get()), true), files, true);
        // (blobs no packed kit uses any more are let go)
        std::set<juce::String> used;
        for (auto& item : sync.items (packedKind))
            for (auto& ps : packedSoundsOf (item)) used.insert (ps.blob.substring (0, 16));
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.flac"))
            if (used.count (f.getFileNameWithoutExtension()) == 0) f.deleteFile();
    }

    void Link::refreshPacked()
    {
        std::map<juce::String, Kit> saved;
        for (auto& [f, k] : kitstore::listSaved()) saved.emplace (k.id, k);
        for (auto& item : sync.items (packedKind))
        {
            const auto it = saved.find (item.id);
            if (it == saved.end()) { sync.remove (packedKind, item.id); continue; }     // the kit was deleted
            juce::StringArray packedWheres;
            for (auto& ps : packedSoundsOf (item)) packedWheres.add (ps.where);
            packedWheres.sort (false);
            // its sounds changed since: packed again (only with every one of them here: a drive left unplugged
            // doesn't unpack its sounds)
            const auto now = soundsOf (it->second);
            bool allHere = true;
            for (auto& w : now) allHere = allHere && drives::fileFor (w).existsAsFile();
            if (now != packedWheres && allHere) takeOnTrip (it->second, true);
        }
    }

    void Link::fetchPacked()
    {
        const bool onSyncThread = ! juce::MessageManager::getInstance()->isThisTheMessageThread();
        const auto dir = packedFolder (sync).getChildFile ("in");
        dir.createDirectory();
        std::map<juce::String, juce::File> index;
        bool came = false;
        std::set<juce::String> keep;
        for (auto& item : sync.items (packedKind))
            for (auto& ps : packedSoundsOf (item))
            {
                if (ps.blob.length() < 16 || ps.where.isEmpty()) continue;
                const auto f = dir.getChildFile (ps.blob.substring (0, 16) + ".flac");
                keep.insert (f.getFileName());
                if (! f.existsAsFile())
                {
                    if (! onSyncThread || ! sync.fetchFile (ps.blob, f)) continue;
                    came = true;
                }
                index[ps.where] = f;
            }
        for (auto& f : dir.findChildFiles (juce::File::findFiles, false, "*.flac"))
            if (keep.count (f.getFileName()) == 0) f.deleteFile();          // (unpacked at home: let go here)
        {
            const juce::ScopedLock sl (packedLock);
            if (index == packedSounds && ! came) return;
            packedSounds = std::move (index);
        }
        render::forgetSubstitutes();
        clearRenderCache();
        juce::WeakReference<Link> self (this);
        juce::MessageManager::callAsync ([self] { if (auto* l = self.get()) l->listeners.call ([] (Listener& x) { x.soundsArrived(); }); });
    }

    std::optional<render::Substitute> Link::substituteFor (const juce::String& path)
    {
        const auto where = drives::portable (path);
        juce::File packed;
        {
            const juce::ScopedLock sl (packedLock);
            if (const auto it = packedSounds.find (where); it != packedSounds.end()) packed = it->second;
        }
        if (packed.existsAsFile())
        {
            juce::AudioFormatManager fm;
            fm.registerBasicFormats();
            if (std::unique_ptr<juce::AudioFormatReader> r (fm.createReaderFor (packed)); r != nullptr && r->sampleRate > 0)
            {
                render::Substitute sub;
                sub.packed = true;
                sub.sampleRate = r->sampleRate;
                const int n = (int) juce::jmin ((juce::int64) (r->sampleRate * 20.0), r->lengthInSamples);
                sub.audio.setSize ((int) juce::jlimit (1u, 2u, r->numChannels), juce::jmax (1, n));
                r->read (&sub.audio, 0, n, 0, true, sub.audio.getNumChannels() > 1);
                return sub;
            }
        }
        // a stand-in made to what the home computer measured
        const auto lib = homeLibrary();
        if (lib == nullptr) return {};
        const auto* info = lib->find (where);
        if (info == nullptr) return {};
        render::Substitute sub;
        sub.sampleRate = 44100.0;
        sub.audio = standin::make (*info, sub.sampleRate);
        return sub;
    }

    Link::Heard Link::heardAs (const juce::String& path)
    {
        if (drives::fileFor (path).existsAsFile()) return Heard::file;
        const auto where = drives::portable (path);
        {
            const juce::ScopedLock sl (packedLock);
            if (const auto it = packedSounds.find (where); it != packedSounds.end() && it->second.existsAsFile()) return Heard::packed;
        }
        const auto lib = homeLibrary();
        return lib != nullptr && lib->find (where) != nullptr ? Heard::standIn : Heard::silent;
    }

    int Link::standIns (const Kit& k)
    {
        int n = 0;
        for (auto& st : k.slots)
            if (! st.isEmpty() && heardAs (st.path) == Heard::standIn) ++n;
        return n;
    }
}
