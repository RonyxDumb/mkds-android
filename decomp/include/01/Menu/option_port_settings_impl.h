// Included once, at the end of src/01/Menu/option_select_menu.c (the port build compiles only the units the game links).
// The port's settings in the game's own Options menu (Options > Settings): after the game's page (Sound, Locate
// Friend) come pages of two rows each, drawn with the page's own cells (rows, arrows, highlight) and its font. The
// values are labels printed where the game's value cells are; the top screen's "About" box describes the chosen row.
// The app reads the saved values back (port/platform/os.c) and keeps them in its preferences; the rows that need the
// app (an editor, a file picker) ask it through port_request_action.
#ifdef PLATFORM_PORT

#include "01/Menu/option_select_menu.h"
#include "01/Menu/option_port_settings.h"
#include "Main/Graphics/layout_entry_angle.h"
#include "Main/Graphics/layout_rect_table.h"
#include "Main/Graphics/oam.h"
#include "Main/Sound/sound_seq.h"
#include "Main/System/input_slots.h"
#include "Main/Menu/txt_system.h"
#include "Main/Kart/karts.h"
#include "Main/Save/mission_record.h"
#include "Main/Graphics/font_and_player_character.h"
#include "Main/System/archive_slots.h"
#include "Main/Race/graphic_file_loaders_and_matrix2x2.h"

void port_log(const char *fmt, ...);
void port_settings_saved(const u8 *settings);
void port_request_action(int action);
extern u8 g_port_settings[64];
extern int g_port_language;

// The settings' bytes (the app's MainActivity.settingsBytes uses the same numbers).
enum {
    S_LANGUAGE,     // 1 English .. 5 Spanish
    S_STEERING,     // 0 stick, 1 D-pad, 2 tilt
    S_AUTO_ACCEL,
    S_BUTTON_SIZE,  // 0..3
    S_OPACITY,      // 0..2
    S_HAPTICS,
    S_MENU_BUTTONS, // 0 none, 1 L / R, 2 all
    S_LOOK_BACK,
    S_DPAD_A,
    S_FRAME_RATE,   // 0 60 fps, 1 the display's
    S_RESOLUTION,   // 0 auto, 1..4, 5 for 8x
    S_TEXTURES,     // 0..2
    S_MENU_SCREENS, // 0 both side by side, 1 the touch screen, 2 one screen made of both
    S_MAP_SIZE,     // 0 hidden, 1..3
    S_MAP_CORNER,   // 0..3
    S_RANKING,
    S_DRAW,         // 0..2
    S_FPS,
    S_SHY_GUY,      // a row of HH_color.NCLR
    S_UNLOCK,
    S_ICON,
    S_STICK,        // 0 fixed, 1 floating
    S_BIG_DRIFT,
    S_TOUCH_ALWAYS,
    S_SETTINGS_BUTTON,
    S_VOLUME,
    S_CPU_SHY_GUY,
    S_MUSIC_VOLUME,
    S_SOUND_VOLUME,
    S_VERSION_MAJOR = 30,
    S_VERSION_MINOR = 31,
    S_QUALITY = 32, // 0 DS, 1 high, 2 ultra (port/platform/gl/post.c)
    S_ZONE_LIGHT = 51, // 0 off, 1 smooth, 2 cel shading (port/platform/gl/gl3d.c, issue #120)
    S_SKY_GLOW = 52,   // 0 off, 1 on
};

// What the app does for a row (port_request_action).
enum {
    A_EDIT_LAYOUT = 1,
    A_GAMEPAD,
    A_EXPORT_SAVE,
    A_IMPORT_SAVE,
    A_MODS,
    A_SHARE_LOG,
    A_RESTART,
    A_UPDATES,
    A_EMBLEM,
    A_SM64_ROM = 10,   // also the PC menu bar's (port/platform/windows/pc_ui.h)
    A_SOUND_TEST = 11,
};

enum { ROW_VALUE, ROW_ACTION, ROW_INFO };

// One row: its kind, setting (or action), and its texts in the game's five languages (English, French, German,
// Italian, Spanish). The values are separated by '|'.
typedef struct PortSettingRow {
    u8 mKind;
    u8 mId;
    u8 mCount;
    u8 mRestart; // the game restarts after OK to apply it
    const char *mName[5];
    const char *mValues[5];
    const char *mAbout[5];
} PortSettingRow;

#define ONOFF {"ON|OFF", "OUI|NON", "AN|AUS", "SÌ|NO", "SÍ|NO"}
#define OPEN {"OPEN", "OUVRIR", "ÖFFNEN", "APRI", "ABRIR"}

