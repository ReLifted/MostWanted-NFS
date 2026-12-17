#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objbase.h>
#include <shellapi.h>
#include <shlobj.h>

#include "installer_version.h"
#include <string>
#include "../../../app/stub/relifted.h"
#include <vector>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "user32.lib")

namespace {

const wchar_t* kAppName = L"Most Wanted ReLifted";
const wchar_t* kUninstallRegKey = L"Software\\Microsoft\\Windows\\CurrentVersion\\Uninstall\\MostWantedReLifted";

std::wstring SelfPath() {
  std::wstring buf(MAX_PATH, L'\0');
  DWORD n = 0;
  while ((n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()))) == buf.size()) {
    buf.resize(buf.size() * 2);
  }
  buf.resize(n);
  return buf;
}

std::wstring GetKnownFolder(REFKNOWNFOLDERID id) {
  PWSTR raw = nullptr;
  std::wstring out;
  if (SUCCEEDED(SHGetKnownFolderPath(id, 0, nullptr, &raw)) && raw) {
    out = raw;
    CoTaskMemFree(raw);
  }
  return out;
}

std::wstring Join(const std::wstring& a, const std::wstring& b) {
  if (a.empty()) return b;
  if (a.back() == L'\\' || a.back() == L'/') return a + b;
  return a + L"\\" + b;
}

}  // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);

  int argc = 0;
  wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
  bool silent = false;
  for (int i = 1; argv && i < argc; ++i) {
    std::wstring a = argv[i];
    if (a == L"--silent" || a == L"/S") silent = true;
  }
  if (argv) LocalFree(argv);

  if (!silent) {
    int res = MessageBoxW(
        nullptr,
        L"Uninstall Most Wanted ReLifted?\n\nYour save games, settings, mods, and Documents\\nfsmw profiles will be preserved.",
        kAppName, MB_YESNO | MB_ICONQUESTION);
    if (res != IDYES) {
      CoUninitialize();
      return 0;
    }
  }

  std::wstring self = SelfPath();
  size_t slash = self.find_last_of(L"\\/");
  std::wstring installDir = (slash != std::wstring::npos) ? self.substr(0, slash) : L".";

  relifted::UnregisterGame(installDir);

  // Remove only installed application binaries and docs; never touch saves, settings, mods, or shader caches.
  const std::vector<std::wstring> files = {
      L"Most Wanted ReLifted.exe",
      L"relifted.game.json",
      L"data\\logo-mw.png",
      L"data\\nfsmw.ico",
      L"data\\ReLiftedLauncherSetup.exe",
      L"LICENSE",
      L"THIRD_PARTY_NOTICES.md",
      L"README.md",
      L"data\\nfsmw.exe",
      L"data\\nfsmw_" RELIFTED_MODULE_FAMILY L".dll",
      L"data\\rexruntime.dll",
      L"data\\rexgpu-xenos.dll",
      L"data\\concrt140.dll",
      L"data\\msvcp140.dll",
      L"data\\msvcp140_1.dll",
      L"data\\msvcp140_2.dll",
      L"data\\msvcp140_atomic_wait.dll",
      L"data\\msvcp140_codecvt_ids.dll",
      L"data\\vccorlib140.dll",
      L"data\\vcruntime140.dll",
      L"data\\vcruntime140_1.dll",
      L"data\\vcruntime140_threads.dll",
  };
  for (const auto& rel : files) {
    DeleteFileW(Join(installDir, rel).c_str());
  }

  // Remove data\ only if empty (preserves saves/settings/mods/shaders if present)
  RemoveDirectoryW(Join(installDir, L"data").c_str());

  // Remove shortcuts
  std::wstring desktop = GetKnownFolder(FOLDERID_Desktop);
  if (!desktop.empty()) {
    DeleteFileW(Join(desktop, L"Most Wanted ReLifted.lnk").c_str());
  }
  std::wstring programs = GetKnownFolder(FOLDERID_Programs);
  if (!programs.empty()) {
    std::wstring menuDir = Join(programs, kAppName);
    DeleteFileW(Join(menuDir, L"Most Wanted ReLifted.lnk").c_str());
    DeleteFileW(Join(menuDir, L"Uninstall Most Wanted ReLifted.lnk").c_str());
    RemoveDirectoryW(menuDir.c_str());
  }

  // Remove per-user uninstall registry entry
  RegDeleteKeyW(HKEY_CURRENT_USER, kUninstallRegKey);

  if (!silent) {
    MessageBoxW(nullptr, L"Most Wanted ReLifted has been uninstalled.\nYour saves and settings were preserved.",
                kAppName, MB_OK | MB_ICONINFORMATION);
  }

  // Schedule silent self-delete of Uninstall.exe and empty installDir
  std::wstring cmd = L"cmd.exe /c \"ping 127.0.0.1 -n 2 >nul & del /f /q \"" + self + L"\" & rd \"" + installDir +
                     L"\" 2>nul\"";
  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (CreateProcessW(nullptr, cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) {
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }

  CoUninitialize();
  return 0;
}
