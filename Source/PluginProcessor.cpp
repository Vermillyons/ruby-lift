#include "PluginProcessor.h"
#include "PluginEditor.h"
#ifndef RL_MASTER
 #define RL_MASTER 0
#endif
using APVTS = juce::AudioProcessorValueTreeState;


static const char* const ids[33] { "in", "out", "side", "rum", "his", "saton", "sat", "chr", "eqon", "lo", "hi", "lc", "hc", "compon", "vo", "thr", "mk", "mix", "adv", "at", "re", "ra", "kn",
                                   "clipon", "mid", "dr", "ce", "cm", "ord", "ls", "os", "zero", "bypass" };

APVTS::ParameterLayout RLProcessor::layout (const rl::EditionInfo& e)
{
    using namespace juce; APVTS::ParameterLayout l; const bool master = &e == &rl::masterInfo; const int places = master ? 2 : 1;
    auto plain = [] (float v, int p) { const auto s = String (std::abs (v), p); return (s.containsAnyOf ("123456789") && v < 0 ? "-" : "") + s; };
    auto dB = [=] (float v, int) { return plain (v, places) + " dB"; }; auto one = [=] (float v, int) { return plain (v, 1) + " dB"; }; auto sign = [=] (float v, int) { const auto s = plain (v, places); return (v > 0 && s.containsAnyOf ("123456789") ? "+" : "") + s + " dB"; };
    auto pct = [=] (float v, int) { return String (v, master ? 1 : 0) + "%"; }; auto ms = [] (float v, int) { return String (v, v < 10 ? 1 : 0) + " ms"; }; auto ratio = [] (float v, int) { return String (v, v < 10 ? 1 : 0) + ":1"; };
    auto harm = [] (float v, int) { const int n = roundToInt (v); return n == 0 ? String ("Even = odd") : (n < 0 ? "Even " : "Odd ") + String (std::abs (n)); };
    auto read = [] (const String& t) { return t.replaceCharacter ((juce_wchar) 0x2212, '-').replaceCharacter (',', '.').retainCharacters ("0123456789.-").getFloatValue(); }; auto readHarm = [read] (const String& t) { const float v = read (t); return t.containsIgnoreCase ("even") ? -std::abs (v) : v; };
    auto num = [&] (const String& id, const String& name, NormalisableRange<float> range, float def, auto show, std::function<float (const String&)> parse = {})
    { l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, range, def, AudioParameterFloatAttributes().withStringFromValueFunction (show).withValueFromStringFunction (parse ? parse : std::function<float (const String&)> (read)))); };
    auto lin = [] (rl::Range r) { return NormalisableRange<float> (r.lo, r.hi, r.step); };
    auto wide = [] (float lo, float hi) { return NormalisableRange<float> (lo, hi, [] (float a, float b, float x) { return a * std::pow (b / a, x); }, [] (float a, float b, float v) { return std::log (v / a) / std::log (b / a); }, [] (float a, float b, float v) { return jlimit (a, b, v < 10 ? std::round (v * 10) / 10 : std::round (v)); }); };
    auto pick = [&] (const String& id, const String& name, const StringArray& c, int def, bool automate = true) { l.add (std::make_unique<AudioParameterChoice> (ParameterID { id, 1 }, name, c, def, AudioParameterChoiceAttributes().withAutomatable (automate))); };
    auto flag = [&] (const String& id, const String& name, bool def, bool automate = true) { l.add (std::make_unique<AudioParameterBool> (ParameterID { id, 1 }, name, def, AudioParameterBoolAttributes().withAutomatable (automate))); };
    num ("in", "Input", lin (e.input), 0, sign); num ("side", "Side", lin (e.side), 0, sign); flag ("rum", "30 Hz filter", false); flag ("his", "18 kHz filter", false);
    flag ("saton", "Saturator on", true); num ("sat", "Saturator amount", lin (e.percent), 0, pct); num ("chr", "Even to odd", NormalisableRange<float> (-100, 100, master ? 5.0f : 1.0f), 0, harm, readHarm);
    flag ("eqon", "EQ on", true); num ("lo", "Low", lin (e.shelf), 0, sign); num ("hi", "High", lin (e.shelf), 0, sign); pick ("lc", "Low curve", { "1", "2", "3" }, 1); pick ("hc", "High curve", { "1", "2", "3" }, 1);
    flag ("compon", "Compressor on", true); pick ("vo", "Compressor voice", { "Thick", "Glue", "Punch", "Slam" }, 1); num ("thr", "Threshold", lin (e.threshold), 0, dB); num ("mk", "Make-up", lin (e.makeup), 0, dB); num ("mix", "Compressor mix", lin (e.percent), 100, pct);
    flag ("adv", "Advanced", false); num ("at", "Attack", wide (0.1f, 100), 10, ms); num ("re", "Release", wide (20, 2000), 150, ms); num ("ra", "Ratio", wide (1.2f, 20), 2, ratio); num ("kn", "Knee", NormalisableRange<float> (0, 18, 0.5f), 6, one);
    StringArray clips { "Soft", "Softer", "Hard", "Edge", "Open" }; clips.removeRange (e.clipModes, 5); StringArray rates; for (int o : e.oversampling) rates.add (o == 0 ? String ("Off") : String (1 << o) + "x");
    flag ("clipon", "Clipper on", true); num ("dr", "Clipper drive", lin (e.drive), 0, sign); num ("ce", "Ceiling", lin (e.ceiling), 0, one); pick ("cm", "Clipper shape", clips, 0); flag ("mid", "Clip mid only", false);
    pick ("ord", "Order", { "1", "2", "3", "4" }, 0, false); pick ("ls", "Listen", { "Stereo", "Mid", "Side", "Only the change" }, 0); num ("out", "Output", lin (e.output), 0, sign);
    pick ("os", "Oversampling", rates, 1, false); flag ("zero", "Zero latency", false, false); flag ("bypass", "Bypass", false);
    return l;
}

