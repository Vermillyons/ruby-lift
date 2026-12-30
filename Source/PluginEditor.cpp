#include "PluginEditor.h"
#include "BinaryData.h"
using namespace juce;
namespace
{
constexpr int W = 1360, H = 950; constexpr float pif = MathConstants<float>::pi;
const Colour ink (0xfff1e8d9), warm (0xfffff1dc), ruby (0xffff4668), rose (0xffff6f8a), glassText (0xffcfc8bc), soft (0xffd8d0c2), offDot (0xff55525a);
const char* const moduleName[4] { "Saturator", "EQ", "Compressor", "Clipper" }; const char* const moduleId[4] { "saton", "eqon", "compon", "clipon" }; const int plateWidth[4] { 224, 300, 396, 308 };
const char* const voiceNote[4] { "Slow and full. For vocals, synths and bass.", "Gentle, holds a mix or a bus together.", "Quick, takes hold of drums and percussion.", "Low threshold, fast release. Loud and forward." };
const char* const voiceFacts[4] { "Attack 12 ms, release 220 ms, ratio 2.2:1 and up", "Attack 30 ms, release 120 ms, ratio 2:1", "Attack 1.5 ms, release 55 ms, ratio 4:1", "Attack 6 ms, release 40 ms, ratio 2:1" };
const char* const clipNote[5] { "Rounds off the last few peaks.", "Bends early and gradually.", "Clean up to the ceiling, then flat.", "Pushes the hits hardest.", "Keeps the front of each hit clearer." };
Point<float> polar (Point<float> c, float r, float deg) { const auto t = deg * pif / 180.0f; return { c.x + r * std::sin (t), c.y - r * std::cos (t) }; }
void disc (Graphics& g, Point<float> c, float r) { g.fillEllipse (Rectangle<float> (2 * r, 2 * r).withCentre (c)); }
void write (Graphics& g, const String& s, float x, float baseline, const Font& f, Justification j = Justification::centred, float w = 400)
{ g.setFont (f); const float left = j == Justification::left ? x : j == Justification::right ? x - w : x - w * 0.5f; g.drawText (s, Rectangle<float> (left, baseline - f.getAscent(), w, f.getHeight()), j.getOnlyHorizontalFlags() | Justification::top, false); }
void engrave (Graphics& g, const String& s, float x, float y, const Font& f, Colour c = ink, Justification j = Justification::centred, float w = 400)
{ g.setColour (Colours::black.withAlpha (0.7f * c.getFloatAlpha())); write (g, s, x, y - 1, f, j, w); g.setColour (c); write (g, s, x, y, f, j, w); }
void glow (Graphics& g, Point<float> c, float r, Colour col, float alpha) { g.setGradientFill (ColourGradient (col.withAlpha (alpha), c.x, c.y, col.withAlpha (0.0f), c.x + r, c.y, true)); disc (g, c, r); }
void lampDot (Graphics& g, Point<float> c, Colour col, bool on) { if (on) glow (g, c, 13, col, 0.75f); g.setColour (on ? col : offDot); disc (g, c, 4.5f); if (on) { g.setColour (Colours::white.withAlpha (0.55f)); g.fillEllipse (c.x - 2.2f, c.y - 3.2f, 4.4f, 2.6f); } }
String pretty (String s) { return s.replaceCharacter ('-', (juce_wchar) 0x2212); }
void focusRing (Graphics& g, const Component& c, float r = 8) { if (c.hasKeyboardFocus (false) && ! c.isMouseOverOrDragging()) { g.setColour (ruby.withAlpha (0.9f)); g.drawRoundedRectangle (c.getLocalBounds().toFloat().reduced (1.5f), r, 1.5f); } }
struct ValueRole : AccessibilityValueInterface
{
    ValueRole (RangedAudioParameter& p, std::function<void (float)> f) : param (p), setter (std::move (f)) {}
    bool isReadOnly() const override { return false; } double getCurrentValue() const override { return param.convertFrom0to1 (param.getValue()); } String getCurrentValueAsString() const override { return param.getCurrentValueAsText(); }
    void setValue (double v) override { setter ((float) v); } void setValueAsString (const String& s) override { setter (param.convertFrom0to1 (param.getValueForText (s))); }
    AccessibleValueRange getRange() const override { const auto r = param.getNormalisableRange(); return { { r.start, r.end }, jmax (0.01, (double) r.interval) }; }
    RangedAudioParameter& param; std::function<void (float)> setter;
};
}

Look::Look()
{
    medium = Typeface::createSystemTypefaceFor (BinaryData::Barlow_500Medium_ttf, BinaryData::Barlow_500Medium_ttfSize); semi = Typeface::createSystemTypefaceFor (BinaryData::Barlow_600SemiBold_ttf, BinaryData::Barlow_600SemiBold_ttfSize);
    tenor = Typeface::createSystemTypefaceFor (BinaryData::TenorSans_400Regular_ttf, BinaryData::TenorSans_400Regular_ttfSize);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1b1a1c)); setColour (PopupMenu::textColourId, Colour (0xfff5f0e8)); setColour (PopupMenu::headerTextColourId, glassText);
    setColour (PopupMenu::highlightedBackgroundColourId, Colour (0xff39363a)); setColour (PopupMenu::highlightedTextColourId, Colours::white);
    setColour (TooltipWindow::backgroundColourId, Colour (0xff1b1a1c)); setColour (TooltipWindow::textColourId, ink); setColour (TooltipWindow::outlineColourId, Colour (0xff403d40));
    setColour (TextEditor::backgroundColourId, Colour (0xff0c0b0d)); setColour (TextEditor::textColourId, warm); setColour (TextEditor::outlineColourId, ruby); setColour (TextEditor::focusedOutlineColourId, ruby); setColour (TextEditor::highlightColourId, ruby.withAlpha (0.4f)); setColour (CaretComponent::caretColourId, ruby);
}
Font Look::text (float px, bool bold) const { return Font (FontOptions().withTypeface (bold ? semi : medium).withPointHeight (px)); }
Font Look::title (float px) const { return Font (FontOptions().withTypeface (tenor).withPointHeight (px)); }


