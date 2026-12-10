#include "Paper.h"
#include "BinaryData.h"
#include <algorithm>
#include <deque>
#include <map>
#include <mutex>

namespace fa
{
//==============================================================================
// noise that tiles: every generated paper wraps around seamlessly, so the reading head can
// travel forever without hitting an edge.
static inline float hashf (int x, int y, int s) noexcept
{
    uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u + (uint32_t) s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float) (h & 0xffffff) / 16777215.0f;
}

static inline float smoothT (float t) noexcept { return t * t * (3.0f - 2.0f * t); }

static float vnoiseP (float x, float y, int p, int s) noexcept
{
    const float fx0 = std::floor (x), fy0 = std::floor (y);
    const int xi = (int) fx0, yi = (int) fy0;
    const float fx = smoothT (x - fx0), fy = smoothT (y - fy0);
    auto m = [p] (int v) { return ((v % p) + p) % p; };
    const int x0 = m (xi), x1 = m (xi + 1), y0 = m (yi), y1 = m (yi + 1);
    const float a = hashf (x0, y0, s), b = hashf (x1, y0, s), c = hashf (x0, y1, s), d = hashf (x1, y1, s);
    return a + (b - a) * fx + (c - a) * fy + (a - b - c + d) * fx * fy;
}

// u, v in [0, 1) across the sheet; base = lattice cells across the sheet
static float fbmP (float u, float v, int base, int seed, int oct, float gain = 0.5f) noexcept
{
    float sum = 0, amp = 1, norm = 0;
    int p = base;
    for (int o = 0; o < oct; ++o)
    {
        sum += amp * vnoiseP (u * (float) p, v * (float) p, p, seed + o * 31);
        norm += amp; amp *= gain; p *= 2;
    }
    return sum / norm;
}

//==============================================================================
// A float canvas that wraps around: fibres are laid into it like pulp onto the mould.
struct Canvas
{
    int w, h;
    std::vector<float> v;
    Canvas (int W, int H) : w (W), h (H), v ((size_t) (W * H), 0.0f) {}

    inline void add (int x, int y, float a) noexcept
    {
        x = ((x % w) + w) % w; y = ((y % h) + h) % h;
        v[(size_t) (y * w + x)] += a;
    }
    inline void splat (float x, float y, float a) noexcept
    {
        const float fx0 = std::floor (x), fy0 = std::floor (y);
        const int x0 = (int) fx0, y0 = (int) fy0;
        const float fx = x - fx0, fy = y - fy0;
        add (x0, y0, a * (1 - fx) * (1 - fy)); add (x0 + 1, y0, a * fx * (1 - fy));
        add (x0, y0 + 1, a * (1 - fx) * fy);   add (x0 + 1, y0 + 1, a * fx * fy);
    }
    inline void disk (float x, float y, float r, float a) noexcept
    {
        if (r < 0.75f) { splat (x, y, a); return; }
        const int x0 = (int) std::floor (x - r - 1), x1 = (int) std::ceil (x + r + 1);
        const int y0 = (int) std::floor (y - r - 1), y1 = (int) std::ceil (y + r + 1);
        for (int yy = y0; yy <= y1; ++yy)
            for (int xx = x0; xx <= x1; ++xx)
            {
                const float d = std::hypot ((float) xx - x, (float) yy - y);
                const float k = juce::jlimit (0.0f, 1.0f, r + 0.5f - d);
                if (k > 0) add (xx, yy, a * k);
            }
    }
    // one fibre: a slightly curling line, laid down step by step
    void fibre (juce::Random& r, float x, float y, float angle, float len, float width, float curl, float amount)
    {
        const float step = 0.6f;
        const int n = juce::jmax (2, (int) (len / step));
        float a = angle;
        for (int i = 0; i < n; ++i)
        {
            const float t = (float) i / (float) n;
            const float taper = juce::jmin (1.0f, juce::jmin (t, 1.0f - t) * 6.0f + 0.15f);
            disk (x, y, width * 0.5f * taper, amount * step * (width < 1.0f ? width : 1.0f));
            a += (r.nextFloat() - 0.5f) * curl;
            x += std::cos (a) * step; y += std::sin (a) * step;
        }
    }
};

static float gaussR (juce::Random& r)
{
    float s = 0;
    for (int i = 0; i < 4; ++i) s += r.nextFloat();
    return (s - 2.0f) * 1.732f;   // roughly unit variance
}

static inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }

