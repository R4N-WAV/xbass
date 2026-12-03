#include "Assets.h"
#include "BinaryData.h"
#include <cmath>

namespace ui
{
static juce::StringArray categoryNames() { return { "ALL", "SUB", "808", "ANALOG", "REESE", "PLUCK", "GROWL", "FM", "MODAL" }; }

Assets::Assets()
{
    tfSlab = juce::Typeface::createSystemTypefaceFor (BinaryData::AlfaSlabOneRegular_ttf, BinaryData::AlfaSlabOneRegular_ttfSize);
    tfMed  = juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexMonoMedium_ttf, BinaryData::IBMPlexMonoMedium_ttfSize);
    tfSemi = juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexMonoSemiBold_ttf, BinaryData::IBMPlexMonoSemiBold_ttfSize);
    tfBold = juce::Typeface::createSystemTypefaceFor (BinaryData::IBMPlexMonoBold_ttf, BinaryData::IBMPlexMonoBold_ttfSize);

    bg = juce::ImageCache::getFromMemory (BinaryData::bg_up_jpg, BinaryData::bg_up_jpgSize);
    // the "down" render is only needed for the key/chip crops: decode, crop, let it go
    const auto down = juce::ImageFileFormat::loadFrom (BinaryData::bg_down_jpg, BinaryData::bg_down_jpgSize);
    if (down.isValid())
    {
        for (int i = 0; i < 5; ++i)
            keyDownImg[(size_t) i] = down.getClippedImage (L::sectionKey (i) * 2).createCopy();
        for (auto& [name, r] : L::chips (categoryNames()))
            chipDownImg.push_back (down.getClippedImage (r.expanded (2) * 2).createCopy());
    }
    basis.build();
}

juce::Font Assets::slab (float px) const
{
    return juce::Font (juce::FontOptions (tfSlab).withPointHeight (px));
}

juce::Font Assets::mono (float px, int weight) const
{
    auto tf = weight == 0 ? tfMed : weight == 1 ? tfSemi : tfBold;
    return juce::Font (juce::FontOptions (tf).withPointHeight (px));
}

// ---------------------------------------------------------------- membrane: circular-membrane vibration modes
static double besselJ (int n, double x)
{
    double s = 0.0;
    constexpr int steps = 48;
    for (int k = 0; k < steps; ++k)
    {
        const double t = juce::MathConstants<double>::pi * (k + 0.5) / steps;
        s += std::cos (n * t - x * std::sin (t));
    }
    return s / steps;
}

void MembraneBasis::build()
{
    const int n2 = N * N;
    for (auto& m : mode) m.assign ((size_t) n2, 0.0f);
    radius.assign ((size_t) n2, 2.0f);
    for (int y = 0; y < N; ++y)
        for (int x = 0; x < N; ++x)
        {
            const double fx = (x + 0.5) / N * 2.0 - 1.0, fy = (y + 0.5) / N * 2.0 - 1.0;
            const double u = std::sqrt (fx * fx + fy * fy);
            const size_t i = (size_t) (y * N + x);
            radius[i] = (float) u;
            if (u > 1.02) continue;
            const double uu = std::min (1.0, u), th = std::atan2 (fy, fx), win = 1.0 - std::pow (uu, 8.0);
            const double j3 = besselJ (3, 9.761 * uu), j5 = besselJ (5, 12.0 * uu), j7 = besselJ (7, 15.0 * uu);
            mode[0][i] = (float) (besselJ (0, 2.405 * uu) * win);       // (0,1) fundamental swell
            mode[1][i] = (float) (besselJ (0, 5.520 * uu) * win);       // (0,2) ring
            mode[2][i] = (float) (j3 * std::cos (3 * th) * win); mode[3][i] = (float) (j3 * std::sin (3 * th) * win);
            mode[4][i] = (float) (j5 * std::cos (5 * th) * win); mode[5][i] = (float) (j5 * std::sin (5 * th) * win);
            mode[6][i] = (float) (j7 * std::cos (7 * th) * win); mode[7][i] = (float) (j7 * std::sin (7 * th) * win);
            mode[8][i] = (float) (std::sin (48.0 * uu) * std::exp (-2.5 * uu) * win);   // transient ripple
        }
}
} // namespace ui
