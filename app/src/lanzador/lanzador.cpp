// nfsmw - lanzador dentro del juego (ver lanzador.h).

#include "lanzador.h"

#include "actualizacion.h"
#include "idioma.h"
#include "iso.h"
#include "logo_relifted.h"
#include "perfiles.h"
#include "shaders.h"
#include "sistema.h"
#include "trucos.h"

#include "../edicion.h"

#include "../nfsmw_ajustes_graficos.h"
#include "../renderer/display.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/input/mnk/mnk_input_driver.h>
#include <rex/logging.h>
#include <rex/platform.h>
#include <rex/ui/image_decode.h>

#include <imgui.h>
#include <rex/ui/vulkan/provider.h>

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

REXCVAR_DEFINE_BOOL(nfsmw_lanzador, true, "Interfaz",
                    "Mostrar el lanzador al abrir el juego (eleccion del juego y ajustes). false = arrancar directo");
REXCVAR_DEFINE_BOOL(nfsmw_lanzador_omitir, false, "Interfaz",
                    "Interno: el lanzador reinicia el juego con esto para no volver a mostrarse");
REXCVAR_DEFINE_STRING(nfsmw_juego, "", "Interfaz",
                      "Copia del juego elegida en el lanzador: una .iso o una carpeta con default.xex");
REXCVAR_DEFINE_BOOL(nfsmw_mostrar_fps, false, "Interfaz",
                    "Mostrar el contador de FPS y rendimiento al jugar (F3)");
REXCVAR_DEFINE_BOOL(nfsmw_mostrar_controles, true, "Interfaz",
                    "Mostrar el overlay con la traduccion de controles a PC al jugar (F2)");

namespace nfsmw::lanzador {

using idioma::T;

namespace {
// ReLifted • atardecer sobre el asfalto
constexpr ImU32 kFondo = IM_COL32(12, 17, 26, 255);
constexpr ImU32 kBarra = IM_COL32(19, 26, 38, 255);
constexpr ImU32 kTarjeta = IM_COL32(26, 35, 49, 255);
constexpr ImU32 kBorde = IM_COL32(45, 59, 78, 255);
constexpr ImU32 kCampo = IM_COL32(32, 43, 60, 255);
constexpr ImU32 kBordeCampo = IM_COL32(70, 87, 107, 255);
constexpr ImU32 kHover = IM_COL32(53, 70, 94, 255);
constexpr ImU32 kTexto = IM_COL32(244, 247, 251, 255);
constexpr ImU32 kSuave = IM_COL32(200, 214, 230, 255);
constexpr ImU32 kNota = IM_COL32(155, 175, 198, 255);
constexpr ImU32 kResalte = IM_COL32(255, 164, 83, 255);
constexpr ImU32 kResalteHover = IM_COL32(255, 199, 133, 255);
constexpr ImU32 kSobreResalte = kFondo;
constexpr ImU32 kAviso = IM_COL32(255, 142, 113, 255);
constexpr ImU32 kListo = IM_COL32(99, 229, 198, 255);
const char* g_tecla_esperada = nullptr;
int g_columna = 0;

ImFont* g_normal = nullptr;
ImFont* g_negrita = nullptr;
float g_escala = 1.0f;
float g_interior = 400.0f;  // ancho util dentro de la tarjeta actual

float S(float v) {
  return v * g_escala;
}
ImVec4 C(ImU32 c) {
  return ImGui::ColorConvertU32ToFloat4(c);
}

void Fuente(bool negrita, float px) {
  ImGui::PushFont(negrita && g_negrita ? g_negrita : g_normal, S(px));
}

// Etiqueta: "@clave" se traduce; cualquier otra cosa se muestra tal cual.
const char* Et(const char* s) {
  return s[0] == '@' ? T(s + 1) : s;
}

std::string Cv(const char* nombre) {
  return rex::cvar::GetFlagByName(nombre);
}
void PonerCv(const char* nombre, const std::string& valor) {
  if (rex::cvar::GetFlagInfo(nombre) == nullptr) return;
  // El lanzador corre antes de construir el runtime, pero despues de que el
  // SDK cierre la inicializacion: sin esto los cvars kInitOnly (el
  // renderizador) rechazarian el cambio en silencio. Se guardan en el toml y
  // valen al reiniciar, que es justo lo que hace el lanzador con ellos.
  rex::cvar::testing::ScopedLifecycleOverride permitir;
  rex::cvar::SetFlagByName(nombre, valor);
}

// Los ajustes del lanzador que solo valen al reiniciar el juego: el
// renderizador se crea antes del lanzador (kInitOnly), el limite de fps es
// kRequiresRestart y la resolucion interna va al modo de video del arranque.
// El modo de pantalla, tamano de ventana, monitor y relacion de aspecto se
// aplican en vivo sin reiniciar.
constexpr const char* kAjustesConReinicio[] = {
    "nfsmw_msaa", "nfsmw_limite_fps", "nfsmw_resolucion_interna", "nfsmw_sincronizacion", "vulkan_device"};

std::filesystem::path DesdeUtf8(const std::string& s) {
  return std::u8string(s.begin(), s.end());
}

bool EsIso(const std::filesystem::path& p) {
  auto ext = rex::path_to_utf8(p.extension());
  std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return char(std::tolower(c)); });
  return ext == ".iso";
}

// La biblioteca de shaders de una edicion; vacia = la de este ejecutable.
std::filesystem::path BibliotecaDe(const std::string& ed) {
  return edicion::Biblioteca(ed.empty() ? std::string(edicion::Propia()) : ed);
}

bool HayBiblioteca(const std::string& ed) {
  return shaders::BibliotecaActual(BibliotecaDe(ed));
}

void TextoColor(ImU32 color, const char* texto) {
  ImGui::PushStyleColor(ImGuiCol_Text, C(color));
  ImGui::TextUnformatted(texto);
  ImGui::PopStyleColor();
}

void Nota(const char* texto) {
  Fuente(false, 14.5f);
  ImGui::PushStyleColor(ImGuiCol_Text, C(kNota));
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + g_interior);
  ImGui::TextWrapped("%s", texto);
  ImGui::PopTextWrapPos();
  ImGui::PopStyleColor();
  ImGui::PopFont();
}

// Cada bloque agrupa controles nativos, con navegación de teclado y mando.
struct Seccion {
  explicit Seccion(const char* titulo) {
    ImGui::Spacing();
    g_interior = ImGui::GetContentRegionAvail().x;
    Fuente(true, 20);
    TextoColor(kResalte, titulo);
    ImGui::PopFont();
    ImGui::Separator();
    ImGui::PushID(titulo);
  }
  ~Seccion() {
    ImGui::PopID();
    ImGui::Dummy(ImVec2(0, S(10)));
  }
};

// Columna de la izquierda con la etiqueta; devuelve el ancho para el control.
float Fila(const char* etiqueta) {
  const float columna = std::min(S(240), g_interior * 0.42f);
  const float x0 = ImGui::GetCursorPosX();
  ImGui::AlignTextToFramePadding();
  TextoColor(kSuave, etiqueta);
  ImGui::SameLine(x0 + columna);
  return g_interior - columna;
}

bool Segmentado(const char* id, const std::vector<const char*>& opciones, int* sel, float ancho) {
  ImGui::PushID(id);
  const float w = (ancho - S(4) * (opciones.size() - 1)) / opciones.size();
  bool cambio = false;
  const bool compacto = std::any_of(opciones.begin(), opciones.end(),
                                    [&](const char* op) { return ImGui::CalcTextSize(op).x + S(16) > w; });
  if (compacto) {
    ImGui::SetNextItemWidth(ancho);
    cambio = ImGui::Combo("##opciones", sel, opciones.data(), int(opciones.size()));
  } else {
    for (int i = 0; i < int(opciones.size()); ++i) {
      if (i) ImGui::SameLine(0, S(4));
      ImGui::PushID(i);
      if (i == *sel) ImGui::PushStyleColor(ImGuiCol_Button, kHover);
      bool pulsado = ImGui::Button(opciones[i], ImVec2(w, S(36)));
      if (i == *sel) {
        ImGui::PopStyleColor();
        auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        ImGui::GetWindowDrawList()->AddLine({a.x, b.y}, b, kResalte, S(2));
      }
      if (pulsado) {
        *sel = i;
        cambio = true;
      }
      ImGui::PopID();
    }
  }
  ImGui::PopID();
  return cambio;
}

bool Interruptor(const char* id, const char* etiqueta, bool* valor) {
  ImGui::PushID(id);
  const bool cambio = ImGui::Checkbox(etiqueta, valor);
  ImGui::PopID();
  return cambio;
}

bool Boton(const char* etiqueta, bool primario, ImVec2 tam, bool activo = true) {
  ImGui::BeginDisabled(!activo);
  if (primario) {
    ImGui::PushStyleColor(ImGuiCol_Button, kResalte);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kResalteHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, kResalteHover);
    ImGui::PushStyleColor(ImGuiCol_Text, kSobreResalte);
  }
  const bool pulsado = ImGui::Button(etiqueta, tam);
  if (primario) ImGui::PopStyleColor(4);
  ImGui::EndDisabled();
  return pulsado;
}

std::string ConId(const char* texto, const char* id) {
  return std::string(texto) + "##" + id;
}

// ---- Controles atados a un cvar ------------------------------------------------

struct Opcion {
  const char* etiqueta;  // "@clave" para traducir
  const char* valor;
};

int IndiceDe(const char* cvar, const std::vector<Opcion>& ops) {
  const std::string v = Cv(cvar);
  for (size_t i = 0; i < ops.size(); ++i)
    if (v == ops[i].valor) return int(i);
  return -1;
}

void SegCvar(const char* etiqueta, const char* cvar, const std::vector<Opcion>& ops) {
  const float ancho = Fila(etiqueta);
  std::vector<const char*> et;
  for (const auto& o : ops) et.push_back(Et(o.etiqueta));
  int sel = IndiceDe(cvar, ops);
  if (Segmentado(cvar, et, &sel, ancho)) PonerCv(cvar, ops[size_t(sel)].valor);
}

void ComboCvar(const char* etiqueta, const char* cvar, const std::vector<Opcion>& ops) {
  const float ancho = Fila(etiqueta);
  const int sel = IndiceDe(cvar, ops);
  const std::string actual = sel >= 0 ? Et(ops[size_t(sel)].etiqueta) : Cv(cvar);
  ImGui::SetNextItemWidth(ancho);
  ImGui::PushID(cvar);
  if (ImGui::BeginCombo("##combo", actual.c_str(), ImGuiComboFlags_HeightLarge)) {
    for (size_t i = 0; i < ops.size(); ++i) {
      if (ImGui::Selectable(Et(ops[i].etiqueta), int(i) == sel)) PonerCv(cvar, ops[i].valor);
      if (int(i) == sel) ImGui::SetItemDefaultFocus();
    }
    ImGui::EndCombo();
  }
  ImGui::PopID();
  ImGui::Dummy(ImVec2(0, S(2)));
}

void BoolCvar(const char* etiqueta, const char* cvar, bool invertir = false) {
  bool v = (Cv(cvar) == "true") != invertir;
  if (Interruptor(cvar, etiqueta, &v)) PonerCv(cvar, (v != invertir) ? "true" : "false");
}

void Separador() {
  ImGui::Dummy(ImVec2(0, S(6)));
}

constexpr const char* kTitulos[] = {"nav.inicio", "nav.graficos", "nav.controles", "nav.audio", "nav.partidas",
                                    "nav.logros", "nav.trucos",   "nav.config",    "diag",      "nav.acerca"};

std::string Tamano(uint64_t bytes) {
  char buf[32];
  if (bytes >= 1024 * 1024)
    std::snprintf(buf, sizeof(buf), "%.1f MB", bytes / 1048576.0);
  else
    std::snprintf(buf, sizeof(buf), "%.0f KB", bytes / 1024.0);
  return buf;
}

}  // namespace

// ============================================================================
//  Funciones publicas
// ============================================================================

void CargarFuentes(ImFontAtlas* atlas) {
  std::vector<std::pair<std::filesystem::path, std::filesystem::path>> candidatas;
  const char* windir = std::getenv("WINDIR");
  const std::filesystem::path fuentes = std::filesystem::path(windir ? windir : "C:\\Windows") / "Fonts";
  candidatas.push_back({fuentes / "segoeui.ttf", fuentes / "segoeuib.ttf"});
  std::error_code ec;
  for (const auto& [normal, negrita] : candidatas) {
    if (!std::filesystem::is_regular_file(normal, ec)) continue;
    g_normal = atlas->AddFontFromFileTTF(rex::path_to_utf8(normal).c_str(), 18.0f);
    if (std::filesystem::is_regular_file(negrita, ec))
      g_negrita = atlas->AddFontFromFileTTF(rex::path_to_utf8(negrita).c_str(), 18.0f);
    break;
  }
}

namespace {
struct PantallaGuardada {
  bool activa = false;
  std::string fullscreen;
  std::string borderless;
  std::string width;
  std::string height;
};
PantallaGuardada g_pantalla_guardada;

struct InfoMonitor {
  uint32_t ancho = 1920;
  uint32_t alto = 1080;
  float hz = 60.0f;
};

InfoMonitor ConsultarMonitor(int monitor_index) {
  InfoMonitor info;
  SDL_DisplayID elegido = 0;
  if (monitor_index > 0) {
    int cantidad = 0;
    if (auto* pantallas = SDL_GetDisplays(&cantidad)) {
      if (monitor_index <= cantidad) elegido = pantallas[monitor_index - 1];
      SDL_free(pantallas);
    }
  }
  if (elegido == 0) elegido = SDL_GetPrimaryDisplay();
  if (elegido != 0) {
    if (const SDL_DisplayMode* modo = SDL_GetDesktopDisplayMode(elegido)) {
      if (modo->w > 0 && modo->h > 0) {
        info.ancho = uint32_t(modo->w);
        info.alto = uint32_t(modo->h);
        info.hz = modo->refresh_rate > 0.0f ? modo->refresh_rate : 60.0f;
      }
    }
  }
  return info;
}

std::string EtiquetaResolucionAuto() {
  static std::string cache_mon;
  static uint32_t cache_w = 0, cache_h = 0;
  static double proxima = -1.0;
  const std::string mon_actual = Cv("monitor");
  const double ahora = ImGui::GetCurrentContext() ? ImGui::GetTime() : 0.0;
  if (mon_actual != cache_mon || cache_h == 0 || ahora >= proxima) {
    cache_mon = mon_actual;
    proxima = ahora + 2.0;
    const auto mon = ConsultarMonitor(std::atoi(mon_actual.c_str()));
    const auto res = nfsmw::renderer::display::ResolveAutoInternalResolution(mon.ancho, mon.alto);
    cache_w = res.width;
    cache_h = res.height;
  }
  return std::string(T("auto_corto")) + " (" + std::to_string(cache_w) + " × " + std::to_string(cache_h) + ")";
}
}  // namespace

void ActualizarMonitorDetectado() {
  const auto mon = ConsultarMonitor(std::atoi(Cv("monitor").c_str()));
  nfsmw::renderer::display::SetMonitorSize(mon.ancho, mon.alto);
}

