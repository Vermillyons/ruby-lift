#pragma once
#include "Engine.h"
#include <vector>

// What each edition lets you reach. The plugin parameters will be made from this table.
namespace rl
{
struct Range { float lo, hi, step; };
struct EditionInfo { const char* name; Range input, output, side, threshold, makeup, drive, ceiling, percent, shelf; int clipModes; std::array<int, 3> oversampling; int defaultOversampling; };
inline const EditionInfo mixInfo    { "Ruby Lift Mix",    { -24, 24, 0.1f }, { -24, 24, 0.1f }, { -12, 12, 0.1f }, { -40, 0, 0.1f }, { 0, 20, 0.1f }, { -24, 24, 0.1f }, { -12, 0, 0.1f }, { 0, 100, 1 },   { 0, 4, 0.1f },  4, { 0, 1, 2 }, 1 };
inline const EditionInfo masterInfo { "Ruby Lift Master", { -5, 5, 0.25f },  { -5, 5, 0.25f },  { -6, 6, 0.25f },  { -20, 0, 0.5f }, { 0, 10, 0.25f }, { -5, 25, 0.25f }, { -3, 0, 0.1f }, { 0, 100, 2.5f }, { 0, 4, 0.25f }, 5, { 1, 2, 3 }, 2 };
inline const EditionInfo& info (Edition e) { return e == Edition::mix ? mixInfo : masterInfo; }

struct Preset { Edition edition; const char *group, *name; Settings s; };
inline Settings make (float in, float sat, float character, float low, int lc, float high, int hc, int voice, float thr, float mk, float mix, float drive, float ceil, int mode, float out, int order = 0, float side = 0, bool midOnly = false)
{ Settings s; s.inputDb = in; s.sat = sat; s.character = character; s.lowDb = low; s.lowCurve = lc; s.highDb = high; s.highCurve = hc; s.voice = voice; s.threshold = thr; s.makeup = mk; s.compMix = mix; s.drive = drive; s.ceiling = ceil; s.clipMode = mode; s.outputDb = out; s.order = order; s.sideDb = side; s.midOnly = midOnly; return s; }
#include "PresetTable.h"
inline std::vector<Preset> presets()
{ auto v = presetTable(); for (auto& p : v) p.s.oversampling = info (p.edition).defaultOversampling; return v; }
}