// The on/off settings show ON first: their value index is 1 - the byte.
static const PortSettingRow sRows[] = {
    {ROW_VALUE, S_STEERING, 3, 0,
     {"STEERING", "DIRECTION", "LENKEN", "STERZO", "DIRECCIÓN"},
     {"STICK|D-PAD|TILT", "STICK|CROIX|INCLINAISON", "STICK|STEUERKREUZ|NEIGEN", "STICK|CROCE|INCLINAZIONE",
      "STICK|CRUCETA|INCLINACIÓN"},
     {"Stick: a virtual stick. D-pad: a cross.\nTilt: hold the phone like a wheel; in races\nonly the wheel, L and R are shown.",
      "Stick : un stick virtuel. Croix : une croix.\nInclinaison : tenez le téléphone comme un\nvolant ; en course, seuls le volant, L et R.",
      "Stick: ein virtueller Stick. Steuerkreuz.\nNeigen: das Telefon wie ein Lenkrad halten;\nim Rennen nur das Lenkrad, L und R.",
      "Stick: una levetta virtuale. Croce: una croce.\nInclinazione: tieni il telefono come un\nvolante; in gara solo il volante, L e R.",
      "Stick: una palanca virtual. Cruceta: una cruz.\nInclinación: sujeta el teléfono como un\nvolante; en carrera solo el volante, L y R."}},
    {ROW_VALUE, S_AUTO_ACCEL, 2, 0,
     {"AUTO-ACCELERATE", "ACCÉL. AUTO", "AUTO-GAS", "ACCELERAZ. AUTO", "ACELERAR AUTO"},
     ONOFF,
     {"A is held for you in races; B still brakes.", "A est maintenu en course ; B freine toujours.",
      "A wird im Rennen gehalten; B bremst weiter.", "A resta premuto in gara; B frena ancora.",
      "A se mantiene en carrera; B sigue frenando."}},
    {ROW_VALUE, S_STICK, 2, 0,
     {"STICK", "STICK", "STICK", "LEVETTA", "PALANCA"},
     {"FIXED|FLOATING", "FIXE|FLOTTANT", "FEST|FREI", "FISSA|MOBILE", "FIJA|FLOTANTE"},
     {"Floating: the stick starts where you touch.", "Flottant : le stick part de votre doigt.",
      "Frei: der Stick beginnt, wo du berührst.", "Mobile: la levetta parte dove tocchi.",
      "Flotante: la palanca empieza donde tocas."}},
    {ROW_VALUE, S_BIG_DRIFT, 2, 0,
     {"DRIFT BUTTON", "BOUTON DÉRAPAGE", "DRIFT-TASTE", "TASTO DERAPATA", "BOTÓN DERRAPE"},
     {"ABOVE A|LARGE", "AU-DESSUS DE A|GRAND", "ÜBER A|GROSS", "SOPRA A|GRANDE", "SOBRE A|GRANDE"},
     {"R, the drift button: above A, or large and\napart for the other thumb.",
      "R, le dérapage : au-dessus de A, ou grand\net à part pour l'autre pouce.",
      "R, die Drift-Taste: über A, oder groß und\nabseits für den anderen Daumen.",
      "R, la derapata: sopra A, oppure grande e\na parte per l'altro pollice.",
      "R, el derrape: sobre A, o grande y aparte\npara el otro pulgar."}},
    {ROW_VALUE, S_BUTTON_SIZE, 4, 0,
     {"BUTTON SIZE", "TAILLE BOUTONS", "TASTENGRÖSSE", "DIMENS. TASTI", "TAMAÑO BOTONES"},
     {"S|M|L|XL", "S|M|L|XL", "S|M|L|XL", "S|M|L|XL", "S|M|L|XL"},
     {"The size of the touch buttons.", "La taille des boutons tactiles.", "Die Größe der Touch-Tasten.",
      "La dimensione dei tasti touch.", "El tamaño de los botones táctiles."}},
    {ROW_VALUE, S_OPACITY, 3, 0,
     {"BUTTON OPACITY", "OPACITÉ", "DECKKRAFT", "OPACITÀ TASTI", "OPACIDAD"},
     {"LOW|MEDIUM|HIGH", "FAIBLE|MOYENNE|FORTE", "NIEDRIG|MITTEL|HOCH", "BASSA|MEDIA|ALTA", "BAJA|MEDIA|ALTA"},
     {"How visible the touch buttons are.", "La visibilité des boutons tactiles.", "Wie sichtbar die Touch-Tasten sind.",
      "Quanto sono visibili i tasti touch.", "Cuánto se ven los botones táctiles."}},
    {ROW_VALUE, S_HAPTICS, 2, 0,
     {"VIBRATION", "VIBRATION", "VIBRATION", "VIBRAZIONE", "VIBRACIÓN"},
     ONOFF,
     {"A short vibration when a button is touched.", "Une courte vibration au toucher d'un bouton.",
      "Kurze Vibration beim Berühren einer Taste.", "Una breve vibrazione al tocco di un tasto.",
      "Una breve vibración al tocar un botón."}},
    {ROW_VALUE, S_MENU_BUTTONS, 3, 0,
     {"MENU BUTTONS", "BOUTONS MENUS", "MENÜ-TASTEN", "TASTI NEI MENU", "BOTONES MENÚS"},
     {"NONE|L / R|ALL", "AUCUN|L / R|TOUS", "KEINE|L / R|ALLE", "NESSUNO|L / R|TUTTI", "NINGUNO|L / R|TODOS"},
     {"Buttons shown in the menus too, for mods\nwhose menus use L and R or the stick.",
      "Boutons aussi dans les menus, pour les mods\ndont les menus utilisent L et R ou le stick.",
      "Tasten auch in den Menüs, für Mods, deren\nMenüs L und R oder den Stick nutzen.",
      "Tasti anche nei menu, per le mod i cui\nmenu usano L e R o la levetta.",
      "Botones también en los menús, para mods\ncuyos menús usan L y R o la palanca."}},
    {ROW_VALUE, S_TOUCH_ALWAYS, 2, 0,
     {"TOUCH + GAMEPAD", "TACTILE + MANETTE", "TOUCH + GAMEPAD", "TOUCH + GAMEPAD", "TÁCTIL + MANDO"},
     ONOFF,
     {"The touch buttons stay with a gamepad\nconnected.", "Les boutons tactiles restent avec une\nmanette connectée.",
      "Die Touch-Tasten bleiben mit einem\nGamepad.", "I tasti touch restano con un gamepad\ncollegato.",
      "Los botones táctiles siguen con un mando\nconectado."}},
    {ROW_VALUE, S_SETTINGS_BUTTON, 2, 0,
     {"SETTINGS BUTTON", "BOUTON RÉGLAGES", "EINSTELL.-TASTE", "TASTO IMPOSTAZ.", "BOTÓN AJUSTES"},
     ONOFF,
     {"A gear button on screen that opens the\napp's settings, also during races.",
      "Un bouton engrenage à l'écran qui ouvre\nles réglages, même en course.",
      "Ein Zahnrad-Knopf, der die Einstellungen\nöffnet, auch im Rennen.",
      "Un tasto ingranaggio sullo schermo che apre\nle impostazioni, anche in gara.",
      "Un botón de engranaje que abre los\najustes, también en carrera."}},
    {ROW_VALUE, S_VOLUME, 5, 0,
     {"GAME VOLUME", "VOLUME DU JEU", "SPIEL-LAUTSTÄRKE", "VOLUME GIOCO", "VOLUMEN JUEGO"},
     {"0%|25%|50%|75%|100%", "0%|25%|50%|75%|100%", "0%|25%|50%|75%|100%", "0%|25%|50%|75%|100%",
      "0%|25%|50%|75%|100%"},
     {"The volume of the game's music and sounds.", "Le volume de la musique et des sons.",
      "Die Lautstärke von Musik und Geräuschen.", "Il volume di musica ed effetti del gioco.",
      "El volumen de la música y los sonidos."}},
    {ROW_VALUE, S_MUSIC_VOLUME, 5, 0,
     {"MUSIC VOLUME", "VOLUME MUSIQUE", "MUSIK", "VOLUME MUSICA", "VOLUMEN MÚSICA"},
     {"100%|75%|50%|25%|0%", "100%|75%|50%|25%|0%", "100%|75%|50%|25%|0%", "100%|75%|50%|25%|0%",
      "100%|75%|50%|25%|0%"},
     {"The volume of the music, apart from the\nsound effects.", "Le volume de la musique, à part des\neffets sonores.",
      "Die Lautstärke der Musik, getrennt von\nden Geräuschen.", "Il volume della musica, separato dagli\neffetti sonori.",
      "El volumen de la música, aparte de los\nefectos de sonido."}},
    {ROW_VALUE, S_SOUND_VOLUME, 5, 0,
     {"SOUND VOLUME", "VOLUME EFFETS", "GERÄUSCHE", "VOLUME EFFETTI", "VOLUMEN EFECTOS"},
     {"100%|75%|50%|25%|0%", "100%|75%|50%|25%|0%", "100%|75%|50%|25%|0%", "100%|75%|50%|25%|0%",
      "100%|75%|50%|25%|0%"},
     {"The volume of the sound effects (engines,\nitems, voices).", "Le volume des effets sonores (moteurs,\nobjets, voix).",
      "Die Lautstärke der Geräusche (Motoren,\nItems, Stimmen).", "Il volume degli effetti sonori (motori,\noggetti, voci).",
      "El volumen de los efectos (motores,\nobjetos, voces)."}},
    {ROW_ACTION, A_SOUND_TEST, 1, 0,
     {"SOUND TEST", "TEST SON", "SOUNDTEST", "SOUND TEST", "PRUEBA SONIDO"},
     OPEN,
     {"Every music and jingle of the game, its\nnotes shown on a piano roll.",
      "Toutes les musiques du jeu, leurs notes\nsur un piano roll.",
      "Alle Musikstücke des Spiels, ihre Noten\nals Piano-Roll.",
      "Tutte le musiche del gioco, con le note\nsu un piano roll.",
      "Todas las músicas del juego, sus notas\nen un piano roll."}},
    {ROW_ACTION, A_EDIT_LAYOUT, 1, 0,
     {"BUTTON LAYOUT", "DISPOSITION", "TASTEN-LAYOUT", "DISPOSIZIONE", "DISPOSICIÓN"},
     {"EDIT", "MODIFIER", "ÄNDERN", "MODIFICA", "EDITAR"},
     {"Move and resize the touch buttons.", "Déplacer et redimensionner les boutons.",
      "Touch-Tasten verschieben und skalieren.", "Sposta e ridimensiona i tasti touch.",
      "Mover y cambiar el tamaño de los botones."}},
    {ROW_ACTION, A_GAMEPAD, 1, 0,
     {"GAMEPAD", "MANETTE", "GAMEPAD", "GAMEPAD", "MANDO"},
     {"MAP BUTTONS", "TOUCHES", "TASTEN", "ASSEGNA TASTI", "ASIGNAR"},
     {"Choose which gamepad button is each DS\nbutton. L + R + X opens the Options.",
      "Choisir quelle touche de la manette est\nchaque touche DS.",
      "Wähle, welche Gamepad-Taste welche\nDS-Taste ist.",
      "Scegli quale tasto del gamepad è ogni\ntasto del DS.",
      "Elige qué botón del mando es cada botón\ndel DS."}},
    {ROW_VALUE, S_LOOK_BACK, 2, 0,
     {"X LOOKS BACK", "X: RÉTROVISEUR", "X: RÜCKBLICK", "X: GUARDA DIETRO", "X: MIRAR ATRÁS"},
     ONOFF,
     {"In races X turns the camera round; L still\nuses the item.",
      "En course, X tourne la caméra ; L utilise\ntoujours l'objet.",
      "Im Rennen dreht X die Kamera; L nutzt\nweiter das Item.",
      "In gara X gira la telecamera; L usa ancora\nl'oggetto.",
      "En carrera X gira la cámara; L sigue\nusando el objeto."}},
    {ROW_VALUE, S_DPAD_A, 2, 0,
     {"D-PAD OK = A", "OK CROIX = A", "OK-TASTE = A", "OK CROCE = A", "OK CRUCETA = A"},
     ONOFF,
     {"For TV remotes: the OK button presses A.", "Pour les télécommandes : OK appuie sur A.",
      "Für TV-Fernbedienungen: OK drückt A.", "Per i telecomandi TV: OK preme A.",
      "Para mandos de TV: OK pulsa A."}},
    {ROW_VALUE, S_LANGUAGE, 5, 1,
     {"LANGUAGE", "LANGUE", "SPRACHE", "LINGUA", "IDIOMA"},
     {"ENGLISH|FRANÇAIS|DEUTSCH|ITALIANO|ESPAÑOL", "ENGLISH|FRANÇAIS|DEUTSCH|ITALIANO|ESPAÑOL",
      "ENGLISH|FRANÇAIS|DEUTSCH|ITALIANO|ESPAÑOL", "ENGLISH|FRANÇAIS|DEUTSCH|ITALIANO|ESPAÑOL",
      "ENGLISH|FRANÇAIS|DEUTSCH|ITALIANO|ESPAÑOL"},
     {"The game's language. The game restarts\nafter OK (progress is saved).",
      "La langue du jeu. Le jeu redémarre après\nOK (la progression est sauvegardée).",
      "Die Sprache des Spiels. Das Spiel startet\nnach OK neu (Fortschritt bleibt).",
      "La lingua del gioco. Il gioco si riavvia\ndopo OK (i progressi sono salvati).",
      "El idioma del juego. El juego se reinicia\ntras OK (el progreso se guarda)."}},
    {ROW_VALUE, S_FRAME_RATE, 2, 0,
     {"FRAME RATE", "IMAGES/S", "BILDRATE", "FRAME RATE", "FOTOGRAMAS"},
     {"60 FPS|DISPLAY MAX", "60 IPS|MAX ÉCRAN", "60 FPS|DISPLAY-MAX", "60 FPS|MAX SCHERMO", "60 FPS|MÁX PANTALLA"},
     {"Display max draws extra frames on 90, 120\nand 144 Hz displays. 60 saves battery.",
      "Max écran ajoute des images sur les écrans\n90, 120 et 144 Hz. 60 économise la batterie.",
      "Display-Max zeichnet Zwischenbilder auf 90,\n120 und 144 Hz. 60 spart Akku.",
      "Max schermo aggiunge frame sugli schermi\na 90, 120 e 144 Hz. 60 risparmia batteria.",
      "Máx pantalla añade fotogramas en pantallas\nde 90, 120 y 144 Hz. 60 ahorra batería."}},
    {ROW_VALUE, S_RESOLUTION, 6, 0,
     {"3D RESOLUTION", "RÉSOLUTION 3D", "3D-AUFLÖSUNG", "RISOLUZIONE 3D", "RESOLUCIÓN 3D"},
     {"AUTO|1×|2×|3×|4×|8×", "AUTO|1×|2×|3×|4×|8×", "AUTO|1×|2×|3×|4×|8×", "AUTO|1×|2×|3×|4×|8×",
      "AUTO|1×|2×|3×|4×|8×"},
     {"How sharp the 3D is, in DS screens. Lower\nsaves battery.",
      "La netteté de la 3D, en écrans DS. Plus bas\néconomise la batterie.",
      "Wie scharf das 3D ist, in DS-Bildschirmen.\nNiedriger spart Akku.",
      "Quanto è nitido il 3D, in schermi DS. Più\nbasso risparmia batteria.",
      "La nitidez del 3D, en pantallas DS. Más\nbajo ahorra batería."}},
    {ROW_VALUE, S_TEXTURES, 3, 0,
     {"TEXTURES", "TEXTURES", "TEXTUREN", "TEXTURE", "TEXTURAS"},
     {"ORIGINAL|SMOOTH|HD", "ORIGINAL|LISSE|HD", "ORIGINAL|GLATT|HD", "ORIGINALI|SMUSSATE|HD", "ORIGINAL|SUAVE|HD"},
     {"The textures as on the DS, filtered, or\nscaled up (HD).", "Les textures comme sur DS, filtrées, ou\nagrandies (HD).",
      "Texturen wie auf dem DS, gefiltert oder\nhochskaliert (HD).", "Le texture come sul DS, filtrate o\ningrandite (HD).",
      "Las texturas como en DS, filtradas o\nampliadas (HD)."}},
    {ROW_VALUE, S_QUALITY, 3, 0,
     {"QUALITY", "QUALITÉ", "QUALITÄT", "QUALITÀ", "CALIDAD"},
     {"DS|HIGH|ULTRA", "DS|HAUTE|ULTRA", "DS|HOCH|ULTRA", "DS|ALTA|ULTRA", "DS|ALTA|ULTRA"},
     {"Ray-traced sun shadows, ambient\nocclusion, glow and smooth edges in\nraces. Ultra needs a fast phone.",
      "Ombres du soleil en ray tracing,\nocclusion ambiante, halo et bords lisses\nen course. Ultra : téléphone rapide.",
      "Raytracing-Sonnenschatten, Umgebungs-\nverdeckung, Glühen und glatte Kanten\nim Rennen. Ultra: schnelles Handy.",
      "Ombre del sole in ray tracing,\nocclusione ambientale, bagliore e bordi\nlisci in gara. Ultra: telefono veloce.",
      "Sombras del sol con ray tracing,\noclusión ambiental, brillo y bordes\nsuaves en carrera. Ultra: móvil rápido."}},
    {ROW_VALUE, S_ZONE_LIGHT, 3, 0,
     {"ZONE LIGHT", "LUMIÈRE DE ZONE", "ZONENLICHT", "LUCE DI ZONA", "LUZ DE ZONA"},
     {"OFF|SMOOTH|CEL", "NON|DOUCE|CEL", "AUS|WEICH|CEL", "NO|MORBIDA|CEL", "NO|SUAVE|CEL"},
     {"The course takes the light of the zone\nyour kart is in (tunnels, shade).\nCel: in bands, as a cartoon.",
      "Le circuit prend la lumière de la zone\noù est ton kart (tunnels, ombre).\nCel : par bandes, en dessin animé.",
      "Die Strecke nimmt das Licht der Zone\ndeines Karts an (Tunnel, Schatten).\nCel: in Stufen, wie ein Cartoon.",
      "Il circuito prende la luce della zona\ndel tuo kart (gallerie, ombra).\nCel: a bande, come un cartone.",
      "El circuito toma la luz de la zona\nde tu kart (túneles, sombra).\nCel: por bandas, como un dibujo."}},
    {ROW_VALUE, S_SKY_GLOW, 2, 0,
     {"SKY GLOW", "HALO DU CIEL", "HIMMELSGLÜHEN", "BAGLIORE CIELO", "BRILLO DEL CIELO"},
     ONOFF,
     {"A soft glow around the bright parts\nof the sky.", "Un halo doux autour des parties\nclaires du ciel.",
      "Ein weiches Glühen um die hellen\nTeile des Himmels.", "Un bagliore morbido attorno alle\nparti chiare del cielo.",
      "Un brillo suave alrededor de las\npartes claras del cielo."}},
    {ROW_VALUE, S_MENU_SCREENS, 3, 0,
     {"MENUS", "MENUS", "MENÜS", "MENU", "MENÚS"},
     {"BOTH SCREENS|TOUCH SCREEN|ONE SCREEN", "DEUX ÉCRANS|ÉCRAN TACTILE|UN ÉCRAN", "BEIDE|TOUCHSCREEN|EIN BILD",
      "DUE SCHERMI|SCHERMO TOUCH|UNICO", "DOS PANTALLAS|TÁCTIL|UNA"},
     {"Both DS screens side by side, the touch\nscreen alone, or one screen made of both.",
      "Les deux écrans côte à côte, l'écran\ntactile seul, ou un écran fait des deux.",
      "Beide Bildschirme nebeneinander, nur der\nTouchscreen, oder ein Bild aus beiden.",
      "I due schermi affiancati, solo lo schermo\ntouch, o un unico schermo fatto dei due.",
      "Las dos pantallas juntas, solo la\ntáctil, o una pantalla hecha de las dos."}},
    {ROW_VALUE, S_MAP_SIZE, 4, 0,
     {"RACE MAP", "CARTE", "KARTE", "MAPPA IN GARA", "MAPA"},
     {"HIDDEN|S|M|L", "CACHÉE|S|M|L", "AUS|S|M|L", "NASCOSTA|S|M|L", "OCULTO|S|M|L"},
     {"The map drawn over the race.", "La carte affichée sur la course.", "Die Karte über dem Rennen.",
      "La mappa sopra la gara.", "El mapa sobre la carrera."}},
    {ROW_VALUE, S_MAP_CORNER, 4, 0,
     {"MAP CORNER", "COIN CARTE", "KARTEN-ECKE", "ANGOLO MAPPA", "ESQUINA MAPA"},
     {"BOTTOM RIGHT|BOTTOM LEFT|TOP RIGHT|TOP LEFT", "BAS DROITE|BAS GAUCHE|HAUT DROITE|HAUT GAUCHE",
      "UNTEN RECHTS|UNTEN LINKS|OBEN RECHTS|OBEN LINKS", "BASSO DESTRA|BASSO SINISTRA|ALTO DESTRA|ALTO SINISTRA",
      "ABAJO DCHA.|ABAJO IZDA.|ARRIBA DCHA.|ARRIBA IZDA."},
     {"Where the race map is.", "Où se trouve la carte.", "Wo die Karte ist.", "Dove si trova la mappa.",
      "Dónde está el mapa."}},
    {ROW_VALUE, S_RANKING, 2, 0,
     {"MAP RANKING", "CLASSEMENT", "RANGLISTE", "CLASSIFICA", "CLASIFICACIÓN"},
     ONOFF,
     {"The ranking beside the race map. Off: the\nmap alone.",
      "Le classement à côté de la carte. Non : la\ncarte seule.",
      "Die Rangliste neben der Karte. Aus: nur\ndie Karte.",
      "La classifica accanto alla mappa. No: solo\nla mappa.",
      "La clasificación junto al mapa. No: solo\nel mapa."}},
    {ROW_VALUE, S_DRAW, 3, 0,
     {"OBJECTS DRAWN", "OBJETS AFFICHÉS", "OBJEKTE", "OGGETTI VISIBILI", "OBJETOS"},
     {"AS ON DS|FARTHER|ALWAYS", "COMME SUR DS|PLUS LOIN|TOUJOURS", "WIE AUF DS|WEITER|IMMER",
      "COME SU DS|PIÙ LONTANO|SEMPRE", "COMO EN DS|MÁS LEJOS|SIEMPRE"},
     {"How far away objects are drawn, from the\nnext race.",
      "À quelle distance les objets sont affichés,\ndès la prochaine course.",
      "Wie weit Objekte gezeichnet werden, ab\ndem nächsten Rennen.",
      "Quanto lontano si vedono gli oggetti, dalla\nprossima gara.",
      "A qué distancia se dibujan los objetos,\ndesde la próxima carrera."}},
    {ROW_VALUE, S_FPS, 2, 0,
     {"SHOW FPS", "AFFICHER IPS", "FPS ZEIGEN", "MOSTRA FPS", "MOSTRAR FPS"},
     ONOFF,
     {"Frames shown per second, and the game's\nown frames.", "Images affichées par seconde, et celles\ndu jeu.",
      "Angezeigte Bilder pro Sekunde und die\ndes Spiels.", "Frame mostrati al secondo, e quelli del\ngioco.",
      "Fotogramas mostrados por segundo, y los\ndel juego."}},
    {ROW_VALUE, S_SHY_GUY, 8, 0,
     {"SHY GUY", "MASKASS", "SHY GUY", "TIPO TIMIDO", "SHY GUY"},
     {"RED|GREEN|BLUE|YELLOW|BLACK|LIGHT BLUE|PINK|WHITE", "ROUGE|VERT|BLEU|JAUNE|NOIR|BLEU CLAIR|ROSE|BLANC",
      "ROT|GRÜN|BLAU|GELB|SCHWARZ|HELLBLAU|ROSA|WEISS", "ROSSO|VERDE|BLU|GIALLO|NERO|AZZURRO|ROSA|BIANCO",
      "ROJO|VERDE|AZUL|AMARILLO|NEGRO|CELESTE|ROSA|BLANCO"},
     {"Shy Guy's colour in races.", "La couleur de Maskass en course.", "Shy Guys Farbe im Rennen.",
      "Il colore di Tipo Timido in gara.", "El color de Shy Guy en carrera."}},
    {ROW_VALUE, S_CPU_SHY_GUY, 2, 0,
     {"CPU SHY GUY", "MASKASS CPU", "CPU-SHY GUY", "TIPO TIMIDO CPU", "SHY GUY CPU"},
     ONOFF,
     {"Shy Guy races as a computer player too,\nwith every character unlocked.",
      "Maskass court aussi en tant qu'ordinateur,\navec tous les personnages débloqués.",
      "Shy Guy fährt auch als Computer mit,\nwenn alle Fahrer freigeschaltet sind.",
      "Tipo Timido corre anche come CPU, con\ntutti i personaggi sbloccati.",
      "Shy Guy corre también como CPU, con\ntodos los personajes desbloqueados."}},
    {ROW_ACTION, A_EMBLEM, 1, 0,
     {"EMBLEM IMAGE", "IMAGE EMBLÈME", "EMBLEM-BILD", "IMMAGINE EMBLEMA", "IMAGEN EMBLEMA"},
     {"GALLERY", "GALERIE", "GALERIE", "GALLERIA", "GALERÍA"},
     {"Make your emblem from a picture of the\ngallery (32 x 32, the emblem's colours).",
      "Créer l'emblème d'une image de la\ngalerie (32 x 32, ses couleurs).",
      "Das Emblem aus einem Bild der Galerie\n(32 x 32, seine Farben).",
      "Crea l'emblema da un'immagine della\ngalleria (32 x 32, i suoi colori).",
      "Crea el emblema con una imagen de la\ngalería (32 x 32, sus colores)."}},
#ifdef PORT_SM64_SHOWN // the Mario 64 mode is not released yet (port/platform/sm64.c)
    {ROW_ACTION, A_SM64_ROM, 1, 0,
     {"MARIO 64 ROM", "ROM MARIO 64", "MARIO-64-ROM", "ROM MARIO 64", "ROM MARIO 64"},
     OPEN,
     {"Choose your Super Mario 64 ROM (USA,\n.z64, .n64 or .v64). It stays on this\ndevice; Mario's look and moves come\nfrom it.",
      "Choisir votre ROM de Super Mario 64\n(USA, .z64, .n64 ou .v64).",
      "Dein Super-Mario-64-ROM wählen (USA,\n.z64, .n64 oder .v64).",
      "Scegli la tua ROM di Super Mario 64\n(USA, .z64, .n64 o .v64). Resta su\nquesto dispositivo.",
      "Elige tu ROM de Super Mario 64 (USA,\n.z64, .n64 o .v64)."}},
#endif
    {ROW_VALUE, S_UNLOCK, 2, 1,
     {"UNLOCK ALL", "TOUT DÉBLOQUER", "ALLES FREI", "SBLOCCA TUTTO", "DESBLOQUEAR"},
     ONOFF,
     {"Every cup, class, character and kart: gold\ntrophies with three stars. Cannot be\nundone; the game restarts after OK.",
      "Coupes, classes, personnages et karts :\ntrophées d'or 3 étoiles. Irréversible ;\nle jeu redémarre après OK.",
      "Alle Cups, Klassen, Fahrer und Karts:\nGold mit drei Sternen. Endgültig; das\nSpiel startet nach OK neu.",
      "Tutte le coppe, classi, personaggi e kart:\ntrofei d'oro a tre stelle. Irreversibile;\nil gioco si riavvia dopo OK.",
      "Copas, categorías, personajes y karts:\ntrofeos de oro con tres estrellas. No se\ndeshace; el juego se reinicia tras OK."}},
    {ROW_VALUE, S_ICON, 2, 0,
     {"APP ICON", "ICÔNE", "APP-SYMBOL", "ICONA APP", "ICONO"},
     {"ORIGINAL|FAN ART", "ORIGINALE|FAN ART", "ORIGINAL|FAN-ART", "ORIGINALE|FAN ART", "ORIGINAL|FAN ART"},
     {"The icon on the home screen.", "L'icône sur l'écran d'accueil.", "Das Symbol auf dem Startbildschirm.",
      "L'icona nella schermata home.", "El icono de la pantalla de inicio."}},
    {ROW_ACTION, A_EXPORT_SAVE, 1, 0,
     {"EXPORT SAVE", "EXPORTER", "EXPORTIEREN", "ESPORTA SALV.", "EXPORTAR"},
     OPEN,
     {"Keep a copy of the save file anywhere.\nUninstalling deletes it: export first.",
      "Garder une copie de la sauvegarde.\nDésinstaller l'efface : exportez d'abord.",
      "Eine Kopie des Spielstands sichern.\nDeinstallieren löscht ihn.",
      "Tieni una copia del salvataggio.\nDisinstallare lo cancella: esporta prima.",
      "Guarda una copia de la partida.\nDesinstalar la borra: exporta antes."}},
    {ROW_ACTION, A_IMPORT_SAVE, 1, 0,
     {"IMPORT SAVE", "IMPORTER", "IMPORTIEREN", "IMPORTA SALV.", "IMPORTAR"},
     OPEN,
     {"From an export, a DS or an emulator. It\nreplaces the current progress.",
      "Depuis un export, une DS ou un émulateur.\nRemplace la progression actuelle.",
      "Aus einem Export, einem DS oder Emulator.\nErsetzt den Fortschritt.",
      "Da un'esportazione, un DS o un emulatore.\nSostituisce i progressi attuali.",
      "De una exportación, una DS o un emulador.\nSustituye el progreso actual."}},
    {ROW_ACTION, A_MODS, 1, 0,
     {"MODS", "MODS", "MODS", "MOD", "MODS"},
     OPEN,
     {"Add, choose and remove mods (.xdelta\npatches). Each mod has its own save.",
      "Ajouter, choisir et retirer des mods\n(.xdelta). Chaque mod a sa sauvegarde.",
      "Mods hinzufügen, wählen, entfernen\n(.xdelta). Jeder Mod hat eigenen Stand.",
      "Aggiungi, scegli e rimuovi mod (patch\n.xdelta). Ogni mod ha il suo salvataggio.",
      "Añadir, elegir y quitar mods (.xdelta).\nCada mod tiene su partida."}},
    {ROW_ACTION, A_SHARE_LOG, 1, 0,
     {"GAME LOG", "JOURNAL", "PROTOKOLL", "LOG DEL GIOCO", "REGISTRO"},
     {"SHARE", "PARTAGER", "TEILEN", "CONDIVIDI", "COMPARTIR"},
     {"The game's messages, for reporting a\nproblem on GitHub.", "Les messages du jeu, pour signaler un\nproblème.",
      "Die Meldungen des Spiels, um ein\nProblem zu melden.", "I messaggi del gioco, per segnalare un\nproblema su GitHub.",
      "Los mensajes del juego, para informar\nde un problema."}},
    {ROW_INFO, 0, 1, 0,
     {"VERSION", "VERSION", "VERSION", "VERSIONE", "VERSIÓN"},
     {"", "", "", "", ""},
     {"Mario Kart DS for Android, a port of the\ndecompiled game.",
      "Mario Kart DS pour Android, un portage\ndu jeu décompilé.",
      "Mario Kart DS für Android, eine Portierung\ndes dekompilierten Spiels.",
      "Mario Kart DS per Android, un port del\ngioco decompilato.",
      "Mario Kart DS para Android, un port del\njuego descompilado."}},
    {ROW_ACTION, A_UPDATES, 1, 0,
     {"UPDATES", "MISES À JOUR", "UPDATES", "AGGIORNAMENTI", "ACTUALIZAR"},
     {"CHECK", "VÉRIFIER", "SUCHEN", "CERCA", "BUSCAR"},
     {"Looks for a new version or build and\ndownloads it.", "Cherche une nouvelle version ou build\net la télécharge.",
      "Sucht eine neue Version oder Build\nund lädt sie herunter.", "Cerca una nuova versione o build\ne la scarica.",
      "Busca una nueva versión o build\ny la descarga."}},
};