//============================================================================== knob face
void KnobArt::make (float pixels)
{
    const int n = jmax (64, roundToInt (116 * 0.86f * pixels * 1.5f)); constexpr int ridges = 72;
    face = Image (Image::ARGB, n, n, true); edge = Image (Image::ARGB, n, n, true);
    static const Colour metal[] { Colour (0xffb9a98d), Colour (0xfffff5e0), Colour (0xffc2b296), Colour (0xff8d7e66), Colour (0xffd9cab0), Colour (0xfffffaf0), Colour (0xffbcac90), Colour (0xff94856d), Colour (0xffb9a98d) };
    Random rnd (3); std::vector<float> groove ((size_t) n + 1); for (auto& v : groove) v = 0.965f + 0.07f * rnd.nextFloat(); // fine lathe marks
    Image::BitmapData f (face, Image::BitmapData::writeOnly), e (edge, Image::BitmapData::writeOnly);
    for (int y = 0; y < n; ++y) for (int x = 0; x < n; ++x)
    {
        const float dx = (float) x + 0.5f - (float) n * 0.5f, dy = (float) y + 0.5f - (float) n * 0.5f; float a = std::atan2 (dx, -dy) / (2 * pif); if (a < 0) a += 1;
        const float q = std::fmod (a + 1 - 20.0f / 360.0f, 1.0f) * 8; const int k = jmin (7, (int) q); const auto c = metal[k].interpolatedWith (metal[k + 1], q - (float) k); const float m = groove[(size_t) jmin (n, (int) std::sqrt (dx * dx + dy * dy))];
        f.setPixelColour (x, y, Colour::fromFloatRGBA (jmin (1.0f, c.getFloatRed() * m), jmin (1.0f, c.getFloatGreen() * m), jmin (1.0f, c.getFloatBlue() * m), 1));
        e.setPixelColour (x, y, Colour (0xff4d4436).interpolatedWith (Colour (0xffdccdb1), 0.5f + 0.5f * std::tanh (3 * std::sin (2 * pif * a * (float) ridges))));
    }
}
static void spin (Graphics& g, const Image& im, Point<float> c, float size, float r, float turn) { g.setFillType (FillType (im, AffineTransform::translation ((float) -im.getWidth() * 0.5f, (float) -im.getHeight() * 0.5f).scaled (size / (float) im.getWidth()).rotated (turn * pif / 180).translated (c))); disc (g, c, r); }
void KnobArt::flat (Graphics& g, Point<float> c, float r) const { spin (g, face, c, 2 * r + 2, r, 0); }
void KnobArt::draw (Graphics& g, Point<float> c, float d, float deg) const
{
    const float R = d * 0.5f, k = d / 116, in = 7 * k, top = R - 10 * k; g.setImageResamplingQuality (Graphics::highResamplingQuality);
    { const Point<float> sc (c.x + 2, c.y + R * 0.24f); ColourGradient sh (Colours::black.withAlpha (0.75f), sc.x, sc.y, Colours::transparentBlack, sc.x + R * 1.28f, sc.y, true); sh.addColour (0.72, Colours::black.withAlpha (0.5f)); g.setGradientFill (sh); disc (g, sc, R * 1.28f); }
    spin (g, edge, c, d, R, deg);
    { ColourGradient sh (Colours::white.withAlpha (0.3f), c.x, c.y - R, Colours::black.withAlpha (0.55f), c.x, c.y + R, false); sh.addColour (0.4, Colours::transparentWhite); g.setGradientFill (sh); disc (g, c, R); }
    g.setGradientFill (ColourGradient (Colour (0xfffff6e3), c.x, c.y - R, Colour (0xff6f6351), c.x, c.y + R, false)); disc (g, c, R - in);
    spin (g, face, c, d, top, 0);
    { ColourGradient v (Colours::transparentBlack, c.x, c.y, Colours::black.withAlpha (0.22f), c.x + top, c.y, true); v.addColour (0.8, Colours::transparentBlack); g.setGradientFill (v); disc (g, c, top); }
    const float w = jmax (2.6f, 6 * k); Path p; p.addRoundedRectangle (-w * 0.5f, -top + 5 * k, w, 27 * k, w * 0.5f); const auto at = AffineTransform::rotation (deg * pif / 180).translated (c);
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (1.4f), at); g.setColour (Colour (0xffc3123a)); g.fillPath (p, at);
}

