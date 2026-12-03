// PROJECT X - design tokens and layout. All coordinates are in design pixels of the 1600 x 1000 layout
// (identical to design/concepts/concept_d_project_x.py). The editor scales the whole layout uniformly.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

namespace ui
{
namespace col
{
    inline const juce::Colour paper { 0xffE6E6E4 }, rule { 0xffC4C4C0 }, ink { 0xff565656 }, inkDark { 0xff3A3A3A },
        inkSoft { 0xff8A8A86 }, counter { 0xff171513 }, counterTxt { 0xffF2EFE6 }, cream { 0xffEDE6CF },
        teal { 0xff3F9C91 }, red { 0xffC2412F }, blue { 0xff6E9ACB }, green { 0xff2D7853 }, white { 0xffF1F0EC },
        lamp { 0xffF0A43A }, trace { 0xffE9E2CF }, meterTrack { 0xffB8B09D }, searchHint { 0xff9D978C },
        smoke { 0xff2A2118 };
}

namespace L
{
    constexpr int W = 1600, H = 1000;
    inline const juce::Rectangle<int> browser { 16, 16, 292, 968 }, controls { 1212, 16, 372, 968 },
        header { 324, 16, 872, 64 }, wave { 324, 790, 428, 108 }, spec { 768, 790, 428, 108 },
        mapping { 1228, 724, 340, 244 }, logo { 36, 20, 120, 90 }, search { 34, 120, 256, 32 },
        detail { 324, 92, 872, 690 };
    inline const juce::Point<int> poolC { 760, 440 };
    constexpr int poolR = 300;
    constexpr int secY = 914, secH = 44;
    constexpr float secW = (872.0f - 4 * 8) / 5.0f;
    constexpr int knobX = 1294, knobR = 52;
    constexpr std::array<int, 3> knobY { 132, 300, 468 };
    inline const juce::Point<int> outC { 1272, 640 };
    constexpr int outR = 22;
    constexpr int rowY0 = 236, rowH = 34, rowsBottom = 918;

    inline juce::Rectangle<int> sectionKey (int i) { return { (int) std::round (324 + i * (secW + 8)), secY, (int) secW, secH }; }
    inline juce::Rectangle<int> scopeGlass (juce::Rectangle<int> r) { return { r.getX() + 10, r.getY() + 26, r.getWidth() - 20, r.getHeight() - 36 }; }

    // the label set the chassis chips were rendered with (geometry only; captions are drawn natively)
    inline juce::StringArray chipGeometry() { return { "ALL", "SUB", "808", "ANALOG", "REESE", "PLUCK", "GROWL", "FM", "MODAL" }; }

    // category chips: same flow as the Blender scene
    inline std::vector<std::pair<juce::String, juce::Rectangle<int>>> chips (const juce::StringArray& cats)
    {
        std::vector<std::pair<juce::String, juce::Rectangle<int>>> out;
        float cx = 34, cy = 166;
        for (auto& c : cats)
        {
            const float w = 16.0f + 7.4f * (float) c.length();
            if (cx + w > 16 + 292 - 18) { cx = 34; cy += 30; }
            out.push_back ({ c, juce::Rectangle<float> (cx, cy, w, 24).getSmallestIntegerContainer() });
            cx += w + 6;
        }
        return out;
    }
}

// rotary geometry shared by every knob: 135 deg (lower-left) to 405 deg, clockwise, screen coords
inline float knobAngle (float proportion) { return juce::degreesToRadians (135.0f + 270.0f * juce::jlimit (0.0f, 1.0f, proportion)); }
} // namespace ui
