// X Setup - PROJECT X themed installer wizard (JUCE GUI app).
//   X Setup                          interactive wizard
//   X Setup --uninstall allusers|user   wizard opens on the REMOVE page (used by Apps & Features)
//   X Setup --elevated-install allusers [standalone] --log <file>   (internal: UAC-elevated copy step)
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

struct Look
{
    Look()
    {
        slabTf = juce::Typeface::createSystemTypefaceFor (InstallerData::AlfaSlabOneRegular_ttf, InstallerData::AlfaSlabOneRegular_ttfSize);
        semiTf = juce::Typeface::createSystemTypefaceFor (InstallerData::IBMPlexMonoSemiBold_ttf, InstallerData::IBMPlexMonoSemiBold_ttfSize);
        boldTf = juce::Typeface::createSystemTypefaceFor (InstallerData::IBMPlexMonoBold_ttf, InstallerData::IBMPlexMonoBold_ttfSize);
        medTf  = juce::Typeface::createSystemTypefaceFor (InstallerData::IBMPlexMonoMedium_ttf, InstallerData::IBMPlexMonoMedium_ttfSize);
        bg = juce::ImageFileFormat::loadFrom (InstallerData::bg_up_jpg, InstallerData::bg_up_jpgSize);
        const auto down = juce::ImageFileFormat::loadFrom (InstallerData::bg_down_jpg, InstallerData::bg_down_jpgSize);
        for (int i = 0; i < 3; ++i)
            if (down.isValid()) keyDown[(size_t) i] = down.getClippedImage (keyRect (i) * 2).createCopy();
    }
    juce::Font slab (float px) const { return juce::Font (juce::FontOptions (slabTf).withPointHeight (px)); }
    juce::Font mono (float px, int w = 1) const { return juce::Font (juce::FontOptions (w == 0 ? medTf : w == 1 ? semiTf : boldTf).withPointHeight (px)); }
    static juce::Rectangle<int> keyRect (int i) { const int xs[3] = { 312, 596, 748 }; return { xs[i], 488, 140, 52 }; }   // CANCEL, BACK, NEXT

    juce::Typeface::Ptr slabTf, semiTf, boldTf, medTf;
    juce::Image bg;
    std::array<juce::Image, 3> keyDown;
};

void label (juce::Graphics& g, const Look& lk, const juce::String& t, juce::Rectangle<float> r, juce::Colour c = col::inkDark,
            float px = 10.0f, juce::Justification j = juce::Justification::centredLeft)
{
    g.setColour (c);
    g.setFont (lk.mono (px, 2).withExtraKerningFactor (0.2f));
    g.drawText (t, r, j, false);
}

void trefoil (juce::Graphics& g, juce::Point<float> c, float size, juce::Colour colour)
{
    const float r = size * 0.5f;
    g.setColour (colour);
    g.drawEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c), juce::jmax (1.0f, size * 0.07f));
    for (int i = 0; i < 3; ++i)
    {
        juce::Path p;
        const float s = juce::degreesToRadians (-30.0f + 120.0f * (float) i);
        p.addPieSegment (juce::Rectangle<float> (r * 1.64f, r * 1.64f).withCentre (c), s, s + juce::MathConstants<float>::pi / 3.0f, 0.0f);
        g.fillPath (p);
    }
    g.fillEllipse (juce::Rectangle<float> (r * 0.4f, r * 0.4f).withCentre (c));
}