//============================================================================== knob
Knob::Knob (Panel& p, const String& i, const String& l, Colour c, float s, int n, float r, int w) : panel (p), id (i), label (l), colour (c), scale (s), dots (n), dotSize (r), param (*p.proc.params.getParameter (i)), attach (param, [this] (float v) { value = v; repaint(); })
{
    zero = StringArray { "in", "out", "side", "dr", "chr" }.contains (id) ? param.convertTo0to1 (0) : id == "thr" || id == "ce" ? 1.0f : 0.0f; setSize (w, roundToInt (158 * s) + 44);
    setTitle (param.getName (40)); setTooltip ("Double-click to type a value. Alt-click to reset."); setWantsKeyboardFocus (true); setMouseCursor (MouseCursor::UpDownResizeCursor); attach.sendInitialUpdate();
}
void Knob::paint (Graphics& g)
{
    const float q = position(), mid = (float) getWidth() * 0.5f, base = std::round (158 * scale); const Point<float> c (mid, 90 * scale); auto& lk = panel.look;
    for (int i = 0; i < dots; ++i)
    {
        const float x = (float) i / (float) (dots - 1), half = 0.5f / (float) (dots - 1); const bool lit = std::abs (q - zero) > 0.004f && x >= jmin (q, zero) - half && x <= jmax (q, zero) + half, hub = std::abs (x - zero) < 0.6f * half; const float r = dotSize * scale;
        const auto pt = polar (c, 76 * scale, -135 + 270 * x); if (lit) glow (g, pt, r * 3.2f, colour, 0.5f); g.setColour (lit ? colour : hub ? Colour (0xffe9dfcd) : offDot); disc (g, pt, lit || hub ? r : r * 0.72f);
    }
    panel.art.draw (g, c, 116 * scale, -135 + 270 * q);
    engrave (g, pretty (param.getCurrentValueAsText()), mid, base + 18, lk.text (19, true), ink, Justification::centred, (float) getWidth() + 30); engrave (g, label, mid, base + 39, lk.title (16), ink, Justification::centred, (float) getWidth() + 30); focusRing (g, *this);
}
void Knob::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    if (e.mods.isAltDown()) { panel.proc.remember (id); attach.setValueAsCompleteGesture (param.convertFrom0to1 (param.getDefaultValue())); return; }
    from = position(); lastY = e.y; dragging = false;
}
void Knob::mouseDrag (const MouseEvent& e)
{
    if (e.mods.isAltDown() || e.mods.isPopupMenu()) return;
    if (! dragging) { if (std::abs (e.getDistanceFromDragStartY()) < 2) return; dragging = true; panel.proc.remember (id); attach.beginGesture(); }
    from = jlimit (0.0f, 1.0f, from + (float) (lastY - e.y) / (e.mods.isShiftDown() ? 1000.0f : 200.0f)); lastY = e.y; attach.setValueAsPartOfGesture (param.convertFrom0to1 (from));
}
void Knob::mouseUp (const MouseEvent&) { if (dragging) attach.endGesture(); dragging = false; }
void Knob::put (float at) { panel.proc.remember (id); attach.setValueAsCompleteGesture (param.convertFrom0to1 (jlimit (0.0f, 1.0f, at))); }
void Knob::nudge (float by) { panel.proc.remember (id, true); const float step = param.getNormalisableRange().interval / jmax (0.001f, param.getNormalisableRange().getRange().getLength()); attach.setValueAsCompleteGesture (param.convertFrom0to1 (jlimit (0.0f, 1.0f, position() + (by < 0 ? jmin (by, -step) : jmax (by, step))))); }
void Knob::mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& w) { if (w.deltaY != 0) nudge ((w.deltaY * (w.isReversed ? -1.0f : 1.0f) > 0 ? 1.0f : -1.0f) / (e.mods.isShiftDown() ? 240.0f : 60.0f)); }
bool Knob::keyPressed (const KeyPress& k)
{
    const float s = 1.0f / 120; if (k == KeyPress::upKey || k == KeyPress::rightKey) { nudge (s); return true; } if (k == KeyPress::downKey || k == KeyPress::leftKey) { nudge (-s); return true; }
    if (k == KeyPress::returnKey) { mouseDoubleClick (MouseEvent (Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, this, this, {}, {}, {}, 1, false)); return true; } return false;
}
void Knob::mouseDoubleClick (const MouseEvent&)
{
    entry = std::make_unique<TextEditor>(); entry->setLookAndFeel (&panel.look); addAndMakeVisible (*entry); entry->setFont (panel.look.text (17, true)); entry->setJustification (Justification::centred);
    entry->setBounds (Rectangle<int> (jmin (92, getWidth()), 26).withCentre ({ getWidth() / 2, roundToInt (158 * scale) + 12 })); entry->setText (id == "chr" ? param.getCurrentValueAsText() : param.getCurrentValueAsText().retainCharacters ("0123456789.-+").trimCharactersAtEnd (":").upToFirstOccurrenceOf (":", false, false), false); if (id == "ra") entry->setText (param.getCurrentValueAsText().upToFirstOccurrenceOf (":", false, false), false); entry->selectAll(); entry->grabKeyboardFocus();
    auto finish = [this] (bool keep) { if (entry == nullptr) return; const auto t = entry->getText(); auto gone = std::shared_ptr<TextEditor> (entry.release()); gone->setVisible (false); gone->onFocusLost = nullptr; MessageManager::callAsync ([gone] { gone->setLookAndFeel (nullptr); });
        if (keep && t.containsAnyOf ("0123456789")) { panel.proc.remember (id); attach.setValueAsCompleteGesture (param.convertFrom0to1 (param.getValueForText (t))); } };
    entry->onReturnKey = [finish] { finish (true); }; entry->onFocusLost = [finish] { finish (true); }; entry->onEscapeKey = [finish] { finish (false); };
}
std::unique_ptr<AccessibilityHandler> Knob::createAccessibilityHandler() { return std::make_unique<AccessibilityHandler> (*this, AccessibilityRole::slider, AccessibilityActions(), AccessibilityHandler::Interfaces { std::make_unique<ValueRole> (param, [this] (float v) { panel.proc.remember (id); attach.setValueAsCompleteGesture (v); }) }); }


//============================================================================== buttons
Push::Push (Panel& p, const String& t, Kind k) : Button (t), panel (p), kind (k) { setWantsKeyboardFocus (true); setMouseCursor (MouseCursor::PointingHandCursor); setTitle (t); }
void Push::paintButton (Graphics& g, bool over, bool)
{
    auto& lk = panel.look; const auto r = getLocalBounds().toFloat(); const auto c = r.getCentre(); const float a = isEnabled() ? 1.0f : 0.4f; const auto t = getButtonText();
    if (over && isEnabled() && kind >= glass) { g.setColour (Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, kind >= left ? r.getHeight() * 0.5f : 8.0f); }
    if (kind == glass) { g.setColour ((lit ? rose : glassText).withMultipliedAlpha (a)); write (g, t, c.x, c.y + 5.3f, lk.text (15), Justification::centred, r.getWidth()); }
    else if (kind == name) { g.setColour (Colour (0xfff5f0e8)); write (g, t, c.x, c.y + 7, lk.title (20), Justification::centred, r.getWidth()); }
    else if (kind == left || kind == right) { const float d = kind == left ? 1.0f : -1.0f; Path p; p.startNewSubPath (c.x + 3 * d, c.y - 6); p.lineTo (c.x - 3 * d, c.y); p.lineTo (c.x + 3 * d, c.y + 6); g.setColour (glassText); g.strokePath (p, { 1.4f, PathStrokeType::curved, PathStrokeType::rounded }); }
    else if (kind == lamp) { const auto f = lk.title (19); const float w = GlyphArrangement::getStringWidth (f, t), x = c.x - (w + 21) * 0.5f; lampDot (g, { x + 5, c.y }, ruby, lit); engrave (g, t, x + 21, c.y + 6.5f, f, ink, Justification::left, 200); }
    else if (kind == power)
    {
        const Point<float> k (r.getRight() - 24, c.y); engrave (g, t, k.x - 34, c.y + 6, lk.title (16), ink, Justification::right, 100); glow (g, { k.x, k.y + 5 }, 27, Colours::black, 0.7f);
        g.setGradientFill (ColourGradient (Colour (0xfffff6e3), k.x, k.y - 20, Colour (0xff6f6351), k.x, k.y + 20, false)); disc (g, k, 20); panel.art.flat (g, k, 17); if (lit) glow (g, k, 19, ruby, 0.8f); g.setColour (lit ? ruby : Colour (0xff2a1017)); disc (g, k, 8); if (lit) { g.setColour (Colours::white.withAlpha (0.5f)); g.fillEllipse (k.x - 4, k.y - 6, 8, 4.5f); }
    }
    else if (kind == key)
    {
        const auto k = r.reduced (0.5f, 0); g.setGradientFill (lit ? ColourGradient (Colour (0xff232225), 0, k.getY(), Colour (0xff313034), 0, k.getBottom(), false) : ColourGradient (Colour (over ? 0xff56545a : 0xff4b494e), 0, k.getY(), Colour (0xff2d2c2f), 0, k.getBottom(), false)); g.fillRoundedRectangle (k, 7);
        g.setColour (lit ? Colours::black.withAlpha (0.4f) : Colours::white.withAlpha (0.26f)); g.drawLine (k.getX() + 7, k.getY() + 0.7f, k.getRight() - 7, k.getY() + 0.7f, 1);
        if (lit) for (int i = 5; i > 0; --i) { g.setColour (ruby.withAlpha (0.09f)); g.fillRoundedRectangle (Rectangle<float> (14, 3).withCentre ({ c.x, 7.5f }).expanded ((float) i * 1.7f), 2 + (float) i * 1.7f); }
        g.setColour (lit ? ruby : Colour (0xff1a191b)); g.fillRoundedRectangle (Rectangle<float> (14, 3).withCentre ({ c.x, 7.5f }), 1.5f); g.setColour (ink);
        if (icon.isEmpty()) write (g, t, c.x, 30, lk.text (14, true), Justification::centred, r.getWidth()); else g.strokePath (icon, { 2, PathStrokeType::curved, PathStrokeType::rounded }, AffineTransform::translation (c.x - 20, 11));
    }
    focusRing (g, *this);
}

