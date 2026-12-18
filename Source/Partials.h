#pragma once
#include <juce_core/juce_core.h>

namespace partial
{
    constexpr int perBank = 7;
    constexpr int numPartials = 14;      // 0..6 = H1..H7, 7..13 = I1..I7

    inline bool isHarmonic (int i) { return i < perBank; }

    // H1..H7 = 1x..7x la fondamentale. I1..I7 = 1.5x..7.5x (partiels entre deux harmoniques).
    inline float ratio (int i) { return isHarmonic (i) ? (float) (i + 1) : (float) (i - perBank) + 1.5f; }

    inline juce::String label (int i)
    {
        return juce::String (isHarmonic (i) ? "H" : "I") + juce::String (i % perBank + 1);
    }
    inline juce::String id (int i, const char* suffix)
    {
        return label (i).toLowerCase() + "_" + suffix;
    }

    inline const juce::StringArray& timeResLabels() { static const juce::StringArray a { "5 ms", "10 ms", "25 ms", "50 ms", "100 ms" }; return a; }
    inline int timeResMs (int idx) { static const int v[] { 5, 10, 25, 50, 100 }; return v[juce::jlimit (0, 4, idx)]; }
    inline const juce::StringArray& gainResLabels() { static const juce::StringArray a { "0.1 dB", "0.25 dB", "0.5 dB", "1 dB" }; return a; }
    inline float gainResDb (int idx) { static const float v[] { 0.1f, 0.25f, 0.5f, 1.0f }; return v[juce::jlimit (0, 3, idx)]; }
}
