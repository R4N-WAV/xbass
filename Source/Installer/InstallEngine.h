// X Setup - install engine (no GUI). Extracts the embedded payload (X.vst3 bundle + optional Standalone),
// backs up any previous install, verifies the result, and (Windows) registers an uninstaller.
#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>

namespace xs
{
struct Options
{
    bool allUsers = true;      // system VST3 folder (needs admin on Windows) vs per-user folder
    bool standalone = false;   // also install the Standalone application
    juce::File vst3Dir, appDir;   // resolved destinations
};

struct Result
{
    bool ok = false;
    juce::String message;
    juce::StringArray log;
};

class InstallEngine
{
public:
    static juce::File systemVst3Dir();
    static juce::File userVst3Dir();
    static juce::File legacyMisplacedDir();   // wrong folder used by early setup builds (Windows: C:\Common Files\VST3)
    static juce::File appDir (bool allUsers);
    static juce::String standaloneName();
    static Options defaults (bool allUsers);

    static juce::String payloadVersion();                          // version of the embedded build
    static juce::String installedVersion (const juce::File& vst3Dir); // "" if not installed
    static juce::int64 payloadBytes (bool includeStandalone);       // uncompressed size
    static bool canWrite (const juce::File& dir);

    // progress callback: fraction 0..1 and the item being processed. Safe to call from a worker thread.
    using Progress = std::function<void (float, const juce::String&)>;
    static Result install (const Options&, const Progress&, const std::atomic<bool>* cancel = nullptr,
                           const juce::File& uninstallerSource = {});
    static Result uninstall (const juce::File& vst3Dir, const juce::File& appDir);
};
} // namespace xs
