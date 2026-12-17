// nfsmw - lector de logros para el lanzador (ver logros.h).

#include "logros.h"

#include "iso.h"

#include <fmt/format.h>
#include <rex/cvar.h>
#include <rex/filesystem.h>
#include <rex/logging.h>
#include <rex/system/achievement_manager.h>
#include <rex/system/util/xdbf_utils.h>
#include <rex/system/xex_module.h>

#include <ctime>
#include <fstream>
#include <unordered_map>

namespace nfsmw::logros {
namespace {

namespace fs = std::filesystem;

fs::path DatosUsuario() {
  const std::string cvar = rex::cvar::GetFlagByName("user_data_root");
  if (!cvar.empty()) return fs::path(std::u8string(cvar.begin(), cvar.end()));
  return rex::filesystem::GetUserFolder() / "nfsmw";
}

rex::system::XLanguage IdiomaXbox(int idioma_lanzador) {
  switch (idioma_lanzador) {
    case 0:
      return rex::system::XLanguage::kSpanish;
    case 1:
      return rex::system::XLanguage::kEnglish;
    case 2:
      return rex::system::XLanguage::kPortuguese;
    case 3:
      return rex::system::XLanguage::kGerman;
    case 4:
      return rex::system::XLanguage::kItalian;
    case 5:
      return rex::system::XLanguage::kFrench;
    default:
      return rex::system::XLanguage::kEnglish;
  }
}

std::vector<uint8_t> LeerArchivo(const fs::path& ruta) {
  std::ifstream in(ruta, std::ios::binary | std::ios::ate);
  if (!in) return {};
  const std::streamsize tam = in.tellg();
  if (tam <= 0) return {};
  in.seekg(0);
  std::vector<uint8_t> bytes(static_cast<size_t>(tam));
  if (!in.read(reinterpret_cast<char*>(bytes.data()), tam)) return {};
  return bytes;
}

std::string FormatearFileTime(uint64_t filetime) {
  constexpr uint64_t kEpochDelta = 116'444'736'000'000'000ULL;
  if (filetime <= kEpochDelta) return {};
  const std::time_t unix_sec = static_cast<std::time_t>((filetime - kEpochDelta) / 10'000'000ULL);
  std::tm tm{};
#if defined(_WIN32)
  if (localtime_s(&tm, &unix_sec) != 0) return {};
#else
  if (!localtime_r(&unix_sec, &tm)) return {};
#endif
  char buf[32];
  if (std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M", &tm) == 0) return {};
  return buf;
}

fs::path BuscarMetadato(const fs::path& copia_juego, const fs::path& relativo) {
  std::error_code ec;
  const std::string meta_cvar = rex::cvar::GetFlagByName("metadata_root");
  if (!meta_cvar.empty()) {
    const fs::path candidato = fs::path(std::u8string(meta_cvar.begin(), meta_cvar.end())) / relativo;
    return fs::is_regular_file(candidato, ec) ? candidato : fs::path{};
  }
  const fs::path candidatos[] = {
      copia_juego / "metadata" / relativo,
      copia_juego.parent_path() / "metadata" / relativo,
      copia_juego / relativo,
  };
  for (const auto& c : candidatos) {
    if (fs::is_regular_file(c, ec)) return c;
  }
  return {};
}

struct RivalBlacklist {
  uint32_t id;
  int puesto;
  const char* nombre_es;
  const char* nombre;
  const char* apodo;
  bool femenino;
};

constexpr RivalBlacklist kRivales[] = {
    {1, 15, "Ho Seun", "Ho Seun", "Sonny", false},
    {2, 14, "Vince Kilic", "Vince Kilic", "Taz", false},
    {3, 13, "Víctor Vásquez", "Victor Vasquez", "Vic", false},
    {4, 12, "Isabel Díaz", "Isabel Diaz", "Izzy", true},
    {5, 11, "Lou Park", "Lou Park", "Big Lou", false},
    {6, 10, "Karl Smit", "Karl Smit", "Baron", false},
    {7, 9, "Eugene James", "Eugene James", "Earl", false},
    {8, 8, "Jade Barrett", "Jade Barrett", "Jewels", true},
    {9, 7, "Kira Nakazato", "Kira Nakazato", "Kaze", true},
    {10, 6, "Héctor Domingo", "Hector Domingo", "Ming", false},
    {11, 5, "Wes Allen", "Wes Allen", "Webster", false},
    {12, 4, "Joe Vega", "Joe Vega", "JV", false},
    {13, 3, "Ronald McCrea", "Ronald McCrea", "Ronnie", false},
    {14, 2, "Toru Sato", "Toru Sato", "Bull", false},
    {15, 1, "Clarence Callahan", "Clarence Callahan", "Razor", false},
};

}  // namespace

void CorregirTextosOficiales(std::vector<rex::system::AchievementInfo>& logros, int idioma_lanzador) {
  for (auto& a : logros) {
    const RivalBlacklist* rival = nullptr;
    for (const auto& r : kRivales) {
      if (r.id == a.id) {
        rival = &r;
        break;
      }
    }
    if (!rival) continue;

    const std::string nombre = (idioma_lanzador == 0) ? rival->nombre_es : rival->nombre;
    const std::string completo = nombre + " \"" + rival->apodo + "\"";
    const std::string puesto = std::to_string(rival->puesto);
    const bool es_numero_uno = (rival->puesto == 1);

    switch (idioma_lanzador) {
      case 0:  // es
        a.label = "#" + puesto + " - Derrota a " + completo;
        a.unachieved_description = "Corre contra " + completo + (rival->femenino ? ", derrótala" : ", derrótalo") +
                                   " y consigue el puesto #" + puesto + " de la Blacklist.";
        a.description = es_numero_uno
                            ? ("Has derrotado a " + completo +
                               " y has conseguido el puesto #1 de la Blacklist: eres el piloto más buscado.")
                            : ("Has derrotado a " + completo + " y has conseguido el puesto #" + puesto +
                               " de la Blacklist.");
        break;
      case 2:  // pt
        a.label = "#" + puesto + " - Derrote " + completo;
        a.unachieved_description = "Corra contra " + completo + (rival->femenino ? ", derrote-a" : ", derrote-o") +
                                   " e conquiste a posição #" + puesto + " da Blacklist.";
        a.description = es_numero_uno
                            ? ("Você derrotou " + completo +
                               " e conquistou a posição #1 da Blacklist, tornando-se o piloto mais procurado.")
                            : ("Você derrotou " + completo + " e conquistou a posição #" + puesto + " da Blacklist.");
        break;
      case 3:  // de
        a.label = "#" + puesto + " - Besiege " + completo;
        a.unachieved_description = "Tritt gegen " + completo + (rival->femenino ? " an, besiege sie" : " an, besiege ihn") +
                                   " und sichere dir Platz #" + puesto + " der Blacklist.";
        a.description = es_numero_uno
                            ? ("Du hast " + completo +
                               " besiegt und Platz #1 der Blacklist erobert - du bist der meistgesuchte Fahrer.")
                            : ("Du hast " + completo + " besiegt und Platz #" + puesto + " der Blacklist erobert.");
        break;
      case 4:  // it
        a.label = "#" + puesto + " - Sconfiggi " + completo;
        a.unachieved_description = "Sfida " + completo + (rival->femenino ? ", sconfiggila" : ", sconfiggilo") +
                                   " e conquista la posizione #" + puesto + " della Blacklist.";
        a.description = es_numero_uno
                            ? ("Hai sconfitto " + completo +
                               " e conquistato la posizione #1 della Blacklist: sei il pilota più ricercato.")
                            : ("Hai sconfitto " + completo + " e conquistato la posizione #" + puesto +
                               " della Blacklist.");
        break;
      case 5:  // fr
        a.label = "#" + puesto + " - Bats " + completo;
        a.unachieved_description = "Affronte " + completo + (rival->femenino ? ", bats-la" : ", bats-le") +
                                   " et prends la place #" + puesto + " de la Blacklist.";
        a.description = es_numero_uno
                            ? ("Tu as battu " + completo +
                               " et pris la place #1 de la Blacklist : tu es le pilote le plus recherché.")
                            : ("Tu as battu " + completo + " et pris la place #" + puesto + " de la Blacklist.");
        break;
      default:  // en
        a.label = "#" + puesto + " - Defeat " + completo;
        a.unachieved_description =
            "Race and defeat " + completo + " to claim rank #" + puesto + " on the Blacklist.";
        a.description = es_numero_uno
                            ? ("Defeated " + completo +
                               " and claimed rank #1 on the Blacklist, becoming the Most Wanted racer.")
                            : ("Defeated " + completo + " and claimed rank #" + puesto + " on the Blacklist.");
        break;
    }
  }
}

fs::path CarpetaProgreso() { return DatosUsuario() / "achievements"; }

Resumen Cargar(const fs::path& copia_juego, int idioma_lanzador) {
  Resumen res;
  if (copia_juego.empty()) return res;

  std::vector<uint8_t> xex;
  if (iso::EsImagen(copia_juego)) {
    xex = iso::LeerFichero(copia_juego, "default.xex");
  } else {
    xex = LeerArchivo(copia_juego / "default.xex");
  }
  if (xex.empty()) return res;

  uint32_t title_id = 0;
  std::vector<uint8_t> xdbf_bytes;
  if (!rex::runtime::XexModule::ExtractTitleXdbf(xex.data(), xex.size(), &title_id, &xdbf_bytes)) {
    REXLOG_WARN("[logros] no se pudo extraer el recurso XDBF de {}", rex::path_to_utf8(copia_juego));
    return res;
  }

  const rex::system::util::XdbfGameData db(xdbf_bytes.data(), xdbf_bytes.size());
  if (!db.is_valid()) return res;

  const rex::system::XLanguage lang = db.GetExistingLanguage(IdiomaXbox(idioma_lanzador));
  std::vector<rex::system::AchievementInfo> infos;
  std::unordered_map<uint32_t, std::vector<uint8_t>> iconos_xdbf;

  for (const auto& entry : db.GetAchievements()) {
    rex::system::AchievementInfo info;
    info.id = entry.id;
    info.label = db.GetStringTableEntry(lang, entry.label_id);
    info.description = db.GetStringTableEntry(lang, entry.description_id);
    info.unachieved_description = db.GetStringTableEntry(lang, entry.unachieved_id);
    info.image_id = entry.image_id;
    info.gamerscore = entry.gamerscore;
    info.flags = entry.flags;
    infos.push_back(std::move(info));

    if (entry.image_id != 0 && !iconos_xdbf.contains(entry.image_id)) {
      const auto block = db.GetEntry(rex::system::util::XdbfSection::kImage, static_cast<uint64_t>(entry.image_id));
      if (block && block.size > 0) {
        iconos_xdbf.emplace(entry.image_id, std::vector<uint8_t>(block.buffer, block.buffer + block.size));
      }
    }
  }

  CorregirTextosOficiales(infos, idioma_lanzador);

  rex::system::AchievementManager manager;
  manager.ReplaceAchievements(std::move(infos));
  if (const fs::path meta = BuscarMetadato(copia_juego, "achievements.toml"); !meta.empty()) {
    manager.LoadMetadataFile(meta);
  }

  res.title_id = title_id;
  res.archivo_progreso = CarpetaProgreso() / fmt::format("{:08X}.toml", title_id);
  manager.SetUnlockSavePath(res.archivo_progreso);
  manager.LoadUnlockState();

  const auto lista = manager.ListAchievements();
  res.logros.reserve(lista.size());
  for (const auto& a : lista) {
    Logro item;
    item.id = a.id;
    item.titulo = a.label;
    item.descripcion = a.description;
    item.descripcion_pendiente = a.unachieved_description;
    item.gamerscore = a.gamerscore;
    item.image_id = a.image_id;
    item.desbloqueado = manager.IsUnlocked(a.id);
    item.filetime = manager.GetUnlockTime(a.id);
    if (item.desbloqueado && item.filetime != 0) {
      item.fecha = FormatearFileTime(item.filetime);
    }

    if (!a.icon_path.empty()) {
      if (const fs::path p = BuscarMetadato(copia_juego, fs::path(a.icon_path)); !p.empty()) {
        item.icono_bytes = LeerArchivo(p);
      }
    }
    if (item.icono_bytes.empty() && a.image_id != 0) {
      if (const fs::path p = BuscarMetadato(copia_juego, fs::path("icons") / (std::to_string(a.image_id) + ".png"));
          !p.empty()) {
        item.icono_bytes = LeerArchivo(p);
      }
    }
    if (item.icono_bytes.empty() && a.image_id != 0) {
      if (auto it = iconos_xdbf.find(a.image_id); it != iconos_xdbf.end()) {
        item.icono_bytes = it->second;
      }
    }

    res.gamerscore_total += static_cast<int>(item.gamerscore);
    if (item.desbloqueado) {
      ++res.desbloqueados;
      res.gamerscore_ganado += static_cast<int>(item.gamerscore);
    }
    res.logros.push_back(std::move(item));
  }

  res.leido_ok = true;
  return res;
}

}  // namespace nfsmw::logros
