#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace fa
{
Processor::Processor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FASER", createLayout())
{
    selectPaper (defaultPaperId());
    startTimer (2000);
}

Processor::~Processor()
{
    stopTimer();
}

bool Processor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void Processor::prepareToPlay (double sr, int block)
{
    sampleRate = sr;
    engine.prepare (sr, juce::jmax (block, 4096));
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) juce::jmax (1, block), 2 };
    reverb.prepare (spec); reverb.reset();
    gainSm.reset (sr, 0.03); grainSm.reset (sr, 0.05);
    gainSm.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    grainSm.setCurrentAndTargetValue (apvts.getRawParameterValue (pid::grain)->load());
}

EngineSettings Processor::readSettings() const
{
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    EngineSettings s;
    s.backlight = P (pid::backlight) > 0.5f;
    s.shape = (int) P (pid::shape);
    s.dirDeg = P (pid::dir); s.speed = P (pid::speed); s.hold = P (pid::hold) > 0.5f;
    s.width = P (pid::width); s.follow = P (pid::follow); s.spread = P (pid::spread);
    s.wave = P (pid::wave); s.tone = P (pid::tone); s.noise = P (pid::noise); s.colour = P (pid::colour);
    s.crackle = P (pid::crackle); s.density = P (pid::density);
    s.att = P (pid::att); s.dec = P (pid::dec); s.sus = P (pid::sus); s.rel = P (pid::rel);
    s.vel = P (pid::vel); s.glide = P (pid::glide);
    s.cutoff = P (pid::cutoff); s.reso = P (pid::reso);
    return s;
}

void Processor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals nd;
    buffer.clear();
    const Paper* p = audioPaper.load();
    if (p == nullptr) return;
    const auto s = readSettings();
    engine.render (buffer, midi, *p, s);

    const int n = buffer.getNumSamples(), nch = buffer.getNumChannels();

    // Körnung: a saturation whose drive follows the paper right under the head
    grainSm.setTargetValue (apvts.getRawParameterValue (pid::grain)->load());
    const float* gm = engine.getGrainMod();
    for (int i = 0; i < n; ++i)
    {
        const float k = grainSm.getNextValue();
        if (k < 0.002f) continue;
        const float drive = 1.0f + 7.0f * k * (1.0f + 0.6f * gm[i]);
        const float makeUp = (1.0f + 0.6f * k) / drive;
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            // slightly asymmetric, like fibres that give way more in one direction
            const float x = d[i] * drive + 0.08f * k;
            d[i] = (std::tanh (x) - std::tanh (0.08f * k)) * makeUp;
        }
    }

    // hall
    juce::dsp::Reverb::Parameters rp;
    const float mix = apvts.getRawParameterValue (pid::mix)->load();
    rp.roomSize = 0.3f + 0.68f * apvts.getRawParameterValue (pid::room)->load();
    rp.damping = 0.55f - 0.3f * apvts.getRawParameterValue (pid::room)->load();
    rp.wetLevel = mix * 0.8f;
    rp.dryLevel = 1.0f - mix * 0.5f;
    rp.width = 1.0f;
    reverb.setParameters (rp);
    if (nch >= 2 && mix > 0.001f)
    {
        juce::dsp::AudioBlock<float> blk (buffer);
        reverb.process (juce::dsp::ProcessContextReplacing<float> (blk));
    }

    // level and a gentle safety limiter
    gainSm.setTargetValue (juce::Decibels::decibelsToGain (apvts.getRawParameterValue (pid::gain)->load()));
    for (int i = 0; i < n; ++i)
    {
        const float g = gainSm.getNextValue();
        for (int ch = 0; ch < nch; ++ch)
        {
            auto* d = buffer.getWritePointer (ch);
            const float x = d[i] * g;
            d[i] = std::abs (x) < 0.7f ? x : std::copysign (0.7f + 0.3f * std::tanh ((std::abs (x) - 0.7f) / 0.3f), x);
        }
    }
}

