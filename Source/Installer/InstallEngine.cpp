#include "InstallEngine.h"
#include "InstallerData.h"
#if JUCE_WINDOWS
 #include "WinElevate.h"
#endif

namespace xs
{
static std::unique_ptr<juce::ZipFile> openPayload()
{
    auto* stream = new juce::MemoryInputStream (InstallerData::x_payload_zip, (size_t) InstallerData::x_payload_zipSize, false);
    return std::make_unique<juce::ZipFile> (stream, true);
}

juce::File InstallEngine::systemVst3Dir()
{
   #if JUCE_WINDOWS
    // Steinberg's system location: %CommonProgramFiles%\VST3 = C:\Program Files\Common Files\VST3 for a 64-bit host.
    // CommonProgramW6432 always names the 64-bit folder; CommonProgramFiles is the fallback.
    for (auto* var : { "CommonProgramW6432", "CommonProgramFiles" })
    {
        const auto v = juce::SystemStats::getEnvironmentVariable (var, {});
        if (v.isNotEmpty()) return juce::File (v).getChildFile ("VST3");
    }
    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("Common Files").getChildFile ("VST3");
   #elif JUCE_MAC
    return juce::File ("/Library/Audio/Plug-Ins/VST3");
   #else
    return juce::File ("/usr/lib/vst3");
   #endif
}

juce::File InstallEngine::legacyMisplacedDir()
{
   #if JUCE_WINDOWS
    return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getSiblingFile ("Common Files").getChildFile ("VST3");
   #else
    return {};
   #endif
}

juce::File InstallEngine::userVst3Dir()
{
   #if JUCE_WINDOWS
    // Steinberg's per-user location: %LOCALAPPDATA%\Programs\Common\VST3
    return juce::File (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {})).getChildFile ("Programs\\Common\\VST3");
   #elif JUCE_MAC
    return juce::File ("~/Library/Audio/Plug-Ins/VST3");
   #else
    return juce::File ("~/.vst3");
   #endif
}

juce::File InstallEngine::appDir (bool allUsers)
{
   #if JUCE_WINDOWS
    if (allUsers) return juce::File::getSpecialLocation (juce::File::globalApplicationsDirectory).getChildFile ("X");
    return juce::File (juce::SystemStats::getEnvironmentVariable ("LOCALAPPDATA", {})).getChildFile ("Programs\\X");
   #elif JUCE_MAC
    return allUsers ? juce::File ("/Applications") : juce::File ("~/Applications");
   #else
    juce::ignoreUnused (allUsers);
    return juce::File ("~/.local/share/X");
   #endif
}

juce::String InstallEngine::standaloneName()
{
   #if JUCE_WINDOWS
    return "X.exe";
   #else
    return "X";
   #endif
}

Options InstallEngine::defaults (bool allUsers)
{
    Options o;
    o.allUsers = allUsers;
    o.vst3Dir = allUsers ? systemVst3Dir() : userVst3Dir();
    o.appDir = appDir (allUsers);
    return o;
}

static juce::String versionFromModuleInfo (const juce::String& json)
{
    // moduleinfo.json is JSON5-ish; the first "Version" key is the plugin version
    const int i = json.indexOf ("\"Version\"");
    if (i < 0) return {};
    return json.substring (i).fromFirstOccurrenceOf (":", false, false).fromFirstOccurrenceOf ("\"", false, false).upToFirstOccurrenceOf ("\"", false, false);
}

juce::String InstallEngine::payloadVersion()
{
    auto zip = openPayload();
    if (auto* e = zip->getEntry ("X.vst3/Contents/Resources/moduleinfo.json"))
        if (std::unique_ptr<juce::InputStream> in (zip->createStreamForEntry (*e)); in != nullptr)
            return versionFromModuleInfo (in->readEntireStreamAsString());
    return "unknown";
}

juce::String InstallEngine::installedVersion (const juce::File& vst3Dir)
{
    const auto bundle = vst3Dir.getChildFile ("X.vst3");
    if (! bundle.exists()) return {};
    const auto v = versionFromModuleInfo (bundle.getChildFile ("Contents/Resources/moduleinfo.json").loadFileAsString());
    return v.isNotEmpty() ? v : juce::String ("unknown");
}

juce::int64 InstallEngine::payloadBytes (bool includeStandalone)
{
    auto zip = openPayload();
    juce::int64 n = 0;
    for (int i = 0; i < zip->getNumEntries(); ++i)
    {
        const auto* e = zip->getEntry (i);
        if (e->filename.startsWith ("X.vst3/") || (includeStandalone && e->filename == standaloneName()))
            n += e->uncompressedSize;
    }
    return n;
}

