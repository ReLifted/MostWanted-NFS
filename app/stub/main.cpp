// "Most Wanted ReLifted.exe": the top-level starter that launches data\nfsmw.exe (the game
// with its launcher), which keeps every other file, the settings and the saves inside data\. Arguments are
// passed through unchanged.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <tlhelp32.h>

#include <string>
#include "relifted.h"

// Legacy library entries can request the original launcher through this starter
// without arguments. In that case continue to the native host instead of looping.
static bool FromLibrary() {
  HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
  if (snapshot == INVALID_HANDLE_VALUE) return false;
  PROCESSENTRY32W entry{};
  entry.dwSize = sizeof(entry);
  DWORD parent = 0;
  for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry)) {
    if (entry.th32ProcessID == GetCurrentProcessId()) {
      parent = entry.th32ParentProcessID;
      break;
    }
  }
  bool fromLibrary = false;
  for (BOOL ok = Process32FirstW(snapshot, &entry); ok; ok = Process32NextW(snapshot, &entry)) {
    if (entry.th32ProcessID == parent) {
      fromLibrary = _wcsicmp(entry.szExeFile, L"ReLiftedLauncher.exe") == 0;
      break;
    }
  }
  CloseHandle(snapshot);
  return fromLibrary;
}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
  std::wstring self(MAX_PATH, L'\0');
  DWORD n = 0;
  while ((n = GetModuleFileNameW(nullptr, self.data(), DWORD(self.size()))) == self.size()) self.resize(self.size() * 2);
  self.resize(n);
  const std::wstring folder = self.substr(0, self.find_last_of(L"\\/"));
  const std::wstring data = folder + L"\\data";
  const std::wstring game = data + L"\\nfsmw.exe";

  // The command line minus our own program name.
  std::wstring args;
  if (const wchar_t* line = GetCommandLineW()) {
    const wchar_t* p = line;
    if (*p == L'"') {
      ++p;
      while (*p && *p != L'"') ++p;
      if (*p) ++p;
    } else {
      while (*p && *p != L' ' && *p != L'\t') ++p;
    }
    args = p;
  }
  if (args.find_first_not_of(L" \t") == std::wstring::npos && !FromLibrary() &&
      GetFileAttributesW((folder + L"\\relifted.game.json").c_str()) != INVALID_FILE_ATTRIBUTES) {
    if (relifted::Open(folder)) return 0;
    MessageBoxW(nullptr, L"Install or repair ReLifted Launcher and try again.",
                L"Most Wanted ReLifted", MB_OK | MB_ICONERROR);
    return 1;
  }
  std::wstring command = L"\"" + game + L"\"" + args;

  STARTUPINFOW si{};
  si.cb = sizeof(si);
  PROCESS_INFORMATION pi{};
  if (!CreateProcessW(game.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, data.c_str(), &si, &pi)) {
    MessageBoxW(nullptr, L"data\\nfsmw.exe was not found. Extract the whole release folder and try again.",
                L"Most Wanted ReLifted", MB_OK | MB_ICONERROR);
    return 1;
  }
  CloseHandle(pi.hThread);
  CloseHandle(pi.hProcess);
  return 0;
}
