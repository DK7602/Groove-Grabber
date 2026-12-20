// Groove Grabber - stand-ins: a sound made up to the measurements of one in your library, for when its file isn't on
// this computer (away from home, the SanDisk left behind). A kick at the real kick's pitch with its sweep and length, an
// 808 that settles on the real one's note and rings as long, a snare with its body and brightness, hats and cymbals
// that ring about as long... Not your sound: a sketch of it, so a kit picked away can be heard and played.
#pragma once

#include "SoundInfo.h"
#include <juce_audio_basics/juce_audio_basics.h>

namespace gg::standin
{
    // Stereo, at `sampleRate`; always the same for the same sound (its noise is seeded by its path)
    juce::AudioBuffer<float> make (const SoundInfo&, double sampleRate);
}