void PrepararVentana() {
  if (REXCVAR_GET(nfsmw_lanzador_omitir) || !REXCVAR_GET(nfsmw_lanzador)) return;  // arranca directo al juego
  // El lanzador abre siempre en una ventana comoda y con bordes (1280x760), sin heredar
  // pantalla completa, modo sin bordes ni tamanos de juego como 1920x1080 o 4K.
  g_pantalla_guardada.activa = true;
  g_pantalla_guardada.fullscreen = Cv("fullscreen");
  g_pantalla_guardada.borderless = Cv("window_borderless");
  g_pantalla_guardada.width = Cv("window_width");
  g_pantalla_guardada.height = Cv("window_height");
  PonerCv("fullscreen", "false");
  PonerCv("window_borderless", "false");
  PonerCv("window_width", "1280");
  PonerCv("window_height", "760");
}

bool DebeMostrarse() {
  if (REXCVAR_GET(nfsmw_lanzador_omitir)) {
    // Se vuelve a su valor por defecto para que ningun guardado posterior lo
    // deje escrito en nfsmw.toml y el lanzador desaparezca para siempre.
    rex::cvar::SetFlagByName("nfsmw_lanzador_omitir", "false");
    return false;
  }
  return REXCVAR_GET(nfsmw_lanzador);
}

// La imagen tiene el juego. Se mira una vez por ruta y tamano: EstadoJuego se llama en cada fotograma.
bool ImagenValida(const std::filesystem::path& imagen) {
  static std::string clave;
  static bool valida = false;
  std::error_code ec;
  const auto fecha = std::filesystem::last_write_time(imagen, ec).time_since_epoch().count();
  const std::string actual =
      rex::path_to_utf8(imagen) + "|" + std::to_string(iso::TamanoImagen(imagen)) + "|" + std::to_string(fecha);
  if (actual != clave) {
    clave = actual;
    valida = iso::EsImagenDelJuego(imagen);
  }
  return valida;
}

std::filesystem::path JuegoGuardado(const std::filesystem::path& por_defecto) {
  const std::string guardado = REXCVAR_GET(nfsmw_juego);
  if (guardado.empty()) return por_defecto;
  return DesdeUtf8(guardado);
}

std::filesystem::path CarpetaGuardada(const std::filesystem::path& por_defecto) {
  return JuegoGuardado(por_defecto);
}

// ============================================================================
//  Lanzador
// ============================================================================

Lanzador::Lanzador(rex::ui::ImGuiDrawer* drawer, std::filesystem::path juego_por_defecto, Callbacks callbacks)
    : rex::ui::ImGuiDialog(drawer),
      callbacks_(std::move(callbacks)),
      juego_por_defecto_(std::move(juego_por_defecto)) {
  if (g_pantalla_guardada.activa) {
    g_pantalla_guardada.activa = false;
    PonerCv("fullscreen", g_pantalla_guardada.fullscreen);
    PonerCv("window_borderless", g_pantalla_guardada.borderless);
    PonerCv("window_width", g_pantalla_guardada.width);
    PonerCv("window_height", g_pantalla_guardada.height);
  }
  for (const char* nombre : kAjustesConReinicio) valores_iniciales_.push_back(Cv(nombre));
  // Comprueba si el arranque anterior fallo antes de presentar fotogramas estables.
  recuperacion_modo_seguro_ = perfiles::RecuperarSiFalloArranquePrevio();
  if (recuperacion_modo_seguro_) {
    if (callbacks_.guardar) callbacks_.guardar();
  }
}

Lanzador::~Lanzador() {
  cancelar_ = true;
  if (hilo_.joinable()) hilo_.join();
}

Lanzador::Estado Lanzador::EstadoJuego() const {
  const auto juego = JuegoGuardado(juego_por_defecto_);
  if (juego.empty()) return Estado::kNinguno;
  std::error_code ec;
  if (!std::filesystem::exists(juego, ec) && !iso::EsImagen(juego)) return Estado::kFalta;
  if (EsIso(juego)) return ImagenValida(juego) ? Estado::kIsoLista : Estado::kInvalida;
  return iso::EsCarpetaDelJuego(juego) ? Estado::kCarpeta : Estado::kInvalida;
}

std::filesystem::path Lanzador::CarpetaJuego() const {
  switch (EstadoJuego()) {
    case Estado::kIsoLista:
    case Estado::kCarpeta:
      return JuegoGuardado(juego_por_defecto_);
    default:
      return {};
  }
}

// No se mira la lista de reinicios pendientes del SDK: al cargar nfsmw.toml
// cada cvar kRequiresRestart que viene del fichero se apunta como pendiente, y
// el lanzador pediria reiniciar sin que se haya tocado nada.
bool Lanzador::NecesitaReinicio() const {
  for (size_t i = 0; i < std::size(kAjustesConReinicio); ++i)
    if (Cv(kAjustesConReinicio[i]) != valores_iniciales_[i]) return true;
  return false;
}

void Lanzador::ArrancarTarea(Tarea tarea) {
  if (hilo_.joinable()) hilo_.join();
  {
    std::lock_guard<std::mutex> l(mutex_);
    error_.clear();
  }
  fase_ = 0;
  hechos_ = 0;
  total_ = 0;
  cancelar_ = false;
  tarea_terminada_ = false;
  tarea_ = tarea;

  {
    const auto carpeta = CarpetaJuego();
    const auto salida = BibliotecaDe(EdicionJuego());
    hilo_ = std::thread([this, carpeta, salida] {
      const std::string error = shaders::Generar(
          carpeta, salida,
          [this](shaders::Fase fase, int hechos, int total) {
            fase_ = int(fase);
            hechos_ = hechos;
            total_ = total;
          },
          cancelar_);
      std::lock_guard<std::mutex> l(mutex_);
      error_ = cancelar_ ? std::string() : error;
      tarea_terminada_ = true;
    });
  }
}

std::string Lanzador::EdicionJuego() const {
  const auto carpeta = CarpetaJuego();
  if (carpeta.empty()) return {};
  // La clave incluye la fecha del default.xex: una ISO nueva extraida en la misma carpeta se vuelve a mirar.
  std::error_code ec;
  const auto xex = iso::EsImagen(carpeta) ? carpeta : carpeta / "default.xex";
  const std::string clave =
      rex::path_to_utf8(carpeta) + "|" +
      // long long: libc++ counts file time in __int128, which to_string does not take.
      std::to_string(static_cast<long long>(std::filesystem::last_write_time(xex, ec).time_since_epoch().count()));
  if (clave != edicion_clave_) {
    edicion_clave_ = clave;
    edicion_juego_ = edicion::Detectar(carpeta);
  }
  return edicion_juego_;
}

void Lanzador::Jugar() {
  const Estado estado = EstadoJuego();
  if (estado != Estado::kIsoLista && estado != Estado::kCarpeta) return;
  const std::string ed = EdicionJuego();
  if (ed.empty()) return;
  if (!HayBiblioteca(ed) && shaders::PuedeGenerar()) {
    jugar_al_terminar_ = true;
    ArrancarTarea(Tarea::kShaders);
    return;
  }

  // La biblioteca de shaders es la de la edicion de la copia, aunque la juegue el ejecutable de otra.
  PonerCv("nfsmw_edicion_copia", ed);
  ActualizarMonitorDetectado();
  callbacks_.guardar();
  // The host chooses the game DLL before displaying the launcher.
  if (!ed.empty() && edicion::Familia(ed) != edicion::Propia()) {
    const auto modulo = edicion::Modulo(edicion::Familia(ed));
    std::error_code ec;
    if (!std::filesystem::is_regular_file(modulo, ec)) {
      std::lock_guard<std::mutex> l(mutex_);
      error_ = std::string(T("ed.falta_exe")) + " " + rex::path_to_utf8(modulo.filename());
      return;
    }
    if (sistema::Relanzar("--nfsmw_lanzador_omitir=true --nfsmw_modulo=" + edicion::Familia(ed))) callbacks_.salir();
    return;
  }
  if (NecesitaReinicio()) {
    if (sistema::Relanzar("--nfsmw_lanzador_omitir=true")) {
      callbacks_.salir();
      return;
    }
    error_ = "Could not restart. Close ReLifted and try again.";
    pagina_ = kInicio;
    return;
  }

  const auto carpeta = CarpetaJuego();
  // Resolucion interna y limite de fps al modo de video, ahora que estan decididos.
  nfsmw::ajustes::AplicarAjustesGraficos();
  auto jugar = callbacks_.jugar;
  auto aplicar_pantalla = callbacks_.aplicar_pantalla;
  const bool ir_completa = Cv("fullscreen") == "true";
  const bool ir_sin_bordes = !ir_completa && Cv("window_borderless") == "true";
  const uint32_t ancho_v = uint32_t(std::max(0, std::atoi(Cv("window_width").c_str())));
  const uint32_t alto_v = uint32_t(std::max(0, std::atoi(Cv("window_height").c_str())));
  const int32_t mon = std::atoi(Cv("monitor").c_str());
  Close();
  // Arrancar el juego y cambiar de modo de ventana en mitad del fotograma de ImGui no es seguro: despues.
  callbacks_.diferir([jugar, aplicar_pantalla, ir_completa, ir_sin_bordes, ancho_v, alto_v, mon, carpeta] {
    if (aplicar_pantalla) aplicar_pantalla(ir_completa, ir_sin_bordes, ancho_v, alto_v, mon);
    jugar(carpeta);
  });
}

// ---- Dibujo -----------------------------------------------------------------

// Mandos en el lanzador: ImGui no los lee por si solo, asi que cada fotograma se le pasan los botones y sticks de
// todos los mandos que SDL reconoce (navegar con la cruceta o el stick, A acepta, B vuelve, LB/RB cambian de pestana).
// Cada mando nuevo se apunta en el log, para saber que detecta SDL en cada dispositivo.
static void PasarMandosAImGui(ImGuiIO& io) {
  static bool iniciado = SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD);
  static std::vector<SDL_JoystickID> vistos;
  static std::vector<SDL_Gamepad*> abiertos;
  if (!iniciado) return;
  SDL_UpdateGamepads();
  int n = 0;
  SDL_JoystickID* ids = SDL_GetJoysticks(&n);
  for (int i = 0; ids && i < n; ++i) {
    if (std::find(vistos.begin(), vistos.end(), ids[i]) != vistos.end()) continue;
    vistos.push_back(ids[i]);
    const char* nombre = SDL_GetJoystickNameForID(ids[i]);
    const bool es_mando = SDL_IsGamepad(ids[i]);
    REXLOG_INFO("[lanzador] dispositivo de juego: \"{}\" VID 0x{:04X} PID 0x{:04X} tipo {} -> {}", nombre ? nombre : "",
                SDL_GetJoystickVendorForID(ids[i]), SDL_GetJoystickProductForID(ids[i]),
                int(SDL_GetJoystickTypeForID(ids[i])), es_mando ? "mando" : "no reconocido como mando");
    if (es_mando) {
      if (SDL_Gamepad* g = SDL_OpenGamepad(ids[i])) abiertos.push_back(g);
    }
  }
  SDL_free(ids);
  abiertos.erase(std::remove_if(abiertos.begin(), abiertos.end(),
                                [](SDL_Gamepad* g) {
                                  if (SDL_GamepadConnected(g)) return false;
                                  SDL_CloseGamepad(g);
                                  return true;
                                }),
                 abiertos.end());
  io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;
  if (abiertos.empty()) {
    io.BackendFlags &= ~ImGuiBackendFlags_HasGamepad;
    return;
  }
  io.BackendFlags |= ImGuiBackendFlags_HasGamepad;
  struct Boton {
    ImGuiKey tecla;
    SDL_GamepadButton boton;
  };
  static constexpr Boton kBotones[] = {
      {ImGuiKey_GamepadFaceDown, SDL_GAMEPAD_BUTTON_SOUTH},
      {ImGuiKey_GamepadFaceRight, SDL_GAMEPAD_BUTTON_EAST},
      {ImGuiKey_GamepadFaceLeft, SDL_GAMEPAD_BUTTON_WEST},
      {ImGuiKey_GamepadFaceUp, SDL_GAMEPAD_BUTTON_NORTH},
      {ImGuiKey_GamepadDpadUp, SDL_GAMEPAD_BUTTON_DPAD_UP},
      {ImGuiKey_GamepadDpadDown, SDL_GAMEPAD_BUTTON_DPAD_DOWN},
      {ImGuiKey_GamepadDpadLeft, SDL_GAMEPAD_BUTTON_DPAD_LEFT},
      {ImGuiKey_GamepadDpadRight, SDL_GAMEPAD_BUTTON_DPAD_RIGHT},
      {ImGuiKey_GamepadL1, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER},
      {ImGuiKey_GamepadR1, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER},
      {ImGuiKey_GamepadStart, SDL_GAMEPAD_BUTTON_START},
      {ImGuiKey_GamepadBack, SDL_GAMEPAD_BUTTON_BACK},
  };
  for (const Boton& b : kBotones) {
    bool pulsado = false;
    for (SDL_Gamepad* g : abiertos) pulsado |= SDL_GetGamepadButton(g, b.boton);
    io.AddKeyEvent(b.tecla, pulsado);
  }
  // Stick izquierdo como cruceta analogica, con zona muerta.
  auto eje = [&](SDL_GamepadAxis a, ImGuiKey menos, ImGuiKey mas) {
    float v = 0.0f;
    for (SDL_Gamepad* g : abiertos) {
      const float x = SDL_GetGamepadAxis(g, a) / 32767.0f;
      if (std::fabs(x) > std::fabs(v)) v = x;
    }
    const float muerta = 0.3f;
    const float f = std::clamp((std::fabs(v) - muerta) / (1.0f - muerta), 0.0f, 1.0f);
    io.AddKeyAnalogEvent(menos, v < 0 && f > 0, v < 0 ? f : 0.0f);
    io.AddKeyAnalogEvent(mas, v > 0 && f > 0, v > 0 ? f : 0.0f);
  };
  eje(SDL_GAMEPAD_AXIS_LEFTX, ImGuiKey_GamepadLStickLeft, ImGuiKey_GamepadLStickRight);
  eje(SDL_GAMEPAD_AXIS_LEFTY, ImGuiKey_GamepadLStickUp, ImGuiKey_GamepadLStickDown);
  eje(SDL_GAMEPAD_AXIS_RIGHTX, ImGuiKey_GamepadRStickLeft, ImGuiKey_GamepadRStickRight);
  eje(SDL_GAMEPAD_AXIS_RIGHTY, ImGuiKey_GamepadRStickUp, ImGuiKey_GamepadRStickDown);
}

