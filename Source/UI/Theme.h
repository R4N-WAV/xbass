// X 0.3.1 - design tokens and layout of the 3D unit.
// Panel coordinates ("panel px", 1600 x 1000) are those of the Blender scene design/concepts_031/x_unit.py (its L dict).
// The faceplate is rendered square to the camera, so panel px map to the window by one scale + offset per depth plane
// (Source/UI/SkinGeometry.h, written by the scene). Every native control is laid out here in panel px.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include "SkinGeometry.h"

namespace ui
{
namespace col
{
    // legacy names kept for the detail controls; the 3D unit's palette is below
    inline const juce::Colour paper { 0xffE6E6E4 }, rule { 0xffC4C4C0 }, ink { 0xff565656 }, inkDark { 0xff3A3A3A },
        inkSoft { 0xff8A8A86 }, counter { 0xff171513 }, counterTxt { 0xffF2EFE6 }, cream { 0xffEDE6CF },
        teal { 0xff3F9C91 }, red { 0xffC2412F }, blue { 0xff6E9ACB }, green { 0xff2D7853 }, white { 0xffF1F0EC },
        lamp { 0xffF0A43A }, trace { 0xffE9E2CF }, meterTrack { 0xffB8B09D }, searchHint { 0xff9D978C },
        smoke { 0xff2A2118 };

    inline const juce::Colour amber { 0xffF0A43A }, amberDim { 0xff7A5022 }, amberFaint { 0xff3E2A12 }, glass { 0xff0E0D0B },
        legend { 0xff24221F }, legendSoft { 0xff5D574E }, card { 0xffE9E1C8 }, phosphor { 0xff7CF2A6 }, pointer { 0xffF1EDE0 },
        keyInk { 0xffF1EDE0 };
    // 0.5.2 (U1, owner's reference crop): warm ivory plate, warm shadow, readout black; orange-red = selection only,
    // amber = readouts only
    inline const juce::Colour ivory { 0xffDDD3C9 }, ivoryShadow { 0xffD7CBBF }, readoutBlack { 0xff0A0603 }, select { 0xffD8492B };
}

// one depth plane of the faceplate: window = panel * scale + offset
struct Plane { float scale, ox, oy; };

namespace L
{
    constexpr int W = 1600, H = 1000;      // panel px and plugin window units (the window is 1600 x 1000 too)

    inline const juce::Rectangle<int> logo { 48, 48, 272, 88 }, search { 48, 172, 272, 32 }, chips { 48, 220, 272, 82 },
        list { 48, 320, 272, 572 }, listnav { 48, 914, 272, 38 }, header { 352, 74, 496, 64 }, note { 872, 74, 120, 64 },
        tune { 1016, 74, 120, 64 }, keys { 620, 838, 328, 44 }, vu { 1248, 48, 304, 160 }, map { 1248, 872, 304, 80 },
        detail { 364, 156, 840, 592 };
    inline const juce::Point<float> voice { 1180, 104 }, dome { 784, 452 }, crt1 { 484, 850 }, crt2 { 1084, 850 },
        rel { 1324, 760 }, out { 1476, 760 };
    constexpr float domeR = 232, liquidR = 222, crtR = 70, macroR = 56, smallR = 32;
    constexpr std::array<float, 3> macroY { 312, 472, 632 };
    constexpr float macroX = 1324;
    inline const juce::Rectangle<int> macroWin (int i) { return { 1420, (int) macroY[(size_t) i] - 8, 132, 38 }; }

    inline float chipW() { return (272.0f - 16.0f) / 3.0f; }
    inline juce::Rectangle<float> chip (int i) { return { 48.0f + (float) (i % 3) * (chipW() + 8.0f), 220.0f + (float) (i / 3) * 30.0f, chipW(), 22.0f }; }
    inline juce::Rectangle<float> navKey (int i) { return { 48.0f + (float) i * (chipW() + 8.0f), 914.0f, chipW(), 38.0f }; }
    inline juce::Rectangle<float> sectionKey (int i) { return { 620.0f + (float) i * 68.0f, 838.0f, 56.0f, 44.0f }; }
    inline juce::Point<float> sectionLamp (int i) { return { 620.0f + (float) i * 68.0f + 28.0f, 824.0f }; }
    inline juce::Rectangle<float> voiceToggle() { return juce::Rectangle<float> (36, 70).withCentre (voice); }
    // 0.5.2 centre plate (rendered in the scene with XUNIT_LAYOUT=052; the same rectangles as C52 in x_unit.py)
    inline juce::Rectangle<float> advKey() { return { 700, 884, 168, 44 }; }

