// FASER — texture synth by trockenmoos: the sound of handmade paper
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Params.h"
#include "Paper.h"
#include "Engine.h"

namespace fa
{
struct FactoryPreset
{
    juce::String name, category, paper;
    std::vector<std::pair<juce::String, float>> values;   // real (unnormalised) values; choices/bools as index
};
const std::vector<FactoryPreset>& factoryPresets();

class Processor : public juce::AudioProcessor, private juce::Timer
{
public:
    Processor();
    ~Processor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "FASER"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }

    int getNumPrograms() override { return (int) factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int index) override { loadFactoryPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- the paper -----------------------------------------------------------
    bool loadImageFile (const juce::File& f);
    void selectPaper (const juce::String& id);
    PaperPtr getPaper() const { const juce::ScopedLock sl (paperLock); return paper; }
    juce::String getPaperId() const { const juce::ScopedLock sl (paperLock); return paperId; }
    juce::String getPaperName() const { const juce::ScopedLock sl (paperLock); return paperName; }
    std::atomic<int> paperVersion { 0 };
    bool paperLocked = false;     // keep the current paper when changing presets

    // ---- presets ---------------------------------------------------------------
    void loadFactoryPreset (int index);
    juce::String getPresetName() const { return presetName; }
    std::atomic<int> presetVersion { 0 };

    EngineSettings readSettings() const;

    juce::AudioProcessorValueTreeState apvts;
    Engine engine;

private:
    void timerCallback() override { cleanRetired (false); }
    void setPaper (PaperPtr p, const juce::String& id, const juce::String& name, const juce::Image* userImage);
    void cleanRetired (bool all);

    mutable juce::CriticalSection paperLock;
    PaperPtr paper;
    std::atomic<const Paper*> audioPaper { nullptr };
    std::vector<std::pair<PaperPtr, juce::uint32>> retired;   // kept alive until the audio thread surely let go
    juce::String paperId, paperName;
    juce::MemoryBlock userImageData;      // own pictures travel inside the project (JPEG)

    double sampleRate = 48000.0;
    juce::dsp::Reverb reverb;
    juce::SmoothedValue<float> gainSm, grainSm;
    juce::String presetName { "Init" };
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Processor)
};
}