void Lanzador::OnDraw(ImGuiIO& io) {
  PasarMandosAImGui(io);
  if (tarea_ == Tarea::kNinguna) {
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadL1, false) || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_PageUp)))
      pagina_ = Pagina((pagina_ + kNumPaginas - 1) % kNumPaginas);
    if (ImGui::IsKeyPressed(ImGuiKey_GamepadR1, false) || (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_PageDown)))
      pagina_ = Pagina((pagina_ + 1) % kNumPaginas);
  }
  if (tarea_terminada_.exchange(false)) {
    if (hilo_.joinable()) hilo_.join();
    tarea_ = Tarea::kNinguna;
    bool ok;
    {
      std::lock_guard<std::mutex> l(mutex_);
      ok = error_.empty() && !cancelar_;
    }
    const bool seguir = jugar_al_terminar_ && ok;
    jugar_al_terminar_ = false;
    if (!ok) pagina_ = kInicio;
    if (seguir) {
      Jugar();
      if (tarea_ == Tarea::kNinguna) return;  // el lanzador ya se cerro
    }
  }

  escala_ = std::clamp(std::min(io.DisplaySize.y / 750.f, io.DisplaySize.x / 1100.f), .58f, 3.f);
  g_escala = escala_;

  ImGui::SetNextWindowPos(ImVec2(0, 0));
  ImGui::SetNextWindowSize(io.DisplaySize);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, S(4));
  ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(S(10), S(7)));
  ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(S(10), S(10)));
  ImGui::PushStyleVar(ImGuiStyleVar_PopupRounding, S(4));
  ImGui::PushStyleVar(ImGuiStyleVar_ScrollbarSize, S(10));
  ImGui::PushStyleColor(ImGuiCol_WindowBg, C(kFondo));
  ImGui::PushStyleColor(ImGuiCol_ChildBg, C(IM_COL32(0, 0, 0, 0)));
  ImGui::PushStyleColor(ImGuiCol_Text, C(kTexto));
  ImGui::PushStyleColor(ImGuiCol_FrameBg, C(kCampo));
  ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, C(kHover));
  ImGui::PushStyleColor(ImGuiCol_FrameBgActive, C(kHover));
  ImGui::PushStyleColor(ImGuiCol_PopupBg, C(kTarjeta));
  ImGui::PushStyleColor(ImGuiCol_Border, C(kBordeCampo));
  ImGui::PushStyleColor(ImGuiCol_Header, C(kHover));
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered, C(kBorde));
  ImGui::PushStyleColor(ImGuiCol_HeaderActive, C(kBorde));
  ImGui::PushStyleColor(ImGuiCol_Button, C(kCampo));
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, C(kBorde));
  ImGui::PushStyleColor(ImGuiCol_SliderGrab, C(kResalte));
  ImGui::PushStyleColor(ImGuiCol_SliderGrabActive, C(kResalteHover));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarBg, C(IM_COL32(0, 0, 0, 0)));
  ImGui::PushStyleColor(ImGuiCol_ScrollbarGrab, C(kBordeCampo));
  ImGui::PushStyleColor(ImGuiCol_CheckMark, kResalte);
  ImGui::PushStyleColor(ImGuiCol_Separator, kBorde);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, kHover);
  constexpr int kColores = 20;

  const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                 ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus;
  if (ImGui::Begin("##nfsmw_lanzador", nullptr, flags)) {
    Fuente(false, 16.5f);
    const float ancho = io.DisplaySize.x, alto = io.DisplaySize.y;
    if (tarea_ != Tarea::kNinguna) {
      DibujarTarea();
    } else {
      const float margen = std::max(S(34), (ancho - S(1330)) / 2);
      DibujarCabecera(ancho, margen);
      ImGui::SetCursorScreenPos({margen, S(100)});
      ImGui::PushID(int(pagina_));
      ImGui::BeginChild("contenido", {ancho - 2 * margen, std::max(S(40), alto - S(193))});
      g_interior = ImGui::GetContentRegionAvail().x;
      DibujarAviso(g_interior);
      switch (pagina_) {
        case kInicio:
          DibujarInicio();
          break;
        case kGraficos:
          DibujarGraficos();
          break;
        case kControles:
          DibujarControles();
          break;
        case kAudio:
          DibujarAudio();
          break;
        case kPartidas:
          DibujarPartidas();
          break;
        case kLogros:
          DibujarLogros();
          break;
        case kTrucos:
          DibujarTrucos();
          break;
        case kConfig:
          DibujarConfig();
          break;
        case kDiagnostico:
          DibujarDiagnostico();
          break;
        default:
          DibujarAcerca();
          break;
      }
      ImGui::EndChild();
      ImGui::PopID();
      DibujarPie(ancho, alto);
    }
    ImGui::PopFont();
  }
  ImGui::End();
  ImGui::PopStyleColor(kColores);
  ImGui::PopStyleVar(7);
}

// Aviso de recuperacion automatica en modo seguro tras un fallo de arranque previo.
void Lanzador::DibujarAviso(float ancho) {
  if (!recuperacion_modo_seguro_ || aviso_descartado_) return;
  ImDrawList* dl = ImGui::GetWindowDrawList();
  const ImVec2 p = ImGui::GetCursorScreenPos();
  const float alto = S(58);
  dl->AddRectFilled(p, ImVec2(p.x + ancho, p.y + alto), kTarjeta, S(6));
  dl->AddRect(p, ImVec2(p.x + ancho, p.y + alto), kResalte, S(6));
  Fuente(true, 16);
  dl->AddText(ImVec2(p.x + S(18), p.y + (alto - ImGui::GetFontSize()) * 0.5f), kTexto, T("aviso.modo_seguro"));
  ImGui::PopFont();
  const ImVec2 tam(S(150), S(38));
  ImGui::SetCursorScreenPos(ImVec2(p.x + ancho - S(10) - tam.x, p.y + (alto - tam.y) * 0.5f));
  if (Boton(ConId(T("btn.seguir"), "seguir").c_str(), false, tam)) aviso_descartado_ = true;
  ImGui::SetCursorScreenPos(ImVec2(p.x, p.y + alto + S(16)));
  ImGui::Dummy(ImVec2(0, 0));
}

void Lanzador::DibujarCabecera(float ancho, float margen) {
  auto* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled({0, 0}, {ancho, S(78)}, kBarra);
  dl->AddLine({0, S(78)}, {ancho, S(78)}, kBorde);
  if (!logo_leido_) {
    logo_leido_ = true;
    auto* inmediato = imgui_drawer() ? imgui_drawer()->immediate_drawer() : nullptr;
    if (inmediato) {
      int w = 0, h = 0;
      const auto rgba = rex::ui::DecodeImageRGBA(kLogoReliftedPng, sizeof(kLogoReliftedPng), w, h);
      if (!rgba.empty() && w > 0 && h > 0) {
        logo_ = inmediato->CreateTexture(uint32_t(w), uint32_t(h), rex::ui::ImmediateTextureFilter::kLinear, false,
                                         rgba.data());
      }
    }
  }
  if (logo_) {
    dl->AddImage(reinterpret_cast<ImTextureID>(logo_.get()), {margen, S(18)}, {margen + S(42), S(60)}, {0, 0}, {1, 1},
                 IM_COL32_WHITE);
  } else {
    for (int i = 0; i < 3; ++i) {
      float x = margen + S(10 * i);
      dl->AddQuadFilled({x, S(49)}, {x + S(9), S(28)}, {x + S(16), S(28)}, {x + S(7), S(49)}, i == 2 ? kResalte : kTexto);
    }
  }
  Fuente(true, 21);
  dl->AddText({margen + S(50), S(27)}, kTexto, "ReLifted");
  ImGui::PopFont();
  Fuente(true, 16);
  const float inicio = margen + S(165);
  float texto = 0;
  for (auto clave : kTitulos) texto += ImGui::CalcTextSize(T(clave)).x;
  const float extra = (ancho - margen - inicio - texto) / float(kNumPaginas);
  ImGui::SetCursorScreenPos({inicio, S(15)});
  if (extra < S(8)) {
    ImGui::SetNextItemWidth(std::max(S(100), ancho - inicio - margen));
    if (ImGui::BeginCombo("##nav", T(kTitulos[pagina_]))) {
      for (int i = 0; i < kNumPaginas; ++i)
        if (ImGui::Selectable(T(kTitulos[i]), i == pagina_)) pagina_ = Pagina(i);
      ImGui::EndCombo();
    }
  } else {
    for (int i = 0; i < kNumPaginas; ++i) {
      if (i) ImGui::SameLine(0, 0);
      const char* titulo = T(kTitulos[i]);
      ImGui::PushStyleColor(ImGuiCol_Text, i == pagina_ ? kResalte : kSuave);
      ImGui::PushStyleColor(ImGuiCol_Button, kBarra);
      if (ImGui::Button(titulo, {ImGui::CalcTextSize(titulo).x + extra, S(48)})) pagina_ = Pagina(i);
      ImGui::PopStyleColor(2);
      if (i == pagina_) {
        auto a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        dl->AddLine({a.x + S(8), S(76)}, {b.x - S(8), S(76)}, kResalte, S(3));
      }
    }
  }
  if (pagina_ != kControles) g_tecla_esperada = nullptr;
  ImGui::PopFont();
}

void Lanzador::DibujarPie(float ancho, float alto) {
  auto* dl = ImGui::GetWindowDrawList();
  const float m = std::max(S(34), (ancho - S(1330)) / 2);
  const float y = alto - S(78);
  dl->AddRectFilled({0, y}, {ancho, alto}, kBarra);
  dl->AddLine({0, y}, {ancho, y}, kBorde);
  const auto ed = EdicionJuego();
  std::error_code ec;
  const bool puede = !ed.empty() && std::filesystem::is_regular_file(edicion::Modulo(edicion::Familia(ed)), ec);
  const bool reinicio = NecesitaReinicio();
  const float x = ancho - m - S(262);
  ImGui::SetCursorScreenPos({m, y + S(15)});
  if (Boton(T("btn.salir"), false, {S(106), S(48)})) callbacks_.salir();
  Fuente(false, 15);
  const char* aviso = !puede ? T("aviso.sin_juego") : reinicio ? T("aviso.reinicio") : T("inicio.atajos");
  dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), {m + S(130), y + S(27)}, puede ? kSuave : kAviso, aviso, nullptr,
              x - m - S(145));
  ImGui::PopFont();
  ImGui::SetCursorScreenPos({x, y + S(15)});
  Fuente(true, reinicio ? 15 : 20);
  if (Boton(T(reinicio ? "btn.reiniciar" : "btn.jugar"), true, {S(262), S(48)}, puede) ||
      (puede && pagina_ == kInicio && !ImGui::IsAnyItemActive() &&
       !ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup) && ImGui::IsKeyPressed(ImGuiKey_Enter, false)))
    Jugar();
  ImGui::PopFont();
}

namespace {

// La imagen cubre el rectangulo sin deformarse: se recorta por los lados o por arriba y abajo.
void ImagenCubriendo(ImDrawList* dl, ImTextureID textura, int ancho_img, int alto_img, ImVec2 a, ImVec2 b,
                     float redondeo) {
  const float aspecto_img = float(ancho_img) / float(alto_img), aspecto = (b.x - a.x) / (b.y - a.y);
  ImVec2 uv0(0, 0), uv1(1, 1);
  if (aspecto_img > aspecto) {
    const float sobra = (1.0f - aspecto / aspecto_img) * 0.5f;
    uv0.x = sobra, uv1.x = 1.0f - sobra;
  } else {
    const float sobra = (1.0f - aspecto_img / aspecto) * 0.5f;
    uv0.y = sobra, uv1.y = 1.0f - sobra;
  }
  dl->AddImageRounded(textura, a, b, uv0, uv1, IM_COL32_WHITE, redondeo);
}

}  // namespace

// Ilustración vectorial en coordenadas de la cabecera. La portada local sigue siendo opcional.
static void Atardecer(ImDrawList* dl, ImVec2 a, ImVec2 b) {
  const float h = (b.y - a.y) / 240.f;
  const float origen = b.x - (b.x - a.x) * .265f;
  auto xy = [&](float x, float y) { return ImVec2(origen + x * h, a.y + y * h); };
  dl->PushClipRect(a, b, true);
  const auto cielo = IM_COL32(61, 58, 103, 255), sol = IM_COL32(255, 213, 144, 255);
  dl->AddRectFilledMultiColor(a, b, cielo, cielo, IM_COL32(255, 137, 83, 255), IM_COL32(203, 96, 100, 255));
  for (int i = 5; i > 0; --i) dl->AddCircleFilled(xy(38, 120), h * (94 + i * 16), IM_COL32(255, 142, 88, 16), 72);
  dl->AddCircleFilled(xy(38, 120), 91 * h, sol, 96);
  for (int i = 0; i < 7; ++i)
    dl->AddRectFilled(xy(-54, 97 + i * 10), xy(130, 98 + i * 10 + i * .7f), IM_COL32(235, 132, 100, 255));
  for (int layer = 0; layer < 2; ++layer) {
    for (int i = 0; i < 54; ++i) {
      float x = -590 + i * 21 + layer * 8;
      float y = 155 + layer * 28 - ((i * 71 + i * i * 7 + layer * 19) % 72) * (std::abs(x - 38) < 75 ? .38f : 1.f);
      auto col = layer ? IM_COL32(44, 42, 70, 255) : IM_COL32(113, 73, 102, 255);
      dl->AddRectFilled(xy(x, y), xy(x + 22, 206), col);
      if (i % 4 == 2) dl->AddLine(xy(x + 10, y - 19), xy(x + 10, y), col, h);
      if (layer)
        for (int j = 0; j < 5; ++j)
          dl->AddRectFilled(xy(x + 4, y + 6 + j * 8), xy(x + 9, y + 8 + j * 8), IM_COL32(255, 190, 126, 126));
    }
  }
  dl->AddRectFilled({a.x, xy(0, 193).y}, b, kBarra);
  for (int i = 0; i < 10; ++i) dl->AddLine(xy(-600 + i * 99, 221), xy(-542 + i * 99, 221), kBordeCampo, h * 2);
  // Silueta, cristales y reflejos.
  auto poly = [&](std::initializer_list<ImVec2> pts, ImU32 color) {
    dl->AddConvexPolyFilled(pts.begin(), int(pts.size()), color);
  };
  const auto noir = IM_COL32(10, 15, 27, 255);
  dl->AddEllipseFilled(xy(0, 208), {202 * h, 9 * h}, noir);
  poly({xy(-195, 162), xy(-125, 150), xy(-65, 121), xy(14, 120), xy(90, 148), xy(164, 159), xy(190, 174), xy(193, 196),
        xy(173, 201), xy(-171, 201), xy(-198, 186)},
       noir);
  poly({xy(-104, 149), xy(-61, 126), xy(-35, 126), xy(-35, 148)}, cielo);
  poly({xy(-27, 126), xy(14, 126), xy(76, 148), xy(-27, 148)}, IM_COL32(159, 101, 117, 255));
  dl->AddLine(xy(-180, 163), xy(162, 159), IM_COL32(129, 89, 109, 255), h * 2);
  dl->AddLine(xy(150, 166), xy(183, 173), sol, h * 4);
  dl->AddLine(xy(-195, 169), xy(-164, 169), IM_COL32(255, 83, 56, 255), h * 5);
  for (int x : {-123, 119}) {
    dl->AddCircleFilled(xy(x, 191), 27 * h, noir);
    dl->AddCircle(xy(x, 191), 19 * h, kBordeCampo, 36, 3 * h);
    dl->AddCircleFilled(xy(x, 191), 7 * h, kBordeCampo);
  }
  dl->PopClipRect();
}

