#include "Engine.h"
#include <climits>

namespace fa
{
static constexpr float twoPi = juce::MathConstants<float>::twoPi;

static inline float angleDiff (float a, float b) noexcept   // a - b, wrapped to -pi..pi
{
    float d = std::fmod (a - b + juce::MathConstants<float>::pi, twoPi);
    if (d < 0) d += twoPi;
    return d - juce::MathConstants<float>::pi;
}

Engine::Engine()
{
    fftBuf.resize ((size_t) tableSize * 2);
    for (auto& f : frames)
    {
        for (int c = 0; c < 2; ++c)
        {
            f.spec[c].assign ((size_t) tableSize / 2 + 1, {});
            for (auto& t : f.table[c]) t.assign ((size_t) tableSize + 1, 0.0f);
        }
    }
    grainMod.assign (4096, 0.0f);
}

void Engine::prepare (double sampleRate, int maxBlock)
{
    sr = sampleRate;
    grainMod.assign ((size_t) juce::jmax (4096, maxBlock), 0.0f);
    reset();
}

void Engine::reset()
{
    for (auto& v : voices) { v.active = false; v.env.reset(); for (auto& g : v.grains) g.on = false; }
    for (auto& f : frames) { f.valid = false; for (auto& b : f.built) b = false; }
    samplesToFrame = 0;
    frameFade = 1.0f;
    activeVoices = 0;
    bend = modWheel = aftertouch = 0;
    sustainPedal = false;
}

//==============================================================================
void Engine::dragTo (float x, float y, bool isDragging)
{
    dragX = x; dragY = y;
    if (isDragging && ! dragging.load()) { jumpX = x; jumpY = y; jumpPending = true; }
    dragging = isDragging;
}

void Engine::setHeadPosition (float x, float y)
{
    jumpX = x; jumpY = y; jumpPending = true;
    headX = x; headY = y;
}

void Engine::pushCrackle (float x, float y, float amp)
{
    int s1, n1, s2, n2;
    crackleFifo.prepareToWrite (1, s1, n1, s2, n2);
    if (n1 > 0) crackleBuf[(size_t) s1] = { x, y, amp };
    else if (n2 > 0) crackleBuf[(size_t) s2] = { x, y, amp };
    crackleFifo.finishedWrite (n1 + n2);
}

int Engine::popCrackles (CrackleEvent* dest, int max)
{
    int s1, n1, s2, n2;
    crackleFifo.prepareToRead (max, s1, n1, s2, n2);
    for (int i = 0; i < n1; ++i) dest[i] = crackleBuf[(size_t) (s1 + i)];
    for (int i = 0; i < n2; ++i) dest[n1 + i] = crackleBuf[(size_t) (s2 + i)];
    crackleFifo.finishedRead (n1 + n2);
    return n1 + n2;
}

void Engine::copyWaveform (std::array<float, 256>& dest) const
{
    const juce::SpinLock::ScopedLockType sl (waveLock);
    dest = waveShown;
}

//==============================================================================
// The head travels through the sheet. Its path is described per distance, not per time,
// so the same settings draw the same kind of line at any tempo.
void Engine::moveHead (const Paper& p, const EngineSettings& s, float dt)
{
    const float W = (float) p.w, H = (float) p.h;
    if (jumpPending.exchange (false))
    {
        head.x = Paper::wrap (jumpX.load(), W); head.y = Paper::wrap (jumpY.load(), H);
        head.cx = head.x; head.cy = head.y; head.r = 3; head.rdir = 1;
    }
    if (dragging.load())
    {
        const float tx = dragX.load(), ty = dragY.load();
        const float k = 1.0f - std::exp (-dt / 0.02f);
        const float dx = tx - head.x, dy = ty - head.y;
        if (std::abs (dx) < W * 0.5f && std::abs (dy) < H * 0.5f)
        {
            if (dx * dx + dy * dy > 0.05f) head.heading = std::atan2 (dy, dx);
            head.x += dx * k; head.y += dy * k;
        }
        else { head.x = tx; head.y = ty; }
        head.cx = head.x; head.cy = head.y; head.r = 3; head.rdir = 1;
        wasDragging = true;
        return;
    }
    wasDragging = false;
    if (s.hold) return;

    const float dist = speedToPixelsPerSecond (s.speed) * dt;
    const float base = juce::degreesToRadians (s.dirDeg);
    if (s.shape == shapeSpiral && lastShape != shapeSpiral)
    {
        // start a new spiral right where the head is, heading on as before
        head.r = 3; head.rdir = 1;
        head.theta = head.heading - juce::MathConstants<float>::halfPi;
        head.cx = head.x - head.r * std::cos (head.theta);
        head.cy = head.y - head.r * std::sin (head.theta);
    }
    lastShape = s.shape;
    if (s.shape == shapeSpiral)
    {
        const float pitch = juce::jmax (s.width, 6.0f) * 1.1f;
        const float rMax = 0.45f * juce::jmin (W, H);
        // arc length along the spiral = dist (tangential and radial motion together)
        const float dth = dist / std::sqrt (head.r * head.r + std::pow (pitch / twoPi, 2.0f));
        head.theta = std::fmod (head.theta + dth, twoPi);
        head.r += head.rdir * pitch * dth / twoPi;
        if (head.r > rMax) head.rdir = -1;
        if (head.r < 3.0f) head.rdir = 1;
        // the whole spiral slowly wanders in the chosen direction
        head.cx = Paper::wrap (head.cx + std::cos (base) * dist * 0.04f, W);
        head.cy = Paper::wrap (head.cy + std::sin (base) * dist * 0.04f, H);
        head.x = Paper::wrap (head.cx + head.r * std::cos (head.theta), W);
        head.y = Paper::wrap (head.cy + head.r * std::sin (head.theta), H);
        head.heading = head.theta + juce::MathConstants<float>::halfPi;
        return;
    }

    if (s.shape == shapeStraight)
        head.heading += angleDiff (base, head.heading) * juce::jmin (1.0f, dist / 30.0f);
    else if (s.shape == shapeWave)
    {
        const float lambda = 6.0f * s.width + 50.0f;
        head.meander = std::fmod (head.meander + dist / lambda * twoPi, twoPi);
        const float desired = base + 0.9f * std::sin (head.meander);
        head.heading += angleDiff (desired, head.heading) * juce::jmin (1.0f, dist / 8.0f);
    }
    else
    {
        // random walk: the curvature itself wanders, so the path makes long, natural bends
        const float g = (nextRandom (mainRng) + nextRandom (mainRng) + nextRandom (mainRng) - 1.5f) * 2.0f;
        head.walkTurn += g * 0.006f * std::sqrt (juce::jmax (dist, 1.0e-4f)) - head.walkTurn * dist / 90.0f;
        head.walkTurn = juce::jlimit (-0.045f, 0.045f, head.walkTurn);
        head.heading += head.walkTurn * dist + angleDiff (base, head.heading) * dist / 700.0f;
    }

    if (s.follow > 0.001f)
    {
        float fa = 0, coh = 0;
        p.fibreAt (head.x, head.y, fa, coh);
        // fibres have no front and back: take the orientation closer to where we are going
        if (std::abs (angleDiff (fa, head.heading)) > juce::MathConstants<float>::halfPi) fa += juce::MathConstants<float>::pi;
        const float pull = s.follow * std::pow (juce::jlimit (0.0f, 1.0f, coh * 1.6f), 0.7f);
        head.heading += angleDiff (fa, head.heading) * juce::jmin (1.0f, pull * dist / 6.0f);
    }
    head.heading = std::fmod (head.heading, twoPi);
    head.x = Paper::wrap (head.x + std::cos (head.heading) * dist, W);
    head.y = Paper::wrap (head.y + std::sin (head.heading) * dist, H);
}

//==============================================================================
// One reading line across the strip becomes one cycle of the wave. Narrow strip: a few
// fibres stretched over a whole cycle (soft). Wide strip: many fibres per cycle (bright).
void Engine::buildFrame (Frame& f, const Paper& p, const EngineSettings& s)
{
    const bool back = s.backlight;
    const float tx = std::cos (head.heading), ty = std::sin (head.heading);
    const float nx = -ty, ny = tx;
    const int half = tableSize / 2;
    const float W = s.width;
    f.stereo = s.spread > 0.01f;
    const float off = s.spread * (3.0f + W * 0.35f);
    const int nch = f.stereo ? 2 : 1;
    std::array<float, 256> shown {};

    for (int ch = 0; ch < nch; ++ch)
    {
        const float o = f.stereo ? (ch == 0 ? -off : off) : 0.0f;
        for (int i = 0; i < half; ++i)
        {
            const float q = ((float) i / (float) (half - 1) - 0.5f) * W;
            float acc = 0;
            for (float a : { -0.7f, 0.0f, 0.7f })
                acc += p.signal (head.x + tx * (o + a) + nx * q, head.y + ty * (o + a) + ny * q, back);
            const float v = acc / 3.0f;
            fftBuf[(size_t) i] = v;
            fftBuf[(size_t) (tableSize - 1 - i)] = v;   // forth and back: a scanner bar
            if (ch == 0 && (i & 1) == 0) shown[(size_t) (i / 2)] = v;
        }
        // how much is going on in this line at all: smooth paper reads quieter, never amplified up
        double m = 0, q = 0;
        for (int i = 0; i < half; ++i) { m += fftBuf[(size_t) i]; q += (double) fftBuf[(size_t) i] * fftBuf[(size_t) i]; }
        m /= half;
        const float rawRms = (float) std::sqrt (juce::jmax (0.0, q / half - m * m));
        std::fill (fftBuf.begin() + tableSize, fftBuf.end(), 0.0f);
        fft.performRealOnlyForwardTransform (fftBuf.data(), true);
        auto* X = reinterpret_cast<std::complex<float>*> (fftBuf.data());
        const int nb = tableSize / 2;
        X[0] = 0; X[nb] = 0;
        // Ton: tilt towards the low harmonics and make sure the fundamental is there
        float maxMag = 0;
        for (int k = 1; k < nb; ++k)
        {
            X[k] *= std::pow ((float) k, -1.1f * s.tone);
            maxMag = juce::jmax (maxMag, std::abs (X[k]));
        }
        const float want = s.tone * 0.9f * maxMag, m1 = std::abs (X[1]);
        if (m1 < want) X[1] = m1 > 1.0e-6f ? X[1] * (want / m1) : std::complex<float> (want, 0.0f);
        // keep each partial's sign from the previous reading, so the crossfade never cancels it
        const Frame& prev = frames[&f == &frames[0] ? 1 : 0];
        if (prev.valid)
            for (int k = 1; k < nb; ++k)
                if ((X[k] * std::conj (prev.spec[ch][(size_t) k])).real() < 0.0f) X[k] = -X[k];
        double e = 0;
        for (int k = 1; k < nb; ++k) e += 2.0 * (double) std::norm (X[k]);
        const float rms = (float) std::sqrt (e) / (float) tableSize;
        const float g = rms > 1.0e-6f ? 0.32f / rms * juce::jmin (1.0f, rawRms / 0.35f) : 0.0f;
        for (int k = 0; k <= nb; ++k) f.spec[ch][(size_t) k] = X[k] * g;
    }
    if (! f.stereo) f.spec[1] = f.spec[0];
    for (auto& b : f.built) b = false;
    f.valid = true;

    // for the interface: the reading line, normalised
    float mx = 1.0e-6f;
    for (auto v : shown) mx = juce::jmax (mx, std::abs (v));
    for (auto& v : shown) v /= mx;
    const juce::SpinLock::ScopedTryLockType sl (waveLock);
    if (sl.isLocked()) waveShown = shown;
}

void Engine::ensureLevel (Frame& f, int level)
{
    if (! f.valid || f.built[level]) return;
    const int nb = tableSize / 2, maxH = nb >> level;
    const int nch = f.stereo ? 2 : 1;
    for (int ch = 0; ch < nch; ++ch)
    {
        auto* X = reinterpret_cast<std::complex<float>*> (fftBuf.data());
        for (int k = 0; k <= nb; ++k) X[k] = (k <= maxH && k < nb) ? f.spec[ch][(size_t) k] : std::complex<float> (0, 0);
        fft.performRealOnlyInverseTransform (fftBuf.data());
        auto& t = f.table[ch][level];
        for (int i = 0; i < tableSize; ++i) t[(size_t) i] = fftBuf[(size_t) i];
        t[(size_t) tableSize] = t[0];
    }
    if (! f.stereo) f.table[1][level] = f.table[0][level];
    f.built[level] = true;
}

int Engine::levelFor (float freq) const noexcept
{
    const float allowed = 0.45f * (float) sr / juce::jmax (1.0f, freq);
    int L = 0;
    while (L < numLevels - 1 && (float) ((tableSize / 2) >> L) > allowed) ++L;
    return L;
}

//==============================================================================
void Engine::startNote (int note, float velocity)
{
    Voice* v = nullptr;
    for (auto& c : voices) if (c.active && c.note == note) { v = &c; break; }
    if (! v) for (auto& c : voices) if (! c.active) { v = &c; break; }
    if (! v)
    {
        // steal: the oldest released voice, otherwise the oldest
        long long best = LLONG_MAX;
        for (auto& c : voices) if (! c.held && c.age < best) { best = c.age; v = &c; }
        if (! v) { best = LLONG_MAX; for (auto& c : voices) if (c.age < best) { best = c.age; v = &c; } }
    }
    const bool fresh = ! v->active;
    v->active = true; v->held = true; v->sustained = false;
    v->note = note; v->velocity = velocity; v->age = ++voiceCounter;
    v->target = (float) juce::MidiMessage::getMidiNoteInHertz (note);
    v->rng = 0x9e3779b9u * (uint32_t) (voiceCounter + 7);
    if (fresh)
    {
        v->phase = nextRandom (v->rng);
        v->freq = lastFreq > 0 ? lastFreq : v->target;
        for (int c = 0; c < 2; ++c)
        {
            v->nx[c] = (nextRandom (v->rng) - 0.5f) * 6.0f; v->ny[c] = (nextRandom (v->rng) - 0.5f) * 6.0f;
            v->nAng[c] = nextRandom (v->rng) * twoPi;
            v->hp[c] = v->hpIn[c] = v->ic1[c] = v->ic2[c] = 0;
        }
        for (auto& g : v->grains) g.on = false;
        v->env.reset();
    }
    else if (lastFreq > 0) v->freq = lastFreq;
    lastFreq = v->target;
    v->env.noteOn();
}

void Engine::stopNote (int note)
{
    for (auto& v : voices)
        if (v.active && v.held && v.note == note)
        {
            v.held = false;
            if (sustainPedal) v.sustained = true;
            else v.env.noteOff();
        }
}

void Engine::handleMidi (const juce::MidiMessage& m, const EngineSettings&)
{
    if (m.isNoteOn()) startNote (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff()) stopNote (m.getNoteNumber());
    else if (m.isPitchWheel()) bend = ((float) m.getPitchWheelValue() - 8192.0f) / 8192.0f;
    else if (m.isController())
    {
        const int cc = m.getControllerNumber();
        if (cc == 1) modWheel = (float) m.getControllerValue() / 127.0f;
        else if (cc == 64)
        {
            sustainPedal = m.getControllerValue() >= 64;
            if (! sustainPedal)
                for (auto& v : voices) if (v.active && v.sustained) { v.sustained = false; v.env.noteOff(); }
        }
        else if (cc == 120 || cc == 123)
            for (auto& v : voices) { if (cc == 120) v.active = false; else if (v.active) { v.held = false; v.env.noteOff(); } }
    }
    else if (m.isChannelPressure()) aftertouch = (float) m.getChannelPressureValue() / 127.0f;
    else if (m.isAftertouch()) aftertouch = juce::jmax (aftertouch * 0.9f, (float) m.getAfterTouchValue() / 127.0f);
}

//==============================================================================
// Every 32 samples: pitch, pressure, filter, the noise scribble and the crackle.
void Engine::controlTick (Voice& v, const Paper& p, const EngineSettings& s, int n)
{
    const float dt = (float) n / (float) sr;
    if (s.glide > 0.0005f) v.freq *= std::pow (v.target / v.freq, 1.0f - std::exp (-dt / s.glide));
    else v.freq = v.target;
    const float f = v.freq * std::pow (2.0f, bend * 2.0f / 12.0f);
    v.inc = (double) f / sr;
    v.level = levelFor (f);
    ensureLevel (frames[cur], v.level);
    ensureLevel (frames[1 - cur], v.level);

    // pressure: velocity (as much as Anschlag says), mod wheel, aftertouch
    const float S = s.vel;
    v.druck = juce::jlimit (0.0f, 1.6f, (1.0f - S) * 0.65f + S * v.velocity + 0.6f * modWheel + 0.6f * aftertouch);
    v.gain = (1.0f - S) + S * std::pow (v.velocity, 1.2f);
    v.env.setParameters ({ s.att, s.dec, s.sus, s.rel });

    const float key = juce::jlimit (0.4f, 2.5f, std::sqrt (f / 261.6f));
    const float fc = juce::jlimit (30.0f, 0.46f * (float) sr,
                                   s.cutoff * std::pow (2.0f, (v.druck - 0.65f) * 2.5f) * std::pow (f / 261.6f, 0.35f));
    v.g = std::tan (juce::MathConstants<float>::pi * fc / (float) sr);
    v.k = 1.0f / (0.55f + s.reso * s.reso * 9.0f);
    v.a1 = 1.0f / (1.0f + v.g * (v.g + v.k)); v.a2 = v.g * v.a1; v.a3 = v.g * v.a2;

    // the noise reader: a little scribble that rubs over the paper around the head
    v.noiseSpeed = juce::jmin (1.0f, 0.003f * std::pow (300.0f, s.colour) * key * (0.7f + 0.6f * v.druck));
    const float R = juce::jmax (s.width * 0.5f, 3.0f);
    for (int c = 0; c < 2; ++c)
    {
        v.nAng[c] += (nextRandom (v.rng) - 0.5f) * 0.9f;
        const float d2 = v.nx[c] * v.nx[c] + v.ny[c] * v.ny[c];
        if (d2 > R * R) v.nAng[c] += angleDiff (std::atan2 (-v.ny[c], -v.nx[c]), v.nAng[c]) * 0.35f;
        v.ndx[c] = std::cos (v.nAng[c]) * v.noiseSpeed;
        v.ndy[c] = std::sin (v.nAng[c]) * v.noiseSpeed;
    }

    // crackle: knots (or thin spots) under the strip trigger small grains read from the paper
    if (s.crackle > 0.001f && v.lastEnv > 0.001f)
    {
        const Inclusion* found[96];
        const float Rq = juce::jmax (s.width * 0.5f, 16.0f) + 16.0f;
        const int cnt = p.query (s.backlight, head.x, head.y, Rq, found, 96);
        const float frac = 0.03f * std::pow (34.0f, s.density);   // Dichte: from the strongest 3 % to all of them
        float weights[96], total = 0;
        for (int i = 0; i < cnt; ++i)
        {
            weights[i] = 0;
            if (found[i]->rank > frac) continue;
            float dx = std::abs (found[i]->x - head.x), dy = std::abs (found[i]->y - head.y);
            dx = juce::jmin (dx, (float) p.w - dx); dy = juce::jmin (dy, (float) p.h - dy);
            const float near = 1.0f - juce::jmin (1.0f, std::sqrt (dx * dx + dy * dy) / Rq);
            weights[i] = found[i]->strength * (0.3f + 0.7f * near);
            total += weights[i];
        }
        float lam = total * (4.0f + 20.0f * s.density) * (0.35f + 1.1f * v.druck) * std::sqrt (v.lastEnv) * dt;
        const float tX = std::cos (head.heading), tY = std::sin (head.heading);
        while (lam > 0 && total > 0)
        {
            if (nextRandom (v.rng) < juce::jmin (lam, 1.0f))
            {
                float pick = nextRandom (v.rng) * total;
                int idx = 0;
                while (idx < cnt - 1 && pick > weights[idx]) { pick -= weights[idx]; ++idx; }
                const auto& in = *found[idx];
                // a free grain, or the oldest
                Grain* gr = &v.grains[0];
                for (auto& gg : v.grains) { if (! gg.on) { gr = &gg; break; } if (gg.age > gr->age) gr = &gg; }
                const float sz = juce::jmax (1.0f, in.size);
                const float a = nextRandom (v.rng) * twoPi;
                const float span = 6.0f * sz + 4.0f;
                const float len = juce::jlimit (0.0003f * (float) sr, 0.012f * (float) sr,
                                                (0.0004f + 0.0015f * sz) * (float) sr / std::pow (key, 0.8f) * (0.6f + 0.8f * nextRandom (v.rng)));
                gr->on = true; gr->age = 0; gr->len = len;
                gr->x = in.x - std::cos (a) * span * 0.5f; gr->y = in.y - std::sin (a) * span * 0.5f;
                gr->dx = std::cos (a) * span / len; gr->dy = std::sin (a) * span / len;
                gr->amp = (0.35f + 0.65f * in.strength) * (0.5f + 0.5f * juce::jmin (1.0f, v.druck)) * (0.6f + 0.4f * nextRandom (v.rng));
                // left or right of the path decides where in the stereo field it crackles
                float rx = in.x - head.x, ry = in.y - head.y;
                if (rx > (float) p.w * 0.5f) rx -= (float) p.w;
                if (rx < -(float) p.w * 0.5f) rx += (float) p.w;
                if (ry > (float) p.h * 0.5f) ry -= (float) p.h;
                if (ry < -(float) p.h * 0.5f) ry += (float) p.h;
                const float side = juce::jlimit (-1.0f, 1.0f, (-tY * rx + tX * ry) / Rq);
                const float pan = side * (0.25f + 0.75f * s.spread);
                gr->gl = std::sqrt (0.5f * (1.0f - pan)); gr->gr = std::sqrt (0.5f * (1.0f + pan));
                pushCrackle (in.x, in.y, gr->amp);
            }
            lam -= 1.0f;
        }
    }
}

//==============================================================================
void Engine::render (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi, const Paper& paper, const EngineSettings& s)
{
    const int n = out.getNumSamples();
    if ((int) grainMod.size() < n) return;   // never allocate here; prepare() sizes it
    auto* L = out.getWritePointer (0);
    auto* R = out.getNumChannels() > 1 ? out.getWritePointer (1) : nullptr;
    const bool back = s.backlight;

    if (&paper != lastPaper || (back ? 1 : 0) != lastBack)
    {
        // a new sheet, or the light changed: read the new paper right away (with a short crossfade)
        if (&paper != lastPaper)
        {
            head.x = Paper::wrap (head.x, (float) paper.w); head.y = Paper::wrap (head.y, (float) paper.h);
            head.cx = Paper::wrap (head.cx, (float) paper.w); head.cy = Paper::wrap (head.cy, (float) paper.h);
        }
        lastPaper = &paper; lastBack = back ? 1 : 0;
        samplesToFrame = 0;
    }

    const float wLev = s.wave, nLev = s.noise * 0.55f, cLev = s.crackle * 1.4f;
    auto midiIt = midi.cbegin();
    int pos = 0;
    while (pos < n)
    {
        int seg = juce::jmin (32, n - pos);
        if (samplesToFrame > 0) seg = juce::jmin (seg, samplesToFrame);
        for (; midiIt != midi.cend() && (*midiIt).samplePosition < pos + seg; ++midiIt)
            handleMidi ((*midiIt).getMessage(), s);

        moveHead (paper, s, (float) seg / (float) sr);
        if (samplesToFrame <= 0)
        {
            const bool first = ! frames[cur].valid;
            cur = 1 - cur;
            buildFrame (frames[cur], paper, s);
            if (first) { frames[1 - cur] = frames[cur]; }
            frameFade = 0.0f;
            frameFadeStep = 1.0f / (float) frameInterval;
            samplesToFrame = frameInterval;
        }

        // texture under the head for the Körnung: a slow circle around the head, smoothed
        {
            const float rr = 6.0f + 0.25f * s.width;
            const float step = 0.05f / rr;
            for (int i = 0; i < seg; ++i)
            {
                rubPos += step;
                if (rubPos > twoPi) rubPos -= twoPi;
                const float x = std::tanh (0.5f * paper.signal (head.x + rr * std::cos (rubPos), head.y + rr * std::sin (rubPos), back));
                rubLp += (x - rubLp) * 0.02f;
                grainMod[(size_t) (pos + i)] = rubLp;
            }
        }

        const Frame& A = frames[1 - cur];
        const Frame& B = frames[cur];
        int alive = 0;
        for (auto& v : voices)
        {
            if (! v.active) continue;
            controlTick (v, paper, s, seg);
            const float* ta[2] = { A.table[0][v.level].data(), A.table[1][v.level].data() };
            const float* tb[2] = { B.table[0][v.level].data(), B.table[1][v.level].data() };
            float fade = frameFade;
            for (int i = 0; i < seg; ++i)
            {
                // the wave: one reading line, as a cycle
                const double ph = v.phase * tableSize;
                const int i0 = (int) ph;
                const float fr = (float) (ph - i0);
                float o[2];
                for (int c = 0; c < 2; ++c)
                {
                    const float a = ta[c][i0] + (ta[c][i0 + 1] - ta[c][i0]) * fr;
                    const float b = tb[c][i0] + (tb[c][i0 + 1] - tb[c][i0]) * fr;
                    o[c] = (a + (b - a) * fade) * wLev;
                }
                v.phase += v.inc;
                if (v.phase >= 1.0) v.phase -= 1.0;
                fade = juce::jmin (1.0f, fade + frameFadeStep);

                // the fibre noise: what the scribble feels
                if (nLev > 0.0005f)
                    for (int c = 0; c < 2; ++c)
                    {
                        v.nx[c] += v.ndx[c]; v.ny[c] += v.ndy[c];
                        const float x = paper.signal (head.x + v.nx[c] + (c ? 0.5f : 0.0f), head.y + v.ny[c], back);
                        const float y = x - v.hpIn[c] + 0.996f * v.hp[c];   // DC blocker
                        v.hpIn[c] = x; v.hp[c] = y;
                        o[c] += y * nLev;
                    }

                // the crackle grains
                if (cLev > 0.0005f)
                    for (auto& g : v.grains)
                    {
                        if (! g.on) continue;
                        const float att = 6.0f;
                        const float e = g.age < att ? g.age / att : std::exp (-(g.age - att) / (g.len * 0.3f));
                        const float x = paper.signal (g.x, g.y, back) * e * g.amp * cLev;
                        o[0] += x * g.gl; o[1] += x * g.gr;
                        g.x += g.dx; g.y += g.dy; g.age += 1.0f;
                        if (g.age > g.len * 1.6f) g.on = false;
                    }

                const float env = v.env.getNextSample();
                const float amp = env * v.gain;
                for (int c = 0; c < 2; ++c)
                {
                    const float v3 = o[c] - v.ic2[c];
                    const float v1 = v.a1 * v.ic1[c] + v.a2 * v3;
                    const float v2 = v.ic2[c] + v.a2 * v.ic1[c] + v.a3 * v3;
                    v.ic1[c] = 2.0f * v1 - v.ic1[c];
                    v.ic2[c] = 2.0f * v2 - v.ic2[c];
                    o[c] = v2 * amp;
                }
                if (R) { L[pos + i] += o[0]; R[pos + i] += o[1]; }
                else L[pos + i] += 0.5f * (o[0] + o[1]);
                v.lastEnv = env;
            }
            if (! v.env.isActive()) { v.active = false; v.held = false; for (auto& g : v.grains) g.on = false; }
            else ++alive;
        }
        activeVoices = alive;
        frameFade = juce::jmin (1.0f, frameFade + frameFadeStep * (float) seg);
        samplesToFrame -= seg;
        pos += seg;
    }
    for (; midiIt != midi.cend(); ++midiIt) handleMidi ((*midiIt).getMessage(), s);

    headX = head.x; headY = head.y; headAngle = head.heading;
}
}