//==============================================================================
// The handmade papers. Each returns a raw brightness map (any range; auto-levelled later).
static constexpr int G = 1024;

static std::vector<float> formation (int seed, int base, float wBase, int base2, float w2)
{
    std::vector<float> f ((size_t) (G * G));
    for (int y = 0; y < G; ++y)
        for (int x = 0; x < G; ++x)
        {
            const float u = (float) x / G, v = (float) y / G;
            f[(size_t) (y * G + x)] = wBase * fbmP (u, v, base, seed, 5) + w2 * fbmP (u, v, base2, seed + 7, 3);
        }
    return f;
}

static void finish (std::vector<float>& lum, const std::vector<float>& form, const Canvas& c,
                    float formW, float fibreW, float grain, int seed)
{
    lum.resize ((size_t) (G * G));
    for (int y = 0; y < G; ++y)
        for (int x = 0; x < G; ++x)
        {
            const size_t i = (size_t) (y * G + x);
            const float g = (hashf (x, y, seed + 99) - 0.5f) * grain;
            lum[i] = 1.0f - formW * form[i] - fibreW * c.v[i] + g;
        }
}

// cotton rag ("Hadern"): cloudy formation, short random fibres, a few impurities
static void layHadern (Canvas& c, juce::Random& r, int nFibres, float brightShare)
{
    for (int i = 0; i < nFibres; ++i)
    {
        const float len = 6.0f + 50.0f * std::pow (r.nextFloat(), 2.0f);
        const bool bright = r.nextFloat() < brightShare;
        c.fibre (r, r.nextFloat() * G, r.nextFloat() * G, r.nextFloat() * 6.2832f, len,
                 0.5f + 1.1f * r.nextFloat(), 0.28f, bright ? -0.16f : 0.22f + 0.12f * r.nextFloat());
    }
}

static std::vector<float> genHadern()
{
    juce::Random r (101);
    Canvas c (G, G);
    layHadern (c, r, 15000, 0.25f);
    for (int i = 0; i < 95; ++i) c.disk (r.nextFloat() * G, r.nextFloat() * G, 0.6f + 1.3f * r.nextFloat(), 0.9f + 0.6f * r.nextFloat());
    std::vector<float> lum;
    finish (lum, formation (11, 8, 1.0f, 32, 0.45f), c, 0.26f, 0.5f, 0.05f, 1);
    return lum;
}

// laid paper: the wires of the mould leave fine laid lines and wider chain lines
static std::vector<float> genGerippt()
{
    juce::Random r (202);
    Canvas c (G, G);
    layHadern (c, r, 11000, 0.3f);
    for (int i = 0; i < 40; ++i) c.disk (r.nextFloat() * G, r.nextFloat() * G, 0.6f + 1.0f * r.nextFloat(), 0.8f);
    std::vector<float> lum;
    finish (lum, formation (22, 8, 1.0f, 32, 0.3f), c, 0.32f, 0.45f, 0.04f, 2);
    for (int y = 0; y < G; ++y)
        for (int x = 0; x < G; ++x)
        {
            const float u = (float) x / G;
            // laid lines (period 8 px), slightly wavy, thin pulp where the wire was
            const float yy = (float) y + 1.4f * std::sin (6.2832f * 3.0f * u) + 0.6f * std::sin (6.2832f * 11.0f * u);
            const float laid = std::pow (0.5f + 0.5f * std::cos (6.2832f * yy / 8.0f), 3.0f);
            // chain lines every 128 px, with a halo of thicker pulp beside them
            const float cx = std::fmod ((float) x + 3.0f * std::sin (6.2832f * (float) y / G * 2.0f) + 1024.0f, 128.0f) - 64.0f;
            const float chain = std::exp (-cx * cx / 5.0f);
            const float halo = std::exp (-cx * cx / 120.0f) - chain;
            lum[(size_t) (y * G + x)] += 0.1f * laid + 0.07f * chain - 0.04f * halo;
        }
    return lum;
}

