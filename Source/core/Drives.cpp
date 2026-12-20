#include "Drives.h"
#include <mutex>

namespace gg::drives
{
    namespace
    {
        // (plain data in a static, no JUCE objects that need JUCE running when it's released: Strings and Files only)
        struct Snapshot
        {
            std::mutex lock;
            std::vector<ga::Volume> volumes;
            juce::uint32 readAt = 0;
            bool valid = false;
        };
        Snapshot& snapshot()
        {
            static Snapshot s;
            return s;
        }
    }

    std::vector<ga::Volume> now()
    {
        auto& s = snapshot();
        std::lock_guard<std::mutex> l (s.lock);
        const auto t = juce::Time::getMillisecondCounter();
        if (! s.valid || t - s.readAt > 3000)
        {
            s.volumes = ga::volumes();
            s.readAt = t;
            s.valid = true;
        }
        return s.volumes;
    }

    void forget()
    {
        auto& s = snapshot();
        std::lock_guard<std::mutex> l (s.lock);
        s.valid = false;
    }

    juce::String portable (const juce::String& path, const std::vector<ga::Volume>& vols)
    {
        if (path.isEmpty() || ga::isPortable (path) || ! juce::File::isAbsolutePath (path)) return path;
        return ga::toPortable (juce::File (path), vols);
    }

    juce::String portable (const juce::String& path)
    {
        if (path.isEmpty() || ga::isPortable (path) || ! juce::File::isAbsolutePath (path)) return path;
        return portable (path, now());
    }

    Placed place (const juce::String& stored, const std::vector<ga::Volume>& vols)
    {
        Placed p;
        if (! ga::isPortable (stored)) { p.path = stored; return p; }
        const auto found = ga::fromPortable (stored, vols);
        p.drive = found.volumeLabel;
        p.connected = found.connected;
        p.path = found.connected ? found.file.getFullPathName() : stored;
        return p;
    }

    Placed place (const juce::String& stored)
    {
        if (! stored.startsWith ("vol|")) return place (stored, {});   // (no need to read the drives)
        return place (stored, now());
    }

    juce::File fileFor (const juce::String& path)
    {
        if (path.isEmpty()) return {};
        if (! ga::isPortable (path)) return juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
        const auto p = place (path);
        return p.connected ? juce::File (p.path) : juce::File();
    }
}
