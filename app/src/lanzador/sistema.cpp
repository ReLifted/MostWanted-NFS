// nfsmw - servicios del sistema operativo para el lanzador (ver sistema.h).

#include "sistema.h"

#include <rex/filesystem.h>
#include <rex/logging.h>

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <mutex>
#include <unordered_map>
#include <vector>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <shellapi.h>
#include <shobjidl.h>

namespace nfsmw::sistema {
namespace {

// Las rutas viajan en UTF-8 por los cvars; en Windows hacen falta en UTF-16.
std::filesystem::path DesdeUtf8(const std::string& s) { return std::u8string(s.begin(), s.end()); }

// IFileOpenDialog: el dialogo moderno de Windows, para ficheros y carpetas.
std::filesystem::path Dialogo(const std::filesystem::path& inicial, bool carpeta) {
  const HRESULT com = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
  std::filesystem::path elegido;
  IFileOpenDialog* dlg = nullptr;
  if (SUCCEEDED(CoCreateInstance(__uuidof(FileOpenDialog), nullptr, CLSCTX_INPROC_SERVER,
                                 IID_PPV_ARGS(&dlg)))) {
    DWORD opciones = 0;
    dlg->GetOptions(&opciones);
    dlg->SetOptions(opciones | FOS_FORCEFILESYSTEM | (carpeta ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
    if (!carpeta) {
      const COMDLG_FILTERSPEC filtros[] = {{L"Xbox 360 ISO (*.iso)", L"*.iso"}, {L"*.*", L"*.*"}};
      dlg->SetFileTypes(2, filtros);
    }
    std::error_code ec;
    if (!inicial.empty() && std::filesystem::is_directory(inicial, ec)) {
      IShellItem* carpeta_inicial = nullptr;
      if (SUCCEEDED(SHCreateItemFromParsingName(inicial.wstring().c_str(), nullptr,
                                                IID_PPV_ARGS(&carpeta_inicial)))) {
        dlg->SetFolder(carpeta_inicial);
        carpeta_inicial->Release();
      }
    }
    if (SUCCEEDED(dlg->Show(GetActiveWindow()))) {
      IShellItem* item = nullptr;
      if (SUCCEEDED(dlg->GetResult(&item))) {
        PWSTR ruta = nullptr;
        if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &ruta))) {
          elegido = ruta;
          CoTaskMemFree(ruta);
        }
        item->Release();
      }
    }
    dlg->Release();
  }
  if (SUCCEEDED(com)) CoUninitialize();
  return elegido;
}

}  // namespace

std::filesystem::path ElegirIso(const std::filesystem::path& inicial) { return Dialogo(inicial, false); }
std::filesystem::path ElegirCarpeta(const std::filesystem::path& inicial) { return Dialogo(inicial, true); }

void Abrir(const std::string& destino) {
  // ReLifted offline build: only open local filesystem paths, never URLs or network schemes.
  if (destino.empty()) return;
  auto es_esquema_remoto = [&]() {
    if (destino.find("://") != std::string::npos) return true;
    std::string prefijo;
    for (size_t i = 0; i < std::min<size_t>(destino.size(), 8); ++i)
      prefijo.push_back(char(std::tolower(static_cast<unsigned char>(destino[i]))));
    return prefijo.rfind("mailto:", 0) == 0 || prefijo.rfind("ms-", 0) == 0;
  };
  if (es_esquema_remoto()) {
    REXLOG_WARN("[sistema] apertura externa bloqueada (modo sin red): {}", destino);
    return;
  }
  std::error_code ec;
  const std::filesystem::path ruta = DesdeUtf8(destino);
  if (!std::filesystem::exists(ruta, ec)) {
    if (ruta.extension().empty()) {
      std::filesystem::create_directories(ruta, ec);
    }
    if (!std::filesystem::exists(ruta, ec)) return;
  }
  const std::wstring w = ruta.wstring();
  ShellExecuteW(nullptr, L"open", w.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

bool Lanzar(const std::filesystem::path& exe, const std::string& argumentos) {
  if (exe.empty()) return false;
  const std::wstring args = DesdeUtf8(argumentos).wstring();
  const auto r = reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr, L"open", exe.wstring().c_str(), args.c_str(),
                                                         exe.parent_path().wstring().c_str(), SW_SHOWNORMAL));
  if (r <= 32) REXLOG_ERROR("[lanzador] no se pudo abrir {} (ShellExecuteW = {})", rex::path_to_utf8(exe), int(r));
  return r > 32;
}


bool Relanzar(const std::string& argumentos) {
  return Lanzar(rex::filesystem::GetExecutablePath(), argumentos);
}
}  // namespace nfsmw::sistema
