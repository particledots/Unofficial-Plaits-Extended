#include "PluginEditor.h"
#include "generated/Credits.h"

using namespace AnmStyle;
using Kind = AnmSegments::Kind;

namespace
{
    constexpr float kRing = 31.0f;                   // the gold range arc's radius

    // Knobs: centre (panel units), label. The order is the order of the value texts.
    constexpr WeavesKnobSpec kKnobs[WeavesPanel::kNumKnobs] = {
        { "harmonics",     "HARMONICS",     96.0f, 181.0f }, { "timbre",       "TIMBRE",       258.0f, 181.0f },
        { "morph",         "MORPH",        421.0f, 181.0f }, { "macro",        "MACRO 4",      584.0f, 181.0f },
        { "transpose",     "TRANSPOSE",     62.0f, 343.0f }, { "fine",         "FINE TUNE",    160.0f, 343.0f },
        { "decay",         "DECAY",        446.0f, 343.0f }, { "lpg_colour",   "LPG COLOUR",   590.0f, 343.0f },
        { "fm_amount",     "FM AMOUNT",    290.0f, 499.0f }, { "timbre_amount", "TIMBRE AMOUNT", 430.0f, 499.0f },
        { "morph_amount",  "MORPH AMOUNT", 570.0f, 499.0f } };

    // Section frames, each with its title set into the top line.
    struct Frame { float x, y, w, h; juce::String title; };
    juce::String U (const char* utf8) { return juce::String::fromUTF8 (utf8); }
    std::vector<Frame> frames()
    {
        return { { 14.5f,  48.5f, 651.0f,  66.0f, U ("MODEL  \xc2\xb7  ") + juce::String (models::kCount) + " MODELS" },
                 { 14.5f, 126.5f, 651.0f, 150.0f, U ("SOUND  \xc2\xb7  NAMED BY THE MODEL") },
                 { 14.5f, 288.5f, 342.0f, 144.0f, "PITCH" },
                 { 376.5f, 288.5f, 289.0f, 144.0f, U ("DECAY  \xc2\xb7  LOW-PASS GATE") },
                 { 14.5f, 444.5f, 651.0f, 144.0f, U ("ENVELOPE  \xc2\xb7  INTO FM, TIMBRE AND MORPH") } };
    }

    // The flow lines (all fixed): the model names the four sound knobs; Transpose and Fine Tune are added and Pitch Snap
    // settles on the total; Decay sets the internal envelope that the three Amount knobs scale (Ping and Gate only).
    constexpr float kPitchLane = 301.5f, kPitchSnapX = 220.0f, kAmountLane = 458.5f, kDecayDropX = 645.0f;

    const juce::Font& capsFont()  { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& rowFont()   { static const juce::Font f = font (11.0f, false, 1.5f); return f; }
    const juce::Font& footFont()  { static const juce::Font f = font (11.0f, false, 1.0f); return f; }
    const juce::Font& valueFont() { static const juce::Font f = font (11.0f); return f; }
    const char* footerText()      { return "COMMUNITY PORT  \xc2\xb7  NOT A MUTABLE INSTRUMENTS OR RUBATO AUDIO PRODUCT"; }

    // A path with softly rounded corners through the given points.
    juce::Path run (std::initializer_list<juce::Point<float>> pts)
    {
        juce::Path p;
        std::vector<juce::Point<float>> v (pts);
        p.startNewSubPath (v[0]);
        for (size_t i = 1; i < v.size(); ++i) p.lineTo (v[i]);
        return p.createPathWithRoundedCorners (4.0f);
    }

    void stroke (juce::Graphics& g, const juce::Path& p, float w = 0.9f)
    {
        g.setColour (gold());
        g.strokePath (p, juce::PathStrokeType (w));
    }

    void node (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f);
        g.setColour (gold());
        g.drawEllipse (x - 2.6f, y - 2.6f, 5.2f, 5.2f, 0.9f);
    }

    void joint (juce::Graphics& g, float x, float y)
    {
        g.setColour (gold());
        g.fillEllipse (x - 2.0f, y - 2.0f, 4.0f, 4.0f);
    }