//==============================================================================
void Processor::setPaper (PaperPtr p, const juce::String& id, const juce::String& name, const juce::Image* userImage)
{
    if (! p) return;
    {
        const juce::ScopedLock sl (paperLock);
        if (paper) retired.push_back ({ paper, juce::Time::getMillisecondCounter() });
        paper = p; paperId = id; paperName = name;
        userImageData.reset();
        if (userImage != nullptr && userImage->isValid())
        {
            // stored inside the project, at the resolution FASER reads it
            const float sc = juce::jmin (1.0f, 1024.0f / (float) juce::jmax (userImage->getWidth(), userImage->getHeight()));
            auto small = userImage->rescaled (juce::jmax (8, juce::roundToInt ((float) userImage->getWidth() * sc)),
                                              juce::jmax (8, juce::roundToInt ((float) userImage->getHeight() * sc)),
                                              juce::Graphics::highResamplingQuality);
            juce::JPEGImageFormat jpg; jpg.setQuality (0.92f);
            juce::MemoryOutputStream mo (userImageData, false);
            jpg.writeImageToStream (small, mo);
        }
    }
    audioPaper.store (p.get());
    ++paperVersion;
    cleanRetired (false);
}

void Processor::cleanRetired (bool all)
{
    const juce::ScopedLock sl (paperLock);
    const auto now = juce::Time::getMillisecondCounter();
    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [&] (const auto& r) { return all || now - r.second > 3000; }),
                   retired.end());
}

bool Processor::loadImageFile (const juce::File& f)
{
    auto img = juce::ImageFileFormat::loadFrom (f);
    if (! img.isValid()) return false;
    auto p = analysePicture (img, "user", f.getFileNameWithoutExtension());
    if (! p) return false;
    setPaper (p, "user", f.getFileNameWithoutExtension(), &img);
    return true;
}

void Processor::selectPaper (const juce::String& id)
{
    if (auto p = loadPaper (id))
        setPaper (p, id, paperDisplayName (id), nullptr);
}

//==============================================================================
const juce::String Processor::getProgramName (int i)
{
    const auto& p = factoryPresets();
    return juce::isPositiveAndBelow (i, (int) p.size()) ? p[(size_t) i].name : juce::String();
}

void Processor::loadFactoryPreset (int index)
{
    const auto& all = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) all.size())) return;
    const auto& p = all[(size_t) index];
    // start from defaults so presets do not inherit stray settings
    for (auto* param : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (param))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (auto& [id, v] : p.values)
        if (auto* rp = apvts.getParameter (id))
            rp->setValueNotifyingHost (rp->convertTo0to1 (v));
    if (! paperLocked && p.paper.isNotEmpty() && p.paper != getPaperId()) selectPaper (p.paper);
    presetName = p.name; currentPreset = index;
    ++presetVersion;
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    {
        const juce::ScopedLock sl (paperLock);
        state.setProperty ("paper", paperId, nullptr);
        state.setProperty ("paperName", paperName, nullptr);
        if (paperId == "user" && userImageData.getSize() > 0)
            state.setProperty ("image", userImageData.toBase64Encoding(), nullptr);
        else
            state.removeProperty ("image", nullptr);
    }
    state.setProperty ("headX", engine.headX.load(), nullptr);
    state.setProperty ("headY", engine.headY.load(), nullptr);
    state.setProperty ("preset", presetName, nullptr);
    state.setProperty ("presetIndex", currentPreset, nullptr);
    state.setProperty ("lock", paperLocked, nullptr);
    state.setProperty ("version", JucePlugin_VersionString, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (! xml || ! xml->hasTagName (apvts.state.getType())) return;
    auto state = juce::ValueTree::fromXml (*xml);
    const juce::String id = state.getProperty ("paper", defaultPaperId());
    const juce::String name = state.getProperty ("paperName", "");
    const juce::String img64 = state.getProperty ("image", "");
    const float hx = state.getProperty ("headX", -1.0f), hy = state.getProperty ("headY", -1.0f);
    presetName = state.getProperty ("preset", "Init").toString();
    currentPreset = state.getProperty ("presetIndex", 0);
    paperLocked = state.getProperty ("lock", false);
    for (auto key : { "paper", "paperName", "image", "headX", "headY", "preset", "presetIndex", "lock", "version" })
        state.removeProperty (key, nullptr);
    apvts.replaceState (state);

    bool restored = false;
    if (id == "user" && img64.isNotEmpty())
    {
        juce::MemoryBlock mb;
        if (mb.fromBase64Encoding (img64))
        {
            auto img = juce::ImageFileFormat::loadFrom (mb.getData(), mb.getSize());
            if (auto p = analysePicture (img, "user", name))
            {
                setPaper (p, "user", name, &img);
                restored = true;
            }
        }
    }
    if (! restored)
    {
        auto p = loadPaper (id);
        if (p) setPaper (p, id, paperDisplayName (id), nullptr);
        else selectPaper (defaultPaperId());
    }
    if (hx >= 0 && hy >= 0) engine.setHeadPosition (hx, hy);
    ++presetVersion;
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new fa::Processor(); }
