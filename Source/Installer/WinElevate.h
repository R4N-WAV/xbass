#pragma once
// Runs `exe args` elevated (UAC "runas") and waits. Returns the process exit code,
// -2 if the user declined the UAC prompt, -1 on any other failure. Windows only.
int xsRunElevatedAndWait (const wchar_t* exe, const wchar_t* args);
