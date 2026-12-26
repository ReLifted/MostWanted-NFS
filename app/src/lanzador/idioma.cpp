// nfsmw - textos de la interfaz en seis idiomas (ver idioma.h).

#include "idioma.h"

#include <rex/cvar.h>

#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>

#ifdef _WIN32
// Declarada a mano en vez de incluir windows.h, que define min/max como macros.
extern "C" __declspec(dllimport) unsigned short __stdcall GetUserDefaultUILanguage(void);
#endif

REXCVAR_DEFINE_STRING(nfsmw_idioma, "en", "Interfaz",
                      "Launcher language (default English, system follows Windows)")
    .allowed({"", "system", "es", "en", "pt", "de", "it", "fr"});

namespace nfsmw::idioma {
namespace {

struct Texto {
  const char* clave;
  const char* t[kNumIdiomas];  // es, en, pt, de, it, fr
};

// clang-format off
constexpr Texto kTextos[] = {
  // ---- General ----------------------------------------------------------------
  {"app.subtitulo", {"Recompilación nativa para PC", "Native PC recompilation", "Recompilação nativa para PC", "Native Rekompilierung für PC", "Ricompilazione nativa per PC", "Recompilation native pour PC"}},
  {"app.subtitulo_android", {"Recompilación nativa para Android", "Native Android recompilation", "Recompilação nativa para Android", "Native Rekompilierung für Android", "Ricompilazione nativa per Android", "Recompilation native pour Android"}},
  {"diag", {"Diagnóstico", "Diagnostics", "Diagnóstico", "Diagnose", "Diagnostica", "Diagnostic"}},
  {"libre", {"Espacio libre", "Free space", "Espaço livre", "Freier Speicher", "Spazio libero", "Espace libre"}},
  {"verificar", {"Verificar copia", "Verify copy", "Verificar cópia", "Kopie prüfen", "Verifica copia", "Vérifier la copie"}},
  {"textos", {"Textos de la edición", "Edition text language", "Textos da edição", "Textsprache der Ausgabe", "Lingua dei testi", "Langue des textes"}},
  {"sinborde", {"Ventana sin bordes", "Borderless window", "Janela sem bordas", "Randloses Fenster", "Finestra senza bordi", "Fenêtre sans bordure"}},
  {"modo_pantalla", {"Modo de pantalla", "Display mode", "Modo de tela", "Anzeigemodus", "Modalità schermo", "Mode d'affichage"}},
  {"modo.ventana", {"Ventana", "Windowed", "Janela", "Fenster", "Finestra", "Fenêtré"}},
  {"modo.sinbordes", {"Sin bordes", "Borderless", "Sem bordas", "Randlos", "Senza bordi", "Sans bordure"}},
  {"ventana", {"Tamaño de ventana", "Window size", "Tamanho da janela", "Fenstergröße", "Dimensioni finestra", "Taille de fenêtre"}},
  {"ventana_auto_nativa", {"Automático (nativo del monitor)", "Auto (Monitor native)", "Automático (nativo do monitor)", "Automatisch (Monitor nativ)", "Automatico (nativo del monitor)", "Auto (natif du moniteur)"}},
  {"ventana_auto_720", {"Automático (1280 × 720)", "Auto (1280 × 720)", "Automático (1280 × 720)", "Automatisch (1280 × 720)", "Automatico (1280 × 720)", "Auto (1280 × 720)"}},
  {"monitor", {"Monitor", "Monitor", "Monitor", "Monitor", "Monitor", "Moniteur"}},
  {"gpu", {"GPU Vulkan", "Vulkan GPU", "GPU Vulkan", "Vulkan-GPU", "GPU Vulkan", "GPU Vulkan"}},
  {"aspecto", {"Formato de pantalla", "Aspect ratio", "Proporção", "Seitenverhältnis", "Formato", "Format"}},
  {"auto_corto", {"Auto", "Auto", "Auto", "Auto", "Auto", "Auto"}},
  {"fov", {"Campo de visión (FOV)", "Field of view (FOV)", "Campo de visão (FOV)", "Sichtfeld (FOV)", "Campo visivo (FOV)", "Champ de vision (FOV)"}},
  {"graf.aspecto_nota", {"Auto se adapta a ventanas ultrapanorámicas al conducir y mantiene menús y pantallas 16:9 en 16:9. Se aplica en vivo.", "Auto adapts to ultrawide windows while driving and keeps menus and 16:9 displays at 16:9. Applies live.", "Auto adapta-se a janelas ultrawide ao dirigir e mantém menus e telas 16:9 em 16:9. Aplica ao vivo.", "Auto passt sich beim Fahren an Ultrawide-Fenster an und hält Menüs sowie 16:9-Bildschirme in 16:9. Gilt sofort.", "Auto si adatta alle finestre ultrawide durante la guida e mantiene menu e schermi 16:9 in 16:9. Si applica subito.", "Auto s'adapte aux fenêtres ultrawide en conduite et garde les menus et écrans 16:9 en 16:9. S'applique en direct."}},
  {"graf.vsync_auto_pc", {"Automática (Triple búfer)", "Auto (Triple buffering)", "Automática (Buffer triplo)", "Automatisch (Dreifachpuffer)", "Automatica (Triplo buffer)", "Auto (Triple tampon)"}},
  {"btn.pc_defecto", {"Restaurar valores de PC", "Restore PC defaults", "Restaurar padrões de PC", "PC-Standard wiederherstellen", "Ripristina valori PC", "Restaurer les valeurs PC"}},
  {"graf.pc_defecto_nota", {"Restaura los ajustes recomendados para PC: resolución automática nativa, FPS ilimitados, pantalla completa, triple búfer y MSAA 2x.", "Resets to recommended PC defaults: native Auto resolution, Unlimited FPS, Fullscreen, triple buffering and 2x MSAA.", "Restaura os padrões recomendados de PC: resolução automática nativa, FPS ilimitados, tela cheia, buffer triplo e MSAA 2x.", "Setzt auf empfohlene PC-Standards zurück: native Auto-Auflösung, unbegrenzte FPS, Vollbild, Dreifachpuffer und 2x MSAA.", "Ripristina i valori consigliati per PC: risoluzione Auto nativa, FPS illimitati, schermo intero, triplo buffer e MSAA 2x.", "Restaure les réglages PC recommandés : résolution Auto native, FPS illimités, plein écran, triple tampon et MSAA 2x."}},
  {"cielo", {"Resplandor del cielo", "Sky glow", "Brilho do céu", "Himmelsleuchten", "Bagliore del cielo", "Lueur du ciel"}},
  {"brillo", {"Brillo", "Brightness", "Brilho", "Helligkeit", "Luminosità", "Luminosité"}},
  {"contraste", {"Contraste", "Contrast", "Contraste", "Kontrast", "Contrasto", "Contraste"}},
  {"saturacion", {"Saturación", "Saturation", "Saturação", "Sättigung", "Saturazione", "Saturation"}},
  {"vibracion", {"Intensidad del color", "Vibrance", "Vivacidade", "Farbdynamik", "Vividezza", "Vibrance"}},
  {"temperatura", {"Temperatura", "Temperature", "Temperatura", "Temperatur", "Temperatura", "Température"}},
  {"gamma", {"Gamma", "Gamma", "Gama", "Gamma", "Gamma", "Gamma"}},
  {"vineta", {"Viñeta", "Vignette", "Vinheta", "Vignette", "Vignettatura", "Vignette"}},
  {"lineas", {"Líneas CRT", "CRT scanlines", "Linhas CRT", "CRT-Zeilen", "Linee CRT", "Lignes CRT"}},
  {"stickdz", {"Zona muerta de sticks", "Stick deadzone", "Zona morta dos sticks", "Stick-Totzone", "Zona morta levette", "Zone morte des sticks"}},
  {"stickgain", {"Sensibilidad de sticks", "Stick sensitivity", "Sensibilidade dos sticks", "Stick-Empfindlichkeit", "Sensibilità levette", "Sensibilité des sticks"}},
  {"triggerdz", {"Zona muerta de gatillos", "Trigger deadzone", "Zona morta dos gatilhos", "Trigger-Totzone", "Zona morta grilletti", "Zone morte des gâchettes"}},
  {"triggergain", {"Sensibilidad de gatillos", "Trigger sensitivity", "Sensibilidade dos gatilhos", "Trigger-Empfindlichkeit", "Sensibilità grilletti", "Sensibilité des gâchettes"}},
  {"volumen", {"Volumen maestro", "Master volume", "Volume geral", "Gesamtlautstärke", "Volume generale", "Volume principal"}},
  {"salida", {"Salida de audio", "Audio output", "Saída de áudio", "Audioausgabe", "Uscita audio", "Sortie audio"}},
  {"mods", {"Cargar archivos locales de mods/", "Load local files from mods/", "Carregar arquivos de mods/", "Lokale Dateien aus mods/ laden", "Carica file locali da mods/", "Charger les fichiers de mods/"}},
  {"nav.inicio", {"Inicio", "Home", "Início", "Start", "Home", "Accueil"}},
  {"nav.graficos", {"Gráficos", "Graphics", "Gráficos", "Grafik", "Grafica", "Graphismes"}},
  {"nav.controles", {"Controles", "Controls", "Controles", "Steuerung", "Controlli", "Commandes"}},
  {"nav.audio", {"Audio", "Audio", "Áudio", "Audio", "Audio", "Audio"}},
  {"nav.logros", {"Logros", "Achievements", "Conquistas", "Erfolge", "Obiettivi", "Succès"}},
  {"nav.config", {"Configuración", "Settings", "Configurações", "Einstellungen", "Impostazioni", "Paramètres"}},
  {"nav.acerca", {"Acerca de", "About", "Sobre", "Über", "Informazioni", "À propos"}},
  {"btn.jugar", {"JUGAR", "PLAY", "JOGAR", "SPIELEN", "GIOCA", "JOUER"}},
  {"btn.reiniciar", {"APLICAR Y REINICIAR", "APPLY AND RESTART", "APLICAR E REINICIAR", "ÜBERNEHMEN UND NEU STARTEN", "APPLICA E RIAVVIA", "APPLIQUER ET REDÉMARRER"}},
  {"btn.salir", {"Salir", "Exit", "Sair", "Beenden", "Esci", "Quitter"}},
  {"btn.cancelar", {"Cancelar", "Cancel", "Cancelar", "Abbrechen", "Annulla", "Annuler"}},
  {"btn.iso", {"Elegir ISO…", "Choose ISO…", "Escolher ISO…", "ISO wählen…", "Scegli ISO…", "Choisir l'ISO…"}},
  {"btn.carpeta", {"Elegir carpeta…", "Choose folder…", "Escolher pasta…", "Ordner wählen…", "Scegli cartella…", "Choisir un dossier…"}},
  {"btn.exportar_log", {"Exportar log", "Export log", "Exportar log", "Log exportieren", "Esporta log", "Exporter le journal"}},
  {"btn.repo", {"Repositorio en GitHub", "GitHub repository", "Repositório no GitHub", "GitHub-Repository", "Repository su GitHub", "Dépôt GitHub"}},
  {"btn.logs", {"Carpeta de logs", "Logs folder", "Pasta de logs", "Log-Ordner", "Cartella dei log", "Dossier des journaux"}},
  {"btn.guardados", {"Carpeta de partidas", "Saves folder", "Pasta de saves", "Spielstand-Ordner", "Cartella dei salvataggi", "Dossier des sauvegardes"}},
  {"aviso.reinicio", {"Hay cambios que se aplican al reiniciar: el juego se reiniciará solo.",
                      "Some changes apply on restart: the game will restart by itself.",
                      "Algumas mudanças valem ao reiniciar: o jogo reiniciará sozinho.", "Einige Änderungen gelten erst nach einem Neustart: Das Spiel startet von selbst neu.", "Alcune modifiche si applicano al riavvio: il gioco si riavvierà da solo.", "Certains changements s'appliquent au redémarrage : le jeu redémarrera tout seul."}},
  {"aviso.sin_juego", {"Elige tu copia del juego para poder jugar.", "Choose your game copy to play.",
                       "Escolha sua cópia do jogo para jogar.", "Wähle deine Spielkopie, um zu spielen.", "Scegli la tua copia del gioco per giocare.", "Choisis ta copie du jeu pour jouer."}},

  // ---- Inicio -------------------------------------------------------------------
  {"juego.titulo", {"Copia del juego", "Game copy", "Cópia do jogo", "Spielkopie", "Copia del gioco", "Copie du jeu"}},
  {"juego.nota", {"Elige la ISO de tu juego o una carpeta ya extraída (con default.xex dentro). La primera vez "
                  "con una ISO se extrae una copia junto al juego; después arranca directo.",
                  "Choose your game ISO or an already extracted folder (with default.xex inside). The first time "
                  "with an ISO a copy is extracted next to the game; after that it starts right away.",
                  "Escolha a ISO do seu jogo ou uma pasta já extraída (com default.xex dentro). Na primeira vez "
                  "com uma ISO uma cópia é extraída ao lado do jogo; depois inicia direto.", "Wähle die ISO deines Spiels oder einen bereits entpackten Ordner (mit default.xex darin). Beim ersten Mal wird aus einer ISO eine Kopie neben dem Spiel entpackt; danach startet es direkt.", "Scegli la ISO del tuo gioco o una cartella già estratta (con default.xex dentro). La prima volta da una ISO viene estratta una copia accanto al gioco; dopo parte subito.", "Choisis l'ISO de ton jeu ou un dossier déjà extrait (avec default.xex dedans). La première fois, une copie de l'ISO est extraite à côté du jeu ; ensuite il démarre directement."}},
  {"juego.nota_directa", {"Elige la ISO de tu juego o una carpeta ya extraída (con default.xex dentro). La ISO se "
                          "juega tal cual, sin extraer nada.",
                          "Choose your game ISO or an already extracted folder (with default.xex inside). The ISO is "
                          "played as it is, nothing is extracted.",
                          "Escolha a ISO do seu jogo ou uma pasta já extraída (com default.xex dentro). A ISO é "
                          "jogada como está, sem extrair nada.", "Wähle die ISO deines Spiels oder einen bereits entpackten Ordner (mit default.xex darin). Die ISO wird direkt gespielt, nichts wird entpackt.", "Scegli la ISO del tuo gioco o una cartella già estratta (con default.xex dentro). La ISO si gioca così com'è, senza estrarre nulla.", "Choisis l'ISO de ton jeu ou un dossier déjà extrait (avec default.xex dedans). L'ISO se joue telle quelle, rien n'est extrait."}},
  {"juego.ninguno", {"Todavía no has elegido tu copia del juego.", "You have not chosen your game copy yet.",
                     "Você ainda não escolheu sua cópia do jogo.", "Du hast noch keine Spielkopie gewählt.", "Non hai ancora scelto la tua copia del gioco.", "Tu n'as pas encore choisi ta copie du jeu."}},
  {"estado.titulo", {"Estado", "Status", "Status", "Status", "Stato", "État"}},
  {"estado.juego", {"Juego", "Game", "Jogo", "Spiel", "Gioco", "Jeu"}},
  {"estado.config", {"Configuración", "Settings", "Configuração", "Einstellungen", "Impostazioni", "Paramètres"}},
  {"estado.iso_nueva", {"ISO: se extraerá al pulsar Jugar", "ISO: extracted when you press Play",
                        "ISO: será extraída ao clicar em Jogar", "ISO: wird beim Klick auf Spielen entpackt", "ISO: verrà estratta premendo Gioca", "ISO : sera extraite en appuyant sur Jouer"}},
  {"estado.iso_lista", {"ISO ya extraída, lista para jugar", "ISO already extracted, ready to play",
                        "ISO já extraída, pronta para jogar", "ISO bereits entpackt, spielbereit", "ISO già estratta, pronta per giocare", "ISO déjà extraite, prête à jouer"}},
  {"estado.iso_directa", {"ISO lista para jugar", "ISO ready to play", "ISO pronta para jogar", "ISO spielbereit", "ISO pronta per giocare", "ISO prête à jouer"}},
  {"estado.carpeta", {"Carpeta lista para jugar", "Folder ready to play", "Pasta pronta para jogar", "Ordner spielbereit", "Cartella pronta per giocare", "Dossier prêt à jouer"}},
  {"estado.invalida", {"Esa carpeta no contiene default.xex", "That folder does not contain default.xex",
                       "Essa pasta não contém default.xex", "Dieser Ordner enthält keine default.xex", "Quella cartella non contiene default.xex", "Ce dossier ne contient pas default.xex"}},
  {"estado.falta", {"No se encuentra el archivo elegido", "The chosen file cannot be found",
                    "O arquivo escolhido não foi encontrado", "Die gewählte Datei wurde nicht gefunden", "Il file scelto non è stato trovato", "Le fichier choisi est introuvable"}},
  {"inicio.atajos", {"F1 Lanzador   ·   F2 Controles   ·   F3 Rendimiento   ·   F4 Ajustes en vivo   ·   Alt+Enter Pantalla completa", "F1 Launcher   ·   F2 Controls   ·   F3 Performance   ·   F4 Live settings   ·   Alt+Enter Fullscreen", "F1 Iniciador   ·   F2 Controles   ·   F3 Desempenho   ·   F4 Ajustes ao vivo   ·   Alt+Enter Tela cheia", "F1 Launcher   ·   F2 Steuerung   ·   F3 Leistung   ·   F4 Live-Einstellungen   ·   Alt+Enter Vollbild", "F1 Launcher   ·   F2 Controlli   ·   F3 Prestazioni   ·   F4 Impostazioni live   ·   Alt+Invio Schermo intero", "F1 Lanceur   ·   F2 Commandes   ·   F3 Performances   ·   F4 Réglages en direct   ·   Alt+Entrée Plein écran"}},
  {"extraer.titulo", {"Extrayendo la ISO…", "Extracting the ISO…", "Extraindo a ISO…", "ISO wird entpackt…", "Estrazione della ISO…", "Extraction de l'ISO…"}},
  {"extraer.nota", {"Solo hace falta la primera vez. Puede tardar varios minutos.",
                    "Only needed the first time. It may take several minutes.",
                    "Só é necessário na primeira vez. Pode levar vários minutos.", "Nur beim ersten Mal nötig. Das kann einige Minuten dauern.", "Serve solo la prima volta. Può richiedere alcuni minuti.", "Nécessaire seulement la première fois. Cela peut prendre plusieurs minutes."}},
  {"extraer.error", {"No se pudo extraer la ISO", "Could not extract the ISO", "Não foi possível extrair a ISO", "Die ISO konnte nicht entpackt werden", "Impossibile estrarre la ISO", "Impossible d'extraire l'ISO"}},

  // ---- Shaders y actualizaciones --------------------------------------------------
  {"estado.shaders", {"Shaders", "Shaders", "Shaders", "Shader", "Shader", "Shaders"}},
  {"shaders.listos", {"Generados", "Generated", "Gerados", "Erstellt", "Generati", "Générés"}},
  {"shaders.faltan", {"Se generarán al pulsar Jugar", "Generated when you press Play", "Serão gerados ao clicar em Jogar", "Werden beim Klick auf Spielen erstellt", "Verranno generati premendo Gioca", "Seront générés en appuyant sur Jouer"}},
  {"shaders.titulo", {"Generando los shaders…", "Generating the shaders…", "Gerando os shaders…", "Shader werden erstellt…", "Generazione degli shader…", "Génération des shaders…"}},
  {"shaders.nota", {"Se traducen los shaders de tu copia del juego para tu tarjeta gráfica. Solo hace falta una vez.",
                    "Your game copy's shaders are translated for your graphics card. Only needed once.",
                    "Os shaders da sua cópia do jogo são traduzidos para sua placa de vídeo. Só é necessário uma vez.", "Die Shader deiner Spielkopie werden für deine Grafikkarte übersetzt. Nur einmal nötig.", "Gli shader della tua copia del gioco vengono tradotti per la tua scheda video. Serve una sola volta.", "Les shaders de ta copie du jeu sont traduits pour ta carte graphique. Une seule fois suffit."}},
  {"shaders.error", {"No se pudieron generar los shaders", "Could not generate the shaders",
                     "Não foi possível gerar os shaders", "Die Shader konnten nicht erstellt werden", "Impossibile generare gli shader", "Impossible de générer les shaders"}},
  {"fase.imagen", {"Leyendo el ejecutable", "Reading the executable", "Lendo o executável", "Programmdatei wird gelesen", "Lettura dell'eseguibile", "Lecture de l'exécutable"}},
  {"fase.buscar", {"Buscando shaders en el disco", "Finding shaders on the disc", "Procurando shaders no disco", "Shader auf der Disc werden gesucht", "Ricerca degli shader sul disco", "Recherche des shaders sur le disque"}},
  {"fase.traducir", {"Traduciendo", "Translating", "Traduzindo", "Übersetzen", "Traduzione", "Traduction"}},
  {"fase.compilar", {"Compilando para Vulkan", "Compiling for Vulkan", "Compilando para Vulkan", "Für Vulkan kompilieren", "Compilazione per Vulkan", "Compilation pour Vulkan"}},
  {"fase.empaquetar", {"Guardando la biblioteca", "Saving the library", "Salvando a biblioteca", "Bibliothek wird gespeichert", "Salvataggio della libreria", "Enregistrement de la bibliothèque"}},
  {"btn.regenerar", {"Regenerar shaders", "Regenerate shaders", "Regenerar shaders", "Shader neu erstellen", "Rigenera shader", "Régénérer les shaders"}},
  {"cfg.shaders", {"Shaders", "Shaders", "Shaders", "Shader", "Shader", "Shaders"}},
  {"cfg.shaders_nota", {"La biblioteca de shaders se genera a partir de tu copia del juego. Regénérala si cambias de "
                        "edición o si algo se ve mal.",
                        "The shader library is generated from your game copy. Regenerate it if you change edition "
                        "or if something looks wrong.",
                        "A biblioteca de shaders é gerada a partir da sua cópia do jogo. Gere de novo se mudar de "
                        "edição ou se algo aparecer errado.", "Die Shader-Bibliothek wird aus deiner Spielkopie erstellt. Erstelle sie neu, wenn du die Edition wechselst oder etwas falsch aussieht.", "La libreria degli shader viene generata dalla tua copia del gioco. Rigenerala se cambi edizione o se qualcosa si vede male.", "La bibliothèque de shaders est générée depuis ta copie du jeu. Régénère-la si tu changes d'édition ou si quelque chose s'affiche mal."}},
  {"act.nueva", {"Nueva versión disponible", "New version available", "Nova versão disponível", "Neue Version verfügbar", "Nuova versione disponibile", "Nouvelle version disponible"}},
  {"act.tienes", {"tienes la", "you have", "você tem a", "du hast", "hai la", "tu as la"}},
  {"btn.descargar", {"Descargar", "Download", "Baixar", "Herunterladen", "Scarica", "Télécharger"}},
  {"btn.seguir", {"Seguir con esta", "Keep this one", "Continuar com esta", "Diese behalten", "Continua con questa", "Garder celle-ci"}},
  {"acerca.version", {"Versión", "Version", "Versão", "Version", "Versione", "Version"}},

  // ---- Graficos -----------------------------------------------------------------
  {"btn.xbox360", {"Restaurar valores de Xbox 360", "Restore Xbox 360 defaults", "Restaurar padrões do Xbox 360", "Xbox-360-Standard wiederherstellen", "Ripristina valori Xbox 360", "Restaurer les valeurs Xbox 360"}},
  {"graf.xbox360_nota", {"Deja el juego como en la consola original: 1280×720 a 30 fps y sombras, reflejos y filtros "
                         "sin cambios.",
                         "Sets the game as on the original console: 1280×720 at 30 FPS, with shadows, reflections "
                         "and filters unchanged.",
                         "Deixa o jogo como no console original: 1280×720 a 30 FPS, com sombras, reflexos e filtros "
                         "sem mudanças.", "Stellt das Spiel wie auf der Originalkonsole ein: 1280×720 mit 30 FPS, Schatten, Spiegelungen und Filter unverändert.", "Imposta il gioco come sulla console originale: 1280×720 a 30 FPS, con ombre, riflessi e filtri invariati.", "Règle le jeu comme sur la console d'origine : 1280×720 à 30 FPS, ombres, reflets et filtres inchangés."}},
  {"perfil.titulo", {"Perfil de calidad", "Quality preset", "Perfil de qualidade", "Qualitätsprofil", "Profilo di qualità", "Profil de qualité"}},
  {"perfil.bajo", {"Bajo", "Low", "Baixo", "Niedrig", "Basso", "Bas"}},
  {"perfil.medio", {"Medio", "Medium", "Médio", "Mittel", "Medio", "Moyen"}},
  {"perfil.alto", {"Alto", "High", "Alto", "Hoch", "Alto", "Élevé"}},
  {"perfil.ultra", {"Ultra", "Ultra", "Ultra", "Ultra", "Ultra", "Ultra"}},
  {"perfil.personalizado", {"Personalizado", "Custom", "Personalizado", "Benutzerdefiniert", "Personalizzato", "Personnalisé"}},
  {"perfil.nota", {"Elige un perfil y ajusta lo que quieras: al tocar cualquier opción pasa a Personalizado.",
                   "Pick a preset and tweak anything: changing any option switches to Custom.",
                   "Escolha um perfil e ajuste o que quiser: mudar qualquer opção passa para Personalizado.", "Wähle ein Profil und passe an, was du willst: Jede Änderung wechselt zu Benutzerdefiniert.", "Scegli un profilo e regola ciò che vuoi: modificare qualsiasi opzione passa a Personalizzato.", "Choisis un profil et ajuste ce que tu veux : modifier une option passe en Personnalisé."}},
  {"graf.pantalla", {"Pantalla", "Display", "Tela", "Anzeige", "Schermo", "Affichage"}},
  {"graf.completa", {"Pantalla completa", "Fullscreen", "Tela cheia", "Vollbild", "Schermo intero", "Plein écran"}},
  {"graf.escalado", {"Reescalado espacial", "Spatial upscaling", "Escalonamento espacial", "Räumliches Upscaling", "Upscaling spaziale", "Mise à l'échelle"}},
  {"graf.backend", {"Backend gráfico (reinicio)", "Graphics backend (restart)", "Backend gráfico (reiniciar)", "Grafik-Backend (Neustart)", "Backend grafico (riavvio)", "Backend graphique (redém.)"}},
  {"graf.hdr", {"Salida HDR10 (requiere reinicio)", "HDR10 output (requires restart)", "Saída HDR10 (requer reinício)", "HDR10-Ausgabe (Neustart nötig)", "Uscita HDR10 (richiede riavvio)", "Sortie HDR10 (redémarrage)"}},
  {"graf.hdr_paper", {"HDR blanco de papel", "HDR paper white", "HDR branco papel", "HDR Papierweiß", "HDR bianco carta", "HDR blanc papier"}},
  {"graf.hdr_peak", {"HDR pico de brillo", "HDR peak brightness", "HDR brilho máximo", "HDR Spitzenhelligkeit", "HDR luminosità picco", "HDR pic de luminosité"}},
  {"extras.black_edition", {"Contenido Black Edition (coches y retos)", "Black Edition content (cars & challenges)", "Conteúdo Black Edition (carros e desafios)", "Black-Edition-Inhalte (Autos & Events)", "Contenuti Black Edition (auto e sfide)", "Contenu Black Edition (voitures & défis)"}},
  {"extras.policia_qr", {"Policía en Carrera Rápida", "Police pursuits in Quick Race", "Polícia em Corrida Rápida", "Polizei im Schnellen Rennen", "Polizia in Gara Veloce", "Police en Course Rapide"}},
  {"extras.jugador2", {"Jugador 2 (pantalla dividida)", "Player 2 (split-screen)", "Jogador 2 (tela dividida)", "Spieler 2 (Splitscreen)", "Giocatore 2 (schermo diviso)", "Joueur 2 (écran partagé)"}},
  {"extras.j2_auto", {"Auto (2.º mando)", "Auto (Pad 2)", "Auto (2.º controle)", "Auto (2. Pad)", "Auto (2° pad)", "Auto (2e manette)"}},
  {"extras.j2_mando1", {"Teclado J1 + Mando J2", "KB P1 + Pad 1 P2", "Teclado J1 + Contr. J2", "Tast. S1 + Pad S2", "Tast. G1 + Pad G2", "Clavier J1 + Man. J2"}},
  {"extras.lan", {"Multijugador LAN local (reinicio)", "Local LAN multiplayer (restart)", "Multijogador LAN local (reiniciar)", "Lokaler LAN-Mehrspieler (Neustart)", "Multigiocatore LAN locale (riavvio)", "Multijoueur LAN local (redém.)"}},
  {"extras.plugins", {"Cargar plugins nativos x64 (.asi/.dll, reinicio)", "Load native x64 plugins (.asi/.dll, restart)", "Carregar plugins nativos x64 (.asi/.dll, reiniciar)", "Native x64-Plugins laden (.asi/.dll, Neustart)", "Carica plugin nativi x64 (.asi/.dll, riavvio)", "Charger plugins natifs x64 (.asi/.dll, redém.)"}},
  {"graf.resolucion", {"Resolución interna", "Internal resolution", "Resolução interna", "Interne Auflösung", "Risoluzione interna", "Résolution interne"}},
  {"graf.vsync", {"Sincronización vertical", "V-Sync", "Sincronização vertical", "V-Sync", "V-Sync", "V-Sync"}},
  {"graf.vsync_auto", {"Automática", "Automatic", "Automática", "Automatisch", "Automatica", "Automatique"}},
  {"graf.vsync_on", {"Activada", "On", "Ativada", "An", "Attiva", "Activée"}},
  {"graf.vsync_triple", {"Triple búfer", "Triple buffering", "Buffer triplo", "Dreifachpuffer", "Triplo buffer",
                         "Triple tampon"}},
  {"graf.vsync_off", {"Desactivada", "Off", "Desativada", "Aus", "Disattiva", "Désactivée"}},
  {"graf.shaders_opt", {"Optimizar shaders", "Optimize shaders", "Otimizar shaders", "Shader optimieren",
                         "Ottimizza shader", "Optimiser les shaders"}},
  {"graf.shaders_opt_nota", {"Misma imagen con menos trabajo de GPU. Se aplica desde la partida siguiente.",
                              "Same image with less GPU work. Applies from the next session.",
                              "Mesma imagem com menos trabalho de GPU. Aplica-se a partir da sessão seguinte.",
                              "Gleiches Bild mit weniger GPU-Arbeit. Gilt ab der nächsten Sitzung.",
                              "Stessa immagine con meno lavoro della GPU. Vale dalla sessione successiva.",
                              "Même image avec moins de travail GPU. S'applique à la session suivante."}},
  {"graf.mostrar_fps", {"Mostrar contador de FPS", "Show FPS counter", "Mostrar contador de FPS",
                        "FPS-Zähler anzeigen", "Mostra contatore FPS", "Afficher le compteur d'FPS"}},
  {"graf.mostrar_fps_nota", {"Muestra los FPS y el panel de rendimiento al jugar. También puedes activarlo o desactivarlo con F3.",
                             "Shows FPS and performance metrics while playing. You can also toggle it anytime with F3.",
                             "Mostra os FPS e o painel de desempenho ao jogar. Você também pode alternar a qualquer momento com F3.",
                             "Zeigt FPS und Leistungsdaten beim Spielen an. Kann jederzeit auch mit F3 umgeschaltet werden.",
                             "Mostra gli FPS e il pannello prestazioni durante il gioco. Puoi anche attivarlo o disattivarlo con F3.",
                             "Affiche les FPS et les performances en jeu. Tu peux aussi l'activer ou le désactiver à tout moment avec F3."}},
  {"graf.mostrar_controles", {"Mostrar guía de controles de PC", "Show PC controls guide", "Mostrar guia de controles de PC",
                              "PC-Steuerungsübersicht anzeigen", "Mostra guida controlli PC", "Afficher le guide des touches PC"}},
  {"graf.mostrar_controles_nota", {"Muestra en pantalla a qué tecla de PC corresponde cada botón según estés en menús o conduciendo. Puedes ocultarlo con F2.",
                                   "Shows which PC key maps to each Xbox button for the current context (menus or driving). Toggle anytime with F2.",
                                   "Mostra na tela qual tecla do PC corresponde a cada botão nos menus ou na corrida. Você pode ocultar com F2.",
                                   "Zeigt auf dem Bildschirm, welche PC-Taste welchem Button in Menüs oder beim Fahren entspricht. Mit F2 umschaltbar.",
                                   "Mostra sullo schermo a quale tasto PC corrisponde ogni pulsante nei menu o alla guida. Puoi nasconderlo con F2.",
                                   "Affiche à l'écran la touche PC correspondant à chaque bouton dans les menus ou en course. Masquable avec F2."}},
  {"ov.titulo_menu", {"Controles · Menú  [F2]", "Controls · Menu  [F2]", "Controles · Menu  [F2]",
                      "Steuerung · Menü  [F2]", "Controlli · Menu  [F2]", "Commandes · Menu  [F2]"}},
  {"ov.titulo_carrera", {"Controles · Carrera  [F2]", "Controls · Driving  [F2]", "Controles · Corrida  [F2]",
                         "Steuerung · Fahren  [F2]", "Controlli · Guida  [F2]", "Commandes · Course  [F2]"}},
  {"ov.stick", {"Stick izq.", "Left stick", "Analógico", "Linker Stick", "Levetta", "Stick G"}},
  {"ov.dpad", {"Cruceta", "D-Pad", "Direcional", "Steuerkreuz", "Croce", "Croix"}},
  {"ov.navegar", {"Navegar", "Navigate", "Navegar", "Navigieren", "Naviga", "Naviguer"}},
  {"ov.aceptar", {"Aceptar", "Accept", "Aceitar", "Bestätigen", "Accetta", "Valider"}},
  {"ov.volver", {"Volver", "Back", "Voltar", "Zurück", "Indietro", "Retour"}},
  {"ov.accion_menu", {"Acción / Borrar", "Action / Delete", "Ação / Apagar", "Aktion / Löschen", "Azione / Cancella", "Action / Effacer"}},
  {"ov.opciones", {"Opciones / Vista", "Options / View", "Opções / Vista", "Optionen / Ansicht", "Opzioni / Vista", "Options / Vue"}},
  {"ov.pestanas", {"Pestañas", "Tabs", "Abas", "Tabs", "Schede", "Onglets"}},
  {"ov.acelerar", {"Acelerar", "Accelerate", "Acelerar", "Gas", "Accelera", "Accélérer"}},
  {"ov.frenar", {"Frenar / Atrás", "Brake / Reverse", "Frear / Ré", "Bremse / Rückwärts", "Frena / Retro", "Freiner / Reculer"}},
  {"ov.girar", {"Girar", "Steer", "Virar", "Lenken", "Sterza", "Tourner"}},
  {"ov.freno_mano", {"Freno de mano", "Handbrake", "Freio de mão", "Handbremse", "Freno a mano", "Frein à main"}},
  {"ov.nitro", {"Nitro (N2O)", "Nitrous (N2O)", "Nitro (N2O)", "Nitro (N2O)", "Nitro (N2O)", "Nitro (N2O)"}},
  {"ov.ralenti", {"Ralentí", "Speedbreaker", "Câmera lenta", "Speedbreaker", "Rallentatore", "Ralenti"}},
  {"ov.mirar_atras", {"Mirar atrás", "Look back", "Olhar para trás", "Zurückblicken", "Guarda indietro", "Regarder derrière"}},
  {"ov.marcha_camara", {"Marcha / Cámara", "Shift / Camera", "Marcha / Câmera", "Schalten / Kamera", "Marcia / Camera", "Vitesse / Caméra"}},
  {"ov.pausa", {"Pausa", "Pause", "Pausa", "Pause", "Pausa", "Pause"}},
  {"ov.resetear", {"Resetear coche", "Reset car", "Resetar carro", "Auto zurücksetzen", "Riposiziona auto", "Réinitialiser"}},
  {"ov.cruceta", {"Evento / Blacklist / Mapa / SMS", "Event / Blacklist / Map / SMS", "Evento / Blacklist / Mapa / SMS",
                  "Event / Blacklist / Karte / SMS", "Evento / Blacklist / Mappa / SMS", "Épreuve / Blacklist / Carte / SMS"}},
  {"graf.vsync_nota", {"Activada o triple búfer quitan el tearing (la imagen partida) cuando el juego va más rápido que el monitor.",
                       "On or triple buffering remove tearing when the game runs faster than the monitor.",
                       "Ativada ou buffer triplo removem o tearing quando o jogo roda mais rápido que o monitor.",
                       "An oder Dreifachpuffer verhindern Tearing, wenn das Spiel schneller läuft als der Monitor.",
                       "Attiva o triplo buffer eliminano il tearing quando il gioco va più veloce del monitor.",
                       "Activée ou triple tampon suppriment le tearing quand le jeu va plus vite que l'écran."}},
  {"graf.limite", {"Límite de fps", "FPS limit", "Limite de FPS", "FPS-Limit", "Limite FPS", "Limite d'FPS"}},
  {"graf.limite_60", {"60 fps", "60 FPS", "60 FPS", "60 FPS", "60 FPS", "60 FPS"}},
  {"graf.limite_30", {"30 fps estables", "Steady 30 FPS", "30 FPS estáveis", "Stabile 30 FPS", "30 FPS stabili", "30 FPS stables"}},
  {"ctl.vibracion", {"Vibración", "Vibration", "Vibração", "Vibration", "Vibrazione", "Vibration"}},
  {"estado.edicion", {"Edición", "Edition", "Edição", "Edition", "Edizione", "Édition"}},
  {"ed.desconocida", {"Desconocida: se intentará con la de este ejecutable", "Unknown: this executable's edition will be tried", "Desconhecida: será tentada a deste executável", "Unbekannt: Die Edition dieser Programmdatei wird versucht", "Sconosciuta: verrà provata quella di questo eseguibile", "Inconnue : celle de cet exécutable sera essayée"}},
  {"ed.falta_exe", {"Falta el módulo de esta edición:", "This edition's module is missing:", "Falta o módulo desta edição:", "Das Modul dieser Edition fehlt:", "Manca il modulo di questa edizione:", "Le module de cette édition est manquant :"}},
  {"tk.izq", {"Girar a la izquierda", "Steer left", "Virar à esquerda", "Nach links lenken", "Sterza a sinistra", "Tourner à gauche"}},
  {"tk.der", {"Girar a la derecha", "Steer right", "Virar à direita", "Nach rechts lenken", "Sterza a destra", "Tourner à droite"}},
  {"tk.arriba", {"Stick izquierdo arriba", "Left stick up", "Analógico esquerdo para cima", "Linker Stick hoch", "Levetta sinistra su", "Stick gauche haut"}},
  {"tk.abajo", {"Stick izquierdo abajo", "Left stick down", "Analógico esquerdo para baixo", "Linker Stick runter", "Levetta sinistra giù", "Stick gauche bas"}},
  {"tk.camara_arriba", {"Cámara arriba", "Camera up", "Câmera para cima", "Kamera hoch", "Telecamera su", "Caméra haut"}},
  {"tk.camara_abajo", {"Cámara abajo", "Camera down", "Câmera para baixo", "Kamera runter", "Telecamera giù", "Caméra bas"}},
  {"tk.camara_izq", {"Cámara izquierda", "Camera left", "Câmera à esquerda", "Kamera links", "Telecamera a sinistra", "Caméra gauche"}},
  {"tk.camara_der", {"Cámara derecha", "Camera right", "Câmera à direita", "Kamera rechts", "Telecamera a destra", "Caméra droite"}},
  {"tk.cruceta_arriba", {"Cruceta arriba", "D-pad up", "Direcional para cima", "Steuerkreuz hoch", "Croce direzionale su", "Croix directionnelle haut"}},
  {"tk.cruceta_abajo", {"Cruceta abajo", "D-pad down", "Direcional para baixo", "Steuerkreuz runter", "Croce direzionale giù", "Croix directionnelle bas"}},
  {"tk.cruceta_izq", {"Cruceta izquierda", "D-pad left", "Direcional à esquerda", "Steuerkreuz links", "Croce direzionale a sinistra", "Croix directionnelle gauche"}},
  {"tk.cruceta_der", {"Cruceta derecha", "D-pad right", "Direcional à direita", "Steuerkreuz rechts", "Croce direzionale a destra", "Croix directionnelle droite"}},
  {"ctl.pulsa", {"Pulsa una tecla…  (Esc cancela, Supr borra)", "Press a key…  (Esc cancels, Del clears)", "Aperte uma tecla…  (Esc cancela, Del apaga)", "Drücke eine Taste…  (Esc bricht ab, Entf löscht)", "Premi un tasto…  (Esc annulla, Canc cancella)", "Appuie sur une touche…  (Échap annule, Suppr efface)"}},
  {"ctl.mueve", {"Mueve el eje a fondo…", "Move the axis all the way…", "Mova o eixo até o fim…", "Bewege die Achse ganz aus…", "Muovi l'asse fino in fondo…", "Bouge l'axe jusqu'au bout…"}},
  {"ctl.eje", {"Eje", "Axis", "Eixo", "Achse", "Asse", "Axe"}},
  {"ctl.mapa_mando", {"Botones del mando", "Controller buttons", "Botões do controle", "Controller-Tasten", "Tasti del controller", "Boutons de la manette"}},
  {"ctl.mapa_mando_nota", {"Cada botón físico del mando (izquierda) hace la acción elegida (derecha). Solo con el sistema de entrada SDL.", "Each physical controller button (left) performs the chosen action (right). SDL input backend only.", "Cada botão físico do controle (esquerda) faz a ação escolhida (direita). Só com o sistema de entrada SDL.", "Jede physische Controller-Taste (links) führt die gewählte Aktion (rechts) aus. Nur mit dem SDL-Eingabesystem.", "Ogni tasto fisico del controller (sinistra) esegue l'azione scelta (destra). Solo con il sistema di input SDL.", "Chaque bouton physique de la manette (gauche) effectue l'action choisie (droite). Uniquement avec le système d'entrée SDL."}},
  {"ctl.volante", {"Volante", "Steering wheel", "Volante", "Lenkrad", "Volante", "Volant"}},
  {"ctl.volante_activo", {"Usar volantes y joysticks", "Use wheels and joysticks", "Usar volantes e joysticks", "Lenkräder und Joysticks verwenden", "Usa volanti e joystick", "Utiliser volants et joysticks"}},
  {"ctl.volante_dispositivo", {"Dispositivo", "Device", "Dispositivo", "Gerät", "Dispositivo", "Périphérique"}},
  {"ctl.volante_ninguno", {"No hay ningún volante conectado", "No steering wheel connected", "Nenhum volante conectado", "Kein Lenkrad verbunden", "Nessun volante collegato", "Aucun volant connecté"}},
  {"ctl.volante_dir", {"Dirección", "Steering", "Direção", "Lenkung", "Sterzo", "Direction"}},
  {"ctl.volante_acel", {"Acelerador", "Throttle", "Acelerador", "Gas", "Acceleratore", "Accélérateur"}},
  {"ctl.volante_freno", {"Freno", "Brake", "Freio", "Bremse", "Freno", "Frein"}},
  {"ctl.volante_invertir", {"Pedales invertidos (sueltos = máximo)", "Inverted pedals (released = max)", "Pedais invertidos (soltos = máximo)", "Pedale invertiert (losgelassen = Maximum)", "Pedali invertiti (rilasciati = massimo)", "Pédales inversées (relâchées = maximum)"}},
  {"ctl.volante_giro", {"Giro para girar a tope", "Rotation for full lock", "Giro para virar ao máximo", "Drehung für vollen Lenkeinschlag", "Rotazione per sterzata completa", "Rotation pour braquage maximal"}},
  {"ctl.volante_muerta", {"Zona muerta", "Dead zone", "Zona morta", "Totzone", "Zona morta", "Zone morte"}},
  {"ctl.boton_volante", {"Botón", "Button", "Botão", "Taste", "Tasto", "Bouton"}},
  {"ctl.volante_nota", {"Conecta el volante antes de abrir el lanzador. Pulsa una función y mueve el eje o pulsa el botón del volante para asignarlo. Solo con el sistema de entrada SDL.", "Connect the wheel before opening the launcher. Click a function and move the axis or press the wheel button to assign it. SDL input backend only.", "Conecte o volante antes de abrir o iniciador. Clique numa função e mova o eixo ou aperte o botão do volante para atribuí-lo. Só com o sistema de entrada SDL.", "Verbinde das Lenkrad, bevor du den Launcher öffnest. Klicke auf eine Funktion und bewege die Achse oder drücke die Lenkradtaste, um sie zuzuweisen. Nur mit dem SDL-Eingabesystem.", "Collega il volante prima di aprire il launcher. Fai clic su una funzione e muovi l'asse o premi il tasto del volante per assegnarlo. Solo con il sistema di input SDL.", "Connecte le volant avant d'ouvrir le lanceur. Clique sur une fonction puis bouge l'axe ou appuie sur le bouton du volant pour l'assigner. Uniquement avec le système d'entrée SDL."}},
  {"btn.restaurar_teclas", {"Restaurar teclas", "Reset keys", "Restaurar teclas", "Tasten zurücksetzen", "Ripristina tasti", "Réinitialiser les touches"}},
  {"btn.restaurar_mando", {"Restaurar botones", "Reset buttons", "Restaurar botões", "Tasten zurücksetzen", "Ripristina pulsanti", "Réinitialiser les boutons"}},
  {"btn.restaurar_volante", {"Restaurar volante", "Reset wheel", "Restaurar volante", "Lenkrad zurücksetzen", "Ripristina volante", "Réinitialiser le volant"}},
  {"graf.sombras", {"Sombras proyectadas", "Cast shadows", "Sombras projetadas", "Schattenwurf", "Ombre proiettate", "Ombres portées"}},
  {"graf.resolucion_nota", {"1440p y 4K son experimentales: piden mucha más GPU y pueden dar fallos gráficos.", "1440p and 4K are experimental: they need much more GPU power and may cause graphical glitches.", "1440p e 4K são experimentais: exigem muito mais GPU e podem causar falhas gráficas.", "1440p und 4K sind experimentell: Sie brauchen viel mehr GPU-Leistung und können Grafikfehler verursachen.", "1440p e 4K sono sperimentali: richiedono molta più GPU e possono causare difetti grafici.", "1440p et 4K sont expérimentaux : ils demandent beaucoup plus de GPU et peuvent provoquer des défauts graphiques."}},
  {"graf.limite_120", {"120 (exp.)", "120 (exp.)", "120 (exp.)", "120 (exp.)", "120 (sperim.)", "120 (exp.)"}},
  {"graf.limite_ilimitado", {"Ilimitado (exp.)", "Unlimited (exp.)", "Ilimitado (exp.)", "Unbegrenzt (exp.)", "Illimitato (sperim.)", "Illimité (exp.)"}},
  {"graf.limite_nota", {"120 e Ilimitado son experimentales: el juego puede ir más rápido de lo normal o con tirones.", "120 FPS, 144 FPS and Unlimited are experimental. Game speed and timing may vary.", "120 e Ilimitado são experimentais: o jogo pode rodar mais rápido que o normal ou travar.", "120 und Unbegrenzt sind experimentell: Das Spiel kann schneller als normal laufen oder ruckeln.", "120 e Illimitato sono sperimentali: il gioco può andare più veloce del normale o scattare.", "120 et Illimité sont expérimentaux : le jeu peut tourner plus vite que la normale ou saccader."}},
  {"nav.partidas", {"Partidas", "Save data", "Jogos salvos", "Spielstände", "Salvataggi", "Sauvegardes"}},
  {"nav.trucos", {"Trucos", "Cheats", "Trapaças", "Cheats", "Trucchi", "Astuces"}},
  {"part.titulo", {"Partidas guardadas", "Saved games", "Jogos salvos", "Gespeicherte Spiele", "Partite salvate", "Parties sauvegardées"}},
  {"part.ninguna", {"Aún no hay partidas guardadas.", "No saved games yet.", "Ainda não há jogos salvos.", "Noch keine gespeicherten Spiele.", "Ancora nessuna partita salvata.", "Aucune partie sauvegardée pour l'instant."}},
  {"part.perfil", {"Perfil", "Profile", "Perfil", "Profil", "Profilo", "Profil"}},
  {"part.fecha", {"Modificada", "Modified", "Modificado", "Geändert", "Modificata", "Modifiée"}},
  {"part.tam", {"Tamaño", "Size", "Tamanho", "Größe", "Dimensione", "Taille"}},
  {"part.nota", {"Exportar copia la partida a una carpeta para llevarla a otro PC. Restaurar vuelve a la copia anterior que se guarda sola cada vez que el juego guarda.", "Export copies the save to a folder to take it to another PC. Restore goes back to the previous copy, kept automatically each time the game saves.", "Exportar copia o jogo salvo para uma pasta para levá-lo a outro PC. Restaurar volta à cópia anterior, guardada sozinha cada vez que o jogo salva.", "Exportieren kopiert den Spielstand in einen Ordner, um ihn auf einen anderen PC mitzunehmen. Wiederherstellen kehrt zur vorherigen Kopie zurück, die bei jedem Speichern automatisch angelegt wird.", "Esporta copia il salvataggio in una cartella per portarlo su un altro PC. Ripristina torna alla copia precedente, conservata da sola ogni volta che il gioco salva.", "Exporter copie la sauvegarde dans un dossier pour l'emporter sur un autre PC. Restaurer revient à la copie précédente, conservée automatiquement à chaque sauvegarde du jeu."}},
  {"part.ok", {"Hecho.", "Done.", "Feito.", "Erledigt.", "Fatto.", "Terminé."}},
  {"part.confirmar", {"¿Borrar esta partida? No se puede deshacer.", "Delete this save? This cannot be undone.", "Apagar este jogo salvo? Não dá para desfazer.", "Diesen Spielstand löschen? Das kann nicht rückgängig gemacht werden.", "Eliminare questo salvataggio? Non si può annullare.", "Supprimer cette sauvegarde ? C'est irréversible."}},
  {"btn.exportar", {"Exportar", "Export", "Exportar", "Exportieren", "Esporta", "Exporter"}},
  {"btn.importar", {"Importar partida", "Import save", "Importar jogo salvo", "Spielstand importieren", "Importa salvataggio", "Importer une sauvegarde"}},
  {"btn.restaurar", {"Restaurar anterior", "Restore previous", "Restaurar anterior", "Vorherigen wiederherstellen", "Ripristina precedente", "Restaurer la précédente"}},
  {"btn.borrar", {"Borrar", "Delete", "Apagar", "Löschen", "Elimina", "Supprimer"}},
  {"btn.confirmar", {"Sí, borrar", "Yes, delete", "Sim, apagar", "Ja, löschen", "Sì, elimina", "Oui, supprimer"}},
  {"btn.recargar", {"Recargar", "Reload", "Recarregar", "Neu laden", "Ricarica", "Recharger"}},
  {"btn.editar", {"Editar fichero de trucos", "Edit cheats file", "Editar arquivo de trapaças", "Cheat-Datei bearbeiten", "Modifica file dei trucchi", "Modifier le fichier d'astuces"}},
  {"tr.titulo", {"Trucos", "Cheats", "Trapaças", "Cheats", "Trucchi", "Astuces"}},
  {"tr.ninguno", {"No hay trucos en nfsmw_trucos.txt. Abre el fichero: dentro se explica cómo añadirlos.", "There are no cheats in nfsmw_trucos.txt. Open the file: it explains how to add them.", "Não há trapaças em nfsmw_trucos.txt. Abra o arquivo: lá dentro explica como adicioná-las.", "In nfsmw_trucos.txt gibt es keine Cheats. Öffne die Datei: Darin wird erklärt, wie man welche hinzufügt.", "Non ci sono trucchi in nfsmw_trucos.txt. Apri il file: dentro spiega come aggiungerli.", "Il n'y a aucune astuce dans nfsmw_trucos.txt. Ouvre le fichier : il explique comment en ajouter."}},
  {"tr.errores", {"Líneas no entendidas en el fichero", "Lines not understood in the file", "Linhas não entendidas no arquivo", "Nicht verstandene Zeilen in der Datei", "Righe non comprese nel file", "Lignes non comprises dans le fichier"}},
  {"tr.nota", {"Los trucos activos se aplican al jugar. Escriben en la memoria del juego: úsalos bajo tu responsabilidad y haz una copia de tu partida antes.", "Active cheats apply when you play. They write to the game's memory: use them at your own risk and back up your save first.", "As trapaças ativas valem ao jogar. Elas escrevem na memória do jogo: use por sua conta e faça uma cópia do seu jogo salvo antes.", "Aktive Cheats gelten beim Spielen. Sie schreiben in den Speicher des Spiels: Benutzung auf eigene Gefahr, sichere vorher deinen Spielstand.", "I trucchi attivi si applicano quando giochi. Scrivono nella memoria del gioco: usali a tuo rischio e fai prima una copia del salvataggio.", "Les astuces actives s'appliquent en jeu. Elles écrivent dans la mémoire du jeu : utilise-les à tes risques et sauvegarde ta partie avant."}},
  {"graf.imagen", {"Imagen", "Image", "Imagem", "Bild", "Immagine", "Image"}},
  {"graf.aa", {"FXAA", "FXAA", "FXAA", "FXAA", "FXAA", "FXAA"}},
  {"graf.msaa", {"MSAA", "MSAA", "MSAA", "MSAA", "MSAA", "MSAA"}},
  {"graf.fsr", {"Nitidez FSR1", "FSR1 sharpening", "Nitidez FSR1", "FSR1-Schärfe", "Nitidezza FSR1", "Netteté FSR1"}},
  {"graf.aa_nota", {"MSAA suaviza los bordes de la escena (la Xbox 360 usaba 4x) y pide reiniciar; FXAA suaviza la "
                    "imagen final y se puede combinar con MSAA. La nitidez FSR1 (RCAS de AMD) no se usa con FXAA.",
                    "MSAA smooths the scene's edges (the Xbox 360 used 4x) and needs a restart; FXAA smooths the final "
                    "image and can be combined with MSAA. FSR1 sharpening (AMD RCAS) is not used with FXAA.",
                    "MSAA suaviza as bordas da cena (o Xbox 360 usava 4x) e pede reinício; FXAA suaviza a imagem "
                    "final e pode ser combinado com MSAA. A nitidez FSR1 (RCAS da AMD) não é usada com FXAA.", "MSAA glättet die Kanten der Szene (die Xbox 360 nutzte 4x) und erfordert einen Neustart; FXAA glättet das fertige Bild und lässt sich mit MSAA kombinieren. Die FSR1-Schärfe (AMD RCAS) wird mit FXAA nicht verwendet.", "MSAA smussa i bordi della scena (la Xbox 360 usava 4x) e richiede un riavvio; FXAA smussa l'immagine finale e si può combinare con MSAA. La nitidezza FSR1 (RCAS di AMD) non si usa con FXAA.", "Le MSAA lisse les contours de la scène (la Xbox 360 utilisait 4x) et demande un redémarrage ; le FXAA lisse l'image finale et peut se combiner au MSAA. La netteté FSR1 (RCAS d'AMD) n'est pas utilisée avec le FXAA."}},
  {"val.baja", {"Baja", "Low", "Baixa", "Niedrig", "Bassa", "Basse"}},
  {"graf.resolucion_baja_nota", {"Por debajo de 720p bajan el posproceso y las copias; la escena se sigue dibujando "
                                 "a 720p.", "Below 720p, post-processing and copies are reduced; the scene is still "
                                 "drawn at 720p.", "Abaixo de 720p, o pós-processamento e as cópias são reduzidos; a "
                                 "cena continua sendo desenhada em 720p.", "Unter 720p werden Nachbearbeitung und Kopien reduziert; die Szene wird weiter in 720p gezeichnet.", "Sotto i 720p si riducono la post-elaborazione e le copie; la scena continua a essere disegnata a 720p.", "En dessous de 720p, le post-traitement et les copies sont réduits ; la scène reste dessinée en 720p."}},
  {"graf.aniso", {"Filtrado anisotrópico", "Anisotropic filtering", "Filtragem anisotrópica", "Anisotrope Filterung", "Filtro anisotropico", "Filtrage anisotrope"}},
  {"graf.color", {"Color", "Color", "Cor", "Farbe", "Colore", "Couleur"}},
  {"graf.color_nota", {"Se aplican al momento, también con el juego en marcha. El filtro de color es el tono amarillo, "
                       "la desaturación y la viñeta del propio juego.",
                       "They apply right away, also while playing. The color filter is the game's own yellow tint, "
                       "desaturation and vignette.",
                       "São aplicados na hora, também com o jogo rodando. O filtro de cor é o tom amarelo, a "
                       "dessaturação e a vinheta do próprio jogo.", "Wird sofort angewendet, auch während des Spiels. Der Farbfilter ist der gelbe Farbton, die Entsättigung und die Vignette des Spiels selbst.", "Si applicano subito, anche durante il gioco. Il filtro colore è la tinta gialla, la desaturazione e la vignettatura del gioco stesso.", "S'appliquent tout de suite, même en jeu. Le filtre de couleur est la teinte jaune, la désaturation et le vignettage du jeu lui-même."}},
  {"graf.filtro", {"Filtro de color del juego", "Game color filter", "Filtro de cor do jogo", "Farbfilter des Spiels", "Filtro colore del gioco", "Filtre de couleur du jeu"}},
  {"graf.posproceso", {"Posproceso", "Post-processing", "Pós-processamento", "Nachbearbeitung", "Post-elaborazione", "Post-traitement"}},
  {"graf.detalle", {"Detalle y rendimiento", "Detail & performance", "Detalhe e desempenho", "Details & Leistung", "Dettaglio e prestazioni", "Détails et performances"}},
  {"graf.sombras_dist", {"Distancia de sombras", "Shadow distance", "Distância das sombras", "Schattendistanz", "Distanza delle ombre", "Distance des ombres"}},
  {"graf.sombras_res", {"Resolución de sombras", "Shadow resolution", "Resolução das sombras", "Schattenauflösung", "Risoluzione delle ombre", "Résolution des ombres"}},
  {"graf.sombras_veg", {"Sombras de árboles y vegetación", "Tree and foliage shadows", "Sombras de árvores e vegetação", "Schatten von Bäumen und Vegetation", "Ombre di alberi e vegetazione", "Ombres des arbres et de la végétation"}},
  {"graf.reflejos", {"Reflejos de la carretera", "Road reflections", "Reflexos da pista", "Straßenspiegelungen", "Riflessi della strada", "Reflets de la route"}},
  {"graf.coche", {"Reflejos del coche", "Car reflections", "Reflexos do carro", "Fahrzeugspiegelungen", "Riflessi dell'auto", "Reflets de la voiture"}},
  {"graf.distancia", {"Distancia de dibujado", "Draw distance", "Distância de desenho", "Sichtweite", "Distanza di disegno", "Distance d'affichage"}},
  {"graf.reinicio", {"Se aplica al reiniciar", "Applies on restart", "Vale ao reiniciar", "Gilt nach Neustart", "Si applica al riavvio", "S'applique au redémarrage"}},
  {"val.apagado", {"Desactivado", "Off", "Desativado", "Aus", "Disattivato", "Désactivé"}},
  {"val.original", {"Original", "Original", "Original", "Original", "Originale", "Original"}},
  {"val.natural", {"Natural", "Natural", "Natural", "Natürlich", "Naturale", "Naturel"}},
  {"val.suave", {"Suave", "Soft", "Suave", "Sanft", "Leggero", "Doux"}},
  {"val.corta", {"Corta", "Short", "Curta", "Kurz", "Corta", "Courte"}},
  {"val.media", {"Media", "Medium", "Média", "Mittel", "Media", "Moyenne"}},
  {"val.normal", {"Normal (como el juego)", "Normal (as the game)", "Normal (como o jogo)", "Normal (wie im Spiel)", "Normale (come il gioco)", "Normale (comme le jeu)"}},
  {"val.alta", {"Alta", "High", "Alta", "Hoch", "Alta", "Haute"}},
  {"val.reducida", {"Reducida", "Reduced", "Reduzida", "Reduziert", "Ridotta", "Réduite"}},
  {"val.completo", {"Completo", "Full", "Completo", "Vollständig", "Completo", "Complet"}},
  {"val.cada8", {"Cada 8 fotogramas", "Every 8 frames", "A cada 8 quadros", "Alle 8 Frames", "Ogni 8 fotogrammi", "Toutes les 8 images"}},
  {"val.cada4", {"Cada 4 fotogramas", "Every 4 frames", "A cada 4 quadros", "Alle 4 Frames", "Ogni 4 fotogrammi", "Toutes les 4 images"}},
  {"val.cada2", {"Cada 2 fotogramas", "Every 2 frames", "A cada 2 quadros", "Alle 2 Frames", "Ogni 2 fotogrammi", "Toutes les 2 images"}},
  {"val.cada1", {"Cada fotograma", "Every frame", "A cada quadro", "Jeder Frame", "Ogni fotogramma", "Chaque image"}},
  {"pp.cine", {"Cine", "Cinema", "Cinema", "Kino", "Cinema", "Cinéma"}},
  {"pp.sepia", {"Sepia", "Sepia", "Sépia", "Sepia", "Seppia", "Sépia"}},
  {"pp.noir", {"Noir", "Noir", "Noir", "Noir", "Noir", "Noir"}},
  {"pp.frio", {"Frío", "Cold", "Frio", "Kalt", "Freddo", "Froid"}},
  {"pp.calido", {"Cálido", "Warm", "Quente", "Warm", "Caldo", "Chaud"}},
  {"pp.vivo", {"Vivo", "Vivid", "Vivo", "Lebhaft", "Vivido", "Vif"}},
  {"pp.matrix", {"Matrix", "Matrix", "Matrix", "Matrix", "Matrix", "Matrix"}},
  {"pp.crt", {"CRT", "CRT", "CRT", "CRT", "CRT", "CRT"}},

  // ---- Controles ----------------------------------------------------------------
  {"ctl.teclado", {"Teclado y ratón", "Keyboard & mouse", "Teclado e mouse", "Tastatur & Maus", "Tastiera e mouse", "Clavier et souris"}},
  {"ctl.jugar_teclado", {"Jugar con teclado", "Play with keyboard", "Jogar com teclado", "Mit Tastatur spielen", "Gioca con la tastiera", "Jouer au clavier"}},
  {"ctl.raton", {"Ratón para la cámara (stick derecho)", "Mouse for the camera (right stick)",
                 "Mouse para a câmera (analógico direito)", "Maus für die Kamera (rechter Stick)", "Mouse per la telecamera (levetta destra)", "Souris pour la caméra (stick droit)"}},
  {"ctl.sensibilidad", {"Sensibilidad del ratón", "Mouse sensitivity", "Sensibilidade do mouse", "Mausempfindlichkeit", "Sensibilità del mouse", "Sensibilité de la souris"}},
  {"ctl.teclado_nota", {"El teclado y el mando funcionan a la vez: sus botones se combinan.",
                        "Keyboard and controller work at the same time; their inputs are combined.",
                        "Teclado e controle funcionam ao mesmo tempo; os comandos são combinados.", "Tastatur und Controller funktionieren gleichzeitig; ihre Eingaben werden kombiniert.", "Tastiera e controller funzionano insieme; i loro comandi vengono combinati.", "Le clavier et la manette fonctionnent en même temps ; leurs commandes sont combinées."}},
  {"ctl.mando", {"Mando", "Controller", "Controle", "Controller", "Controller", "Manette"}},
  {"ctl.entrada", {"Sistema de entrada", "Input backend", "Sistema de entrada", "Eingabesystem", "Sistema di input", "Système d'entrée"}},
  {"ctl.sdl", {"SDL (recomendado)", "SDL (recommended)", "SDL (recomendado)", "SDL (empfohlen)", "SDL (consigliato)", "SDL (recommandé)"}},
  {"ctl.guia", {"Botón Guide / PS", "Guide / PS button", "Botão Guide / PS", "Guide-/PS-Taste", "Tasto Guide / PS", "Bouton Guide / PS"}},
  {"ctl.mando_nota", {"SDL reconoce sin configurar los mandos de Xbox y PlayStation. Steam o DS4Windows abiertos "
                      "pueden ocultar el mando: ciérralos. XInput solo sirve para mandos de Xbox.",
                      "SDL recognizes Xbox and PlayStation controllers without setup. Steam or DS4Windows can hide "
                      "the controller while open: close them. XInput only works with Xbox controllers.",
                      "O SDL reconhece controles de Xbox e PlayStation sem configurar. Steam ou DS4Windows abertos "
                      "podem esconder o controle: feche-os. XInput só funciona com controles de Xbox.", "SDL erkennt Xbox- und PlayStation-Controller ohne Einrichtung. Geöffnetes Steam oder DS4Windows kann den Controller verbergen: Schließe sie. XInput funktioniert nur mit Xbox-Controllern.", "SDL riconosce i controller Xbox e PlayStation senza configurarli. Steam o DS4Windows aperti possono nascondere il controller: chiudili. XInput funziona solo con i controller Xbox.", "SDL reconnaît les manettes Xbox et PlayStation sans configuration. Steam ou DS4Windows ouverts peuvent masquer la manette : ferme-les. XInput ne fonctionne qu'avec les manettes Xbox."}},
  {"ctl.mapa", {"Mapa del teclado", "Keyboard map", "Mapa do teclado", "Tastaturbelegung", "Mappa della tastiera", "Disposition du clavier"}},
  {"ctl.boton", {"Botón de Xbox 360", "Xbox 360 button", "Botão do Xbox 360", "Xbox-360-Taste", "Tasto Xbox 360", "Bouton Xbox 360"}},
  {"ctl.tecla", {"Tecla", "Key", "Tecla", "Taste", "Tasto", "Touche"}},
  {"ctl.mapa_nota", {"En menús: Enter selecciona/avanza, Esc vuelve atrás y Retroceso borra. En carrera: WASD/Flechas conducen, Espacio = freno de mano, Shift = nitro, Ctrl = ralentí, Esc = pausa. Pulsa una acción para reasignarla.",
                     "In menus: Enter selects/advances, Esc goes back, and Backspace deletes. In race: WASD/Arrows drive, Space = handbrake, Shift = nitrous, Ctrl = speedbreaker, Esc = pause. Click an action to rebind.",
                     "Nos menus: Enter seleciona/avança, Esc volta e Backspace apaga. Na corrida: WASD/Setas dirigem, Espaço = freio de mão, Shift = nitro, Ctrl = câmera lenta, Esc = pausa.",
                     "Im Menü: Enter bestätigt, Esc geht zurück und Rücktaste löscht. Im Rennen: WASD/Pfeile fahren, Leertaste = Handbremse, Shift = Nitro, Strg = Speedbreaker, Esc = Pause.",
                     "Nei menu: Invio seleziona/avanza, Esc torna indietro e Backspace cancella. In gara: WASD/Frecce guidano, Spazio = freno a mano, Shift = nitro, Ctrl = rallentatore, Esc = pausa.",
                     "Dans les menus : Entrée valide/avance, Échap revient et Retour efface. En course : WASD/Flèches conduisent, Espace = frein à main, Shift = nitro, Ctrl = ralenti, Échap = pause."}},
  {"k.espacio", {"Espacio", "Space", "Espaço", "Leertaste", "Spazio", "Espace"}},
  {"k.retroceso", {"Retroceso", "Backspace", "Backspace", "Rücktaste", "Backspace", "Retour arrière"}},
  {"k.flechas", {"Flechas", "Arrow keys", "Setas", "Pfeiltasten", "Frecce", "Flèches"}},
  {"k.sinasignar", {"Sin asignar", "Unassigned", "Não atribuído", "Nicht belegt", "Non assegnato", "Non assigné"}},
  {"tk.rt", {"Acelerar (RT)", "Accelerate (RT)", "Acelerar (RT)", "Gas (RT)", "Accelera (RT)", "Accélérer (RT)"}},
  {"tk.lt", {"Frenar / Marcha atrás (LT)", "Brake / Reverse (LT)", "Frear / Ré (LT)", "Bremse / Rückwärts (LT)", "Frena / Retromarcia (LT)", "Freiner / Marche arrière (LT)"}},
  {"tk.a", {"A · freno de mano / seleccionar (Enter)", "A · handbrake / select (Enter)", "A · freio de mão / selecionar (Enter)", "A · Handbremse / Bestätigen (Enter)", "A · freno a mano / seleziona (Invio)", "A · frein à main / valider (Entrée)"}},
  {"tk.b", {"B · nitro (N2O) / volver (Esc en menús)", "B · nitrous (N2O) / back (Esc in menus)", "B · nitro (N2O) / voltar (Esc nos menus)", "B · Nitro (N2O) / Zurück (Esc im Menü)", "B · nitro (N2O) / indietro (Esc nei menu)", "B · nitro (N2O) / retour (Échap menus)"}},
  {"tk.x", {"X · ralentí / borrar (Retroceso)", "X · speedbreaker / delete (Backspace)", "X · câmera lenta / apagar (Backspace)", "X · Speedbreaker / Löschen (Rücktaste)", "X · rallentatore / cancella (Backspace)", "X · ralenti / effacer (Retour arrière)"}},
  {"tk.y", {"Y · mirar atrás", "Y · look back", "Y · olhar para trás", "Y · Zurückblicken", "Y · guarda indietro", "Y · regarder derrière"}},
  {"tk.start", {"Start · pausa (Esc en carrera)", "Start · pause (Esc in race)", "Start · pausa (Esc na corrida)", "Start · Pause (Esc im Rennen)", "Start · pausa (Esc in gara)", "Start · pause (Échap en course)"}},
  {"tk.back", {"Back · resetear coche", "Back · reset car", "Back · resetar carro", "Back · Auto zurücksetzen", "Back · riposiziona auto", "Back · réinitialiser voiture"}},
  {"tk.lb", {"LB · pestaña izq. / bajar marcha", "LB · prev tab / shift down", "LB · aba ant. / reduzir marcha", "LB · Tab links / Runterschalten", "LB · scheda prec. / scala marcia", "LB · onglet préc. / rétrograder"}},
  {"tk.rb", {"RB · cambiar cámara / pestaña der.", "RB · change camera / next tab", "RB · mudar câmera / próx. aba", "RB · Kamera wechseln / Tab rechts", "RB · cambia telecamera / scheda succ.", "RB · changer caméra / onglet suiv."}},
  {"tk.stickizq", {"Stick izquierdo · girar", "Left stick · steer", "Analógico esquerdo · virar", "Linker Stick · lenken", "Levetta sinistra · sterzare", "Stick gauche · tourner"}},
  {"tk.stickder", {"Stick derecho · cámara", "Right stick · camera", "Analógico direito · câmera", "Rechter Stick · Kamera", "Levetta destra · telecamera", "Stick droit · caméra"}},
  {"tk.pulsarizq", {"Stick izq. · cambiar canción (EA Trax)", "Left stick click · EA Trax next", "Clique analógico esq. · EA Trax", "Linker Stick · EA Trax nächster Titel", "Clic levetta sin. · EA Trax", "Clic stick gauche · EA Trax"}},
  {"tk.pulsarder", {"Stick der. · vista", "Right stick click", "Clique do analógico direito", "Rechten Stick drücken", "Pressione levetta destra", "Clic du stick droit"}},
  {"tk.cruceta", {"Cruceta", "D-pad", "Direcional", "Steuerkreuz", "Croce direzionale", "Croix directionnelle"}},

  // ---- Audio --------------------------------------------------------------------
  {"audio.titulo", {"Sonido", "Sound", "Som", "Ton", "Suono", "Son"}},
  {"audio.silenciar", {"Silenciar el audio", "Mute audio", "Silenciar o áudio", "Ton stummschalten", "Disattiva l'audio", "Couper le son"}},
  {"audio.nota", {"El volumen de la música, los efectos y las voces se ajusta en el menú de opciones del propio "
                  "juego. El sonido sale por el dispositivo predeterminado del sistema.",
                  "Music, effects and voice volume are set in the game's own options menu. Sound plays through "
                  "the system default device.",
                  "O volume da música, efeitos e vozes é ajustado no menu de opções do próprio jogo. O som sai "
                  "pelo dispositivo padrão do sistema.", "Die Lautstärke von Musik, Effekten und Stimmen stellst du im Optionsmenü des Spiels ein. Der Ton läuft über das Standardgerät des Systems.", "Il volume di musica, effetti e voci si regola nel menu opzioni del gioco. L'audio esce dal dispositivo predefinito del sistema.", "Le volume de la musique, des effets et des voix se règle dans le menu des options du jeu. Le son passe par le périphérique par défaut du système."}},

  // ---- Configuracion ------------------------------------------------------------
  {"cfg.idioma", {"Idioma", "Language", "Idioma", "Sprache", "Lingua", "Langue"}},
  {"cfg.idioma_auto", {"Automático (el del sistema)", "Automatic (system)", "Automático (do sistema)", "Automatisch (System)", "Automatica (sistema)", "Automatique (système)"}},
  {"cfg.inicio", {"Inicio", "Startup", "Inicialização", "Start", "Avvio", "Démarrage"}},
  {"cfg.lanzador", {"Mostrar este lanzador al iniciar", "Show this launcher at startup",
                    "Mostrar este launcher ao iniciar", "Diesen Launcher beim Start anzeigen", "Mostra questo launcher all'avvio", "Afficher ce lanceur au démarrage"}},
  {"cfg.lanzador_nota", {"Si lo desactivas, el juego arrancará directamente. Para recuperarlo, borra nfsmw.toml "
                         "o pon nfsmw_lanzador = true en él.",
                         "If you turn it off, the game will start directly. To bring it back, delete nfsmw.toml "
                         "or set nfsmw_lanzador = true in it.",
                         "Se desativar, o jogo iniciará direto. Para recuperá-lo, apague nfsmw.toml ou coloque "
                         "nfsmw_lanzador = true nele.", "Wenn du ihn ausschaltest, startet das Spiel direkt. Um ihn zurückzuholen, lösche nfsmw.toml oder setze darin nfsmw_lanzador = true.", "Se lo disattivi, il gioco partirà direttamente. Per riaverlo, elimina nfsmw.toml o imposta nfsmw_lanzador = true al suo interno.", "Si tu le désactives, le jeu démarrera directement. Pour le retrouver, supprime nfsmw.toml ou mets nfsmw_lanzador = true dedans."}},
  {"cfg.carpetas", {"Carpetas", "Folders", "Pastas", "Ordner", "Cartelle", "Dossiers"}},
  {"cfg.recuperacion", {"Recuperación y modo seguro", "Recovery and safe mode", "Recuperação e modo seguro", "Wiederherstellung und abgesicherter Modus", "Ripristino e modalità provvisoria", "Récupération et mode sans échec"}},
  {"btn.modo_seguro", {"Modo seguro (720p · 30 FPS)", "Safe mode (720p · 30 FPS)", "Modo seguro (720p · 30 FPS)", "Abgesicherter Modus (720p · 30 FPS)", "Modalità provvisoria (720p · 30 FPS)", "Mode sans échec (720p · 30 FPS)"}},
  {"btn.restaurar_ajustes", {"Restaurar ajustes", "Reset settings", "Restaurar ajustes", "Einstellungen zurücksetzen", "Ripristina impostazioni", "Réinitialiser les paramètres"}},
  {"cfg.modo_seguro_nota", {"Aplica 1280×720 en ventana, 30 FPS y ajustes conservadores si el juego falla al arrancar.",
                            "Applies 1280×720 windowed, 30 FPS and conservative settings if the game fails to start.",
                            "Aplica 1280×720 em janela, 30 FPS e ajustes conservadores se o jogo falhar ao iniciar.",
                            "Setzt 1280×720 im Fenster, 30 FPS und konservative Einstellungen bei Startproblemen.",
                            "Applica 1280×720 in finestra, 30 FPS e impostazioni conservative in caso di errori all'avvio.",
                            "Applique 1280×720 fenêtré, 30 FPS et des réglages sûrs en cas d'échec au démarrage."}},
  {"aviso.modo_seguro", {"El arranque anterior falló: se activó el modo seguro (720p · 30 FPS).",
                         "Previous launch failed: safe mode (720p · 30 FPS) was activated.",
                         "O início anterior falhou: modo seguro (720p · 30 FPS) ativado.",
                         "Vorheriger Start fehlgeschlagen: Abgesicherter Modus (720p · 30 FPS) aktiviert.",
                         "Avvio precedente non riuscito: modalità provvisoria (720p · 30 FPS) attivata.",
                         "Le démarrage précédent a échoué : mode sans échec (720p · 30 FPS) activé."}},
  {"ed.sin_modulo", {"Falta el módulo compilado para esta edición",
                     "Compiled module for this edition is missing",
                     "Falta o módulo compilado para esta edição",
                     "Das kompilierte Modul für diese Edition fehlt",
                     "Manca il modulo compilato per questa edizione",
                     "Le module compilé pour cette édition est manquant"}},

  // ---- Acerca de ----------------------------------------------------------------
  {"acerca.texto", {"Recompilación estática nativa de Need for Speed: Most Wanted (2005) para Xbox 360. El código "
                    "PowerPC del juego se traduce a C++ antes de compilar y se ejecuta como código nativo: no es un "
                    "emulador.",
                    "A native static recompilation of Need for Speed: Most Wanted (2005) for Xbox 360. The game's "
                    "PowerPC code is translated to C++ ahead of time and runs as native code: it is not an "
                    "emulator.",
                    "Recompilação estática nativa de Need for Speed: Most Wanted (2005) para Xbox 360. O código "
                    "PowerPC do jogo é traduzido para C++ antes de compilar e roda como código nativo: não é um "
                    "emulador.", "Eine native statische Rekompilierung von Need for Speed: Most Wanted (2005) für Xbox 360. Der PowerPC-Code des Spiels wird vorab in C++ übersetzt und läuft als nativer Code: Es ist kein Emulator.", "Una ricompilazione statica nativa di Need for Speed: Most Wanted (2005) per Xbox 360. Il codice PowerPC del gioco viene tradotto in C++ prima della compilazione e gira come codice nativo: non è un emulatore.", "Une recompilation statique native de Need for Speed: Most Wanted (2005) pour Xbox 360. Le code PowerPC du jeu est traduit en C++ à l'avance et s'exécute en code natif : ce n'est pas un émulateur."}},
  {"acerca.base", {"Proyecto Most Wanted ReLifted para Windows x64 con renderizador Vulkan 1.1 y ReXGlue, 100% local y gratuito. Avisos de terceros en THIRD_PARTY_NOTICES.md.", "Most Wanted ReLifted for Windows x64 with Vulkan 1.1 renderer and ReXGlue, 100% local and free. Third-party notices in THIRD_PARTY_NOTICES.md.", "Most Wanted ReLifted para Windows x64 com renderizador Vulkan 1.1 e ReXGlue, 100% local e gratuito.", "Most Wanted ReLifted für Windows x64 mit Vulkan-1.1-Renderer und ReXGlue, 100% lokal und kostenlos.", "Most Wanted ReLifted per Windows x64 con renderer Vulkan 1.1 e ReXGlue, 100% locale e gratuito.", "Most Wanted ReLifted pour Windows x64 avec moteur Vulkan 1.1 et ReXGlue, 100% local et gratuit."}},
  {"acerca.legal", {"Necesitas tu propia copia del juego: este proyecto no incluye ni distribuye datos del juego. "
                    "Need for Speed y Most Wanted son marcas de Electronic Arts; este proyecto no está afiliado a "
                    "EA. Código bajo licencia GPLv3.",
                    "You need your own copy of the game: this project does not include or distribute any game "
                    "data. Need for Speed and Most Wanted are trademarks of Electronic Arts; this project is not "
                    "affiliated with EA. Code licensed under GPLv3.",
                    "Você precisa da sua própria cópia do jogo: este projeto não inclui nem distribui dados do "
                    "jogo. Need for Speed e Most Wanted são marcas da Electronic Arts; este projeto não é afiliado "
                    "à EA. Código sob licença GPLv3.", "Du brauchst deine eigene Kopie des Spiels: Dieses Projekt enthält und verbreitet keine Spieldaten. Need for Speed und Most Wanted sind Marken von Electronic Arts; dieses Projekt steht in keiner Verbindung zu EA. Code unter GPLv3-Lizenz.", "Ti serve una tua copia del gioco: questo progetto non include né distribuisce dati del gioco. Need for Speed e Most Wanted sono marchi di Electronic Arts; questo progetto non è affiliato a EA. Codice con licenza GPLv3.", "Tu as besoin de ta propre copie du jeu : ce projet n'inclut ni ne distribue aucune donnée du jeu. Need for Speed et Most Wanted sont des marques d'Electronic Arts ; ce projet n'est pas affilié à EA. Code sous licence GPLv3."}},

  // ---- Logros -------------------------------------------------------------------
  {"log.titulo", {"Logros de Xbox 360", "Xbox 360 Achievements", "Conquistas do Xbox 360", "Xbox 360-Erfolge", "Obiettivi Xbox 360", "Succès Xbox 360"}},
  {"log.sin_juego", {"Selecciona primero tu copia del juego en Inicio para cargar la lista de logros.",
                     "Select your game copy in Home first to load the achievement list.",
                     "Selecione primeiro sua cópia do jogo em Início para carregar a lista de conquistas.",
                     "Wähle zuerst deine Spielkopie unter Start, um die Erfolgsliste zu laden.",
                     "Seleziona prima la tua copia del gioco in Home per caricare l'elenco degli obiettivi.",
                     "Sélectionne d'abord ta copie du jeu dans Accueil pour charger la liste des succès."}},
  {"log.error", {"No se pudieron leer los logros del ejecutable (default.xex) de esta copia.",
                 "Could not read achievements from this copy's executable (default.xex).",
                 "Não foi possível ler as conquistas do executável (default.xex) desta cópia.",
                 "Erfolge konnten nicht aus der ausführbaren Datei (default.xex) dieser Kopie gelesen werden.",
                 "Impossibile leggere gli obiettivi dall'eseguibile (default.xex) di questa copia.",
                 "Impossible de lire les succès depuis l'exécutable (default.xex) de cette copie."}},
  {"log.ninguno", {"Esta copia no contiene logros registrados.",
                   "This copy does not contain any registered achievements.",
                   "Esta cópia não contém conquistas registradas.",
                   "Diese Kopie enthält keine registrierten Erfolge.",
                   "Questa copia non contiene obiettivi registrati.",
                   "Cette copie ne contient aucun succès enregistré."}},
  {"log.desbloqueados", {"conseguidos", "unlocked", "desbloqueadas", "freigeschaltet", "sbloccati", "débloqués"}},
  {"log.filtro_todos", {"Todos", "All", "Todas", "Alle", "Tutti", "Tous"}},
  {"log.filtro_conseguidos", {"Conseguidos", "Unlocked", "Desbloqueadas", "Freigeschaltet", "Sbloccati", "Débloqués"}},
  {"log.filtro_pendientes", {"Pendientes", "Locked", "Pendentes", "Gesperrt", "Bloccati", "Verrouillés"}},
  {"log.estado_conseguido", {"Conseguido", "Unlocked", "Desbloqueada", "Freigeschaltet", "Sbloccato", "Débloqué"}},
  {"log.estado_pendiente", {"Pendiente", "Locked", "Pendente", "Gesperrt", "Bloccato", "Verrouillé"}},
  {"log.sin_resultados", {"No hay logros en esta categoría.",
                          "No achievements in this category.",
                          "Não há conquistas nesta categoria.",
                          "Keine Erfolge in dieser Kategorie.",
                          "Nessun obiettivo in questa categoria.",
                          "Aucun succès dans cette catégorie."}},
  {"log.desbloqueado_el", {"Conseguido el", "Unlocked on", "Desbloqueada em", "Freigeschaltet am", "Sbloccato il", "Débloqué le"}},
  {"log.carpeta", {"Carpeta de logros", "Achievements folder", "Pasta de conquistas", "Erfolge-Ordner", "Cartella obiettivi", "Dossier des succès"}},
  {"log.nota", {"El progreso se guarda automáticamente en tu PC al jugar. Durante la partida también puedes abrir la lista de logros en cualquier momento pulsando F7.",
                "Progress is saved automatically on your PC while playing. You can also open the achievement list in-game at any time by pressing F7.",
                "O progresso é salvo automaticamente no seu PC ao jogar. Durante o jogo você também pode abrir a lista de conquistas a qualquer momento pressionando F7.",
                "Der Fortschritt wird beim Spielen automatisch auf deinem PC gespeichert. Im Spiel kannst du die Erfolgsliste jederzeit mit F7 öffnen.",
                "I progressi vengono salvati automaticamente sul PC mentre giochi. In partita puoi anche aprire l'elenco degli obiettivi in qualsiasi momento premendo F7.",
                "La progression est enregistrée automatiquement sur ton PC en jouant. En partie, tu peux aussi ouvrir la liste des succès à tout moment avec F7."}},
  {"btn.ir_inicio", {"Ir a Inicio", "Go to Home", "Ir para Início", "Zu Start", "Vai a Home", "Aller à l'accueil"}},
};
// clang-format on

const std::unordered_map<std::string_view, const Texto*>& Indice() {
  static const auto indice = [] {
    std::unordered_map<std::string_view, const Texto*> m;
    for (const auto& t : kTextos) m.emplace(t.clave, &t);
    return m;
  }();
  return indice;
}

constexpr const char* kCodigos[kNumIdiomas] = {"es", "en", "pt", "de", "it", "fr"};
constexpr const char* kNombres[kNumIdiomas] = {"Español", "English", "Português", "Deutsch", "Italiano",
                                               "Français"};

int DelSistema() {
#ifdef _WIN32
  // Idioma primario = los 10 bits bajos del LANGID: 0x0A espanol, 0x16 portugues, 0x07 aleman, 0x10 italiano y
  // 0x0C frances.
  switch (GetUserDefaultUILanguage() & 0x3FF) {
    case 0x0A:
      return 0;
    case 0x16:
      return 2;
    case 0x07:
      return 3;
    case 0x10:
      return 4;
    case 0x0C:
      return 5;
    default:
      return 1;
  }
#else
  const char* lang = std::getenv("LANG");
  if (!lang) return 1;
  for (int i = 0; i < kNumIdiomas; ++i)
    if (std::strncmp(lang, kCodigos[i], 2) == 0) return i;
  return 1;
#endif
}


}  // namespace

int Actual() {
  const std::string v = REXCVAR_GET(nfsmw_idioma);
  for (int i = 0; i < kNumIdiomas; ++i)
    if (v == kCodigos[i]) return i;
  if (v != "system") return 1;
  static const int sistema = DelSistema();
  return sistema;
}

void Elegir(int idioma) {
  rex::cvar::SetFlagByName("nfsmw_idioma", idioma >= 0 && idioma < kNumIdiomas ? kCodigos[idioma] : "system");
}

const char* T(const char* clave) {
  const auto& indice = Indice();
  const auto it = indice.find(clave);
  return it == indice.end() ? clave : it->second->t[Actual()];
}

const char* Nombre(int idioma) { return idioma >= 0 && idioma < kNumIdiomas ? kNombres[idioma] : ""; }

}  // namespace nfsmw::idioma