RLProcessor::RLProcessor (rl::Edition e)
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      info (rl::info (e)), edition (e), presets ([e] { std::vector<rl::Preset> v; for (auto& p : rl::presets()) if (p.edition == e) v.push_back (p); return v; }()), params (*this, nullptr, "RubyLift", layout (info))
{
    for (size_t i = 0; i < 33; ++i) { fastRaw[i] = params.getRawParameterValue (ids[i]); jassert (fastRaw[i] != nullptr); }
    for (auto& p : peaks) p = 0; for (auto* id : { "os", "zero" }) params.addParameterListener (id, this); other = snapshot();
}
RLProcessor::~RLProcessor() { for (auto* id : { "os", "zero" }) params.removeParameterListener (id, this); cancelPendingUpdate(); }

rl::Settings RLProcessor::settings() const
{
    int at = 0; auto f = [&] { return fastRaw[(size_t) at++]->load (std::memory_order_relaxed); }; auto n = [&] { return juce::roundToInt (f()); }; auto b = [&] { return f() > 0.5f; }; rl::Settings s;
    s.inputDb = f(); s.outputDb = f(); s.sideDb = f(); s.rumble = b(); s.hiss = b(); s.satOn = b(); s.sat = f(); s.character = f(); s.eqOn = b(); s.lowDb = f(); s.highDb = f(); s.lowCurve = n(); s.highCurve = n();
    s.compOn = b(); s.voice = n(); s.threshold = f(); s.makeup = f(); s.compMix = f(); s.advanced = b(); s.attackMs = f(); s.releaseMs = f(); s.ratio = f(); s.knee = f();
    s.clipOn = b(); s.midOnly = b(); s.drive = f(); s.ceiling = f(); s.clipMode = n(); s.order = n(); s.listen = n(); s.oversampling = info.oversampling[(size_t) juce::jlimit (0, 2, n())]; s.zeroLatency = b(); s.bypass = b(); return s;
}
bool RLProcessor::isBusesLayoutSupported (const BusesLayout& b) const
{
    const auto o = b.getMainOutputChannelSet();
    return (o == juce::AudioChannelSet::mono() || o == juce::AudioChannelSet::stereo()) && b.getMainInputChannelSet() == o;
}
void RLProcessor::prepareToPlay (double sampleRate, int block)
{
    const auto s = settings(); rate = sampleRate; engine.prepare (rate, block, getTotalNumOutputChannels(), s); prepared = true; setLatencySamples (engine.latency (s));
}
void RLProcessor::handleAsyncUpdate() { if (prepared) setLatencySamples (engine.latency (settings())); }
void RLProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (! prepared || b.getNumChannels() < getTotalNumOutputChannels()) return;
    auto top = [] (std::atomic<float>& a, float v) { if (std::isfinite (v) && v > a.load (std::memory_order_relaxed)) a.store (v, std::memory_order_relaxed); };
    const int n = b.getNumSamples(), last = getTotalNumOutputChannels() - 1; const auto s = settings(); const float in = s.bypass ? 1.0f : juce::Decibels::decibelsToGain (s.inputDb);
    for (int c = 0; c < 2; ++c) top (peaks[(size_t) c], in * b.getMagnitude (juce::jmin (c, last), 0, n));
    engine.process (b, s, meters);
    for (int c = 0; c < 2; ++c) top (peaks[(size_t) c + 2], b.getMagnitude (juce::jmin (c, last), 0, n));
    top (reduction, meters.reductionDb.load (std::memory_order_relaxed)); top (clipped, meters.clipDb.load (std::memory_order_relaxed));
}