    juce::String capitals (const juce::String& s) { return s.toUpperCase(); }

    juce::StringArray capitalsOf (const juce::StringArray& a)
    {
        juce::StringArray out;
        for (const auto& s : a) out.add (capitals (s));
        return out;
    }

    // The sound knobs' word, squeezed (never stretched) to the room it has.
    juce::Font fitted (const juce::String& s, float room)
    {
        auto f = valueFont();
        const float w = widthOf (s, f);
        if (w > room) f = f.withHorizontalScale (room / w);
        return f;
    }

    // Layout of the lists and options (panel units)
    const juce::Rectangle<int> kSnapRect (230, 310, 100, 66), kEnvelopeRect (26, 476, 190, 66), kMonoRect (378, 59, 0, 26);
}

float WeavesPanel::wordScale (const juce::String& s)
{
    const float w = widthOf (s, valueFont());
    return w > kWordRoom ? kWordRoom / w : 1.0f;
}

juce::String WeavesPanel::modelLineFor (int i)
{
    const auto& m = models::kList[juce::jlimit (0, models::kCount - 1, i)];
    return U (m.family) + U ("  \xc2\xb7  by ") + U (m.author) + U ("  \xc2\xb7  ") + U (m.origin);
}

const WeavesKnobSpec& WeavesPanel::knobSpec (int i) { return kKnobs[i]; }

// The text for a knob. Transpose shows the offset that plays (Transpose + Fine Tune, snapped) when Pitch Snap is on.
juce::String WeavesPanel::valueTextFor (int knob, double v, int snapMode, float fine)
{
    if (knob == 4)
    {
        const int t = (int) std::lround (v);
        if (snapMode == PlaitsEngine::SnapOff) return juce::String (t);
        const int st = (int) std::lround (PlaitsEngine::snapPitch ((float) t + fine, snapMode));
        return st > 0 ? "+" + juce::String (st) : juce::String (st);
    }
    const auto t = juce::String (v, 2);
    return t == "-0.00" ? juce::String ("0.00") : t;
}

// Every text and the room it has, for the check program. The model names, the model line and the model's words are
// listed for all 95 models.
std::vector<WeavesFitItem> WeavesPanel::fitItems()
{
    std::vector<WeavesFitItem> v;
    v.push_back ({ "title", titleString(), titleFont(), titleLeft, titleRight });
    v.push_back ({ "PARTICLEDOTS", "PARTICLEDOTS", font (11.0f, false, 2.5f), 22.0f, 170.0f });
    for (const auto& f : frames())
        v.push_back ({ "frame title " + f.title, f.title, capsFont(), f.x + 18.0f, f.x + f.w - 12.0f });
    for (int i = 0; i < kNumKnobs; ++i)
    {
        v.push_back ({ juce::String ("label ") + kKnobs[i].label, kKnobs[i].label, capsFont(), kKnobs[i].x - 65.0f, kKnobs[i].x + 65.0f });
        v.push_back ({ juce::String ("value ") + kKnobs[i].id, "+48", valueFont(), kKnobs[i].x - 50.0f, kKnobs[i].x + 50.0f });
        v.push_back ({ juce::String ("value ") + kKnobs[i].id, "-1.00", valueFont(), kKnobs[i].x - 50.0f, kKnobs[i].x + 50.0f });
    }
    v.push_back ({ "row title PITCH SNAP", "PITCH SNAP", rowFont(), 236.0f, 350.0f });
    v.push_back ({ "row title ENVELOPE", "ENVELOPE", rowFont(), 26.0f, 200.0f });
    for (const auto& s : { "OFF", "STEPS", "SEMITONES" })
        v.push_back ({ juce::String ("snap ") + s, s, font (11.0f, false, 1.2f), kSnapRect.getX() + 18.0f, (float) kSnapRect.getRight() });
    for (const auto& s : PlaitsAudioProcessor::envelopeNames())
        v.push_back ({ "envelope " + s, capitals (s), font (11.0f, false, 1.2f), kEnvelopeRect.getX() + 18.0f, (float) kEnvelopeRect.getRight() });
    v.push_back ({ "MONO OUT", "MONO OUT", font (AnmDraw::labelSize, false, 1.3f), kMonoRect.getX() + 17.0f, 540.0f });
    v.push_back ({ "ABOUT", "ABOUT", font (11.0f, false, 1.2f), 566.0f + 6.0f, 566.0f + 88.0f - 6.0f });
    v.push_back ({ "ZOOM 200%", "ZOOM 200%", font (11.0f, false, 1.0f), 548.0f + 14.0f, 548.0f + 112.0f - 20.0f });
    v.push_back ({ "footer", U (footerText()), footFont(), 14.5f, 665.5f });
    for (int i = 0; i < models::kCount; ++i)
    {
        const auto& m = models::kList[i];
        v.push_back ({ juce::String ("menu: ") + m.name, capitals (m.name), font (11.0f, false, 1.0f), 14.0f, 330.0f - 20.0f });
        v.push_back ({ juce::String ("model line: ") + m.name, modelLineFor (i), valueFont(), kModelLineX, kModelLineX + kModelLineRoom });
    }
    return v;
}

