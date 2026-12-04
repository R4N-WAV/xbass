#include "Assets.h"
#include "BinaryData.h"
#include <cmath>

namespace ui
{

Assets::Assets()
{
    tfReg  = juce::Typeface::createSystemTypefaceFor (BinaryData::XPantographRegular_ttf, BinaryData::XPantographRegular_ttfSize);
    tfBold = juce::Typeface::createSystemTypefaceFor (BinaryData::XPantographBold_ttf, BinaryData::XPantographBold_ttfSize);
    bg = juce::ImageCache::getFromMemory (BinaryData::skin_on_jpg, BinaryData::skin_on_jpgSize);
    glass = juce::ImageFileFormat::loadFrom (BinaryData::vflux_glass_png, BinaryData::vflux_glass_pngSize);

    // the alternative renders are only needed for crops: decode, crop, let them go
    const float s = bg.isValid() ? (float) bg.getWidth() / (float) L::W : 2.0f;
    auto crop = [s] (const juce::Image& from, juce::Rectangle<float> windowRect) -> Crop
    {
        if (! from.isValid()) return {};
        const auto px = (windowRect * s).getSmallestIntegerContainer().getIntersection (from.getBounds());
        return { from.getClippedImage (px).createCopy(), px.toFloat() / s };
    };
    const auto down = juce::ImageFileFormat::loadFrom (BinaryData::skin_down_jpg, BinaryData::skin_down_jpgSize);
    for (int i = 0; i < 5; ++i) keys[(size_t) i] = crop (down, skin::toWindow (L::sectionKey (i).expanded (6), skin::panel));
    for (int i = 0; i < 9; ++i) chips[(size_t) i] = crop (down, skin::toWindow (L::chip (i).expanded (3), skin::panel));
    for (int i = 0; i < 3; ++i) nav[(size_t) i] = crop (down, skin::toWindow (L::navKey (i).expanded (6), skin::panel));
    voice = crop (down, skin::toWindow (L::voiceToggle().withSizeKeepingCentre (34, 44), skin::panel));
    const auto off = juce::ImageFileFormat::loadFrom (BinaryData::skin_off_jpg, BinaryData::skin_off_jpgSize);
    power = crop (off, skin::powerSwitch().getUnion (skin::pilot()).expanded (6));
    basis.build();
}

juce::Font Assets::font (float px, bool bold) const
{
    return juce::Font (juce::FontOptions (bold ? tfBold : tfReg).withPointHeight (px));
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
