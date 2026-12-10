// FASER — the sheet that is read, with the reading path; the loupe; the reading line
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <deque>
#include "../PluginProcessor.h"
#include "Look.h"

namespace fa::ui
{
// the paper image placed (aspect kept) inside a rectangle
inline juce::Rectangle<float> fitPaper (const Paper& p, juce::Rectangle<float> area)
{
    const float sc = juce::jmin (area.getWidth() / (float) p.w, area.getHeight() / (float) p.h);
    return juce::Rectangle<float> ((float) p.w * sc, (float) p.h * sc).withCentre (area.getCentre());
}

class PaperView : public juce::Component, public juce::FileDragAndDropTarget
{
public:
    explicit PaperView (Processor& p) : proc (p) { setMouseCursor (juce::MouseCursor::CrosshairCursor); }

    std::function<void (const juce::File&)> onFileDropped;

    void tick()
    {
        auto paper = proc.getPaper();
        if (paper != shownPaper) { shownPaper = paper; trail.clear(); sparks.clear(); }
        if (! shownPaper) return;
        const juce::Point<float> h { proc.engine.headX.load(), proc.engine.headY.load() };
        // the trail keeps a few minutes of the way (a point every pixel of the scan)
        if (trail.empty() || trail.back().getDistanceFrom (h) > 1.0f)
        {
            trail.push_back (h);
            while (trail.size() > 3000) trail.pop_front();
        }
        current = h;
        CrackleEvent ev[128];
        const int n = proc.engine.popCrackles (ev, 128);
        for (int i = 0; i < n; ++i)
            if (sparks.size() < 160) sparks.push_back ({ ev[i].x, ev[i].y, ev[i].amp, 0 });
        for (auto& s : sparks) s.age += 1;
        sparks.erase (std::remove_if (sparks.begin(), sparks.end(), [] (const Spark& s) { return s.age > 16; }), sparks.end());
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        if (! shownPaper) return;
        const auto& p = *shownPaper;
        const bool back = proc.apvts.getRawParameterValue (pid::backlight)->load() > 0.5f;
        const auto r = fitPaper (p, getLocalBounds().toFloat());
        const float sc = r.getWidth() / (float) p.w;

        // the scaled paper is cached: redrawn only when the paper, the light or the size changes
        const auto ri = r.toNearestInt();
        if (! cache.isValid() || cachePaper != shownPaper.get() || cacheBack != back || cache.getBounds() != ri.withZeroOrigin())
        {
            cache = juce::Image (juce::Image::RGB, juce::jmax (1, ri.getWidth()), juce::jmax (1, ri.getHeight()), false);
            juce::Graphics cg (cache);
            cg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
            cg.drawImage (back ? p.backlit : p.display, cache.getBounds().toFloat());
            cachePaper = shownPaper.get(); cacheBack = back;
        }
        // the sheet lies on the big sheet, slightly lifted
        for (int i = 0; i < 8; ++i)
        {
            g.setColour (juce::Colours::black.withAlpha (0.035f));
            g.fillRoundedRectangle (r.expanded (5.0f - (float) i * 0.5f).translated (1.5f, 2.5f), 4.0f);
        }
        g.setOpacity (1.0f);
        g.drawImageAt (cache, ri.getX(), ri.getY());
        if (back)
        {
            // the light table: warm light from behind, darker towards the edges
            juce::ColourGradient vg (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(),
                                     juce::Colour (0xff0b0805).withAlpha (0.55f), r.getX(), r.getY(), true);
            g.setGradientFill (vg); g.fillRect (r);
        }

        auto toView = [&] (juce::Point<float> q) { return juce::Point<float> (r.getX() + q.x * sc, r.getY() + q.y * sc); };
        g.saveState();
        g.reduceClipRegion (r.toNearestInt());

        // the path so far: moss-green ink, fading out behind the head
        const juce::Colour pathCol = back ? col::lichen : col::green;
        const int n = (int) trail.size();
        for (int i = 1; i < n; ++i)
        {
            const auto a = trail[(size_t) i - 1], b = trail[(size_t) i];
            if (a.getDistanceFrom (b) > 40.0f) continue;   // wrapped around the sheet, or jumped
            const float t = (float) i / (float) n;
            g.setColour (pathCol.withAlpha (0.12f + 0.62f * t * t));
            g.drawLine ({ toView (a), toView (b) }, 1.2f + 2.4f * t);
        }
        if (n > 0 && trail.back().getDistanceFrom (current) < 40.0f)
        {
            g.setColour (pathCol.withAlpha (0.74f));
            g.drawLine ({ toView (trail.back()), toView (current) }, 3.6f);
        }

        // crackles light up where the knots are
        for (auto& s : sparks)
        {
            const float t = s.age / 16.0f;
            const auto c = toView ({ s.x, s.y });
            const float rad = 2.0f + 9.0f * t;
            g.setColour (col::lichen.withAlpha ((1.0f - t) * juce::jlimit (0.25f, 0.95f, s.amp)));
            g.drawEllipse (juce::Rectangle<float> (rad * 2, rad * 2).withCentre (c), 1.3f);
            if (t < 0.3f) g.fillEllipse (juce::Rectangle<float> (3.0f, 3.0f).withCentre (c));
        }

        // the head: the reading line across the path, as wide as the strip
        if (! trail.empty())
        {
            const auto h = toView (current);
            const float ang = proc.engine.headAngle.load();
            const float width = proc.apvts.getRawParameterValue (pid::width)->load() * sc;
            const juce::Point<float> t { std::cos (ang), std::sin (ang) }, nrm { -t.y, t.x };
            for (int k = 3; k >= 0; --k)
            {
                g.setColour (col::lichen.withAlpha (0.12f + (k == 0 ? 0.75f : 0.0f)));
                g.drawLine ({ h - nrm * (width * 0.5f), h + nrm * (width * 0.5f) }, k == 0 ? 2.2f : 2.2f + (float) k * 3.0f);
            }
            g.setColour (back ? juce::Colours::white.withAlpha (0.8f) : col::ink);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f).withCentre (h));
            juce::Path arrow;
            arrow.addTriangle (h + t * 14.0f, h + t * 7.0f + nrm * 3.5f, h + t * 7.0f - nrm * 3.5f);
            g.fillPath (arrow);
        }
        g.restoreState();