// ================================================================================================ panel

WeavesPanel::WeavesPanel (PlaitsAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);

    // The fixed artwork, drawn once into a stored picture
    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Header: Zoom
    for (int i = 0; i < PlaitsAudioProcessor::kNumZooms; ++i)
        zoomMenu.addItem ("ZOOM " + juce::String (juce::roundToInt (PlaitsAudioProcessor::kZooms[i] * 100.0f)) + "%", i + 1);
    zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
    zoomMenu.setBounds (548, 14, 112, 22);
    zoomMenu.setComponentID ("zoom");
    zoomMenu.onChange = [this]
    {
        const int z = zoomMenu.getSelectedId() - 1;
        if (z >= 0 && onZoomChosen) onZoomChosen (z);
    };
    addAndMakeVisible (zoomMenu);

    // Model menu: the models grouped by where they come from. Item ids are model index + 1, so the attachment keeps
    // working; section headings do not take an id.
    {
        juce::String lastOrigin;
        for (int i = 0; i < models::kCount; ++i)
        {
            const juce::String origin (models::kList[i].origin);
            if (origin != lastOrigin) { engineBox.addSectionHeading (origin); lastOrigin = origin; }
            engineBox.addItem (models::kList[i].name, i + 1);
        }
        engineBox.setBounds (26, 60, 330, 24);
        engineBox.setComponentID ("engine");
        addAndMakeVisible (engineBox);
        engineAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "engine", engineBox);
    }

    for (int i = 0; i < kNumKnobs; ++i)
    {
        knobs.push_back (std::make_unique<AnmKnob> (proc.apvts, kKnobs[i].id));
        auto& k = *knobs.back();
        k.setBounds (juce::roundToInt (kKnobs[i].x - kRing), juce::roundToInt (kKnobs[i].y - kRing), 62, 62);
        k.setComponentID (kKnobs[i].id);
        k.textFromValueFunction = [this, i] (double v)      // also the drag bubble
        {
            return valueTextFor (i, v, (int) proc.apvts.getRawParameterValue ("pitch_snap")->load(),
                                 proc.apvts.getRawParameterValue ("fine")->load());
        };
        addAndMakeVisible (k);
    }

    auto addSeg = [this] (const char* id, juce::StringArray labels, juce::Rectangle<int> r, Kind kind)
    {
        auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
        jassert (prm != nullptr);
        segments.push_back (std::make_unique<AnmSegments> (*prm, std::move (labels), kind, 1.2f));
        auto& s = *segments.back();
        s.setBounds (r);
        s.setComponentID (id);
        addAndMakeVisible (s);
    };
    addSeg ("pitch_snap", { "OFF", "STEPS", "SEMITONES" }, kSnapRect, Kind::List);
    addSeg ("envelope", capitalsOf (PlaitsAudioProcessor::envelopeNames()), kEnvelopeRect, Kind::List);
    addSeg ("mono_out", { "MONO OUT" }, kMonoRect.withWidth (juce::roundToInt (AnmSegments::naturalWidth ("MONO OUT", Kind::Option))), Kind::Option);

    aboutButton = std::make_unique<AnmButton> ("about", "ABOUT", false);
    aboutButton->setBounds (566, 60, 88, 24);
    aboutButton->setComponentID ("about");
    aboutButton->onPress = [] { juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Weaves Extended", kAboutText); };
    addAndMakeVisible (*aboutButton);

    updateTexts();
    startTimerHz (30);
}

