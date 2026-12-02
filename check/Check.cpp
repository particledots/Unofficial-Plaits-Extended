// WeavesCheck: runs the plugin layer and the panel without a host and without Logic. Adapted from the Monas Granum
// Extended check (itself from Monas' and Wrongs' checks).
//
//   1. The list of controls is exactly the one of 0.2.0 (same ids, order, versions, ranges, defaults, menu lists), so
//      saved projects and automation keep working.
//   2. Saved projects: a state saved by 0.2.0 loads with every control as saved (also into an open panel), a state from
//      before Pitch Snap existed loads, a state without a zoom opens at 100%, and this version's state comes back exactly.
//   3. The panel: opens at 680 x 622; "WEAVES EXTENDED" fits its title area (measured, and checked in the drawn pixels at
//      75%, 100%, 150% and 200%); every control of the plugin is on the panel and live; every text fits its place
//      (measured for all 95 models, and nothing is drawn outside the frames or cut off); clicks reach the controls; the
//      value texts; the Zoom menu.
//   4. Drawing cost: the fixed artwork is a stored picture, and the 30-times-a-second update is much lighter than drawing
//      the whole panel every time.
//
// The build workflow runs it on every push and fails if any check fails.
// "--snapshot <folder>" writes pictures of the panel. "--write-golden" writes the golden files (from the current code).

#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

static int checks = 0, failures = 0;

#define CHECK(cond, ...)                                                   \
    do {                                                                   \
        ++checks;                                                          \
        if (! (cond)) {                                                    \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond);          \
            std::printf (__VA_ARGS__);                                     \
            std::printf ("\n");                                            \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

static constexpr int kNumControls = 15;       // parameters; the Zoom menu and About button are on the panel too, but are not parameters

static std::vector<juce::RangedAudioParameter*> allParams (PlaitsAudioProcessor& proc)
{
    std::vector<juce::RangedAudioParameter*> v;
    for (auto* base : proc.getParameters())
        if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (base))
            v.push_back (p);
    return v;
}
static juce::RangedAudioParameter* param (PlaitsAudioProcessor& proc, const char* id)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (id));
    jassert (p != nullptr);
    return p;
}
static float realValue (juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
static void setReal (juce::RangedAudioParameter* p, float v) { p->setValueNotifyingHost (p->convertTo0to1 (v)); }

static int modelIndex (const char* name)
{
    for (int i = 0; i < models::kCount; ++i)
        if (juce::String (models::kList[i].name) == name) return i;
    return 0;
}

// ------------------------------------------------------------------------------------------------ 1. the control list

static juce::StringArray dumpLayout (PlaitsAudioProcessor& proc)
{
    juce::StringArray out;
    for (auto* p : allParams (proc))
    {
        const char* type = dynamic_cast<juce::AudioParameterChoice*> (p) ? "choice"
                         : dynamic_cast<juce::AudioParameterBool*> (p)   ? "bool"
                         : dynamic_cast<juce::AudioParameterInt*> (p)    ? "int" : "float";
        const auto range = p->getNormalisableRange();
        juce::String line;
        line << p->paramID << "|" << p->getName (100) << "|v" << p->getVersionHint() << "|" << type
             << "|" << juce::String::formatted ("%.6g %.6g %.6g %.6g", range.start + 0.0f, range.end + 0.0f, range.interval + 0.0f, range.skew + 0.0f)
             << "|default " << juce::String::formatted ("%.6g", std::round (p->convertFrom0to1 (p->getDefaultValue()) * 1.0e4f) / 1.0e4f + 0.0f);
        if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (p))
            line << "|" << c->choices.joinIntoString (";");
        out.add (line);
    }
    return out;
}

static juce::File goldenLayoutFile (const juce::File& dir) { return dir.getChildFile ("layout-0.2.0.txt"); }
static juce::File goldenStateFile (const juce::File& dir)  { return dir.getChildFile ("state-0.2.0.xml"); }

// A state with every control set away from its default (so loading it shows every control)
static void setEverything (PlaitsAudioProcessor& p)
{
    setReal (param (p, "engine"), 41.0f);       setReal (param (p, "harmonics"), 0.71f);
    setReal (param (p, "timbre"), 0.33f);       setReal (param (p, "morph"), 0.62f);
    setReal (param (p, "macro"), 0.18f);        setReal (param (p, "transpose"), -7.0f);
    setReal (param (p, "fine"), 0.27f);         setReal (param (p, "pitch_snap"), 2.0f);
    setReal (param (p, "fm_amount"), -0.44f);   setReal (param (p, "timbre_amount"), 0.58f);
    setReal (param (p, "morph_amount"), -0.83f); setReal (param (p, "decay"), 0.21f);
    setReal (param (p, "lpg_colour"), 0.9f);    setReal (param (p, "envelope"), 1.0f);
    setReal (param (p, "mono_out"), 1.0f);
}