void RLProcessor::set (const juce::String& id, float plain)
{
    if (auto* p = params.getParameter (id)) { const float v = p->convertTo0to1 (plain); if (v != p->getValue()) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); } }
}
RLProcessor::Snapshot RLProcessor::snapshot() const
{
    Snapshot s; s.preset = presetName;
    for (auto* p : getParameters()) if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (p)) s.v[r->getParameterID()] = r->getValue();
    return s;
}
void RLProcessor::recall (const Snapshot& s)
{
    for (auto& [id, v] : s.v) if (auto* p = params.getParameter (id); p != nullptr && p->getValue() != v) { p->beginChangeGesture(); p->setValueNotifyingHost (v); p->endChangeGesture(); }
    presetName = s.preset;
}
void RLProcessor::remember (const juce::String& what, bool merge)
{
    const auto now = juce::Time::getMillisecondCounter(); const bool same = merge && what == lastEdit && now - lastEditTime < 600;
    lastEdit = what; lastEditTime = now; if (same) return;
    past.push_back (snapshot()); future.clear(); if (past.size() > 60) past.erase (past.begin());
}
void RLProcessor::undo() { if (past.empty()) return; future.push_back (snapshot()); const auto s = past.back(); past.pop_back(); recall (s); lastEdit.clear(); }
void RLProcessor::redo() { if (future.empty()) return; past.push_back (snapshot()); const auto s = future.back(); future.pop_back(); recall (s); lastEdit.clear(); }

void RLProcessor::loadPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, (int) presets.size())) return;
    lastEdit.clear(); remember ("preset"); lastEdit.clear();
    const auto& p = presets[(size_t) i]; const auto& q = p.s; auto s = snapshot(); s.preset = p.name; auto put = [&] (const char* id, float v) { s.v[id] = params.getParameter (id)->convertTo0to1 (v); };
    put ("in", q.inputDb); put ("out", q.outputDb); put ("side", q.sideDb); put ("rum", q.rumble); put ("his", q.hiss); put ("saton", q.satOn); put ("sat", q.sat); put ("chr", q.character); put ("eqon", q.eqOn); put ("lo", q.lowDb); put ("hi", q.highDb); put ("lc", (float) q.lowCurve); put ("hc", (float) q.highCurve);
    put ("compon", q.compOn); put ("vo", (float) q.voice); put ("thr", q.threshold); put ("mk", q.makeup); put ("mix", q.compMix); put ("adv", q.advanced); put ("clipon", q.clipOn); put ("mid", q.midOnly); put ("dr", q.drive); put ("ce", q.ceiling); put ("cm", (float) q.clipMode); put ("ord", (float) q.order);
    recall (s);
}
int RLProcessor::presetIndex() const { for (size_t i = 0; i < presets.size(); ++i) if (presetName == presets[i].name) return (int) i; return -1; }
void RLProcessor::compare (int s) { if (s == ab) return; auto now = snapshot(); recall (other); other = std::move (now); ab = s; past.clear(); future.clear(); }