WeavesPanel::~WeavesPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

juce::Array<juce::Rectangle<int>> WeavesPanel::liveAreas()
{
    juce::Array<juce::Rectangle<int>> a;
    a.add ({ 24, 93, 632, 17 });                                          // the model line
    for (int i = 0; i < 4; ++i)
        a.add ({ juce::roundToInt (kKnobs[i].x) - 78, 237, 156, 32 });    // value and the model's word, four sound knobs
    a.add ({ 20, 398, 330, 17 });                                         // Pitch values
    a.add ({ 382, 398, 278, 17 });                                        // Decay and LPG Colour values
    a.add ({ 20, 554, 640, 17 });                                         // the three Amount values
    return a;
}

void WeavesPanel::updateTexts()
{
    const int snap = (int) proc.apvts.getRawParameterValue ("pitch_snap")->load();
    const float fine = proc.apvts.getRawParameterValue ("fine")->load();
    for (int i = 0; i < kNumKnobs; ++i)
        values[(size_t) i] = valueTextFor (i, (double) proc.apvts.getRawParameterValue (kKnobs[i].id)->load(), snap, fine);
    const int m = juce::jlimit (0, models::kCount - 1, (int) proc.apvts.getRawParameterValue ("engine")->load());
    modelLine = modelLineFor (m);
    for (int i = 0; i < 4; ++i) words[(size_t) i] = U (models::kList[m].control[i]);
}