static void writeGoldenFiles (const juce::File& dir)
{
    dir.createDirectory();
    PlaitsAudioProcessor proc;
    goldenLayoutFile (dir).replaceWithText (dumpLayout (proc).joinIntoString ("\n") + "\n");
    setEverything (proc);
    juce::MemoryBlock mb;
    proc.getStateInformation (mb);
    if (auto xml = proc.getXmlFromBinary (mb.getData(), (int) mb.getSize()))
    {
        xml->removeAttribute ("zoom");               // a 0.2.0 project has no zoom
        goldenStateFile (dir).replaceWithText (xml->toString());
    }
    std::printf ("golden files written to %s\n", dir.getFullPathName().toRawUTF8());
}

static void testControlList (const juce::File& goldenDir)
{
    PlaitsAudioProcessor proc;
    const auto now = dumpLayout (proc);
    juce::StringArray golden;
    golden.addLines (goldenLayoutFile (goldenDir).loadFileAsString());
    golden.removeEmptyStrings();
    CHECK (golden.size() == kNumControls, "the golden control list has %d controls (%d expected)", golden.size(), kNumControls);
    CHECK (now.size() == golden.size(), "the plugin has %d controls, the 0.2.0 list has %d", now.size(), golden.size());
    int same = 0;
    for (int i = 0; i < juce::jmin (now.size(), golden.size()); ++i)
    {
        if (now[i] == golden[i]) ++same;
        else { std::printf ("  control %d differs:\n    now:    %s\n    golden: %s\n", i, now[i].toRawUTF8(), golden[i].toRawUTF8());
               CHECK (false, "control %d now [%s] golden [%s]", i, now[i].toRawUTF8(), golden[i].toRawUTF8()); }
    }
    CHECK (same == golden.size(), "every control is exactly as in 0.2.0 (same id, order, version, range, default, menu); %d of %d", same, golden.size());
    std::printf ("control list: %d of %d controls identical to 0.2.0\n", same, golden.size());
}

// ------------------------------------------------------------------------------------------------ 2. saved projects

static void loadXml (PlaitsAudioProcessor& proc, const juce::XmlElement& xml)
{
    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (xml, mb);
    proc.setStateInformation (mb.getData(), (int) mb.getSize());
}

static void testSavedProjects (const juce::File& goldenDir)
{
    auto xml = juce::XmlDocument::parse (goldenStateFile (goldenDir));
    CHECK (xml != nullptr, "the golden 0.2.0 state can be read");
    if (xml == nullptr) return;
    CHECK (! xml->hasAttribute ("zoom"), "the golden 0.2.0 state has no zoom (as projects saved before 0.3.0)");
    {
        PlaitsAudioProcessor proc;
        loadXml (proc, *xml);
        int n = 0, ok = 0;
        for (auto* c : xml->getChildIterator())
        {
            if (! c->hasTagName ("PARAM")) continue;
            ++n;
            const auto id = c->getStringAttribute ("id");
            const float expect = (float) c->getDoubleAttribute ("value");
            const float got = proc.apvts.getRawParameterValue (id)->load();
            if (std::fabs (got - expect) < 1e-4f) ++ok;
            else std::printf ("  %s: saved %.5f, loaded %.5f\n", id.toRawUTF8(), expect, got);
        }
        CHECK (n == kNumControls && ok == n, "a project saved by 0.2.0 loads with every control as saved (%d of %d)", ok, n);
        CHECK (proc.getZoom() == PlaitsAudioProcessor::kDefaultZoom && PlaitsAudioProcessor::kZooms[proc.getZoom()] == 1.0f,
               "a project without a zoom opens at 100%% (zoom index %d)", proc.getZoom());
        std::printf ("saved project 0.2.0: %d of %d controls loaded as saved, zoom 100%%\n", ok, n);
    }
    {
        // a project from before Pitch Snap existed (0.1.0): no pitch_snap entry; everything else loads, Pitch Snap is Off
        auto old = std::make_unique<juce::XmlElement> (*xml);
        for (auto* c : old->getChildIterator())
            if (c->getStringAttribute ("id") == "pitch_snap") { old->removeChildElement (c, true); break; }
        PlaitsAudioProcessor proc;
        loadXml (proc, *old);
        CHECK (proc.apvts.getRawParameterValue ("pitch_snap")->load() == 0.0f, "a project from before Pitch Snap loads with Pitch Snap Off");
        CHECK (std::fabs (proc.apvts.getRawParameterValue ("harmonics")->load() - 0.71f) < 1e-3f, "... and its other controls as saved");
    }
    {
        // this version's own state round trip, with the zoom
        PlaitsAudioProcessor a, b;
        setEverything (a);
        a.setZoom (3);
        juce::MemoryBlock mb;
        a.getStateInformation (mb);
        b.setStateInformation (mb.getData(), (int) mb.getSize());
        int same = 0;
        for (auto* p : allParams (a)) if (std::fabs (realValue (p) - realValue (param (b, p->paramID.toRawUTF8()))) < 1e-4f) ++same;
        CHECK (same == kNumControls, "this version's saved state comes back exactly (%d of %d)", same, kNumControls);
        CHECK (b.getZoom() == 3, "the zoom is saved with the project (%d)", b.getZoom());
    }
}