//============================================================================== module plates
Plate::Plate (Panel& p, int k, const String& n, const String& id) : panel (p), kind (k), lamp (p, n, Push::lamp) { setSize (plateWidth[k], 396); addAndMakeVisible (lamp); lamp.setBounds (30, 0, plateWidth[k] - 60, 46); lamp.setComponentID (id); lamp.setTitle (n + " on or off"); lamp.onClick = [this, id] { panel.flip (id); }; }
void Plate::paint (Graphics& g)
{
    const auto r = getLocalBounds().toFloat(); const float w = r.getWidth(), mid = w * 0.5f; ColourGradient face (Colour (0xff454348), mid + 30, 0, Colour (0xff1d1c1f), mid - 25, r.getHeight(), false); face.addColour (0.46, Colour (0xff2b2a2e)); g.setGradientFill (face); g.fillRoundedRectangle (r, 7);
    { Graphics::ScopedSaveState s (g); Path clip; clip.addRoundedRectangle (r, 7); g.reduceClipRegion (clip); g.drawImage (panel.metal, Rectangle<float> (0, 0, 640, 475)); }
    g.setColour (Colour (0x73fff6e4)); g.drawLine (6, 0.6f, w - 6, 0.6f, 1.2f); g.setColour (Colours::white.withAlpha (0.08f)); g.drawLine (0.5f, 6, 0.5f, r.getHeight() - 6, 1);
    for (float x : { 14.5f, w - 14.5f }) for (float y : { 14.5f, r.getHeight() - 14.5f }) { g.setColour (Colours::black.withAlpha (0.8f)); disc (g, { x, y + 1 }, 6.2f); g.setGradientFill (ColourGradient (Colour (0xffd9cab0), x - 3, y - 5, Colour (0xff6f6351), x + 3, y + 5, false)); disc (g, { x, y }, 5.5f); Path slot; slot.addRoundedRectangle (-2.0f, -2.0f, 4.0f, 4.0f, 1.0f); g.setColour (Colour (0xff1a191b)); g.fillPath (slot, AffineTransform::rotation (0.52f).translated (x, y)); }
    if (! lamp.lit) g.beginTransparencyLayer (0.4f);
    drawContent (g, mid); if (! lamp.lit) g.endTransparencyLayer();
}
void Plate::drawContent (Graphics& g, float mid)
{
    auto& lk = panel.look; auto& pr = panel.proc; auto tray = [&] (float x, float y, float tw) { g.setColour (Colours::white.withAlpha (0.16f)); g.fillRoundedRectangle (x, y + 1, tw, 46, 9); g.setColour (Colour (0xff0f0e10)); g.fillRoundedRectangle (x, y, tw, 46, 9); };
    if (kind == 1)
    {
        tray (12, 240, 129); tray (159, 240, 129); const Rectangle<float> box (24, 300, 252, 84); g.setColour (Colours::white.withAlpha (0.14f)); g.fillRoundedRectangle (box.expanded (1).translated (0, 1), 9); g.setColour (Colours::black); g.fillRoundedRectangle (box.expanded (1), 9); ColourGradient gl (Colour (0xff1c1b1e), 140, 300, Colour (0xff08080a), 155, 384, false); gl.addColour (0.4, Colour (0xff08080a)); g.setGradientFill (gl); g.fillRoundedRectangle (box, 8);
        Path line; const auto s = pr.settings(); for (int i = 0; i <= 126; ++i) { const double f = 20 * std::pow (1000.0, i / 126.0), d = rl::shelfDb (f, rl::lowCurves[(size_t) s.lowCurve], s.lowDb, true) + rl::shelfDb (f, rl::highCurves[(size_t) s.highCurve], s.highDb, false); const float x = 24 + (float) i * 2, y = 300 + 68 - (float) d * 12.5f; if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y); }
        Graphics::ScopedSaveState keep (g); Path clip; clip.addRoundedRectangle (box, 8); g.reduceClipRegion (clip); g.setColour (Colours::white.withAlpha (0.2f)); g.fillRect (24.0f, 367.5f, 252.0f, 1.0f); Path fill (line); fill.lineTo (276, 368); fill.lineTo (24, 368); fill.closeSubPath(); g.setColour (ruby.withAlpha (0.22f)); g.fillPath (fill); g.setColour (Colour (0xfffff6ea)); g.strokePath (line, { 2, PathStrokeType::curved, PathStrokeType::rounded });
    }
    else if (kind == 2)
    {
        tray (18.5f, 236, 255); tray (285.5f, 236, 92); const int v = roundToInt (pr.value ("vo"));
        if (pr.value ("adv") < 0.5f) { g.setColour (soft); write (g, voiceNote[v], mid, 319, lk.text (16), Justification::centred, 380); g.setColour (Colour (0xffb5ada0)); write (g, voiceFacts[v], mid, 342, lk.text (16), Justification::centred, 380); }
    }
    else if (kind == 3) { const float tw = panel.master ? 278.0f : 223.0f; tray (mid - tw * 0.5f, 240, tw); g.setColour (soft); write (g, clipNote[jlimit (0, 4, roundToInt (pr.value ("cm")))], mid, 317, lk.text (16), Justification::centred, 300); tray (mid - 50, 334, 100); }
}