        // a thin deckle-like border
        g.setColour (col::inkSoft.withAlpha (0.35f));
        g.drawRect (r, 1.0f);
    }

    juce::Point<float> toPaper (juce::Point<float> v) const
    {
        if (! shownPaper) return {};
        const auto r = fitPaper (*shownPaper, getLocalBounds().toFloat());
        const float sc = (float) shownPaper->w / r.getWidth();
        return { juce::jlimit (0.0f, (float) shownPaper->w - 0.01f, (v.x - r.getX()) * sc),
                 juce::jlimit (0.0f, (float) shownPaper->h - 0.01f, (v.y - r.getY()) * sc) };
    }

    void mouseDown (const juce::MouseEvent& e) override { const auto q = toPaper (e.position); proc.engine.dragTo (q.x, q.y, true); }
    void mouseDrag (const juce::MouseEvent& e) override { const auto q = toPaper (e.position); proc.engine.dragTo (q.x, q.y, true); }
    void mouseUp (const juce::MouseEvent& e) override { const auto q = toPaper (e.position); proc.engine.dragTo (q.x, q.y, false); }

    bool isInterestedInFileDrag (const juce::StringArray& files) override
    {
        for (auto& f : files)
            if (f.endsWithIgnoreCase (".png") || f.endsWithIgnoreCase (".jpg") || f.endsWithIgnoreCase (".jpeg")) return true;
        return false;
    }
    void filesDropped (const juce::StringArray& files, int, int) override
    {
        if (onFileDropped && ! files.isEmpty()) onFileDropped (juce::File (files[0]));
    }