#define ROW_COUNT ((s32) (sizeof(sRows) / sizeof(sRows[0])))
#define PAGE_COUNT (1 + (ROW_COUNT + 1) / 2)

// The labels added after the page's own three (the two row headers and OK).
enum { LABEL_VALUE0 = 3, LABEL_VALUE1, LABEL_PAGE, LABEL_ADDED = 3 };
// The value cells the value labels are drawn with (each row's last value cell), and the OK entry.
#define VALUE0_ENTRY 0x16
#define VALUE1_ENTRY 0x18
#define OK_ENTRY 4
// The page label's touch area (to the right of OK): left half back, right half on.
#define PAGE_X 212
#define PAGE_Y 164

static s32 sPage;
static u8 sWork[48], sSaved[48];
static BOOL sRestart;
static s32 sShownPage, sShownIndex, sShownValues[2];
static u8 sLabels[8 + 12 * 16];

static s32 Language(void) {
    s32 l = (g_port_language & 7) - 1;
    return l < 0 || l > 4 ? 0 : l;
}

// The UTF-8 text as the game's UTF-16 (BMG) text, zero-terminated; `field` picks one of its '|'-separated parts.
static u16 *ToGameText(const char *text, s32 field) {
    static u16 out[2][256];
    static s32 which;
    u16 *o = out[which ^= 1];
    s32 n = 0;
    while (field > 0 && *text) {
        if (*text++ == '|') field--;
    }
    while (*text && *text != '|' && n < 255) {
        u32 c = (u8) *text++;
        if (c >= 0xe0 && text[0] && text[1]) {
            c = (c & 0x0f) << 12 | ((u8) text[0] & 0x3f) << 6 | ((u8) text[1] & 0x3f);
            text += 2;
        } else if (c >= 0xc0 && text[0]) {
            c = (c & 0x1f) << 6 | ((u8) *text++ & 0x3f);
        }
        o[n++] = (u16) c;
    }
    o[n] = 0;
    return o;
}

