// X Setup - PROJECT X themed installer wizard (JUCE GUI app).
//   X Setup                          interactive wizard
//   X Setup --uninstall allusers|user   wizard opens on the REMOVE page (used by Apps & Features)
//   X Setup --elevated-install allusers [standalone] --log <file>   (internal: UAC-elevated copy step)
//   X Setup --quiet-install allusers|user [standalone] [--log <file>]   headless install, no window (exit 0 = OK, 1 = failed;
//                                    allusers needs an elevated caller). Used by the R4N Launcher.
//   X Setup --quiet-uninstall allusers|user [--log <file>]   headless removal (presets are kept), same exit codes;
//                                    registered as QuietUninstallString in Apps & Features
//   X Setup --test-install <root>    headless: install -> reinstall (backup) -> uninstall into <root>
//   X Setup --snap <dir>             headless: PNG of every page (design review / CI)
#include <juce_gui_extra/juce_gui_extra.h>
#include <iterator>
#include <thread>
#include "InstallEngine.h"
#include "InstallerData.h"
#include "../UI/Theme.h"
#if JUCE_WINDOWS
 #include "WinElevate.h"
#endif

using namespace ui;

namespace
{
constexpr int W = 900, H = 560;

// The chassis is a Blender render of the same physical unit as the plugin (design/installer/installer_unit.py):
// worn enamel, a smoked-glass SETUP SEQUENCE window, a printed card in a steel holder, three bakelite keys.
// Everything below draws the live layer onto it at the rectangles used by that scene.
namespace pal
{
    const juce::Colour ink { 0xff24221F }, inkSoft { 0xff5D574E }, card { 0xffECE6D3 }, amber { 0xffF0A43A }, amberDim { 0xff7A5022 },
                       glass { 0xff0E0D0B }, red { 0xffB8402F }, green { 0xff2E6D50 }, keyInk { 0xffF1EDE0 }, band { 0xffC2BCAF };
}
constexpr float X0 = 328.0f, CW = 500.0f;   // page content column, on the printed card (card inner 308..848 x 48..448)

struct Look
{
    Look()
    {
        regTf  = juce::Typeface::createSystemTypefaceFor (InstallerData::XPantographRegular_ttf, InstallerData::XPantographRegular_ttfSize);
        boldTf = juce::Typeface::createSystemTypefaceFor (InstallerData::XPantographBold_ttf, InstallerData::XPantographBold_ttfSize);
        bg = juce::ImageFileFormat::loadFrom (InstallerData::bg_up_jpg, InstallerData::bg_up_jpgSize);
        const auto down = juce::ImageFileFormat::loadFrom (InstallerData::bg_down_jpg, InstallerData::bg_down_jpgSize);
        for (int i = 0; i < 3; ++i)
            if (down.isValid()) keyDown[(size_t) i] = down.getClippedImage (keyRect (i).expanded (4) * 2).createCopy();
    }
    juce::Font font (float px, bool bold) const { return juce::Font (juce::FontOptions (bold ? boldTf : regTf).withPointHeight (px)); }
    juce::Font slab (float px) const { return font (px, true); }
    juce::Font mono (float px, int w = 1) const { return font (px, w >= 1); }
    static juce::Rectangle<int> keyRect (int i) { const int xs[3] = { 300, 560, 716 }; return { xs[i], 488, 136, 46 }; }   // CANCEL, BACK, NEXT

    juce::Typeface::Ptr regTf, boldTf;
    juce::Image bg;
    std::array<juce::Image, 3> keyDown;
};

void label (juce::Graphics& g, const Look& lk, const juce::String& t, juce::Rectangle<float> r, juce::Colour c = pal::ink,
            float px = 10.0f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (lk.font (px, true).withExtraKerningFactor (0.18f));
    g.drawText (t, r, j, false);
}

// amber readout behind smoked glass (same as the plugin's readout windows)
void amberText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, const juce::Font& f, juce::Colour c,
                juce::Justification j = juce::Justification::centredLeft)
{
    g.setFont (f);
    g.setColour (c.withAlpha (0.18f));
    for (auto d : { juce::Point<float> (-1, 0), { 1, 0 }, { 0, -1 }, { 0, 1 } }) g.drawText (t, r.translated (d.x, d.y), j, false);
    g.setColour (c); g.drawText (t, r, j, false);
}

void counter (juce::Graphics& g, const Look& lk, juce::Rectangle<float> r, const juce::String& text, float px)
{
    g.setColour (juce::Colour (0xffB3B1AC)); g.fillRoundedRectangle (r.expanded (3), 4.0f);     // steel bezel
    g.setColour (pal::glass); g.fillRoundedRectangle (r, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r.withHeight (r.getHeight() * 0.45f), 3.0f);
    amberText (g, text.trimEnd(), r.reduced (10, 0), lk.font (px, true).withExtraKerningFactor (0.08f), pal::amber);
}

void lampDot (juce::Graphics& g, juce::Point<float> c, float d, juce::Colour on)
{
    g.setColour (on.withAlpha (0.3f)); g.fillEllipse (juce::Rectangle<float> (d * 2.0f, d * 2.0f).withCentre (c));
    g.setColour (on); g.fillEllipse (juce::Rectangle<float> (d, d).withCentre (c));
}

