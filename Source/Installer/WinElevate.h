#pragma once
// Runs `exe args` elevated (UAC "runas") and waits. Returns the process exit code,
// -2 if the user declined the UAC prompt, -1 on any other failure. Windows only.
int xsRunElevatedAndWait (const wchar_t* exe, const wchar_t* args);

// Loads a plugin binary the way a host does (LoadLibraryEx) and looks up GetPluginFactory.
// Returns 0 on success, otherwise the Windows error code (126 = a dependency DLL is missing,
// 127 = an entry point is missing, e.g. a too-old C++ runtime, 193 = wrong architecture). -1 = no factory export.
long xsProbePluginDll (const wchar_t* path);