static const PortSettingRow *RowAt(s32 page, s32 slot) {
    s32 index = (page - 1) * 2 + slot;
    return page > 0 && index < ROW_COUNT ? &sRows[index] : NULL;
}

// The shown value of a row (its index in mValues) from the setting's byte, and back.
static const u8 sShyGuyRows[8] = {3, 0, 1, 2, 4, 5, 6, 7};
static BOOL IsOnOff(const PortSettingRow *row) {
    const char *v = row->mValues[0];
    return row->mCount == 2 && v[0] == 'O' && v[1] == 'N' && v[2] == '|';
}

static s32 ShownValue(const PortSettingRow *row) {
    s32 raw = sWork[row->mId];
    if (row->mKind != ROW_VALUE) return 0;
    switch (row->mId) {
        case S_LANGUAGE:
            if (raw < 1 || raw > 5) raw = (g_port_language & 7) ? (g_port_language & 7) : 1;
            return raw - 1;
        case S_SHY_GUY:
            for (s32 i = 0; i < 8; i++) {
                if (sShyGuyRows[i] == raw) return i;
            }
            return 0;
    }
    if (IsOnOff(row)) return raw ? 0 : 1; // ON is shown first
    return raw < row->mCount ? raw : 0;
}

static void SetShownValue(const PortSettingRow *row, s32 shown) {
    s32 raw = shown;
    switch (row->mId) {
        case S_LANGUAGE: raw = shown + 1; break;
        case S_SHY_GUY: raw = sShyGuyRows[shown]; break;
        default:
            if (IsOnOff(row)) raw = !shown;
            break;
    }
    sWork[row->mId] = (u8) raw;
}

