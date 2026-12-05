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

    const float breath = lit ? 0.035f + 0.012f * (float) std::sin (idle) : 0.0f;
    if (! lit) for (auto& v : sm) v *= 0.9f;
    amp[0] = (0.95f * sm[0]) * (float) std::cos (phase) + breath;
    amp[1] = 0.45f * sm[1] * (float) std::cos (phase * 1.73 + 0.5) + 0.03f;
    const double c3 = std::cos (3 * rot), s3 = std::sin (3 * rot), c5 = std::cos (5 * rot * 0.7), s5 = std::sin (5 * rot * 0.7);
    const float a3 = 0.30f * sm[2] * (float) std::cos (phase * 2.4) + 0.012f, a5 = 0.18f * sm[2] * (float) std::cos (phase * 3.1);
    amp[2] = a3 * (float) c3; amp[3] = a3 * (float) s3;
    amp[4] = a5 * (float) c5; amp[5] = a5 * (float) s5;
    const float a7 = 0.12f * mo * (sm[1] + sm[2]);
    amp[6] = a7 * (float) std::cos (7 * rot * 0.5); amp[7] = a7 * (float) std::sin (7 * rot * 0.5);
    amp[8] = 0.06f * sm[3] * (float) std::sin (phase * 4.0) + (lit ? 0.010f * (float) std::sin (idle * 1.7) : 0.0f);   // idle: faint rings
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
    // Bronze in a dark room lit by one softbox above and in front (as rendered): the flat surface mirrors the dark
    // room; slopes that face the softbox catch a warm highlight, steeper slopes a dim bronze sheen.
    const juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    const float K = 34.0f;                                 // slope gain
    const float glow = lit ? 1.0f : 0.25f;
    for (int y = 0; y < N; ++y)
    {
        auto* row = bd.getLinePointer (y);
        for (int x = 0; x < N; ++x)
        {
            const size_t i = (size_t) (y * N + x);
            const float u = B.radius[i];
            auto* px = row + x * bd.pixelStride;
            if (u > 1.0f) { reinterpret_cast<juce::PixelRGB*> (px)->setARGB (255, 8, 6, 5); continue; }
            const int xl = juce::jmax (0, x - 1), xr = juce::jmin (N - 1, x + 1), yu = juce::jmax (0, y - 1), yd = juce::jmin (N - 1, y + 1);
            const float nx = (h[(size_t) (y * N + xr)] - h[(size_t) (y * N + xl)]) * K;
            const float ny = (h[(size_t) (yd * N + x)] - h[(size_t) (yu * N + x)]) * K;
            const float q = std::sqrt (nx * nx + ny * ny);
            // the softbox: a sharp-edged rectangle seen in the slopes (thin warm bands on every wave), and the steel flange
            const float sx = juce::jlimit (0.0f, 1.0f, 1.0f - (std::abs (nx) - 0.10f) / 0.05f);
            const float sy = juce::jlimit (0.0f, 1.0f, 1.0f - (std::abs (ny - 0.30f) - 0.035f) / 0.025f);   // light is above
            const float soft = sx * sy;
            // the dark room's faint bands (the lit desk, the flange) mirrored in the waves: thin concentric bronze rings
            const float qx = nx + 0.10f, qy = ny - 0.18f, qq = std::sqrt (qx * qx + qy * qy);
            float stripe = 0.5f + 0.5f * std::sin (qq * 30.0f);
            stripe *= stripe; stripe *= stripe; stripe *= stripe;
            const float rim = 0.32f * stripe * juce::jmin (1.0f, qq * 4.0f);
            const float sheen = juce::jmin (1.0f, q * 0.6f);
            const float vign = 1.0f - 0.45f * u * u * u * u;
            const float e = glow * (0.95f * soft + rim);
            const float r = vign * (34.0f + 40.0f * sheen * glow) + 240.0f * e;
            const float gg = vign * (21.0f + 24.0f * sheen * glow) + 160.0f * e;
            const float b = vign * (13.0f + 13.0f * sheen * glow) + 96.0f * e;
            reinterpret_cast<juce::PixelRGB*> (px)->setARGB (255, (juce::uint8) juce::jmin (255.0f, r), (juce::uint8) juce::jmin (255.0f, gg),
                                                             (juce::uint8) juce::jmin (255.0f, b));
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
    // meniscus: the liquid climbs the vessel wall and darkens at the edge
    juce::ColourGradient sh (juce::Colours::transparentBlack, b.getCentreX(), b.getCentreY(), juce::Colours::black.withAlpha (0.7f),
                             b.getCentreX(), b.getY(), true);
    sh.addColour (0.88, juce::Colours::transparentBlack);
    g.setGradientFill (sh);
    g.fillEllipse (b);
    g.restoreState();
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
    const auto b = round ? getLocalBounds().toFloat().reduced (getWidth() * 0.10f, getHeight() * 0.22f) : getLocalBounds().toFloat().reduced (8.0f, 10.0f);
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

static void phosphor (juce::Graphics& g, const juce::Path& p, juce::Rectangle<float> face, bool round = true)
{
    juce::Path clip;
    if (round) clip.addEllipse (face.reduced (face.getWidth() * 0.04f)); else clip.addRoundedRectangle (face.reduced (3.0f), 4.0f);
    g.saveState();
    g.reduceClipRegion (clip);
    for (auto [w, a] : { std::pair { 9.0f, 0.06f }, std::pair { 5.0f, 0.14f }, std::pair { 2.6f, 0.45f } })
    {
        g.setColour (col::phosphor.withAlpha (a));
        g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (juce::Colour (0xffD8FFE6));
    g.strokePath (p, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.restoreState();
}

void ScopeView::paint (juce::Graphics& g)
{
    if (lit) phosphor (g, trace, getLocalBounds().toFloat(), round);
}

// ---------------------------------------------------------------- spectrum
SpectrumView::SpectrumView (AnalysisTap& t) : tap (t)
{
    setInterceptsMouseClicks (false, false);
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
    if (! lit) return;
    const auto face = getLocalBounds().toFloat();
    const auto b = round ? face.reduced (face.getWidth() * 0.12f, face.getHeight() * 0.22f) : face.reduced (8.0f, 10.0f);
    juce::Path line;
    for (int k = 0; k < bins; ++k)
    {
        const float x = b.getX() + b.getWidth() * (float) k / (float) (bins - 1);
        const float y = b.getBottom() - level[(size_t) k] * b.getHeight();
        if (k == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }
    phosphor (g, line, face, round);
}
} // namespace ui
