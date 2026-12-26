// nfsmw - Black Edition content unlock & Quick Race police chases.
//
// All hook addresses in this file follow the ES base layout and are shifted automatically for
// PAL Europe (EU) by tools/relifted/prepare_eu_tree.py:
//   .data [0x828D0000, 0x82CD0000) -> +0x00 shift
//   .text [0x82250000, 0x823AF000) -> +0x10 shift
//
// Verified EU addresses (ES + shift):
//   0x82A2C684 (.data +0x00): FEDatabase* (offset +300 = mGameModeFlags: 0x01 QuickRace, 0x08 Challenge, 0x40 LAN)
//   0x82A2CE05 (.data +0x00): bUnlockAllPresetCars (checked in FEPlayerCarDB::Default)
//   0x82A2CE06 (.data +0x00): bIsCollectorsEdition (Black Edition flag, checked in 15 FE/CarDB functions)
//   0x82A2D274 (.data +0x00): IsSplitScreen state (== 1 in 2-player split-screen)
//   sub_822CBC08 (ES) -> sub_822CBC18 (EU): FEPlayerCarDB::Default
//   sub_822EAC60 (ES) -> sub_822EAC70 (EU): Black Edition exclusive item check
//   sub_82337BB8 (ES) -> sub_82337BC8 (EU): GRaceParameters::GetInitiallyUnlocked
//   sub_823380B8 (ES) -> sub_823380C8 (EU): GRaceParameters::GetIsCopsInRace
//   sub_8233BC90 (ES) -> sub_8233BCA0 (EU): GRaceParameters::SetCopsInRace
//   sub_82365DE0 (ES) -> sub_82365DF0 (EU): Lua SetCopsEnabled
//   sub_82365E38 (ES) -> sub_82365E48 (EU): Lua NoNewPursuitsOrCops

#include "nfsmw_extras_contenido.h"

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/system/xmemory.h>

#include <atomic>
#include <cstdint>
#include <cstring>

REXCVAR_DEFINE_BOOL(nfsmw_black_edition, false, "Extras",
                    "Desbloquear contenido Black Edition (coches extra en Carrera Rapida y Serie de Desafios "
                    "como Camaro SS, BMW M3 GTR, Corvette C6.R, SL65 AMG y retos extra)");

REXCVAR_DEFINE_BOOL(nfsmw_policia_carrera_rapida, false, "Extras",
                    "Activar persecuciones policiales en eventos de Carrera Rapida");

namespace nfsmw::extras {

constexpr uint32_t kAddrFEDatabasePtr = 0x82A2C684;
constexpr uint32_t kAddrUnlockAllPresets = 0x82A2CE05;
constexpr uint32_t kAddrCollectorsEdition = 0x82A2CE06;
constexpr uint32_t kAddrSplitScreenState = 0x82A2D274;

constexpr uint32_t kFEDbGameModeFlagsOffset = 300;
constexpr uint32_t kModeFlagQuickRace = 0x01;

std::atomic<bool> g_black_edition{false};
std::atomic<bool> g_policia_quick_race{false};
std::atomic<rex::memory::Memory*> g_memoria{nullptr};

uint32_t LeerU32(const uint8_t* base, uint32_t va) {
  uint32_t v = 0;
  std::memcpy(&v, base + va, sizeof(v));
  return __builtin_bswap32(v);
}

bool EsCarreraRapida(const uint8_t* base) {
  if (!base) return false;
  const uint32_t fedb = LeerU32(base, kAddrFEDatabasePtr);
  if (fedb < 0x10000 || fedb >= 0xF0000000u) return false;
  const uint32_t flags = LeerU32(base, fedb + kFEDbGameModeFlagsOffset);
  return (flags & kModeFlagQuickRace) != 0;
}

void EscribirByteSeguro(rex::memory::Memory* m, uint32_t va, uint8_t valor) {
  if (!m) return;
  auto* heap = m->LookupHeap(va);
  uint32_t prot = 0;
  if (!heap || !heap->QueryProtect(va, &prot) || !(prot & rex::memory::kMemoryProtectWrite)) {
    return;
  }
  *(m->virtual_membase() + va) = valor;
}

bool EnPantallaDividida(const uint8_t* base) {
  if (!base) return false;
  return LeerU32(base, kAddrSplitScreenState) == 1;
}

void SincronizarBlackEdition(rex::memory::Memory* memoria) {
  const uint8_t activo = g_black_edition.load(std::memory_order_relaxed) ? 1u : 0u;
  EscribirByteSeguro(memoria, kAddrCollectorsEdition, activo);
  EscribirByteSeguro(memoria, kAddrUnlockAllPresets, activo);
}

void Iniciar(rex::memory::Memory* memoria) {
  g_memoria.store(memoria, std::memory_order_release);
  g_black_edition.store(REXCVAR_GET(nfsmw_black_edition), std::memory_order_relaxed);
  g_policia_quick_race.store(REXCVAR_GET(nfsmw_policia_carrera_rapida), std::memory_order_relaxed);
  SincronizarBlackEdition(memoria);
  if (g_black_edition.load(std::memory_order_relaxed)) {
    REXLOG_INFO("[extras] Black Edition content unlock active");
  }
  if (g_policia_quick_race.load(std::memory_order_relaxed)) {
    REXLOG_INFO("[extras] Quick Race police chases active");
  }

  static std::atomic<bool> callbacks_registrados{false};
  if (!callbacks_registrados.exchange(true)) {
    rex::cvar::RegisterChangeCallback("nfsmw_black_edition", [](std::string_view, std::string_view v) {
      const bool on = (v == "true");
      g_black_edition.store(on, std::memory_order_relaxed);
      SincronizarBlackEdition(g_memoria.load(std::memory_order_acquire));
      REXLOG_INFO("[extras] nfsmw_black_edition = {}", on ? "true" : "false");
    });
    rex::cvar::RegisterChangeCallback("nfsmw_policia_carrera_rapida",
                                      [](std::string_view, std::string_view v) {
                                        const bool on = (v == "true");
                                        g_policia_quick_race.store(on, std::memory_order_relaxed);
                                        REXLOG_INFO("[extras] nfsmw_policia_carrera_rapida = {}",
                                                    on ? "true" : "false");
                                      });
  }
}

}  // namespace nfsmw::extras