//============================================================================== glass
static float gaugeAngle (float g) { return 42 - 84 * std::pow (jlimit (0.0f, 20.0f, g) / 20, 0.6f); }
void Screen::refresh()
{
    auto& p = panel.proc; auto dB = [] (float v) { return Decibels::gainToDecibels (v, -60.0f); }; std::array<float, 4> now; for (size_t i = 0; i < 4; ++i) { now[i] = dB (p.peaks[i].exchange (0)); bar[i] += (now[i] - bar[i]) * (now[i] > bar[i] ? 0.85f : 0.22f); }
    const float in = jmax (now[0], now[1]), out = jmax (now[2], now[3]), gr = p.reduction.exchange (0), cut = p.clipped.exchange (0); if (++inAge > 45 || in > inPeak) { inPeak = in; inAge = 0; } if (++outAge > 45 || out > outPeak) { outPeak = out; outAge = 0; } if (++cutAge > 21 || cut > cutHeld) { cutHeld = cut; cutAge = 0; }
    needle += (gr - needle) * 0.4f; average += (jmax (-60.0f, p.meters.outputDb.load()) - average) * 0.08f; story[(size_t) at] = { out, cut }; at = (at + 1) % (int) story.size(); repaint();
}
void Screen::paint (Graphics& g)
{
    auto& lk = panel.look; const bool m = panel.master; const float range = m ? 33.0f : 51.0f, floor = m ? 30.0f : 48.0f; auto num = [] (float v) { return pretty (String (std::abs (v) < 0.05f ? 0.0f : v, 1)); };
    auto caption = [&] (float x, float y, const String& t, const String& v) { const auto f1 = lk.title (16), f2 = lk.text (16, true); const float w1 = GlyphArrangement::getStringWidth (f1, t + " "), w2 = 58, x0 = x - (w1 + w2) * 0.5f; g.setColour (soft); write (g, t, x0, y, f1, Justification::left, 160); g.setColour (Colour (0xfffff6ea)); write (g, v, x0 + w1 + 2, y, f2, Justification::left, 80); };
    auto meter = [&] (float x, size_t first)
    {
        for (int c = 0; c < 2; ++c) { const int on = roundToInt (jlimit (0.0f, 1.0f, (bar[first + (size_t) c] + floor) / range) * 30); for (int i = 0; i < 30; ++i) { const float q = ((float) i + 0.5f) / 30; g.setColour (i >= on ? Colour (0xff242226) : q > 0.93f ? ruby : Colour (0xff8f8674).interpolatedWith (Colour (0xfff5e9d6), jmin (1.0f, q / 0.8f))); g.fillRect (x + 38 + (float) c * 20, 262.5f - (float) i * 5, 16.0f, 3.5f); } }
        g.setColour (glassText); auto mark = [&] (float v) { write (g, pretty (String (roundToInt (v))), x + 31, 266 - (v + floor) / range * 150 + 4.5f, lk.text (13), Justification::right, 40); }; if (m) for (float v : { 0.f, -3.f, -6.f, -12.f, -18.f, -24.f, -30.f }) mark (v); else for (float v : { 0.f, -6.f, -12.f, -24.f, -36.f, -48.f }) mark (v);
    };
    meter (89, 0); caption (131, 304, "Input", num (jmax (-60.0f, inPeak)) + " dB"); meter (1167, 2);
    if (m) { caption (1209, 295, "Output peak", num (jmax (-60.0f, outPeak))); caption (1209, 316, "Average", num (average)); } else caption (1209, 304, "Output", num (jmax (-60.0f, outPeak)) + " dB");
    const Point<float> hub (371, 298); auto arc = [&] (float a, float b) { Path p; p.addCentredArc (hub.x, hub.y, 152, 152, 0, gaugeAngle (a) * pif / 180, gaugeAngle (b) * pif / 180, true); return p; };
    g.setColour (Colour (0xd9f5e9d6)); g.strokePath (arc (20, 0), PathStrokeType (1.3f)); g.setColour (ruby); g.strokePath (arc (20, 10), PathStrokeType (3.6f)); g.setColour (Colour (0xfff5e9d6));
    for (int v : { 0, 1, 2, 4, 6, 10, 15, 20 }) { const float a = gaugeAngle ((float) v); g.drawLine ({ polar (hub, 152, a), polar (hub, 161, a) }, 1.5f); const auto t = polar (hub, 173, a); write (g, String (v), t.x, t.y + 5, lk.text (14), Justification::centred, 40); }
    { const float a = gaugeAngle (needle); const Line<float> l (polar (hub, 16, a), polar (hub, 152, a)); g.setColour (ruby.withAlpha (0.2f)); g.drawLine (l, 8); g.setColour (rose); g.drawLine (l, 2); Path cap; cap.startNewSubPath (298, 288); cap.cubicTo (324, 260, 418, 260, 444, 288); cap.closeSubPath(); g.setColour (Colour (0xff050506)); g.fillPath (cap); }
    caption (371, 304, "Gain reduction", (needle < 0.05f ? String() : pretty ("-")) + String (jmax (0.0f, needle), 1) + " dB");
    const float fl = m ? 12.0f : 24.0f; auto y = [&] (float v) { return 92 + 24 + jlimit (-6.0f, fl, -v) / fl * 166; }; const int n = (int) story.size();
    for (int i = 0; i < n; ++i) { const auto [level, cut] = story[(size_t) ((at + i) % n)]; if (level <= -fl) continue; const float x = 548 + (float) i * 4, t = y (level); g.setColour (Colour (0x80e9dfcd)); g.fillRect (x, t, 3.0f, 288 - t); if (cut > 0.05f) { const float t2 = jmax (94.0f, y (level + cut)); g.setColour (ruby); g.fillRect (x, t2, 3.0f, t - t2); } }
    const float dash[] { 5, 5 }; g.setColour (Colour (0xfffff6ea).withAlpha (panel.proc.value ("clipon") > 0.5f ? 0.9f : 0.2f)); g.drawDashedLine ({ 548, y (panel.proc.value ("ce")), 1092, y (panel.proc.value ("ce")) }, dash, 2, 1.4f);
    caption (820, 304, "Peaks removed", (cutHeld < 0.05f ? String() : pretty ("-")) + String (cutHeld, 1) + " dB");
}