juce::String licenceText()
{
    return "X - BASS INSTRUMENT\n"
           "PRE-RELEASE BUILD " + xs::InstallEngine::payloadVersion() + "\n\n"
           "This is a pre-release test build of X, provided for evaluation by its author. "
           "Final licence terms for X will be set by the author before public release. "
           "The software is provided \"as is\", without warranty of any kind. Back up your projects before testing.\n\n"
           "THIRD-PARTY COMPONENTS\n\n"
           "JUCE 9 - dual-licensed AGPLv3 / commercial JUCE licence (juce.com).\n"
           "Steinberg VST3 SDK 3.8 - MIT licence. VST is a trademark of Steinberg Media Technologies GmbH.\n"
           "X Pantograph - R4N, made for X.\n\n"
           "WHAT SETUP DOES\n\n"
           "Copies X.vst3 (and optionally the X Standalone application) to the folder you choose. "
           "An existing X.vst3 is replaced. The previous build is kept as a backup outside the VST3 folders "
           "(newest three kept), so your DAW can only find the new X. Older copies of X in the other standard VST3 "
           "folder are retired the same way. "
           "On Windows, X is listed in Apps & Features so it can be removed later. Nothing else on your system is changed.";
}
} // namespace

//==============================================================================
class Wizard final : public juce::Component, private juce::Timer
{
public:
    enum Page { welcome = 0, licence, destination, components, installing, done, removeConfirm, removing };

    explicit Wizard (bool startInRemoveMode = false, bool removeAllUsers = true)
    {
        setSize (W, H);
        licenceBox.setMultiLine (true);
        licenceBox.setReadOnly (true);
        licenceBox.setScrollbarsShown (true);
        licenceBox.setCaretVisible (false);
        licenceBox.setFont (look.font (12.0f, false));
        licenceBox.setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xffF4EFE0));
        licenceBox.setColour (juce::TextEditor::textColourId, pal::ink);
        licenceBox.setColour (juce::TextEditor::outlineColourId, pal::inkSoft);
        licenceBox.setColour (juce::TextEditor::focusedOutlineColourId, pal::inkSoft);
        licenceBox.setIndents (12, 10);
        licenceBox.setColour (juce::ScrollBar::thumbColourId, pal::inkSoft);
        licenceBox.getLookAndFeel().setColour (juce::ScrollBar::thumbColourId, pal::inkSoft);
        licenceBox.setText (licenceText());
        addChildComponent (licenceBox);

        opts = xs::InstallEngine::defaults (true);
        payloadVersion = xs::InstallEngine::payloadVersion();
        refreshExisting();
        if (startInRemoveMode) { removeMode = true; opts = xs::InstallEngine::defaults (removeAllUsers); refreshExisting(); setPage (removeConfirm); }
        else setPage (welcome);
        startTimerHz (30);
    }

    ~Wizard() override
    {
        stopTimer();
        cancelFlag = true;
        if (worker.joinable()) worker.join();   // install step is short; never leave a thread writing files
    }

    // ---- headless helpers (snapshots)
    void forcePage (Page p, float fakeProgress = 0.0f, bool fakeOk = true)
    {
        setPage (p);
        if (p == installing || p == removing)
        {
            progress = fakeProgress;
            currentItem = "WRITING  X.vst3/Contents/x86_64-win/X.vst3";
            doneItems = { "CHECKING DESTINATION  " + opts.vst3Dir.getFullPathName(), "BACKING UP PREVIOUS BUILD",
                          "WRITING  X.vst3/Contents/Resources/moduleinfo.json", "WRITING  X.vst3/desktop.ini" };
        }
        if (p == done) { result.ok = fakeOk; result.message = fakeOk ? "X " + payloadVersion + " is installed." : "Cannot back up the existing X.vst3."; }
        if (p == licence) accepted = true;
        repaint();
    }
    std::function<void()> onQuit;

    // test hook: run the real (paced) wizard install flow into a scratch root
    void startTestInstall (const juce::File& root)
    {
        opts.allUsers = false; opts.standalone = true;
        opts.vst3Dir = root.getChildFile ("VST3"); opts.appDir = root.getChildFile ("App");
        opts.backupDir = root.getChildFile ("Backups");
        opts.otherVst3Dirs.clear();   // a self-test must never touch the real VST3 folders
        startInstall();
    }
    bool isOnDonePage() const { return page == done; }
    bool lastResultOk() const { return result.ok; }

    void paint (juce::Graphics& g) override
    {
        // chassis (Blender, 2x) cached at the physical pixel size
        const float phys = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int w = juce::jlimit (300, look.bg.getWidth(), juce::roundToInt (W * phys));
        if (look.bg.isValid() && (! cache.isValid() || cache.getWidth() != w))
            cache = w == look.bg.getWidth() ? look.bg : look.bg.rescaled (w, w * H / W, juce::Graphics::highResamplingQuality);
        if (cache.isValid()) g.drawImage (cache, juce::Rectangle<float> (0, 0, (float) W, (float) H));
        else g.fillAll (pal::card);

        paintSteps (g);
        paintPage (g);
        paintKeys (g);
    }

    void resized() override { licenceBox.setBounds ((int) X0, 120, (int) CW, 254); }

    void mouseDown (const juce::MouseEvent& e) override
    {
        const auto p = e.getPosition();
        for (int i = 0; i < 3; ++i)
            if (Look::keyRect (i).contains (p) && keyEnabled (i)) { pressedKey = i; repaint (Look::keyRect (i)); return; }
        for (auto& [r, action] : hits)
            if (r.contains (p)) { action(); repaint(); return; }
    }

    void mouseUp (const juce::MouseEvent& e) override
    {
        const int k = pressedKey;
        pressedKey = -1;
        repaint (Look::keyRect (juce::jmax (0, k)));
        if (k >= 0 && Look::keyRect (k).contains (e.getPosition())) activateKey (k);
    }

