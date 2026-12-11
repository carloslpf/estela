#!/usr/bin/env python3
# SPDX-License-Identifier: MPL-2.0
# Copyright (C) 2026 Carlos Lopez-Paez
# ESTELA: genera la versión en inglés de los textos de pantalla (Carlos, 0.4.6: "guardate todos los archivos de texto en
# ingles"). El desarrollo sigue en castellano hasta la 1.0; esto traduce una copia del árbol:
#   python3 tools/ingles.py <copia>/app      (y luego ./build.sh en esa copia)
# Sustituye literales entre comillas, enteros; avisa de los que ya no encuentra.
import sys, os
D = sys.argv[1] if len(sys.argv) > 1 else 'app'
def tr(path, pairs, extra=()):
    p = os.path.join(D, path); s = open(p).read()
    for a, b in extra:
        if a not in s: print('FALTA', path, a)
        s = s.replace(a, b)
    for a, b in pairs:
        qa = '"%s"' % a
        if qa not in s: print('FALTA', path, a); continue
        s = s.replace(qa, '"%s"' % b)
    open(p, 'w').write(s)
ui=[
("Viaje","Voyage"),("Mezcla","Mix"),("Arpegios","Arpeggios"),("Bajo","Bass"),("Secuencia","Sequence"),("Atmosfera","Atmosphere"),("Ajustes","Settings"),("Registro","Logbook"),
("Brillo","Bright"),("Densidad","Density"),("Deriva","Drift"),("Espacio","Space"),("Nivel","Level"),("Ataque","Attack"),("Filtro","Filter"),("Octava","Octave"),("Eco","Echo"),
("Percusion","Percussion"),("Tono","Tone"),("Tiempo eco","Echo time"),("Tamano","Size"),("Variedad","Variety"),("Afinar","Tune"),("Luces","Lights"),
("Sonido","Sound"),("Altura","Pitch"),
("MELODIA","MELODY"),("BAJO","BASS"),("ARPEGIOS","ARPEGGIOS"),("SECUENCIA","SEQUENCE"),("RUIDO","NOISE"),("COSMICOS","COSMIC"),("PERCUSION","PERCUSSION"),("TECLADO","KEYS"),
("GRAVE","LOW"),("MEDIO","MID"),("ALTO","HIGH"),
("Teclas","Keys"),("Clasico","Classic"),("Medio","Medium"),("Aventura","Adventure"),
("AL AZAR","RANDOM"),("ETEREO","ETHEREAL"),("PULSO","PULSE"),("HIPNOTICO","HYPNOTIC"),("DERIVA","DRIFT"),("CANTICO","CHANT"),("A VECES SUITE","SOMETIMES SUITE"),
("ESTILO","STYLE"),("PIEZA","PIECE"),("MANDOS GUARDADOS","KNOBS SAVED"),("NO GUARDADO","NOT SAVED"),("ERROR DE MEMORIA","MEMORY ERROR"),("REGISTRO LLENO","LOGBOOK FULL"),
("SUITE GUARDADA","SUITE SAVED"),("FAVORITO","FAVORITE"),("BORRADO","DELETED"),("NOMBRE","NAME"),("NOMBRE GUARDADO","NAME SAVED"),("VIAJE A LA SUITE","VOYAGE TO SUITE"),
("VIAJE A","VOYAGE TO"),("UN MOMENTO","ONE MOMENT"),("SIGUIENTE CANCION","NEXT SONG"),("CANCION NUEVA EN","NEW SONG IN"),("CANCION NUEVA","NEW SONG"),
("ELIGE UN FAVORITO","PICK A FAVORITE"),("PARA PONERLE NOMBRE","TO NAME IT"),("EN PAUSA","PAUSED"),("SONANDO","PLAYING"),("CONGELAR","FREEZE"),("SI","ON"),("NO","OFF"),
("SIGUIENTE","NEXT"),("ANTERIOR","PREVIOUS"),
("Do","C"),("Do#","C#"),("Re","D"),("Mib","Eb"),("Mi","E"),("Fa","F"),("Fa#","F#"),("Sol","G"),("Lab","Ab"),("La","A"),("Sib","Bb"),
("jonico","Ionian"),("dorico","Dorian"),("frigio","Phrygian"),("lidio","Lydian"),("mixolidio","Mixolydian"),("eolico","Aeolian"),
(" de 16"," of 16"),("VIAJE","VOYAGE"),("MEZCLA","MIX"),("ATMOSFERA","ATMOSPHERE"),("AJUSTES","SETTINGS"),("REGISTRO","LOGBOOK"),
("Etereo","Ethereal"),("Pulso","Pulse"),("Hipnotico","Hypnotic"),("Cantico","Chant"),
("flauta","flute"),("lead fase","phase lead"),("cuerdas","strings"),("coro","choir"),("canto","vocal"),("sierra","saw"),("organo","organ"),("suave","soft"),("pulso","pulse"),("campana","bell"),("cuerdas","strings"),("flauta","flute"),
("con 4'","with 4'"),("remolino","whirl"),("rapida","fast"),("lenta","slow"),("cinta","tape"),("estereo","stereo"),("al compas","synced"),("seca","dry"),("Teclado","Keyboard"),("favoritos","favorites"),
("ARCO","ARCH"),("CRECE","GROW"),("TEMA","THEME"),("CONGELADO","FROZEN"),
("INICIO","INTRO"),("ESTROFA","VERSE"),("ESTRIBILLO","CHORUS"),("PUENTE","BRIDGE"),("FINAL","ENDING"),
("RUMBO A LA SIGUIENTE","HEADING TO THE NEXT"),("LLEGADA","ARRIVAL"),("SEMILLA ","SEED "),("semilla nueva","new seed"),
("manten SAVE para guardar la que suena","hold SAVE to save the song playing"),
("BAJ","BAS"),("RUI","NOI"),("TEC","KEY"),(" compas"," bar"),(" compases"," bars"),
("sin arpegio","no arpeggio"),("acido","acid"),("puerta","gate"),("rodante","rolling"),("eco","echo"),
("burbuja","bubble"),
("BURBUJAS","BUBBLES"),("ANILLO","RING"),("NEBULOSA","NEBULA"),("SONDA","PROBE"),("ONDA CORTA","SHORTWAVE"),("FILTRO","FILTER"),("VOCES","VOICES"),("PLANEO","GLIDE"),("ARMONICOS","HARMONICS"),
("bruma","haze"),("viento","wind"),("respira","breath"),("olas","waves"),("estruendo","rumble"),("aspirado","inhale"),("barrido","sweep"),
("burbujas","bubbles"),("anillo","ring"),("nebulosa","nebula"),("sonda","probe"),("deriva","drift"),("onda corta","shortwave"),("filtro","filter"),("voces","voices"),("planeo","glide"),("armonicos","harmonics"),
("fase","phase"),("calma","calm"),
("RESPIRA","BREATH"),("OLAS","WAVES"),("CINTA","TAPE"),("VIENTO","WIND"),("ESTRUENDO","RUMBLE"),("ASPIRADO","INHALE"),("BARRIDO","SWEEP"),
("EL VIAJE","THE VOYAGE"),("MANTENLO + SELECT: TEMPO","HOLD IT + SELECT: TEMPO"),
("MEZCLA: SELECT ELIGE","MIX: SELECT PICKS"),("PRESETS: SU VOLUMEN","PRESETS: ITS VOLUME"),("MANDOS: LOS DE ESA CAPA","KNOBS: THAT LAYER'S"),
("SELECT: GRAVE, MEDIO, ALTO","SELECT: LOW, MID, HIGH"),("EL BAJO","THE BASS"),("NIVEL, OCTAVA, GLIDE","LEVEL, OCTAVE, GLIDE"),
("LA SECUENCIA","THE SEQUENCE"),("SECUENCIA, PERCUSION, TONO","SEQUENCE, PERCUSSION, TONE"),("LA ATMOSFERA","THE ATMOSPHERE"),
("VARIEDAD, AFINACION,","VARIETY, TUNING,"),(" SALIDA MIDI, LUCES"," MIDI OUT, LIGHTS"),
("UNA CANCION NUEVA, AL AZAR","A NEW SONG, AT RANDOM"),("CON UNA TECLA: EN ESA TONICA","WITH A KEY: IN THAT KEY"),("EN EL REGISTRO: EL NOMBRE","IN THE LOGBOOK: THE NAME"),
("CONGELAR: LA CANCION","FREEZE: THE SONG"),(" SE QUEDA EN SU ACORDE"," STAYS ON ITS CHORD"),("OTRA VEZ: SIGUE","AGAIN: GOES ON"),
("LA CANCION ANTERIOR","THE PREVIOUS SONG"),("(LAS ULTIMAS 8)","(THE LAST 8)"),("CON OCT+, 5 S: ACTUALIZAR","WITH OCT+, 5 S: UPDATE"),
("LA SIGUIENTE DEL HISTORIAL","THE NEXT IN THE HISTORY"),(" O, DESDE LA ULTIMA, UNA NUEVA"," OR, AFTER THE LAST, A NEW ONE"),("CON OCT-, 5 S: ACTUALIZAR","WITH OCT-, 5 S: UPDATE"),
("PULSA: EL REGISTRO","PRESS: THE LOGBOOK"),("MANTENLO: GUARDA LOS MANDOS","HOLD: SAVES THE KNOBS"),(" Y LA CANCION AL REGISTRO"," AND THE SONG TO THE LOGBOOK"),
("SELECT: letra    PRESETS: cambiarla","SELECT: letter    PRESETS: change it"),("EDIT o SAVE: guardar el nombre","EDIT or SAVE: save the name"),
("PRESETS: elegir    SEL: viajar","PRESETS: choose    SEL: voyage"),("EDIT: nombre   manten SEL: borrar","EDIT: name   hold SEL: delete"),("manten SAVE: guardar la que suena","hold SAVE: save the song playing"),
("LA TONICA","THE ROOT"),("SE QUEDA","STAYS"),("AL MENOS","AT LEAST"),("3 NOTAS","3 NOTES"),
("ANADIDA","ADDED"),("QUITADA","REMOVED"),("MODO","MODE"),("OCTAVA DEL ARPEGIO","ARP OCTAVE"),
("space ambient generativo","generative space ambient"),
]