void counter (juce::Graphics& g, const Look& lk, juce::Rectangle<float> r, const juce::String& text, float px)
{
    g.setColour (col::counter); g.fillRect (r);
    g.setColour (juce::Colours::black); g.drawRect (r, 1.0f);
    const int n = juce::jmax (1, text.length());
    const float cw = (r.getWidth() - 8.0f) / (float) n;
    g.setFont (lk.mono (px, 1));
    for (int k = 0; k < n; ++k)
    {
        const float x = r.getX() + 4.0f + (float) k * cw;
        if (k > 0) { g.setColour (juce::Colour (0xff2E2B27)); g.drawVerticalLine ((int) x, r.getY() + 3, r.getBottom() - 3); }
        g.setColour (col::counterTxt);
        g.drawText (juce::String::charToString (text[k]), juce::Rectangle<float> (x, r.getY(), cw, r.getHeight()), juce::Justification::centred, false);
    }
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
           "Alfa Slab One (JM Sole) and IBM Plex Mono (IBM) - SIL Open Font Licence 1.1.\n\n"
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
        licenceBox.setFont (look.mono (11.0f, 0));
        licenceBox.setColour (juce::TextEditor::backgroundColourId, col::paper);
        licenceBox.setColour (juce::TextEditor::textColourId, col::inkDark);
        licenceBox.setColour (juce::TextEditor::outlineColourId, col::ink);
        licenceBox.setColour (juce::TextEditor::focusedOutlineColourId, col::ink);
        licenceBox.setIndents (12, 10);
        licenceBox.setColour (juce::ScrollBar::thumbColourId, col::ink);
        licenceBox.getLookAndFeel().setColour (juce::ScrollBar::thumbColourId, col::ink);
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
        else g.fillAll (col::paper);

        paintSteps (g);
        paintPage (g);
        paintKeys (g);
    }

    void resized() override { licenceBox.setBounds (348, 112, 504, 276); }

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
            repaint (320, 20, 560, 448);
        }
    }

    // ------------------------------------------------------------------ painting
    void paintSteps (juce::Graphics& g)
    {
        const juce::StringArray steps = removeMode ? juce::StringArray { "REMOVE", "COMPLETE" }
                                                   : juce::StringArray { "WELCOME", "LICENCE", "DESTINATION", "COMPONENTS", "INSTALL", "COMPLETE" };
        const int cur = removeMode ? (page == done ? 1 : 0) : juce::jmin ((int) page, 5);
        label (g, look, "SETUP SEQUENCE", { 36, 168, 240, 16 }, col::inkDark);
        g.setColour (col::ink); g.fillRect (36.0f, 188.0f, 240.0f, 1.5f);
        for (int i = 0; i < steps.size(); ++i)
        {
            const auto r = juce::Rectangle<float> (28, 198.0f + (float) i * 38.0f, 256, 32);
            const bool active = i == cur, past = i < cur;
            if (active) { g.setColour (col::ink); g.fillRect (r); }
            else { g.setColour (col::rule); g.drawHorizontalLine ((int) r.getBottom() + 2, r.getX(), r.getRight()); }
            g.setColour (active ? col::paper : past ? col::ink : col::inkSoft);
            g.setFont (look.mono (13.0f, 2).withExtraKerningFactor (0.04f));
            g.drawText ((i < 10 ? "0" : "") + juce::String (i) + "  " + steps[i], r.reduced (10, 0), juce::Justification::centredLeft, false);
            if (past) trefoil (g, { r.getRight() - 18, r.getCentreY() }, 12.0f, col::ink);
        }
        label (g, look, "X SETUP  /  " + payloadVersion, { 36, 498, 240, 14 }, col::inkSoft, 9.0f);
        for (int k = 0; k < 5; ++k) trefoil (g, { 44.0f + (float) k * 22.0f, 524.0f }, 12.0f, col::ink);
    }

    void header (juce::Graphics& g, const juce::String& title, const juce::String& file)
    {
        g.setColour (col::inkDark);
        g.setFont (look.slab (30.0f));
        g.drawText (title, juce::Rectangle<float> (348, 34, 380, 44), juce::Justification::centredLeft, false);
        label (g, look, file, { 600, 46, 252, 18 }, col::ink, 9.0f, juce::Justification::centredRight);
        g.setColour (col::ink); g.fillRect (348.0f, 84.0f, 504.0f, 2.0f);
    }

    void body (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, float px = 12.0f, juce::Colour c = col::inkDark)
    {
        g.setColour (c);
        g.setFont (look.mono (px, 0));
        g.drawFittedText (text, r.toNearestInt(), juce::Justification::topLeft, 20, 1.0f);
    }

    // big option key (destination / component choice): square IBM key + lamp + two lines of text
    void optionKey (juce::Graphics& g, juce::Rectangle<int> r, bool on, juce::Colour lampOn, const juce::String& title,
                    const juce::String& sub, std::function<void()> action, bool locked = false)
    {
        auto rf = r.toFloat();
        if (! on) { g.setColour (juce::Colours::black.withAlpha (0.18f)); g.fillRect (rf.translated (0, 3)); }
        g.setColour (on ? col::white : col::cream);
        g.fillRect (rf.translated (0, on ? 2.0f : 0.0f));
        g.setColour (juce::Colour (0xff8E897E)); g.drawRect (rf.translated (0, on ? 2.0f : 0.0f), 1.0f);
        const auto lampC = juce::Point<float> (rf.getX() + 22, rf.getCentreY() + (on ? 2 : 0));
        g.setColour (on ? lampOn : juce::Colour (0xff2A2724));
        g.fillEllipse (juce::Rectangle<float> (10, 10).withCentre (lampC));
        if (on) { g.setColour (lampOn.withAlpha (0.35f)); g.fillEllipse (juce::Rectangle<float> (22, 22).withCentre (lampC)); }
        g.setColour (col::inkDark); g.setFont (look.mono (12.5f, 2).withExtraKerningFactor (0.06f));
        g.drawText (title, rf.withTrimmedLeft (44).withHeight (rf.getHeight() * 0.5f).translated (0, on ? 6.0f : 4.0f), juce::Justification::centredLeft, false);
        g.setColour (col::ink); g.setFont (look.mono (10.5f, 0));
        g.drawText (sub, rf.withTrimmedLeft (44).withTrimmedTop (rf.getHeight() * 0.5f).translated (0, on ? -2.0f : -4.0f), juce::Justification::centredLeft, true);
        if (locked) label (g, look, "REQUIRED", rf.withTrimmedRight (12).translated (0, on ? 2.0f : 0.0f), col::red, 9.0f, juce::Justification::centredRight);
        hits.push_back ({ r, std::move (action) });
    }

    void paintPage (juce::Graphics& g)
    {
        hits.clear();
        switch (page)
        {
            case welcome:
            {
                header (g, "X SETUP", "FILE 00  /  PROJECT X");
                body (g, "This setup installs X, a bass-first instrument, as a VST3 plugin for FL Studio and other VST3 hosts.",
                      { 348, 104, 504, 60 }, 12.5f);
                label (g, look, "BUILD", { 348, 186, 120, 14 });
                counter (g, look, { 348, 204, 160, 30 }, payloadVersion.paddedRight (' ', 8).substring (0, 8), 15.0f);
                label (g, look, "INSTALLED", { 540, 186, 160, 14 });
                counter (g, look, { 540, 204, 160, 30 }, (existing.isEmpty() ? juce::String ("NONE") : existing).paddedRight (' ', 8).substring (0, 8), 15.0f);
                body (g, existing.isEmpty()
                          ? juce::String ("No previous installation was found in the default folder.")
                          : "An existing X.vst3 was found. It will be moved to a backup folder before the new build is copied.",
                      { 348, 252, 504, 40 }, 11.0f, col::ink);
                body (g, "Close FL Studio (or any host that has X loaded) before continuing.", { 348, 300, 504, 40 }, 11.0f, col::red);
                const auto legacy = xs::InstallEngine::legacyMisplacedDir();
                if (legacy != juce::File() && legacy.getChildFile ("X.vst3").exists())
                    body (g, "A copy of X was put in the wrong folder by an earlier setup (" + legacy.getFullPathName()
                             + "). Installing for ALL USERS removes it.", { 348, 326, 504, 32 }, 10.5f, col::inkDark);
                if (existing.isNotEmpty())
                    optionKey (g, { 348, 360, 504, 60 }, false, col::red, "REMOVE X INSTEAD", "uninstall the existing build from " + opts.vst3Dir.getFileName(),
                               [this] { removeMode = true; setPage (removeConfirm); });
                break;
            }
            case licence:
            {
                header (g, "LICENCE", "FILE 01  /  READ FIRST");
                optionKey (g, { 348, 398, 504, 54 }, accepted, col::green, "I HAVE READ AND ACCEPT", "the terms and third-party notices above",
                           [this] { accepted = ! accepted; });
                break;
            }
            case destination:
            {
                header (g, "DESTINATION", "FILE 02  /  VST3 FOLDER");
                const bool sys = opts.allUsers;
                optionKey (g, { 348, 104, 504, 64 }, sys, col::lamp, "ALL USERS  (RECOMMENDED)",
                           xs::InstallEngine::systemVst3Dir().getFullPathName(), [this] { setDestination (true); });
                optionKey (g, { 348, 180, 504, 64 }, ! sys, col::lamp, "ONLY ME  (NO ADMINISTRATOR)",
                           xs::InstallEngine::userVst3Dir().getFullPathName(), [this] { setDestination (false); });
                body (g, sys ? "FL Studio scans this folder by default. Windows will ask for administrator permission during the copy."
                             : "Installs without administrator rights. Add this folder in FL Studio: Options > Manage plugins > Plugin search paths.",
                      { 348, 262, 504, 48 }, 11.0f, col::ink);
                label (g, look, "TARGET", { 348, 324, 120, 14 });
                g.setColour (col::counter); g.fillRect (348.0f, 342.0f, 504.0f, 30.0f);
                g.setColour (col::counterTxt); g.setFont (look.mono (11.5f, 1));
                g.drawText (opts.vst3Dir.getChildFile ("X.vst3").getFullPathName(), juce::Rectangle<float> (358, 342, 488, 30), juce::Justification::centredLeft, true);
                if (existing.isNotEmpty())
                    body (g, "X " + existing + " will be replaced by X " + xs::InstallEngine::payloadVersion() + ". A backup is kept outside the VST3 folders.", { 348, 384, 504, 30 }, 10.5f, col::ink);
                break;
            }
            case components:
            {
                header (g, "COMPONENTS", "FILE 03  /  SELECT");
                optionKey (g, { 348, 104, 504, 64 }, true, col::green, "X  VST3 PLUGIN", "instrument for FL Studio and other VST3 hosts", [] {}, true);
                optionKey (g, { 348, 180, 504, 64 }, opts.standalone, col::green, "X  STANDALONE APPLICATION",
                           "play X without a DAW  ->  " + opts.appDir.getFullPathName(), [this] { opts.standalone = ! opts.standalone; });
                const double mb = (double) xs::InstallEngine::payloadBytes (opts.standalone) / (1024.0 * 1024.0);
                label (g, look, "SPACE REQUIRED", { 348, 270, 200, 14 });
                counter (g, look, { 348, 288, 160, 30 }, juce::String (mb, 1).paddedLeft (' ', 5) + " MB", 15.0f);
                body (g, "Press INSTALL to begin. Factory presets are built into the plugin; user presets are saved to your profile and are never touched by setup.",
                      { 348, 336, 504, 60 }, 11.0f, col::ink);
                break;
            }
            case installing:
            case removing:
            {
                header (g, page == installing ? "INSTALLING" : "REMOVING", page == installing ? "FILE 04  /  IN PROGRESS" : "FILE R1  /  IN PROGRESS");
                const float p = elevated.load() ? (float) (0.5 + 0.45 * std::sin (frame * 0.08)) : progress.load();
                label (g, look, "PROGRESS", { 348, 112, 200, 14 });
                counter (g, look, { 348, 130, 120, 34 }, juce::String (juce::roundToInt (p * 100)).paddedLeft (' ', 3) + " %", 18.0f);
                // steel trough with ink fill and a lamp at the leading edge
                const juce::Rectangle<float> trough (348, 186, 504, 22);
                g.setColour (col::meterTrack); g.fillRect (trough);
                g.setColour (juce::Colours::black.withAlpha (0.25f)); g.drawRect (trough, 1.0f);
                const auto fill = trough.reduced (3).withWidth ((trough.getWidth() - 6) * juce::jlimit (0.0f, 1.0f, p));
                g.setColour (col::inkDark); g.fillRect (fill);
                g.setColour (col::lamp); g.fillEllipse (juce::Rectangle<float> (8, 8).withCentre ({ fill.getRight(), fill.getCentreY() }));
                juce::String item;
                { const juce::ScopedLock sl (itemLock); item = currentItem; }
                label (g, look, elevated.load() ? "AUTHORISED PROCESS RUNNING (ADMINISTRATOR)" : "CURRENT ITEM", { 348, 228, 504, 14 });
                g.setColour (col::ink); g.setFont (look.mono (10.5f, 0));
                g.drawText (item, juce::Rectangle<float> (348, 246, 504, 18), juce::Justification::centredLeft, true);
                // running log: completed stages tick off with a trefoil, newest at the bottom
                juce::StringArray dl;
                { const juce::ScopedLock sl (itemLock); dl = doneItems; }
                label (g, look, "LOG", { 348, 278, 120, 14 });
                g.setColour (col::ink); g.fillRect (348.0f, 296.0f, 504.0f, 1.0f);
                const int first = juce::jmax (0, dl.size() - 6);
                for (int i = first; i < dl.size(); ++i)
                {
                    const float y = 304.0f + (float) (i - first) * 22.0f;
                    trefoil (g, { 356.0f, y + 9.0f }, 11.0f, col::ink);
                    g.setColour (col::inkDark); g.setFont (look.mono (10.0f, 0));
                    g.drawText (dl[i], juce::Rectangle<float> (372, y, 480, 18), juce::Justification::centredLeft, true);
                }
                break;
            }
            case done:
            {
                const bool ok = result.ok;
                header (g, ok ? "COMPLETE" : "FAILED", ok ? "FILE 05  /  NOMINAL" : "FILE 05  /  ATTENTION");
                g.setColour (ok ? col::green : col::red); g.fillRect (348.0f, 104.0f, 8.0f, 52.0f);
                body (g, result.message, { 368, 104, 484, 52 }, 13.0f);
                if (ok && ! removeMode)
                {
                    label (g, look, "NEXT IN FL STUDIO", { 348, 176, 300, 14 });
                    body (g, "1  Options > Manage plugins > Find more plugins\n"
                             "2  Add X from the instrument list (Plugin database > Generators)\n"
                             "3  The factory presets are in X's left panel and in FL's preset menu"
                             + juce::String (opts.allUsers ? "" : "\n4  ONLY ME: add the target folder to FL's plugin search paths first"),
                          { 348, 196, 504, 92 }, 11.0f);
                    optionKey (g, { 348, 304, 504, 56 }, false, col::lamp, "OPEN THE INSTALL FOLDER", opts.vst3Dir.getFullPathName(),
                               [this] { opts.vst3Dir.revealToUser(); });
                }
                juce::String log = result.log.joinIntoString ("\n");
                g.setColour (col::inkSoft); g.setFont (look.mono (9.5f, 0));
                g.drawFittedText (log, juce::Rectangle<int> (348, 372, 504, 84), juce::Justification::topLeft, 6, 1.0f);
                break;
            }
            case removeConfirm:
            {
                header (g, "REMOVE X", "FILE R0  /  UNINSTALL");
                body (g, "This removes X.vst3" + juce::String (opts.standalone ? " and the Standalone application" : "") + " from:\n" + opts.vst3Dir.getFullPathName()
                         + "\n\nYour user presets and settings are kept. Close FL Studio first.", { 348, 104, 504, 120 }, 12.0f);
                label (g, look, "INSTALLED", { 348, 240, 160, 14 });
                counter (g, look, { 348, 258, 160, 30 }, (existing.isEmpty() ? juce::String ("NONE") : existing).paddedRight (' ', 8).substring (0, 8), 15.0f);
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
            if (down && look.keyDown[(size_t) i].isValid()) g.drawImage (look.keyDown[(size_t) i], r.toFloat());
            g.setColour (i == 1 ? col::inkDark : col::white);
            g.setFont (look.mono (12.0f, 2).withExtraKerningFactor (0.15f));
            g.drawText (keyCaption (i), r.toFloat().translated (10.0f, down ? 1.0f : -1.0f), juce::Justification::centred, false);
            if (! en) { g.setColour (col::cream.withAlpha (0.55f)); g.fillRect (r.reduced (1)); }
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
        if (args.contains ("--elevated-install"))
        {
            auto o = xs::InstallEngine::defaults (args.contains ("allusers"));
            o.standalone = args.contains ("standalone");
            const auto r = xs::InstallEngine::install (o, {}, nullptr, juce::File::getSpecialLocation (juce::File::currentExecutableFile));
            const int li = args.indexOf ("--log");
            if (li >= 0) juce::File (args[li + 1]).replaceWithText ((r.ok ? "OK\n" : "FAIL\n") + r.message + "\n" + r.log.joinIntoString ("\n"));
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
            : DocumentWindow ("X Setup", col::paper, DocumentWindow::closeButton | DocumentWindow::minimiseButton)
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