// The page's label list with three more labels: the two values (in the header's font, where the value cells are)
// and the page number.
LayoutEntryTable *PortOptionSettingsLabelLayout(LayoutEntryTable *labels) {
    s32 count = labels->mCount;
    if (count + LABEL_ADDED > 16 || count != LABEL_VALUE0) return labels;
    MI_CpuCopy8(labels, sLabels, 8 + 12 * count);
    LayoutEntryTable *out = (LayoutEntryTable *) sLabels;
    out->mCount = (u16) (count + LABEL_ADDED);
    static const s16 positions[LABEL_ADDED][2] = {{128, 54}, {128, 118}, {PAGE_X, PAGE_Y}};
    for (s32 i = 0; i < LABEL_ADDED; i++) {
        LabelLayoutEntry *e = GetLabelLayoutEntry(out, count + i);
        MI_CpuCopy8(GetLabelLayoutEntry(out, 0), e, 12);
        e->mAxisX.mPosition = positions[i][0];
        e->mAxisX.mAlign = LAYOUT_ALIGN_CENTER;
        e->mAxisY.mPosition = positions[i][1];
        e->mAxisY.mAlign = LAYOUT_ALIGN_CENTER;
    }
    return out;
}

static BOOL HasLabels(void) {
    return gOptionSelectMenu->mOptionSelectMenuSBnll == (LayoutEntryTable *) sLabels;
}