// kozo / washi: long, oriented bast fibres in a thin, cloudy sheet with thin spots
static std::vector<float> genKozo()
{
    juce::Random r (303);
    Canvas c (G, G);
    for (int i = 0; i < 2000; ++i)
        c.fibre (r, r.nextFloat() * G, r.nextFloat() * G, 0.35f + gaussR (r) * 0.3f, 80.0f + 340.0f * r.nextFloat(),
                 0.7f + 2.0f * std::pow (r.nextFloat(), 2.0f), 0.045f, 0.35f + 0.25f * r.nextFloat());
    for (int i = 0; i < 700; ++i)
        c.fibre (r, r.nextFloat() * G, r.nextFloat() * G, 0.35f + 1.5708f + gaussR (r) * 0.5f, 40.0f + 200.0f * r.nextFloat(),
                 0.6f + 1.0f * r.nextFloat(), 0.08f, 0.22f);
    auto form = formation (33, 4, 1.0f, 16, 0.6f);
    for (auto& f : form) f = f + 0.9f * std::max (0.0f, f - 0.62f) * 4.0f;   // thin spots
    std::vector<float> lum;
    finish (lum, form, c, -0.7f, 0.3f, 0.03f, 3);    // negative: high formation = thinner = brighter
    return lum;
}

// flower paper: pressed petals, grass and seeds in the pulp
static std::vector<float> genBlueten()
{
    juce::Random r (404);
    Canvas c (G, G);
    layHadern (c, r, 11000, 0.25f);
    for (int i = 0; i < 46; ++i)   // petals with veins
    {
        const float cx = r.nextFloat() * G, cy = r.nextFloat() * G, rad = 8.0f + 16.0f * r.nextFloat(), rot = r.nextFloat() * 6.28f;
        const float elong = 0.45f + 0.4f * r.nextFloat(), amt = 0.35f + 0.35f * r.nextFloat();
        const int ph = r.nextInt (1000);
        for (int yy = (int) (cy - rad - 2); yy <= (int) (cy + rad + 2); ++yy)
            for (int xx = (int) (cx - rad - 2); xx <= (int) (cx + rad + 2); ++xx)
            {
                const float dx = (float) xx - cx, dy = (float) yy - cy;
                const float ca = std::cos (rot), sa = std::sin (rot);
                const float px = dx * ca + dy * sa, py = (-dx * sa + dy * ca) / elong;
                const float d = std::hypot (px, py), ang = std::atan2 (py, px);
                const float edge = rad * (0.85f + 0.15f * vnoiseP (ang * 2.0f + 10.0f, (float) ph, 1000, 7));
                const float k = juce::jlimit (0.0f, 1.0f, (edge - d) * 0.6f);
                if (k > 0) c.add (xx, yy, amt * k * (0.75f + 0.25f * hashf (xx, yy, ph)));
            }
        for (int vn = 0; vn < 3; ++vn)
            c.fibre (r, cx, cy, rot + (r.nextFloat() - 0.5f) * 0.8f, rad * 0.9f, 0.8f, 0.12f, 0.5f);
    }
    for (int i = 0; i < 75; ++i)
        c.fibre (r, r.nextFloat() * G, r.nextFloat() * G, r.nextFloat() * 6.28f, 20.0f + 70.0f * r.nextFloat(),
                 1.4f + 1.6f * r.nextFloat(), 0.05f, 0.7f);
    for (int i = 0; i < 130; ++i)
        c.disk (r.nextFloat() * G, r.nextFloat() * G, 1.2f + 1.8f * r.nextFloat(), 1.3f);
    std::vector<float> lum;
    finish (lum, formation (44, 8, 1.0f, 32, 0.4f), c, 0.28f, 0.5f, 0.05f, 4);
    return lum;
}

// blotting board: thick, flocky, lots of short fibres both ways
static std::vector<float> genLoeschkarton()
{
    juce::Random r (505);
    Canvas c (G, G);
    for (int i = 0; i < 42000; ++i)
        c.fibre (r, r.nextFloat() * G, r.nextFloat() * G, r.nextFloat() * 6.2832f, 3.0f + 13.0f * r.nextFloat(),
                 0.6f + 0.7f * r.nextFloat(), 0.4f, r.nextBool() ? 0.3f : -0.24f);
    std::vector<float> lum;
    finish (lum, formation (55, 16, 0.6f, 64, 0.6f), c, 0.7f, 0.45f, 0.1f, 5);
    return lum;
}