    // VU meter: pivot hidden below the window, scale radius 104 (x_unit.py), needle from 30 to 114 px
    inline const juce::Point<float> vuPivot { 1400, 214 };
    inline float vuAngleDeg (float vuLinear)   // 142 deg = -20 VU ... 38 deg = +3 VU (same law as the printed scale)
    {
        const float ref = std::pow (10.0f, 3.0f / 20.0f);
        return 142.0f - 104.0f * std::pow (juce::jlimit (0.0f, ref, vuLinear) / ref, 0.75f);
    }

    // category chips, in the order they are printed on the faceplate
    inline juce::StringArray chipNames() { return { "ALL", "808", "SUB", "ANALOG", "DIGITAL", "FINGER", "PICK", "SYNTH", "MODAL" }; }
    // 0.4.0: nine chips (fixed by the artwork), synth-bass first. String categories share chips; the list shows each preset's own category.
    inline bool chipMatches (const juce::String& chip, const juce::String& category)
    {
        if (chip == "ALL" || chip == category) return true;
        if (chip == "FINGER") return category == "FRETLESS" || category == "MUTED";
        if (chip == "PICK") return category == "SLAP" || category == "DRIVEN";
        if (chip == "SYNTH") return category == "POLY";
        return false;
    }
}

namespace skin
{
    inline constexpr Plane plane (int p) { return { geo::planes[p][0], geo::planes[p][1], geo::planes[p][2] }; }
    enum : int { panel = 0, glass, liquid, crt, vuNeedle, keyTop, capTop, toggleTip, plate, tube };
    inline juce::AffineTransform transform (int p = panel) { const auto q = plane (p); return juce::AffineTransform::scale (q.scale).translated (q.ox, q.oy); }
    inline juce::Point<float> toWindow (juce::Point<float> pp, int p = panel) { const auto q = plane (p); return { pp.x * q.scale + q.ox, pp.y * q.scale + q.oy }; }
    inline juce::Rectangle<float> toWindow (juce::Rectangle<float> r, int p = panel) { return { toWindow (r.getTopLeft(), p), toWindow (r.getBottomRight(), p) }; }
    // a point (or rectangle) on another depth plane, expressed in panel px (so it can be drawn inside the panel-plane component)
    inline juce::Point<float> lift (juce::Point<float> pp, int p)
    {
        const auto q = plane (p), b = plane (panel);
        return { (pp.x * q.scale + q.ox - b.ox) / b.scale, (pp.y * q.scale + q.oy - b.oy) / b.scale };
    }
    inline juce::Rectangle<float> liftRect (juce::Rectangle<float> r, int p) { return { lift (r.getTopLeft(), p), lift (r.getBottomRight(), p) }; }
    inline juce::Rectangle<float> fromWindow (juce::Rectangle<float> r, int p = panel)
    {
        const auto q = plane (p);
        return { (r.getX() - q.ox) / q.scale, (r.getY() - q.oy) / q.scale, r.getWidth() / q.scale, r.getHeight() / q.scale };
    }
    inline juce::Rectangle<float> powerSwitch() { return { geo::power[0], geo::power[1], geo::power[2], geo::power[3] }; }
    inline juce::Rectangle<float> pilot() { return { geo::pilot[0], geo::pilot[1], geo::pilot[2], geo::pilot[3] }; }
    inline juce::Rectangle<float> glassOverlay() { return { geo::glassRect[0], geo::glassRect[1], geo::glassRect[2], geo::glassRect[3] }; }
}

// rotary geometry shared by every knob: 135 deg (lower-left) to 405 deg, clockwise, screen coords
inline float knobAngle (float proportion) { return juce::degreesToRadians (135.0f + 270.0f * juce::jlimit (0.0f, 1.0f, proportion)); }
} // namespace ui
