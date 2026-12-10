// FASER offline tests: every paper, every preset, path shapes, Gegenlicht, Dichte, own scans,
// state round trip, CPU with all voices, GUI snapshots.
//   FaserTests <outDir> [quick]     (run under xvfb-run for the snapshots)
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <iostream>
#include <chrono>

using namespace juce;

static int failures = 0;
#define CHECK(cond, msg) do { if (! (cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

struct PlayResult { float peak = 0; double rms = 0, rmsLate = 0, rtf = 0, hot = 0; bool bad = false; int crackles = 0; };

static void setParam (fa::Processor& p, const char* id, float v)
{
    if (auto* q = p.apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v));
}

static PlayResult play (fa::Processor& p, std::vector<int> notes, double seconds, double releaseSecs,
                        AudioBuffer<float>* capture = nullptr, float velocity = 0.8f)
{
    const double sr = 48000; const int bs = 256;
    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);
    AudioBuffer<float> buf (2, bs);
    const int total = (int) ((seconds + releaseSecs) * sr / bs), offAt = (int) (seconds * sr / bs);
    if (capture) capture->setSize (2, total * bs);
    PlayResult r; double acc = 0, accLate = 0; long cnt = 0, cntLate = 0; double t = 0;
    fa::CrackleEvent ev[256];
    for (int b = 0; b < total; ++b)
    {
        MidiBuffer m;
        if (b == 0) for (auto n : notes) m.addEvent (MidiMessage::noteOn (1, n, velocity), 10);
        if (b == offAt) for (auto n : notes) m.addEvent (MidiMessage::noteOff (1, n), 0);
        const auto t0 = std::chrono::steady_clock::now();
        p.processBlock (buf, m);
        t += std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        r.crackles += p.engine.popCrackles (ev, 256);
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < bs; ++i)
            {
                const float v = buf.getSample (ch, i);
                if (! std::isfinite (v)) { r.bad = true; continue; }
                r.peak = std::max (r.peak, std::abs (v)); acc += (double) v * v; ++cnt; if (std::abs (v) > 0.8f) r.hot += 1;
                if (b > offAt / 2 && b < offAt) { accLate += (double) v * v; ++cntLate; }
            }
        if (capture) for (int ch = 0; ch < 2; ++ch) capture->copyFrom (ch, b * bs, buf, ch, 0, bs);
    }
    r.rms = std::sqrt (acc / std::max (1L, cnt));
    r.rmsLate = std::sqrt (accLate / std::max (1L, cntLate));
    r.hot /= std::max (1L, cnt);
    r.rtf = t / (seconds + releaseSecs);
    return r;
}

static void writeWav (const AudioBuffer<float>& b, const File& f)
{
    f.deleteFile();
    WavAudioFormat wav;
    std::unique_ptr<OutputStream> os (f.createOutputStream());
    if (! os) return;
    auto opts = AudioFormatWriterOptions().withSampleRate (48000).withNumChannels (2).withBitsPerSample (24);
    if (auto w = wav.createWriterFor (os, opts))
        w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
}

static void snapshot (Component& c, const File& f)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    f.deleteFile();
    PNGImageFormat png;
    if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
}