private:
    // ------------------------------------------------------------------ flow
    void setPage (Page p)
    {
        page = p;
        if (p == removeConfirm || p == removing) removeMode = true;
        licenceBox.setVisible (p == licence);
        repaint();
    }

    void refreshExisting() { existing = xs::InstallEngine::installedVersion (opts.vst3Dir); }

    bool keyEnabled (int k) const
    {
        if (page == installing || page == removing) return false;
        if (k == 0) return page != done;                                                  // CANCEL
        if (k == 1) return page == licence || page == destination || page == components;  // BACK
        if (page == licence) return accepted;                                             // NEXT
        return true;
    }

    juce::String keyCaption (int k) const
    {
        if (k == 0) return "CANCEL";
        if (k == 1) return "BACK";
        switch (page)
        {
            case components:    return "INSTALL";
            case removeConfirm: return "REMOVE";
            case done:          return "FINISH";
            case welcome: case licence: case destination: case installing: case removing: break;
        }
        return "NEXT";
    }

    void activateKey (int k)
    {
        if (k == 0) { quit(); return; }
        if (k == 1) { setPage ((Page) juce::jmax (0, (int) page - 1)); return; }
        switch (page)
        {
            case welcome:       setPage (licence); break;
            case licence:       setPage (destination); break;
            case destination:   setPage (components); break;
            case components:    startInstall(); break;
            case removeConfirm: startRemove(); break;
            case done:          quit(); break;
            case installing: case removing: break;
        }
    }

    void quit() { if (onQuit) onQuit(); else juce::JUCEApplication::getInstance()->systemRequestedQuit(); }

    void startInstall()
    {
        setPage (installing);
        progress = 0.0f; cancelFlag = false; finished = false;
        { const juce::ScopedLock sl (itemLock); doneItems.clear(); currentItem = {}; }
        const auto o = opts;
        const auto self = juce::File::getSpecialLocation (juce::File::currentExecutableFile);
        worker = std::thread ([this, o, self]
        {
            // Paced so every stage is visible: progress fraction f is shown no earlier than f * minDuration.
            const auto t0 = juce::Time::getMillisecondCounterHiRes();
            auto paceTo = [t0, minDurationMs = 4000.0] (double fraction)
            {
                const double target = t0 + fraction * minDurationMs;
                for (double now = juce::Time::getMillisecondCounterHiRes(); now < target; now = juce::Time::getMillisecondCounterHiRes())
                    juce::Thread::sleep ((int) juce::jmin (25.0, target - now + 1.0));
            };
            xs::Result r;
           #if JUCE_WINDOWS
            if (o.allUsers && ! xs::InstallEngine::canWrite (o.vst3Dir))
            {
                elevated = true;   // copy step runs in a UAC-elevated child; it writes its result to a log file
                const auto log = juce::File::getSpecialLocation (juce::File::tempDirectory).getNonexistentChildFile ("x_setup", ".log");
                const juce::String args = "--elevated-install allusers" + juce::String (o.standalone ? " standalone" : "") + " --log \"" + log.getFullPathName() + "\"";
                { const juce::ScopedLock sl (itemLock); currentItem = "WAITING FOR ADMINISTRATOR APPROVAL"; }
                const int code = xsRunElevatedAndWait (self.getFullPathName().toWideCharPointer(), args.toWideCharPointer());
                const auto lines = juce::StringArray::fromLines (log.loadFileAsString());
                log.deleteFile();
                r.ok = code == 0;
                r.message = code == -2 ? juce::String ("Administrator permission was declined. Choose ONLY ME to install without it.")
                                       : lines.size() > 1 ? lines[1] : juce::String ("The elevated installer did not report a result.");
                for (int i = 2; i < lines.size(); ++i) r.log.add (lines[i]);
                // replay the stages for the user (the real copy already happened in the elevated child)
                elevated = false;
                if (r.ok)
                {
                    const auto t1 = juce::Time::getMillisecondCounterHiRes();
                    const juce::StringArray stages { "CHECKING DESTINATION  " + o.vst3Dir.getFullPathName(), "WRITING  X.vst3", "VERIFYING BUNDLE AGAINST PAYLOAD", "REGISTERING UNINSTALLER" };
                    for (int i = 0; i < stages.size(); ++i)
                    {
                        progress = (float) (i + 1) / (float) stages.size();
                        { const juce::ScopedLock sl (itemLock); if (currentItem.isNotEmpty()) doneItems.add (currentItem); currentItem = stages[i]; }
                        const double target = t1 + 3200.0 * (i + 1) / stages.size();
                        for (double now = juce::Time::getMillisecondCounterHiRes(); now < target; now = juce::Time::getMillisecondCounterHiRes())
                            juce::Thread::sleep (20);
                    }
                }
            }
            else
           #endif
                r = xs::InstallEngine::install (o, [this, &paceTo] (float f, const juce::String& s)
                {
                    paceTo (f);
                    progress = f;
                    const juce::ScopedLock sl (itemLock);
                    if (currentItem.isNotEmpty()) doneItems.add (currentItem);
                    currentItem = s;
                }, &cancelFlag, self);
            paceTo (1.0);
            juce::Thread::sleep (350);   // let the user see 100 %
            const juce::ScopedLock sl (itemLock);
            if (currentItem.isNotEmpty()) doneItems.add (currentItem);
            result = r;
            finished = true;
        });
    }

    void startRemove()
    {
        setPage (removing);
        progress = 0.5f; finished = false;
        const auto o = opts;
        worker = std::thread ([this, o]
        {
            auto r = xs::InstallEngine::uninstall (o.vst3Dir, o.appDir, o.backupDir);
            const juce::ScopedLock sl (itemLock);
            result = r;
            finished = true;
        });
    }

    void timerCallback() override
    {
        ++frame;
        if ((page == installing || page == removing))
        {
            if (finished.load())
            {
                if (worker.joinable()) worker.join();
                refreshExisting();
                setPage (done);
            }
            repaint (40, 40, 820, 410);
        }
    }

    // ------------------------------------------------------------------ painting
    void paintSteps (juce::Graphics& g)
    {
        // amber readout in the smoked-glass window (44,156,228,270): lit bar = current step, OK lamp = done
        const juce::StringArray steps = removeMode ? juce::StringArray { "REMOVE", "COMPLETE" }
                                                   : juce::StringArray { "WELCOME", "LICENCE", "DESTINATION", "COMPONENTS", "INSTALL", "COMPLETE" };
        const int cur = removeMode ? (page == done ? 1 : 0) : juce::jmin ((int) page, 5);
        for (int i = 0; i < steps.size(); ++i)
        {
            const auto r = juce::Rectangle<float> (52, 166.0f + (float) i * 40.0f, 212, 30);
            const bool active = i == cur, past = i < cur;
            const auto t = (i < 10 ? "0" : "") + juce::String (i) + "  " + steps[i];
            if (active)
            {
                g.setColour (pal::amber.withAlpha (0.25f)); g.fillRect (r.expanded (2));
                g.setColour (pal::amber); g.fillRect (r);
                g.setColour (pal::glass); g.setFont (look.font (14.0f, true).withExtraKerningFactor (0.06f));
                g.drawText (t, r.reduced (10, 0), juce::Justification::centredLeft, false);
            }
            else
            {
                amberText (g, t, r.reduced (10, 0), look.font (14.0f, past).withExtraKerningFactor (0.06f), past ? pal::amber : pal::amberDim);
                if (past) lampDot (g, { r.getRight() - 12, r.getCentreY() }, 6.0f, pal::amber);
            }
        }
    }

    void header (juce::Graphics& g, const juce::String& title, const juce::String& file)
    {
        g.setColour (pal::ink);
        g.setFont (look.font (28.0f, true).withExtraKerningFactor (0.04f));
        g.drawText (title, juce::Rectangle<float> (X0, 60, 330, 40), juce::Justification::centredLeft, false);
        label (g, look, file, { X0 + 250, 72, CW - 250, 16 }, pal::inkSoft, 9.5f, juce::Justification::centredRight);
        g.setColour (pal::ink); g.fillRect (X0, 104.0f, CW, 1.5f);
        g.fillRect (X0, 107.5f, CW, 0.6f);
    }

    void body (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float px = 13.0f, juce::Colour c = pal::ink)
    {
        g.setColour (c);
        g.setFont (look.font (px, false));
        g.drawFittedText (text, r.toNearestInt(), juce::Justification::topLeft, 20, 1.0f);
    }

    // option key printed as a real enamel key on the card: shadow + cap + lamp, two lines of text
    void optionKey (juce::Graphics& g, juce::Rectangle<int> r, bool on, juce::Colour lampOn, const juce::String& title,
                    const juce::String& sub, std::function<void()> action, bool locked = false)
    {
        auto rf = r.toFloat();
        const float dy = on ? 2.0f : 0.0f;
        g.setColour (juce::Colours::black.withAlpha (on ? 0.12f : 0.22f)); g.fillRoundedRectangle (rf.translated (0, on ? 2.5f : 4.0f), 4.0f);
        auto cap = rf.translated (0, dy);
        g.setGradientFill (juce::ColourGradient (juce::Colour (on ? 0xffFBF8EF : 0xffF3EEDF), cap.getX(), cap.getY(),
                                                 juce::Colour (on ? 0xffE9E3D2 : 0xffDCD5C1), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 4.0f);
        g.setColour (juce::Colour (0xff8E897E)); g.drawRoundedRectangle (cap, 4.0f, 1.0f);
        const auto lampC = juce::Point<float> (cap.getX() + 22, cap.getCentreY());
        g.setColour (juce::Colour (0xff9C9A95)); g.fillEllipse (juce::Rectangle<float> (16, 16).withCentre (lampC));
        if (on) lampDot (g, lampC, 10.0f, lampOn);
        else { g.setColour (juce::Colour (0xff2A2724)); g.fillEllipse (juce::Rectangle<float> (10, 10).withCentre (lampC)); }
        g.setColour (pal::ink); g.setFont (look.font (13.5f, true).withExtraKerningFactor (0.06f));
        g.drawText (title, cap.withTrimmedLeft (44).withHeight (cap.getHeight() * 0.5f).translated (0, 4.0f), juce::Justification::centredLeft, false);
        g.setColour (pal::inkSoft); g.setFont (look.font (11.0f, false));
        g.drawText (sub, cap.withTrimmedLeft (44).withTrimmedRight (12).withTrimmedTop (cap.getHeight() * 0.5f).translated (0, -3.0f), juce::Justification::centredLeft, true);
        if (locked) label (g, look, "REQUIRED", cap.withTrimmedRight (12), pal::red, 9.5f, juce::Justification::centredRight);
        hits.push_back ({ r, std::move (action) });
    }

    void paintPage (juce::Graphics& g)
    {
        hits.clear();
        const auto R = [] (float x, float y, float w, float h) { return juce::Rectangle<float> (x, y, w, h); };
        switch (page)
        {
            case welcome:
            {
                header (g, "X SETUP", "FILE 00  /  R4N");
                body (g, "This setup installs X, a bass-first instrument with the VANTA engine, as a VST3 plugin for FL Studio and other VST3 hosts.",
                      R (X0, 120, CW, 44), 13.5f);
                label (g, look, "BUILD", R (X0, 174, 120, 14));
                counter (g, look, R (X0 + 3, 194, 150, 32), payloadVersion, 17.0f);
                label (g, look, "INSTALLED", R (X0 + 190, 174, 160, 14));
                counter (g, look, R (X0 + 193, 194, 150, 32), existing.isEmpty() ? juce::String ("NONE") : existing, 17.0f);
                body (g, existing.isEmpty()
                          ? juce::String ("No previous installation was found in the default folder.")
                          : "An existing X.vst3 was found. It will be moved to a backup folder before the new build is copied.",
                      R (X0, 240, CW, 34), 12.0f, pal::inkSoft);
                body (g, "Close FL Studio (or any host that has X loaded) before continuing.", R (X0, 280, CW, 20), 12.0f, pal::red);
                const auto legacy = xs::InstallEngine::legacyMisplacedDir();
                if (legacy != juce::File() && legacy.getChildFile ("X.vst3").exists())
                    body (g, "A copy of X was put in the wrong folder by an earlier setup (" + legacy.getFullPathName()
                             + "). Installing for ALL USERS removes it.", R (X0, 304, CW, 30), 11.0f, pal::ink);
                if (existing.isNotEmpty())
                    optionKey (g, { (int) X0, 372, (int) CW, 56 }, false, pal::red, "REMOVE X INSTEAD", "uninstall the existing build from " + opts.vst3Dir.getFileName(),
                               [this] { removeMode = true; setPage (removeConfirm); });
                break;
            }
            case licence:
            {
                header (g, "LICENCE", "FILE 01  /  READ FIRST");
                optionKey (g, { (int) X0, 384, (int) CW, 50 }, accepted, pal::green, "I HAVE READ AND ACCEPT", "the terms and third-party notices above",
                           [this] { accepted = ! accepted; });
                break;
            }
            case destination:
            {
                header (g, "DESTINATION", "FILE 02  /  VST3 FOLDER");
                const bool sys = opts.allUsers;
                optionKey (g, { (int) X0, 122, (int) CW, 58 }, sys, pal::amber, "ALL USERS  (RECOMMENDED)",
                           xs::InstallEngine::systemVst3Dir().getFullPathName(), [this] { setDestination (true); });
                optionKey (g, { (int) X0, 192, (int) CW, 58 }, ! sys, pal::amber, "ONLY ME  (NO ADMINISTRATOR)",
                           xs::InstallEngine::userVst3Dir().getFullPathName(), [this] { setDestination (false); });
                body (g, sys ? "FL Studio scans this folder by default. Windows will ask for administrator permission during the copy."
                             : "Installs without administrator rights. Add this folder in FL Studio: Options > Manage plugins > Plugin search paths.",
                      R (X0, 264, CW, 36), 12.0f, pal::inkSoft);
                label (g, look, "TARGET", R (X0, 310, 120, 14));
                counter (g, look, R (X0 + 3, 330, CW - 6, 30), "", 12.0f);
                amberText (g, opts.vst3Dir.getChildFile ("X.vst3").getFullPathName(), R (X0 + 13, 330, CW - 26, 30), look.font (12.0f, false), pal::amber);
                if (existing.isNotEmpty())
                    body (g, "X " + existing + " will be replaced by X " + xs::InstallEngine::payloadVersion() + ". A backup is kept outside the VST3 folders.",
                          R (X0, 376, CW, 30), 11.5f, pal::inkSoft);
                break;
            }
            case components:
            {
                header (g, "COMPONENTS", "FILE 03  /  SELECT");
                optionKey (g, { (int) X0, 122, (int) CW, 58 }, true, pal::green, "X  VST3 PLUGIN", "instrument for FL Studio and other VST3 hosts", [] {}, true);
                optionKey (g, { (int) X0, 192, (int) CW, 58 }, opts.standalone, pal::green, "X  STANDALONE APPLICATION",
                           "play X without a DAW  ->  " + opts.appDir.getFullPathName(), [this] { opts.standalone = ! opts.standalone; });
                const double mb = (double) xs::InstallEngine::payloadBytes (opts.standalone) / (1024.0 * 1024.0);
                label (g, look, "SPACE REQUIRED", R (X0, 266, 200, 14));
                counter (g, look, R (X0 + 3, 286, 150, 32), juce::String (mb, 1) + " MB", 17.0f);
                body (g, "Press INSTALL to begin. Factory presets are built into the plugin; user presets are saved to your profile and are never touched by setup.",
                      R (X0, 336, CW, 50), 12.0f, pal::inkSoft);
                break;
            }
            case installing:
            case removing:
            {
                header (g, page == installing ? "INSTALLING" : "REMOVING", page == installing ? "FILE 04  /  IN PROGRESS" : "FILE R1  /  IN PROGRESS");
                const float p = elevated.load() ? (float) (0.5 + 0.45 * std::sin (frame * 0.08)) : progress.load();
                label (g, look, "PROGRESS", R (X0, 120, 200, 14));
                counter (g, look, R (X0 + 3, 140, 110, 34), juce::String (juce::roundToInt (p * 100)) + " %", 19.0f);
                // smoked-glass trough with an amber bar
                const auto trough = R (X0 + 3, 192, CW - 6, 20);
                counter (g, look, trough, "", 10.0f);
                const auto fill = trough.reduced (4).withWidth ((trough.getWidth() - 8) * juce::jlimit (0.0f, 1.0f, p));
                g.setColour (pal::amber.withAlpha (0.25f)); g.fillRect (fill.expanded (2));
                g.setColour (pal::amber); g.fillRect (fill);
                juce::String item;
                { const juce::ScopedLock sl (itemLock); item = currentItem; }
                label (g, look, elevated.load() ? "AUTHORISED PROCESS RUNNING (ADMINISTRATOR)" : "CURRENT ITEM", R (X0, 228, CW, 14));
                g.setColour (pal::ink); g.setFont (look.font (11.5f, false));
                g.drawText (item, R (X0, 246, CW, 18), juce::Justification::centredLeft, true);
                juce::StringArray dl;
                { const juce::ScopedLock sl (itemLock); dl = doneItems; }
                label (g, look, "LOG", R (X0, 276, 120, 14));
                g.setColour (pal::ink); g.fillRect (X0, 294.0f, CW, 1.0f);
                const int first = juce::jmax (0, dl.size() - 6);
                for (int i = first; i < dl.size(); ++i)
                {
                    const float y = 302.0f + (float) (i - first) * 22.0f;
                    g.setColour (pal::green); g.fillEllipse (R (X0 + 2, y + 5, 8, 8));
                    g.setColour (pal::ink); g.setFont (look.font (11.0f, false));
                    g.drawText (dl[i], R (X0 + 18, y, CW - 18, 18), juce::Justification::centredLeft, true);
                }
                break;
            }
            case done:
            {
                const bool ok = result.ok;
                header (g, ok ? "COMPLETE" : "FAILED", ok ? "FILE 05  /  NOMINAL" : "FILE 05  /  ATTENTION");
                g.setColour (ok ? pal::green : pal::red); g.fillRect (X0, 122.0f, 6.0f, 46.0f);
                body (g, result.message, R (X0 + 18, 122, CW - 18, 46), 14.0f);
                if (ok && ! removeMode)
                {
                    label (g, look, "NEXT IN FL STUDIO", R (X0, 182, 300, 14));
                    body (g, "1  Options > Manage plugins > Find more plugins\n"
                             "2  Add X from the instrument list (Plugin database > Generators)\n"
                             "3  The factory presets are in X's left panel and in FL's preset menu"
                             + juce::String (opts.allUsers ? "" : "\n4  ONLY ME: add the target folder to FL's plugin search paths first"),
                          R (X0, 202, CW, 84), 12.0f);
                    optionKey (g, { (int) X0, 296, (int) CW, 52 }, false, pal::amber, "OPEN THE INSTALL FOLDER", opts.vst3Dir.getFullPathName(),
                               [this] { opts.vst3Dir.revealToUser(); });
                }
                juce::String log = result.log.joinIntoString ("\n");
                g.setColour (pal::inkSoft); g.setFont (look.font (10.0f, false));
                g.drawFittedText (log, juce::Rectangle<int> ((int) X0, 362, (int) CW, 72), juce::Justification::topLeft, 5, 1.0f);
                break;
            }
            case removeConfirm:
            {
                header (g, "REMOVE X", "FILE R0  /  UNINSTALL");
                body (g, "This removes X.vst3" + juce::String (opts.standalone ? " and the Standalone application" : "") + " from:\n" + opts.vst3Dir.getFullPathName()
                         + "\n\nYour user presets and settings are kept. Close FL Studio first.", R (X0, 122, CW, 110), 13.0f);
                label (g, look, "INSTALLED", R (X0, 244, 160, 14));
                counter (g, look, R (X0 + 3, 264, 150, 32), existing.isEmpty() ? juce::String ("NONE") : existing, 17.0f);
                break;
            }
        }
    }

    void setDestination (bool allUsers)
    {
        const bool sa = opts.standalone;
        opts = xs::InstallEngine::defaults (allUsers);
        opts.standalone = sa;
        refreshExisting();
    }

    void paintKeys (juce::Graphics& g)
    {
        for (int i = 0; i < 3; ++i)
        {
            const auto r = Look::keyRect (i);
            const bool en = keyEnabled (i), down = pressedKey == i;
            if (down && look.keyDown[(size_t) i].isValid()) g.drawImage (look.keyDown[(size_t) i], r.expanded (4).toFloat());
            // caption printed on the cap (the cap sits a little lower when pressed)
            const auto cap = r.toFloat().translated (0, down ? 2.0f : 0.0f);
            g.setColour (i == 1 ? pal::ink : pal::keyInk);
            g.setFont (look.font (14.0f, true).withExtraKerningFactor (0.18f));
            g.drawText (keyCaption (i), cap, juce::Justification::centred, false);
            if (! en) { g.setColour (pal::band.withAlpha (0.6f)); g.fillRoundedRectangle (r.toFloat().expanded (4), 5.0f); }
        }
    }

    Look look;
    juce::Image cache;
    juce::TextEditor licenceBox;
    std::vector<std::pair<juce::Rectangle<int>, std::function<void()>>> hits;
    Page page = welcome;
    xs::Options opts;
    juce::String payloadVersion, existing;
    bool accepted = false, removeMode = false;
    int pressedKey = -1, frame = 0;
    std::thread worker;
    std::atomic<bool> cancelFlag { false }, finished { false }, elevated { false };
    std::atomic<float> progress { 0.0f };
    juce::CriticalSection itemLock;   // worker <-> UI (not an audio thread: a short lock is fine)
    juce::String currentItem;
    juce::StringArray doneItems;
    xs::Result result;
};

