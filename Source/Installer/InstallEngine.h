// X Setup - install engine (no GUI). Extracts the embedded payload (X.vst3 bundle + optional Standalone),
// backs up any previous install, verifies the result, and (Windows) registers an uninstaller.
//
// Replacing an old X (0.2.0): after a successful install exactly one X.vst3 is visible to hosts.
//   - Backups live OUTSIDE every VST3 folder (backupDir). Hosts scan VST3 folders recursively, and an old
//     backup inside one (VST3\_X_backups\...\X.vst3) could be found and loaded as a second, stale X.
//   - _X_backups folders left in VST3 folders by earlier setup builds are moved out to backupDir.
//   - An X.vst3 in another standard VST3 folder (the other install scope, or the misplaced folder of early
//     builds) is retired to backupDir, so the host cannot pick up an old build from there.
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
    juce::File backupDir;         // previous builds go here - never inside a VST3 folder
    juce::Array<juce::File> otherVst3Dirs;   // other folders where an old X may live; retired after install
};

struct Result
{
    bool ok = false;
    juce::String message;
    juce::StringArray log;
    juce::StringArray warnings;   // install succeeded, but something the user should know (e.g. an old copy we could not remove)
};

class InstallEngine
{
public:
    static juce::File systemVst3Dir();
    static juce::File userVst3Dir();
    static juce::File legacyMisplacedDir();   // wrong folder used by early setup builds (Windows: C:\Common Files\VST3)
    static juce::File appDir (bool allUsers);
    static juce::File backupRoot (bool allUsers);   // Windows: %ProgramData%\X\Backups or %APPDATA%\X\Backups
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
    static Result uninstall (const juce::File& vst3Dir, const juce::File& appDir, const juce::File& backupDir = {});
    static constexpr int keepBackups = 3;
};
} // namespace xs
