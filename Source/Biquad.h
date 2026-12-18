#pragma once
#include <cmath>
#include <complex>

// Filtre en cloche (RBJ peaking EQ), forme transposée II, 2 canaux.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] { 0, 0 }, z2[2] { 0, 0 };

    void setIdentity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }

    void setPeaking (double sr, double f, double gainDb, double q)
    {
        const double A  = std::pow (10.0, gainDb / 40.0);
        const double w0 = 2.0 * 3.14159265358979323846 * f / sr;
        const double al = std::sin (w0) / (2.0 * q);
        const double c  = std::cos (w0);
        const double a0 = 1.0 + al / A;
        b0 = (float) ((1.0 + al * A) / a0);
        b1 = (float) ((-2.0 * c) / a0);
        b2 = (float) ((1.0 - al * A) / a0);
        a1 = (float) ((-2.0 * c) / a0);
        a2 = (float) ((1.0 - al / A) / a0);
    }

    void setBandpass (double sr, double f, double q)   // gain 0 dB au centre
    {
        const double w0 = 2.0 * 3.14159265358979323846 * f / sr;
        const double al = std::sin (w0) / (2.0 * q), c = std::cos (w0), a0 = 1.0 + al;
        b0 = (float) (al / a0); b1 = 0.f; b2 = (float) (-al / a0);
        a1 = (float) ((-2.0 * c) / a0); a2 = (float) ((1.0 - al) / a0);
    }

    void process (float* d, int n, int ch)
    {
        float s1 = z1[ch], s2 = z2[ch];
        for (int i = 0; i < n; ++i)
        {
            const float x = d[i];
            const float y = b0 * x + s1;
            s1 = b1 * x - a1 * y + s2;
            s2 = b2 * x - a2 * y;
            d[i] = y;
        }
        z1[ch] = s1; z2[ch] = s2;
    }

    double magnitudeDb (double f, double sr) const
    {
        const double w = 2.0 * 3.14159265358979323846 * f / sr;
        const std::complex<double> e1 = std::polar (1.0, -w), e2 = std::polar (1.0, -2.0 * w);
        const auto num = (double) b0 + (double) b1 * e1 + (double) b2 * e2;
        const auto den = 1.0 + (double) a1 * e1 + (double) a2 * e2;
        return 20.0 * std::log10 (std::max (1e-9, std::abs (num / den)));
    }
};