// trockenmoos: handmade paper with tufts of dried moss pressed in
static std::vector<float> genTrockenmoos()
{
    juce::Random r (606);
    Canvas c (G, G);
    layHadern (c, r, 12000, 0.3f);
    for (int i = 0; i < 60; ++i)
    {
        // a fluffy tuft: many short, curly fragments packed around a centre, a few stems
        const float cx = r.nextFloat() * G, cy = r.nextFloat() * G;
        const float rad = 5.0f + 11.0f * r.nextFloat(), elong = 0.5f + 0.5f * r.nextFloat(), rot = r.nextFloat() * 6.28f;
        const int bits = 70 + r.nextInt (110);
        for (int b = 0; b < bits; ++b)
        {
            const float gx = gaussR (r) * rad * 0.55f, gy = gaussR (r) * rad * 0.55f * elong;
            const float x = cx + gx * std::cos (rot) - gy * std::sin (rot), y = cy + gx * std::sin (rot) + gy * std::cos (rot);
            c.fibre (r, x, y, r.nextFloat() * 6.28f, 2.0f + 6.0f * r.nextFloat(), 0.7f + 0.6f * r.nextFloat(), 1.1f, 0.32f);
        }
        for (int st = 0; st < 2 + r.nextInt (3); ++st)
            c.fibre (r, cx, cy, rot + (r.nextFloat() - 0.5f) * 1.2f, rad * (1.2f + r.nextFloat()), 0.9f, 0.25f, 0.4f);
    }
    for (int i = 0; i < 160; ++i)
        c.fibre (r, r.nextFloat() * G, r.nextFloat() * G, r.nextFloat() * 6.28f, 4.0f + 10.0f * r.nextFloat(), 0.8f, 0.7f, 0.65f);
    std::vector<float> lum;
    finish (lum, formation (66, 8, 1.0f, 32, 0.4f), c, 0.24f, 0.48f, 0.05f, 6);
    return lum;
}

//==============================================================================
// Analysis: the same for generated papers, scans and own pictures.

static void boxBlurWrap (std::vector<float>& m, int w, int h, int r)
{
    std::vector<float> tmp ((size_t) std::max (w, h));
    const float inv = 1.0f / (float) (2 * r + 1);
    for (int y = 0; y < h; ++y)
    {
        float* row = m.data() + (size_t) y * (size_t) w;
        float s = 0;
        for (int k = -r; k <= r; ++k) s += row[((k % w) + w) % w];
        for (int x = 0; x < w; ++x)
        {
            tmp[(size_t) x] = s * inv;
            s += row[(x + r + 1) % w] - row[((x - r) % w + w) % w];
        }
        std::copy (tmp.begin(), tmp.begin() + w, row);
    }
    for (int x = 0; x < w; ++x)
    {
        float s = 0;
        for (int k = -r; k <= r; ++k) s += m[(size_t) ((((k % h) + h) % h) * w + x)];
        for (int y = 0; y < h; ++y)
        {
            tmp[(size_t) y] = s * inv;
            s += m[(size_t) (((y + r + 1) % h) * w + x)] - m[(size_t) ((((y - r) % h + h) % h) * w + x)];
        }
        for (int y = 0; y < h; ++y) m[(size_t) (y * w + x)] = tmp[(size_t) y];
    }
}

