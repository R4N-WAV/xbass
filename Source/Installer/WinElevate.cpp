// Kept in its own translation unit so <windows.h> never meets the JUCE headers.
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include "WinElevate.h"

int xsRunElevatedAndWait (const wchar_t* exe, const wchar_t* args)
{
    SHELLEXECUTEINFOW info {};
    info.cbSize = sizeof (info);
    info.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
    info.lpVerb = L"runas";
    info.lpFile = exe;
    info.lpParameters = args;
    info.nShow = SW_HIDE;
    if (! ShellExecuteExW (&info))
        return GetLastError() == ERROR_CANCELLED ? -2 : -1;
    if (info.hProcess == nullptr) return -1;
    WaitForSingleObject (info.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess (info.hProcess, &code);
    CloseHandle (info.hProcess);
    return (int) code;
}
#endif