void Lanzador::DibujarPortada() {
  if (!portada_leida_) {
    portada_leida_ = true;
    auto* inmediato = imgui_drawer() ? imgui_drawer()->immediate_drawer() : nullptr;
    std::ifstream in(rex::filesystem::GetExecutableFolder() / "portada.png", std::ios::binary);
    if (in && inmediato) {
      const std::vector<uint8_t> datos((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
      int w = 0, h = 0;
      const auto rgba = rex::ui::DecodeImageRGBA(datos.data(), datos.size(), w, h);
      if (!rgba.empty()) {
        portada_ = inmediato->CreateTexture(uint32_t(w), uint32_t(h), rex::ui::ImmediateTextureFilter::kLinear, false,
                                            rgba.data());
        portada_ancho_ = w;
        portada_alto_ = h;
      }
    }
  }
  const float ancho = ImGui::GetContentRegionAvail().x, alto = S(240);
  const ImVec2 p = ImGui::GetCursorScreenPos(), q(p.x + ancho, p.y + alto);
  auto* dl = ImGui::GetWindowDrawList();
  if (portada_)
    ImagenCubriendo(dl, reinterpret_cast<ImTextureID>(portada_.get()), portada_ancho_, portada_alto_, p, q, 0);
  else
    Atardecer(dl, p, q);
  dl->AddRectFilledMultiColor(p, {p.x + ancho * .76f, q.y}, kBarra, 0, 0, kBarra);
  auto texto = [&](float y, float px, ImU32 color, const char* t) {
    Fuente(true, px);
    dl->AddText({p.x + S(32), p.y + S(y)}, color, t);
    ImGui::PopFont();
  };
  texto(37, 17, kResalte, "N E E D   F O R   S P E E D");
  texto(60, 59, kTexto, "Most Wanted");
  texto(135, 23, kTexto, "ReLifted");
  texto(187, 15, kSuave, "WINDOWS   /   VULKAN    +    OFFLINE");
  ImGui::Dummy({ancho, alto});
}

void Lanzador::DibujarInicio() {
  DibujarPortada();
  const auto juego = JuegoGuardado(juego_por_defecto_);
  const auto ed = EdicionJuego();
  std::error_code ec;
  const bool modulo = !ed.empty() && std::filesystem::is_regular_file(edicion::Modulo(edicion::Familia(ed)), ec);
  const auto estado = EstadoJuego();
  const char* mensaje = estado == Estado::kNinguno    ? "juego.ninguno"
                        : estado == Estado::kFalta    ? "estado.falta"
                        : estado == Estado::kInvalida ? "estado.invalida"
                        : ed.empty()                  ? "ed.desconocida"
                        : !modulo                     ? "ed.sin_modulo"
                                                      : nullptr;
  ImGui::Spacing();
  if (ImGui::BeginTable("resumen", 3, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_BordersInnerV)) {
    auto dato = [](const char* titulo, const std::string& valor, ImU32 color) {
      ImGui::TableNextColumn();
      TextoColor(kNota, titulo);
      Fuente(true, 19);
      ImGui::TextColored(C(color), "%s", valor.c_str());
      ImGui::PopFont();
    };
    dato(T("estado.edicion"), ed.empty() ? "—" : edicion::Nombre(ed), modulo ? kListo : kAviso);
    auto res = Cv("nfsmw_resolucion_interna"), fps = Cv("nfsmw_limite_fps");
    if (res == "automatico") res = EtiquetaResolucionAuto();
    if (fps == "ilimitado") fps = T("graf.limite_ilimitado");
    dato(T("estado.config"), res + "   /   " + fps + " FPS", kTexto);
    const bool lista = !ed.empty() && HayBiblioteca(ed);
    dato(T("estado.shaders"), lista ? T("shaders.listos") : "—", lista ? kListo : kSuave);
    ImGui::EndTable();
  }
  ImGui::Spacing();
  ImGui::Separator();
  if (mensaje) ImGui::TextWrapped("%s", T(mensaje));
  if (!juego.empty()) {
    TextoColor(kNota, T("juego.titulo"));
    ImGui::TextWrapped("%s", rex::path_to_utf8(juego).c_str());
  }
  const auto inicial = juego.empty() ? rex::filesystem::GetExecutableFolder() : juego.parent_path();
  const ImVec2 tam(S(186), S(40));
  std::filesystem::path seleccion;
  if (Boton(T("btn.iso"), false, tam)) seleccion = sistema::ElegirIso(inicial);
  ImGui::SameLine();
  if (Boton(T("btn.carpeta"), false, tam)) seleccion = sistema::ElegirCarpeta(inicial);
  ImGui::SameLine();
  if (Boton(T("diag"), false, tam)) pagina_ = kDiagnostico;
  if (!seleccion.empty()) {
    PonerCv("nfsmw_juego", rex::path_to_utf8(seleccion));
    edicion_clave_.clear();
    diagnostico_.clear();
    std::lock_guard<std::mutex> l(mutex_);
    error_.clear();
  }
  Nota(T("juego.nota_directa"));
  if (!ed.empty() && !HayBiblioteca(ed)) Nota(T("shaders.faltan"));
  std::lock_guard<std::mutex> l(mutex_);
  if (!error_.empty()) ImGui::TextColored(C(kAviso), "%s", error_.c_str());
}

static void Porcentaje(const char* etiqueta, const char* nombre, int min, int max) {
  int valor = std::atoi(Cv(nombre).c_str());
  ImGui::SetNextItemWidth(Fila(etiqueta));
  ImGui::PushID(nombre);
  if (ImGui::SliderInt("##valor", &valor, min, max, "%d%%", ImGuiSliderFlags_AlwaysClamp))
    PonerCv(nombre, std::to_string(valor));
  ImGui::PopID();
}

static void Dispositivos(const char* etiqueta, const char* nombre, const std::vector<std::string>& lista, int primero,
                         bool por_nombre = false) {
  const auto valor = Cv(nombre);
  auto codigo = [&](int i) { return por_nombre ? lista[i] : std::to_string(i + primero); };
  std::string actual = T("graf.vsync_auto");
  for (int i = 0; i < int(lista.size()); ++i)
    if (valor == codigo(i)) actual = lista[i];
  ImGui::SetNextItemWidth(Fila(etiqueta));
  ImGui::PushID(nombre);
  if (ImGui::BeginCombo("##hardware", actual.c_str())) {
    if (ImGui::Selectable(T("graf.vsync_auto"))) PonerCv(nombre, por_nombre ? "" : std::to_string(primero - 1));
    for (int i = 0; i < int(lista.size()); ++i) {
      ImGui::PushID(i);
      if (ImGui::Selectable(lista[i].c_str(), valor == codigo(i))) PonerCv(nombre, codigo(i));
      ImGui::PopID();
    }
    ImGui::EndCombo();
  }
  ImGui::PopID();
}

static void ColorPersonalizado() {
  for (auto campo : {"brillo", "contraste", "saturacion", "vibracion", "temperatura", "gamma", "vineta", "lineas"}) {
    const auto nombre = std::string("nfsmw_posproceso_") + campo;
    const auto* info = rex::cvar::GetFlagInfo(nombre);
    if (!info || info->constraints.allowed_values.empty()) continue;
    const auto& opciones = info->constraints.allowed_values;
    const auto valor = Cv(nombre.c_str());
    int indice = int(std::find(opciones.begin(), opciones.end(), valor) - opciones.begin());
    ImGui::PushID(campo);
    ImGui::SetNextItemWidth(Fila(T(campo)));
    if (ImGui::SliderInt("##grado", &indice, 0, int(opciones.size()) - 1, valor.c_str(), ImGuiSliderFlags_NoInput))
      PonerCv(nombre.c_str(), opciones[indice]);
    ImGui::PopID();
  }
}

static void ColorSettings() {
  SegCvar(T("graf.filtro"), "nfsmw_tratamiento_visual",
          {{"@val.original", "original"}, {"@val.suave", "suave"}, {"@val.apagado", "apagado"}});
  SegCvar(T("cielo"), "nfsmw_resplandor_cielo",
          {{"@val.original", "original"}, {"Natural", "natural"}, {"@val.suave", "suave"}});
  ComboCvar(T("graf.posproceso"), "nfsmw_posproceso",
            {{"@val.apagado", "apagado"},
             {"@pp.cine", "cine"},
             {"@pp.sepia", "sepia"},
             {"@pp.noir", "noir"},
             {"@pp.frio", "frio"},
             {"@pp.calido", "calido"},
             {"@pp.vivo", "vivo"},
             {"@pp.matrix", "matrix"},
             {"@pp.crt", "crt"},
             {"@perfil.personalizado", "personalizado"}});
  if (Cv("nfsmw_posproceso") == "personalizado") ColorPersonalizado();
}

void LiveSettings::OnDraw(ImGuiIO& io) {
  g_escala = std::clamp(io.DisplaySize.y / 900.f, .75f, 1.6f);
  ImGui::SetNextWindowPos({io.DisplaySize.x - S(18), S(18)}, ImGuiCond_Appearing, {1, 0});
  const float alto = Cv("nfsmw_posproceso") == "personalizado" ? 830.f : 500.f;
  ImGui::SetNextWindowSize({std::min(S(660), io.DisplaySize.x * .95f), std::min(S(alto), io.DisplaySize.y * .92f)});
  ImGui::PushStyleColor(ImGuiCol_TitleBg, kCampo);
  ImGui::PushStyleColor(ImGuiCol_TitleBgActive, kHover);
  ImGui::PushStyleColor(ImGuiCol_Border, kBorde);
  ImGui::PushStyleColor(ImGuiCol_Button, kCampo);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, kHover);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, kHover);
  ImGui::PushStyleColor(ImGuiCol_FrameBg, kCampo);
  ImGui::PushStyleColor(ImGuiCol_Header, kHover);
  ImGui::PushStyleColor(ImGuiCol_HeaderHovered, kBordeCampo);
  ImGui::PushStyleColor(ImGuiCol_PopupBg, kBarra);
  ImGui::PushStyleColor(ImGuiCol_Separator, kBorde);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, kBarra);
  ImGui::PushStyleColor(ImGuiCol_SliderGrab, kResalte);
  if (ImGui::Begin("ReLifted    /    Live settings    [F4]", nullptr,
                   ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize)) {
    Fuente(false, 17);
    g_interior = ImGui::GetContentRegionAvail().x;
    BoolCvar(T("graf.completa"), "fullscreen");
    BoolCvar(T("graf.mostrar_fps"), "nfsmw_mostrar_fps");
    BoolCvar(T("graf.mostrar_controles"), "nfsmw_mostrar_controles");
    SegCvar(T("aspecto"), "nfsmw_aspecto",
            {{"@auto_corto", "auto"}, {"16:9", "16:9"}, {"21:9", "21:9"}, {"32:9", "32:9"}});
    Porcentaje(T("fov"), "nfsmw_fov", 75, 135);
    ImGui::Separator();
    SegCvar(T("graf.aa"), "nfsmw_antialiasing", {{"@val.apagado", "apagado"}, {"FXAA", "fxaa"}});
    SegCvar(T("graf.fsr"), "nfsmw_rcas",
            {{"@val.apagado", "apagado"}, {"@val.baja", "bajo"}, {"@val.media", "medio"}, {"@val.alta", "alto"}});
    ImGui::Separator();
    ColorSettings();
    ImGui::Separator();
    if (Boton("Save settings", true, {S(180), S(38)})) rex::cvar::SaveConfig(config_);
    ImGui::PopFont();
  }
  ImGui::End();
  ImGui::PopStyleColor(13);
}

static std::string ComprobarCopia(const std::filesystem::path& ruta) {
  if (ruta.empty()) return T("juego.ninguno");
  const auto ed = edicion::Detectar(ruta);
  if (ed.empty()) return T("ed.desconocida");
  std::set<std::string> archivos, idiomas;
  int videos = 0;
  auto registrar = [&](std::string nombre) {
    std::transform(nombre.begin(), nombre.end(), nombre.begin(), [](unsigned char c) { return char(std::tolower(c)); });
    archivos.insert(nombre);
    if (nombre.starts_with("movies/") && nombre.ends_with(".wmv")) {
      ++videos;
      for (auto idioma : {"english", "spanish", "french", "german", "italian", "polish", "russian", "japanese"})
        if (nombre.find(idioma) != std::string::npos) idiomas.insert(idioma);
    }
  };
  if (iso::EsImagen(ruta)) {
    const auto bytes = iso::TamanoImagen(ruta);
    auto disco = iso::AbrirImagen(ruta);
    if (!disco || !*disco) return T("estado.invalida");
    for (const auto& f : iso::Listar(ruta)) {
      if (f.offset < 0 || uint64_t(f.offset) > bytes || f.tam > bytes - f.offset) return T("estado.invalida");
      if (!f.tam) continue;
      registrar(f.ruta);
      if (f.ruta.ends_with(".BIN") || f.ruta.ends_with(".bin")) {
        char buf[4096];
        auto n = std::min<uint64_t>(f.tam, sizeof(buf));
        if (!disco->seekg(f.offset).read(buf, n) || !disco->seekg(f.offset + f.tam - n).read(buf, n))
          return T("estado.invalida");
      }
    }
  } else {
    for (auto dir : {"NFS", "Movies"}) {
      std::error_code ec;
      for (std::filesystem::directory_iterator it(ruta / dir, ec), fin; !ec && it != fin; it.increment(ec))
        if (it->is_regular_file(ec) && it->file_size(ec) && !ec)
          registrar(std::string(dir) + "/" + rex::path_to_utf8(it->path().filename()));
    }
  }
  std::string faltan;
  for (int i = -1; i < 10; ++i) {
    const std::string archivo = i < 0 ? "nfs/zdir.bin" : "nfs/zzdata" + std::to_string(i) + ".bin";
    if (!archivos.count(archivo)) faltan += "  " + archivo;
  }
  if (!videos) faltan += "  Movies/*.wmv";
  if (!faltan.empty()) return std::string(T("estado.invalida")) + faltan;
  std::string resultado = "SHA-256  /  default.xex   OK     •     454107D9     •     " +
                          std::string(edicion::Nombre(ed)) + "\nNFS   11/11     •     WMV   " + std::to_string(videos);
  for (auto& idioma : idiomas) resultado += "  " + idioma;
  return resultado + "\n" + T("textos") + "   " + (ed == "eu" || ed == "usa" ? "en" : ed);
}

void Lanzador::DibujarDiagnostico() {
  const auto exe = rex::filesystem::GetExecutableFolder();
  Seccion seccion(T("diag"));
  for (auto& gpu : rex::ui::vulkan::VulkanProvider::DeviceLabels()) ImGui::TextWrapped("%s", gpu.c_str());
  std::error_code ec;
  const auto disco = std::filesystem::space(exe, ec);
  if (!ec) ImGui::Text("%s   %.1f GiB", T("libre"), disco.available / 1073741824.);
  if (Boton(T("verificar"), true, {S(265), S(42)})) {
    edicion_clave_.clear();
    diagnostico_ = ComprobarCopia(JuegoGuardado(juego_por_defecto_));
  }
  if (!diagnostico_.empty()) ImGui::TextWrapped("%s", diagnostico_.c_str());
  if (!EdicionJuego().empty()) {
    const auto modulo = edicion::Modulo(edicion::Familia(EdicionJuego()));
    ImGui::TextWrapped("%s  /  %s", rex::path_to_utf8(modulo.filename()).c_str(),
                       std::filesystem::is_regular_file(modulo, ec) ? "OK" : T("ed.sin_modulo"));
    TextoColor(kSuave, T(HayBiblioteca(EdicionJuego()) ? "shaders.listos" : "shaders.faltan"));
  }
}

