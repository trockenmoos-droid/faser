// FASER — the sound engine: a reading head travels through the paper; voices read it three ways
#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <complex>
#include <atomic>
#include "Paper.h"
#include "Params.h"

namespace fa
{
struct EngineSettings
{
    bool backlight = false;
    int shape = shapeWalk;
    float dirDeg = 30, speed = 0.4f, width = 28, follow = 0.5f, spread = 0.5f;
    bool hold = false;
    float wave = 0.7f, tone = 0.5f, noise = 0.3f, colour = 0.5f, crackle = 0.35f, density = 0.45f;
    float att = 0.03f, dec = 1.2f, sus = 0.7f, rel = 1.4f, vel = 0.7f, glide = 0.0f;
    float cutoff = 7000, reso = 0.15f;
};

// the reading head: where on the sheet we are, and where we are heading
struct HeadState
{
    float x = 512, y = 512, heading = 0.5f;
    float cx = 512, cy = 512, r = 4, theta = 0, rdir = 1;   // spiral
    float meander = 0;                                       // wave
    float walkTurn = 0;                                      // random walk: current turning rate
};

// a crackle, for the interface to light up where it happened
struct CrackleEvent { float x, y, amp; };

class Engine
{
public:
    static constexpr int tableSize = 1024, numLevels = 10, maxVoices = 12, maxGrains = 10;

    Engine();
    void prepare (double sampleRate, int maxBlock);
    void reset();

    // renders one block of the voices (stereo, additive into buffer)
    void render (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi, const Paper& paper, const EngineSettings& s);

    // ---- the head, for the interface and the project ----------------------------
    std::atomic<float> headX { 512 }, headY { 512 }, headAngle { 0.5f };
    std::atomic<int> activeVoices { 0 };
    void dragTo (float x, float y, bool dragging);   // from the interface (paper pixels)
    void setHeadPosition (float x, float y);         // restore from a project

    // crackle events for the interface (lock-free, the interface drains it)
    int popCrackles (CrackleEvent* dest, int max);

    // the current waveform (one reading line), for the interface
    void copyWaveform (std::array<float, 256>& dest) const;

    // per-sample texture of the paper right under the head (drives the "Körnung"), about -1..1
    const float* getGrainMod() const noexcept { return grainMod.data(); }

private:
    struct Frame
    {
        std::vector<std::complex<float>> spec[2];
        std::vector<float> table[2][numLevels];
        bool built[numLevels] {};
        bool stereo = false;
        bool valid = false;
    };

    struct Grain
    {
        bool on = false;
        float x = 0, y = 0, dx = 0, dy = 0;   // path through the knot (px per sample)
        float age = 0, len = 1, amp = 0, gl = 0, gr = 0;
    };

    struct Voice
    {
        bool active = false, held = false, sustained = false;
        int note = -1; float velocity = 0;
        long long age = 0;
        double phase = 0;
        float freq = 220, target = 220;
        juce::ADSR env;
        // noise readers (L, R): a little scribble around the head
        float nx[2] {}, ny[2] {}, ndx[2] {}, ndy[2] {}, nAng[2] {};
        float hp[2] {}, hpIn[2] {};
        // filter state (TPT SVF, per channel)
        float ic1[2] {}, ic2[2] {};
        float g = 0.5f, k = 1.4f, a1 = 0, a2 = 0, a3 = 0;
        std::array<Grain, maxGrains> grains;
        float lastEnv = 0, druck = 0.5f, gain = 1, noiseSpeed = 0.1f;
        int level = 0;
        double inc = 0;
        uint32_t rng = 1;
    };

    void startNote (int note, float velocity);
    void stopNote (int note);
    void handleMidi (const juce::MidiMessage& m, const EngineSettings& s);
    void moveHead (const Paper& p, const EngineSettings& s, float seconds);
    void buildFrame (Frame& f, const Paper& p, const EngineSettings& s);
    void ensureLevel (Frame& f, int level);
    int levelFor (float freq) const noexcept;
    void controlTick (Voice& v, const Paper& p, const EngineSettings& s, int samples);
    float nextRandom (uint32_t& state) const noexcept
    {
        state ^= state << 13; state ^= state >> 17; state ^= state << 5;
        return (float) (state & 0xffffff) / 16777215.0f;
    }

    double sr = 48000;
    juce::dsp::FFT fft { 10 };
    std::vector<float> fftBuf;
    Frame frames[2];
    int cur = 0;
    int samplesToFrame = 0;
    float frameFade = 1.0f, frameFadeStep = 0;
    static constexpr int frameInterval = 512;
    std::array<Voice, maxVoices> voices;
    long long voiceCounter = 0;
    float bend = 0, modWheel = 0, aftertouch = 0, lastFreq = 0;
    bool sustainPedal = false;
    uint32_t mainRng = 0x1234567u;

    HeadState head;
    std::atomic<bool> dragging { false };
    std::atomic<float> dragX { 0 }, dragY { 0 };
    std::atomic<bool> jumpPending { false };
    std::atomic<float> jumpX { 0 }, jumpY { 0 };
    bool wasDragging = false;
    int lastShape = -1;
    float rubPos = 0, rubLp = 0;
    std::vector<float> grainMod;

    juce::AbstractFifo crackleFifo { 256 };
    std::array<CrackleEvent, 256> crackleBuf;
    void pushCrackle (float x, float y, float amp);

    mutable juce::SpinLock waveLock;
    std::array<float, 256> waveShown {};

    int lastBack = -1;     // to rebuild immediately when the light changes
    const Paper* lastPaper = nullptr;
};
}