void WeavesPanel::timerCallback()
{
    const auto oldValues = values;
    const auto oldWords = words;
    const auto oldLine = modelLine;
    updateTexts();
    const auto areas = liveAreas();
    if (modelLine != oldLine) repaint (areas[0]);
    for (int i = 0; i < 4; ++i)
        if (values[(size_t) i] != oldValues[(size_t) i] || words[(size_t) i] != oldWords[(size_t) i]) repaint (areas[1 + i]);
    if (values[4] != oldValues[4] || values[5] != oldValues[5]) repaint (areas[5]);
    if (values[6] != oldValues[6] || values[7] != oldValues[7]) repaint (areas[6]);
    if (values[8] != oldValues[8] || values[9] != oldValues[9] || values[10] != oldValues[10]) repaint (areas[7]);
    // the Zoom menu follows the saved zoom (a project loaded while the window is open)
    if (zoomMenu.getSelectedId() != proc.getZoom() + 1) zoomMenu.setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void WeavesPanel::paintBackdrop (juce::Graphics& g)
{
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header
    textIn (g, titleString(), titleFont(), titleCentre, titleBaseline, goldText(), juce::Justification::centred);
    g.setColour (gold());
    g.fillRect (132.0f, 24.6f, ornamentLeftEnd - 132.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 548.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (130.2f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (546.2f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, juce::Justification::centredLeft, false, 2.5f);

    // Section frames, each with its title set into the top line
    for (const auto& f : frames())
    {
        g.setColour (gold());
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);
        const juce::String& t = f.title;
        const float tw = widthOf (t, capsFont());
        const float tx = f.x + 18.0f;
        g.setColour (panel());
        g.fillRect (tx - 6.0f, f.y - 5.0f, tw + 12.0f, 10.0f);
        textIn (g, t, capsFont(), tx, f.y + 4.0f, goldText(), juce::Justification::centredLeft);
    }

    // The flow lines
    const float top = kRing;
    stroke (g, run ({ { 340.0f, 114.5f }, { 340.0f, 126.5f } }));                                   // the model names the sound knobs
    node (g, 340.0f, 114.5f);
    node (g, 340.0f, 126.5f);
    stroke (g, run ({ { kKnobs[4].x, kKnobs[4].y - top }, { kKnobs[4].x, kPitchLane }, { kPitchSnapX, kPitchLane }, { kPitchSnapX, kKnobs[4].y } }));
    stroke (g, run ({ { kKnobs[5].x, kKnobs[5].y - top }, { kKnobs[5].x, kPitchLane } }));          // Transpose + Fine Tune -> Pitch Snap
    joint (g, kKnobs[5].x, kPitchLane);
    node (g, kPitchSnapX, kKnobs[4].y);
    stroke (g, run ({ { kKnobs[6].x, kKnobs[6].y - top }, { kKnobs[6].x, kPitchLane }, { kDecayDropX, kPitchLane }, { kDecayDropX, 444.5f } }));   // Decay -> the envelope
    node (g, kDecayDropX, 432.5f);
    node (g, kDecayDropX, 444.5f);
    stroke (g, run ({ { kDecayDropX, 444.5f }, { kDecayDropX, kAmountLane }, { kKnobs[8].x, kAmountLane }, { kKnobs[8].x, kKnobs[8].y - top } }));
    stroke (g, run ({ { kKnobs[9].x, kAmountLane }, { kKnobs[9].x, kKnobs[9].y - top } }));
    stroke (g, run ({ { kKnobs[10].x, kAmountLane }, { kKnobs[10].x, kKnobs[10].y - top } }));
    joint (g, kKnobs[9].x, kAmountLane);
    joint (g, kKnobs[10].x, kAmountLane);

    // The knobs' range arcs (7:30 round to 4:30) with a dot at each end, and their labels
    for (const auto& k : kKnobs)
    {
        juce::Path arc;
        arc.addCentredArc (k.x, k.y, kRing, kRing, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = kRing * 0.70710678f;
        g.fillEllipse (k.x - d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        g.fillEllipse (k.x + d - 1.8f, k.y + d - 1.8f, 3.6f, 3.6f);
        textIn (g, k.label, capsFont(), k.x, k.y + 52.0f, text(), juce::Justification::centred);
    }

    // Row titles
    textIn (g, "PITCH SNAP", rowFont(), 236.0f, 304.0f, goldText(), juce::Justification::centredLeft);
    textIn (g, "ENVELOPE", rowFont(), 26.0f, 470.0f, goldText(), juce::Justification::centredLeft);

    textIn (g, juce::String::fromUTF8 (footerText()), footFont(), titleCentre, 608.0f, footer(), juce::Justification::centred);
}

// ------------------------------------------------------------------------------------------------ live drawing

void WeavesPanel::paintOverChildren (juce::Graphics& g)
{
    textIn (g, modelLine, valueFont(), kModelLineX, 104.0f, muted(), juce::Justification::centredLeft);
    for (int i = 0; i < kNumKnobs; ++i)
    {
        textIn (g, values[(size_t) i], valueFont(), kKnobs[i].x, kKnobs[i].y + 67.0f, muted(), juce::Justification::centred);
        if (i < 4)
            textIn (g, words[(size_t) i], fitted (words[(size_t) i], kWordRoom), kKnobs[i].x, kKnobs[i].y + 82.0f, goldText(), juce::Justification::centred);
    }
}

// ================================================================================================ editor

PlaitsEditor::PlaitsEditor (PlaitsAudioProcessor& p) : juce::AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void PlaitsEditor::applyZoom (int z)
{
    proc.setZoom (z);
    const float s = PlaitsAudioProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) panelW * s), juce::roundToInt ((float) panelH * s));
}

void PlaitsEditor::paint (juce::Graphics& g)
{
    g.fillAll (window());
}

void PlaitsEditor::resized()
{
    const float s = (float) getWidth() / (float) panelW;
    panel.setTransform (juce::AffineTransform::scale (s));
}