// FEPlayerCarDB::Default (ES: 0x822CBC08 -> EU: 0x822CBC18)
// Ensure Black Edition / preset flags are set right before the game builds the car database.
REX_EXTERN(__imp__sub_822CBC08);
REX_HOOK_RAW(sub_822CBC08) {
  if (nfsmw::extras::g_black_edition.load(std::memory_order_relaxed)) {
    base[nfsmw::extras::kAddrCollectorsEdition] = 1;
    base[nfsmw::extras::kAddrUnlockAllPresets] = 1;
  }
  __imp__sub_822CBC08(ctx, base);
}

// Black Edition exclusive item gate (ES: 0x822EAC60 -> EU: 0x822EAC70)
REX_EXTERN(__imp__sub_822EAC60);
REX_HOOK_RAW(sub_822EAC60) {
  if (nfsmw::extras::g_black_edition.load(std::memory_order_relaxed)) {
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_822EAC60(ctx, base);
}

// GRaceParameters::GetInitiallyUnlocked (ES: 0x82337BB8 -> EU: 0x82337BC8)
// Unlocks Challenge Series and Quick Race bonus events when Black Edition unlock is enabled.
REX_EXTERN(__imp__sub_82337BB8);
REX_HOOK_RAW(sub_82337BB8) {
  if (nfsmw::extras::g_black_edition.load(std::memory_order_relaxed)) {
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_82337BB8(ctx, base);
}

// GRaceParameters::GetIsCopsInRace (ES: 0x823380B8 -> EU: 0x823380C8)
REX_EXTERN(__imp__sub_823380B8);
REX_HOOK_RAW(sub_823380B8) {
  if (nfsmw::extras::g_policia_quick_race.load(std::memory_order_relaxed) &&
      nfsmw::extras::EsCarreraRapida(base) && !nfsmw::extras::EnPantallaDividida(base)) {
    ctx.r3.u64 = 1;
    return;
  }
  __imp__sub_823380B8(ctx, base);
}

// GRaceParameters::SetCopsInRace (ES: 0x8233BC90 -> EU: 0x8233BCA0)
REX_EXTERN(__imp__sub_8233BC90);
REX_HOOK_RAW(sub_8233BC90) {
  if (nfsmw::extras::g_policia_quick_race.load(std::memory_order_relaxed) &&
      nfsmw::extras::EsCarreraRapida(base) && !nfsmw::extras::EnPantallaDividida(base)) {
    ctx.r4.u64 = 1;
  }
  __imp__sub_8233BC90(ctx, base);
}

// Lua SetCopsEnabled (ES: 0x82365DE0 -> EU: 0x82365DF0)
REX_EXTERN(__imp__sub_82365DE0);
REX_HOOK_RAW(sub_82365DE0) {
  if (nfsmw::extras::g_policia_quick_race.load(std::memory_order_relaxed) &&
      nfsmw::extras::EsCarreraRapida(base) && !nfsmw::extras::EnPantallaDividida(base)) {
    ctx.r3.u64 = 1;
  }
  __imp__sub_82365DE0(ctx, base);
}

// Lua NoNewPursuitsOrCops (ES: 0x82365E38 -> EU: 0x82365E48)
REX_EXTERN(__imp__sub_82365E38);
REX_HOOK_RAW(sub_82365E38) {
  if (nfsmw::extras::g_policia_quick_race.load(std::memory_order_relaxed) &&
      nfsmw::extras::EsCarreraRapida(base) && !nfsmw::extras::EnPantallaDividida(base)) {
    return;
  }
  __imp__sub_82365E38(ctx, base);
}
