#include "Settings.h"
#include "Drives.h"
#include <cstdio>
#include <cstring>
#include <ctime>

namespace gg
{
    namespace paths
    {
        juce::File appDataDir()
        {
            auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
           #if JUCE_MAC
            auto dir = base.getChildFile ("Application Support").getChildFile ("Groove Grabber");
           #else
            auto dir = base.getChildFile ("Groove Grabber");
           #endif
           #if GG_TEST_RUNNER
            if (auto env = juce::SystemStats::getEnvironmentVariable ("GG_TEST_HOME", {}); env.isNotEmpty())
                dir = juce::File (env).getChildFile ("AppData");
           #endif
            dir.createDirectory();
            return dir;
        }

        juce::File documentsDir()
        {
            auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Groove Grabber");
           #if GG_TEST_RUNNER
            if (auto env = juce::SystemStats::getEnvironmentVariable ("GG_TEST_HOME", {}); env.isNotEmpty())
                dir = juce::File (env).getChildFile ("Documents");
           #endif
            return dir;
        }

        static juce::File docSub (const char* name)
        {
            auto d = documentsDir().getChildFile (name);
            d.createDirectory();
            return d;
        }

        juce::File exportsDir()       { return docSub ("Exports"); }
        juce::File kitsDir()          { return docSub ("Kits"); }
        juce::File harvestedDir()     { return docSub ("Harvested"); }
        juce::File recordingsDir()    { return docSub ("My Recordings"); }

        juce::File sampleSnaggerLibrary()
        {
            return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                     .getChildFile ("Sample Snagger").getChildFile ("Samples");
        }

        juce::File keyCompassSongs()
        {
            return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                     .getChildFile ("KeyCompass").getChildFile ("Songs");
        }

        juce::File songSavantSongs()
        {
           #if GG_TEST_RUNNER
            if (auto env = juce::SystemStats::getEnvironmentVariable ("GG_TEST_HOME", {}); env.isNotEmpty())
                return juce::File (env).getChildFile ("Song Savant").getChildFile ("Songs");
           #endif
            return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                     .getChildFile ("Song Savant").getChildFile ("Songs");
        }

        juce::String safeFileName (const juce::String& name, int maxLen)
        {
            auto s = juce::File::createLegalFileName (name.trim())
                       .retainCharacters ("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789 _-().,&'!#+=[]")
                       .trim();
            if (s.isEmpty()) s = "Kit";
            return s.substring (0, maxLen).trim();
        }
    }

    //==============================================================================
    namespace log
    {
        namespace
        {
            // plain memory, set once: still there while the plug-in is being unloaded
           #if JUCE_WINDOWS
            wchar_t logPath[2048] = {};
           #else
            char logPath[4096] = {};
           #endif

            void preparePath()
            {
                if (logPath[0] != 0) return;
                const auto f = paths::documentsDir().getChildFile ("Groove Grabber log.txt");
                f.getParentDirectory().createDirectory();
                if (f.getSize() > 64 * 1024) f.deleteFile();          // keep it short
               #if JUCE_WINDOWS
                std::wcsncpy (logPath, f.getFullPathName().toWideCharPointer(), 2047);
               #else
                std::strncpy (logPath, f.getFullPathName().toRawUTF8(), 4095);
               #endif
            }
        }

        void write (const char* message)
        {
            if (logPath[0] == 0) return;
           #if JUCE_WINDOWS
            FILE* f = _wfopen (logPath, L"a");
           #else
            FILE* f = std::fopen (logPath, "a");
           #endif
            if (f == nullptr) return;
            char stamp[32] = {};
            const std::time_t t = std::time (nullptr);
            std::tm tm {};
           #if JUCE_WINDOWS
            localtime_s (&tm, &t);
           #else
            localtime_r (&t, &tm);
           #endif
            std::strftime (stamp, sizeof (stamp), "%Y-%m-%d %H:%M:%S", &tm);
            std::fprintf (f, "%s  %s\n", stamp, message);
            std::fclose (f);
        }

        void write (const juce::String& message)
        {
            preparePath();
            write (message.toRawUTF8());
        }
    }

    //==============================================================================
    Settings::Settings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "settings";
        o.filenameSuffix = ".xml";
        o.folderName = {};
        o.osxLibrarySubFolder = "Application Support";
        o.storageFormat = juce::PropertiesFile::storeAsXML;
        o.millisecondsBeforeSaving = 500;
        o.processLock = nullptr;
        props = std::make_unique<juce::PropertiesFile> (paths::appDataDir().getChildFile ("settings.xml"), o);

