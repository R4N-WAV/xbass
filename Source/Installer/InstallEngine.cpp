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

juce::File InstallEngine::backupRoot (bool allUsers)
{
   #if JUCE_WINDOWS
    return juce::File::getSpecialLocation (allUsers ? juce::File::commonApplicationDataDirectory : juce::File::userApplicationDataDirectory)
               .getChildFile ("X").getChildFile ("Backups");
   #else
    juce::ignoreUnused (allUsers);
    return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("X").getChildFile ("Backups");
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
    o.backupDir = backupRoot (allUsers);
    o.otherVst3Dirs.add (allUsers ? userVst3Dir() : systemVst3Dir());
    if (legacyMisplacedDir() != juce::File()) o.otherVst3Dirs.add (legacyMisplacedDir());
    return o;
}

// rename when possible; otherwise copy + delete (e.g. a different volume)
static bool moveDirectory (const juce::File& from, const juce::File& to)
{
    if (from.moveFileTo (to)) return true;
    if (from.isDirectory() && from.copyDirectoryTo (to)) { if (from.deleteRecursively()) return true; to.deleteRecursively(); }
    return false;
}

static juce::File newBackupSlot (const juce::File& backupDir, const juce::String& tag)
{
    return backupDir.getNonexistentChildFile ("X.vst3." + juce::Time::getCurrentTime().formatted ("%Y%m%d-%H%M%S") + tag, {}, false);
}

static void pruneBackups (const juce::File& backupDir, const juce::File& keep)
{
    auto all = backupDir.findChildFiles (juce::File::findDirectories, false, "X.vst3.*");
    all.sort();   // names carry the timestamp: oldest first
    while (all.size() > InstallEngine::keepBackups) { if (all.getFirst() != keep) all.getFirst().deleteRecursively(); all.remove (0); }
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
    juce::WindowsRegistry::setValue (root + "Publisher", "R4N");
    juce::WindowsRegistry::setValue (root + "InstallLocation", o.vst3Dir.getFullPathName());
    juce::WindowsRegistry::setValue (root + "UninstallString",
        "\"" + dest.getFullPathName() + "\" --uninstall " + (o.allUsers ? "allusers" : "user"));
    juce::WindowsRegistry::setValue (root + "QuietUninstallString",
        "\"" + dest.getFullPathName() + "\" --quiet-uninstall " + (o.allUsers ? "allusers" : "user"));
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

    // 1. back up a previous install OUTSIDE the VST3 folder (newest 3 kept). Unique name even within one second.
    const auto backupDir = o.backupDir != juce::File() ? o.backupDir : backupRoot (o.allUsers);
    juce::File backup;
    if (bundle.exists())
    {
        report (0.06f, "BACKING UP PREVIOUS BUILD  " + installedVersion (o.vst3Dir));
        if (! backupDir.createDirectory()) { r.message = "Cannot create the backup folder " + backupDir.getFullPathName(); return r; }
        const auto dest = newBackupSlot (backupDir, {});
        const auto previousVersion = installedVersion (o.vst3Dir);
        if (! moveDirectory (bundle, dest)) { r.message = "Cannot back up the existing X.vst3 (is a DAW using it? Close FL Studio and retry)."; return r; }
        backup = dest;
        r.log.add ("backed up previous build " + previousVersion + " -> " + dest.getFullPathName());
        pruneBackups (backupDir, backup);
    }
    // on cancel/failure: remove the partial bundle and put the previous build back, so the host keeps a working X
    auto rollback = [&] (const juce::String& why)
    {
        bundle.deleteRecursively();
        if (backup.exists() && moveDirectory (backup, bundle)) r.log.add ("restored the previous build");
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

    // 4. make this the only X a host can see
    report (0.94f, "RETIRING OLDER COPIES OF X");
    for (const auto& dir : o.otherVst3Dirs)
    {
        if (dir == juce::File() || dir == o.vst3Dir) continue;
        const auto old = dir.getChildFile ("X.vst3");
        if (! old.exists()) continue;
        const auto oldVersion = installedVersion (dir);
        backupDir.createDirectory();
        if (moveDirectory (old, newBackupSlot (backupDir, "-retired")))
            r.log.add ("retired older X " + oldVersion + " from " + dir.getFullPathName());
        else
            r.warnings.add ("An older X (" + oldVersion + ") is still in " + dir.getFullPathName()
                            + " and could not be removed. Your DAW may list X twice; delete that X.vst3 or run X Setup for that folder.");
    }
    juce::Array<juce::File> scanned { o.vst3Dir };
    scanned.addArray (o.otherVst3Dirs);
    for (const auto& dir : scanned)
    {
        if (dir == juce::File()) continue;
        const auto legacyBackups = dir.getChildFile ("_X_backups");   // used by setup builds before 0.2.0
        if (! legacyBackups.isDirectory()) continue;
        backupDir.createDirectory();
        for (const auto& old : legacyBackups.findChildFiles (juce::File::findDirectories, false))
            moveDirectory (old, backupDir.getNonexistentChildFile (old.getFileName(), {}, false));
        if (legacyBackups.deleteRecursively()) r.log.add ("moved old backups out of " + dir.getFullPathName());
        else r.warnings.add ("Old X backups remain in " + legacyBackups.getFullPathName() + ". Delete that folder so your DAW cannot load an old X from it.");
    }
    pruneBackups (backupDir, backup);
    const auto legacy = legacyMisplacedDir();   // tidy the folder early builds created by mistake, if now empty
    if (legacy != juce::File() && legacy != o.vst3Dir && legacy.isDirectory() && legacy.findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty())
    {
        legacy.deleteFile();
        if (legacy.getParentDirectory().findChildFiles (juce::File::findFilesAndDirectories, false).isEmpty()) legacy.getParentDirectory().deleteFile();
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
    r.message = "X " + payloadVersion() + " is installed." + (r.warnings.isEmpty() ? juce::String() : "\n" + r.warnings.joinIntoString ("\n"));
    return r;
}

Result InstallEngine::uninstall (const juce::File& vst3Dir, const juce::File& appDirectory, const juce::File& backupDir)
{
    Result r;
    if (vst3Dir.getChildFile ("_X_backups").deleteRecursively()) {}
    if (backupDir != juce::File() && backupDir.isDirectory() && backupDir.deleteRecursively()) r.log.add ("removed backups " + backupDir.getFullPathName());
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
