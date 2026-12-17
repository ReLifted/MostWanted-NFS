// nfsmw - lector de logros para el lanzador.
//
// Lee las definiciones e iconos oficiales incrustados en el default.xex de la
// copia del juego (ya sea una .iso o una carpeta extraida) mediante XDBF, y
// cruza cada logro con el estado desbloqueado guardado por el runtime en:
//   <user_data_root>/achievements/<TITLE_ID>.toml

#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

namespace rex::system {
struct AchievementInfo;
}

namespace nfsmw::logros {

struct Logro {
  uint32_t id = 0;
  std::string titulo;
  std::string descripcion;
  std::string descripcion_pendiente;
  uint32_t gamerscore = 0;
  uint32_t image_id = 0;
  std::vector<uint8_t> icono_bytes;
  bool desbloqueado = false;
  uint64_t filetime = 0;
  std::string fecha;  // "AAAA-MM-DD HH:MM" en hora local, vacio si no consta
};

struct Resumen {
  uint32_t title_id = 0;
  std::filesystem::path archivo_progreso;
  std::vector<Logro> logros;
  int desbloqueados = 0;
  int gamerscore_ganado = 0;
  int gamerscore_total = 0;
  bool leido_ok = false;
};

// Carga la lista de logros y el progreso guardado.
// `idioma_lanzador`: 0=es, 1=en, 2=pt, 3=de, 4=it, 5=fr.
Resumen Cargar(const std::filesystem::path& copia_juego, int idioma_lanzador);

// Carpeta donde el runtime guarda los archivos TOML de progreso de logros.
std::filesystem::path CarpetaProgreso();

// Corrige titulos y descripciones de los 15 logros oficiales de NFSMW (IDs 1..15)
// para indicar el puesto exacto (#15..#1) de cada rival en la Blacklist y corregir
// erratas del XDBF original (p. ej. Vic referenciando a Toru Sato en espanol).
void CorregirTextosOficiales(std::vector<rex::system::AchievementInfo>& logros, int idioma_lanzador);

}  // namespace nfsmw::logros