//==============================================================================
class SetupApplication final : public juce::JUCEApplication
{
public:
    const juce::String getApplicationName() override { return "X Setup"; }
    const juce::String getApplicationVersion() override { return xs::InstallEngine::payloadVersion(); }
    bool moreThanOneInstanceAllowed() override { return false; }

    void initialise (const juce::String& cmd) override
    {
        auto args = juce::StringArray::fromTokens (cmd, true);
        args.trim();
        for (auto& a : args) a = a.unquoted();

        if (args.contains ("--test-install")) { setApplicationReturnValue (testInstall (juce::File (args[args.indexOf ("--test-install") + 1]))); quit(); return; }
        if (args.contains ("--check-paths"))
        {
            // CI guard: the ALL USERS destination must be Steinberg's system folder
            const auto sys = xs::InstallEngine::systemVst3Dir().getFullPathName();
            const juce::String expected = args.size() > args.indexOf ("--check-paths") + 1 ? args[args.indexOf ("--check-paths") + 1] : juce::String();
            juce::File (juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("x_setup_paths.txt"))
                .replaceWithText ("system=" + sys + "\nuser=" + xs::InstallEngine::userVst3Dir().getFullPathName() + "\n");
            std::printf ("system VST3: %s\n", sys.toRawUTF8());
            setApplicationReturnValue (expected.isEmpty() || sys.equalsIgnoreCase (expected) ? 0 : 3);
            quit();
            return;
        }
        if (args.contains ("--timed-install"))
        {
            timed = std::make_unique<TimedRun> (juce::File (args[args.indexOf ("--timed-install") + 1]), *this);
            return;   // the message loop runs; TimedRun quits when the wizard reaches COMPLETE
        }
        if (args.contains ("--snap")) { setApplicationReturnValue (snap (juce::File (args[args.indexOf ("--snap") + 1]))); quit(); return; }
        if (args.contains ("--elevated-install") || args.contains ("--quiet-install") || args.contains ("--quiet-uninstall"))
        {
            auto o = xs::InstallEngine::defaults (args.contains ("allusers"));
            o.standalone = args.contains ("standalone");
            const auto r = args.contains ("--quiet-uninstall")
                               ? xs::InstallEngine::uninstall (o.vst3Dir, o.appDir, o.backupDir)
                               : xs::InstallEngine::install (o, {}, nullptr, juce::File::getSpecialLocation (juce::File::currentExecutableFile));
            const int li = args.indexOf ("--log");
            if (li >= 0 && li + 1 < args.size())
                juce::File (args[li + 1]).replaceWithText ((r.ok ? "OK\n" : "FAIL\n") + r.message + "\n" + r.log.joinIntoString ("\n"));
            setApplicationReturnValue (r.ok ? 0 : 1);
            quit();
            return;
        }
        const bool uninstall = args.contains ("--uninstall");
        window = std::make_unique<Window> (uninstall, ! args.contains ("user"));
    }

