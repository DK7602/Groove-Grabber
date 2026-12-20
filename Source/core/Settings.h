// Groove Grabber - where things live, and the settings every Groove Grabber on this computer shares.
#pragma once

#include "SoundInfo.h"
#include <juce_data_structures/juce_data_structures.h>

namespace gg
{
    namespace paths
    {
        juce::File appDataDir();             // .../Groove Grabber (settings, library cache, history)
        juce::File documentsDir();           // Documents/Groove Grabber
        juce::File exportsDir();             // Documents/Groove Grabber/Exports
        juce::File kitsDir();                // Documents/Groove Grabber/Kits
        juce::File harvestedDir();           // Documents/Groove Grabber/Harvested
        juce::File recordingsDir();          // Documents/Groove Grabber/My Recordings
        juce::File sampleSnaggerLibrary();   // Documents/Sample Snagger/Samples (Sample Snagger's default)
        juce::File keyCompassSongs();        // Key Compass's "My Songs" folder
        juce::File songSavantSongs();        // Documents/Song Savant/Songs (songs Song Savant sends, *.sssong)
        juce::String safeFileName (const juce::String&, int maxLength = 60);
    }

    // A short record of Groove Grabber opening and closing: Documents/Groove Grabber/Groove Grabber log.txt. If a DAW
    // ever hangs, its last lines show how far closing got. Safe to call while the plug-in is being unloaded (plain C
    // file writing, no JUCE objects).
    namespace log
    {
        void write (const juce::String&);
        void write (const char*);
    }

    struct SourceFolder
    {
        juce::File folder;                 // where it is on this computer (or was, when its drive isn't plugged in)
        Source kind = Source::packs;
        bool enabled = true;
        // the drive rule (core/Drives): where it is in the portable form ("vol|<drive id>|SanDisk Extreme|Samples"),
        // so a drive that gets another letter is still found; connected false: its drive isn't plugged in (the folder
        // and its sounds are kept, never removed)
        juce::String where;
        bool connected = true;
        juce::String drive;                // its drive's name, to say "plug in SanDisk Extreme"
    };

    class Settings
    {
    public:
        Settings();
        ~Settings();

        std::vector<SourceFolder> getSources() const;
        void setSources (const std::vector<SourceFolder>&);

        bool isLightTheme() const;
        void setLightTheme (bool);

        juce::File getExportDir() const;
        void setExportDir (const juce::File&);

        juce::File getKeyCompassDir() const;
        void setKeyCompassDir (const juce::File&);

        bool getExportGenreFolders() const;   // exports go in Exports/<genre>/
        void setExportGenreFolders (bool);
        int getExportBitDepth() const;        // 16 or 24
        void setExportBitDepth (int);
        double getExportSampleRate() const;   // 44100 or 48000
        void setExportSampleRate (double);

        juce::String get (const juce::String& key, const juce::String& fallback = {}) const;
        void set (const juce::String& key, const juce::String& value);

        void reload();

    private:
        std::unique_ptr<juce::PropertiesFile> props;
        mutable juce::CriticalSection lock;
        JUCE_DECLARE_NON_COPYABLE (Settings)
    };
}
