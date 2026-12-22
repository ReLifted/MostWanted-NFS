#pragma once

#include <windows.h>
#include <string>

namespace relifted {

inline std::wstring SharedLauncher() {
    wchar_t local[32768];
    const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", local, 32768);
    if (!size || size >= 32768) return {};
    return std::wstring(local) + L"\\ReLifted\\Launcher\\ReLiftedLauncher.exe";
}

inline bool Run(const std::wstring& exe, const std::wstring& root, const wchar_t* action, bool wait) {
    if (exe.empty() || GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    std::wstring command = L"\"" + exe + L"\" " + action + L" \"" + root + L"\\relifted.game.json\"";
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION process{};
    if (!CreateProcessW(exe.c_str(), command.data(), nullptr, nullptr, FALSE, 0,
                        nullptr, root.c_str(), &si, &process)) return false;
    CloseHandle(process.hThread);
    DWORD code = 0;
    const bool ok = !wait || (WaitForSingleObject(process.hProcess, INFINITE) == WAIT_OBJECT_0 &&
                               GetExitCodeProcess(process.hProcess, &code) && code == 0);
    CloseHandle(process.hProcess);
    return ok;
}

inline bool Open(const std::wstring& root) {
    if (GetFileAttributesW((root + L"\\relifted.game.json").c_str()) == INVALID_FILE_ATTRIBUTES) return false;
    const auto shared = SharedLauncher();
    if (!shared.empty() && GetFileAttributesW(shared.c_str()) != INVALID_FILE_ATTRIBUTES)
        return Run(shared, root, L"--manifest", false);
    return GetFileAttributesW((root + L"\\data\\relifted.portable").c_str()) != INVALID_FILE_ATTRIBUTES &&
           Run(root + L"\\data\\ReLiftedLauncher.exe", root, L"--manifest", false);
}

inline bool RegisterGame(const std::wstring& root) {
    const auto setup = root + L"\\data\\ReLiftedLauncherSetup.exe";
    const bool ok = Run(setup, root, L"--install-game", true);
    if (ok) DeleteFileW(setup.c_str());
    return ok;
}

inline void UnregisterGame(const std::wstring& root) {
    Run(SharedLauncher(), root, L"--unregister-game", true);
}

} // namespace relifted
