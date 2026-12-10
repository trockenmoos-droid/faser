#include "PluginEditor.h"

namespace fa
{
using namespace ui;

static constexpr int W = 1150, H = 800;
static const juce::Rectangle<int> paperArea { 30, 84, 600, 600 };
static constexpr int panelX = 670;

// one of Christoph's ink drawings as a transparent ink layer (only the ink, not his paper)
static juce::Image inkTrace (const juce::String& file, int w, int h)
{
    auto src = drawingImage (file);
    if (! src.isValid()) return {};
    auto img = src.rescaled (w, h, juce::Graphics::highResamplingQuality);
    juce::Image out (juce::Image::ARGB, w, h, true);
    juce::Image::BitmapData in (img, juce::Image::BitmapData::readOnly);
    juce::Image::BitmapData bd (out, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
        {
            const auto c = in.getPixelColour (x, y);
            // ink is dark and not blue/green (his pencil notes and markers stay out)
            const float l = 0.3f * c.getFloatRed() + 0.59f * c.getFloatGreen() + 0.11f * c.getFloatBlue();
            const float chroma = juce::jmax (c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue())
                               - juce::jmin (c.getFloatRed(), c.getFloatGreen(), c.getFloatBlue());
            const float a = juce::jlimit (0.0f, 1.0f, (0.62f - l) * 2.6f) * (chroma > 0.18f ? 0.2f : 1.0f);
            bd.setPixelColour (x, y, col::ink.withAlpha (a));
        }
    return out;
}

static juce::Image makeBackdrop()
{
    juce::Image img (juce::Image::RGB, W, H, true);
    juce::Graphics g (img);
    // moss around the sheet
    g.setGradientFill (juce::ColourGradient (col::moss, 0, 0, col::mossDeep, (float) W, (float) H, false));
    g.fillAll();
    juce::Random r (7);
    for (int i = 0; i < 900; ++i)
    {
        g.setColour ((r.nextBool() ? col::lichen : juce::Colour (0xff3d5233)).withAlpha (0.05f + 0.08f * r.nextFloat()));
        const float s = 1.0f + r.nextFloat() * 2.5f;
        g.fillEllipse (r.nextFloat() * W, r.nextFloat() * H, s, s);
    }
    // the deckle-edged sheet of handmade paper
    const auto sheet = juce::Rectangle<float> (9, 9, W - 18, H - 18);
    juce::Path deckle;
    auto edge = [&] (juce::Point<float> a, juce::Point<float> b, int seed)
    {
        const float len = a.getDistanceFrom (b);
        const auto n = (b - a) / len; const juce::Point<float> nrm { -n.y, n.x };
        for (float t = 0; t < len; t += 3.0f)
        {
            const float j = (jitter ((int) t, seed) - 0.5f) * 3.4f + (jitter ((int) (t / 17), seed + 9) - 0.5f) * 3.0f;
            deckle.lineTo (a + n * t + nrm * j);
        }
    };
    deckle.startNewSubPath (sheet.getTopLeft());
    edge (sheet.getTopLeft(), sheet.getTopRight(), 21);
    edge (sheet.getTopRight(), sheet.getBottomRight(), 22);
    edge (sheet.getBottomRight(), sheet.getBottomLeft(), 23);
    edge (sheet.getBottomLeft(), sheet.getTopLeft(), 24);
    deckle.closeSubPath();
    for (int i = 8; i > 0; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.fillPath (deckle, juce::AffineTransform::translation (1.0f, (float) i * 0.6f));
    }
    auto paper = makeBackgroundPaper (W, H, 17);
    g.saveState();
    g.reduceClipRegion (deckle);
    g.setOpacity (1.0f);
    g.drawImageAt (paper, 0, 0);

    // faint traces of Christoph's drawings, like a sheet that was used before
    if (auto t = inkTrace ("04_Strudel.jpg", 330, 467); t.isValid())
    {
        g.setOpacity (0.075f);
        g.drawImageAt (t, W - 350, H - 455);
    }
    if (auto t = inkTrace ("06_Zufallsmuster.jpg", 260, 367); t.isValid())
    {
        g.setOpacity (0.07f);
        g.drawImageAt (t, panelX + 150, -150);
    }
    if (auto t = inkTrace ("03_Synapse.jpg", 150, 228); t.isValid())
    {
        g.setOpacity (0.08f);
        g.drawImage (t, juce::Rectangle<float> ((float) panelX - 44, (float) H - 250, 150, 228), juce::RectanglePlacement::centred);
    }
    g.setOpacity (1.0f);

    for (int i = 0; i < 6; ++i)
    {
        g.setColour (col::paperDk.withAlpha (0.06f));
        g.strokePath (deckle, juce::PathStrokeType (14.0f - (float) i * 2.0f));
    }
    g.restoreState();
    return img;
}

// the title, slightly bled into the paper
static void drawTitle (juce::Graphics& g, const juce::String& text, float x, float y, float size)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font (size, true, 0.22f), text, x, y);
    juce::Path p;
    ga.createPath (p);
    for (int i = 0; i < 4; ++i)
    {
        g.setColour (col::ink.withAlpha (0.035f + 0.02f * (float) i));
        g.strokePath (p, juce::PathStrokeType (7.0f - (float) i * 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded),
                      juce::AffineTransform::translation (0.4f * (float) i, 0.8f));
    }
    g.setColour (col::ink);
    g.fillPath (p);
}

