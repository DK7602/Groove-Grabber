// Groove Grabber - sounds found by their drive, not its letter (the Grabber Audio Cloud's drive rule).
//
// Windows can give the same drive (a SanDisk full of samples) another letter on another computer, or on the same one
// another day. So where a sound or a library folder is, is also kept in the cloud code's "portable" form
// ("vol|1A2B-3C4D|SanDisk Extreme|Samples/Kick 01.wav", "home|Documents/..."), and turned back into a file on
// whatever computer, whatever letter. A drive that isn't plugged in is "not connected": its sounds are kept, never
// removed. The drives are read at most every few seconds (thousands of sounds share one look).
#pragma once

#include <grabber_cloud/grabber_cloud.h>

namespace gg::drives
{
    // The drives right now (read again when older than a few seconds; any thread)
    std::vector<ga::Volume> now();
    void forget();                                       // read them again next time (a test plugging a drive in)

    // A path in the portable form (already portable: as it is; empty: empty)
    juce::String portable (const juce::String& path);
    juce::String portable (const juce::String& path, const std::vector<ga::Volume>&);

    struct Placed
    {
        juce::String path;                               // the file here (or, not connected, the portable form)
        bool connected = true;                           // false: its drive isn't plugged in
        juce::String drive;                              // its drive's name ("SanDisk Extreme"), for "plug in ..."
    };
    // Where a stored path (portable or a plain path) is on this computer
    Placed place (const juce::String& stored);
    Placed place (const juce::String& stored, const std::vector<ga::Volume>&);

    // The file to read for a path (a portable one turned into this computer's; empty: its drive isn't here)
    juce::File fileFor (const juce::String& path);
}
