#include "PluginEditor.h"
#include <iostream>
#include <set>
using namespace juce;
static int fails = 0; static void check (bool ok, const String& w) { std::cout << (ok ? "ok    " : "FAIL  ") << w << std::endl; if (! ok) ++fails; }
struct Rig
{
    explicit Rig (rl::Edition e = rl::Edition::mix, double r = 48000, int b = 512, int c = 2) : p (e), rate (r), block (b), n (c) { auto l = p.getBusesLayout(); const auto s = c == 1 ? AudioChannelSet::mono() : AudioChannelSet::stereo(); l.inputBuses.getReference (0) = s; l.outputBuses.getReference (0) = s; p.setBusesLayout (l); p.setRateAndBufferSizeDetails (rate, block); p.prepareToPlay (rate, block); }
    AudioBuffer<float> run (AudioBuffer<float> b, std::function<void (int)> each = {}) { MidiBuffer m; for (int i = 0; i < b.getNumSamples(); i += block) { if (each) each (i); AudioBuffer<float> s (b.getArrayOfWritePointers(), n, i, jmin (block, b.getNumSamples() - i)); p.processBlock (s, m); } return b; }
    AudioBuffer<float> beat (double secs, float level) { AudioBuffer<float> b (n, (int) (rate * secs)); Random r (4); for (int i = 0; i < b.getNumSamples(); ++i) { const double t = i / rate, k = std::fmod (t, 0.5), s = std::fmod (t + 0.25, 0.5); const float v = level * (float) (0.7 * std::sin (6.283 * 55 * k) * std::exp (-k * 9) + 0.5 * (r.nextFloat() * 2 - 1) * std::exp (-s * 16) + 0.12 * std::sin (6.283 * 220 * t)); for (int c = 0; c < n; ++c) b.setSample (c, i, v * (c ? 0.92f : 1.0f)); } return b; }
    RLProcessor p; double rate; int block, n;
};
static bool finite (const AudioBuffer<float>& b) { for (int c = 0; c < b.getNumChannels(); ++c) for (int i = 0; i < b.getNumSamples(); ++i) if (! std::isfinite (b.getSample (c, i))) return false; return true; }

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui; const rl::Edition both[] { rl::Edition::mix, rl::Edition::master };
    if (argc > 1)
    {
        for (auto ed : both)
        {
            const String tag = ed == rl::Edition::mix ? "mix" : "master"; Rig r (ed); r.p.loadPreset (ed == rl::Edition::mix ? 6 : 1); RLEditor e (r.p); e.setSize (1360, 950); auto shot = [&] (const String& f, float s = 1) { auto im = e.createComponentSnapshot (e.getLocalBounds(), true, s); FileOutputStream o (File (argv[1]).getChildFile (tag + "-" + f + ".png")); o.setPosition (0); o.truncate(); PNGImageFormat().writeImageToStream (im, o); };
            int k = 0; auto play = [&] { r.run (r.beat (5.1, ed == rl::Edition::mix ? 0.6f : 1.0f), [&] (int) { if (++k % 3 == 0) e.refresh(); }); }; play(); shot ("window"); shot ("retina", 2);
            r.p.set ("ord", 1); e.panel.flip ("adv"); e.panel.flip ("zero"); r.p.set ("saton", 0); play(); shot ("advanced"); r.p.set ("bypass", 1); play(); shot ("off"); e.setSize (816, 570); shot ("small");
        }
        return 0;
    }
    for (auto ed : both)
    {
        const bool ma = ed == rl::Edition::master; std::cout << "-- " << rl::info (ed).name << std::endl;
        { Rig r (ed); check (r.p.presets.size() == (ma ? 7u : 14u) && r.p.getName() == rl::info (ed).name, String (r.p.presets.size()) + " presets"); bool ok = true; for (int i = 0; i < (int) r.p.presets.size(); ++i) { r.p.loadPreset (i); auto want = r.p.presets[(size_t) i].s; const auto got = r.p.settings(); auto same = [&] (float x, float y) { ok &= std::abs (x - y) < 0.01f; }; same (got.sat, want.sat); same (got.character, want.character); same (got.lowDb, want.lowDb); same (got.highDb, want.highDb); same (got.threshold, want.threshold); same (got.makeup, want.makeup); same (got.compMix, want.compMix); same (got.drive, want.drive); same (got.ceiling, want.ceiling); same (got.outputDb, want.outputDb); same (got.sideDb, want.sideDb); ok &= got.voice == want.voice && got.clipMode == want.clipMode && got.order == want.order && got.lowCurve == want.lowCurve && got.highCurve == want.highCurve; } check (ok, "Every preset sets the sound engine exactly"); }
        {
            // Every control must reach the engine and change the sound (or, for the listen and delay controls, what comes out).
            String dead; Rig base (ed); auto prime = [] (Rig& r) { r.p.loadPreset (r.p.edition == rl::Edition::mix ? 6 : 1); r.p.set ("mid", 0); r.p.set ("chr", 30); r.p.set ("sat", 40); r.p.set ("lo", 2); r.p.set ("hi", 2); r.p.set ("thr", -20); }; prime (base); base.p.set ("adv", 1); const auto src = base.beat (1.5, 0.6f); const auto y = base.run (src);
            for (auto* q : base.p.getParameters()) { const auto id = dynamic_cast<RangedAudioParameter*> (q)->getParameterID(); Rig r (ed); prime (r); r.p.set ("adv", 1); auto* w = r.p.params.getParameter (id); w->setValueNotifyingHost (id == "ls" ? 1.0f : w->getValue() > 0.5f ? 0.0f : 1.0f); r.p.prepareToPlay (48000, 512); const auto z = r.run (src); float d = 0; for (int i = 24000; i < z.getNumSamples(); ++i) d = jmax (d, std::abs (z.getSample (0, i) - y.getSample (0, i))); if (d < 1e-4f && id != "vo") dead << id << " "; }
            { Rig r (ed), s (ed); prime (r); prime (s); s.p.set ("vo", 2); r.p.set ("vo", 0); const auto a1 = r.run (src), a2 = s.run (src); float d = 0; for (int i = 24000; i < a1.getNumSamples(); ++i) d = jmax (d, std::abs (a1.getSample (0, i) - a2.getSample (0, i))); if (d < 1e-3f) dead << "vo "; } check (dead.isEmpty(), "All 33 settings change the output" + (dead.isEmpty() ? String() : ", except " + dead));
        }
        { Rig r (ed); r.p.loadPreset (4); r.p.set ("zero", 1); r.p.compare (1); r.p.loadPreset (2); r.p.set ("thr", -11); MemoryBlock m; r.p.getStateInformation (m); Rig q (ed); q.p.setStateInformation (m.getData(), (int) m.getSize()); bool ok = q.p.presetName == r.p.presetName && q.p.slot() == 1; for (auto& [k, v] : r.p.snapshot().v) ok &= std::abs (q.p.snapshot().v[k] - v) < 1e-5f; q.p.compare (0); ok &= q.p.value ("zero") > 0.5f; check (ok, "Project save and reload, both A and B"); const char junk[] = "junk"; q.p.setStateInformation (junk, 5); const auto f = File::createTempFile (".rubylift"); r.p.savePreset (f); Rig u (ed); check (u.p.openPreset (f) && std::abs (u.p.value ("thr") + 11) < 0.01f && ! u.p.openPreset (File (f.getFullPathName() + "x")), "Your own presets save and open"); f.deleteFile(); u.p.undo(); const bool back = u.p.value ("thr") > -0.01f; u.p.redo(); check (back && std::abs (u.p.value ("thr") + 11) < 0.01f, "Undo and redo"); }
        { Rig r (ed); const int normal = r.p.getLatencySamples(); r.p.set ("zero", 1); r.p.updateDelay(); check (normal > 0 && r.p.getLatencySamples() == 0, "Zero latency tells the music app: " + String (normal) + " samples, then " + String (r.p.getLatencySamples())); }
        {
            Rig r (ed); RLEditor e (r.p); e.setSize (1360, 950); auto& pn = e.panel; auto src = Desktop::getInstance().getMainMouseSource(); const auto now = Time::getCurrentTime();
            auto at = [&] (Component& c, float y, float y0, int clicks = 1, int mods = ModifierKeys::leftButtonModifier) { return MouseEvent (src, { 40, y }, ModifierKeys (mods), 0, 0, 0, 0, 0, &c, &c, now, { 40, y0 }, now, clicks, y != y0); }; auto drag = [&] (Component& c, float y0, float y1) { c.mouseDown (at (c, y0, y0)); c.mouseDrag (at (c, y1, y0)); c.mouseUp (at (c, y1, y0)); };
            bool ok = true; for (auto& k : pn.knobs) { const float a = r.p.value (k->id); const bool down = k->position() > 0.9f; drag (*k, 40, down ? 70.0f : 10.0f); ok &= down ? r.p.value (k->id) < a : r.p.value (k->id) > a; } check (ok, "All " + String (pn.knobs.size()) + " knobs turn");
            ok = true; for (auto& k : pn.keys) { const int i = k->getProperties()["i"]; const float a = r.p.value (k->getComponentID()); k->onClick(); ok &= i < 0 ? r.p.value (k->getComponentID()) != a : roundToInt (r.p.value (k->getComponentID())) == i; } for (auto& p : pn.plates) { p->lamp.onClick(); ok &= r.p.value (p->lamp.getComponentID()) < 0.5f; p->lamp.onClick(); ok &= r.p.value (p->lamp.getComponentID()) > 0.5f; } check (ok, "All " + String (pn.keys.size()) + " keys and 4 module lamps work");
            Knob* t = nullptr; Knob* h = nullptr; Knob* rel = nullptr; for (auto& k : pn.knobs) { if (k->id == "thr") t = k.get(); if (k->id == "chr") h = k.get(); if (k->id == "re") rel = k.get(); } auto type = [&] (Knob& k, const String& s) { k.mouseDoubleClick (at (k, 40, 40, 2)); k.entry->setText (s); k.entry->onReturnKey(); }; type (*t, "-7,5 dB"); type (*h, "Even 40"); type (*rel, "333"); check (std::abs (r.p.value ("thr") + 7.5f) < 0.01f && std::abs (r.p.value ("chr") + 40) < 0.01f && std::abs (r.p.value ("re") - 333) < 1, "Typing values"); t->mouseDown (at (*t, 40, 40, 1, ModifierKeys::leftButtonModifier | ModifierKeys::altModifier)); const bool reset = std::abs (r.p.value ("thr")) < 1e-4f; r.p.undo(); check (reset && std::abs (r.p.value ("thr") + 7.5f) < 0.01f, "Alt-click resets, undo brings it back");
            ok = true; for (int o = 0; o < 4; ++o) { pn.choose ("ord", o); std::vector<std::pair<int, int>> xs; for (int m = 0; m < 4; ++m) xs.push_back ({ pn.plates[(size_t) m]->getX(), m }); std::sort (xs.begin(), xs.end()); for (int k = 0; k < 4; ++k) ok &= xs[(size_t) k].second == rl::orders[(size_t) o][(size_t) k]; } check (ok, "Modules move into the chosen order");
            pn.choose ("ls", 0); r.p.set ("bypass", 0); r.p.loadPreset (1); r.run (r.beat (2, 0.9f)); e.refresh(); check (pn.screen.needle > 0.2f && pn.screen.outPeak > -30, "Meters follow the sound: " + String (pn.screen.outPeak, 1) + " dB out");
        }
        { Rig r (ed, 192000, 1024); r.p.loadPreset (1); bool ok = true; for (auto [sr, bl] : { std::pair<double, int> { 192000, 1024 }, { 44100, 64 }, { 96000, 512 }, { 44100, 2048 }, { 48000, 1 }, { 88200, 128 }, { 44100, 128 } }) for (int z : { 0, 1 }) { r.rate = sr; r.block = bl; r.p.set ("zero", (float) z); r.p.setRateAndBufferSizeDetails (sr, bl); r.p.prepareToPlay (sr, bl); const auto y = r.run (r.beat (0.3, 0.8f)); ok &= finite (y) && y.getMagnitude (0, y.getNumSamples()) < 1.01f; } check (ok, "Changing sample rate and block size while loaded"); }
        { bool ok = true; for (double sr : { 44100.0, 192000.0 }) for (int bl : { 1, 64, 2048 }) for (int c : { 1, 2 }) for (int z : { 0, 1 }) { Rig r (ed, sr, bl, c); r.p.loadPreset (1); r.p.set ("zero", (float) z); r.p.prepareToPlay (sr, bl); const auto y = r.run (r.beat (0.2, 0.8f)); ok &= finite (y) && y.getMagnitude (0, y.getNumSamples()) > 0.05f; } check (ok, "Mono and stereo, 44.1 and 192 kHz, small and large blocks, with and without zero latency"); }
    }
    std::cout << (fails ? String (fails) + " FAILED" : String ("ALL PASSED")) << std::endl; return fails;
}
