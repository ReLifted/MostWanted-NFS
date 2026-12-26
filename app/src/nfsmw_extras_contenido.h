// nfsmw - Black Edition content unlock, Quick Race police chases, and split-screen state helper.
#pragma once

#include <cstdint>

namespace rex::memory {
class Memory;
}

namespace nfsmw::extras {

// Registers live cvar callbacks and syncs Black Edition flags into guest memory once loaded.
void Iniciar(rex::memory::Memory* memoria);

// Reads the game's native split-screen flag directly from guest memory (IsSplitScreen).
bool EnPantallaDividida(const uint8_t* base);

// Synchronizes Black Edition flags (bIsCollectorsEdition / bUnlockAllPresetCars) into guest memory.
void SincronizarBlackEdition(rex::memory::Memory* memoria);

}  // namespace nfsmw::extras
