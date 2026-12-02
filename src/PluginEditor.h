// The Weaves Extended panel (the plug-in was called Unofficial Plaits Extended until version 0.3.0). Laid out at 680 x 622
// units in the "gold sections" look of the Anamnesis plugin and scaled to the window by the Zoom menu (75% to 200%).
// Only the look changed in 0.3.0: the controls are the same parameters as before, in the same order, with the same
// ranges. The Zoom menu is not a control; its choice is saved with the project (a project without it opens at 100%).
//
// Drawing is split in two so the panel stays light to draw:
//   - the fixed artwork (frames, titles, labels, knob arcs, the flow lines) is a child component drawn once into a
//     stored picture (redrawn only when the window opens or the zoom changes);
//   - 30 times a second only the live areas are redrawn, and only when their text changed: the model line, the value
//     texts under the knobs and the model's own names for the four sound knobs.

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <vector>
#include "PluginProcessor.h"
#include "Controls.h"

// A text on the panel and the room it has (panel units, x only), for the check program.
struct WeavesFitItem
{
    juce::String what, text;
    juce::Font font;
    float x0, x1;
};

// Where a knob sits (panel units) and what it is, for the panel and the check program.
struct WeavesKnobSpec { const char* id; const char* label; float x, y; };

class WeavesPanel : public juce::Component, private juce::Timer
{
public:
    explicit WeavesPanel (PlaitsAudioProcessor&);
    ~WeavesPanel() override;

    void paintOverChildren (juce::Graphics&) override;

    std::function<void (int)> onZoomChosen;
    juce::ComboBox& getZoomMenu() { return zoomMenu; }

    // ---- for the check program ----
    juce::Component& getBackdrop() { return backdrop; }
    static juce::Array<juce::Rectangle<int>> liveAreas();       // the areas redrawn 30 times a second (panel units)
    static std::vector<WeavesFitItem> fitItems();                // every text and the room it has (all 95 models included)
    static constexpr int kNumKnobs = 11;
    static const WeavesKnobSpec& knobSpec (int i);
    const juce::String& getValueText (int i) const { return values[(size_t) i]; }
    const juce::String& getModelLine() const { return modelLine; }
    const juce::String& getWordText (int i) const { return words[(size_t) i]; }
    void refreshTexts() { updateTexts(); }                       // what the 30-times-a-second timer does, without repainting
    // The model's own name for a sound knob is squeezed to fit; this is the factor (1 = not squeezed).
    static float wordScale (const juce::String&);
    static constexpr float kWordRoom = 150.0f;
    static constexpr float kModelLineX = 30.0f, kModelLineRoom = 620.0f;
    static juce::String modelLineFor (int model);
    static juce::String valueTextFor (int knob, double v, int snapMode, float fine);

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (WeavesPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        WeavesPanel& owner;
    };

    void timerCallback() override;
    void updateTexts();
    void paintBackdrop (juce::Graphics&);

    PlaitsAudioProcessor& proc;
    AnmLookAndFeel lnf;
    Backdrop backdrop { *this };
    std::vector<std::unique_ptr<AnmKnob>> knobs;
    std::vector<std::unique_ptr<AnmSegments>> segments;
    juce::ComboBox engineBox, zoomMenu;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> engineAtt;
    std::unique_ptr<AnmButton> aboutButton;

    std::array<juce::String, (size_t) kNumKnobs> values;
    std::array<juce::String, 4> words;
    juce::String modelLine;
};

class PlaitsEditor : public juce::AudioProcessorEditor
{
public:
    explicit PlaitsEditor (PlaitsAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    WeavesPanel& getPanel() { return panel; }
    void applyZoom (int zoomIndex);

private:
    PlaitsAudioProcessor& proc;
    WeavesPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlaitsEditor)
};
