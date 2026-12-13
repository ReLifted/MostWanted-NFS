// nfsmw - version metadata (offline ReLifted build: no network update checks).

#include "actualizacion.h"

#ifndef NFSMW_VERSION
#define NFSMW_VERSION "0.1.0-relifted"
#endif

namespace nfsmw::actualizacion {

const char* VersionActual() { return NFSMW_VERSION; }

Resultado Comprobar() { return Resultado{}; }

}  // namespace nfsmw::actualizacion
