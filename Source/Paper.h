// FASER — the sheet of paper that is read: generated handmade papers, scans, analysis
#pragma once
#include <juce_graphics/juce_graphics.h>
#include <memory>
#include <vector>
#include <cmath>

namespace fa
{
// A dense fibre knot or a thin spot: what crackles when the reading strip passes over it.
struct Inclusion
{
    float x, y;        // pixels
    float strength;    // 0..1, relative to the strongest on this sheet
    float rank;        // 0 = strongest .. 1 = weakest (the Dichte knob opens from the strongest down)
    float size;        // rough radius in pixels
};

struct Paper
{
    juce::String id, name;
    int w = 0, h = 0;
    std::vector<float> lum;    // 0 = dark (dense fibre, ink) .. 1 = bright (thin paper), auto-levelled
    std::vector<float> blur;   // local mean of lum (box, radius 10 px)
    float detailNorm[2] { 1.0f, 1.0f };   // 1 / std of the detail signal: [0] reflected, [1] backlit

    // fibre direction field on a coarse grid (cells of oriCell px): doubled-angle vector * coherence
    static constexpr int oriCell = 16;
    int ow = 0, oh = 0;
    std::vector<float> ori2c, ori2s;

    // knots (reflected light: dense) and thin spots (backlit), with a bucket grid for lookups
    static constexpr int bucketCell = 32;
    int bw = 0, bh = 0;
    std::vector<Inclusion> incl[2];
    std::vector<std::vector<int>> buckets[2];

    juce::Image display, backlit;   // what the interface shows (RGB, same size as the map)

    //------------------------------------------------------------------------------
    static inline float wrap (float v, float n) noexcept { return v - n * std::floor (v / n); }

    inline float bilinear (const std::vector<float>& m, float x, float y) const noexcept
    {
        x = wrap (x, (float) w); y = wrap (y, (float) h);
        int x0 = (int) x, y0 = (int) y;
        if (x0 >= w) x0 = w - 1;
        if (y0 >= h) y0 = h - 1;
        const float fx = x - (float) x0, fy = y - (float) y0;
        const int x1 = x0 + 1 < w ? x0 + 1 : 0, y1 = y0 + 1 < h ? y0 + 1 : 0;
        const float* r0 = m.data() + (size_t) y0 * (size_t) w;
        const float* r1 = m.data() + (size_t) y1 * (size_t) w;
        const float a = r0[x0] + (r0[x1] - r0[x0]) * fx;
        const float b = r1[x0] + (r1[x1] - r1[x0]) * fx;
        return a + (b - a) * fy;
    }

    // The sound of the paper at (x, y): local detail, emphasised where the paper "speaks"
    // (dense fibres in reflected light, thin places against the light). Roughly unit variance.
    inline float signal (float x, float y, bool back) const noexcept
    {
        const float l = bilinear (lum, x, y), m = bilinear (blur, x, y);
        const float d = back ? l : 1.0f - l, dm = back ? m : 1.0f - m;
        return (d * d - dm * dm) * detailNorm[back ? 1 : 0];
    }
    inline float densityAt (float x, float y, bool back) const noexcept
    {
        const float m = bilinear (blur, x, y);
        return back ? m : 1.0f - m;
    }

    // fibre orientation (radians, 0..pi) and coherence 0..1 at a point
    void fibreAt (float x, float y, float& angle, float& coherence) const noexcept;

    // all inclusions within radius r of (x, y) (wrapping), up to maxOut; returns count
    int query (bool back, float x, float y, float r, const Inclusion** out, int maxOut) const noexcept;
};

using PaperPtr = std::shared_ptr<const Paper>;

// Analyse any picture into a Paper (grey levels, auto-levels, detail, fibres, inclusions).
// maxSide limits the resolution; keeps the aspect ratio.
PaperPtr analysePicture (const juce::Image& img, const juce::String& id, const juce::String& name, int maxSide = 1024);

// The library: handmade papers generated in code ("gen:..."), scanned papers compiled in from
// assets/papers ("scan:file"), Christoph's ink drawings from assets/drawings ("draw:file").
struct PaperInfo { juce::String id, name, group; };
const std::vector<PaperInfo>& paperLibrary();
PaperPtr loadPaper (const juce::String& id);    // cached; nullptr if unknown
juce::String paperDisplayName (const juce::String& id);
juce::String defaultPaperId();

// a drawing from assets/drawings as a picture (for the interface)
juce::Image drawingImage (const juce::String& file);
// handmade paper for the interface background (not read, just shown)
juce::Image makeBackgroundPaper (int w, int h, int seed);
}