// After the page's own labels: the canvases of the three added labels, chained to the value cells and OK.
s32 PortOptionSettingsInitLabels(s32 remaining) {
    OptionSelectMenu *m = gOptionSelectMenu;
    static const struct {
        u8 mLabel, mEntry, mWidth;
    } added[LABEL_ADDED] = {{LABEL_VALUE0, VALUE0_ENTRY, 0xa8}, {LABEL_VALUE1, VALUE1_ENTRY, 0xa8},
                            {LABEL_PAGE, OK_ENTRY, 0x48}};
    sPage = 0;
    sRestart = FALSE;
    sShownPage = -1;
    sShownIndex = -1;
    sShownValues[0] = sShownValues[1] = -1;
    MI_CpuCopy8(g_port_settings, sWork, sizeof(sWork));
    MI_CpuCopy8(g_port_settings, sSaved, sizeof(sSaved));
    if (!HasLabels()) return remaining;
    for (s32 i = 0; i < LABEL_ADDED; i++) {
        remaining -= InitLabelCanvas(m->mHeap, added[i].mLabel, m->mOptionSelectMenuSBnll, added[i].mWidth, 0x10,
                                     added[i].mEntry, m->mOptionSelectMenuSNcer, m->mOptionSelectMenuSBncl,
                                     m->mOptionSelectMenuSTable, remaining);
    }
    return remaining;
}