void Lanzador::DibujarGraficos() {
  {
    Seccion t(T("perfil.titulo"));
    std::vector<const char*> nombres;
    for (int i = 0; i < perfiles::kNumPerfiles; ++i) nombres.push_back(T(perfiles::Clave(i)));
    int sel = perfiles::Detectar();
    const float ancho = Fila(sel == perfiles::kPersonalizado ? T("perfil.personalizado") : T(perfiles::Clave(sel)));
    if (Segmentado("perfil", nombres, &sel, ancho)) perfiles::Aplicar(sel);
    Nota(T("perfil.nota"));
    Separador();
    if (Boton(ConId(T("btn.pc_defecto"), "pc_defecto").c_str(), false, ImVec2(S(260), S(42)))) {
      perfiles::AplicarPredeterminadosPC();
      ActualizarMonitorDetectado();
    }
    ImGui::SameLine(0, S(10));
    if (Boton(ConId(T("btn.xbox360"), "xbox360").c_str(), false, ImVec2(S(280), S(42)))) perfiles::AplicarXbox360();
    Nota(T("graf.pc_defecto_nota"));
  }
  {
    Seccion t(T("graf.pantalla"));
    // Unified 3-way display mode: Fullscreen | Borderless | Windowed
    {
      const bool es_completa = Cv("fullscreen") == "true";
      const bool es_sin_bordes = !es_completa && Cv("window_borderless") == "true";
      int modo = es_completa ? 0 : (es_sin_bordes ? 1 : 2);
      const float ancho = Fila(T("modo_pantalla"));
      std::vector<const char*> modos = {T("graf.completa"), T("modo.sinbordes"), T("modo.ventana")};
      if (Segmentado("modo_pantalla", modos, &modo, ancho)) {
        PonerCv("fullscreen", modo == 0 ? "true" : "false");
        PonerCv("window_borderless", modo == 1 ? "true" : "false");
      }
    }
    {
      static std::vector<std::string> nombres;
      static double proxima_pantallas = -1.0;
      if (ImGui::GetTime() >= proxima_pantallas) {
        proxima_pantallas = ImGui::GetTime() + 2.0;
        nombres.clear();
        int cantidad = 0;
        auto* pantallas = SDL_GetDisplays(&cantidad);
        for (int i = 0; pantallas && i < cantidad; ++i) {
          const auto* n = SDL_GetDisplayName(pantallas[i]);
          std::string label = std::to_string(i + 1) + "  ·  " + (n ? n : "Display");
          if (const SDL_DisplayMode* m = SDL_GetDesktopDisplayMode(pantallas[i]); m && m->w > 0 && m->h > 0) {
            label += "  (" + std::to_string(m->w) + "×" + std::to_string(m->h);
            if (m->refresh_rate >= 1.0f) label += " @ " + std::to_string(int(std::lround(m->refresh_rate))) + " Hz";
            label += ")";
          }
          nombres.push_back(std::move(label));
        }
        SDL_free(pantallas);
      }
      const std::string mon_antes = Cv("monitor");
      Dispositivos(T("monitor"), "monitor", nombres, 1);
      if (Cv("monitor") != mon_antes) ActualizarMonitorDetectado();
    }
    if (Cv("fullscreen") != "true") {
      const bool sin_bordes = Cv("window_borderless") == "true";
      const char* etiqueta_auto = sin_bordes ? T("ventana_auto_nativa") : T("ventana_auto_720");
      const auto actual = Cv("window_width") + "x" + Cv("window_height");
      ImGui::SetNextItemWidth(Fila(T("ventana")));
      if (ImGui::BeginCombo("##ventana", actual == "0x0" ? etiqueta_auto : actual.c_str())) {
        for (std::string tam : {"0x0", "960x540", "1280x720", "1600x900", "1920x1080", "2560x1080", "2560x1440",
                                "3440x1440", "3840x1080", "3840x2160", "5120x1440"}) {
          if (ImGui::Selectable(tam == "0x0" ? etiqueta_auto : tam.c_str(), actual == tam)) {
            PonerCv("window_width", tam.substr(0, tam.find('x')));
            PonerCv("window_height", tam.substr(tam.find('x') + 1));
          }
        }
        ImGui::EndCombo();
      }
    }
    {
      const std::string auto_label = EtiquetaResolucionAuto();
      ComboCvar(T("graf.resolucion"), "nfsmw_resolucion_interna",
                {{auto_label.c_str(), "automatico"},
                 {"1280 × 720  (720p)", "1280x720"},
                 {"1600 × 900  (900p)", "1600x900"},
                 {"1920 × 1080  (1080p)", "1920x1080"},
                 {"2560 × 1440  (1440p)", "2560x1440"},
                 {"3840 × 2160  (Vulkan 4K, exp.)", "3840x2160"},
                 {"1024 × 576", "1024x576"},
                 {"960 × 540", "960x540"},
                 {"832 × 468", "832x468"},
                 {"640 × 360", "640x360"}});
      Nota(T("graf.resolucion_nota"));
    }
    SegCvar(T("aspecto"), "nfsmw_aspecto",
            {{"@auto_corto", "auto"}, {"16:9", "16:9"}, {"21:9", "21:9"}, {"32:9", "32:9"}});
    Nota(T("graf.aspecto_nota"));
    Porcentaje(T("fov"), "nfsmw_fov", 75, 135);
    SegCvar(T("graf.limite"), "nfsmw_limite_fps",
            {{"@graf.limite_30", "30"},
             {"@graf.limite_60", "60"},
             {"@graf.limite_120", "120"},
             {"144 (exp.)", "144"},
             {"@graf.limite_ilimitado", "ilimitado"}});
    Nota(T("graf.limite_nota"));
    ComboCvar(T("graf.vsync"), "nfsmw_sincronizacion",
              {{"@graf.vsync_auto_pc", "automatico"},
               {"@graf.vsync_on", "activada"},
               {"@graf.vsync_triple", "triple"},
               {"@graf.vsync_off", "apagada"}});
    Nota(T("graf.vsync_nota"));
    Dispositivos(T("gpu"), "vulkan_device", rex::ui::vulkan::VulkanProvider::DeviceLabels(), 0);
    BoolCvar(T("graf.shaders_opt"), "nfsmw_spirv_optimizar");
    Nota(T("graf.shaders_opt_nota"));
    BoolCvar(T("graf.mostrar_fps"), "nfsmw_mostrar_fps");
    Nota(T("graf.mostrar_fps_nota"));
    BoolCvar(T("graf.mostrar_controles"), "nfsmw_mostrar_controles");
    Nota(T("graf.mostrar_controles_nota"));
  }
  {
    Seccion t(T("graf.imagen"));
    // Antialiasing: MSAA en la escena (como la Xbox 360, que usaba 4x; pide reiniciar) y FXAA en la imagen final;
    // se pueden combinar. Nitidez FSR1: el RCAS de AMD en la salida (no se usa con FXAA activo).
    SegCvar(T("graf.msaa"), "nfsmw_msaa", {{"@val.apagado", "apagado"}, {"2x", "2x"}, {"4x", "4x"}, {"8x", "8x"}});
    SegCvar(T("graf.aa"), "nfsmw_antialiasing", {{"@val.apagado", "apagado"}, {"FXAA", "fxaa"}});
    SegCvar(T("graf.fsr"), "nfsmw_rcas",
            {{"@val.apagado", "apagado"}, {"@val.baja", "bajo"}, {"@val.media", "medio"}, {"@val.alta", "alto"}});
    Nota(T("graf.aa_nota"));
  }
  {
    // Color: los dos se aplican en vivo (la pasada de salida y la composicion final del juego).
    Seccion t(T("graf.color"));
    ColorSettings();
    Nota(T("graf.color_nota"));
  }
  {
    Seccion t(T("graf.detalle"));
    ComboCvar(T("graf.sombras_dist"), "nfsmw_sombras_corte",
              {{"@val.corta", "250"}, {"@val.media", "150"}, {"@val.normal", "100"}});
    SegCvar(T("graf.sombras_res"), "nfsmw_nativo_sombras_escala", {{"@val.media", "64"}, {"@val.alta", "100"}});
    BoolCvar(T("graf.sombras_veg"), "nfsmw_sombras_sin_vegetacion", true);
    ComboCvar(T("graf.reflejos"), "nfsmw_reflejo_refresco",
              {{"@val.cada8", "8"}, {"@val.cada4", "4"}, {"@val.cada2", "2"}, {"@val.cada1", "1"}});
    SegCvar(T("graf.coche"), "nfsmw_cubemap_caras_max",
            {{"@perfil.bajo", "1"}, {"@perfil.medio", "2"}, {"@val.completo", "-1"}});
    SegCvar(T("graf.distancia"), "nfsmw_escena_detalle_minimo", {{"@val.reducida", "6"}, {"@val.normal", "0"}});
  }
}

// ---- Mapeo de controles ------------------------------------------------------
namespace {

// Las acciones del mando de Xbox 360, con el cvar de teclado (mnk_input_driver.cpp) y su valor de serie.
struct Accion {
  const char* etiqueta;  // "@clave" o texto
  const char* cvar;
  const char* defecto;
};
constexpr Accion kAccionesTeclado[] = {
    {"@tk.rt", "keybind_right_trigger", "W,Up"},
    {"@tk.lt", "keybind_left_trigger", "S,Down"},
    {"@tk.izq", "keybind_lstick_left", "A,Left"},
    {"@tk.der", "keybind_lstick_right", "D,Right"},
    {"@tk.arriba", "keybind_lstick_up", "W,Up"},
    {"@tk.abajo", "keybind_lstick_down", "S,Down"},
    {"@tk.a", "keybind_a", "Space,Return"},
    {"@tk.b", "keybind_b", "Shift"},
    {"@tk.x", "keybind_x", "Control,Backspace"},
    {"@tk.y", "keybind_y", "C"},
    {"@tk.lb", "keybind_left_shoulder", "Q"},
    {"@tk.rb", "keybind_right_shoulder", "E"},
    {"@tk.start", "keybind_start", "Escape"},
    {"@tk.back", "keybind_back", "R"},
    {"@tk.pulsarizq", "keybind_lstick_press", "T"},
    {"@tk.pulsarder", "keybind_rstick_press", "V"},
    {"@tk.camara_arriba", "keybind_rstick_up", "Numpad8"},
    {"@tk.camara_abajo", "keybind_rstick_down", "Numpad2"},
    {"@tk.camara_izq", "keybind_rstick_left", "Numpad4"},
    {"@tk.camara_der", "keybind_rstick_right", "Numpad6"},
    {"@tk.cruceta_arriba", "keybind_dpad_up", "1"},
    {"@tk.cruceta_abajo", "keybind_dpad_down", "2"},
    {"@tk.cruceta_izq", "keybind_dpad_left", "3,Tab"},
    {"@tk.cruceta_der", "keybind_dpad_right", "4"},
};

// Tecla de ImGui -> nombre que entiende el SDK (rex/ui/keybinds.cpp).
const char* NombreTecla(ImGuiKey k) {
  if (k >= ImGuiKey_A && k <= ImGuiKey_Z) {
    static const char* kLetras[] = {"A", "B", "C", "D", "E", "F", "G", "H", "I", "J", "K", "L", "M",
                                    "N", "O", "P", "Q", "R", "S", "T", "U", "V", "W", "X", "Y", "Z"};
    return kLetras[k - ImGuiKey_A];
  }
  if (k >= ImGuiKey_0 && k <= ImGuiKey_9) {
    static const char* kDigitos[] = {"0", "1", "2", "3", "4", "5", "6", "7", "8", "9"};
    return kDigitos[k - ImGuiKey_0];
  }
  if (k >= ImGuiKey_Keypad0 && k <= ImGuiKey_Keypad9) {
    static const char* kNum[] = {"Numpad0", "Numpad1", "Numpad2", "Numpad3", "Numpad4",
                                 "Numpad5", "Numpad6", "Numpad7", "Numpad8", "Numpad9"};
    return kNum[k - ImGuiKey_Keypad0];
  }
  if (k >= ImGuiKey_F1 && k <= ImGuiKey_F12) {
    static const char* kF[] = {"F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12"};
    return kF[k - ImGuiKey_F1];
  }
  switch (k) {
    case ImGuiKey_Space:
      return "Space";
    case ImGuiKey_Enter:
      return "Return";
    case ImGuiKey_KeypadEnter:
      return "NumpadEnter";
    case ImGuiKey_Tab:
      return "Tab";
    case ImGuiKey_Backspace:
      return "Backspace";
    case ImGuiKey_Insert:
      return "Insert";
    case ImGuiKey_Home:
      return "Home";
    case ImGuiKey_End:
      return "End";
    case ImGuiKey_PageUp:
      return "PageUp";
    case ImGuiKey_PageDown:
      return "PageDown";
    case ImGuiKey_LeftArrow:
      return "Left";
    case ImGuiKey_RightArrow:
      return "Right";
    case ImGuiKey_UpArrow:
      return "Up";
    case ImGuiKey_DownArrow:
      return "Down";
    case ImGuiKey_LeftShift:
    case ImGuiKey_RightShift:
      return "Shift";
    case ImGuiKey_LeftCtrl:
    case ImGuiKey_RightCtrl:
      return "Control";
    case ImGuiKey_LeftAlt:
    case ImGuiKey_RightAlt:
      return "Alt";
    case ImGuiKey_Apostrophe:
      return "Quote";
    case ImGuiKey_Comma:
      return "Comma";
    case ImGuiKey_Minus:
      return "Minus";
    case ImGuiKey_Period:
      return "Period";
    case ImGuiKey_Slash:
      return "Slash";
    case ImGuiKey_Semicolon:
      return "Semicolon";
    case ImGuiKey_Equal:
      return "Plus";
    case ImGuiKey_LeftBracket:
      return "LBracket";
    case ImGuiKey_Backslash:
      return "Backslash";
    case ImGuiKey_RightBracket:
      return "RBracket";
    case ImGuiKey_GraveAccent:
      return "Backtick";
    default:
      return nullptr;
  }
}

// "Semicolon,Space" -> "; / Espacio": lo que se ve en el boton.
std::string Legible(const std::string& v) {
  if (v.empty()) return T("k.sinasignar");
  std::string r;
  size_t i = 0;
  while (true) {
    const size_t coma = v.find(',', i);
    const std::string t = v.substr(i, coma == std::string::npos ? std::string::npos : coma - i);
    if (!r.empty()) r += "  /  ";
    if (t == "Space")
      r += T("k.espacio");
    else if (t == "Backspace")
      r += T("k.retroceso");
    else if (t == "Semicolon")
      r += ";";
    else if (t == "Quote")
      r += "'";
    else if (t == "Return")
      r += "Enter";
    else if (t == "Control")
      r += "Ctrl";
    else if (t == "Escape")
      r += "Esc";
    else
      r += t;
    if (coma == std::string::npos) break;
    i = coma + 1;
  }
  return r;
}

// Fila con la etiqueta a la izquierda y un boton que, al pulsarlo, espera la nueva asignacion.
bool FilaAsignable(const char* etiqueta, const std::string& valor, const char* id, bool esperando) {
  const float ancho = Fila(etiqueta);
  const std::string texto = esperando ? std::string(T("ctl.pulsa")) : valor;
  return Boton(ConId(texto.c_str(), id).c_str(), esperando, ImVec2(std::min(ancho, S(320)), S(34)));
}

void DibujarMapaTeclado() {
  Seccion t(T("ctl.mapa"));
  auto teclas = [](const char* nombre) {
    const auto v = Cv(nombre);
    const auto pos = v.find(',');
    return std::array<std::string, 2>{v.substr(0, pos), pos == std::string::npos ? "" : v.substr(pos + 1)};
  };
  auto asignar = [&](std::string valor) {
    auto par = teclas(g_tecla_esperada);
    par[g_columna] = valor;
    if (par[0] == par[1]) par[1].clear();
    PonerCv(g_tecla_esperada, par[1].empty() ? par[0] : par[0].empty() ? par[1] : par[0] + "," + par[1]);
  };
  if (g_tecla_esperada) {
    // Escape cancela; Supr deja la accion sin tecla.
    if (ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
      g_tecla_esperada = nullptr;
    } else if (ImGui::IsKeyPressed(ImGuiKey_Delete, false)) {
      asignar("");
      g_tecla_esperada = nullptr;
    } else {
      for (int k = ImGuiKey_NamedKey_BEGIN; k < ImGuiKey_NamedKey_END; ++k) {
        if (!ImGui::IsKeyPressed(ImGuiKey(k), false)) continue;
        const char* nombre = NombreTecla(ImGuiKey(k));
        if (!nombre) continue;
        // Shift + tecla, como la cruceta de serie.
        const bool con_mayus = std::strcmp(nombre, "Shift") != 0 && ImGui::GetIO().KeyShift;
        asignar(con_mayus ? std::string("Shift+") + nombre : std::string(nombre));
        g_tecla_esperada = nullptr;
        break;
      }
    }
  }
  for (const auto& a : kAccionesTeclado) {
    auto par = teclas(a.cvar);
    const float w = (Fila(Et(a.etiqueta)) - S(10)) / 2;
    ImGui::PushID(a.cvar);
    for (int i = 0; i < 2; ++i) {
      if (i) ImGui::SameLine(0, S(10));
      ImGui::PushID(i);
      bool activo = g_tecla_esperada == a.cvar && i == g_columna;
      if (Boton(activo ? T("ctl.pulsa") : Legible(par[i]).c_str(), activo, {w, S(34)})) {
        g_tecla_esperada = activo ? nullptr : a.cvar;
        g_columna = i;
      }
      ImGui::PopID();
    }
    ImGui::PopID();
  }
  Separador();
  if (Boton(ConId(T("btn.restaurar_teclas"), "rest_teclas").c_str(), false, ImVec2(S(260), S(40)))) {
    for (const auto& a : kAccionesTeclado) PonerCv(a.cvar, a.defecto);
    g_tecla_esperada = nullptr;
  }
  Nota(T("ctl.mapa_nota"));
}

// Botones del mando y del volante: nombre en mando_mapa / volante_botones y lo que se ve.
struct BotonMando {
  const char* nombre;
  const char* etiqueta;
};
constexpr BotonMando kBotonesMando[] = {
    {"a", "A"},
    {"b", "B"},
    {"x", "X"},
    {"y", "Y"},
    {"lb", "@tk.lb"},
    {"rb", "@tk.rb"},
    {"start", "Start"},
    {"back", "Back"},
    {"ls", "@tk.pulsarizq"},
    {"rs", "@tk.pulsarder"},
    {"up", "@tk.cruceta_arriba"},
    {"down", "@tk.cruceta_abajo"},
    {"left", "@tk.cruceta_izq"},
    {"right", "@tk.cruceta_der"},
};

// "a=b,x=y" <-> lista de pares.
using Pares = std::vector<std::pair<std::string, std::string>>;
Pares LeerPares(const std::string& v) {
  Pares r;
  size_t i = 0;
  while (i < v.size()) {
    size_t coma = v.find(',', i);
    if (coma == std::string::npos) coma = v.size();
    const std::string par = v.substr(i, coma - i);
    const size_t igual = par.find('=');
    if (igual != std::string::npos) r.push_back({par.substr(0, igual), par.substr(igual + 1)});
    i = coma + 1;
  }
  return r;
}
std::string UnirPares(const Pares& pares) {
  std::string r;
  for (const auto& [a, b] : pares) r += (r.empty() ? "" : ",") + a + "=" + b;
  return r;
}

void DibujarMapaMando() {
  Seccion t(T("ctl.mapa_mando"));
  auto pares = LeerPares(Cv("mando_mapa"));
  for (const auto& b : kBotonesMando) {
    // Lo que hace ahora el boton fisico b: lo mismo si no esta en la lista.
    std::string actual = b.nombre;
    for (const auto& [de, a] : pares)
      if (de == b.nombre) actual = a;
    const float ancho = Fila(Et(b.etiqueta));
    const char* mostrado = actual.c_str();
    for (const auto& o : kBotonesMando)
      if (actual == o.nombre) mostrado = Et(o.etiqueta);
    ImGui::SetNextItemWidth(std::min(ancho, S(320)));
    ImGui::PushID(b.nombre);
    if (ImGui::BeginCombo("##mando", mostrado)) {
      for (const auto& o : kBotonesMando) {
        if (ImGui::Selectable(Et(o.etiqueta), actual == o.nombre)) {
          std::erase_if(pares, [&](const auto& p) { return p.first == b.nombre; });
          if (std::strcmp(o.nombre, b.nombre) != 0) pares.push_back({b.nombre, o.nombre});
          PonerCv("mando_mapa", UnirPares(pares));
        }
      }
      ImGui::EndCombo();
    }
    ImGui::PopID();
  }
  Separador();
  if (Boton(ConId(T("btn.restaurar_mando"), "rest_mando").c_str(), false, ImVec2(S(260), S(40))))
    PonerCv("mando_mapa", "");
  Nota(T("ctl.mapa_mando_nota"));
}

// Lectura en vivo del volante, para ver que eje es cada cosa y asignar botones pulsandolos.
struct Volante {
  bool iniciado = false;
  SDL_Joystick* joy = nullptr;
  std::string nombre;
  std::vector<int16_t> reposo;      // ejes al empezar a detectar
  const char* esperando = nullptr;  // cvar de eje, o nombre de boton del juego
  bool esperando_eje = false;
};
Volante g_volante;

void AbrirVolante() {
  if (!g_volante.iniciado) {
    g_volante.iniciado = SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMEPAD);
    if (!g_volante.iniciado) return;
  }
  SDL_UpdateJoysticks();
  if (g_volante.joy && SDL_JoystickConnected(g_volante.joy)) return;
  g_volante.joy = nullptr;
  int n = 0;
  SDL_JoystickID* ids = SDL_GetJoysticks(&n);
  for (int i = 0; ids && i < n; ++i) {
    if (SDL_IsGamepad(ids[i])) continue;  // los mandos van por el otro camino
    // Solo volantes, como el driver (volante_cualquier_joystick).
    if (Cv("volante_cualquier_joystick") != "true" && SDL_GetJoystickTypeForID(ids[i]) != SDL_JOYSTICK_TYPE_WHEEL)
      continue;
    g_volante.joy = SDL_OpenJoystick(ids[i]);
    if (g_volante.joy) {
      const char* nombre = SDL_GetJoystickName(g_volante.joy);
      g_volante.nombre = nombre ? nombre : "";
      break;
    }
  }
  SDL_free(ids);
}