//==============================================================================
Editor::Editor (Processor& p) : AudioProcessorEditor (p), proc (p), paperView (p), loupe (p), waveView (p)
{
    setLookAndFeel (&look);
    backdrop = makeBackdrop();
    addAndMakeVisible (paperView);
    addAndMakeVisible (loupe);
    addAndMakeVisible (waveView);
    loupe.setBackdrop (inkTrace ("02_Fingerabdruck.jpg", 120, 191));
    paperView.onFileDropped = [this] (const juce::File& f)
    {
        if (! proc.loadImageFile (f))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "FASER",
                                                    "Das Bild konnte nicht gelesen werden (PNG oder JPG).");
    };

    auto& s = proc.apvts;
    auto knob = [&] (const char* id, const juce::String& n, bool big = false)
    {
        auto* k = new Knob (s, id, n, big); owned.add (k); knobs[id] = k; addAndMakeVisible (k); return k;
    };
    auto choice = [&] (const char* id, const juce::String& n)
    {
        auto* c = new Choice (s, id, n); owned.add (c); choices[id] = c; addAndMakeVisible (c); return c;
    };
    auto toggle = [&] (const char* id, const juce::String& n)
    {
        auto* t = new Toggle (s, id, n); owned.add (t); toggles[id] = t; addAndMakeVisible (t); return t;
    };

    toggle (pid::backlight, "GEGENLICHT")->setTooltip (U ("Das Papier gegen das Licht gehalten: dünne Stellen klingen statt dichter Fasern"));

    choice (pid::shape, "KURVENFORM");
    toggle (pid::hold, "HALT")->setTooltip (U ("Der Lesekopf bleibt stehen (Rauschen und Knistern lesen weiter rund um die Stelle)"));
    knob (pid::dir, "Richtung")->slider.setTooltip (U ("Wohin der Lesekopf fährt. Bei der Spirale: wohin die Spirale langsam wandert."));
    knob (pid::speed, "Tempo")->slider.setTooltip (U ("Wie schnell der Lesekopf durchs Papier fährt (Pixel des Scans pro Sekunde)"));
    knob (pid::width, "Breite")->slider.setTooltip (U ("Breite des Lesestreifens: wie viel Papier quer zum Weg in eine Schwingung geht. Schmal = weich, breit = viele Fasern, hell."));
    knob (pid::follow, "Faser folgen")->slider.setTooltip (U ("Der Weg biegt sich in die Richtung der Fasern im Bild"));
    knob (pid::spread, "Weite")->slider.setTooltip (U ("Stereo: links und rechts werden zwei benachbarte Zeilen gelesen; Knistern links/rechts vom Weg"));

    knob (pid::wave, "Wellen")->slider.setTooltip (U ("Pegel der Wellenform: die Bildzeile quer zum Weg als eine Schwingung"));
    knob (pid::tone, "Ton")->slider.setTooltip (U ("Wie deutlich die Tonhöhe hervortritt: links das rohe Papier, rechts mehr Grundton, weicher"));
    knob (pid::noise, "Rauschen")->slider.setTooltip (U ("Pegel des Faserrauschens: ein kleiner Kritzel-Leser reibt rund um den Lesekopf über das Papier"));
    knob (pid::colour, "Farbe")->slider.setTooltip (U ("Wie schnell der Rauschleser reibt: langsam = dunkles Rumpeln, schnell = helles Rauschen"));
    knob (pid::crackle, "Knistern")->slider.setTooltip (U ("Pegel des Knisterns: dichte Fasern und Einschlüsse unter dem Streifen lösen kleine Körner aus"));
    knob (pid::density, "Dichte")->slider.setTooltip (U ("Wie viele Fasern knistern: links nur die stärksten Einschlüsse, rechts alle"));

    knob (pid::att, "Attack");
    knob (pid::dec, "Decay");
    knob (pid::sus, "Sustain");
    knob (pid::rel, "Release");
    knob (pid::vel, "Anschlag")->slider.setTooltip (U ("Wie sehr der Anschlag Druck bedeutet: lauter, heller, mehr Knistern. Aftertouch und Modulationsrad geben zusätzlich Druck."));
    knob (pid::glide, "Gleiten");

    knob (pid::cutoff, "Filter");
    knob (pid::reso, "Resonanz");
    knob (pid::grain, U ("Körnung"))->slider.setTooltip (U ("Leichte Sättigung, deren Stärke dem Papier unter dem Lesekopf folgt"));
    knob (pid::room, "Raum");
    knob (pid::mix, "Hall");
    knob (pid::gain, "Pegel");

    for (auto* b : { &prevBtn, &nextBtn, &presetBtn, &paperBtn, &loadBtn, &lockBtn }) addAndMakeVisible (b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    presetBtn.onClick = [this] { showPresetMenu(); };
    paperBtn.onClick = [this] { showPaperMenu(); };
    loadBtn.onClick = [this] { openImageChooser(); };
    lockBtn.setClickingTogglesState (true);
    lockBtn.setToggleState (proc.paperLocked, juce::dontSendNotification);
    lockBtn.onClick = [this] { proc.paperLocked = lockBtn.getToggleState(); };
    lockBtn.setTooltip (U ("Papier fixieren: Presets wechseln nur den Klang, nicht das Papier"));
    loadBtn.setTooltip (U ("Eigenen Scan laden (PNG/JPG) - er wird im Projekt mitgespeichert. Oder einfach aufs Papier ziehen."));

    setSize (W, H);
    startTimerHz (30);
}

