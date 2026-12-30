#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include <vector>
#include "Curves.h"

namespace rl
{
enum class Edition { mix, master };
enum Module { saturator, equalizer, compressor, clipper };
constexpr std::array<std::array<int, 4>, 4> orders { { { 0, 1, 2, 3 }, { 2, 0, 1, 3 }, { 3, 2, 0, 1 }, { 0, 1, 3, 2 } } };

// (*) marks a control the reference is not documented to have.
struct Settings
{
    float inputDb = 0, outputDb = 0, sideDb = 0; bool rumble = false, hiss = false;           // 30 Hz and 18 kHz filters
    bool satOn = true; float sat = 0, character = 0;                                          // character (*): -100 even, +100 odd
    bool eqOn = true; float lowDb = 0, highDb = 0; int lowCurve = 1, highCurve = 1;
    bool compOn = true; int voice = 0; float threshold = 0, makeup = 0, compMix = 100;        // compMix (*)
    bool advanced = false; float attackMs = 10, releaseMs = 150, ratio = 2, knee = 6;         // (*)
    bool clipOn = true, midOnly = false; float drive = 0, ceiling = 0; int clipMode = 0;      // ceiling as its own control (*)
    int order = 0, listen = 0, oversampling = 1; bool zeroLatency = false, bypass = false;
};
struct Meters
{
    std::atomic<float> inputDb { -100.0f }, outputDb { -100.0f }, outputPeak { -100.0f }, reductionDb { 0.0f }, clipDb { 0.0f };
    std::array<std::atomic<float>, 4> moduleDb { -100.0f, -100.0f, -100.0f, -100.0f };
    std::atomic<int> overs { 0 };
};

struct Voice { double average, peakHold, attack, release, slowRelease, slowShare, ratio, rise, knee, offset; };
// average/peak-hold pick the detector; rise makes the ratio climb with level; offset lowers the working threshold.
constexpr std::array<Voice, 4> voices { {
    { 0.008, 0,     0.012,  0.22,  1.6, 0.50, 2.2, 0.04, 12, 0 },    // Thick: averaging, wide knee, two-stage release
    { 0.004, 0,     0.030,  0.12,  0.8, 0.50, 2.0, 0,    6,  0 },    // Glue: low ratio, lets the front of a sound through, release follows the music
    { 0,     0.012, 0.0015, 0.055, 0,   0,    4.0, 0,    3,  0 },    // Punch: peak detector, fast both ways
    { 0,     0.012, 0.006,  0.040, 0,   0,    2.0, 0,    2,  8 },    // Slam: 2:1, medium-fast attack, fast release, lower threshold
} };
struct ClipShape { double knee, bite, open; };
constexpr std::array<ClipShape, 5> clipShapes { { { 0.70, 0, 0 }, { 0.25, 0, 0 }, { 1.0, 0, 0 }, { 0.92, 4, 0 }, { 0.35, 0, 1 } } };
struct ShelfCurve { double hz; bool steep; };
constexpr std::array<ShelfCurve, 3> lowCurves { { { 35, true }, { 90, false }, { 200, false } } }, highCurves { { { 3500, false }, { 8000, false }, { 15000, true } } }; // broad, medium, air

inline double softKnee (double over, double ratio, double knee, double rise)
{
    const double r = ratio + rise * std::max (0.0, over); 
    if (over <= -knee * 0.5) return 0;
    const double o = over < knee * 0.5 ? (over + knee * 0.5) * (over + knee * 0.5) / (2 * knee) : over;
    return o * (1 - 1 / r);
}
// Straight up to the knee, then a smooth bend that ends exactly flat at 1.
inline double clipCurve (double u, double k)
{
    const double a = std::abs (u); if (a <= k || k >= 1) return std::clamp (u, -1.0, 1.0);
    const double v = std::min (2.0, (a - k) / (1 - k)); return std::copysign (k + (1 - k) * (v - v * v * 0.25), u);
}
inline double shelfDb (double f, const ShelfCurve& c, double gainDb, bool low)
{ const double x = f / c.hz, h = c.steep ? db (steepPower (x, low ? -gainDb : gainDb)) : db (shelfPower (x, low ? -gainDb : gainDb)); return low ? gainDb + h : h; }

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock, int channels, const Settings& s)
    {
        rate = sampleRate; block = juce::jmax (1, maxBlock); chans = juce::jlimit (1, 2, channels); int maxLat = 0;
        for (size_t i = 0; i < os.size(); ++i)
        { os[i] = std::make_unique<juce::dsp::Oversampling<float>> (2, i, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true); os[i]->initProcessing ((size_t) block); maxLat = juce::jmax (maxLat, juce::roundToInt (os[i]->getLatencyInSamples())); }
        for (size_t i = 0; i < osZero.size(); ++i) { osZero[i] = std::make_unique<juce::dsp::Oversampling<float>> (2, i, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, false); osZero[i]->initProcessing ((size_t) block); maxLat = juce::jmax (maxLat, juce::roundToInt (osZero[i]->getLatencyInSamples())); }
        for (auto* b : { &work, &clean, &dry, &reference }) b->setSize (2, block);
        ahead = juce::jmax (8, juce::roundToInt (rate * 0.0005)); for (auto* d : { &dryDelay, &cleanDelay }) { d->setSize (2, maxLat + ahead + 1); d->clear(); }
        hold.setSize (2, ahead); need.assign ((size_t) ahead + 1, 1.0); smooth.assign ((size_t) ahead, 1.0);
        pos = holdPos = needPos = smoothPos = rampPos = 0; active = factor (s); zero = s.zeroLatency; order = juce::jlimit (0, 3, s.order); ramp = Ramp::none; configureRate(); t = goals (s); cur = t; design(); reset(); snapBase (s);
    }
    // 0 = off, 1 = 2x, 2 = 4x, 3 = 8x; very high sample rates need less.
    int factor (const Settings& s) const { int f = juce::jlimit (0, 3, s.oversampling); while (f > 1 && rate * (1 << f) > 500000) --f; return f; }
    // Zero latency drops the look-ahead and uses oversampling filters that need no waiting; the clip at the end still holds the ceiling.
    int latency (const Settings& s) const { return s.zeroLatency ? 0 : juce::roundToInt (os[(size_t) factor (s)]->getLatencyInSamples()) + ahead; }
    void process (juce::AudioBuffer<float>& b, const Settings& s, Meters& m) { m.reductionDb.store (0, std::memory_order_relaxed); m.clipDb.store (0, std::memory_order_relaxed); for (int p = 0, n = b.getNumSamples(); p < n; p += block) chunk (b, p, juce::jmin (block, n - p), s, m); }