void DibujarVolante() {
  Seccion t(T("ctl.volante"));
  BoolCvar(T("ctl.volante_activo"), "volante_activo");
  AbrirVolante();
  SDL_Joystick* joy = g_volante.joy;
  Fila(T("ctl.volante_dispositivo"));
  TextoColor(joy ? kTexto : kNota, joy ? g_volante.nombre.c_str() : T("ctl.volante_ninguno"));
  if (!joy) {
    Nota(T("ctl.volante_nota"));
    return;
  }
  const int ejes = SDL_GetNumJoystickAxes(joy), botones = SDL_GetNumJoystickButtons(joy);

  // Asignacion pendiente: el eje que mas se aleja del reposo, o el primer boton que se pulse.
  if (g_volante.esperando && ImGui::IsKeyPressed(ImGuiKey_Escape, false)) {
    g_volante.esperando = nullptr;
  } else if (g_volante.esperando && g_volante.esperando_eje) {
    int mejor = -1, distancia = 12000;
    for (int e = 0; e < ejes && e < int(g_volante.reposo.size()); ++e) {
      const int d = std::abs(int(SDL_GetJoystickAxis(joy, e)) - g_volante.reposo[size_t(e)]);
      if (d > distancia) distancia = d, mejor = e;
    }
    if (mejor >= 0) {
      PonerCv(g_volante.esperando, std::to_string(mejor));
      g_volante.esperando = nullptr;
    }
  } else if (g_volante.esperando) {
    for (int b = 0; b < botones; ++b) {
      if (!SDL_GetJoystickButton(joy, b)) continue;
      const std::string numero = std::to_string(b);
      auto pares = LeerPares(Cv("volante_botones"));
      std::erase_if(pares, [&](const auto& p) { return p.first == g_volante.esperando || p.second == numero; });
      pares.push_back({g_volante.esperando, numero});
      PonerCv("volante_botones", UnirPares(pares));
      g_volante.esperando = nullptr;
      break;
    }
  }

  // Ejes: el elegido para cada funcion, con "Detectar" y su barra en vivo.
  struct Eje {
    const char* etiqueta;
    const char* cvar;
  };
  constexpr Eje kEjes[] = {{"ctl.volante_dir", "volante_eje_direccion"},
                           {"ctl.volante_acel", "volante_eje_acelerador"},
                           {"ctl.volante_freno", "volante_eje_freno"}};
  ImDrawList* dl = ImGui::GetWindowDrawList();
  for (const auto& e : kEjes) {
    const int eje = std::atoi(Cv(e.cvar).c_str());
    const bool espera = g_volante.esperando == e.cvar;
    const std::string valor =
        espera ? std::string(T("ctl.mueve")) : std::string(T("ctl.eje")) + " " + std::to_string(eje);
    const float x0 = ImGui::GetCursorPosX();
    if (FilaAsignable(T(e.etiqueta), valor, e.cvar, espera)) {
      g_volante.esperando = espera ? nullptr : e.cvar;
      g_volante.esperando_eje = true;
      g_volante.reposo.clear();
      for (int i = 0; i < ejes; ++i) g_volante.reposo.push_back(SDL_GetJoystickAxis(joy, i));
    }
    // Barra con la posicion del eje, a la derecha del boton.
    ImGui::SameLine(0, S(12));
    const float v = eje < ejes ? (SDL_GetJoystickAxis(joy, eje) + 32768.0f) / 65535.0f : 0.0f;
    const ImVec2 p = ImGui::GetCursorScreenPos();
    const float w = std::max(S(40), x0 + g_interior - ImGui::GetCursorPosX());
    const float y = p.y + S(13), h = S(8);
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w, y + h), kCampo, S(4));
    dl->AddRectFilled(ImVec2(p.x, y), ImVec2(p.x + w * v, y + h), kSuave, S(4));
    ImGui::Dummy(ImVec2(w, S(34)));
  }
  BoolCvar(T("ctl.volante_invertir"), "volante_pedales_invertidos");
  {
    const float ancho = Fila(T("ctl.volante_giro"));
    int giro = std::atoi(Cv("volante_giro").c_str());
    ImGui::SetNextItemWidth(ancho);
    if (ImGui::SliderInt("##giro", &giro, 10, 100, "%d %%")) PonerCv("volante_giro", std::to_string(giro));
  }
  {
    const float ancho = Fila(T("ctl.volante_muerta"));
    int muerta = std::atoi(Cv("volante_zona_muerta").c_str());
    ImGui::SetNextItemWidth(ancho);
    if (ImGui::SliderInt("##muerta", &muerta, 0, 30, "%d %%")) PonerCv("volante_zona_muerta", std::to_string(muerta));
  }

  // Botones: se pulsa el del volante para asignarlo.
  Separador();
  const auto pares = LeerPares(Cv("volante_botones"));
  for (const auto& b : kBotonesMando) {
    std::string actual = T("k.sinasignar");
    for (const auto& [boton, numero] : pares)
      if (boton == b.nombre) actual = std::string(T("ctl.boton_volante")) + " " + numero;
    const bool espera = g_volante.esperando == b.nombre && !g_volante.esperando_eje;
    if (FilaAsignable(Et(b.etiqueta), actual, b.nombre, espera)) {
      g_volante.esperando = espera ? nullptr : b.nombre;
      g_volante.esperando_eje = false;
    }
  }
  Separador();
  if (Boton(ConId(T("btn.restaurar_volante"), "rest_volante").c_str(), false, ImVec2(S(260), S(40)))) {
    for (const char* c : {"volante_eje_direccion", "volante_eje_acelerador", "volante_eje_freno",
                          "volante_pedales_invertidos", "volante_giro", "volante_zona_muerta", "volante_botones"}) {
      if (const auto* info = rex::cvar::GetFlagInfo(c)) PonerCv(c, info->default_value);
    }
    g_volante.esperando = nullptr;
  }
  Nota(T("ctl.volante_nota"));
}

}  // namespace

void Lanzador::DibujarControles() {
  {
    Seccion t(T("ctl.teclado"));
    BoolCvar(T("ctl.jugar_teclado"), "mnk_mode");
    BoolCvar(T("ctl.raton"), "mnk_mouse");
    const float ancho = Fila(T("ctl.sensibilidad"));
    float sens = float(std::atof(Cv("mnk_sensitivity").c_str()));
    ImGui::SetNextItemWidth(ancho);
    if (ImGui::SliderFloat("##sens", &sens, 0.1f, 5.0f, "%.2fx")) PonerCv("mnk_sensitivity", std::to_string(sens));
    Nota(T("ctl.teclado_nota"));
  }
  {
    Seccion t(T("ctl.mando"));
    SegCvar(T("ctl.entrada"), "input_backend", {{"@ctl.sdl", "sdl"}, {"XInput", "xinput"}});
    BoolCvar(T("ctl.guia"), "guide_button");
    BoolCvar(T("ctl.vibracion"), "input_vibracion");
    Porcentaje(T("stickdz"), "pad_stick_deadzone", 0, 50);
    Porcentaje(T("stickgain"), "pad_stick_gain", 25, 200);
    Porcentaje(T("triggerdz"), "pad_trigger_deadzone", 0, 50);
    Porcentaje(T("triggergain"), "pad_trigger_gain", 25, 200);
    Nota(T("ctl.mando_nota"));
  }
  DibujarMapaTeclado();
  DibujarMapaMando();
  DibujarVolante();
}

void Lanzador::DibujarAudio() {
  Seccion t(T("audio.titulo"));
  BoolCvar(T("audio.silenciar"), "audio_mute");
  Porcentaje(T("volumen"), "audio_volume", 0, 100);
  static std::vector<std::string> salidas;
  static double proxima = -1;
  if (ImGui::GetTime() >= proxima) {
    proxima = ImGui::GetTime() + 3;
    salidas.clear();
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
      int n = 0;
      auto* ids = SDL_GetAudioPlaybackDevices(&n);
      for (int i = 0; ids && i < n; ++i)
        if (const char* nombre = SDL_GetAudioDeviceName(ids[i])) salidas.emplace_back(nombre);
      SDL_free(ids);
      SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
  }
  Dispositivos(T("salida"), "audio_output", salidas, 0, true);
  Nota(T("audio.nota"));
}

