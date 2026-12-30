#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Every EQ shape, as plain maths. The sound engine, the graph and Match all use these, so what you see is what you hear.
namespace rl
{
constexpr double pi = 3.14159265358979323846;
inline double db (double power) { return 10.0 * std::log10 (std::max (power, 1.0e-30)); }

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double magDb (double w) const
    {
        const double c = std::cos (w), s = std::sin (w), c2 = std::cos (2 * w), s2 = std::sin (2 * w);
        const double nr = b0 + b1 * c + b2 * c2, ni = b1 * s + b2 * s2, dr = 1 + a1 * c + a2 * c2, di = a1 * s + a2 * s2;
        return db ((nr * nr + ni * ni) / (dr * dr + di * di));
    }
    Biquad inverse() const { return { 1 / b0, a1 / b0, a2 / b0, b1 / b0, b2 / b0 }; }
};
struct State { double z1 = 0, z2 = 0; double run (const Biquad& c, double x) { const double y = c.b0 * x + z1; z1 = c.b1 * x - c.a1 * y + z2; z2 = c.b2 * x - c.a2 * y; return y; } };

// Analogue shapes (power gain).
inline double bellPower (double x, double gainDb, double octaves)
{
    const double A = std::pow (10.0, gainDb / 40), n = std::pow (2.0, octaves), Q = std::sqrt (n) / (n - 1), r = (1 - x * x) * (1 - x * x);
    return (r + (x * A / Q) * (x * A / Q)) / (r + (x / (A * Q)) * (x / (A * Q)));
}
inline double shelfPower (double x, double gainDb) { const double g = std::pow (10.0, gainDb / 20); return (1 + x * x * g) / (1 + x * x / g); }
inline double cutPower (double x, int order) { return 1 / (1 + std::pow (x, 2 * order)); } // x = f/fc for a high cut, fc/f for a low cut

// Digital version of a shape: exact at zero, at the top of the band and at one point between.
template <typename Shape> Biquad match (double w0, double zeta, Shape&& power)
{
    const double wp = std::min (w0, 0.9 * pi), w1 = w0 < 0.6 * pi ? w0 : 0.6 * pi;
    const double a2 = std::exp (-2 * zeta * wp), a1 = -2 * std::exp (-zeta * wp) * (zeta < 1 ? std::cos (std::sqrt (1 - zeta * zeta) * wp) : std::cosh (std::sqrt (zeta * zeta - 1) * wp));
    const double A0 = (1 + a1 + a2) * (1 + a1 + a2), A1 = (1 - a1 + a2) * (1 - a1 + a2), A2 = -4 * a2;
    const double s = std::sin (w1 / 2), p1 = s * s, p0 = 1 - p1, p2 = 4 * p0 * p1;
    const double B0 = A0 * power (0.0), B1 = A1 * power (pi), B2 = (power (w1) * (A0 * p0 + A1 * p1 + A2 * p2) - B0 * p0 - B1 * p1) / p2;
    const double W = 0.5 * (std::sqrt (B0) + std::sqrt (B1)), b0 = 0.5 * (W + std::sqrt (std::max (0.0, W * W + B2)));
    return { b0, 0.5 * (std::sqrt (B0) - std::sqrt (B1)), -B2 / (4 * b0), a1, a2 };
}
inline Biquad bell (double fs, double f0, double gainDb, double octaves)
{
    if (std::abs (gainDb) < 1.0e-4) return {};
    const double g = std::abs (gainDb), w0 = 2 * pi * f0 / fs, n = std::pow (2.0, octaves), Q = std::sqrt (n) / (n - 1);
    const auto up = match (w0, 1 / (2 * std::pow (10.0, g / 40) * Q), [&] (double w) { return bellPower (w / w0, g, octaves); });
    return gainDb > 0 ? up : up.inverse();
}
// One-pole high shelf, exact at both ends.
inline Biquad shelf (double fs, double f0, double gainDb)
{
    if (std::abs (gainDb) < 1.0e-4) return {};
    const double g = std::abs (gainDb), w0 = 2 * pi * f0 / fs, p = std::exp (-w0 * std::pow (10.0, g / 40));
    const double n0 = 1 - p, n1 = (1 + p) * std::sqrt (shelfPower (pi / w0, g));
    const Biquad up { 0.5 * (n0 + n1), 0.5 * (n0 - n1), 0, -p, 0 };
    return gainDb > 0 ? up : up.inverse();
}
inline Biquad highCut (double fs, double fc, int order)
{
    const double w0 = 2 * pi * fc / fs;
    if (order == 1) { const double p = std::exp (-w0), n0 = 1 - p, n1 = (1 + p) * std::sqrt (cutPower (pi / w0, 1)); return { 0.5 * (n0 + n1), 0.5 * (n0 - n1), 0, -p, 0 }; }
    return match (w0, std::sqrt (0.5), [&] (double w) { return cutPower (w / w0, 2); });
}
inline Biquad lowCut (double fs, double fc, int order)
{
    const double t = std::tan (pi * fc / fs);
    if (order == 1) return { 1 / (1 + t), -1 / (1 + t), 0, (t - 1) / (1 + t), 0 };
    const double n = 1 / (1 + std::sqrt (2.0) * t + t * t); return { n, -2 * n, n, 2 * (t * t - 1) * n, (1 - std::sqrt (2.0) * t + t * t) * n };
}

// Two-pole high shelf: twice as steep as shelfPower.
inline double steepPower (double x, double gainDb) { const double g = std::pow (10.0, gainDb / 20), q = x * x * x * x; return (1 + q * g) / (1 + q / g); }
inline Biquad steepShelf (double fs, double f0, double gainDb)
{
    if (std::abs (gainDb) < 1.0e-4) return {};
    const double g = std::abs (gainDb), w0 = 2 * pi * f0 / fs;
    const auto up = match (w0 * std::pow (10.0, g / 80), std::sqrt (0.5), [&] (double w) { return steepPower (w / w0, g); });
    return gainDb > 0 ? up : up.inverse();
}
} // namespace rl