private:
    enum class Ramp { none, out, wait, in };
    enum G { gSatW, gSatK, gSatBias, gSatTuck, gEqW, gLow, gLowF, gLowS, gHigh, gHighF, gHighS, gCompW, gThr, gMake, gMix, gAtk, gRel, gRatio, gRise, gKnee, gAvg, gPeak, gSlow, gClipW, gDrive, gCeil, gClipK, gBite, gOpen, gMid, nG };
    struct Sat { double hl = 0, he = 0, lo = 0, em = 0, de = 0, env = 0, dx = 0, dy = 0; };
    struct Chan { State lowA, lowB, highA, highB, side, rum, his; Sat sat; double avg = 0, peak = 0, quick = 0, slow = 0; };
    static double magnitude (const Biquad& b, double cycles) { State s; double re = 0, im = 0; for (int i = 0; i < 4000; ++i) { const double h = s.run (b, i == 0 ? 1.0 : 0.0), a = 2 * pi * cycles * i; re += h * std::cos (a); im += h * std::sin (a); } return std::sqrt (re * re + im * im); }
    static double onePole (double sec, double r) { return sec <= 0 ? 1 : 1 - std::exp (-1 / (sec * r)); }
    static double gain (double dB) { return std::pow (10.0, dB / 20); }
    static double soft (double u) { return u / std::sqrt (1 + u * u); }

    std::array<double, nG> goals (const Settings& s) const
    {
        std::array<double, nG> g {}; const auto& v = voices[(size_t) juce::jlimit (0, 3, s.voice)]; const auto& c = clipShapes[(size_t) juce::jlimit (0, 4, s.clipMode)]; const auto& l = lowCurves[(size_t) juce::jlimit (0, 2, s.lowCurve)]; const auto& h = highCurves[(size_t) juce::jlimit (0, 2, s.highCurve)];
        const double a = s.sat * 0.01, odd = s.character * 0.01;
        g[gSatW] = s.satOn ? juce::jmin (1.0, a * 5) : 0; g[gSatTuck] = 3.4 * a * a; g[gSatK] = 0.27 * std::pow (10.5, a); g[gSatBias] = 0.05 * (odd < 0 ? 1 + 9 * odd * odd : 1 - odd); // in the middle: clean, 3rd harmonic just above the 2nd
        g[gEqW] = s.eqOn; g[gLow] = s.lowDb; g[gLowF] = std::log (l.hz); g[gLowS] = l.steep; g[gHigh] = s.highDb; g[gHighF] = std::log (h.hz); g[gHighS] = h.steep;
        g[gCompW] = s.compOn; g[gThr] = s.threshold - v.offset; g[gMake] = gain (s.makeup); g[gMix] = s.compMix * 0.01;
        g[gAtk] = std::log (s.advanced ? s.attackMs * 0.001 : v.attack); g[gRel] = std::log (s.advanced ? s.releaseMs * 0.001 : v.release);
        g[gRatio] = s.advanced ? s.ratio : v.ratio; g[gRise] = s.advanced ? 0 : v.rise; g[gKnee] = juce::jmax (0.01, s.advanced ? (double) s.knee : v.knee); g[gAvg] = v.average > 0; g[gPeak] = v.average > 0 ? v.average : v.peakHold; g[gSlow] = s.advanced ? 0 : v.slowShare;
        g[gClipW] = s.clipOn; g[gDrive] = gain (s.drive + (guarded (s) > 0 ? juce::jmax (0.0f, s.outputDb) : 0.0f)); g[gCeil] = gain (s.ceiling); g[gClipK] = c.knee; g[gBite] = c.bite; g[gOpen] = c.open; g[gMid] = s.midOnly && chans == 2; return g;
    }
    void configureRate()
    {
        osRate = rate * (1 << active); glide = onePole (0.012, osRate); loC = onePole (1 / (2 * pi * 110), osRate); emC = onePole (1 / (2 * pi * 3000), osRate), tuckL = onePole (1 / (2 * pi * 6000), osRate), tuckA = onePole (0.001, osRate), tuckR = onePole (0.03, osRate); envC = onePole (0.015, osRate); dcR = 1 - 2 * pi * 4 / osRate;
        sideF = lowCut (osRate, 120, 2); quickC = onePole (0.0008, osRate); quickR = onePole (0.02, osRate); slowC = onePole (0.03, osRate); slowUp = onePole (0.3, osRate);
        rumF = lowCut (rate, 30, 1); { double lo = 15000, hi = 21900; for (int i = 0; i < 24; ++i) { const double f = 0.5 * (lo + hi); (magnitude (highCut (rate, f, 1), 18000 / rate) < std::sqrt (0.5) ? lo : hi) = f; } hisF = highCut (rate, 0.5 * (lo + hi), 1); } baseC = onePole (0.012, rate); easeC = onePole (0.03, rate); vuC = onePole (0.12, rate); vuO = onePole (0.12, osRate); times();
    }
    void times() { atkC = onePole (std::exp (cur[gAtk]), osRate); relC = onePole (std::exp (cur[gRel]), osRate); srC = onePole (juce::jmin (2.5, std::exp (cur[gRel]) * 7), osRate); avgC = onePole (cur[gPeak], osRate); }
    void design() { lowA = shelf (osRate, std::exp (cur[gLowF]), -cur[gLow]); lowB = steepShelf (osRate, std::exp (cur[gLowF]), -cur[gLow]); lowG = gain (cur[gLow]); highA = shelf (osRate, std::exp (cur[gHighF]), cur[gHigh]); highB = steepShelf (osRate, std::exp (cur[gHighF]), cur[gHigh]); times(); }
    void reset() { hold.clear(); std::fill (need.begin(), need.end(), 1.0); std::fill (smooth.begin(), smooth.end(), 1.0); sum = ahead; eased = 1; for (auto& c : ch) c = {}; fast = slow = trans = 0; for (auto& o : os) o->reset(); for (auto& o : osZero) o->reset(); }
    void snapBase (const Settings& s) { in = gain (s.inputDb); out = outGain (s); sideG = gain (s.sideDb); rumW = s.rumble; hisW = s.hiss; byp = s.bypass ? 0 : 1; chain = anyOn (s); guard = guarded (s); ceil = gain (s.ceiling); for (int i = 0; i < 4; ++i) hear[(size_t) i] = i == s.listen; }
    static double anyOn (const Settings& s) { return s.satOn || s.eqOn || s.compOn || s.clipOn ? 1 : 0; }
    // With the clipper last, nothing leaves above the ceiling. Earlier in the chain, or on mid only, the ceiling belongs to that stage alone.
    double guarded (const Settings& s) const { return s.clipOn && ! (s.midOnly && chans == 2) && orders[(size_t) order][3] == clipper ? 1 : 0; }

    // With the clipper last, output above 0 dB pushes into it instead of being added on top of the ceiling.
    double outGain (const Settings& s) const { return gain (guarded (s) > 0 ? juce::jmin (0.0f, s.outputDb) : s.outputDb); }

    double saturate (Sat& p, double x) const
    {
        const double k = cur[gSatK];
        p.lo += loC * (x - p.lo); const double x1 = x - 0.35 * (p.lo - soft (p.lo * k * 1.4) / (k * 1.4)); // lows thicken first
        p.em += emC * (x1 - p.em); const double e = x1 + (x1 - p.em);                                      // presence is pushed in, then brought back
        p.env += envC * (std::abs (e) - p.env);
        const double b = cur[gSatBias] * (0.4 + 1.6 * juce::jmin (1.0, k * p.env)), d = 1 + b * b;
        const double n = (soft (k * e + b) - soft (b)) * d * std::sqrt (d) / k * std::sqrt (1 + 0.065 * k * k); // the last part holds the loudness steady
        const double h = 1 - emC, y = (n + h * p.de) / (1 + h); p.de += emC * (y - p.de);
        double z = y - p.dx + dcR * p.dy; p.dx = y; p.dy = z;
        p.hl += tuckL * (z - p.hl); const double hi = z - p.hl, big = std::abs (hi); p.he += (big > p.he ? tuckA : tuckR) * (big - p.he); z -= hi * (1 - 1 / (1 + cur[gSatTuck] * p.he)); // loud treble leans back, so hats tuck in without extra distortion
        return x + cur[gSatW] * (z - x);
    }
    double equalize (Chan& c, double x) const
    {
        const double a = c.lowA.run (lowA, x) * lowG, b = c.lowB.run (lowB, x) * lowG; double y = a + cur[gLowS] * (b - a);
        const double p = c.highA.run (highA, y), q = c.highB.run (highB, y); y = p + cur[gHighS] * (q - p); return x + cur[gEqW] * (y - x);
    }
    void compress (double* a, int n)
    {
        double level = 0;
        for (int c = 0; c < n; ++c)
        {
            auto& k = ch[c]; const double s = k.side.run (sideF, a[c]), p = std::abs (s); k.avg += avgC * (s * s - k.avg); k.peak = juce::jmax (p, k.peak * (1 - avgC));
            level = juce::jmax (level, cur[gAvg] * 2 * k.avg + (1 - cur[gAvg]) * k.peak * k.peak);
        }
        const double want = juce::jmin (40.0, softKnee (db (level + 1e-14) - cur[gThr], cur[gRatio], cur[gKnee], cur[gRise]));
        fast += (want > fast ? atkC : relC) * (want - fast); slow += (fast > slow ? slowUp : srC) * (fast - slow);
        const double gr = juce::jmax (fast, cur[gSlow] * slow), g = 1 + cur[gCompW] * cur[gMix] * (std::exp (-0.11512925464970229 * gr) * cur[gMake] - 1);
        most = juce::jmax (most, gr * cur[gCompW]); for (int c = 0; c < n; ++c) a[c] *= g;
    }
    void clip (double* a, int n)
    {
        double loud = 0; for (int c = 0; c < n; ++c) loud = juce::jmax (loud, std::abs (a[c]));
        auto& k = ch[0]; k.quick += (loud > k.quick ? quickC : quickR) * (loud - k.quick); k.slow += slowC * (loud - k.slow);
        const double jump = juce::jlimit (0.0, 1.0, (k.quick / (k.slow + 1e-6) - 1.5) * 0.7), tr = juce::jlimit (0.0, 1.0, jump); trans += quickC * (tr - trans);
        const double dr = cur[gDrive] * (1 + trans * (gain (cur[gBite]) - 1)) / cur[gCeil], kn = juce::jmin (1.0, cur[gClipK] + trans * cur[gOpen] * (1 - cur[gClipK]));
        auto one = [&] (double x) { const double u = x * dr, y = clipCurve (u, kn); if (std::abs (y) > 1e-9) cut = juce::jmax (cut, cur[gClipW] * db (u * u / (y * y))); return x + cur[gClipW] * (y * cur[gCeil] - x); };
        if (n == 2 && cur[gMid] > 0)
        {
            const double M = 0.5 * (a[0] + a[1]), S = 0.5 * (a[0] - a[1]), Sd = S * (1 + cur[gClipW] * (cur[gDrive] - 1)), m = one (M), save = cut, w = cur[gMid];
            const double l = w < 1 ? one (a[0]) : 0, r = w < 1 ? one (a[1]) : 0; if (w >= 1) cut = save; a[0] = w * (m + Sd) + (1 - w) * l; a[1] = w * (m - Sd) + (1 - w) * r;
        }
        else for (int c = 0; c < n; ++c) a[c] = one (a[c]);
    }

    // Filtering after oversampling lifts peaks a little. This sees them half a millisecond early and leans back just enough,
    // so the ceiling holds without a second clip at the plain sample rate (which would add stray tones).
    double lookAhead (double peak)
    {
        need[(size_t) needPos] = peak > ceil ? ceil / peak : 1; if (++needPos > ahead) needPos = 0;
        double low = 1; for (double v : need) low = juce::jmin (low, v);
        eased = low < eased ? low : eased + easeC * (low - eased); sum += eased - smooth[(size_t) smoothPos]; smooth[(size_t) smoothPos] = eased; if (++smoothPos == ahead) { smoothPos = 0; sum = 0; for (double v : smooth) sum += v; }
        return juce::jmin (1.0, sum / ahead);
    }

    void chunk (juce::AudioBuffer<float>& buf, int start, int n, const Settings& s, Meters& m)
    {
        const int wantF = factor (s), wantO = juce::jlimit (0, 3, s.order); if ((wantF != active || wantO != order || s.zeroLatency != zero) && ramp == Ramp::none) { ramp = Ramp::out; rampPos = 0; }
        const int fadeLen = juce::jmax (8, juce::roundToInt (rate * 0.006)), waitLen = juce::roundToInt (rate * 0.03), look = zero ? 0 : ahead, lat = zero ? 0 : juce::roundToInt (os[(size_t) active]->getLatencyInSamples()), lag = zero ? juce::roundToInt (osZero[(size_t) active]->getLatencyInSamples()) : lat + ahead, dn = dryDelay.getNumSamples();
        float* x[2] { buf.getWritePointer (0, start), chans == 2 ? buf.getWritePointer (1, start) : nullptr }; bool over = false, bad = false; double pk = 0;
        for (int i = 0; i < n; ++i)
        {
            in += baseC * (gain0 (s.inputDb, inKey, inVal) - in); sideG += baseC * (gain0 (s.sideDb, sdKey, sdVal) - sideG); rumW += baseC * (s.rumble - rumW); hisW += baseC * (s.hiss - hisW);
            double v[2] {}; for (int c = 0; c < chans; ++c) { float q = x[c][i]; q = std::isfinite (q) ? juce::jlimit (-64.0f, 64.0f, q) : 0.0f; dryDelay.setSample (c, pos, q); dry.setSample (c, i, dryDelay.getSample (c, (pos + 2 * dn - lat - look) % dn)); reference.setSample (c, i, dryDelay.getSample (c, (pos + 2 * dn - lag) % dn)); v[c] = q * in; }
            if (chans == 2) { const double M = 0.5 * (v[0] + v[1]), S = 0.5 * (v[0] - v[1]) * sideG; v[0] = M + S; v[1] = M - S; }
            double e = 0;
            for (int c = 0; c < chans; ++c) { auto& k = ch[c]; v[c] += rumW * (k.rum.run (rumF, v[c]) - v[c]); v[c] += hisW * (k.his.run (hisF, v[c]) - v[c]); over |= std::abs (v[c]) >= 1.0; e = juce::jmax (e, v[c] * v[c]); work.setSample (c, i, (float) v[c]); cleanDelay.setSample (c, pos, (float) v[c]); clean.setSample (c, i, cleanDelay.getSample (c, (pos + dn - lat) % dn)); }
            if (chans == 1) work.setSample (1, i, 0.0f); inMs += vuC * (e - inMs); if (++pos == dn) pos = 0;
        }
        juce::dsp::AudioBlock<float> wb (work.getArrayOfWritePointers(), 2, (size_t) n); auto& over2 = zero ? *osZero[(size_t) active] : *os[(size_t) active]; auto up = over2.processSamplesUp (wb); t = goals (s); most = cut = 0;
        float* u[2] { up.getChannelPointer (0), up.getChannelPointer (1) }; const auto& ord = orders[(size_t) order];
        for (size_t i = 0; i < up.getNumSamples(); ++i)
        {
            bool shapes = false; for (size_t g = 0; g < nG; ++g) { const double d = t[g] - cur[g]; if (d != 0) { cur[g] = std::abs (d) < 1e-7 ? t[g] : cur[g] + glide * d; shapes |= (g >= gLow && g <= gHighS) || g == gAtk || g == gRel || g == gPeak; } }
            stale |= shapes; if (stale && (i & 15) == 0) { design(); stale = shapes; }
            double a[2] { u[0][i], u[1][i] };
            for (int k = 0; k < 4; ++k)
            {
                switch (ord[(size_t) k]) { case saturator: for (int c = 0; c < chans; ++c) a[c] = saturate (ch[c].sat, a[c]); break; case equalizer: for (int c = 0; c < chans; ++c) a[c] = equalize (ch[c], a[c]); break; case compressor: compress (a, chans); break; default: clip (a, chans); }
                modMs[(size_t) ord[(size_t) k]] += vuO * (juce::jmax (a[0] * a[0], a[1] * a[1]) - modMs[(size_t) ord[(size_t) k]]);
            }
            u[0][i] = (float) a[0]; if (chans == 2) u[1][i] = (float) a[1];
        }
        over2.processSamplesDown (wb);
        const double chT = anyOn (s), gdT = guarded (s), byT = s.bypass ? 0 : 1, clT = gain (s.ceiling), ouT = outGain (s);
        for (int i = 0; i < n; ++i)
        {
            out += baseC * (ouT - out); chain += baseC * (chT - chain); byp += baseC * (byT - byp); ceil += baseC * (clT - ceil); guard += baseC * (gdT - guard); if (std::abs (chT - chain) < 1e-6) chain = chT; if (std::abs (gdT - guard) < 1e-6) guard = gdT; if (std::abs (byT - byp) < 1e-7) byp = byT; for (size_t k = 0; k < 4; ++k) hear[k] += baseC * ((s.listen == (int) k ? 1.0 : 0.0) - hear[k]);
            double y[2] {}, d[2] {}, ref[2] {}, w[2] {}, big = 0;
            for (int c = 0; c < chans; ++c)
            {
                d[c] = dry.getSample (c, i); ref[c] = d[c] + byp * chain * (reference.getSample (c, i) - d[c]); const double cl = clean.getSample (c, i); double v = (cl + chain * (work.getSample (c, i) - cl)) * out; if (! std::isfinite (v)) { v = 0; bad = true; } w[c] = v; big = juce::jmax (big, std::abs (v));
            }
            const double g = 1 + guard * (lookAhead (big) - 1);
            for (int c = 0; c < chans; ++c)
            {
                double v = zero ? w[c] : hold.getSample (c, holdPos) * g; hold.setSample (c, holdPos, (float) w[c]);
                v += guard * (juce::jlimit (-ceil, ceil, v) - v); y[c] = d[c] + byp * (v - d[c]);
            }
            if (++holdPos == ahead) holdPos = 0;
            if (chans == 1) { y[1] = y[0]; d[1] = d[0]; }
            double fade = 1; if (ramp == Ramp::out) fade = 1 - (double) juce::jmin (++rampPos, fadeLen) / fadeLen; if (ramp == Ramp::wait) { fade = 0; if (++rampPos >= waitLen) { ramp = Ramp::in; rampPos = 0; } } else if (ramp == Ramp::in) { fade = (double) ++rampPos / fadeLen; if (rampPos >= fadeLen) ramp = Ramp::none; }
            fade = fade * fade * (3 - 2 * fade); const double M = 0.5 * (y[0] + y[1]), S = 0.5 * (y[0] - y[1]), e = juce::jmax (std::abs (y[0]), std::abs (y[1])); outMs += vuC * (e * e - outMs); pk = juce::jmax (pk, e);
            for (int c = 0; c < chans; ++c) x[c][i] = (float) (fade * (chans == 1 ? (1 - hear[3]) * y[0] + hear[3] * (y[0] - ref[0]) : hear[0] * y[c] + hear[1] * M + hear[2] * S + hear[3] * (y[c] - ref[c])));
        }
        if (bad) { reset(); inMs = outMs = 0; modMs.fill (0); }
        if (ramp == Ramp::out && rampPos >= fadeLen) { active = wantF; order = wantO; zero = s.zeroLatency; configureRate(); design(); reset(); cleanDelay.clear(); ramp = Ramp::wait; rampPos = 0; }
        auto put = [] (std::atomic<float>& a, double v) { a.store ((float) v, std::memory_order_relaxed); }; auto top = [] (std::atomic<float>& a, double v) { a.store (juce::jmax (a.load (std::memory_order_relaxed), (float) v), std::memory_order_relaxed); };
        put (m.inputDb, db (inMs)); put (m.outputDb, db (outMs)); put (m.outputPeak, db (pk * pk)); top (m.reductionDb, s.bypass ? 0 : most); top (m.clipDb, s.bypass ? 0 : cut); for (size_t k = 0; k < 4; ++k) put (m.moduleDb[k], db (modMs[k])); if (over || pk >= 1) m.overs.fetch_add (1, std::memory_order_relaxed);
    }
    static double gain0 (float dB, float& key, double& val) { if (dB != key) { key = dB; val = gain (dB); } return val; }

    double rate = 48000, osRate = 96000; int block = 512, chans = 2, active = 1, order = 0, pos = 0, rampPos = 0; Ramp ramp = Ramp::none; bool stale = false, zero = false;
    std::array<std::unique_ptr<juce::dsp::Oversampling<float>>, 4> os, osZero; juce::AudioBuffer<float> work, clean, dry, reference, dryDelay, cleanDelay; Chan ch[2];
    std::array<double, nG> t {}, cur {}; std::array<double, 4> hear { 1, 0, 0, 0 }, modMs {}; Biquad lowA, lowB, highA, highB, sideF, rumF, hisF; double lowG = 1;
    int ahead = 24, holdPos = 0, needPos = 0, smoothPos = 0; juce::AudioBuffer<float> hold; std::vector<double> need, smooth; double sum = 24, eased = 1, easeC = 0;
    double glide = 0, tuckL = 0, tuckA = 0, tuckR = 0, loC = 0, emC = 0, envC = 0, dcR = 1, quickC = 0, quickR = 0, slowC = 0, slowUp = 0, atkC = 0, relC = 0, srC = 0, avgC = 0, baseC = 0, vuC = 0, vuO = 0;
    double fast = 0, slow = 0, trans = 0, most = 0, cut = 0, in = 1, out = 1, sideG = 1, rumW = 0, hisW = 0, byp = 1, chain = 1, guard = 0, ceil = 1, inMs = 0, outMs = 0, inVal = 1, sdVal = 1; float inKey = 0, sdKey = 0;
};
} // namespace rl
