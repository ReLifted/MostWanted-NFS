// nfsmw - utilidades en ejecucion y overlays dentro del juego (F2 / F4).
//
// El lanzador grafico previo dentro del juego fue reemplazado por el
// ReLifted Launcher compartido. Aqui permanecen solo las fuentes, deteccion
// de monitor, ruta de la copia guardada y los overlays en vivo durante la
// partida.

#pragma once

#include <rex/ui/imgui_dialog.h>

#include <filesystem>

struct ImFontAtlas;

namespace nfsmw::lanzador {

// Fuentes de los overlays (Segoe UI en Windows). Se registran desde
// ReXApp::OnConfigureFonts; sin ellas se usa la fuente por defecto de ImGui.
void CargarFuentes(ImFontAtlas* atlas);

// Consulta la resolucion nativa del monitor elegido y la publica en display::SetMonitorSize.
void ActualizarMonitorDetectado();

// La carpeta o ISO del juego guardada en nfsmw_juego o, si no hay, `por_defecto`.
std::filesystem::path CarpetaGuardada(const std::filesystem::path& por_defecto);

class LiveSettings final : public rex::ui::ImGuiDialog {
 public:
  LiveSettings(rex::ui::ImGuiDrawer* drawer, const std::filesystem::path& config)
      : rex::ui::ImGuiDialog(drawer), config_(config) {}
 private:
  void OnDraw(ImGuiIO& io) override;
  std::filesystem::path config_;
};

class ControlsOverlay final : public rex::ui::ImGuiDialog {
 public:
  explicit ControlsOverlay(rex::ui::ImGuiDrawer* drawer) : rex::ui::ImGuiDialog(drawer) {}
  bool NeedsContinuousRepaint() const override { return false; }
 private:
  void OnDraw(ImGuiIO& io) override;
};

}  // namespace nfsmw::lanzador