static PaperPtr analyseLum (std::vector<float> raw, int w, int h, const juce::String& id, const juce::String& name)
{
    auto p = std::make_shared<Paper>();
    p->id = id; p->name = name; p->w = w; p->h = h;
    const size_t n = (size_t) (w * h);

    // auto-levels: 0.5 % .. 99.5 %
    {
        std::vector<float> s;
        s.reserve (n / 7 + 1);
        for (size_t i = 0; i < n; i += 7) s.push_back (raw[i]);
        std::sort (s.begin(), s.end());
        const float lo = s[(size_t) ((double) s.size() * 0.005)], hi = s[(size_t) ((double) s.size() * 0.995)];
        const float sc = 1.0f / std::max (1.0e-4f, hi - lo);
        for (auto& v : raw) v = juce::jlimit (0.0f, 1.0f, (v - lo) * sc);
    }
    p->lum = std::move (raw);
    p->blur = p->lum;
    boxBlurWrap (p->blur, w, h, 10);
    boxBlurWrap (p->blur, w, h, 6);

    // detail normalisation for both lights
    for (int b = 0; b < 2; ++b)
    {
        double acc = 0; long cnt = 0;
        for (int y = 1; y < h; y += 3)
            for (int x = 2; x < w; x += 3)
            {
                const size_t i = (size_t) (y * w + x);
                const float l = p->lum[i], m = p->blur[i];
                const float d = b ? l : 1.0f - l, dm = b ? m : 1.0f - m;
                const float s = d * d - dm * dm;
                acc += (double) s * s; ++cnt;
            }
        p->detailNorm[b] = 1.0f / (float) std::max (0.01, std::sqrt (acc / (double) std::max (1L, cnt)));
    }

    // fibre direction: structure tensor of the lightly smoothed sheet, collected per cell
    {
        std::vector<float> sm = p->lum;
        boxBlurWrap (sm, w, h, 1);
        p->ow = std::max (1, w / Paper::oriCell); p->oh = std::max (1, h / Paper::oriCell);
        std::vector<float> jxx ((size_t) (p->ow * p->oh)), jxy (jxx.size()), jyy (jxx.size());
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float gx = sm[(size_t) (y * w + (x + 1) % w)] - sm[(size_t) (y * w + (x - 1 + w) % w)];
                const float gy = sm[(size_t) (((y + 1) % h) * w + x)] - sm[(size_t) (((y - 1 + h) % h) * w + x)];
                const size_t c = (size_t) (std::min (p->oh - 1, y / Paper::oriCell) * p->ow + std::min (p->ow - 1, x / Paper::oriCell));
                jxx[c] += gx * gx; jxy[c] += gx * gy; jyy[c] += gy * gy;
            }
        p->ori2c.resize (jxx.size()); p->ori2s.resize (jxx.size());
        for (int cy = 0; cy < p->oh; ++cy)
            for (int cx = 0; cx < p->ow; ++cx)
            {
                float a = 0, b = 0, c = 0;
                for (int dy = -1; dy <= 1; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        const size_t k = (size_t) (((cy + dy + p->oh) % p->oh) * p->ow + (cx + dx + p->ow) % p->ow);
                        const float wt = (dx == 0 && dy == 0) ? 2.0f : 1.0f;
                        a += wt * jxx[k]; b += wt * jxy[k]; c += wt * jyy[k];
                    }
                const float coh = std::sqrt ((a - c) * (a - c) + 4 * b * b) / (a + c + 1.0e-9f);
                const float gAng = 0.5f * std::atan2 (2 * b, a - c);           // dominant gradient
                const float fAng = gAng + juce::MathConstants<float>::halfPi;   // fibres run across it
                const size_t k = (size_t) (cy * p->ow + cx);
                p->ori2c[k] = coh * std::cos (2 * fAng);
                p->ori2s[k] = coh * std::sin (2 * fAng);
            }
    }

    // knots and thin spots: local maxima of the detail signal, cells of 5 px
    p->bw = std::max (1, (w + Paper::bucketCell - 1) / Paper::bucketCell);
    p->bh = std::max (1, (h + Paper::bucketCell - 1) / Paper::bucketCell);
    for (int b = 0; b < 2; ++b)
    {
        const int cs = 5, cw = w / cs, ch = h / cs;
        std::vector<float> cmax ((size_t) (cw * ch), -1.0e9f);
        std::vector<int> cpos ((size_t) (cw * ch), 0);
        std::vector<float> det (n);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const size_t i = (size_t) (y * w + x);
                const float l = p->lum[i], m = p->blur[i];
                const float d = b ? l : 1.0f - l, dm = b ? m : 1.0f - m;
                det[i] = (d * d - dm * dm) * p->detailNorm[b];
                if (x / cs < cw && y / cs < ch)
                {
                    const size_t c = (size_t) ((y / cs) * cw + x / cs);
                    if (det[i] > cmax[c]) { cmax[c] = det[i]; cpos[c] = (int) i; }
                }
            }
        std::vector<Inclusion> found;
        for (int cy = 0; cy < ch; ++cy)
            for (int cx = 0; cx < cw; ++cx)
            {
                const float v = cmax[(size_t) (cy * cw + cx)];
                if (v < 0.9f) continue;
                bool isMax = true;
                for (int dy = -1; dy <= 1 && isMax; ++dy)
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        if (dx == 0 && dy == 0) continue;
                        const int nx = (cx + dx + cw) % cw, ny = (cy + dy + ch) % ch;
                        if (cmax[(size_t) (ny * cw + nx)] > v) { isMax = false; break; }
                    }
                if (! isMax) continue;
                const int pi = cpos[(size_t) (cy * cw + cx)];
                const int px = pi % w, py = pi / w;
                int cnt = 0;
                for (int dy = -5; dy <= 5; ++dy)
                    for (int dx = -5; dx <= 5; ++dx)
                        if (det[(size_t) (((py + dy + h) % h) * w + (px + dx + w) % w)] > v * 0.45f) ++cnt;
                found.push_back ({ (float) px + 0.5f, (float) py + 0.5f, v, 0.0f, std::sqrt ((float) cnt) * 0.6f });
            }
        std::sort (found.begin(), found.end(), [] (const Inclusion& a, const Inclusion& c) { return a.strength > c.strength; });
        if (found.size() > 30000) found.resize (30000);
        const float smax = found.empty() ? 1.0f : found.front().strength, smin = found.empty() ? 0.0f : found.back().strength;
        for (size_t i = 0; i < found.size(); ++i)
        {
            found[i].rank = (float) i / (float) std::max<size_t> (1, found.size());
            found[i].strength = juce::jlimit (0.05f, 1.0f, (found[i].strength - smin * 0.8f) / std::max (1.0e-3f, smax - smin * 0.8f));
        }
        p->incl[b] = std::move (found);
        p->buckets[b].assign ((size_t) (p->bw * p->bh), {});
        for (int i = 0; i < (int) p->incl[b].size(); ++i)
        {
            const auto& in = p->incl[b][(size_t) i];
            const int bx = std::min (p->bw - 1, (int) (in.x / Paper::bucketCell)), by = std::min (p->bh - 1, (int) (in.y / Paper::bucketCell));
            p->buckets[b][(size_t) (by * p->bw + bx)].push_back (i);
        }
    }

    // what the interface shows: the paper in reflected light, and against the light
    p->display = juce::Image (juce::Image::RGB, w, h, false);
    p->backlit = juce::Image (juce::Image::RGB, w, h, false);
    {
        juce::Image::BitmapData a (p->display, juce::Image::BitmapData::writeOnly);
        juce::Image::BitmapData b (p->backlit, juce::Image::BitmapData::writeOnly);
        const juce::Colour dark (0xff7a705c), light (0xfff6f1e5), night (0xff120e09), glow (0xffffdcaa);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float l = p->lum[(size_t) (y * w + x)];
                const float t = std::pow (l, 0.55f);
                a.setPixelColour (x, y, juce::Colour::fromFloatRGBA (lerpf (dark.getFloatRed(), light.getFloatRed(), t),
                                                                     lerpf (dark.getFloatGreen(), light.getFloatGreen(), t),
                                                                     lerpf (dark.getFloatBlue(), light.getFloatBlue(), t), 1.0f));
                const float k = std::pow (l, 1.5f);
                b.setPixelColour (x, y, juce::Colour::fromFloatRGBA (lerpf (night.getFloatRed(), glow.getFloatRed(), k),
                                                                     lerpf (night.getFloatGreen(), glow.getFloatGreen(), k),
                                                                     lerpf (night.getFloatBlue(), glow.getFloatBlue(), k), 1.0f));
            }
    }
    return p;
}