// ------------------------------------------------------------------------------------------------ 3. the panel

static juce::Component* findById (juce::Component& c, const juce::String& id)
{
    if (c.getComponentID() == id) return &c;
    for (auto* child : c.getChildren())
        if (auto* f = findById (*child, id)) return f;
    return nullptr;
}

static void click (juce::Component& c, float x, float y)
{
    const juce::Point<float> p (x, y);
    const juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), p, juce::ModifierKeys(), 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                              &c, &c, juce::Time::getCurrentTime(), p, juce::Time::getCurrentTime(), 1, false);
    c.mouseDown (e);
    c.mouseUp (e);
}

static float brightnessAt (const juce::Image& img, float s, float x, float y)
{
    return img.getPixelAt (juce::jlimit (0, img.getWidth() - 1, (int) (x * s)), juce::jlimit (0, img.getHeight() - 1, (int) (y * s))).getBrightness();
}

// How many pixels in a box (panel units) are brighter than the limit
static int litIn (const juce::Image& img, float s, float x0, float y0, float x1, float y1, float limit)
{
    int n = 0;
    for (int y = (int) (y0 * s); y < (int) (y1 * s); ++y)
        for (int x = (int) (x0 * s); x < (int) (x1 * s); ++x)
            if (img.getPixelAt (juce::jlimit (0, img.getWidth() - 1, x), juce::jlimit (0, img.getHeight() - 1, y)).getBrightness() > limit) ++n;
    return n;
}

