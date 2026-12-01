// Shared, immutable UI resources (fonts, Blender bitmap layers, membrane basis). One instance is shared by
// all open editors via juce::SharedResourcePointer and released when the last editor closes.
#pragma once
#include "Theme.h"
#include <vector>

namespace ui
{
struct MembraneBasis
{
    static constexpr int N = 200;                 // simulation grid (N x N); drawn scaled into the porthole
    static constexpr int numModes = 9;            // J0a, J0b, J3c, J3s, J5c, J5s, J7c, J7s, ripple
    std::array<std::vector<float>, numModes> mode;
    std::vector<float> radius;                    // u = r / R per cell (>1 outside)
    void build();
};

class Assets
{
public:
    Assets();

    juce::Font slab (float px) const;
    juce::Font mono (float px, int weight = 1) const;   // 0 medium, 1 semibold, 2 bold
    juce::Font sans (float px) const { return mono (px, 1); }

    const juce::Image& background() const noexcept { return bg; }       // 2x, 3200 x 2000, no live elements
    const juce::Image& keyDown (int i) const noexcept { return keyDownImg[(size_t) i]; }
    const juce::Image& chipDown (int i) const noexcept { return chipDownImg[(size_t) i]; }
    const MembraneBasis& membrane() const noexcept { return basis; }
    bool ok() const noexcept { return bg.isValid(); }

private:
    juce::Typeface::Ptr tfSlab, tfMed, tfSemi, tfBold;
    juce::Image bg;
    std::array<juce::Image, 5> keyDownImg;
    std::vector<juce::Image> chipDownImg;
    MembraneBasis basis;
};
} // namespace ui