void Paper::fibreAt (float x, float y, float& angle, float& coherence) const noexcept
{
    float gx = wrap (x, (float) w) / (float) oriCell - 0.5f, gy = wrap (y, (float) h) / (float) oriCell - 0.5f;
    gx = wrap (gx, (float) ow); gy = wrap (gy, (float) oh);
    const int x0 = std::min (ow - 1, (int) gx), y0 = std::min (oh - 1, (int) gy);
    const int x1 = (x0 + 1) % ow, y1 = (y0 + 1) % oh;
    const float fx = gx - (float) x0, fy = gy - (float) y0;
    auto bl = [&] (const std::vector<float>& m)
    {
        const float a = m[(size_t) (y0 * ow + x0)] + (m[(size_t) (y0 * ow + x1)] - m[(size_t) (y0 * ow + x0)]) * fx;
        const float b = m[(size_t) (y1 * ow + x0)] + (m[(size_t) (y1 * ow + x1)] - m[(size_t) (y1 * ow + x0)]) * fx;
        return a + (b - a) * fy;
    };
    const float c = bl (ori2c), s = bl (ori2s);
    coherence = std::min (1.0f, std::hypot (c, s));
    angle = 0.5f * std::atan2 (s, c);
}

int Paper::query (bool back, float x, float y, float r, const Inclusion** out, int maxOut) const noexcept
{
    const auto& list = incl[back ? 1 : 0];
    const auto& bk = buckets[back ? 1 : 0];
    if (list.empty() || bk.empty()) return 0;
    x = wrap (x, (float) w); y = wrap (y, (float) h);
    const int cr = (int) std::ceil (r / (float) bucketCell);
    const int bx = (int) (x / bucketCell), by = (int) (y / bucketCell);
    const int spanX = std::min (bw, 2 * cr + 1), spanY = std::min (bh, 2 * cr + 1);
    int count = 0;
    const float r2 = r * r;
    for (int j = 0; j < spanY; ++j)
        for (int i = 0; i < spanX; ++i)
        {
            const int cx = ((bx - cr + i) % bw + bw) % bw, cy = ((by - cr + j) % bh + bh) % bh;
            for (int idx : bk[(size_t) (cy * bw + cx)])
            {
                const auto& in = list[(size_t) idx];
                float dx = std::abs (in.x - x), dy = std::abs (in.y - y);
                dx = std::min (dx, (float) w - dx); dy = std::min (dy, (float) h - dy);
                if (dx * dx + dy * dy <= r2)
                {
                    out[count++] = &in;
                    if (count >= maxOut) return count;
                }
            }
        }
    return count;
}