private:
    struct Spark { float x, y, amp, age; };
    Processor& proc;
    PaperPtr shownPaper;
    juce::Image cache;
    const Paper* cachePaper = nullptr;
    bool cacheBack = false;
    std::deque<juce::Point<float>> trail;
    juce::Point<float> current;
    std::vector<Spark> sparks;
};

//==============================================================================
// the loupe: the paper right under the head, close up
class Loupe : public juce::Component
{
public:
    explicit Loupe (Processor& p) : proc (p) {}
    void setBackdrop (juce::Image img) { backdrop = std::move (img); }
    void tick() { repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (3.0f);
        if (backdrop.isValid())
        {
            g.setOpacity (0.16f);
            g.drawImage (backdrop, getLocalBounds().toFloat().expanded (8.0f), juce::RectanglePlacement::centred);
            g.setOpacity (1.0f);
        }
        auto paper = proc.getPaper();
        if (! paper) return;
        const bool back = proc.apvts.getRawParameterValue (pid::backlight)->load() > 0.5f;
        const float width = proc.apvts.getRawParameterValue (pid::width)->load();
        const float span = juce::jmax (24.0f, width * 1.6f);       // paper pixels across the loupe
        const float hx = proc.engine.headX.load(), hy = proc.engine.headY.load();
        const auto& img = back ? paper->backlit : paper->display;

        juce::Path circle; circle.addEllipse (b);
        g.saveState();
        g.reduceClipRegion (circle);
        const float sc = b.getWidth() / span;
        // the paper wraps around, so draw it up to 3x3 times around the head
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
            {
                const auto t = juce::AffineTransform::translation (-hx + (float) (dx * paper->w), -hy + (float) (dy * paper->h))
                                   .scaled (sc).translated (b.getCentreX(), b.getCentreY());
                const auto vis = juce::Rectangle<float> (0, 0, (float) paper->w, (float) paper->h).transformedBy (t);
                if (vis.intersects (b)) g.drawImageTransformed (img, t);
            }
        const float ang = proc.engine.headAngle.load();
        const juce::Point<float> tv { std::cos (ang), std::sin (ang) }, nrm { -tv.y, tv.x };
        const auto c = b.getCentre();
        g.setColour (col::lichen.withAlpha (0.85f));
        g.drawLine ({ c - nrm * (width * 0.5f * sc), c + nrm * (width * 0.5f * sc) }, 2.0f);
        g.restoreState();
        brushArc (g, b.getCentre(), b.getWidth() * 0.5f, 0.0f, juce::MathConstants<float>::twoPi, 3.2f, col::ink, 41);
    }
private:
    Processor& proc;
    juce::Image backdrop;
};

//==============================================================================
// the reading line as it becomes a wave
class WaveView : public juce::Component
{
public:
    explicit WaveView (Processor& p) : proc (p) {}
    void tick() { proc.engine.copyWaveform (wave); repaint(); }
    void paint (juce::Graphics& g) override
    {
        const auto b = getLocalBounds().toFloat().reduced (2.0f, 6.0f);
        g.setColour (col::inkFaint.withAlpha (0.5f));
        g.drawHorizontalLine ((int) b.getCentreY(), b.getX(), b.getRight());
        juce::Path p;
        const int n = (int) wave.size();
        for (int i = 0; i < n; ++i)
        {
            const float x = b.getX() + b.getWidth() * (float) i / (float) (n - 1);
            const float y = b.getCentreY() - wave[(size_t) i] * b.getHeight() * 0.48f;
            if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
        }
        g.setColour (col::green.withAlpha (0.35f));
        g.strokePath (p, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::ink);
        g.strokePath (p, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (col::inkSoft);
        g.setFont (font (10.5f, false, 0.08f));
        g.drawText ("LESEZEILE", getLocalBounds().removeFromTop (14).withTrimmedLeft (2), juce::Justification::centredLeft);
    }
private:
    Processor& proc;
    std::array<float, 256> wave {};
};
}