static LayoutTableEntry *Label(s32 label) {
    OptionSelectMenu *m = gOptionSelectMenu;
    return &m->mOptionSelectMenuSTable[m->mOptionSelectMenuSBncl->mCount + label];
}

static void PrintSub(s32 label, u16 *text) {
    OptionSelectMenu *m = gOptionSelectMenu;
    PrintLabelLayoutTextNoFixedAdvance(1, label, m->mOptionSelectMenuSBnll, text, m->mOptionSelectMenuSBncl,
                                       m->mOptionSelectMenuSTable);
}

static void PrintMain(s32 label, void *text) {
    OptionSelectMenu *m = gOptionSelectMenu;
    PrintLabelLayoutTextNoFixedAdvance(0, label, m->mOptionSelectMenuMBnll, text, m->mOptionSelectMenuMBncl,
                                       m->mOptionSelectMenuMTable);
}

static u16 *ValueText(const PortSettingRow *row) {
    static u16 version[16];
    if (row->mKind == ROW_INFO) {
        char text[16];
        s32 n = 0, major = sWork[S_VERSION_MAJOR], minor = sWork[S_VERSION_MINOR];
        text[n++] = (char) ('0' + major % 10);
        text[n++] = '.';
        if (minor >= 10) text[n++] = (char) ('0' + minor / 10);
        text[n++] = (char) ('0' + minor % 10);
        text[n] = 0;
        MI_CpuCopy8(ToGameText(text, 0), version, sizeof(version));
        return version;
    }
    return ToGameText(row->mValues[Language()], ShownValue(row));
}

// The texts of what changed: the headers and values of the rows, the page number, the top screen's description.
static void UpdateTexts(void) {
    OptionSelectMenu *m = gOptionSelectMenu;
    s32 l = Language();
    if (sShownPage != sPage) {
        for (s32 slot = 0; slot < 2; slot++) {
            const PortSettingRow *row = RowAt(sPage, slot);
            if (sPage == 0) {
                PrintSub(slot, GetBmgEntry(m->mOptionMessages, slot * 2));
            } else {
                PrintSub(slot, ToGameText(row ? row->mName[l] : "", 0));
            }
            sShownValues[slot] = -1;
        }
        char page[16];
        s32 n = 0, number = sPage + 1, total = PAGE_COUNT;
        page[n++] = '<';
        page[n++] = ' ';
        if (number >= 10) page[n++] = (char) ('0' + number / 10);
        page[n++] = (char) ('0' + number % 10);
        page[n++] = '/';
        if (total >= 10) page[n++] = (char) ('0' + total / 10);
        page[n++] = (char) ('0' + total % 10);
        page[n++] = ' ';
        page[n++] = '>';
        page[n] = 0;
        PrintSub(LABEL_PAGE, ToGameText(page, 0));
        sShownIndex = -1;
    }
    for (s32 slot = 0; slot < 2 && sPage > 0; slot++) {
        const PortSettingRow *row = RowAt(sPage, slot);
        s32 value = row ? ShownValue(row) : 0;
        if (row && value != sShownValues[slot]) {
            PrintSub(LABEL_VALUE0 + slot, ValueText(row));
            sShownValues[slot] = value;
        }
    }
    // The top screen: the game's own description on its page; a row's description on the port's pages.
    s32 index = sPage == 0 ? -1 : m->mIndex;
    if (index > 1) index = sShownIndex >= 0 ? sShownIndex : 0; // OK keeps the description shown
    if (sShownPage != sPage || index != sShownIndex) {
        if (sPage == 0) {
            PrintMain(0, GetBmgEntry(m->mOptionMessages, 0xb));
            PrintMain(1, GetBmgEntry(m->mOptionMessages, 0xc));
        } else {
            const PortSettingRow *row = RowAt(sPage, index);
            if (row) {
                PrintMain(0, ToGameText(row->mName[l], 0));
                PrintMain(1, ToGameText(row->mAbout[l], 0));
            }
        }
        sShownIndex = index;
    }
    sShownPage = sPage;
}

// Each frame, after the page set its cells: the value cells give way to the value labels on the port's pages.
// The EMBLEM IMAGE row (issue #62): the app's picture (g_port_emblem: a count of its changes, then 32 x 32 RGBA) made
// into the player's emblem, 4 bits a pixel in the colours of the emblem palette (0: clear), and saved.
extern u8 g_port_emblem[4 + 4096];
static u32 sEmblemSeq;
static void PortApplyEmblem(void) {
    u32 seq = *(volatile u32 *) g_port_emblem; // written after the picture (guest_set_emblem)
    __sync_synchronize();
    if (seq == sEmblemSeq) return;
    // The emblem palette: loaded by the menus with kart models, not by the Options menu, so read from its file
    // here (issue #82).
    static u32 file[0x400];
    static Nclr *palette;
    if (palette == NULL) {
        if (!ReadWholeFile("/data/KartModelMenu/emblem_s_b.NCLR", file, sizeof(file))) {
            port_log("options: no emblem palette");
            sEmblemSeq = seq;
            return;
        }
        LoadNclrData(&palette, file);
        if (palette == NULL || palette->mData == NULL) {
            sEmblemSeq = seq;
            return;
        }
    }
    sEmblemSeq = seq;
    static u8 pixels[0x200];
    const u8 *rgba = g_port_emblem + 4;
    for (s32 i = 0; i < 32 * 32; i++, rgba += 4) {
        u32 index = 0;
        if (rgba[3] >= 128) {
            s32 best = 0x7fffffff;
            for (u32 c = 1; c < 16; c++) {
                u16 colour = palette->mData[c];
                s32 dr = (s32) (rgba[0] >> 3) - (s32) (colour & 31);
                s32 dg = (s32) (rgba[1] >> 3) - (s32) ((colour >> 5) & 31);
                s32 db = (s32) (rgba[2] >> 3) - (s32) ((colour >> 10) & 31);
                s32 d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
                if (d < best) best = d, index = c;
            }
        }
        if (i & 1) pixels[i >> 1] = (u8) (pixels[i >> 1] | (index << 4));
        else pixels[i >> 1] = (u8) index;
    }
    SetEmblemRecordAndWriteBackup(pixels);
    port_log("options: emblem saved from a picture");
}