//==============================================================================
PaperPtr analysePicture (const juce::Image& src, const juce::String& id, const juce::String& name, int maxSide)
{
    if (! src.isValid()) return nullptr;
    const float sc = std::min (1.0f, (float) maxSide / (float) std::max (src.getWidth(), src.getHeight()));
    const int w = std::max (32, juce::roundToInt ((float) src.getWidth() * sc));
    const int h = std::max (32, juce::roundToInt ((float) src.getHeight() * sc));
    juce::Image img (juce::Image::RGB, w, h, true);
    {
        juce::Graphics g (img);
        g.fillAll (juce::Colours::white);
        g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        g.drawImage (src, juce::Rectangle<float> (0, 0, (float) w, (float) h), juce::RectanglePlacement::stretchToFit);
    }
    std::vector<float> raw ((size_t) (w * h));
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto c = bd.getPixelColour (x, y);
            raw[(size_t) (y * w + x)] = 0.3f * c.getFloatRed() + 0.59f * c.getFloatGreen() + 0.11f * c.getFloatBlue();
        }
    return analyseLum (std::move (raw), w, h, id, name);
}

//==============================================================================
struct GenPaper { const char* key; const char* name; std::vector<float> (*make)(); };
static const GenPaper genPapers[] = {
    { "Hadern",       "Hadernbütten",        genHadern },
    { "Gerippt",      "Geripptes Bütten",    genGerippt },
    { "Kozo",         "Kozo (Japanpapier)",  genKozo },
    { "Blueten",      "Blütenpapier",        genBlueten },
    { "Trockenmoos",  "Trockenmoos-Bütten",  genTrockenmoos },
    { "Loeschkarton", "Löschkarton",         genLoeschkarton },
};

static juce::String prettyFileName (const juce::String& file)
{
    auto n = file.upToLastOccurrenceOf (".", false, false);
    if (n.startsWithIgnoreCase ("Papier_")) n = n.substring (7);
    if (n.length() > 3 && juce::CharacterFunctions::isDigit (n[0]) && juce::CharacterFunctions::isDigit (n[1]) && n[2] == '_')
        n = n.substring (3);
    n = n.replaceCharacter ('_', ' ');
    static const std::pair<const char*, const char*> umlauts[] = {
        { "Glueck", "Glück" }, { "Molekuel", "Molekül" }, { "Buetten", "Bütten" }, { "Bluete", "Blüte" },
        { "Loesch", "Lösch" }, { "Kraeuter", "Kräuter" }, { "Moosgruen", "Moosgrün" } };
    for (auto& [a, b] : umlauts) n = n.replace (a, juce::String::fromUTF8 (b));
    return n;
}

static bool isImageResource (const juce::String& f)
{
    return f.endsWithIgnoreCase (".jpg") || f.endsWithIgnoreCase (".jpeg") || f.endsWithIgnoreCase (".png");
}

static juce::Image resourceImage (const juce::String& file)
{
    for (int i = 0; i < FaserAssets::namedResourceListSize; ++i)
        if (file == FaserAssets::originalFilenames[i])
        {
            int size = 0;
            if (auto* data = FaserAssets::getNamedResource (FaserAssets::namedResourceList[i], size))
                return juce::ImageFileFormat::loadFrom (data, (size_t) size);
        }
    return {};
}

juce::Image drawingImage (const juce::String& file) { return resourceImage (file); }

