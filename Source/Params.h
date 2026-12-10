// FASER — parameter IDs and layout
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace fa
{
// string literals with umlauts are UTF-8 in the source files
inline juce::String U (const char* utf8) { return juce::String::fromUTF8 (utf8); }

namespace pid
{
    // Papier
    inline constexpr auto backlight = "backlight"; // Gegenlicht: thin places sound instead of dense ones
    // Lesepfad (the reading head that travels through the sheet)
    inline constexpr auto shape   = "shape";    // Kurvenform: gerade / Welle / Spirale / Zufallsweg
    inline constexpr auto dir     = "dir";      // Richtung in degrees
    inline constexpr auto speed   = "speed";    // Tempo
    inline constexpr auto hold    = "hold";     // Halt: the head stands still
    inline constexpr auto width   = "width";    // Breite des Lesestreifens (px of the scan)
    inline constexpr auto follow  = "follow";   // Faserrichtung folgen
    inline constexpr auto spread  = "spread";   // Weite: stereo, two readings side by side
    // Quellen
    inline constexpr auto wave    = "wave";     // level of the wavetable
    inline constexpr auto tone    = "tone";     // Ton: how clearly the pitch stands out
    inline constexpr auto noise   = "noise";    // level of the fibre noise
    inline constexpr auto colour  = "colour";   // Farbe: how fast the noise reader rubs over the paper
    inline constexpr auto crackle = "crackle";  // level of the crackle
    inline constexpr auto density = "density";  // Dichte: how many fibres / inclusions crackle
    // Spielen
    inline constexpr auto att     = "att";
    inline constexpr auto dec     = "dec";
    inline constexpr auto sus     = "sus";
    inline constexpr auto rel     = "rel";
    inline constexpr auto vel     = "vel";      // Anschlag: how much velocity means pressure
    inline constexpr auto glide   = "glide";
    // Klang
    inline constexpr auto cutoff  = "cutoff";
    inline constexpr auto reso    = "reso";
    inline constexpr auto grain   = "grain";    // Körnung: saturation that follows the paper
    inline constexpr auto room    = "room";
    inline constexpr auto mix     = "mix";
    inline constexpr auto gain    = "gain";
}

enum PathShape { shapeStraight = 0, shapeWave, shapeSpiral, shapeWalk };

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Tempo knob 0..1 -> pixels of the scan per second
inline float speedToPixelsPerSecond (float v) { return 0.4f * std::pow (1000.0f, v); }
}
