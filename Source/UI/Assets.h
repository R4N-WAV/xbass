// Shared, immutable UI resources (fonts, the rendered 3D unit and its pressed / power-off crops, V-FLUX basis).
// One instance is shared by all open editors via juce::SharedResourcePointer and released when the last editor closes.
#pragma once
#include "Theme.h"
#include <vector>

namespace ui
{
struct MembraneBasis
{
    static constexpr int N = 200;                 // simulation grid (N x N); drawn scaled into the V-FLUX vessel
    static constexpr int numModes = 9;            // J0a, J0b, J3c, J3s, J5c, J5s, J7c, J7s, ripple
    std::array<std::vector<float>, numModes> mode;
    std::vector<float> radius;                    // u = r / R per cell (>1 outside)
    void build();
};

// a crop of one of the alternative renders, placed in window units
struct Crop { juce::Image img; juce::Rectangle<float> rect; bool isValid() const { return img.isValid(); } };

class Assets
{
public:
    Assets();

    juce::Font font (float px, bool bold) const;                              // X Pantograph
    juce::Font slab (float px) const { return font (px, true); }
    juce::Font mono (float px, int weight = 1) const { return font (px, weight >= 1); }
    juce::Font sans (float px) const { return font (px, true); }

    const juce::Image& background() const noexcept { return bg; }              // 3200 x 2000, the unit at rest
    const juce::Image& glassOverlay() const noexcept { return glass; }         // in front of the V-FLUX liquid: tube glass, clamps (straight alpha)
    const Crop& advDown() const noexcept { return adv; }                       // ADVANCED key (pressed)
    const Crop& chipDown (int i) const noexcept { return chips[(size_t) i]; }  // category chips (pressed, red)
    const Crop& navDown (int i) const noexcept { return nav[(size_t) i]; }     // PREV / NEXT / SAVE (pressed)
    const Crop& voicePoly() const noexcept { return voice; }                   // MONO/POLY toggle in the POLY position
    const Crop& powerOff() const noexcept { return power; }                    // top-cover switch off + pilot dark
    const MembraneBasis& membrane() const noexcept { return basis; }
    bool ok() const noexcept { return bg.isValid(); }

private:
    juce::Typeface::Ptr tfReg, tfBold;
    juce::Image bg, glass;
    std::array<Crop, 9> chips;
    std::array<Crop, 3> nav;
    Crop voice, power, adv;
    MembraneBasis basis;
};
} // namespace ui
