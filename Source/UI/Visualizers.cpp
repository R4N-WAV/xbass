#include "Visualizers.h"
#include <cmath>

namespace ui
{
MembraneView::MembraneView (const Assets& a, AnalysisTap& t, std::atomic<float>* motionParam)
    : assets (a), tap (t), motion (motionParam)
{
    img = juce::Image (juce::Image::RGB, MembraneBasis::N, MembraneBasis::N, true);
    render();
}

void MembraneView::advance (double dt)
{
    const float sub = tap.subEnv.load (std::memory_order_relaxed);
    const float low = tap.lowEnv.load (std::memory_order_relaxed);
    const float high = tap.highEnv.load (std::memory_order_relaxed);
    const float tr = tap.transient.load (std::memory_order_relaxed);
    const float mo = motion != nullptr ? motion->load (std::memory_order_relaxed) * 0.01f : 0.0f;
    const int note = tap.note.load (std::memory_order_relaxed);
    const float target[4] = { std::sqrt (juce::jlimit (0.0f, 1.0f, sub * 2.2f)), std::sqrt (juce::jlimit (0.0f, 1.0f, low * 3.0f)),
                              std::sqrt (juce::jlimit (0.0f, 1.0f, high * 4.0f)), juce::jlimit (0.0f, 1.0f, tr * 10.0f) };
    for (int i = 0; i < 4; ++i)   // fast rise, slower settle: the surface relaxes naturally after the note
        sm[i] += (target[i] - sm[i]) * (target[i] > sm[i] ? 0.55f : 0.10f);

    const double noteHz = note >= 0 ? 440.0 * std::pow (2.0, (note - 69) / 12.0) : 55.0;
    const double speed = reducedMotion ? 0.0 : 1.0;
    phase += dt * (1.6 + noteHz / 45.0) * juce::MathConstants<double>::twoPi * speed;
    rot += dt * (0.15 + 1.8 * mo) * speed;
    idle += dt * 0.5 * speed;

    const float breath = 0.06f + 0.02f * (float) std::sin (idle);
    amp[0] = (0.95f * sm[0]) * (float) std::cos (phase) + breath;
    amp[1] = 0.45f * sm[1] * (float) std::cos (phase * 1.73 + 0.5) + 0.03f;
    const double c3 = std::cos (3 * rot), s3 = std::sin (3 * rot), c5 = std::cos (5 * rot * 0.7), s5 = std::sin (5 * rot * 0.7);
    const float a3 = 0.30f * sm[2] * (float) std::cos (phase * 2.4) + 0.012f, a5 = 0.18f * sm[2] * (float) std::cos (phase * 3.1);
    amp[2] = a3 * (float) c3; amp[3] = a3 * (float) s3;
    amp[4] = a5 * (float) c5; amp[5] = a5 * (float) s5;
    const float a7 = 0.12f * mo * (sm[1] + sm[2]);
    amp[6] = a7 * (float) std::cos (7 * rot * 0.5); amp[7] = a7 * (float) std::sin (7 * rot * 0.5);
    amp[8] = 0.06f * sm[3] * (float) std::sin (phase * 4.0);
    render();
    repaint();
}

void MembraneView::render()
{
    constexpr int N = MembraneBasis::N;
    const auto& B = assets.membrane();
    h.assign ((size_t) (N * N), 0.0f);   // member buffer (no thread_local: avoids DLL-unload lifetime issues)
    for (int m = 0; m < MembraneBasis::numModes; ++m)
    {
        const float a = amp[(size_t) m];
        if (std::abs (a) < 1.0e-5f) continue;
        const float* src = B.mode[(size_t) m].data();
        for (int i = 0; i < N * N; ++i) h[(size_t) i] += a * src[i];
    }
    const juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    const float K = 22.0f;                                 // slope gain
    const float base[3] = { 42, 33, 24 }, hi[3] = { 233, 226, 207 };
    for (int y = 0; y < N; ++y)
    {
        auto* row = bd.getLinePointer (y);
        for (int x = 0; x < N; ++x)
        {
            const size_t i = (size_t) (y * N + x);
            const float u = B.radius[i];
            auto* px = row + x * bd.pixelStride;
            if (u > 1.0f) { px[0] = (juce::uint8) 20; px[1] = 17; px[2] = 15; continue; }
            const int xl = juce::jmax (0, x - 1), xr = juce::jmin (N - 1, x + 1), yu = juce::jmax (0, y - 1), yd = juce::jmin (N - 1, y + 1);
            const float nx = (h[(size_t) (y * N + xr)] - h[(size_t) (y * N + xl)]) * K;
            const float ny = (h[(size_t) (yd * N + x)] - h[(size_t) (yu * N + x)]) * K;
            // reflected studio stripes (concentric rings centred up-left) + a soft key highlight
            const float qx = nx + 0.22f, qy = ny + 0.30f;
            const float q = std::sqrt (qx * qx + qy * qy);
            float stripe = 0.5f + 0.5f * std::sin (q * 26.0f);
            stripe *= stripe; stripe *= stripe; stripe *= stripe;   // ^8: thin bright bands
            const float key = std::exp (-((nx + 0.35f) * (nx + 0.35f) + (ny + 0.45f) * (ny + 0.45f)) * 18.0f);
            const float vign = 1.0f - 0.55f * u * u * u * u;
            const float refl = juce::jlimit (0.0f, 1.0f, 0.42f * stripe * juce::jmin (1.0f, q * 3.0f) + 0.55f * key);
            const float r = (base[0] * vign) * (1.0f - refl) + hi[0] * refl;
            const float gg = (base[1] * vign) * (1.0f - refl) + hi[1] * refl;
            const float b = (base[2] * vign) * (1.0f - refl) + hi[2] * refl;
            reinterpret_cast<juce::PixelRGB*> (px)->setARGB (255, (juce::uint8) r, (juce::uint8) gg, (juce::uint8) b);
        }
    }
}

void MembraneView::paint (juce::Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    juce::Path clip;
    clip.addEllipse (b);
    g.saveState();
    g.reduceClipRegion (clip);
    g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
    g.drawImage (img, b);
    // inner shadow under the steel bezel
    juce::ColourGradient sh (juce::Colours::transparentBlack, b.getCentreX(), b.getCentreY(), juce::Colours::black.withAlpha (0.55f),
                             b.getCentreX(), b.getY(), true);
    sh.addColour (0.86, juce::Colours::transparentBlack);
    g.setGradientFill (sh);
    g.fillEllipse (b);
    g.restoreState();
    // etched X sight + range rings (brand mark on the glass)
    const auto c = b.getCentre();
    const float R = b.getWidth() * 0.5f;
    g.setColour (juce::Colour (0xffD9CDB4).withAlpha (0.75f));
    for (int k = 0; k < 4; ++k)
    {
        const float ang = juce::degreesToRadians (45.0f + 90.0f * (float) k);
        const juce::Point<float> d (std::cos (ang), std::sin (ang));
        g.drawLine ({ c + d * 26.0f, c + d * (R - 6.0f) }, 1.2f);
    }
    for (float rr : { R * 0.33f, R * 0.66f })
        g.drawEllipse (juce::Rectangle<float> (rr * 2, rr * 2).withCentre (c), 1.0f);
}

// ---------------------------------------------------------------- scope
void ScopeView::advance()
{
    const int note = tap.note.load (std::memory_order_relaxed);
    const double fs = tap.sampleRate.load (std::memory_order_relaxed);
    tap.readLatest (buf.data(), (int) buf.size());
    const double hz = note >= 0 ? 440.0 * std::pow (2.0, (note - 69) / 12.0) : 55.0;
    const int span = juce::jlimit (64, 2048, (int) (2.0 * fs / hz));
    int start = (int) buf.size() - span - 1;
    for (int i = start; i > start - span && i > 1; --i)   // rising zero crossing for a stable picture
        if (buf[(size_t) i - 1] < 0.0f && buf[(size_t) i] >= 0.0f) { start = i; break; }
    const auto b = getLocalBounds().toFloat().reduced (6.0f, 6.0f);
    float peak = 0.05f;
    for (int i = 0; i < span; ++i) peak = juce::jmax (peak, std::abs (buf[(size_t) (start + i)]));
    trace.clear();
    for (int i = 0; i < span; ++i)
    {
        const float x = b.getX() + b.getWidth() * (float) i / (float) (span - 1);
        const float y = b.getCentreY() - buf[(size_t) (start + i)] / peak * b.getHeight() * 0.45f;
        if (i == 0) trace.startNewSubPath (x, y); else trace.lineTo (x, y);
    }
    repaint();
}

void ScopeView::paint (juce::Graphics& g)
{
    g.fillAll (col::counter);
    g.setColour (juce::Colour (0xff2E2B27));
    g.drawHorizontalLine (getHeight() / 2, 4.0f, (float) getWidth() - 4.0f);
    g.setColour (col::trace.withAlpha (0.18f));
    g.strokePath (trace, juce::PathStrokeType (4.0f, juce::PathStrokeType::curved));
    g.setColour (col::trace);
    g.strokePath (trace, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved));
}