void Lanzador::DibujarPartidas() {
  if (!partidas_leidas_) {
    partidas_ = partidas::Listar();
    partidas_leidas_ = true;
  }
  // Tras cada accion se vuelve a leer la lista, y el resultado queda escrito abajo.
  auto hecho = [this](const std::string& error) {
    mensaje_partidas_ = error.empty() ? T("part.ok") : error;
    partidas_leidas_ = false;
    borrar_ = -1;
  };
  {
    Seccion t(T("part.titulo"));
    if (partidas_.empty()) TextoColor(kNota, T("part.ninguna"));
    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 tam(S(150), S(36));
    for (size_t i = 0; i < partidas_.size(); ++i) {
      const auto& p = partidas_[i];
      ImGui::PushID(int(i));
      // Each row from the one above: name, then the date and size line (or the delete question), then the buttons,
      // so nothing overlaps whatever the font size.
      const ImVec2 a = ImGui::GetCursorScreenPos();
      const float y_nombre = a.y + S(14);
      const float y_datos = y_nombre + S(18) * 1.3f + S(4);
      const float y = y_datos + S(14) * 1.3f + S(12);
      const float alto = y + tam.y + S(12) - a.y;
      dl->AddRectFilled(a, ImVec2(a.x + g_interior, a.y + alto), kCampo, S(4));
      dl->AddRect(a, ImVec2(a.x + g_interior, a.y + alto), kBorde, S(4));
      dl->AddCircleFilled({a.x + S(30), a.y + S(30)}, S(6), kListo);
      Fuente(true, 18);
      dl->AddText(ImVec2(a.x + S(58), y_nombre), kTexto, p.perfil.c_str());
      ImGui::PopFont();
      const std::string datos =
          std::string(T("part.fecha")) + ": " + p.fecha + "   ·   " + T("part.tam") + ": " + Tamano(p.bytes);
      Fuente(false, 14);
      if (borrar_ == int(i)) {
        dl->AddText(ImVec2(a.x + S(58), y_datos), kAviso, T("part.confirmar"));
      } else {
        dl->AddText(ImVec2(a.x + S(58), y_datos), kSuave, datos.c_str());
      }
      ImGui::PopFont();
      float x = a.x + S(58);
      auto boton = [&](const char* texto, const char* id, bool primario, bool activo = true) {
        ImGui::SetCursorScreenPos(ImVec2(x, y));
        x += tam.x + S(8);
        return Boton(ConId(texto, id).c_str(), primario, tam, activo);
      };
      if (borrar_ == int(i)) {
        if (boton(T("btn.confirmar"), "si", true)) hecho(partidas::Borrar(p));
        if (boton(T("btn.cancelar"), "no", false)) borrar_ = -1;
      } else {
        if (boton(T("btn.exportar"), "exp", false)) {
          const auto destino = sistema::ElegirCarpeta(rex::filesystem::GetExecutableFolder());
          if (!destino.empty()) hecho(partidas::Exportar(p, destino));
        }
        if (boton(T("btn.restaurar"), "rest", false, p.hay_anterior)) hecho(partidas::RestaurarAnterior(p));
        if (boton(T("btn.borrar"), "borrar", false)) borrar_ = int(i);
      }
      ImGui::SetCursorScreenPos(ImVec2(a.x, a.y + alto + S(10)));
      ImGui::Dummy(ImVec2(0, 0));
      ImGui::PopID();
      if (!partidas_leidas_) break;  // la lista cambio: se redibuja el proximo fotograma
    }
    Separador();
    if (Boton(ConId(T("btn.importar"), "importar").c_str(), true, ImVec2(S(220), S(42)))) {
      const auto origen = sistema::ElegirCarpeta(rex::filesystem::GetExecutableFolder());
      if (!origen.empty()) hecho(partidas::Importar(origen));
    }
    ImGui::SameLine(0, S(10));
    if (Boton(ConId(T("btn.guardados"), "carpeta_saves").c_str(), false, ImVec2(S(220), S(42))))
      sistema::Abrir(rex::path_to_utf8(rex::filesystem::GetExecutableFolder() / "saves"));
    ImGui::SameLine(0, S(10));
    if (Boton(ConId(T("btn.recargar"), "recargar_p").c_str(), false, ImVec2(S(140), S(42)))) partidas_leidas_ = false;
    if (!mensaje_partidas_.empty()) TextoColor(kSuave, mensaje_partidas_.c_str());
    Separador();
    Nota(T("part.nota"));
  }
}

void Lanzador::DibujarLogros() {
  const auto copia = CarpetaJuego();
  const int id_idioma = idioma::Actual();
  const std::string clave_actual = rex::path_to_utf8(copia) + "|" + std::to_string(id_idioma);

  if (!logros_leidos_ || logros_clave_ != clave_actual) {
    logros_leidos_ = true;
    logros_clave_ = clave_actual;
    iconos_logros_.clear();
    logros_ = copia.empty() ? logros::Resumen{} : logros::Cargar(copia, id_idioma);
  }

  Seccion t(T("log.titulo"));

  if (copia.empty()) {
    TextoColor(kNota, T("log.sin_juego"));
    Separador();
    if (Boton(ConId(T("btn.ir_inicio"), "ir_inicio").c_str(), true, ImVec2(S(200), S(40)))) pagina_ = kInicio;
    return;
  }

  if (!logros_.leido_ok) {
    TextoColor(kAviso, T("log.error"));
    Separador();
    if (Boton(ConId(T("btn.recargar"), "recargar_log_err").c_str(), false, ImVec2(S(150), S(40))))
      logros_leidos_ = false;
    return;
  }

  const int total = int(logros_.logros.size());
  if (total == 0) {
    TextoColor(kNota, T("log.ninguno"));
    return;
  }

  ImDrawList* dl = ImGui::GetWindowDrawList();

  // Tarjeta de resumen: contador, Gamerscore, porcentaje y barra de progreso.
  {
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float alto = S(86);
    dl->AddRectFilled(a, ImVec2(a.x + g_interior, a.y + alto), kTarjeta, S(6));
    dl->AddRect(a, ImVec2(a.x + g_interior, a.y + alto), kBorde, S(6));

    const float pad = S(18);
    const int pct = (logros_.desbloqueados * 100) / total;
    const std::string resumen_txt = std::to_string(logros_.desbloqueados) + " / " + std::to_string(total) + " " +
                                    T("log.desbloqueados") + "  (" + std::to_string(pct) + "%)";
    const std::string gs_txt =
        std::to_string(logros_.gamerscore_ganado) + " G / " + std::to_string(logros_.gamerscore_total) + " G";

    Fuente(true, 18.5f);
    dl->AddText(ImVec2(a.x + pad, a.y + S(16)), kTexto, resumen_txt.c_str());
    const float gs_w = ImGui::CalcTextSize(gs_txt.c_str()).x;
    dl->AddText(ImVec2(a.x + g_interior - pad - gs_w, a.y + S(16)), kResalte, gs_txt.c_str());
    ImGui::PopFont();

    const float barra_x = a.x + pad;
    const float barra_y = a.y + S(54);
    const float barra_w = g_interior - pad * 2.0f;
    const float barra_h = S(10);
    dl->AddRectFilled(ImVec2(barra_x, barra_y), ImVec2(barra_x + barra_w, barra_y + barra_h), kCampo, S(5));
    if (logros_.desbloqueados > 0) {
      const float fill_w = std::max(S(10), barra_w * float(logros_.desbloqueados) / float(total));
      dl->AddRectFilled(ImVec2(barra_x, barra_y), ImVec2(barra_x + fill_w, barra_y + barra_h), kResalte, S(5));
    }

    ImGui::Dummy(ImVec2(g_interior, alto));
    ImGui::Dummy(ImVec2(0, S(6)));
  }

  // Barra de filtros y acciones rapidas.
  {
    const int pendientes = total - logros_.desbloqueados;
    const std::string f_todos = std::string(T("log.filtro_todos")) + " (" + std::to_string(total) + ")";
    const std::string f_ok =
        std::string(T("log.filtro_conseguidos")) + " (" + std::to_string(logros_.desbloqueados) + ")";
    const std::string f_pend = std::string(T("log.filtro_pendientes")) + " (" + std::to_string(pendientes) + ")";
    const std::vector<const char*> ops = {f_todos.c_str(), f_ok.c_str(), f_pend.c_str()};
    const float ancho_botones = S(130) + S(10) + S(200) + S(14);
    const float ancho_filtro = std::max(S(260), g_interior - ancho_botones);
    Segmentado("filtro_logros", ops, &filtro_logros_, ancho_filtro);
    ImGui::SameLine(0, S(14));
    if (Boton(ConId(T("btn.recargar"), "recargar_logros").c_str(), false, ImVec2(S(130), S(36)))) {
      logros_leidos_ = false;
    }
    ImGui::SameLine(0, S(10));
    if (Boton(ConId(T("log.carpeta"), "carpeta_logros").c_str(), false, ImVec2(S(200), S(36)))) {
      const auto dir = logros::CarpetaProgreso();
      std::error_code ec;
      std::filesystem::create_directories(dir, ec);
      if (!ec) sistema::Abrir(rex::path_to_utf8(dir));
    }
    ImGui::Dummy(ImVec2(0, S(6)));
  }

  auto* inmediato = imgui_drawer() ? imgui_drawer()->immediate_drawer() : nullptr;
  auto obtener_icono = [&](const logros::Logro& l) -> rex::ui::ImmediateTexture* {
    if (!inmediato || l.icono_bytes.empty()) return nullptr;
    const uint32_t clave = l.image_id != 0 ? l.image_id : l.id;
    auto it = iconos_logros_.find(clave);
    if (it != iconos_logros_.end()) return it->second.get();
    int w = 0, h = 0;
    const auto rgba = rex::ui::DecodeImageRGBA(l.icono_bytes.data(), l.icono_bytes.size(), w, h);
    std::unique_ptr<rex::ui::ImmediateTexture> tex;
    if (!rgba.empty() && w > 0 && h > 0) {
      tex = inmediato->CreateTexture(uint32_t(w), uint32_t(h), rex::ui::ImmediateTextureFilter::kLinear, false,
                                     rgba.data());
    }
    auto* raw = tex.get();
    iconos_logros_.emplace(clave, std::move(tex));
    return raw;
  };

  int mostrados = 0;
  for (const auto& l : logros_.logros) {
    if (filtro_logros_ == 1 && !l.desbloqueado) continue;
    if (filtro_logros_ == 2 && l.desbloqueado) continue;
    ++mostrados;

    ImGui::PushID(int(l.id));
    const std::string& desc =
        l.desbloqueado ? l.descripcion : (!l.descripcion_pendiente.empty() ? l.descripcion_pendiente : l.descripcion);
    const std::string gs_txt = std::to_string(l.gamerscore) + " G";
    const char* estado_txt = T(l.desbloqueado ? "log.estado_conseguido" : "log.estado_pendiente");
    const std::string fecha_txt =
        (l.desbloqueado && !l.fecha.empty()) ? (std::string(T("log.desbloqueado_el")) + " " + l.fecha) : "";

    const float pad = S(12);
    const float icono_tam = S(56);
    const float izq_texto = pad + S(6) + icono_tam + S(14);
    const float ancho_texto = std::max(S(140), g_interior - izq_texto - pad);

    Fuente(true, 14.5f);
    const ImVec2 gs_sz = ImGui::CalcTextSize(gs_txt.c_str());
    const ImVec2 est_sz = ImGui::CalcTextSize(estado_txt);
    ImGui::PopFont();
    const float pill_gs_w = gs_sz.x + S(18);
    const float pill_est_w = est_sz.x + S(18);
    const float pill_h = std::max(gs_sz.y, est_sz.y) + S(8);
    const float ancho_badges = pill_gs_w + S(8) + pill_est_w + S(12);
    const float ancho_titulo = std::max(S(100), ancho_texto - ancho_badges);

    Fuente(true, 16.5f);
    const float alto_titulo = std::max(pill_h, ImGui::CalcTextSize(l.titulo.c_str(), nullptr, false, ancho_titulo).y);
    ImGui::PopFont();

    Fuente(false, 14.5f);
    const float alto_desc =
        desc.empty() ? 0.0f : ImGui::CalcTextSize(desc.c_str(), nullptr, false, ancho_texto).y;
    ImGui::PopFont();

    float alto_fecha = 0.0f;
    if (!fecha_txt.empty()) {
      Fuente(false, 13.0f);
      alto_fecha = ImGui::CalcTextSize(fecha_txt.c_str()).y;
      ImGui::PopFont();
    }

    const float alto_texto =
        alto_titulo + (alto_desc > 0.0f ? S(4) + alto_desc : 0.0f) + (alto_fecha > 0.0f ? S(4) + alto_fecha : 0.0f);
    const float alto = std::max(icono_tam, alto_texto) + pad * 2.0f;

    const ImVec2 a = ImGui::GetCursorScreenPos();
    const ImVec2 b(a.x + g_interior, a.y + alto);
    dl->AddRectFilled(a, b, l.desbloqueado ? kTarjeta : kCampo, S(6));
    dl->AddRect(a, b, l.desbloqueado ? IM_COL32(99, 229, 198, 110) : kBorde, S(6));
    // Franja lateral de estado
    dl->AddRectFilled(a, ImVec2(a.x + S(4), b.y), l.desbloqueado ? kListo : kBordeCampo, S(6),
                      ImDrawFlags_RoundCornersLeft);

    // Icono del logro
    const ImVec2 ic_a(a.x + pad + S(6), a.y + (alto - icono_tam) * 0.5f);
    const ImVec2 ic_b(ic_a.x + icono_tam, ic_a.y + icono_tam);
    dl->AddRectFilled(ic_a, ic_b, kBarra, S(6));
    if (auto* tex = obtener_icono(l)) {
      const ImU32 tinte = l.desbloqueado ? IM_COL32(255, 255, 255, 255) : IM_COL32(150, 160, 175, 115);
      dl->AddImageRounded(reinterpret_cast<ImTextureID>(tex), ic_a, ic_b, {0, 0}, {1, 1}, tinte, S(6));
    } else {
      Fuente(true, 15.0f);
      const ImVec2 sz = ImGui::CalcTextSize(gs_txt.c_str());
      dl->AddText(ImVec2(ic_a.x + (icono_tam - sz.x) * 0.5f, ic_a.y + (icono_tam - sz.y) * 0.5f),
                  l.desbloqueado ? kResalte : kNota, gs_txt.c_str());
      ImGui::PopFont();
    }
    dl->AddRect(ic_a, ic_b, l.desbloqueado ? IM_COL32(255, 164, 83, 140) : kBorde, S(6));

    // Titulo y badges a la derecha
    const float tx = a.x + izq_texto;
    float ty = a.y + pad;

    Fuente(true, 16.5f);
    dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, ty + S(2)), l.desbloqueado ? kTexto : kSuave,
                l.titulo.c_str(), nullptr, ancho_titulo);
    ImGui::PopFont();

    // Badge de Gamerscore (extremo derecho)
    const ImVec2 gs_a(b.x - pad - pill_gs_w, ty);
    const ImVec2 gs_b(b.x - pad, ty + pill_h);
    dl->AddRectFilled(gs_a, gs_b, l.desbloqueado ? IM_COL32(255, 164, 83, 38) : kBarra, S(4));
    dl->AddRect(gs_a, gs_b, l.desbloqueado ? IM_COL32(255, 164, 83, 140) : kBorde, S(4));
    Fuente(true, 14.5f);
    dl->AddText(ImVec2(gs_a.x + (pill_gs_w - gs_sz.x) * 0.5f, gs_a.y + (pill_h - gs_sz.y) * 0.5f),
                l.desbloqueado ? kResalte : kNota, gs_txt.c_str());

    // Badge de estado (a la izquierda del Gamerscore)
    const ImVec2 est_a(gs_a.x - S(8) - pill_est_w, ty);
    const ImVec2 est_b(gs_a.x - S(8), ty + pill_h);
    dl->AddRectFilled(est_a, est_b, l.desbloqueado ? IM_COL32(99, 229, 198, 34) : kBarra, S(4));
    dl->AddRect(est_a, est_b, l.desbloqueado ? IM_COL32(99, 229, 198, 120) : kBorde, S(4));
    dl->AddText(ImVec2(est_a.x + (pill_est_w - est_sz.x) * 0.5f, est_a.y + (pill_h - est_sz.y) * 0.5f),
                l.desbloqueado ? kListo : kNota, estado_txt);
    ImGui::PopFont();

    ty += alto_titulo;
    if (alto_desc > 0.0f) {
      ty += S(4);
      Fuente(false, 14.5f);
      dl->AddText(ImGui::GetFont(), ImGui::GetFontSize(), ImVec2(tx, ty), l.desbloqueado ? kSuave : kNota, desc.c_str(),
                  nullptr, ancho_texto);
      ImGui::PopFont();
      ty += alto_desc;
    }
    if (alto_fecha > 0.0f) {
      ty += S(4);
      Fuente(false, 13.0f);
      dl->AddText(ImVec2(tx, ty), kListo, fecha_txt.c_str());
      ImGui::PopFont();
    }

    ImGui::Dummy(ImVec2(g_interior, alto));
    ImGui::Dummy(ImVec2(0, S(6)));
    ImGui::PopID();
  }

  if (mostrados == 0) {
    TextoColor(kNota, T("log.sin_resultados"));
  }

  Separador();
  Nota(T("log.nota"));
}