bool InstallEngine::canWrite (const juce::File& dir)
{
    auto d = dir;
    while (! d.exists() && d.getParentDirectory() != d) d = d.getParentDirectory();
    if (! d.isDirectory()) return false;
    const auto probe = d.getNonexistentChildFile (".x_write_probe", ".tmp");
    const bool ok = probe.replaceWithText ("x");
    probe.deleteFile();
    return ok;
}

#if JUCE_WINDOWS
static void registerUninstaller (const Options& o, const juce::File& uninstallerSource, juce::StringArray& log)
{
    if (! uninstallerSource.existsAsFile()) return;
    const auto dest = o.appDir.getChildFile ("X Setup.exe");
    if (uninstallerSource != dest && ! uninstallerSource.copyFileTo (dest)) { log.add ("could not copy uninstaller"); return; }
    const juce::String root = (o.allUsers ? "HKEY_LOCAL_MACHINE" : "HKEY_CURRENT_USER") + juce::String ("\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\X\\");
    juce::WindowsRegistry::setValue (root + "DisplayName", "X (bass instrument)");
    juce::WindowsRegistry::setValue (root + "DisplayVersion", InstallEngine::payloadVersion());
    juce::WindowsRegistry::setValue (root + "Publisher", "X Audio");
    juce::WindowsRegistry::setValue (root + "InstallLocation", o.vst3Dir.getFullPathName());
    juce::WindowsRegistry::setValue (root + "UninstallString",
        "\"" + dest.getFullPathName() + "\" --uninstall " + (o.allUsers ? "allusers" : "user"));
    juce::WindowsRegistry::setValue (root + "NoModify", (juce::uint32) 1);
    juce::WindowsRegistry::setValue (root + "NoRepair", (juce::uint32) 1);
    log.add ("registered in Apps & Features");
}
#endif

