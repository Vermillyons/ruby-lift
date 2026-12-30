// input, saturation, character, low, curve, high, curve, voice, threshold, makeup, mix, clip drive, ceiling, clip mode, output, order, side, mid only
inline std::vector<Preset> presetTable()
{
    const auto X = Edition::mix, M = Edition::master;
    return {
        { X, "Vocals", "Modern R&B Vocal",  make (0, 25, -30, 0.5f, 2, 3, 1,    0, -24, 4, 100, 0, -1, 1, 0.9f) },
        { X, "Vocals", "Thick Lead",        make (0, 45, -50, 2, 2, 1, 0,       0, -28, 6, 100, 0, -1, 1, 1.1f) },
        { X, "Vocals", "Aggressive Vocal",  make (0, 65, 40, 0, 1, 2.5f, 0,     2, -28, 7, 85, 3, -1, 0, 0) },
        { X, "Vocals", "Smooth Vocal",      make (0, 15, -60, 1, 2, 1.5f, 2,    1, -24, 3, 100, 0, -1, 1, 0) },
        { X, "Vocals", "Vocal Density",     make (0, 50, 0, 1, 2, 1.5f, 1,      0, -32, 9, 55, 1, -1, 1, -0.6f) },
        { X, "Drums",  "Punchy Drums",      make (0, 20, 20, 2, 1, 1.5f, 1,     1, -20, 3, 80, 3, -0.5f, 2, -4.6f) },
        { X, "Drums",  "Drum Bus Glue",     make (0, 30, -20, 1.5f, 1, 1, 2,    1, -24, 4, 100, 1, -0.5f, 0, -2.1f) },
        { X, "Drums",  "Aggressive Drums",  make (0, 60, 50, 2.5f, 1, 2.5f, 1,  3, -26, 7, 70, 5, -0.5f, 3, -5.1f) },
        { X, "Synths", "Thick Synth",       make (0, 55, -20, 2.5f, 2, 0.5f, 1, 0, -26, 4, 100, 0, -1, 1, 1.6f) },
        { X, "Synths", "Forward Synth",     make (0, 40, 30, 0, 1, 3, 0,        2, -22, 4, 100, 1, -1, 0, 1.3f, 0, 1.5f) },
        { X, "Synths", "Saturated Bass",    make (0, 80, 10, 3, 1, 0, 1,        0, -26, 5, 100, 2, -1, 1, -2.2f, 1) },
        { X, "Bus",    "Mix Bus Glue",      make (0, 10, -40, 0.5f, 1, 1, 2,    1, -20, 1.5f, 100, 0, -0.5f, 0, 0) },
        { X, "Bus",    "Analog Density",    make (0, 60, -70, 1, 2, 0.5f, 1,    0, -22, 2.5f, 60, 0, -0.5f, 1, 0) },
        { X, "Bus",    "Transient Control", make (0, 0, 0, 0, 1, 0, 1,          2, -20, 2, 100, 5, -1, 2, 1.5f, 2) },
        { M, "Master", "Transparent Master",    make (0, 5, 0, 0.25f, 1, 0.5f, 2,  1, -12, 0.5f, 100, 1, -0.3f, 4, -0.5f) },
        { M, "Master", "Loud and Punchy",       make (0, 15, 20, 0.75f, 0, 1, 2,   1, -16, 1.25f, 80, 6, -0.3f, 4, -5) },
        { M, "Master", "Dense Electronic Master", make (0, 35, 10, 1.25f, 0, 1.25f, 1, 0, -18, 2.5f, 100, 6, -0.3f, 0, -4, 0, 0.75f) },
        { M, "Master", "Smooth Limiting",       make (0, 5, -40, 0.5f, 2, 0.5f, 1, 0, -14, 1, 100, 5, -0.5f, 1, -3) },
        { M, "Master", "Aggressive Master",     make (0, 40, 40, 1, 1, 1.5f, 1,    2, -16, 1.5f, 70, 7, -0.2f, 3, -5) },
        { M, "Master", "Glue and Density",      make (0, 30, -30, 0.75f, 2, 0.5f, 1, 1, -19, 2.5f, 100, 3, -0.3f, 1, -2.5f, 1) },
        { M, "Master", "Subtle Analog Finish",  make (0, 20, -80, 0.5f, 2, 0.75f, 2, 0, -9, 0, 100, 0, -0.5f, 1, 1) },
    };
}
