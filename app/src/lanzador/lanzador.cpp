// nfsmw - utilidades en ejecucion y overlays dentro del juego (ver lanzador.h).

#include "lanzador.h"

#include "idioma.h"
#include "../renderer/display.h"

#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/input/mnk/mnk_input_driver.h>

#include <imgui.h>
#include <SDL3/SDL.h>

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

REXCVAR_DEFINE_STRING(nfsmw_juego, "", "Interfaz",
                      "Copia del juego configurada desde ReLifted Launcher: una .iso o una carpeta con default.xex");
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
constexpr ImU32 kBorde = IM_COL32(45, 59, 78, 255);
constexpr ImU32 kCampo = IM_COL32(32, 43, 60, 255);
constexpr ImU32 kBordeCampo = IM_COL32(70, 87, 107, 255);
constexpr ImU32 kHover = IM_COL32(53, 70, 94, 255);
constexpr ImU32 kTexto = IM_COL32(244, 247, 251, 255);
constexpr ImU32 kSuave = IM_COL32(200, 214, 230, 255);
constexpr ImU32 kResalte = IM_COL32(255, 164, 83, 255);
constexpr ImU32 kResalteHover = IM_COL32(255, 199, 133, 255);
constexpr ImU32 kSobreResalte = kFondo;

ImFont* g_normal = nullptr;
ImFont* g_negrita = nullptr;
float g_escala = 1.0f;
float g_interior = 400.0f;

float S(float v) { return v * g_escala; }
ImVec4 C(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

void Fuente(bool negrita, float px) {
  ImGui::PushFont(negrita && g_negrita ? g_negrita : g_normal, S(px));
}

const char* Et(const char* s) { return s[0] == '@' ? T(s + 1) : s; }

std::string Cv(const char* nombre) { return rex::cvar::GetFlagByName(nombre); }
void PonerCv(const char* nombre, const std::string& valor) {
  if (rex::cvar::GetFlagInfo(nombre) == nullptr) return;
  rex::cvar::testing::ScopedLifecycleOverride permitir;
  rex::cvar::SetFlagByName(nombre, valor);
}

std::filesystem::path DesdeUtf8(const std::string& s) {
  return std::u8string(s.begin(), s.end());
}

void TextoColor(ImU32 color, const char* texto) {
  ImGui::PushStyleColor(ImGuiCol_Text, C(color));
  ImGui::TextUnformatted(texto);
  ImGui::PopStyleColor();
}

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

struct Opcion {
  const char* etiqueta;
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

void Porcentaje(const char* etiqueta, const char* nombre, int min, int max) {
  int valor = std::atoi(Cv(nombre).c_str());
  ImGui::SetNextItemWidth(Fila(etiqueta));
  ImGui::PushID(nombre);
  if (ImGui::SliderInt("##valor", &valor, min, max, "%d%%", ImGuiSliderFlags_AlwaysClamp))
    PonerCv(nombre, std::to_string(valor));
  ImGui::PopID();
}

void ColorPersonalizado() {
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

void ColorSettings() {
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

}  // namespace

void CargarFuentes(ImFontAtlas* atlas) {
  const char* windir = std::getenv("WINDIR");
  const std::filesystem::path fuentes = std::filesystem::path(windir ? windir : "C:\\Windows") / "Fonts";
  const auto normal = fuentes / "segoeui.ttf";
  const auto negrita = fuentes / "segoeuib.ttf";
  std::error_code ec;
  if (std::filesystem::is_regular_file(normal, ec)) {
    g_normal = atlas->AddFontFromFileTTF(rex::path_to_utf8(normal).c_str(), 18.0f);
    if (std::filesystem::is_regular_file(negrita, ec))
      g_negrita = atlas->AddFontFromFileTTF(rex::path_to_utf8(negrita).c_str(), 18.0f);
  }
}

void ActualizarMonitorDetectado() {
  const auto mon = ConsultarMonitor(std::atoi(Cv("monitor").c_str()));
  nfsmw::renderer::display::SetMonitorSize(mon.ancho, mon.alto);
}

std::filesystem::path CarpetaGuardada(const std::filesystem::path& por_defecto) {
  const std::string guardado = REXCVAR_GET(nfsmw_juego);
  if (guardado.empty()) return por_defecto;
  return DesdeUtf8(guardado);
}

void LiveSettings::OnDraw(ImGuiIO& io) {
  g_escala = std::clamp(io.DisplaySize.y / 900.f, .75f, 1.6f);
  ImGui::SetNextWindowPos({io.DisplaySize.x - S(18), S(18)}, ImGuiCond_Appearing, {1, 0});
  const float alto = Cv("nfsmw_posproceso") == "personalizado" ? 960.f : 720.f;
  ImGui::SetNextWindowSize({std::min(S(680), io.DisplaySize.x * .95f), std::min(S(alto), io.DisplaySize.y * .92f)});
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
    SegCvar(T("graf.escalado"), "nfsmw_escalado", {{"Bilinear", "bilinear"}, {"AMD CAS", "cas"}, {"FSR 1", "fsr"}});
    SegCvar(T("graf.fsr"), "nfsmw_rcas",
            {{"@val.apagado", "apagado"}, {"@val.baja", "bajo"}, {"@val.media", "medio"}, {"@val.alta", "alto"}});
    SegCvar(T("graf.backend"), "nfsmw_backend_grafico",
            {{"Vulkan 1.1", "vulkan"}, {"Direct3D 12", "d3d12"}});
    BoolCvar(T("graf.hdr"), "nfsmw_hdr");
    if (Cv("nfsmw_hdr") == "true") {
      int pw = std::atoi(Cv("nfsmw_hdr_paper_white").c_str());
      ImGui::SetNextItemWidth(Fila(T("graf.hdr_paper")));
      if (ImGui::SliderInt("##hdr_pw", &pw, 80, 500, "%d nits", ImGuiSliderFlags_AlwaysClamp))
        PonerCv("nfsmw_hdr_paper_white", std::to_string(pw));
      int peak = std::atoi(Cv("nfsmw_hdr_peak_nits").c_str());
      ImGui::SetNextItemWidth(Fila(T("graf.hdr_peak")));
      if (ImGui::SliderInt("##hdr_peak", &peak, 400, 4000, "%d nits", ImGuiSliderFlags_AlwaysClamp))
        PonerCv("nfsmw_hdr_peak_nits", std::to_string(peak));
    }
    ImGui::Separator();
    ColorSettings();
    ImGui::Separator();
    BoolCvar(T("extras.black_edition"), "nfsmw_black_edition");
    BoolCvar(T("extras.policia_qr"), "nfsmw_policia_carrera_rapida");
    SegCvar(T("extras.jugador2"), "nfsmw_jugador2",
            {{"@extras.j2_auto", "auto"}, {"@extras.j2_mando1", "mando1"}});
    BoolCvar(T("extras.lan"), "nfsmw_lan");
    BoolCvar(T("extras.plugins"), "nfsmw_plugins");
    ImGui::Separator();
    if (Boton("Save settings", true, {S(180), S(38)})) rex::cvar::SaveConfig(config_);
    ImGui::PopFont();
  }
  ImGui::End();
  ImGui::PopStyleColor(13);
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