static void testPanel()
{
    using namespace AnmStyle;
    const float w = titleWidth();
    CHECK (w > 60.0f && w <= titleRight - titleLeft, "title width %.1f fits the title area (%.0f)", w, titleRight - titleLeft);
    std::printf ("title \"%s\": %.1f of %.0f panel units\n", titleString(), w, titleRight - titleLeft);

    // every control of the plugin is on the panel, live, and its labels are the parameter's own choices
    {
        PlaitsAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<PlaitsEditor*> (edBase.get());
        CHECK (ed != nullptr && ed->getWidth() == panelW && ed->getHeight() == panelH, "the window is %d x %d", ed ? ed->getWidth() : 0, ed ? ed->getHeight() : 0);
        if (ed == nullptr) return;
        auto& panel = ed->getPanel();
        int found = 0;
        for (auto* p : allParams (proc))
        {
            auto* c = findById (panel, p->paramID);
            const bool ok = c != nullptr && c->isEnabled() && c->isVisible();
            CHECK (ok, "control %s is on the panel and live", p->paramID.toRawUTF8());
            if (ok) ++found;
            if (auto* seg = dynamic_cast<AnmSegments*> (c))
                if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (p))
                {
                    bool same = seg->getLabels().size() == ch->choices.size();
                    for (int i = 0; same && i < ch->choices.size(); ++i)
                        same = seg->getLabels()[i].equalsIgnoreCase (ch->choices[i]);
                    CHECK (same, "%s: the switch shows the parameter's own choices", p->paramID.toRawUTF8());
                }
            if (auto* box = dynamic_cast<juce::ComboBox*> (c))
                if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (p))
                {
                    bool same = true;
                    int items = 0;
                    for (int i = 0; i < box->getNumItems(); ++i)
                        if (box->getItemId (i) != 0)
                        {
                            same = same && box->getItemText (i) == ch->choices[box->getItemId (i) - 1];
                            ++items;
                        }
                    CHECK (same && items == ch->choices.size(), "%s: the menu lists the parameter's own choices (%d of %d)", p->paramID.toRawUTF8(), items, ch->choices.size());
                }
        }
        std::printf ("panel controls: %d of %d parameters on the panel\n", found, (int) allParams (proc).size());
        CHECK (findById (panel, "zoom") != nullptr && findById (panel, "about") != nullptr, "the Zoom menu and the About button are on the panel");
        CHECK (panel.getBackdrop().getCachedComponentImage() != nullptr, "the panel's fixed artwork is stored as a picture");
        CHECK (juce::String (titleString()) == "WEAVES EXTENDED", "the title reads WEAVES EXTENDED");
        CHECK (juce::String (JucePlugin_Name) == "Weaves Extended" && proc.getName() == "Weaves Extended", "the plug-in's name is Weaves Extended");

        // clicks reach the controls
        auto list = [&] (const char* id, int rows, int row)
        {
            auto* c = findById (panel, id);
            click (*c, 20.0f, (float) c->getHeight() / (float) rows * ((float) row + 0.5f));
            CHECK ((int) realValue (param (proc, id)) == row, "clicking row %d of %s sets it", row, id);
        };
        for (int r = 0; r < 3; ++r) list ("pitch_snap", 3, r);
        for (int r = 0; r < 3; ++r) list ("envelope", 3, r);
        {
            auto* c = findById (panel, "mono_out");
            click (*c, 8.0f, (float) c->getHeight() * 0.5f);
            CHECK (realValue (param (proc, "mono_out")) == 1.0f, "a click turns Mono Out on");
            click (*c, 8.0f, (float) c->getHeight() * 0.5f);
            CHECK (realValue (param (proc, "mono_out")) == 0.0f, "a second click turns it off");
        }
        // the model menu: choosing an entry sets the parameter, and the parameter moves the menu
        {
            auto* box = dynamic_cast<juce::ComboBox*> (findById (panel, "engine"));
            CHECK (box != nullptr, "the model menu is on the panel");
            if (box != nullptr)
            {
                box->setSelectedId (41, juce::sendNotificationSync);
                CHECK ((int) realValue (param (proc, "engine")) == 40, "choosing the 41st model sets Model (%d)", (int) realValue (param (proc, "engine")));
                setReal (param (proc, "engine"), 7.0f);
                CHECK (box->getSelectedId() == 8, "setting Model moves the menu (%d)", box->getSelectedId());
                setReal (param (proc, "engine"), 0.0f);
            }
        }
        // the Zoom menu resizes the window and is remembered
        {
            auto* zoom = dynamic_cast<juce::ComboBox*> (findById (panel, "zoom"));
            zoom->setSelectedId (5, juce::sendNotificationSync);          // 200%
            CHECK (ed->getWidth() == panelW * 2 && ed->getHeight() == panelH * 2 && proc.getZoom() == 4, "Zoom 200%% makes the window %d x %d", ed->getWidth(), ed->getHeight());
            zoom->setSelectedId (1, juce::sendNotificationSync);          // 75%
            CHECK (ed->getWidth() == juce::roundToInt (panelW * 0.75f) && proc.getZoom() == 0, "Zoom 75%% makes the window %d x %d", ed->getWidth(), ed->getHeight());
            zoom->setSelectedId (2, juce::sendNotificationSync);
            CHECK (ed->getWidth() == panelW && ed->getHeight() == panelH, "Zoom 100%% gives back %d x %d", ed->getWidth(), ed->getHeight());
        }

        // the value texts: Transpose shows the offset that plays (Pitch Snap Off: the knob; on: Transpose + Fine, snapped)
        setReal (param (proc, "pitch_snap"), 0.0f);
        panel.refreshTexts();
        CHECK (panel.getValueText (0) == "0.50" && panel.getValueText (4) == "0" && panel.getValueText (5) == "0.00" && panel.getValueText (8) == "0.00",
               "default value texts: %s %s %s %s", panel.getValueText (0).toRawUTF8(), panel.getValueText (4).toRawUTF8(),
               panel.getValueText (5).toRawUTF8(), panel.getValueText (8).toRawUTF8());
        setReal (param (proc, "transpose"), 7.0f);
        setReal (param (proc, "fine"), 0.3f);
        panel.refreshTexts();
        CHECK (panel.getValueText (4) == "7", "Pitch Snap Off: Transpose shows 7 (%s)", panel.getValueText (4).toRawUTF8());
        setReal (param (proc, "pitch_snap"), 1.0f);
        panel.refreshTexts();
        const int expect = (int) std::lround (PlaitsEngine::snapPitch (7.3f, 1));
        CHECK (panel.getValueText (4) == (expect > 0 ? "+" + juce::String (expect) : juce::String (expect)),
               "Steps: Transpose shows the snapped offset: %s (expected %d)", panel.getValueText (4).toRawUTF8(), expect);
        setReal (param (proc, "pitch_snap"), 2.0f);
        panel.refreshTexts();
        CHECK (panel.getValueText (4) == "+7", "Semitones: Transpose shows +7 (%s)", panel.getValueText (4).toRawUTF8());
        setReal (param (proc, "transpose"), -12.0f);
        setReal (param (proc, "fine"), 0.0f);
        panel.refreshTexts();
        CHECK (panel.getValueText (4) == "-12", "Transpose -12 shows -12 (%s)", panel.getValueText (4).toRawUTF8());
        setReal (param (proc, "pitch_snap"), 0.0f);
        setReal (param (proc, "transpose"), 0.0f);
        setReal (param (proc, "fm_amount"), -0.00004f);
        panel.refreshTexts();
        CHECK (panel.getValueText (8) == "0.00", "a tiny negative amount reads 0.00, never -0.00 (%s)", panel.getValueText (8).toRawUTF8());
        setReal (param (proc, "fm_amount"), -0.5f);
        panel.refreshTexts();
        CHECK (panel.getValueText (8) == "-0.50", "FM Amount -0.50 reads -0.50 (%s)", panel.getValueText (8).toRawUTF8());
        setReal (param (proc, "fm_amount"), 0.0f);
        auto* k = dynamic_cast<AnmKnob*> (findById (panel, "harmonics"));
        setReal (param (proc, "harmonics"), 0.5f);
        CHECK (k != nullptr && k->getTextFromValue (0.25) == "0.25", "the drag bubble shows the same text as the panel");

        // the model line and the model's own names for the four sound knobs follow the Model menu
        setReal (param (proc, "engine"), (float) modelIndex ("Chords"));
        panel.refreshTexts();
        CHECK (panel.getWordText (0) == "Chord" && panel.getModelLine().contains ("Polyphonic") && panel.getModelLine().contains ("Emilie Gillet"),
               "Chords: the first word is %s, the line reads %s", panel.getWordText (0).toRawUTF8(), panel.getModelLine().toRawUTF8());
        setReal (param (proc, "engine"), 0.0f);
    }

    // a project saved by 0.2.0 loaded while the panel is open: the panel follows
    {
        PlaitsAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto& panel = dynamic_cast<PlaitsEditor*> (edBase.get())->getPanel();
        juce::File dir (WEAVES_GOLDEN_DIR);
        auto xml = juce::XmlDocument::parse (goldenStateFile (dir));
        loadXml (proc, *xml);
        panel.refreshTexts();
        CHECK (panel.getValueText (0) == "0.71" && panel.getValueText (3) == "0.18" && panel.getValueText (10) == "-0.83",
               "loading a saved project shows its knob values (%s, %s, %s)", panel.getValueText (0).toRawUTF8(), panel.getValueText (3).toRawUTF8(),
               panel.getValueText (10).toRawUTF8());
        auto* seg = dynamic_cast<AnmSegments*> (findById (panel, "envelope"));
        CHECK (seg != nullptr && seg->selectedIndex() == 1, "... and its Envelope (Gate)");
        auto* box = dynamic_cast<juce::ComboBox*> (findById (panel, "engine"));
        CHECK (box != nullptr && box->getSelectedId() == 42, "... and its Model (%d)", box ? box->getSelectedId() : 0);
    }

    // every text fits its place (measured), the model names and lines for all 95 models included
    {
        float worst = 1.0e9f; juce::String worstWhat;
        const auto items = WeavesPanel::fitItems();
        for (const auto& it : items)
        {
            const float tw = widthOf (it.text, it.font), room = it.x1 - it.x0;
            CHECK (tw <= room, "text fits: %s needs %.1f of %.1f units", it.what.toRawUTF8(), tw, room);
            CHECK (tw <= 600.0f, "text fits the 600-unit drawing box: %s needs %.1f", it.what.toRawUTF8(), tw);
            if (room - tw < worst) { worst = room - tw; worstWhat = it.what; }
        }
        std::printf ("texts: %d measured, tightest: %s with %.1f units to spare\n", (int) items.size(), worstWhat.toRawUTF8(), worst);

        // neighbouring knob labels in a row do not touch (6 units apart at least)
        float tightest = 1.0e9f;
        for (int i = 0; i < WeavesPanel::kNumKnobs; ++i)
            for (int j = i + 1; j < WeavesPanel::kNumKnobs; ++j)
            {
                const auto &a = WeavesPanel::knobSpec (i), &b = WeavesPanel::knobSpec (j);
                if (std::abs (a.y - b.y) > 1.0f) continue;
                const float fa = widthOf (a.label, font (11.0f, false, 2.0f)), fb = widthOf (b.label, font (11.0f, false, 2.0f));
                const float gap = std::abs (b.x - a.x) - (fa + fb) * 0.5f;
                CHECK (gap >= 6.0f, "labels %s and %s are %.1f units apart", a.label, b.label, gap);
                tightest = juce::jmin (tightest, gap);
            }
        std::printf ("knob labels: closest neighbours are %.1f units apart\n", tightest);

        // the model's own names for the sound knobs: none is squeezed below 85% of its width, across all 95 models
        float smallest = 1.0f; juce::String smallestWhat;
        for (int m = 0; m < models::kCount; ++m)
            for (int i = 0; i < 4; ++i)
            {
                const auto word = juce::String::fromUTF8 (models::kList[m].control[i]);
                const float sc = WeavesPanel::wordScale (word);
                CHECK (sc >= 0.85f, "%s: \"%s\" would be squeezed to %.0f%%", models::kList[m].name, word.toRawUTF8(), sc * 100.0f);
                if (sc < smallest) { smallest = sc; smallestWhat = word; }
            }
        std::printf ("model words: 380 checked; the widest, \"%s\", is squeezed to %.0f%%\n", smallestWhat.toRawUTF8(), smallest * 100.0f);
    }

    // the widest model words and lines in the drawn pixels: drawn inside their room, to their last letter
    for (float s : { 1.0f, 2.0f })
    {
        PlaitsAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto& panel = dynamic_cast<PlaitsEditor*> (ed.get())->getPanel();
        // find the longest model line
        int longest = 0; float widest = 0.0f;
        for (int m = 0; m < models::kCount; ++m)
        {
            const float tw = widthOf (WeavesPanel::modelLineFor (m), font (11.0f));
            if (tw > widest) { widest = tw; longest = m; }
        }
        setReal (param (proc, "engine"), (float) modelIndex ("VA + VCF"));
        panel.refreshTexts();
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s);
        const float cx = WeavesPanel::knobSpec (0).x, half = WeavesPanel::kWordRoom * 0.5f;
        const int inside = litIn (img, s, cx - half - 0.5f, 252.0f, cx + half + 0.5f, 268.0f, 0.25f);
        const int right  = litIn (img, s, cx + half + 1.0f, 252.0f, cx + half + 8.0f, 268.0f, 0.25f);
        CHECK (inside > 150 && right == 0, "scale %.0f%%: \"Resonance and filter character\" is drawn inside its room (%d lit pixels inside, %d outside)", s * 100.0f, inside, right);
        // its last letter is drawn (not cut off): lit pixels in the last 6 units of its squeezed width
        const float ww = widthOf (juce::String ("Resonance and filter character"), WeavesPanel::wordScale ("Resonance and filter character") < 1.0f
                                      ? font (11.0f).withHorizontalScale (WeavesPanel::wordScale ("Resonance and filter character")) : font (11.0f));
        CHECK (litIn (img, s, cx + ww * 0.5f - 6.0f, 252.0f, cx + ww * 0.5f - 0.5f, 268.0f, 0.25f) > 8, "scale %.0f%%: that word is drawn to its last letter", s * 100.0f);

        setReal (param (proc, "engine"), (float) longest);
        panel.refreshTexts();
        img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s);
        const float lineW = widthOf (WeavesPanel::modelLineFor (longest), font (11.0f));
        CHECK (lineW <= WeavesPanel::kModelLineRoom, "the longest model line (%s) is %.0f of %.0f units", models::kList[longest].name, lineW, WeavesPanel::kModelLineRoom);
        CHECK (litIn (img, s, WeavesPanel::kModelLineX + lineW - 6.0f, 94.0f, WeavesPanel::kModelLineX + lineW - 0.5f, 108.0f, 0.12f) > 4,
               "scale %.0f%%: the longest model line (%s) is drawn to its last letter", s * 100.0f, models::kList[longest].name);
        CHECK (litIn (img, s, WeavesPanel::kModelLineX + lineW + 3.0f, 94.0f, 660.0f, 108.0f, 0.2f) == 0,
               "scale %.0f%%: nothing is drawn after the end of the model line", s * 100.0f);
    }

    // in the drawn pixels, at 75%, 100%, 150% and 200%
    for (float s : { 0.75f, 1.0f, 1.5f, 2.0f })
    {
        PlaitsAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
        auto& panel = dynamic_cast<PlaitsEditor*> (ed.get())->getPanel();
        const auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, s);
        CHECK (img.isValid() && img.getWidth() == juce::roundToInt (panelW * s), "scale %.0f%%: the panel draws (%d wide)", s * 100.0f, img.getWidth());
        // the title's gold stays inside its area, and nothing bright sits in the gaps between the title area and the ornament lines
        int spill = 0, inside = 0;
        for (int y = (int) (10 * s); y < (int) (40 * s); ++y)
        {
            for (int x = (int) std::ceil (titleLeft * s); x < (int) (titleRight * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++inside;
            for (int x = (int) std::ceil ((ornamentLeftEnd + 1.5f) * s); x < (int) ((titleLeft - 0.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
            for (int x = (int) std::ceil ((titleRight + 0.5f) * s); x < (int) ((ornamentRightStart - 1.5f) * s); ++x)
                if (img.getPixelAt (x, y).getBrightness() > 0.6f) ++spill;
        }
        CHECK (inside > 60 && spill == 0, "scale %.0f%%: title drawn inside its area (%d lit pixels inside, %d outside)", s * 100.0f, inside, spill);
        // the title's first and last letters are drawn (not cut off)
        {
            const float tw = titleWidth();
            CHECK (litIn (img, s, titleCentre - tw * 0.5f, 10.0f, titleCentre - tw * 0.5f + 12.0f, 40.0f, 0.5f) > 6 &&
                   litIn (img, s, titleCentre + tw * 0.5f - 12.0f, 10.0f, titleCentre + tw * 0.5f, 40.0f, 0.5f) > 6,
                   "scale %.0f%%: the title's first and last letters are drawn", s * 100.0f);
        }
        // the footer is drawn to its last letter (its right end is lit, not cut off)
        {
            const float tw = widthOf (juce::String::fromUTF8 ("COMMUNITY PORT  \xc2\xb7  NOT A MUTABLE INSTRUMENTS OR RUBATO AUDIO PRODUCT"), font (11.0f, false, 1.0f));
            const float right = titleCentre + tw * 0.5f;
            const int lit = litIn (img, s, right - 9.0f, 596.0f, right - 1.0f, 612.0f, 0.12f);
            CHECK (lit > 8, "scale %.0f%%: the footer's last letter is drawn (%d lit pixels at its right end)", s * 100.0f, lit);
        }
        // nothing is drawn outside the frames (left and right of them)
        int outside = 0;
        for (int y = (int) (48 * s); y < (int) (594 * s); ++y)
        {
            for (int x = 0; x < (int) (12.0f * s); ++x)          if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
            for (int x = (int) ((float) (panelW - 12) * s); x < img.getWidth(); ++x) if (img.getPixelAt (x, y).getBrightness() > 0.35f) ++outside;
        }
        CHECK (outside == 0, "scale %.0f%%: nothing drawn outside the frames (%d lit pixels)", s * 100.0f, outside);
        // no text is cut off at the edge of its switch (lists, options, About)
        int cut = 0;
        for (auto* c : panel.getChildren())
        {
            const bool isSeg = dynamic_cast<AnmSegments*> (c) != nullptr && dynamic_cast<AnmSegments*> (c)->getKind() != AnmSegments::Kind::Pill;
            if (! isSeg || ! c->isVisible()) continue;
            const auto b = c->getBounds();
            for (int y = b.getY(); y < b.getBottom(); ++y)
                for (int dx = 1; dx <= 2; ++dx)
                    if (brightnessAt (img, s, (float) b.getRight() - (float) dx * 0.5f, (float) y) > 0.35f) ++cut;
        }
        CHECK (cut == 0, "scale %.0f%%: no switch text is cut off at its edge (%d lit pixels)", s * 100.0f, cut);
    }
}

// ------------------------------------------------------------------------------------------------ 4. drawing cost

static void testDrawingCost()
{
    for (float s : { 1.0f, 2.0f })
    {
        PlaitsAudioProcessor proc;
        std::unique_ptr<juce::AudioProcessorEditor> edBase (proc.createEditor());
        auto* ed = dynamic_cast<PlaitsEditor*> (edBase.get());
        if (ed == nullptr) { CHECK (false, "the panel opens"); return; }
        ed->getPanel().refreshTexts();
        juce::Image img (juce::Image::ARGB, juce::roundToInt (ed->getWidth() * s), juce::roundToInt (ed->getHeight() * s), true);
        juce::RectangleList<int> live;
        for (const auto& a : WeavesPanel::liveAreas())
            live.add (a.toFloat().transformedBy (juce::AffineTransform::scale (s)).getSmallestIntegerContainer());
        auto timeIt = [&] (bool liveOnly, int n)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < n; ++i)
            {
                juce::Graphics g (img);
                if (liveOnly) g.reduceClipRegion (live);
                g.addTransform (juce::AffineTransform::scale (s));
                ed->paintEntireComponent (g, true);
            }
            return std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count() / n;
        };
        auto& backdrop = ed->getPanel().getBackdrop();
        backdrop.setBufferedToImage (false);
        timeIt (false, 3);
        const double whole = timeIt (false, 20);
        backdrop.setBufferedToImage (true);
        timeIt (true, 3);
        const double tick = timeIt (true, 60);
        std::printf ("drawing at %.0f%%: live update %.2f ms, whole panel every time %.2f ms\n", s * 100.0f, tick, whole);
        CHECK (tick < 0.6 * whole, "scale %.0f%%: the live update (%.2f ms) is much lighter than drawing the whole panel (%.2f ms)", s * 100.0f, tick, whole);
        CHECK (tick < 10.0, "scale %.0f%%: the live update takes %.2f ms (limit 10 ms; 30 updates a second)", s * 100.0f, tick);
    }
}

// ------------------------------------------------------------------------------------------------ pictures of the panel

static void writeSnapshots (const juce::File& dir)
{
    dir.createDirectory();
    auto shoot = [&] (juce::AudioProcessorEditor& editor, const char* name, float scale)
    {
        if (auto* e = dynamic_cast<PlaitsEditor*> (&editor)) e->getPanel().refreshTexts();
        const auto image = editor.createComponentSnapshot (editor.getLocalBounds(), true, scale);
        juce::PNGImageFormat png;
        juce::FileOutputStream out (dir.getChildFile (name));
        out.setPosition (0);
        out.truncate();
        png.writeImageToStream (image, out);
    };
    { PlaitsAudioProcessor p; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor()); shoot (*ed, "panel-first-load-100.png", 1.0f); shoot (*ed, "panel-first-load-200.png", 2.0f); }
    {
        PlaitsAudioProcessor p; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());   // the widest names, everything switched on
        setReal (param (p, "engine"), (float) modelIndex ("VA + VCF"));
        setReal (param (p, "harmonics"), 0.71f); setReal (param (p, "timbre"), 0.33f); setReal (param (p, "morph"), 0.62f); setReal (param (p, "macro"), 0.18f);
        setReal (param (p, "transpose"), -7.0f); setReal (param (p, "fine"), 0.27f);  setReal (param (p, "pitch_snap"), 1.0f);
        setReal (param (p, "fm_amount"), -0.44f); setReal (param (p, "timbre_amount"), 0.58f); setReal (param (p, "morph_amount"), -0.83f);
        setReal (param (p, "decay"), 0.21f); setReal (param (p, "lpg_colour"), 0.9f); setReal (param (p, "envelope"), 1.0f);
        setReal (param (p, "mono_out"), 1.0f);
        shoot (*ed, "panel-long-names-everything-on-100.png", 1.0f);
    }
    {
        PlaitsAudioProcessor p; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());   // the longest model line
        int longest = 0; float widest = 0.0f;
        for (int m = 0; m < models::kCount; ++m)
        {
            const float tw = AnmStyle::widthOf (WeavesPanel::modelLineFor (m), AnmStyle::font (11.0f));
            if (tw > widest) { widest = tw; longest = m; }
        }
        setReal (param (p, "engine"), (float) longest);
        setReal (param (p, "envelope"), 2.0f);
        shoot (*ed, "panel-longest-model-line-drone-100.png", 1.0f);
    }
    {
        PlaitsAudioProcessor p; std::unique_ptr<juce::AudioProcessorEditor> ed (p.createEditor());   // 75%
        dynamic_cast<PlaitsEditor*> (ed.get())->applyZoom (0);
        shoot (*ed, "panel-75.png", 0.75f);
    }
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    juce::File goldenDir (WEAVES_GOLDEN_DIR);
    for (int i = 1; i < argc; ++i)
    {
        if (juce::String (argv[i]) == "--write-golden") { writeGoldenFiles (goldenDir); return 0; }
        if (juce::String (argv[i]) == "--snapshot" && i + 1 < argc) { writeSnapshots (juce::File (argv[i + 1])); return 0; }
    }

    testControlList (goldenDir);
    testSavedProjects (goldenDir);
    testPanel();
    testDrawingCost();

    std::printf ("plugin checks: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