//============================================================================== panel
Panel::Panel (RLProcessor& p) : proc (p), master (p.edition == rl::Edition::master), screen (*this), zero (*this, "Zero latency", Push::glass), prev (*this, "Previous preset", Push::left), next (*this, "Next preset", Push::right), preset (*this, "Default", Push::name),
    undo (*this, "Undo", Push::glass), redo (*this, "Redo", Push::glass), a (*this, "A", Push::glass), b (*this, "B", Push::glass), power (*this, "Power", Push::power)
{
    setLookAndFeel (&look); setSize (W, H); addAndMakeVisible (screen); screen.setBounds (0, 0, W, 332); for (int i = 0; i < 4; ++i) { plates.push_back (std::make_unique<Plate> (*this, i, moduleName[i], moduleId[i])); addAndMakeVisible (*plates.back()); }
    for (Component* c : std::initializer_list<Component*> { &zero, &prev, &preset, &next, &undo, &redo, &a, &b, &power }) addAndMakeVisible (c);
    enum Size { big, mid, eq, mini, tiny }; auto knob = [&] (Component& home, const String& id, const String& label, Size s, int w, int x, int bottom)
    { static const float sc[] { 0.86f, 0.66f, 0.72f, 0.46f, 0.42f }, r[] { 2.3f, 2.8f, 2.6f, 3.6f, 3.6f }; static const int n[] { 31, 25, 25, 13, 13 }; const bool pale = StringArray { "in", "out", "side", "ce", "at", "re", "ra", "kn", "mix" }.contains (id); knobs.push_back (std::make_unique<Knob> (*this, id, label, pale ? warm : ruby, sc[s], n[s], r[s], w)); auto& k = *knobs.back(); home.addAndMakeVisible (k); k.setTopLeftPosition (x, bottom - k.getHeight()); };
    knob (*this, "in", "Input", mini, 96, 43, 450); knob (*this, "side", "Side", mini, 96, 1121, 450); knob (*this, "out", "Output", mini, 96, 1221, 450);
    knob (*plates[0], "sat", "Amount", big, 162, 31, 228); knob (*plates[0], "chr", "Even to odd", mid, 124, 50, 380); knob (*plates[1], "lo", "Low", eq, 135, 15, 228); knob (*plates[1], "hi", "High", eq, 135, 150, 228);
    knob (*plates[2], "thr", "Threshold", big, 162, 5, 228); knob (*plates[2], "mk", "Make-up", mid, 112, 167, 228); knob (*plates[2], "mix", "Mix", mid, 112, 279, 228); { int x = 40; for (auto [i, l] : { std::pair<const char*, const char*> { "at", "Attack" }, { "re", "Release" }, { "ra", "Ratio" }, { "kn", "Knee" } }) { knob (*plates[2], i, l, tiny, 79, x, 394); x += 79; } }
    knob (*plates[3], "dr", "Drive", big, 162, 11, 228); knob (*plates[3], "ce", "Ceiling", mid, 124, 173, 228);
    auto row = [&] (Component& home, const String& id, const String& title, StringArray t, float x, int y, int w, bool toggle = false) { for (int i = 0; i < t.size(); ++i) { keys.push_back (std::make_unique<Push> (*this, t[i], Push::key)); auto& k = *keys.back(); home.addAndMakeVisible (k); k.setComponentID (id); k.setTitle (title + " " + t[i]); k.getProperties().set ("i", toggle ? -1 : i); k.setBounds (roundToInt (x) + i * (w + 1), y, w, 42); if (toggle) k.onClick = [this, id] { flip (id); }; else k.onClick = [this, id, i] { choose (id, i); }; } };
    row (*plates[2], "vo", "Voice", { "Thick", "Glue", "Punch", "Slam" }, 20.5f, 238, 62); row (*plates[2], "adv", "", { "Advanced" }, 287.5f, 238, 88, true); keys.back()->setTooltip ("Set attack, release, ratio and knee by hand");
    row (*plates[1], "lc", "Low curve", { "1", "2", "3" }, 14, 242, 41); row (*plates[1], "hc", "High curve", { "1", "2", "3" }, 161, 242, 41);
    for (auto& k : keys) if (const auto id = k->getComponentID(); id == "lc" || id == "hc") { const int i = k->getProperties()["i"], j = id == "hc" ? 2 - i : i; const float x = std::array<float, 3> { 6, 11, 17 }[(size_t) j], w = std::array<float, 3> { 4, 7, 11 }[(size_t) j]; Path q; q.startNewSubPath (3, 9); q.lineTo (x, 9); q.cubicTo (x + w, 9, x + w * 0.5f, 21, x + w * 1.5f, 21); q.lineTo (37, 21); if (id == "hc") q.applyTransform (AffineTransform::scale (-1, 1).translated (40, 0)); k->icon = q; const auto& cv = (id == "lc" ? rl::lowCurves : rl::highCurves)[(size_t) i]; k->setTooltip ("Around " + (cv.hz < 1000 ? String (roundToInt (cv.hz)) + " Hz" : String (cv.hz / 1000, 1).replace (".0", "") + " kHz")); }
    { StringArray t { "Soft", "Softer", "Hard", "Edge", "Open" }; t.removeRange (proc.info.clipModes, 5); row (*plates[3], "cm", "Shape", t, master ? 17.0f : 44.5f, 242, 54); row (*plates[3], "mid", "", { "Mid only" }, 106, 336, 96, true); }
    StringArray rates; for (int o : proc.info.oversampling) rates.add (o == 0 ? String ("Off") : String (1 << o) + "x");
    row (*this, "ord", "Order", { "1", "2", "3", "4" }, 109, 887, 50); { static const char* const says[] { "Saturator, EQ, compressor, clipper", "Compressor, saturator, EQ, clipper", "Clipper, compressor, saturator, EQ", "Saturator, EQ, clipper, compressor" }; for (int i = 0; i < 4; ++i) keys[keys.size() - 4 + (size_t) i]->setTooltip (says[i]); }
    row (*this, "rum", "Filter", { "30 Hz" }, 402, 887, 54, true); row (*this, "his", "Filter", { "18 kHz" }, 457, 887, 58, true); row (*this, "ls", "Listen", { "Stereo", "Mid", "Side", String::charToString ((juce_wchar) 0x394) }, 608, 887, 58); row (*this, "os", "Oversampling", rates, 986, 887, 50);
    zero.setBounds (56, 42, 106, 40); zero.setTooltip ("For recording and playing live. The sound comes out with no delay."); prev.setBounds (491, 40, 44, 44); preset.setBounds (535, 40, 290, 44); next.setBounds (825, 40, 44, 44); undo.setBounds (1078, 42, 58, 40); redo.setBounds (1140, 42, 58, 40); a.setBounds (1216, 42, 40, 40); b.setBounds (1260, 42, 40, 40); power.setBounds (1196, 884, 116, 48);
    zero.onClick = [this] { flip ("zero"); }; power.onClick = [this] { flip ("bypass"); }; undo.onClick = [this] { proc.undo(); refresh(); }; redo.onClick = [this] { proc.redo(); refresh(); }; a.onClick = [this] { proc.compare (0); refresh(); }; b.onClick = [this] { proc.compare (1); refresh(); };
    prev.onClick = [this] { const int i = proc.presetIndex(), n = (int) proc.presets.size(); proc.loadPreset (i < 0 ? n - 1 : (i + n - 1) % n); refresh(); }; next.onClick = [this] { proc.loadPreset ((proc.presetIndex() + 1) % (int) proc.presets.size()); refresh(); }; preset.onClick = [this] { presetMenu(); };
    refresh();
}
Panel::~Panel() { setLookAndFeel (nullptr); }
void Panel::flip (const String& id)
{
    proc.remember (id); const bool on = proc.value (id) < 0.5f;
    if (id == "adv" && on) { const auto& v = rl::voices[(size_t) roundToInt (proc.value ("vo"))]; proc.set ("at", (float) v.attack * 1000); proc.set ("re", (float) v.release * 1000); proc.set ("ra", (float) v.ratio); proc.set ("kn", (float) v.knee); } // start from the voice you were using
    proc.set (id, on ? 1.0f : 0.0f); refresh();
}
void Panel::choose (const String& id, int v)
{
    proc.remember (id); proc.set (id, (float) v); if (id == "vo" && proc.value ("adv") > 0.5f) { const auto& q = rl::voices[(size_t) v]; proc.set ("at", (float) q.attack * 1000); proc.set ("re", (float) q.release * 1000); proc.set ("ra", (float) q.ratio); proc.set ("kn", (float) q.knee); } refresh();
}
void Panel::arrange() { int x = 36; for (int m : rl::orders[(size_t) shownOrder]) { plates[(size_t) m]->setTopLeftPosition (x, 470); x += plateWidth[m] + 20; } repaint(); }
void Panel::refresh()
{
    auto set = [] (Push& p, bool on) { if (p.lit != on) { p.lit = on; p.setToggleState (on, dontSendNotification); p.repaint(); return true; } return false; };
    if (const int o = roundToInt (proc.value ("ord")); o != shownOrder) { shownOrder = o; arrange(); }
    if (preset.getButtonText() != proc.presetName) preset.setButtonText (proc.presetName); undo.setEnabled (proc.canUndo()); redo.setEnabled (proc.canRedo()); set (a, proc.slot() == 0); set (b, proc.slot() == 1); set (zero, proc.value ("zero") > 0.5f);
    for (auto& p : plates) { const bool on = proc.value (p->lamp.getComponentID()) > 0.5f; if (set (p->lamp, on) || std::abs (p->shade - (on ? 1.0f : 0.4f)) > 0.01f) { p->shade = on ? 1.0f : 0.4f; for (auto* c : p->getChildren()) if (c != &p->lamp) c->setAlpha (p->shade); p->repaint(); } }
    for (auto& k : keys) { const int i = k->getProperties()["i"]; const float v = proc.value (k->getComponentID()); set (*k, i < 0 ? v > 0.5f : roundToInt (v) == i); }
    const bool adv = proc.value ("adv") > 0.5f; for (auto& k : knobs) if (k->id == "at" || k->id == "re" || k->id == "ra" || k->id == "kn") k->setVisible (adv);
    const int v = roundToInt (proc.value ("vo")), c = roundToInt (proc.value ("cm")); if (adv != shownAdvanced || v != shownVoice) { shownAdvanced = adv; shownVoice = v; plates[2]->repaint(); } if (c != shownClip) { shownClip = c; plates[3]->repaint(); }
    const float e[4] { proc.value ("lo"), proc.value ("hi"), proc.value ("lc"), proc.value ("hc") }; if (! std::equal (e, e + 4, shownEq)) { std::copy (e, e + 4, shownEq); plates[1]->repaint(); }
    const bool on = proc.value ("bypass") < 0.5f; if (set (power, on) || plates[0]->getAlpha() < (on ? 0.99f : 0.4f)) { for (auto& p : plates) p->setAlpha (on ? 1.0f : 0.45f); for (auto& k : knobs) if (k->getParentComponent() == this) k->setAlpha (on ? 1.0f : 0.45f); }
    if (const double d = proc.latencyMs(); std::abs (d - shownDelay) > 0.01) { shownDelay = d; repaint (160, 42, 200, 40); } screen.refresh();
}
void Panel::presetMenu()
{
    PopupMenu m; m.setLookAndFeel (&look); String group;
    for (int i = 0; i < (int) proc.presets.size(); ++i) { const auto& p = proc.presets[(size_t) i]; if (group != p.group) { if (group.isNotEmpty()) m.addColumnBreak(); group = p.group; m.addSectionHeader (group); } m.addItem (i + 1, p.name, true, i == proc.presetIndex()); }
    m.addColumnBreak(); m.addSectionHeader ("Yours"); auto files = proc.presetFolder().findChildFiles (File::findFiles, false, "*.rubylift"); files.sort();
    for (int i = 0; i < jmin (40, files.size()); ++i) m.addItem (1000 + i, files[i].getFileNameWithoutExtension(), true, files[i].getFileNameWithoutExtension() == proc.presetName); if (! files.isEmpty()) m.addSeparator(); m.addItem (900, "Save preset..."); m.addItem (901, "Open preset file...");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (preset).withStandardItemHeight (30), [safe = SafePointer<Panel> (this), files] (int r)
    {
        if (safe == nullptr || r == 0) return; auto& pr = safe->proc; const auto dir = pr.presetFolder();
        if (r >= 1000) pr.openPreset (files[r - 1000]); else if (r < 900) pr.loadPreset (r - 1);
        else { dir.createDirectory(); const bool save = r == 900; safe->chooser = std::make_unique<FileChooser> (save ? "Save preset" : "Open preset", save ? dir.getChildFile ("My preset.rubylift") : dir, "*.rubylift");
            safe->chooser->launchAsync (save ? FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                [safe, save] (const FileChooser& c) { const auto f = c.getResult(); if (safe == nullptr || f == File()) return; if (save) safe->proc.savePreset (f.withFileExtension ("vermillion")); else safe->proc.openPreset (f); safe->refresh(); }); }
        safe->refresh();
    });
}
void Panel::paint (Graphics& g)
{
    const float px = jlimit (0.5f, 4.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (std::abs (px - artScale) > 0.001f) { artScale = px; art.make (px); }
    if (metal.isNull()) { metal = Image (Image::ARGB, 640, 475, true); Random rnd (9); Image::BitmapData d (metal, Image::BitmapData::writeOnly); for (int y = 0; y < d.height; ++y) for (int x = 0; x < d.width; ++x) { const float n = rnd.nextFloat() - 0.5f; d.setPixelColour (x, y, (n > 0 ? Colours::white : Colours::black).withAlpha (std::abs (n) * 0.085f)); } }
    if (backdrop.isNull() || std::abs (px - backdropScale) > 0.001f)
    {
        backdropScale = px; backdrop = Image (Image::RGB, roundToInt (W * px), roundToInt (H * px), true); Graphics b2 (backdrop); b2.addTransform (AffineTransform::scale (px)); const Rectangle<float> all (0, 0, W, H);
        ColourGradient face (Colour (0xff3a393d), 700, 0, Colour (0xff161518), 620, H, false); face.addColour (0.42, Colour (0xff242327)); b2.setGradientFill (face); b2.fillRect (all); b2.drawImage (metal, all);
        b2.setColour (Colour (0x80fff6e4)); b2.fillRect (0.0f, 0.0f, (float) W, 1.6f); b2.setColour (Colours::white.withAlpha (0.1f)); b2.fillRect (0.0f, 0.0f, 2.0f, (float) H); b2.setColour (Colours::black.withAlpha (0.4f)); b2.fillRect (W - 2.0f, 0.0f, 2.0f, (float) H); b2.setColour (Colour (0xff060607)); b2.fillRect (0.0f, H - 4.0f, (float) W, 4.0f);
        const Rectangle<float> glass (36, 32, 1288, 290); b2.setColour (Colour (0x38fff0d7)); b2.fillRoundedRectangle (glass.expanded (5), 21); b2.setColour (Colour (0xff29282b)); b2.fillRoundedRectangle (glass.expanded (4), 20); b2.setColour (Colours::black); b2.fillRoundedRectangle (glass.expanded (1), 17);
        ColourGradient gl (Colour (0xff1c1b1e), 540, 32, Colour (0xff0c0b0d), 680, 322, false); gl.addColour (0.38, Colour (0xff08080a)); b2.setGradientFill (gl); b2.fillRoundedRectangle (glass, 16);
        { Graphics::ScopedSaveState s (b2); Path clip; clip.addRoundedRectangle (glass, 16); b2.reduceClipRegion (clip); Path sheen; sheen.startNewSubPath (36, 32); sheen.lineTo (500, 32); sheen.lineTo (383, 322); sheen.lineTo (36, 322); sheen.closeSubPath(); b2.setGradientFill (ColourGradient (Colours::white.withAlpha (0.06f), 36, 32, Colours::white.withAlpha (0.02f), 440, 200, false)); b2.fillPath (sheen); b2.setColour (Colours::white.withAlpha (0.28f)); b2.fillRect (36, 32, 1288, 1); }
        b2.setColour (Colour (0xff3a383b)); b2.fillRect (1207, 53, 1, 18);
        { const auto f = look.title (34); const String t ("Ruby Lift "), e (master ? "Master" : "Mix"); const float w1 = GlyphArrangement::getStringWidth (f, t), w2 = GlyphArrangement::getStringWidth (f, e), x = 680 - (w1 + w2) * 0.5f; engrave (b2, t, x, 405, f, ink, Justification::left, 300); engrave (b2, e, x + w1, 405, f, rose, Justification::left, 200); }
        const Rectangle<float> rack (28, 462, 1304, 412); b2.setColour (Colours::white.withAlpha (0.18f)); b2.fillRoundedRectangle (rack.translated (0, 1), 12); b2.setColour (Colour (0xff09090a)); b2.fillRoundedRectangle (rack, 12);
        for (auto [n, x, kx, kw] : { std::tuple<const char*, float, float, float> { "Order", 48, 107, 207 }, { "Filters", 340, 400, 117 }, { "Listen", 548, 606, 239 }, { "Oversampling", 868, 984, 156 } }) { engrave (b2, n, x, 914, look.title (16), ink, Justification::left, 200); const Rectangle<float> r (kx, 885, kw, 46); b2.setColour (Colours::white.withAlpha (0.18f)); b2.fillRoundedRectangle (r.translated (0, 1), 9); b2.setColour (Colour (0xff0d0c0e)); b2.fillRoundedRectangle (r, 9); }
    }
    g.drawImage (backdrop, getLocalBounds().toFloat());
    g.setColour (glassText); write (g, shownDelay < 0.005 ? String ("No delay") : String (shownDelay, 1) + " ms delay", 172, 67.3f, look.text (15), Justification::left, 160);
    { int x = 36; const auto& o = rl::orders[(size_t) jmax (0, shownOrder)]; g.setColour (rose); for (int i = 0; i < 3; ++i) { x += plateWidth[o[(size_t) i]] + 20; const float c = (float) x - 10; Path p; p.startNewSubPath (c - 3, 656); p.lineTo (c + 3, 662); p.lineTo (c - 3, 668); g.strokePath (p, { 2, PathStrokeType::curved, PathStrokeType::rounded }); } }
}

RLEditor::RLEditor (RLProcessor& p) : AudioProcessorEditor (p), panel (p), proc (p)
{ tips.setLookAndFeel (&panel.look); addAndMakeVisible (panel); setResizable (true, true); setResizeLimits (816, 570, 2040, 1425); getConstrainer()->setFixedAspectRatio ((double) W / H); const int w = proc.windowWidth; setSize (w, roundToInt (w * (double) H / W)); startTimerHz (30); }
void RLEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / (float) W)); proc.windowWidth = getWidth(); }