    void shutdown() override { timed.reset(); window.reset(); }
    void systemRequestedQuit() override { quit(); }

private:
    struct Window final : juce::DocumentWindow
    {
        Window (bool uninstall, bool allUsers)
            : DocumentWindow ("X Setup", pal::card, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
        {
            setUsingNativeTitleBar (true);
            auto* w = new Wizard (uninstall, allUsers);
            setContentOwned (w, true);
            setResizable (false, false);
            centreWithSize (W, H);
            setVisible (true);
        }
        void closeButtonPressed() override { juce::JUCEApplication::getInstance()->systemRequestedQuit(); }
    };

    static int testInstall (const juce::File& root)
    {
        int fails = 0;
        auto check = [&] (bool ok, const juce::String& what) { std::printf ("[%s] %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8()); fails += ok ? 0 : 1; };
        auto backupsIn = [] (const juce::File& d) { return d.findChildFiles (juce::File::findDirectories, false, "X.vst3.*").size(); };
        root.deleteRecursively();
        xs::Options o;
        o.allUsers = false; o.standalone = true;
        o.vst3Dir = root.getChildFile ("VST3"); o.appDir = root.getChildFile ("App"); o.backupDir = root.getChildFile ("Backups");
        int callbacks = 0;
        auto r = xs::InstallEngine::install (o, [&] (float, const juce::String&) { ++callbacks; });
        check (r.ok, "fresh install: " + r.message);
        check (xs::InstallEngine::installedVersion (o.vst3Dir) == xs::InstallEngine::payloadVersion(), "installed version matches payload (" + xs::InstallEngine::payloadVersion() + ")");
        check (o.appDir.getChildFile (xs::InstallEngine::standaloneName()).existsAsFile(), "standalone installed");
        check (callbacks > 3, "progress reported (" + juce::String (callbacks) + " updates)");
        r = xs::InstallEngine::install (o, {});
        check (r.ok && backupsIn (o.backupDir) == 1 && ! o.vst3Dir.getChildFile ("_X_backups").exists(),
               "reinstall backs up the previous build OUTSIDE the VST3 folder");
        r = xs::InstallEngine::install (o, {});
        check (r.ok && backupsIn (o.backupDir) == 2, "two installs in the same second get distinct backups");
        std::atomic<bool> cancel { true };
        r = xs::InstallEngine::install (o, {}, &cancel);
        check (! r.ok && xs::InstallEngine::installedVersion (o.vst3Dir) == xs::InstallEngine::payloadVersion(),
               "cancel rolls back: previous build restored, host keeps a working X");
        r = xs::InstallEngine::install (o, {});
        r = xs::InstallEngine::uninstall (o.vst3Dir, o.appDir, o.backupDir);
        check (r.ok && ! o.vst3Dir.getChildFile ("X.vst3").exists() && ! o.appDir.getChildFile (xs::InstallEngine::standaloneName()).exists()
                    && ! o.backupDir.exists(), "uninstall removes plugin, app and backups");

        // ---- replacing an OLD X (what a user upgrading from 0.1.x has on disk):
        //  - an old X.vst3 in the target folder, with an old-style VST3\_X_backups\X.vst3.<date> next to it
        //  - an old X.vst3 in the other scope's folder (e.g. a per-user copy when installing for all users)
        // After install, the only X a recursive host scan can find must be the new one.
        root.deleteRecursively();
        const auto other = root.getChildFile ("OtherVST3");
        o.otherVst3Dirs = { other };
        auto plantOld = [] (const juce::File& vst3Dir)
        {
            const auto info = vst3Dir.getChildFile ("X.vst3/Contents/Resources/moduleinfo.json");
            info.getParentDirectory().createDirectory();
            info.replaceWithText ("{ \"Name\": \"X\", \"Version\": \"0.1.0\" }");
            vst3Dir.getChildFile ("X.vst3/Contents/x86_64-win/X.vst3").replaceWithText ("old binary");
        };
        plantOld (o.vst3Dir);
        plantOld (other);
        const auto oldBackup = o.vst3Dir.getChildFile ("_X_backups/X.vst3.20261201-120000/Contents/x86_64-win/X.vst3");
        oldBackup.getParentDirectory().createDirectory();
        oldBackup.replaceWithText ("older binary");
        check (xs::InstallEngine::installedVersion (o.vst3Dir) == "0.1.0", "old X 0.1.0 planted in target and other folder");
        r = xs::InstallEngine::install (o, {});
        check (r.ok && r.warnings.isEmpty(), "install over old X: " + r.message);
        check (xs::InstallEngine::installedVersion (o.vst3Dir) == xs::InstallEngine::payloadVersion(), "target folder now holds the new X " + xs::InstallEngine::payloadVersion());
        check (! other.getChildFile ("X.vst3").exists(), "old X in the other VST3 folder retired");
        check (! o.vst3Dir.getChildFile ("_X_backups").exists(), "old in-folder _X_backups moved out of the VST3 folder");
        // what a host scan sees: every *.vst3 bundle/file under both VST3 folders that is not part of the new bundle
        const auto newBundle = o.vst3Dir.getChildFile ("X.vst3");
        int stray = 0;
        for (const auto& dir : { o.vst3Dir, other })
            for (const auto& f : dir.findChildFiles (juce::File::findFilesAndDirectories, true, "*.vst3"))
                if (f != newBundle && ! f.isAChildOf (newBundle)) { ++stray; std::printf ("   stray: %s\n", f.getFullPathName().toRawUTF8()); }
        check (stray == 0, "a recursive host scan finds exactly one X (" + juce::String (stray) + " stray copies)");
        check (backupsIn (o.backupDir) >= 1 && backupsIn (o.backupDir) <= xs::InstallEngine::keepBackups, "old builds kept as backups (" + juce::String (backupsIn (o.backupDir)) + ", max 3)");
        root.deleteRecursively();
        std::printf ("%d failed\n", fails);
        return fails;
    }

    static int snap (const juce::File& dir)
    {
        dir.createDirectory();
        struct Shot { const char* name; Wizard::Page page; float prog; bool ok; };
        const Shot shots[] = { { "01_welcome", Wizard::welcome, 0, true }, { "02_licence", Wizard::licence, 0, true },
                               { "03_destination", Wizard::destination, 0, true }, { "04_components", Wizard::components, 0, true },
                               { "05_installing", Wizard::installing, 0.62f, true }, { "06_complete", Wizard::done, 1, true },
                               { "07_failed", Wizard::done, 1, false }, { "08_remove", Wizard::removeConfirm, 0, true } };
        for (const auto& s : shots)
        {
            Wizard w;
            w.forcePage (s.page, s.prog, s.ok);
            const auto img = w.createComponentSnapshot (w.getLocalBounds(), true, 1.0f);
            juce::FileOutputStream os (dir.getChildFile (juce::String (s.name) + ".png"));
            os.setPosition (0); os.truncate();
            juce::PNGImageFormat().writeImageToStream (img, os);
        }
        std::printf ("wrote %d pages to %s\n", (int) std::size (shots), dir.getFullPathName().toRawUTF8());
        return 0;
    }

    // drives the real (paced) wizard install flow headlessly and measures it
    struct TimedRun final : juce::Timer
    {
        TimedRun (const juce::File& r, SetupApplication& a) : root (r), app (a)
        {
            root.deleteRecursively();
            wizard = std::make_unique<Wizard>();
            t0 = juce::Time::getMillisecondCounterHiRes();
            wizard->startTestInstall (root);
            startTimer (20);
        }
        void timerCallback() override
        {
            const double el = juce::Time::getMillisecondCounterHiRes() - t0;
            if (! shot && el > 2300.0)
            {
                shot = true;
                const auto img = wizard->createComponentSnapshot (wizard->getLocalBounds(), true, 1.0f);
                juce::FileOutputStream os (root.getSiblingFile ("installing_live.png"));
                os.setPosition (0); os.truncate();
                juce::PNGImageFormat().writeImageToStream (img, os);
            }
            if (wizard->isOnDonePage() || el > 30000.0)
            {
                stopTimer();
                const bool ok = wizard->isOnDonePage() && wizard->lastResultOk() && el >= 3000.0 && el <= 6000.0;
                std::printf ("[%s] wizard install took %.0f ms (target 3000-6000), result %s\n", ok ? "PASS" : "FAIL", el,
                             wizard->lastResultOk() ? "ok" : "failed");
                wizard.reset();
                root.deleteRecursively();
                app.setApplicationReturnValue (ok ? 0 : 1);
                app.quit();
            }
        }
        juce::File root;
        SetupApplication& app;
        std::unique_ptr<Wizard> wizard;
        double t0 = 0;
        bool shot = false;
    };

    std::unique_ptr<Window> window;
    std::unique_ptr<TimedRun> timed;
};

START_JUCE_APPLICATION (SetupApplication)
