// nfsmw - perfiles de calidad del lanzador: Bajo, Medio, Alto y Ultra.
//
// Un perfil es un conjunto fijo de valores de los cvars del renderizador
// nativo. No se guarda en ningun sitio cual esta elegido: se deduce de los
// valores actuales, asi que tocar una opcion a mano lo convierte en
// "Personalizado" sin mas logica.

#pragma once

namespace nfsmw::perfiles {

constexpr int kNumPerfiles = 4;
constexpr int kPersonalizado = -1;

// Clave de texto del perfil (perfil.bajo, perfil.medio...).
const char* Clave(int perfil);

// Pone todos los valores del perfil.
void Aplicar(int perfil);

// El perfil cuyos valores coinciden todos con los actuales, o kPersonalizado.
int Detectar();

// Restaura los valores predeterminados recomendados para PC (resolucion automatica nativa,
// 60 FPS, pantalla completa, triple bufer, MSAA 2x, sombras y reflejos completos).
void AplicarPredeterminadosPC();

// Deja el juego como en la Xbox 360: 1280x720 a 30 fps y sin ninguno de los
// recortes ni mejoras del port (sombras, reflejos, filtros y posproceso como el
// original). El renderizador nativo se mantiene: no cambia lo que se ve.
void AplicarXbox360();

// Modo seguro conservador: 1280x720 ventana, 30 fps, MSAA/FXAA/RCAS apagados y sombras ligeras.
void AplicarModoSeguro();

// Guardia contra bucles de fallo de arranque por ajustes defectuosos:
// MarcarArranquePendiente crea una marca antes de iniciar el juego; ConfirmarArranqueEstable la
// elimina tras presentar fotogramas estables; RecuperarSiFalloArranquePrevio aplica modo seguro si
// la marca seguia presente al abrir.
void MarcarArranquePendiente();
void ConfirmarArranqueEstable();
bool RecuperarSiFalloArranquePrevio();

}  // namespace nfsmw::perfiles
