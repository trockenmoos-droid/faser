#include "Params.h"

namespace fa
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using NR = juce::NormalisableRange<float>;

static NR skewed (float lo, float hi, float centre)
{
    NR r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

static juce::String secs (float v, int)
{
    if (v < 1.0f) return juce::String (juce::roundToInt (v * 1000.0f)) + " ms";
    return juce::String (v, 1) + " s";
}

static juce::String pct (float v, int) { return juce::String (juce::roundToInt (v * 100.0f)) + " %"; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto attrS = juce::AudioParameterFloatAttributes().withStringFromValueFunction (secs).withLabel ("s");
    auto attrP = juce::AudioParameterFloatAttributes().withStringFromValueFunction (pct);

    // Papier -------------------------------------------------------------------
    l.add (std::make_unique<APB> (juce::ParameterID { pid::backlight, 1 }, "Gegenlicht", false));

    // Lesepfad -----------------------------------------------------------------
    l.add (std::make_unique<APC> (juce::ParameterID { pid::shape, 1 }, "Kurvenform",
                                  juce::StringArray { "gerade", "Welle", "Spirale", "Zufallsweg" }, 3));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::dir, 1 }, "Richtung", NR (0.0f, 360.0f), 30.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            return juce::String (juce::roundToInt (v)) + juce::String::fromUTF8 ("°"); })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::speed, 1 }, "Tempo", NR (0.0f, 1.0f), 0.5f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            const float px = speedToPixelsPerSecond (v);
            return (px < 10.0f ? juce::String (px, 1) : juce::String (juce::roundToInt (px))) + " px/s"; })));
    l.add (std::make_unique<APB> (juce::ParameterID { pid::hold, 1 }, "Halt", false));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::width, 1 }, "Breite", skewed (2.0f, 200.0f, 28.0f), 28.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            return juce::String (juce::roundToInt (v)) + " px"; })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::follow, 1 }, "Faser folgen", NR (0.0f, 1.0f), 0.5f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::spread, 1 }, "Weite", NR (0.0f, 1.0f), 0.5f, attrP));

    // Quellen ------------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::wave, 1 }, "Wellen", NR (0.0f, 1.0f), 0.7f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::tone, 1 }, "Ton", NR (0.0f, 1.0f), 0.5f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::noise, 1 }, "Rauschen", NR (0.0f, 1.0f), 0.3f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::colour, 1 }, "Farbe", NR (0.0f, 1.0f), 0.5f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::crackle, 1 }, "Knistern", NR (0.0f, 1.0f), 0.35f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::density, 1 }, "Dichte", NR (0.0f, 1.0f), 0.45f, attrP));

    // Spielen ------------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::att, 1 }, "Attack", skewed (0.001f, 8.0f, 0.4f), 0.03f, attrS));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::dec, 1 }, "Decay", skewed (0.01f, 10.0f, 1.0f), 1.2f, attrS));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::sus, 1 }, "Sustain", NR (0.0f, 1.0f), 0.7f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::rel, 1 }, "Release", skewed (0.01f, 15.0f, 1.5f), 1.4f, attrS));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::vel, 1 }, "Anschlag", NR (0.0f, 1.0f), 0.7f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::glide, 1 }, "Gleiten", skewed (0.0f, 2.0f, 0.3f), 0.0f, attrS));

    // Klang --------------------------------------------------------------------
    l.add (std::make_unique<APF> (juce::ParameterID { pid::cutoff, 1 }, "Filter", skewed (60.0f, 20000.0f, 2000.0f), 7000.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) {
            return v < 1000.0f ? juce::String (juce::roundToInt (v)) + " Hz" : juce::String (v / 1000.0f, 1) + " kHz"; })));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::reso, 1 }, "Resonanz", NR (0.0f, 1.0f), 0.15f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::grain, 1 }, U ("Körnung"), NR (0.0f, 1.0f), 0.25f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::room, 1 }, "Raum", NR (0.0f, 1.0f), 0.55f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::mix, 1 }, "Hall", NR (0.0f, 1.0f), 0.25f, attrP));
    l.add (std::make_unique<APF> (juce::ParameterID { pid::gain, 1 }, "Pegel", NR (-36.0f, 6.0f, 0.1f), -4.0f,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
    return l;
}
}