void PortOptionSettingsUpdate(void) {
    OptionSelectMenu *m = gOptionSelectMenu;
    PortApplyEmblem();
    if (!HasLabels()) return;
    UpdateTexts();
    m->mOptionSelectMenuMTable[0].mVisible = sPage == 0; // Locate Friend's icon beside the description's title
    for (s32 slot = 0; slot < 2; slot++) {
        LayoutTableEntry *label = Label(LABEL_VALUE0 + slot);
        label->mVisible = sPage > 0;
        if (sPage > 0) {
            for (s32 v = 0; v < gOptionSelectMenuValueCounts[slot]; v++) {
                m->mOptionSelectMenuSTable[gOptionSelectMenuValueSTableIndices[slot][v]].mVisible = 0;
            }
        }
        BOOL lit = slot == m->mIndex && m->mHighlightVisible;
        SetLabelPaletteIndex(LABEL_VALUE0 + slot, lit ? 14 : 15, m->mOptionSelectMenuSBnll, m->mOptionSelectMenuSTable,
                             m->mOptionSelectMenuSBncl);
        // The value moves with its row (the rows slide in from the sides).
        LayoutTableEntry *cell = &m->mOptionSelectMenuSTable[gOptionSelectMenuValueSTableIndices[slot][0]];
        label->mOffsetX = cell->mOffsetX;
        label->mOffsetY = cell->mOffsetY;
    }
    LayoutTableEntry *page = Label(LABEL_PAGE);
    LayoutTableEntry *ok = &m->mOptionSelectMenuSTable[OK_ENTRY];
    page->mOffsetX = ok->mOffsetX;
    page->mOffsetY = ok->mOffsetY;
}

static void TurnPage(s32 page) {
    sPage = (page + PAGE_COUNT) % PAGE_COUNT;
    StartSoundOncePerFrame(0);
}

// The input of the Settings page before the game's own (AdvanceOptionSelectMenuWaitInput): the page turns, the moves
// from one page to the next, and on the port's pages the changes of the rows. TRUE when it took the input.
BOOL PortOptionSettingsInput(void) {
    OptionSelectMenu *m = gOptionSelectMenu;
    InputSlot *in = &gInputSlots[INPUT_SLOT_PAD_OR_PARTICIPANT];
    if (!HasLabels()) return FALSE;
    BOOL began = !(in->mPair.mHasPair == 0 && in->mPair.mNoPairCount < INPUT_NO_PAIR_BRIEF_FRAMES) &&
                 in->mPair.mPrevHasPair == 0 && in->mPair.mHasPair != 0;
    s32 x = in->mPair.mPairX, y = in->mPair.mPairY;
    s32 rect = began ? RectTableFindContaining(m->mOptionSelectMenuSBnbl, x, y) : -1;
    if (GetNewOrRepeatBits(8, PAD_KEY_R) != 0 || (began && y >= PAGE_Y - 12 && y < PAGE_Y + 14 && x >= PAGE_X &&
                                                  x < PAGE_X + 42)) {
        TurnPage(sPage + 1);
        return TRUE;
    }
    if (GetNewOrRepeatBits(8, PAD_KEY_L) != 0 ||
        (began && y >= PAGE_Y - 12 && y < PAGE_Y + 14 && x >= PAGE_X - 42 && x < PAGE_X)) {
        TurnPage(sPage - 1);
        return TRUE;
    }
    if (m->mIndex == 1 && sPage + 1 < PAGE_COUNT && GetNewOrRepeatBits(8, PAD_KEY_DOWN) != 0) {
        TurnPage(sPage + 1);
        m->mIndex = 0;
        return TRUE;
    }
    if (m->mIndex == 0 && sPage > 0 && GetNewOrRepeatBits(8, PAD_KEY_UP) != 0) {
        TurnPage(sPage - 1);
        m->mIndex = 1;
        return TRUE;
    }
    if (sPage == 0) return FALSE;
    s32 slot = -1, step = 0;
    if (rect == 0 || rect == 1) {
        slot = rect;
        step = 1;
    } else if (rect >= 3 && rect <= 6) {
        slot = (rect - 3) / 2;
        step = (rect & 1) ? -1 : 1;
    } else if (m->mIndex < 2 && GetNewOrRepeatBits(8, PAD_KEY_LEFT) != 0) {
        slot = m->mIndex;
        step = -1;
    } else if (m->mIndex < 2 && GetNewOrRepeatBits(8, PAD_KEY_RIGHT) != 0) {
        slot = m->mIndex;
        step = 1;
    } else if (m->mIndex < 2 && (in->mPressedBits & PAD_KEY_A) != 0 && RowAt(sPage, m->mIndex) != NULL &&
               RowAt(sPage, m->mIndex)->mKind == ROW_ACTION) {
        slot = m->mIndex;
        step = 1;
    }
    if (slot < 0) return FALSE; // B, OK, up and down, A on a value: the game's own handling
    const PortSettingRow *row = RowAt(sPage, slot);
    m->mIndex = slot;
    if (row == NULL) return TRUE;
    if (row->mKind == ROW_ACTION) {
        port_log("options: %s", row->mName[0]);
        port_request_action(row->mId);
        StartSoundOncePerFrame(5);
    } else if (row->mKind == ROW_VALUE) {
        SetShownValue(row, (ShownValue(row) + step + row->mCount) % row->mCount);
        m->mOffsetTimers[slot][step < 0 ? 0 : 1] = OPTION_SELECT_OFFSET_TIMER_FRAMES;
        StartSoundOncePerFrame(1);
    }
    return TRUE;
}

// OK: the settings are saved; the language and Unlock all take effect after a restart.
void PortOptionSettingsCommit(void) {
    BOOL changed = FALSE;
    for (u32 i = 0; i < sizeof(sWork); i++) changed |= sWork[i] != sSaved[i];
    if (!changed) return;
    sRestart = sWork[S_LANGUAGE] != sSaved[S_LANGUAGE] || (sWork[S_UNLOCK] && !sSaved[S_UNLOCK]);
    MI_CpuCopy8(sWork, sSaved, sizeof(sSaved));
    port_settings_saved(sWork);
    // The options the game reads (port/platform/os.c) take effect at once.
    g_port_language = (g_port_language & ~(0x800 | 7 << 12 | 3 << 16 | 1 << 18)) | (sWork[S_LOOK_BACK] ? 0x800 : 0) |
                      (sWork[S_SHY_GUY] & 7) << 12 | (sWork[S_DRAW] & 3) << 16 | (sWork[S_RANKING] ? 1 << 18 : 0);
    port_log("options: settings saved%s", sRestart ? ", restarting" : "");
}

void PortOptionSettingsRevert(void) {
    MI_CpuCopy8(sSaved, sWork, sizeof(sWork));
}

// When the page closes after OK.
void PortOptionSettingsClosed(void) {
    if (sRestart) {
        sRestart = FALSE;
        port_request_action(A_RESTART);
    }
}

#endif