Editor::~Editor() { stopTimer(); setLookAndFeel (nullptr); }

void Editor::paint (juce::Graphics& g)
{
    g.setOpacity (1.0f);
    g.drawImageAt (backdrop, 0, 0);

    drawTitle (g, "FASER", 32, 56, 34.0f);
    brushStroke (g, 34, 166, 66, 3.0f, col::green, 11);
    g.setColour (col::inkSoft);
    g.setFont (font (12.5f, false, 0.05f));
    g.drawText (U ("Textur-Synth · das Papier hören"), 200, 26, 300, 18, juce::Justification::centredLeft);
    g.setColour (col::inkFaint);
    g.drawText (U ("by trockenmoos  ·  v") + juce::String (JucePlugin_VersionString), 200, 44, 260, 18, juce::Justification::centredLeft);

    for (auto& gr : groups)
    {
        g.setColour (col::ink);
        g.setFont (font (11.5f, true, 0.18f));
        g.drawText (gr.title, gr.area.getX(), gr.area.getY(), gr.area.getWidth(), 16, juce::Justification::centredLeft);
        const float tw = juce::GlyphArrangement::getStringWidth (font (11.5f, true, 0.18f), gr.title);
        brushStroke (g, (float) gr.area.getX() + tw + 10, (float) gr.area.getRight() - 4, (float) gr.area.getY() + 9, 1.3f,
                     col::inkFaint, gr.title.hashCode() & 0xff);
    }

    // small ink brackets that pair each source with its character
    for (int i = 0; i < 3; ++i)
    {
        const float x0 = (float) panelX + (float) i * 150.0f + 18.0f;
        brushStroke (g, x0, x0 + 114.0f, 470.0f, 1.1f, col::green.withAlpha (0.55f), 70 + i);
    }

    g.setColour (col::inkSoft);
    g.setFont (font (11.5f, false, 0.02f));
    g.drawText (U ("Klick ins Papier: Lesekopf setzen  ·  Ziehen: selbst lesen"),
                panelX + 140, 145, W - 30 - panelX - 140, 16, juce::Justification::centredLeft);
    g.setColour (col::inkFaint);
    g.drawText (U ("Anschlag, Aftertouch und Modulationsrad = Druck"), panelX, H - 44, 330, 16, juce::Justification::centredLeft);

    // seal: a small moss-green stamp, as on a print
    const auto seal = juce::Rectangle<float> ((float) W - 82, (float) H - 70, 48, 48);
    g.setColour (col::green.withAlpha (0.85f));
    g.drawRoundedRectangle (seal, 6.0f, 2.6f);
    g.drawRoundedRectangle (seal.reduced (4), 3.5f, 0.9f);
    g.setFont (font (8.0f, true, 0.04f));
    g.drawText ("TROCKEN", seal.withTrimmedBottom (24).withTrimmedTop (8), juce::Justification::centred);
    g.drawText ("MOOS", seal.withTrimmedTop (24).withTrimmedBottom (8), juce::Justification::centred);
}

