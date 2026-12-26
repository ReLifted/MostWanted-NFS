// nfsmw - perfiles de calidad del lanzador (ver perfiles.h).
//
// Los valores salen de lo que se midio en el port de Switch para cada cvar
// (docs/performance-history.md y los comentarios de cada REXCVAR_DEFINE):
//   - nfsmw_sombras_corte: 100 = distancia del juego; 150 y 250 recortan.
//   - nfsmw_nativo_sombras_escala: 100 = 1600x1600 como la Xbox 360; 64 = como el PC original.
//   - nfsmw_sombras_sin_vegetacion: quita arboles y vallas del mapa de sombras (-1,2 ms GPU, -3,1 ms CPU).
//   - nfsmw_reflejo_refresco: cada cuantos fotogramas se renueva el reflejo de la carretera.
//   - nfsmw_cubemap_caras_max: caras del reflejo del coche por fotograma (-1 = las del juego).
//   - nfsmw_escena_detalle_minimo: tamano minimo en pixeles para dibujar un objeto (0 = el juego).

#include "perfiles.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

namespace nfsmw::perfiles {
namespace {

struct Valor {
  const char* cvar;
  const char* valor[kNumPerfiles];  // bajo, medio, alto, ultra
};

// clang-format off
constexpr Valor kValores[] = {
  {"nfsmw_resolucion_interna",     {"1280x720", "1920x1080", "1920x1080", "2560x1440"}},
  {"nfsmw_msaa",                   {"apagado",  "apagado",   "2x",        "4x"}},
  {"nfsmw_antialiasing",           {"apagado",  "fxaa",      "apagado",   "apagado"}},
  {"nfsmw_sombras_corte",          {"250",      "150",       "100",       "100"}},
  {"nfsmw_nativo_sombras_escala",  {"64",       "100",       "100",       "100"}},
  {"nfsmw_sombras_sin_vegetacion", {"true",     "true",      "false",     "false"}},
  {"nfsmw_reflejo_refresco",       {"8",        "4",         "1",         "1"}},
  {"nfsmw_cubemap_caras_max",      {"1",        "2",         "-1",        "-1"}},
  {"nfsmw_escena_detalle_minimo",  {"6",        "0",         "0",         "0"}},
};
// clang-format on

constexpr const char* kClaves[kNumPerfiles] = {"perfil.bajo", "perfil.medio", "perfil.alto", "perfil.ultra"};

}  // namespace

const char* Clave(int perfil) {
  return perfil >= 0 && perfil < kNumPerfiles ? kClaves[perfil] : "perfil.personalizado";
}

void Aplicar(int perfil) {
  if (perfil < 0 || perfil >= kNumPerfiles) return;
  rex::cvar::testing::ScopedLifecycleOverride permitir;
  for (const auto& v : kValores)
    if (rex::cvar::GetFlagInfo(v.cvar) != nullptr) rex::cvar::SetFlagByName(v.cvar, v.valor[perfil]);
}

void AplicarPredeterminadosPC() {
  static constexpr std::pair<const char*, const char*> kPcDefaults[] = {
      {"vulkan_device", "-1"},
      {"monitor", "0"},
      {"fullscreen", "true"},
      {"window_borderless", "false"},
      {"window_width", "0"},
      {"window_height", "0"},
      {"nfsmw_resolucion_interna", "automatico"},
      {"nfsmw_aspecto", "auto"},
      {"nfsmw_fov", "100"},
      {"nfsmw_limite_fps", "ilimitado"},
      {"nfsmw_sincronizacion", "automatico"},
      {"nfsmw_msaa", "2x"},
      {"nfsmw_antialiasing", "apagado"},
      {"nfsmw_rcas", "apagado"},
      {"nfsmw_resplandor_cielo", "natural"},
      {"nfsmw_tratamiento_visual", "original"},
      {"nfsmw_posproceso", "apagado"},
      {"nfsmw_sombras_corte", "100"},
      {"nfsmw_nativo_sombras_escala", "100"},
      {"nfsmw_sombras_sin_vegetacion", "false"},
      {"nfsmw_reflejo_refresco", "1"},
      {"nfsmw_cubemap_caras_max", "-1"},
      {"nfsmw_escena_detalle_minimo", "0"},
  };
  rex::cvar::testing::ScopedLifecycleOverride permitir;
  for (const auto& [cvar, valor] : kPcDefaults)
    if (rex::cvar::GetFlagInfo(cvar) != nullptr) rex::cvar::SetFlagByName(cvar, valor);
}

void AplicarXbox360() {
  // Cada valor es "como el juego" segun la descripcion de su cvar.
  static constexpr std::pair<const char*, const char*> kOriginal[] = {
      {"nfsmw_resolucion_interna", "1280x720"},  // la de la Xbox 360
      {"nfsmw_limite_fps", "30"},                // la consola va a 30
      {"nfsmw_aspecto", "16:9"},
      {"nfsmw_fov", "100"},
      {"nfsmw_msaa", "4x"},                      // la Xbox 360 usaba MSAA 4x
      {"nfsmw_antialiasing", "apagado"},
      {"nfsmw_rcas", "apagado"},
      {"nfsmw_guardia_30", "false"},
      {"nfsmw_resplandor_cielo", "original"},
      {"nfsmw_tratamiento_visual", "original"},
      {"nfsmw_posproceso", "apagado"},
      {"nfsmw_sombras_corte", "100"},
      {"nfsmw_nativo_sombras_escala", "100"},    // 1600x1600, como la Xbox 360
      {"nfsmw_sombras_sin_vegetacion", "false"},
      {"nfsmw_sombras_mapas", "1"},              // misma imagen: el juego pisa el primer mapa sin usarlo
      {"nfsmw_sombras_cada", "1"},
      {"nfsmw_reflejo_carretera", "true"},
      {"nfsmw_reflejo_refresco", "1"},
      {"nfsmw_cubemap_caras_max", "-1"},         // las que decide el juego
      {"nfsmw_cubemap_detalle_minimo", "0"},
      {"nfsmw_escena_detalle_minimo", "0"},
      {"nfsmw_escenario_detalle", "0"},
      {"nfsmw_retrovisor_recorte", "false"},
      {"nfsmw_streaming_anticipacion", "100"},   // el streamer original
  };
  rex::cvar::testing::ScopedLifecycleOverride permitir;
  for (const auto& [cvar, valor] : kOriginal)
    if (rex::cvar::GetFlagInfo(cvar) != nullptr) rex::cvar::SetFlagByName(cvar, valor);
}

int Detectar() {
  for (int p = 0; p < kNumPerfiles; ++p) {
    bool igual = true;
    for (const auto& v : kValores) {
      if (rex::cvar::GetFlagInfo(v.cvar) == nullptr) continue;
      if (rex::cvar::GetFlagByName(v.cvar) != v.valor[p]) {
        igual = false;
        break;
      }
    }
    if (igual) return p;
  }
  return kPersonalizado;
}

void AplicarModoSeguro() {
  static constexpr std::pair<const char*, const char*> kSeguro[] = {
      {"vulkan_device", "-1"},
      {"nfsmw_backend_grafico", "vulkan"},
      {"nfsmw_escalado", "bilinear"},
      {"nfsmw_hdr", "false"},
      {"nfsmw_plugins", "false"},
      {"nfsmw_lan", "false"},
      {"nfsmw_black_edition", "false"},
      {"nfsmw_policia_carrera_rapida", "false"},
      {"nfsmw_jugador2", "auto"},
      {"monitor", "0"}, {"window_width", "0"}, {"window_height", "0"}, {"window_borderless", "false"},
      {"nfsmw_aspecto", "16:9"}, {"nfsmw_fov", "100"}, {"nfsmw_mods", "false"},
      {"nfsmw_eu_assist", "off"}, {"audio_output", ""},
      {"nfsmw_resolucion_interna", "1280x720"},
      {"nfsmw_limite_fps", "30"},
      {"fullscreen", "false"},
      {"nfsmw_msaa", "apagado"},
      {"nfsmw_antialiasing", "apagado"},
      {"nfsmw_rcas", "apagado"},
      {"nfsmw_sincronizacion", "automatico"},
      {"nfsmw_sombras_corte", "150"},
      {"nfsmw_nativo_sombras_escala", "64"},
      {"nfsmw_sombras_sin_vegetacion", "true"},
      {"nfsmw_reflejo_refresco", "4"},
      {"nfsmw_cubemap_caras_max", "2"},
      {"nfsmw_escena_detalle_minimo", "0"},
  };
  rex::cvar::testing::ScopedLifecycleOverride permitir;
  for (const auto& [cvar, valor] : kSeguro)
    if (rex::cvar::GetFlagInfo(cvar) != nullptr) rex::cvar::SetFlagByName(cvar, valor);
  REXLOG_INFO("[modo_seguro] ajustes conservadores aplicados (GPU auto, 1280x720 ventana, 30 fps)");
}

namespace {
std::filesystem::path MarcaArranque() {
  const auto exe = rex::filesystem::GetExecutableFolder();
  return exe.empty() ? std::filesystem::path() : exe / "nfsmw_arranque_pendiente.flag";
}
}  // namespace

void MarcarArranquePendiente() {
  const auto ruta = MarcaArranque();
  if (ruta.empty()) return;
  std::ofstream out(ruta, std::ios::binary | std::ios::trunc);
  if (out) out << "pending\n";
}

void ConfirmarArranqueEstable() {
  const auto ruta = MarcaArranque();
  if (ruta.empty()) return;
  std::error_code ec;
  if (std::filesystem::remove(ruta, ec)) {
    REXLOG_INFO("[modo_seguro] arranque confirmado estable; marca retirada");
  }
}

bool RecuperarSiFalloArranquePrevio() {
  const auto ruta = MarcaArranque();
  if (ruta.empty()) return false;
  std::error_code ec;
  if (!std::filesystem::exists(ruta, ec)) return false;
  std::filesystem::remove(ruta, ec);
  AplicarModoSeguro();
  REXLOG_WARN("[modo_seguro] el arranque anterior no llego a presentar fotogramas estables; se activa modo seguro");
  return true;
}

}  // namespace nfsmw::perfiles