EXTRA_UI = [('"Lab", "La", "Sib", "Si"}', '"Lab", "La", "Sib", "B"}'),
            ('warn("NO HAY", "ANTERIOR")', 'warn("NO PREVIOUS", "SONG")'),
            ('L("BRILLO, DENSIDAD, DERIVA,"); L(" ESPACIO");', 'L("BRIGHT, DENSITY, DRIFT, SPACE");'),
            ('L("ECO, TIEMPO DE ECO,"); L(" REVERB, TAMANO");', 'L("ECHO, ECHO TIME, REVERB, SIZE");'),
            # 1.0: en mayúsculas, el bemol inglés no se vuelve B ("Bb" -> "BB"): una b tras A-G, al final, se queda
            ("        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' ? s[i] - 32 : s[i]);",
             "        d[i] = (char)(s[i] >= 'a' && s[i] <= 'z' && !(s[i] == 'b' && i && s[i - 1] >= 'A' && s[i - 1] <= 'G' &&\n"
             "                      !(s[i + 1] >= 'a' && s[i + 1] <= 'z')) ? s[i] - 32 : s[i]);")]
tr('ui.c', ui + [("Si", "Yes")], EXTRA_UI)
AMB=[("1 comp","1 bar"),("2 comp","2 bars"),("4 comp","4 bars"),("Al azar","Random"),("Flauta","Flute"),("Lead fase","Phase lead"),("Cuerdas","Strings"),("Coro","Choir"),("Canto","Vocal"),
("Sierra","Saw"),("Organo","Organ"),("Suave","Soft"),("Pulso","Pulse"),("Campana","Bell"),("Burbuja","Bubble"),("Si","Yes"),
("Nebulosa","Nebula"),("Orbita","Orbit"),("Cometa","Comet"),("Vacio","Void"),("Marea","Tide"),("Deriva","Drift")]
tr('dsp/amb.c', AMB)
CAN=([("ETEREO","ETHEREAL"),("PULSO","PULSE"),("HIPNOTICO","HYPNOTIC"),("DERIVA","DRIFT"),("CANTICO","CHANT")])
tr('estela/estela_cancion.c', CAN)
t = os.path.join(D, '..', 'tests', 'host', 'amb_test.c')
if os.path.exists(t):
    s = open(t).read().replace('"1 comp"), "etime', '"1 bar"), "etime'); open(t, 'w').write(s)