void Editor::resized()
{
    // header: presets
    auto hdr = juce::Rectangle<int> (W - 30 - 300, 26, 300, 28);
    nextBtn.setBounds (hdr.removeFromRight (28)); hdr.removeFromRight (4);
    prevBtn.setBounds (hdr.removeFromLeft (28)); hdr.removeFromLeft (4);
    presetBtn.setBounds (hdr);

    paperView.setBounds (paperArea);
    loupe.setBounds (paperArea.getX() - 2, paperArea.getBottom() + 8, 90, 90);
    waveView.setBounds (paperArea.getX() + 104, paperArea.getBottom() + 14, paperArea.getWidth() - 104, 74);

    groups.clear();
    const int x0 = panelX, kw = 75, kh = 92, wAll = W - 30 - x0;
    auto group = [&] (const char* title, int x, int y, int w) { groups.push_back ({ U (title), { x, y, w, 20 } }); };

    // PAPIER
    group ("PAPIER", x0, 84, wAll);
    {
        auto r = juce::Rectangle<int> (x0, 106, wAll, 28);
        paperBtn.setBounds (r.removeFromLeft (270)); r.removeFromLeft (8);
        loadBtn.setBounds (r.removeFromLeft (110)); r.removeFromLeft (8);
        lockBtn.setBounds (r);
        toggles[pid::backlight]->setBounds (x0, 140, 128, 26);
    }

    // LESEPFAD
    group ("LESEPFAD", x0, 182, wAll);
    choices[pid::shape]->setBounds (x0, 204, 150, 42);
    toggles[pid::hold]->setBounds (x0 + 164, 219, 80, 26);
    {
        int x = x0;
        for (auto* id : { pid::dir, pid::speed, pid::width, pid::follow, pid::spread })
        { knobs[id]->setBounds (x, 254, kw + 15, kh + 4); x += kw + 15; }
    }

    // QUELLEN: Wellen + Ton, Rauschen + Farbe, Knistern + Dichte
    group ("QUELLEN", x0, 360, wAll);
    {
        int x = x0;
        for (auto* id : { pid::wave, pid::tone, pid::noise, pid::colour, pid::crackle, pid::density })
        { knobs[id]->setBounds (x, 380, kw, kh); x += kw; }
    }

    // SPIELEN
    group ("SPIELEN", x0, 488, wAll);
    {
        int x = x0;
        for (auto* id : { pid::att, pid::dec, pid::sus, pid::rel, pid::vel, pid::glide })
        { knobs[id]->setBounds (x, 508, kw, kh); x += kw; }
    }

    // KLANG
    group ("KLANG", x0, 616, wAll);
    {
        int x = x0;
        for (auto* id : { pid::cutoff, pid::reso, pid::grain, pid::room, pid::mix, pid::gain })
        { knobs[id]->setBounds (x, 636, kw, kh); x += kw; }
    }
}

