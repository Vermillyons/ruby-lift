#pragma once
#include "PluginProcessor.h"

struct Look : juce::LookAndFeel_V4
{
    Look();
    juce::Font text (float px, bool bold = false) const; juce::Font title (float px) const;
    juce::Font getPopupMenuFont() override { return text (16.0f); }
    juce::Typeface::Ptr medium, semi, tenor;
};
struct Panel;

// Turned-metal knob face, painted once and reused at every size and angle.
struct KnobArt { void make (float pixels); void draw (juce::Graphics&, juce::Point<float> centre, float diameter, float degrees) const; void flat (juce::Graphics&, juce::Point<float> centre, float radius) const; juce::Image face, edge; };

/** A knob for one parameter: drag, Shift for fine moves, wheel, arrow keys, double-click to type, Alt-click to reset. */
struct Knob : juce::Component, juce::SettableTooltipClient
{
    Knob (Panel&, const juce::String& id, const juce::String& label, juce::Colour, float scale, int dots, float dotSize, int width);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override; void mouseDrag (const juce::MouseEvent&) override; void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override; void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override; void focusGained (FocusChangeType) override { repaint(); } void focusLost (FocusChangeType) override { repaint(); }
    std::unique_ptr<juce::AccessibilityHandler> createAccessibilityHandler() override;
    float position() const { return param.convertTo0to1 (value); } void nudge (float by); void put (float at);
    Panel& panel; juce::String id, label; juce::Colour colour; float scale; int dots; float dotSize; juce::RangedAudioParameter& param; juce::ParameterAttachment attach;
    float value = 0, from = 0, zero = 0; int lastY = 0; bool dragging = false; std::unique_ptr<juce::TextEditor> entry;
};
/** Lamps, keys and glass buttons. */
struct Push : juce::Button
{
    enum Kind { lamp, key, power, glass, name, left, right };
    Push (Panel&, const juce::String& text, Kind); void paintButton (juce::Graphics&, bool, bool) override;
    Panel& panel; Kind kind; juce::Path icon; bool lit = false;
};
/** One module: a metal plate that moves when the order changes. */
struct Plate : juce::Component { Plate (Panel& p, int k, const juce::String& n, const juce::String& power); void paint (juce::Graphics&) override; void drawContent (juce::Graphics&, float mid); Panel& panel; int kind; Push lamp; float shade = -1; };
/** Everything that moves inside the glass. */
struct Screen : juce::Component { explicit Screen (Panel& p) : panel (p) { setInterceptsMouseClicks (false, false); setTitle ("Meters"); } void paint (juce::Graphics&) override; void refresh(); Panel& panel; std::array<float, 4> bar {}; float needle = 0, inPeak = -60, outPeak = -60, average = -60, cutHeld = 0; int inAge = 0, outAge = 0, cutAge = 0, at = 0; std::array<std::pair<float, float>, 136> story {}; };

struct Panel : juce::Component
{
    explicit Panel (RLProcessor&); ~Panel() override;
    void paint (juce::Graphics&) override; void refresh(); void arrange(); void presetMenu(); void flip (const juce::String& id); void choose (const juce::String& id, int value);
    RLProcessor& proc; const bool master; Look look; juce::Image backdrop, metal; float backdropScale = 0; KnobArt art; float artScale = 0;
    std::vector<std::unique_ptr<Knob>> knobs; std::vector<std::unique_ptr<Push>> keys; std::vector<std::unique_ptr<Plate>> plates;
    Screen screen; Push zero, prev, next, preset, undo, redo, a, b, power; int shownOrder = -1; bool shownAdvanced = false; int shownVoice = -1, shownClip = -1; float shownEq[4] {}; double shownDelay = -1;
    std::unique_ptr<juce::FileChooser> chooser;
};
class RLEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RLEditor (RLProcessor&); ~RLEditor() override { stopTimer(); }
    void resized() override; void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff161518)); }
    void refresh() { panel.refresh(); }
    Panel panel;
private:
    void timerCallback() override { panel.refresh(); }
    RLProcessor& proc; juce::TooltipWindow tips { this, 900 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RLEditor)
};