// ---------------------------------------------------------------- spectrum
SpectrumView::SpectrumView (AnalysisTap& t) : tap (t)
{
    setOpaque (true);
    for (int i = 0; i < size; ++i)
        window[(size_t) i] = 0.5f - 0.5f * std::cos (juce::MathConstants<float>::twoPi * (float) i / (float) (size - 1));
}

void SpectrumView::advance()
{
    tap.readLatest (work.data(), size);
    for (int i = 0; i < size; ++i) work[(size_t) i] *= window[(size_t) i];
    std::fill (work.begin() + size, work.end(), 0.0f);
    fft.performFrequencyOnlyForwardTransform (work.data(), true);
    const double fs = tap.sampleRate.load (std::memory_order_relaxed);
    for (int k = 0; k < bins; ++k)
    {
        const double f0 = 20.0 * std::pow (400.0, (double) k / bins), f1 = 20.0 * std::pow (400.0, (double) (k + 1) / bins);
        // wide log bins: peak of the FFT bins they cover; narrow (low) log bins: interpolate between FFT bins
        const double pos0 = f0 * size / fs, pos1 = f1 * size / fs;
        float m = 0.0f;
        if (pos1 - pos0 >= 1.0)
        {
            const int b0 = juce::jlimit (1, size / 2 - 1, (int) pos0), b1 = juce::jlimit (b0 + 1, size / 2, (int) pos1 + 1);
            for (int b = b0; b < b1; ++b) m = juce::jmax (m, work[(size_t) b]);
        }
        else
        {
            const double c = juce::jlimit (1.0, (double) size / 2 - 2, 0.5 * (pos0 + pos1));
            const int i0 = (int) c; const float t = (float) (c - i0);
            m = work[(size_t) i0] * (1.0f - t) + work[(size_t) i0 + 1] * t;
        }
        const float db = juce::Decibels::gainToDecibels (m * 4.0f / (float) size, -90.0f);
        const float v = juce::jlimit (0.0f, 1.0f, (db + 78.0f) / 72.0f);
        level[(size_t) k] += (v - level[(size_t) k]) * (v > level[(size_t) k] ? 0.6f : 0.12f);
    }
    repaint();
}

void SpectrumView::paint (juce::Graphics& g)
{
    g.fillAll (col::counter);
    const auto b = getLocalBounds().toFloat().reduced (6.0f, 4.0f);
    juce::Path line, sub;
    const int subBins = (int) (bins * std::log (120.0 / 20.0) / std::log (400.0));
    for (int k = 0; k < bins; ++k)
    {
        const float x = b.getX() + b.getWidth() * (float) k / (float) (bins - 1);
        const float y = b.getBottom() - level[(size_t) k] * b.getHeight();
        if (k == 0) { line.startNewSubPath (x, y); sub.startNewSubPath (x, b.getBottom()); }
        else line.lineTo (x, y);
        if (k <= subBins) sub.lineTo (x, y);
        if (k == subBins) sub.lineTo (x, b.getBottom());
    }
    sub.closeSubPath();
    g.setColour (col::lamp.withAlpha (0.85f));
    g.fillPath (sub);
    g.setColour (col::trace);
    g.strokePath (line, juce::PathStrokeType (1.2f));
}
} // namespace ui