        // first run: suggest the folders Groove Grabber knows about
        if (! props->containsKey ("sources"))
        {
            std::vector<SourceFolder> s;
            s.push_back ({ paths::recordingsDir(), Source::recordings, true });
            s.push_back ({ paths::harvestedDir(), Source::harvested, true });
            if (paths::sampleSnaggerLibrary().isDirectory())
                s.push_back ({ paths::sampleSnaggerLibrary(), Source::sampleSnagger, true });
            setSources (s);
        }
    }

    Settings::~Settings()
    {
        props->saveIfNeeded();
    }

    std::vector<SourceFolder> Settings::getSources() const
    {
        const juce::ScopedLock sl (lock);
        std::vector<SourceFolder> out;
        auto v = juce::JSON::parse (props->getValue ("sources"));
        if (auto* a = v.getArray())
            for (auto& item : *a)
            {
                SourceFolder s;
                const auto path = item["path"].toString();
                s.kind = (Source) juce::jlimit (0, (int) Source::count - 1, (int) item["kind"]);
                s.enabled = (bool) item.getProperty ("enabled", true);
                // the drive rule: found by its drive (another letter today is fine); older settings have only "path"
                s.where = item.getProperty ("where", {}).toString();
                if (s.where.isEmpty() && juce::File::isAbsolutePath (path)) s.where = drives::portable (path);
                const auto placed = drives::place (s.where);
                s.connected = placed.connected;
                s.drive = placed.drive;
                s.folder = juce::File::isAbsolutePath (placed.path) ? juce::File (placed.path)
                         : juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
                if (s.folder != juce::File())
                    out.push_back (s);
            }
        return out;
    }

    void Settings::setSources (const std::vector<SourceFolder>& sources)
    {
        const juce::ScopedLock sl (lock);
        juce::Array<juce::var> a;
        for (auto& s : sources)
        {
            auto* o = new juce::DynamicObject();
            o->setProperty ("path", s.folder.getFullPathName());
            // (a folder on a drive that isn't plugged in keeps the drive it was on)
            const auto where = s.connected || s.where.isEmpty() ? drives::portable (s.folder.getFullPathName()) : s.where;
            if (where != s.folder.getFullPathName()) o->setProperty ("where", where);
            o->setProperty ("kind", (int) s.kind);
            o->setProperty ("enabled", s.enabled);
            a.add (juce::var (o));
        }
        props->setValue ("sources", juce::JSON::toString (a, true));
        props->saveIfNeeded();
    }

    bool Settings::isLightTheme() const              { const juce::ScopedLock sl (lock); return props->getBoolValue ("light", false); }
    void Settings::setLightTheme (bool b)            { const juce::ScopedLock sl (lock); props->setValue ("light", b); }

    juce::File Settings::getExportDir() const
    {
        const juce::ScopedLock sl (lock);
        auto p = props->getValue ("exportDir");
        return p.isNotEmpty() && juce::File::isAbsolutePath (p) ? juce::File (p) : paths::exportsDir();
    }
    void Settings::setExportDir (const juce::File& f) { const juce::ScopedLock sl (lock); props->setValue ("exportDir", f.getFullPathName()); }

    juce::File Settings::getKeyCompassDir() const
    {
        const juce::ScopedLock sl (lock);
        auto p = props->getValue ("keyCompassDir");
        return p.isNotEmpty() && juce::File::isAbsolutePath (p) ? juce::File (p) : paths::keyCompassSongs();
    }
    void Settings::setKeyCompassDir (const juce::File& f) { const juce::ScopedLock sl (lock); props->setValue ("keyCompassDir", f.getFullPathName()); }

    bool Settings::getExportGenreFolders() const     { const juce::ScopedLock sl (lock); return props->getBoolValue ("genreFolders", true); }
    void Settings::setExportGenreFolders (bool b)    { const juce::ScopedLock sl (lock); props->setValue ("genreFolders", b); }
    int Settings::getExportBitDepth() const          { const juce::ScopedLock sl (lock); return props->getIntValue ("bits", 24) == 16 ? 16 : 24; }
    void Settings::setExportBitDepth (int b)         { const juce::ScopedLock sl (lock); props->setValue ("bits", b); }
    double Settings::getExportSampleRate() const     { const juce::ScopedLock sl (lock); return props->getDoubleValue ("rate", 44100.0) > 46000 ? 48000.0 : 44100.0; }
    void Settings::setExportSampleRate (double r)    { const juce::ScopedLock sl (lock); props->setValue ("rate", r); }

    juce::String Settings::get (const juce::String& k, const juce::String& fb) const { const juce::ScopedLock sl (lock); return props->getValue (k, fb); }
    void Settings::set (const juce::String& k, const juce::String& v)                 { const juce::ScopedLock sl (lock); props->setValue (k, v); }

    void Settings::reload()                          { const juce::ScopedLock sl (lock); props->reload(); }
}