void Lanzador::DibujarTrucos() {
  int errores = 0;
  static std::vector<trucos::Truco> lista;
  static bool leidos = false;
  static int errores_leidos = 0;
  if (!leidos) {
    lista = trucos::Cargar(&errores_leidos);
    leidos = true;
  }
  errores = errores_leidos;
  Seccion t(T("tr.titulo"));
  if (EdicionJuego() == "eu") {
    ComboCvar("PAL Europe  /  AI driver", "nfsmw_eu_assist",
              {{"@val.apagado", "off"}, {"AI for 10 seconds", "start"}, {"AI for the race", "race"}});
    Nota("The AI takes control 12 seconds after entering a race. Start assist gives control back after 10 seconds.");
  }
  if (lista.empty()) Nota(T("tr.ninguno"));
  for (const auto& truco : lista) {
    bool activo = trucos::Activo(truco.nombre);
    if (Interruptor(truco.nombre.c_str(), truco.nombre.c_str(), &activo)) trucos::Activar(truco.nombre, activo);
    if (!truco.nota.empty()) Nota(truco.nota.c_str());
  }
  if (errores > 0) {
    const std::string texto = std::string(T("tr.errores")) + ": " + std::to_string(errores);
    TextoColor(kAviso, texto.c_str());
  }
  Separador();
  if (Boton(ConId(T("btn.editar"), "editar").c_str(), false, ImVec2(S(260), S(42))))
    sistema::Abrir(rex::path_to_utf8(trucos::RutaFichero()));
  ImGui::SameLine(0, S(10));
  if (Boton(ConId(T("btn.recargar"), "recargar_t").c_str(), false, ImVec2(S(140), S(42)))) leidos = false;
  Separador();
  Nota(T("tr.nota"));
}

void Lanzador::DibujarConfig() {
  {
    Seccion t(T("cfg.idioma"));
    const float ancho = Fila(T("cfg.idioma"));
    std::string actual = Cv("nfsmw_idioma");
    if (actual.empty()) actual = "en";
    static constexpr const char* kCodigos[idioma::kNumIdiomas] = {"es", "en", "pt", "de", "it", "fr"};
    const char* mostrado = T("cfg.idioma_auto");
    for (int i = 0; i < idioma::kNumIdiomas; ++i)
      if (actual == kCodigos[i]) mostrado = idioma::Nombre(i);
    ImGui::SetNextItemWidth(ancho);
    if (ImGui::BeginCombo("##idioma", mostrado)) {
      if (ImGui::Selectable(T("cfg.idioma_auto"), actual == "system")) idioma::Elegir(-1);
      for (int i = 0; i < idioma::kNumIdiomas; ++i)
        if (ImGui::Selectable(idioma::Nombre(i), mostrado == idioma::Nombre(i))) idioma::Elegir(i);
      ImGui::EndCombo();
    }
  }
  {
    Seccion t(T("cfg.inicio"));
    BoolCvar(T("mods"), "nfsmw_mods");
    if (Boton("Open mods folder", false, {S(225), S(38)})) {
      const auto root = rex::filesystem::GetExecutableFolder() / "mods";
      std::error_code ec;
      std::filesystem::create_directories(root, ec);
      if (!ec) sistema::Abrir(rex::path_to_utf8(root));
    }
    BoolCvar(T("cfg.lanzador"), "nfsmw_lanzador");
    Nota(T("cfg.lanzador_nota"));
  }
  {
    Seccion t(T("cfg.shaders"));
    const bool puede = shaders::PuedeGenerar() && !EdicionJuego().empty();
    if (Boton(ConId(T("btn.regenerar"), "regenerar").c_str(), false, ImVec2(S(260), S(42)), puede)) {
      jugar_al_terminar_ = false;
      ArrancarTarea(Tarea::kShaders);
    }
    Nota(T("cfg.shaders_nota"));
  }
  {
    Seccion t(T("cfg.recuperacion"));
    if (Boton(ConId(T("btn.modo_seguro"), "modo_seguro").c_str(), false, ImVec2(S(280), S(42)))) {
      perfiles::AplicarModoSeguro();
      if (callbacks_.guardar) callbacks_.guardar();
    }
    ImGui::SameLine(0, S(10));
    if (Boton(ConId(T("btn.restaurar_ajustes"), "restaurar_ajustes").c_str(), false, ImVec2(S(220), S(42)))) {
      perfiles::AplicarPredeterminadosPC();
      ActualizarMonitorDetectado();
      if (callbacks_.guardar) callbacks_.guardar();
    }
    Nota(T("cfg.modo_seguro_nota"));
  }
  {
    Seccion t(T("cfg.carpetas"));
    const auto exe = rex::filesystem::GetExecutableFolder();
    if (Boton(ConId(T("btn.logs"), "logs").c_str(), false, ImVec2(S(230), S(42))))
      sistema::Abrir(rex::path_to_utf8(exe / "logs"));
    ImGui::SameLine(0, S(10));
    if (Boton(ConId(T("btn.guardados"), "saves").c_str(), false, ImVec2(S(230), S(42))))
      sistema::Abrir(rex::path_to_utf8(exe / "saves"));
  }
}

void Lanzador::DibujarAcerca() {
  Seccion t("Most Wanted ReLifted");
  ImGui::PushTextWrapPos(ImGui::GetCursorPosX() + g_interior);
  ImGui::PushStyleColor(ImGuiCol_Text, C(kSuave));
  ImGui::TextWrapped("%s", T("acerca.texto"));
  ImGui::Dummy(ImVec2(0, S(4)));
  ImGui::TextWrapped("%s", T("acerca.base"));
  ImGui::PopStyleColor();
  ImGui::PopTextWrapPos();
  Separador();
  Fila(T("acerca.version"));
  TextoColor(kTexto, actualizacion::VersionActual());
  Separador();
  Nota(T("acerca.legal"));
}

// Shader generation progress.
void Lanzador::DibujarTarea() {
  const ImVec2 pantalla = ImGui::GetIO().DisplaySize;
  const float ancho = std::min(S(640), pantalla.x - S(40)), alto = S(260);
  const ImVec2 p((pantalla.x - ancho) * 0.5f, (pantalla.y - alto) * 0.5f);
  ImDrawList* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(p, ImVec2(p.x + ancho, p.y + alto), kTarjeta, S(6));
  dl->AddRect(p, ImVec2(p.x + ancho, p.y + alto), kBorde, S(6));

  const float x = p.x + S(28);
  Fuente(true, 24);
  dl->AddText(ImVec2(x, p.y + S(26)), kTexto, T("shaders.titulo"));
  ImGui::PopFont();
  Fuente(false, 15);
  dl->PushClipRect(ImVec2(x, p.y), ImVec2(p.x + ancho - S(28), p.y + alto), true);
  dl->AddText(ImVec2(x, p.y + S(64)), kNota, T("shaders.nota"));
  dl->PopClipRect();
  ImGui::PopFont();

  const int hechos = hechos_, total = total_;
  const float barra_w = ancho - S(56), y = p.y + S(112);
  dl->AddRectFilled(ImVec2(x, y), ImVec2(x + barra_w, y + S(8)), kCampo, S(4));
  if (total > 0)
    dl->AddRectFilled(ImVec2(x, y), ImVec2(x + std::max(S(8), barra_w * hechos / total), y + S(8)), kResalte, S(4));

  std::string detalle;
  {
    static constexpr const char* kFases[] = {"fase.imagen", "fase.buscar", "fase.traducir", "fase.compilar",
                                             "fase.empaquetar"};
    detalle = T(kFases[std::clamp(fase_.load(), 0, 4)]);
    if (total > 1) detalle += "   " + std::to_string(hechos) + " / " + std::to_string(total);
  }
  Fuente(false, 14);
  dl->PushClipRect(ImVec2(x, y), ImVec2(x + barra_w, y + S(60)), true);
  dl->AddText(ImVec2(x, y + S(22)), kSuave, detalle.c_str());
  dl->PopClipRect();
  ImGui::PopFont();

  ImGui::SetCursorScreenPos(ImVec2(p.x + ancho - S(28) - S(140), p.y + alto - S(26) - S(44)));
  if (Boton(ConId(T("btn.cancelar"), "cancelar").c_str(), false, ImVec2(S(140), S(44)))) cancelar_ = true;
}

void ControlsOverlay::OnDraw(ImGuiIO& io) {
  g_escala = std::clamp(io.DisplaySize.y / 900.f, .75f, 1.5f);
  const bool en_menu = rex::input::mnk::GetInputContext() == rex::input::mnk::InputContext::kMenu;
  const bool teclas_menu = en_menu && Cv("mnk_context_menu_keys") == "true";

  auto tecla_de = [&](const char* cvar, const char* defecto, const char* reemplazo_menu) -> std::string {
    const std::string v = Cv(cvar);
    if (teclas_menu && reemplazo_menu != nullptr && v == defecto) {
      return Legible(reemplazo_menu);
    }
    return Legible(v);
  };

  ImGui::SetNextWindowPos({io.DisplaySize.x - S(14), S(14)}, ImGuiCond_FirstUseEver, {1.0f, 0.0f});
  ImGui::SetNextWindowBgAlpha(0.84f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, S(6));
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(S(12), S(8)));
  ImGui::PushStyleColor(ImGuiCol_TitleBg, kCampo);
  ImGui::PushStyleColor(ImGuiCol_TitleBgActive, kHover);
  ImGui::PushStyleColor(ImGuiCol_Border, kBorde);
  ImGui::PushStyleColor(ImGuiCol_WindowBg, kFondo);
  ImGui::PushStyleColor(ImGuiCol_Text, kTexto);

  const std::string titulo = std::string(T(en_menu ? "ov.titulo_menu" : "ov.titulo_carrera")) + "###nfsmw_controles";
  const ImGuiWindowFlags flags = ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse |
                                 ImGuiWindowFlags_NoNavInputs | ImGuiWindowFlags_NoFocusOnAppearing |
                                 ImGuiWindowFlags_NoResize;
  if (ImGui::Begin(titulo.c_str(), nullptr, flags)) {
    Fuente(false, 15.0f);
    constexpr ImU32 kBtnA = IM_COL32(110, 224, 128, 255);
    constexpr ImU32 kBtnB = IM_COL32(255, 118, 118, 255);
    constexpr ImU32 kBtnX = IM_COL32(106, 182, 255, 255);
    constexpr ImU32 kBtnY = IM_COL32(255, 218, 96, 255);

    if (ImGui::BeginTable("##controles_tabla", 3, ImGuiTableFlags_SizingFixedFit | ImGuiTableFlags_PadOuterX)) {
      ImGui::TableSetupColumn("btn", ImGuiTableColumnFlags_WidthFixed, S(64));
      ImGui::TableSetupColumn("pc", ImGuiTableColumnFlags_WidthFixed, S(148));
      ImGui::TableSetupColumn("acc", ImGuiTableColumnFlags_WidthFixed);

      auto fila = [&](const char* boton, ImU32 color_btn, const std::string& pc, const char* accion) {
        ImGui::TableNextRow();
        ImGui::TableSetColumnIndex(0);
        Fuente(true, 15.0f);
        TextoColor(color_btn, boton);
        ImGui::PopFont();
        ImGui::TableSetColumnIndex(1);
        Fuente(true, 15.0f);
        TextoColor(kResalte, pc.c_str());
        ImGui::PopFont();
        ImGui::TableSetColumnIndex(2);
        TextoColor(kSuave, accion);
      };

      const std::string lb_rb = Legible(Cv("keybind_left_shoulder")) + " / " + Legible(Cv("keybind_right_shoulder"));
      if (en_menu) {
        fila(T("ov.stick"), kSuave, "WASD / " + std::string(T("k.flechas")), T("ov.navegar"));
        fila("A", kBtnA, tecla_de("keybind_a", "Space,Return", "Return"), T("ov.aceptar"));
        fila("B", kBtnB, tecla_de("keybind_b", "Shift", "Escape"), T("ov.volver"));
        fila("X", kBtnX, tecla_de("keybind_x", "Control,Backspace", "Backspace"), T("ov.accion_menu"));
        fila("Y", kBtnY, Legible(Cv("keybind_y")), T("ov.opciones"));
        fila("LB / RB", kSuave, lb_rb, T("ov.pestanas"));
        if (!teclas_menu || Cv("keybind_start") != "Escape") {
          fila("Start", kSuave, Legible(Cv("keybind_start")), T("ov.pausa"));
        }
      } else {
        fila("RT", kSuave, Legible(Cv("keybind_right_trigger")), T("ov.acelerar"));
        fila("LT", kSuave, Legible(Cv("keybind_left_trigger")), T("ov.frenar"));
        fila(T("ov.stick"), kSuave,
             Legible(Cv("keybind_lstick_left")) + " · " + Legible(Cv("keybind_lstick_right")), T("ov.girar"));
        fila("A", kBtnA, Legible(Cv("keybind_a")), T("ov.freno_mano"));
        fila("B", kBtnB, Legible(Cv("keybind_b")), T("ov.nitro"));
        fila("X", kBtnX, Legible(Cv("keybind_x")), T("ov.ralenti"));
        fila("Y", kBtnY, Legible(Cv("keybind_y")), T("ov.mirar_atras"));
        fila("LB / RB", kSuave, lb_rb, T("ov.marcha_camara"));
        fila("Start", kSuave, Legible(Cv("keybind_start")), T("ov.pausa"));
        fila("Back", kSuave, Legible(Cv("keybind_back")), T("ov.resetear"));
        const std::string cruceta = Legible(Cv("keybind_dpad_up")) + " / " + Legible(Cv("keybind_dpad_down")) +
                                    " / " + Legible(Cv("keybind_dpad_left")) + " / " +
                                    Legible(Cv("keybind_dpad_right"));
        fila(T("ov.dpad"), kSuave, cruceta, T("ov.cruceta"));
      }
      ImGui::EndTable();
    }
    ImGui::PopFont();
  }
  ImGui::End();
  ImGui::PopStyleColor(5);
  ImGui::PopStyleVar(2);
}

}  // namespace nfsmw::lanzador