void Editor::timerCallback()
{
    paperView.tick();
    loupe.tick();
    waveView.tick();
    if (proc.presetVersion.load() != presetSeen)
    {
        presetSeen = proc.presetVersion.load();
        presetBtn.setButtonText (proc.getPresetName());
        lockBtn.setToggleState (proc.paperLocked, juce::dontSendNotification);
    }
    if (proc.paperVersion.load() != paperSeen)
    {
        paperSeen = proc.paperVersion.load();
        paperBtn.setButtonText ("Papier: " + proc.getPaperName());
    }
}

void Editor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.loadFactoryPreset ((proc.getCurrentProgram() + d + n) % n);
}

void Editor::showPresetMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Presets by trockenmoos");
    const auto& all = factoryPresets();
    juce::String cat;
    for (int i = 0; i < (int) all.size(); ++i)
    {
        if (all[(size_t) i].category != cat) { cat = all[(size_t) i].category; m.addSectionHeader (cat); }
        m.addItem (i + 1, all[(size_t) i].name, true, i == proc.getCurrentProgram() && proc.getPresetName() == all[(size_t) i].name);
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (presetBtn), [this] (int r) { if (r > 0) proc.loadFactoryPreset (r - 1); });
}

void Editor::showPaperMenu()
{
    juce::PopupMenu m;
    const auto& lib = paperLibrary();
    const auto cur = proc.getPaperId();
    juce::String grp;
    for (size_t i = 0; i < lib.size(); ++i)
    {
        if (lib[i].group != grp) { grp = lib[i].group; m.addSectionHeader (grp); }
        m.addItem ((int) i + 1, lib[i].name, true, lib[i].id == cur);
    }
    m.addSeparator();
    if (cur == "user") m.addItem (900, "Eigener Scan: " + proc.getPaperName(), false, true);
    m.addItem (901, U ("Eigenen Scan laden…"));
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (paperBtn), [this] (int r)
    {
        const auto& l = paperLibrary();
        if (r == 901) openImageChooser();
        else if (r > 0 && r <= (int) l.size()) proc.selectPaper (l[(size_t) r - 1].id);
    });
}

void Editor::openImageChooser()
{
    chooser = std::make_unique<juce::FileChooser> ("Papier-Scan laden", juce::File::getSpecialLocation (juce::File::userPicturesDirectory),
                                                   "*.png;*.jpg;*.jpeg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f.existsAsFile() && ! proc.loadImageFile (f))
            juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "FASER",
                                                    "Das Bild konnte nicht gelesen werden (PNG oder JPG).");
    });
}
}