Result InstallEngine::install (const Options& o, const Progress& progress, const std::atomic<bool>* cancel, const juce::File& uninstallerSource)
{
    Result r;
    auto report = [&] (float f, const juce::String& s) { if (progress) progress (f, s); };
    auto zip = openPayload();
    if (zip->getNumEntries() == 0) { r.message = "The installer payload is empty or damaged."; return r; }

    report (0.02f, "CHECKING DESTINATION  " + o.vst3Dir.getFullPathName());
    if (! o.vst3Dir.createDirectory()) { r.message = "Cannot create " + o.vst3Dir.getFullPathName(); return r; }
    const auto bundle = o.vst3Dir.getChildFile ("X.vst3");

    // 1. back up a previous install (kept: newest 3 backups). Unique name even for two installs in one second.
    juce::File backup;
    if (bundle.exists())
    {
        report (0.06f, "BACKING UP PREVIOUS BUILD");
        const auto backups = o.vst3Dir.getChildFile ("_X_backups");
        backups.createDirectory();
        const auto dest = backups.getNonexistentChildFile ("X.vst3." + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S"), {}, false);
        if (! bundle.moveFileTo (dest)) { r.message = "Cannot back up the existing X.vst3 (is a DAW using it? Close FL Studio and retry)."; return r; }
        backup = dest;
        r.log.add ("backed up previous build -> " + dest.getFullPathName());
        auto old = backups.findChildFiles (juce::File::findDirectories, false, "X.vst3.*");
        old.sort();
        while (old.size() > 3) { if (old.getFirst() != backup) old.getFirst().deleteRecursively(); old.remove (0); }
    }
    // on cancel/failure: remove the partial bundle and put the previous build back, so the host keeps a working X
    auto rollback = [&] (const juce::String& why)
    {
        bundle.deleteRecursively();
        if (backup.exists() && backup.moveFileTo (bundle)) r.log.add ("restored the previous build");
        r.message = why;
        return r;
    };

    // 2. extract
    juce::Array<int> todo;
    for (int i = 0; i < zip->getNumEntries(); ++i)
    {
        const auto& name = zip->getEntry (i)->filename;
        if (name.startsWith ("X.vst3/") || (o.standalone && name == standaloneName())) todo.add (i);
    }
    for (int k = 0; k < todo.size(); ++k)
    {
        if (cancel != nullptr && cancel->load()) return rollback ("Cancelled. Nothing was left half-installed.");
        const auto* e = zip->getEntry (todo[k]);
        const auto target = e->filename == standaloneName() ? o.appDir : o.vst3Dir;
        if (e->filename == standaloneName() && ! o.appDir.createDirectory()) { r.message = "Cannot create " + o.appDir.getFullPathName(); return r; }
        report (0.10f + 0.78f * (float) k / (float) todo.size(), "WRITING  " + e->filename);
        const auto res = zip->uncompressEntry (todo[k], target, true);
        if (res.failed()) return rollback ("Failed writing " + e->filename + ": " + res.getErrorMessage());
    }
   #if ! JUCE_WINDOWS
    for (auto& f : bundle.findChildFiles (juce::File::findFiles, true, "*.so")) f.setExecutePermission (true);
    if (o.standalone) o.appDir.getChildFile (standaloneName()).setExecutePermission (true);
   #endif

    // 3. verify
    report (0.90f, "VERIFYING BUNDLE AGAINST PAYLOAD");
    const auto info = bundle.getChildFile ("Contents/Resources/moduleinfo.json");
    if (! info.existsAsFile() || installedVersion (o.vst3Dir) != payloadVersion())
        return rollback ("Verification failed: the installed bundle does not match the installer.");
   #if JUCE_WINDOWS
    // load X exactly as a host's scan does; if Windows refuses, FL Studio would silently skip it
    report (0.92f, "LOAD TEST  (as FL Studio's scan does)");
    const auto dll = bundle.getChildFile ("Contents\\x86_64-win\\X.vst3");
    const long err = xsProbePluginDll (dll.getFullPathName().toWideCharPointer());
    if (err != 0)
    {
        const juce::String why = err == 126 ? "a DLL it depends on is missing"
                               : err == 127 ? "a function it needs is missing (outdated system runtime)"
                               : err == 193 ? "wrong processor architecture"
                               : err == -1 ? "it has no VST3 factory export"
                               : "Windows error " + juce::String (err);
        r.log.add ("load test FAILED: " + why);
        r.message = "X was copied, but Windows could not load it (" + why + "). FL Studio will not list it. Please send this message to the developer.";
        return r;
    }
    r.log.add ("load test passed: Windows loads X.vst3 and finds its VST3 factory");
   #endif
    r.log.add ("installed X.vst3 " + payloadVersion() + " -> " + o.vst3Dir.getFullPathName());
    if (o.standalone) r.log.add ("installed Standalone -> " + o.appDir.getChildFile (standaloneName()).getFullPathName());

    // remove a copy misplaced by an earlier setup build (C:\Common Files\VST3), so hosts see exactly one X
    const auto legacy = legacyMisplacedDir();
    if (o.allUsers && legacy != juce::File() && legacy != o.vst3Dir && legacy.getChildFile ("X.vst3").exists())
    {
        report (0.94f, "REMOVING MISPLACED COPY  " + legacy.getFullPathName());
        if (legacy.getChildFile ("X.vst3").deleteRecursively())
        {
            r.log.add ("removed misplaced copy from " + legacy.getFullPathName());
            legacy.getChildFile ("_X_backups").deleteRecursively();
            if (legacy.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty()) legacy.deleteFile();
            if (legacy.getParentDirectory().findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty())
                legacy.getParentDirectory().deleteFile();
        }
        else r.log.add ("could not remove misplaced copy in " + legacy.getFullPathName());
    }

   #if JUCE_WINDOWS
    report (0.97f, "REGISTERING UNINSTALLER");
    o.appDir.createDirectory();
    registerUninstaller (o, uninstallerSource, r.log);
   #else
    juce::ignoreUnused (uninstallerSource);
   #endif
    report (1.0f, "COMPLETE");
    r.ok = true;
    r.message = "X " + payloadVersion() + " is installed.";
    return r;
}

Result InstallEngine::uninstall (const juce::File& vst3Dir, const juce::File& appDirectory)
{
    Result r;
    const auto bundle = vst3Dir.getChildFile ("X.vst3");
    if (bundle.exists() && ! bundle.deleteRecursively()) { r.message = "Cannot remove " + bundle.getFullPathName() + " (close your DAW and retry)."; return r; }
    r.log.add ("removed " + bundle.getFullPathName());
    const auto exe = appDirectory.getChildFile (standaloneName());
    if (exe.existsAsFile()) { exe.deleteFile(); r.log.add ("removed " + exe.getFullPathName()); }
    const auto legacy = legacyMisplacedDir();
    if (legacy != juce::File() && legacy.getChildFile ("X.vst3").exists() && legacy.getChildFile ("X.vst3").deleteRecursively())
        r.log.add ("removed misplaced copy from " + legacy.getFullPathName());
   #if JUCE_WINDOWS
    for (auto* hive : { "HKEY_LOCAL_MACHINE", "HKEY_CURRENT_USER" })
        juce::WindowsRegistry::deleteKey (juce::String (hive) + "\\Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\X");
   #endif
    r.ok = true;
    r.message = "X has been removed. Your saved presets were kept.";
    return r;
}
} // namespace xs