// runs only the head (no notes) for a while; returns how far it travelled (sum of steps)
static float travel (fa::Processor& p, double seconds, std::vector<Point<float>>* path = nullptr)
{
    const double sr = 48000; const int bs = 512;
    p.setPlayConfigDetails (0, 2, sr, bs);
    p.prepareToPlay (sr, bs);
    AudioBuffer<float> buf (2, bs);
    MidiBuffer m;
    auto paper = p.getPaper();
    Point<float> last { p.engine.headX.load(), p.engine.headY.load() };
    float dist = 0;
    for (int b = 0; b < (int) (seconds * sr / bs); ++b)
    {
        p.processBlock (buf, m);
        const Point<float> h { p.engine.headX.load(), p.engine.headY.load() };
        float dx = std::abs (h.x - last.x), dy = std::abs (h.y - last.y);
        dx = std::min (dx, (float) paper->w - dx); dy = std::min (dy, (float) paper->h - dy);
        dist += std::hypot (dx, dy);
        last = h;
        if (path) path->push_back (h);
    }
    return dist;
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI init;
    const File out (argc > 1 ? argv[1] : "/tmp/faser");
    const bool quick = argc > 2 && String (argv[2]) == "quick";
    out.createDirectory();

    auto make = [] { return std::make_unique<fa::Processor>(); };

    // 1. every paper: loads, has fibres and knots to read
    std::cout << "== papers\n";
    for (auto& info : fa::paperLibrary())
    {
        const auto t0 = std::chrono::steady_clock::now();
        auto pp = fa::loadPaper (info.id);
        const double el = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        CHECK (pp != nullptr, "paper does not load: " << info.id);
        if (! pp) continue;
        std::cout << "  " << info.name << "  " << pp->w << "x" << pp->h << "  " << el << " s  knots " << pp->incl[0].size()
                  << "  thin spots " << pp->incl[1].size() << "\n";
        CHECK (pp->incl[0].size() > 100 && pp->incl[1].size() > 100, "too few knots in " << info.id);
        CHECK (el < 3.0, "paper too slow to make: " << info.id);
    }

    // 2. every preset: sound, no NaN, no clipping, CPU
    std::cout << "== presets\n";
    {
        auto pp = make();
        auto& p = *pp;
        for (int i = 0; i < p.getNumPrograms(); ++i)
        {
            p.loadFactoryPreset (i);
            AudioBuffer<float> cap;
            const bool bass = p.getProgramName (i).contains ("Bass");
            auto r = play (p, bass ? std::vector<int> { 36, 43 } : std::vector<int> { 48, 55, 60, 64 }, quick ? 4.0 : 9.0, 4.0, &cap);
            std::cout << "  " << p.getProgramName (i) << "  peak " << r.peak << "  rms " << r.rms << "  rmsLate " << r.rmsLate
                      << "  cpu " << r.rtf << "  crackles " << r.crackles << "\n";
            CHECK (! r.bad, "NaN in " << p.getProgramName (i));
            CHECK (r.hot < 0.002, "limiter working too hard in " << p.getProgramName (i));
            CHECK (r.rmsLate > 0.01, "too quiet " << p.getProgramName (i));
            CHECK (r.rtf < 0.25, "too expensive " << p.getProgramName (i));
            writeWav (cap, out.getChildFile ("preset_" + String (i).paddedLeft ('0', 2) + ".wav"));
        }
    }

    // 3. all twelve voices, wide strip, everything on
    std::cout << "== all voices\n";
    {
        auto pp = make();
        auto& p = *pp;
        setParam (p, fa::pid::width, 200); setParam (p, fa::pid::noise, 1); setParam (p, fa::pid::crackle, 1);
        setParam (p, fa::pid::density, 1); setParam (p, fa::pid::speed, 1);
        auto r = play (p, { 36, 40, 43, 48, 52, 55, 60, 64, 67, 72, 76, 79, 84, 88 }, 5.0, 2.0);
        std::cout << "  peak " << r.peak << "  cpu " << r.rtf << "  crackles " << r.crackles << "  voices\n";
        CHECK (! r.bad && r.rtf < 0.5, "all voices too expensive: " << r.rtf);
    }

    // 4. the reading path: every shape moves, hold stands, fibres are followed
    std::cout << "== path\n";
    {
        auto pp = make();
        auto& p = *pp;
        for (int shape = 0; shape < 4; ++shape)
        {
            p.loadFactoryPreset (0);
            setParam (p, fa::pid::shape, (float) shape);
            setParam (p, fa::pid::speed, 0.6f);
            const float d = travel (p, 10.0);
            const float expect = fa::speedToPixelsPerSecond (0.6f) * 10.0f;
            std::cout << "  shape " << shape << "  travelled " << d << " px (expected about " << expect << ")\n";
            CHECK (d > expect * 0.6f && d < expect * 1.6f, "shape " << shape << " does not travel right");
        }
        setParam (p, fa::pid::hold, 1);
        CHECK (travel (p, 2.0) < 0.01f, "hold does not hold");
        setParam (p, fa::pid::hold, 0);

        // Faser folgen on Kozo: the path should line up with the fibres
        p.selectPaper ("gen:Kozo");
        auto alignment = [&] (float follow)
        {
            setParam (p, fa::pid::shape, 3); setParam (p, fa::pid::follow, follow); setParam (p, fa::pid::dir, 120);
            setParam (p, fa::pid::speed, 0.7f);
            std::vector<Point<float>> path;
            travel (p, 30.0, &path);
            auto paper = p.getPaper();
            double acc = 0; int n = 0;
            for (size_t i = 10; i < path.size(); i += 5)
            {
                const auto a = path[i - 5], b = path[i];
                if (a.getDistanceFrom (b) > 30 || a.getDistanceFrom (b) < 0.5f) continue;
                float fa = 0, coh = 0;
                paper->fibreAt (b.x, b.y, fa, coh);
                const float ang = std::atan2 (b.y - a.y, b.x - a.x);
                acc += std::abs (std::cos (ang - fa)) * coh; ++n;
            }
            return acc / std::max (1, n);
        };
        const double a0 = alignment (0.0), a1 = alignment (1.0);
        std::cout << "  fibre alignment: follow 0 -> " << a0 << ", follow 1 -> " << a1 << "\n";
        CHECK (a1 > a0 + 0.05, "Faser folgen does not follow the fibres");

        // clicking into the paper puts the head there
        p.engine.dragTo (100, 200, true);
        travel (p, 0.3);
        p.engine.dragTo (100, 200, false);
        CHECK (std::abs (p.engine.headX.load() - 100) < 3 && std::abs (p.engine.headY.load() - 200) < 3, "click does not move the head");
    }

    // 5. Gegenlicht sounds different; Dichte opens the crackle
    std::cout << "== light and density\n";
    {
        auto pp = make();
        auto& p = *pp;
        p.selectPaper ("gen:Kozo");
        setParam (p, fa::pid::hold, 1); setParam (p, fa::pid::noise, 0); setParam (p, fa::pid::crackle, 0);
        AudioBuffer<float> a, b;
        p.engine.setHeadPosition (300, 300);
        play (p, { 48 }, 1.0, 0.1, &a);
        setParam (p, fa::pid::backlight, 1);
        p.engine.setHeadPosition (300, 300);
        play (p, { 48 }, 1.0, 0.1, &b);
        double diff = 0, ref = 0;
        for (int i = 24000; i < 48000; ++i) { diff += std::pow (a.getSample (0, i) - b.getSample (0, i), 2.0); ref += std::pow (a.getSample (0, i), 2.0); }
        std::cout << "  Gegenlicht difference " << std::sqrt (diff / ref) << "\n";
        CHECK (std::sqrt (diff / ref) > 0.2, "Gegenlicht makes no difference");

        setParam (p, fa::pid::backlight, 0); setParam (p, fa::pid::hold, 0); setParam (p, fa::pid::crackle, 1);
        int last = -1;
        for (float d : { 0.0f, 0.5f, 1.0f })
        {
            setParam (p, fa::pid::density, d);
            p.engine.setHeadPosition (500, 500);
            const auto r = play (p, { 48, 60 }, 4.0, 0.2);
            std::cout << "  Dichte " << d << "  crackles " << r.crackles << "\n";
            CHECK (r.crackles > last, "Dichte does not add crackle at " << d);
            last = r.crackles;
        }
    }

    // 6. own scan, and the state round trip (parameters, own scan, head position)
    std::cout << "== own scan and state\n";
    {
        Image img (Image::RGB, 640, 480, true);
        {
            Graphics g (img);
            g.fillAll (Colour (0xffeee8dc));
            Random r (3);
            for (int i = 0; i < 1500; ++i)
            {
                g.setColour (Colour (0xff6a6050).withAlpha (0.3f * r.nextFloat()));
                const float x = r.nextFloat() * 640, y = r.nextFloat() * 480, a = r.nextFloat() * 6.28f;
                g.drawLine (x, y, x + std::cos (a) * 30, y + std::sin (a) * 30, 0.8f);
            }
        }
        const File scan = out.getChildFile ("test_scan.png");
        scan.deleteFile();
        { PNGImageFormat png; if (auto os = scan.createOutputStream()) png.writeImageToStream (img, *os); }

        auto pp = make();
        auto& p = *pp;
        p.loadFactoryPreset (3);
        CHECK (p.loadImageFile (scan), "own scan does not load");
        CHECK (p.getPaperId() == "user" && p.getPaper()->w == 640, "own scan not used");
        const auto r = play (p, { 48, 60 }, 2.0, 0.5);
        CHECK (r.rmsLate > 0.01 && ! r.bad, "own scan does not sound");
        p.engine.setHeadPosition (123, 321);
        travel (p, 0.05);
        setParam (p, fa::pid::width, 77); setParam (p, fa::pid::backlight, 1);
        MemoryBlock st; p.getStateInformation (st);
        std::cout << "  state " << st.getSize() << " bytes\n";

        auto pp2 = make();
        auto& p2 = *pp2;
        p2.setStateInformation (st.getData(), (int) st.getSize());
        for (auto* prm : p.getParameters())
            if (auto* r1 = dynamic_cast<RangedAudioParameter*> (prm))
                if (auto* r2 = p2.apvts.getParameter (r1->getParameterID()))
                    CHECK (std::abs (r1->getValue() - r2->getValue()) < 1.0e-4f, "param " << r1->getParameterID());
        CHECK (p2.getPaperId() == "user" && p2.getPaper()->w == 640 && p2.getPaperName() == "test_scan", "own scan not restored");
        travel (p2, 0.02);
        std::cout << "  head restored at " << p2.engine.headX.load() << ", " << p2.engine.headY.load() << "\n";
        CHECK (std::abs (p2.engine.headX.load() - p.engine.headX.load()) < 2.0f, "head position not restored");

        // a project with a generated paper and a preset
        p.loadFactoryPreset (11);
        MemoryBlock st2; p.getStateInformation (st2);
        p2.setStateInformation (st2.getData(), (int) st2.getSize());
        CHECK (p2.getPaperId() == p.getPaperId() && p2.getPresetName() == p.getPresetName(), "preset / paper not restored");
    }

    // 7. GUI snapshots
    std::cout << "== gui\n";
    {
        auto pp = make();
        auto& p = *pp;
        struct Shot { int preset; const char* name; double secs; };
        for (auto shot : { Shot { 0, "erstes_blatt", 30 }, Shot { 6, "gegenlicht", 50 }, Shot { 8, "blueten", 24 },
                           Shot { 3, "kozo_bogen", 22 }, Shot { 12, "strudel", 20 }, Shot { 15, "altes_papier", 10 } })
        {
            const int preset = shot.preset;
            const char* name = shot.name;
            p.loadFactoryPreset (preset);
            std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
            auto* e = dynamic_cast<fa::Editor*> (ed.get());
            p.engine.setHeadPosition ((float) p.getPaper()->w * 0.38f, (float) p.getPaper()->h * 0.4f);
            // let the head travel, and let the interface follow it (it keeps the trail)
            for (double t = 0; t < (quick ? 3.0 : shot.secs); t += 0.25)
            {
                play (p, { 48, 55, 60 }, 0.25, 0.0);
                e->refreshNow();
            }
            // a few more frames with notes held so crackles show
            const double sr = 48000; const int bs = 512;
            AudioBuffer<float> buf (2, bs);
            MidiBuffer m;
            for (int i = 0; i < 3; ++i) m.addEvent (MidiMessage::noteOn (1, 48 + 7 * i, 0.9f), 0);
            for (int b = 0; b < 40; ++b) { p.processBlock (buf, m); m.clear(); e->refreshNow(); }
            snapshot (*e, out.getChildFile (String ("gui_") + name + ".png"));
            ignoreUnused (sr);
        }
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED\n" : String (failures) + " FAILURES\n");
    return failures == 0 ? 0 : 1;
}