juce::File RLProcessor::presetFolder() const
{
   #if JUCE_MAC
    return juce::File::getSpecialLocation (juce::File::userHomeDirectory).getChildFile ("Library/Audio/Presets/Vermillyons").getChildFile (info.name);
   #else
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("Vermillyons").getChildFile (info.name);
   #endif
}
bool RLProcessor::savePreset (const juce::File& f)
{
    presetName = f.getFileNameWithoutExtension(); f.getParentDirectory().createDirectory();
    const auto xml = toTree (snapshot(), "RubyLiftPreset").createXml(); return xml != nullptr && xml->writeTo (f);
}
bool RLProcessor::openPreset (const juce::File& f)
{
    const auto xml = juce::parseXML (f); if (xml == nullptr) return false;
    const auto t = juce::ValueTree::fromXml (*xml); if (! t.hasType ("RubyLiftPreset")) return false;
    lastEdit.clear(); remember ("preset"); lastEdit.clear(); auto s = fromTree (t); s.preset = f.getFileNameWithoutExtension(); recall (s); return true;
}

juce::ValueTree RLProcessor::toTree (const Snapshot& s, const juce::Identifier& id) const
{ juce::ValueTree t (id); t.setProperty ("preset", s.preset, nullptr); for (auto& [k, v] : s.v) t.setProperty (k, v, nullptr); return t; }
RLProcessor::Snapshot RLProcessor::fromTree (const juce::ValueTree& t) const
{
    auto s = snapshot(); s.preset = t.getProperty ("preset", "Default").toString();
    for (auto& [k, v] : s.v) if (t.hasProperty (k)) { const auto x = (float) (double) t.getProperty (k); if (std::isfinite (x)) v = juce::jlimit (0.0f, 1.0f, x); }
    return s;
}
void RLProcessor::getStateInformation (juce::MemoryBlock& out)
{
    juce::ValueTree t ("RubyLiftState"); t.setProperty ("version", 1, nullptr); t.setProperty ("slot", ab, nullptr); t.setProperty ("width", windowWidth, nullptr); t.setProperty ("edition", info.name, nullptr);
    t.appendChild (toTree (snapshot(), "current"), nullptr); t.appendChild (toTree (other, "other"), nullptr);
    if (auto xml = t.createXml()) copyXmlToBinary (*xml, out);
}
void RLProcessor::setStateInformation (const void* data, int size)
{
    const auto xml = getXmlFromBinary (data, size); if (xml == nullptr) return;
    const auto t = juce::ValueTree::fromXml (*xml); if (! t.hasType ("RubyLiftState")) return;
    ab = (int) t.getProperty ("slot", 0) == 1 ? 1 : 0; windowWidth = juce::jlimit (816, 2040, (int) t.getProperty ("width", 1088));
    if (auto o = t.getChildWithName ("other"); o.isValid()) other = fromTree (o);
    if (auto c = t.getChildWithName ("current"); c.isValid()) { const auto s = fromTree (c); for (auto& [id, v] : s.v) if (auto* p = params.getParameter (id)) p->setValueNotifyingHost (v); presetName = s.preset; }
}
juce::AudioProcessorEditor* RLProcessor::createEditor() { return new RLEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RLProcessor (RL_MASTER ? rl::Edition::master : rl::Edition::mix); }