const std::vector<PaperInfo>& paperLibrary()
{
    static const std::vector<PaperInfo> lib = []
    {
        std::vector<PaperInfo> v;
        for (auto& g : genPapers) v.push_back ({ juce::String ("gen:") + g.key, juce::String::fromUTF8 (g.name), juce::String::fromUTF8 ("Handgeschöpft (im Code)") });
        juce::StringArray scans, drawings;
        for (int i = 0; i < FaserAssets::namedResourceListSize; ++i)
        {
            const juce::String f = FaserAssets::originalFilenames[i];
            if (! isImageResource (f)) continue;
            (f.startsWithIgnoreCase ("Papier_") ? scans : drawings).add (f);
        }
        scans.sort (true); drawings.sort (true);
        for (auto& f : scans) v.push_back ({ "scan:" + f, prettyFileName (f), "Scans" });
        for (auto& f : drawings) v.push_back ({ "draw:" + f, prettyFileName (f), "Tuschezeichnungen von Christoph Campregher" });
        return v;
    }();
    return lib;
}

juce::String defaultPaperId() { return "gen:Hadern"; }

juce::String paperDisplayName (const juce::String& id)
{
    for (auto& p : paperLibrary())
        if (p.id == id) return p.name;
    return id.fromFirstOccurrenceOf (":", false, false);
}

PaperPtr loadPaper (const juce::String& id)
{
    // papers in use stay shared between instances; besides that, the last few are kept
    // so stepping through presets does not regenerate them every time (about 15 MB each)
    static std::mutex m;
    static std::map<juce::String, std::weak_ptr<const Paper>> cache;
    static std::deque<PaperPtr> recent;
    auto remember = [] (const PaperPtr& p)
    {
        recent.erase (std::remove (recent.begin(), recent.end(), p), recent.end());
        recent.push_front (p);
        while (recent.size() > 3) recent.pop_back();
    };
    {
        std::lock_guard<std::mutex> lock (m);
        if (auto it = cache.find (id); it != cache.end())
            if (auto p = it->second.lock()) { remember (p); return p; }
    }
    PaperPtr p;
    if (id.startsWith ("gen:"))
    {
        const auto key = id.substring (4);
        for (auto& g : genPapers)
            if (key == g.key)
                p = analyseLum (g.make(), G, G, id, juce::String::fromUTF8 (g.name));
    }
    else if (id.startsWith ("scan:") || id.startsWith ("draw:"))
    {
        const auto file = id.fromFirstOccurrenceOf (":", false, false);
        p = analysePicture (resourceImage (file), id, prettyFileName (file));
    }
    if (p)
    {
        std::lock_guard<std::mutex> lock (m);
        cache[id] = p;
        remember (p);
    }
    return p;
}

//==============================================================================
juce::Image makeBackgroundPaper (int w, int h, int seed)
{
    juce::Image img (juce::Image::RGB, w, h, false);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        const juce::Colour base (0xffece5d5);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x)
            {
                const float u = (float) x / (float) w, v = (float) y / (float) h;
                const float mott = (fbmP (u * 4, v * 3, 4, seed, 4) - 0.5f) * 0.07f;
                const float cloud = (fbmP (u * 16, v * 11, 16, seed + 9, 3) - 0.5f) * 0.035f;
                const float grain = (hashf (x, y, seed + 3) - 0.5f) * 0.035f;
                const float k = 1.0f + mott + cloud + grain;
                bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (base.getFloatRed() * k, base.getFloatGreen() * k,
                                                                       base.getFloatBlue() * (k - 0.004f), 1.0f));
            }
    }
    juce::Graphics g (img);
    juce::Random r (seed + 1);
    const int nf = (w * h) / 1400;
    for (int i = 0; i < nf; ++i)
    {
        juce::Path p;
        float x = r.nextFloat() * (float) w, y = r.nextFloat() * (float) h, a = r.nextFloat() * 6.283f;
        p.startNewSubPath (x, y);
        const int seg = 2 + r.nextInt (4);
        for (int k = 0; k < seg; ++k)
        {
            a += (r.nextFloat() - 0.5f) * 1.4f;
            const float l = 3 + r.nextFloat() * 9;
            x += std::cos (a) * l; y += std::sin (a) * l;
            p.lineTo (x, y);
        }
        const bool dk = r.nextFloat() < 0.6f;
        g.setColour ((dk ? juce::Colour (0xff8f8676) : juce::Colours::white).withAlpha (dk ? 0.10f + 0.1f * r.nextFloat() : 0.25f));
        g.strokePath (p, juce::PathStrokeType (0.5f + r.nextFloat() * 0.6f));
    }
    return img;
}
}
