# ESTELA sobre AMB-1

Copia de trabajo de AMB-1 (charlesvestal/fm1-amb, commit 9157f76, MPL-2.0) para construir ESTELA por versiones.
Rama `estela`. Los ficheros cambiados conservan su cabecera MPL-2.0 de Charles Vestal y añaden la nuestra. El diseño
está en `../../DISENO.md`; las pruebas, en `../PRUEBAS.md`.

Compilar (la toolchain y el SDK de JieLi están en la copia de `compilacion/`, fuera de este árbol):

    T=<la carpeta de la toolchain>/.toolchain
    JIELI_TOOLCHAIN="$T/jieli/toolchain" AC79_SDK="$T/ac79-sdk" ./build.sh       # app/build/estela.fwsc
    JIELI_TOOLCHAIN="$T/jieli/toolchain" AC79_SDK="$T/ac79-sdk" sh tests/run_tests.sh
    app/build/host/estela_host tests/escucha/escucha.amb ../escuchas/X.Y.Z    # 4 min a WAV en el simulador

## Versiones

- **0.1.0**: identidad propia, sin cambios de sonido. `app/app.h`: APP_NAME "ESTELA", APP_VERSION, color del
  nombre en el arranque, proyecto en 0xD2000 con magia "EST1". `app/fm1.toml`: name, id_prefix FM-1_351, nombres
  USB, datos de firmware.json. `tests/run_tests.sh`: nombres de los ficheros del build. `tests/escucha/`: guion de
  escucha. El build de desarrollo no puede ser "release" todavía (fm1-base pide `repo` e `install`, que ESTELA no
  tiene aún): la versión va en `APP_VERSION` y el fichero se copia como `estela-X.Y.Z.fwsc`.
- **0.1.1**: cuerdas, eco mono, placa y acordes del generador. `app/estela/`: copia del generador
  (`melodia/src`). `app/dsp/estela_cuerdas.c`: cuerdas (2 capas con phaser, coro), canción (acordes y retardos
  por semicorchea) y limitador de CPU portado de SAMSARA (62 % / 50 %, 3 escalones). `app/dsp/amb.c`: P_PADTONE
  2 = Strings, 8 piezas nuevas, comando C_SONG, eco de cinta mono con flutter, MIDI callado en capas a 0.
  `app/estela_glue.c`: dos búferes de canción, generación fuera del audio, siguiente semilla. `app/ui.c`: semilla
  en la cabecera. `app/host.c`: orden `load N` para probar el limitador. `tests/scenarios/estela.amb`.
- **0.1.2**: el espacio y CPU. `app/dsp/estela_espacio.c`: bruma (rosa de Kellet, dos canales), viento (SVF paso
  banda con paseo), olas, subida y caída de ruido, y una voz cósmica (láser, gorjeo, meteoritos, sonda), movidos
  por `esc_arreglo.fx` desde `song_tick`; azar propio sembrado con la semilla. Medidor por partes (`en_set_clock`,
  `en_prof`, línea de la página Setup). `estela_cuerdas.c`: bucle de muestras en RAM (`EN_RAM`, `str_kernel`;
  idéntico muestra a muestra), dos colas largas, corte a -60 dB, PolyBLEP con 1/dt. Medida de Carlos con la 0.1.1:
  CPU ~50 %.
- **0.1.2.1**: solo CPU, sonido idéntico (WAV igual muestra a muestra). Medida de Carlos con la 0.1.2: CPU ~50,
  CUE 25, ESP 10, ECO 15. `app/dsp/estela_ram.h`: EN_RAM/EN_FAR y copias always_inline de fastmath (exp2, tanh,
  flush). En RAM: `sp_kernel` (ruido), `out_kernel` (eco de cinta, Echoplex, placa y salida de AMB-1, sus funciones
  marcadas EN_INL). `render_bass` no calcula a nivel 0.
- **0.1.3**: la melodía. `app/dsp/estela_voz.c`: voz 0 (esc_cancion.mel; color por canción: theremin, lead,
  flauta; glide en saltos de 4ª, scoop, apoyatura, mordente, trino, vibrato retrasado, humanización; MIDI canal 5) y
  voz 1 (imitación o contramelodía; canal 6), con `voz_kernel` en RAM y control cada 32 en tablas; azar propio.
  `estela_espacio.c`: paneo que se mueve (láser y sonda cruzan, meteoritos y gorjeo por golpe, olas que cruzan,
  viento ±0,85). Medidor con 4 partes (MEL). `notes_off` también en los canales 5 y 6. Carlos sobre la 0.1.2: "los
  efectos se escuchan, me gustaría que los efectos jugaran con el estéreo".
- **0.1.3.1**: Carlos: "AMB todavía genera música y se entremezcla". Con canción (`song`), campanas, pulso, bajo y
  el pad de AMB-1 no suenan ni mandan MIDI, sea cual sea su nivel o P_PADTONE. PROJ_MAGIC "EST2": lo guardado
  antes (posiblemente una pieza de AMB-1 guardada por la 0.1.0) no se carga. Prueba: `par N V` y `amb_voices` en
  el simulador (`tests/scenarios/estela.amb`).
- **0.1.3.2**: medida de Carlos con la 0.1.3.1: CPU 34 (CUE 14, ESP 3, MEL 2, ECO 14). Barridos de ruido (subida,
  caída): cola de 2,5 s (SWP_COLA) con el filtro cerrándose, curvas más llenas, caída ×1,5, paneo que cruza, +3 dB.
- **0.2.0**: `app/dsp/estela_arp.c`: bajo de la canción con el motor de bajo de AMB-1 (`bajo_acorde`: e->bajo en
  36-50, el más cercano; pedal sostenido; `bass.rest` por CAPA_BAJO; ganancia fija 0,15; `bass_to` no actúa con
  canción); arpegio y secuencia grave (esc_nota_arreglo; sierra + SVF resonante con envolvente de filtro, acento,
  slide; estilos ácido, puerta, rodante, eco; `arp_kernel` en RAM; MIDI 7 y 8). El pad sigue CAPA_PAD
  (`song_pad`). `tests/scenarios/first.amb`: el nivel del pad se mira a los 36 s.
- **0.2.1**: medida de Carlos con la 0.2.0: CPU 39 (CUE 14, ESP 5, MEL 4, ECO 14). `app/dsp/estela_perc.c`: los
  golpes de `esc_golpes` (bombo, claves, maracas, conga, güiro; una voz por instrumento; `pc_tono` y `pc_ruido` en
  RAM; MIDI canal 10; su propio xorshift). `estela_glue.c`: Etéreo o Pulso (flujo 8 de la semilla, P 0,6 tras
  Etéreo; tras Pulso, Etéreo). Trozos cortos (el render se parte en los pulsos de reloj): voz, arpegio y percusión
  avanzan su control solo `len` muestras en el último trozo (antes 32). `notes_off` también en los canales 7 y 8.
  La escucha: EDIT a las 2:00 y tres minutos de la canción 2 (Pulso).
- **0.2.1.1**: medida de Carlos con la 0.2.1: CPU 37 (CUE 11, ESP 5, MEL 5, ECO 14). El arpegio se perdía bajo la
  melodía: en `esc_nota_arreglo` la velocidad baja −6 con melodía (antes −14; también en `melodia/src`), y la
  ganancia del arpegio pasa de 0,14 a 0,18.
- **0.2.2**: `app/ui.c`: paleta Nebulosa (K_*), cabecera (VIAJE, tonalidad en castellano, semilla, batería) y
  `draw_viaje` en lugar del jardín (estrellas del flujo 3 de la semilla, carta estelar con constelación del acorde,
  cometa de la melodía, anillo del bajo, ruta de secciones). El motor publica `en_mel_pitch`, `en_mel_env`,
  `en_bass_note`, `en_bass_hits`. `est_escala` pasa el tempo de cada canción nueva a `proj.par[P_TEMPO]`. La escucha
  hace capturas a las 2:45 (Pulso) y al final.
- **0.2.2.1**: medida de Carlos con la 0.2.2: CPU 40, pico 44 (CUE 11, ESP 5, MEL 7, ECO 14). El arpegio se
  tapaba con la melodía (mismo registro, ~8-10 dB por debajo; no deja de tocar): ganancia 0,18 → 0,24, velocidad
  con melodía −2 (antes −6), paseo estéreo ±0,7.
- **0.2.3**: `app/ui.c`: `draw_capas` (V_PAD, botón ENV) y `draw_radar` (V_BELLS, botón ARP); la cabecera nombra
  la página. El motor publica `en_capa[CAPA_N]` (`capas_publicar`, en `estela_perc.c`, cada trozo; sube al momento,
  cae en ~0,3 s). Guion de capturas `tests/escucha/pantallas.amb`.
- **0.2.4**: medida de Carlos con la 0.2.3 (canción Pulso): CPU 40, pico 44 (CUE 14, ESP 5, MEL 9, ECO 13), sin
  cortes. `draw_atmosfera` (V_SPACE, botón FX): aurora, horizonte y cósmicos; el motor publica `en_atm[5]` y
  `en_cz_*` (en `capas_publicar`). En esa página la cabecera no lleva la semilla. Guion `tests/escucha/atmosfera.amb`.
- **0.2.5**: medida de Carlos con la 0.2.4: CPU 40-44 (CUE 16, ESP 5, MEL 9, ECO 14). Mandos de HOME: P_BRIGHT
  (Brillo; `bri_k` también en el arpegio y la melodía), P_DENSITY (Densidad; `dens_g` en arpegio, secuencia,
  percusión, viento, olas, barridos y cósmicos; 40 = 1), P_MOTION (Deriva), P_REVERB (Espacio). Mismas ranuras de
  parámetro: los proyectos guardados siguen valiendo. VIEW_NAME en castellano.
- **0.2.6**: mandos de las páginas. `amb.c`: `arp_lv`, `arp_fk`, `arp_eco`, `seq_lv`, `perc_lv`, `perc_tk`,
  `bajo_lv`, `ens_amt` desde P_BELLS, P_BTONE, P_EVOLVE, P_PULSE, P_HITS, P_HATS, P_BASS y P_DRIFT; P_BOCT y
  P_BASSOCT trasponen arpegio y bajo de canción. `estela_arp.c`, `estela_perc.c`, `estela_cuerdas.c`: usan esos
  niveles. `ui.c`: VIEW_KNOB y etiquetas de ENV, ARP, LFO y SEQ. PIECES con valores neutros; PROJ_MAGIC "EST3".
- **0.2.7**: medida de Carlos con la 0.2.6: mandos bien, CPU igual con todo al máximo; Ensemble apenas se nota
  (pendiente). `ui.c`: `app_splash` (APP_SPLASH, el Arranque en dos bandas; `ui_frame` lo deja 2,5 s solo en el
  primer `ui_init`), `salto_fase` / `draw_salto` (últimos 16 s del final y 3 s de llegada; `est_n` en
  `estela_glue.c`). `tests/escucha/salto.amb`.
- **0.2.8**: medida de Carlos con la 0.2.7: CPU 30 en el salto (CUE 11, ESP 0, MEL 5, ECO 7), sin tirones. El
  Registro (DISENO.md §9.1): `app.h` `fav_t` y `proj.fav[16]`, `nfav` al final del proyecto (lo guardado antes, más
  corto, se carga con 0); `estela_glue.c` `est_viajar` (genera en el búfer de la siguiente y pasa con `en_next`) y
  `est_semilla_nueva`; `ui.c` V_REG, `reg_guardar` (SAVE mantenido, en lugar de la receta), `reg_viajar` (SEL),
  `reg_borrar` (SEL mantenido), PRESETS recorre el Registro (ya no las piezas), `draw_registro`. Tests: `registro.amb`
  nuevo; `help.amb` y `migrate.amb` al día.
- **0.2.8.1**: Carlos con la 0.2.8: de cinco favoritos, dos guardados. La tarjeta de ayuda de SAVE salía a 0,9 s y
  el favorito a 1,5 s: soltar entre medias no guardaba. `ui.c`: FAV_HOLD 1 s y SAVE sin tarjeta.
  `tests/scenarios/favoritos.amb`.
- **0.2.9**: Carlos con la 0.2.8.1: favoritos bien. Ensemble: P_DRIFT 0..50 la mezcla (`ens_amt`), 50..100 el
  ancho y la profundidad (`ens_ancho` → `ens_w2` en `estela_cuerdas.c`); nivel compensado; PIECES a 50.
  `tests/escucha/ensemble.amb`.
- **0.2.10**: Carlos con la 0.2.9: el Ensemble se nota. Contra-arpegio: `estela_cancion.h` `contra_en` y `contra`
  al final de `esc_arreglo`; `estela_arreglo.c` `gen_contra` (flujo 10) y `esc_nota_arreglo` voz 2 (copiados a
  `melodia/src`); `estela_arp.c` AR_N 3 (k 2: el contra, canal 9); `amb.c` `notes_off` hasta el canal 9; `host.c`
  `expect contra`.
- **0.2.11**: el estéreo de los arpegios: `estela_arp.c` `ar_pan_modo` (BARRIDO, FIJO, RETARDO, de un hash de la
  semilla), `ar_lado`, un solo paseo `ar_pan` (el contra en espejo), copia retrasada en `arp_kernel` (`ar_hbuf`, 1024
  muestras, 12-24 ms). `host.c` `expect seed_hi`. `tests/escucha/estereo.amb`.
- **0.2.11.1**: PAN_FIJO solo con CONTRA_SIEMPRE; si no, barrido o retardo (bit 13 del hash).
- **0.2.12**: medida de Carlos con la 0.2.11.1: CPU ~40, pico 47. El arpegio alto: `alto_en` y `alto` en
  `esc_arreglo` (tiradas al final del flujo 10), `esc_nota_arreglo` voz 3 (secciones desde el 40 %, sin inicio ni
  final); `estela_arp.c` AR_N 4 (k 3, canal 11); `amb.c` `notes_off` canal 11. `melodia/src` al día.
- **0.2.12.1**: Carlos no oía el contra ni el alto (medido: −8 y −16 dB respecto al arpegio). Contra sin oscurecer y
  ganancia 0,30; alto con base x3, ganancia 0,34 y velocidad 80; fijo a ±0,8.
- **0.2.13**: sin PAN_FIJO; BARRIDO o RETARDO mitad y mitad (`h % 10 < 5`); el alto con su propio modo
  (`ar_alto_modo`, bit 20) y lado (bit 21). Barrido: `ar_pan` a 0 al cargar, fases arpegio 0,25 (derecha), contra 0,75
  (izquierda), alto 0; anchura 0,85 (alto 0,7). Retardo: arpegio +1, contra −1, alto según el lado; tres copias
  (`ar_hbuf[3][1024]` int16, escala 16384) con retardos de los bits 9, 22 y 26. `tests/escucha/estereo2.amb`.
- **0.2.13.1**: Carlos: CPU ~43-44, pico 48 con la 0.2.13. `estela_arreglo.c`: la primera estrofa no retrasa el
  arpegio si el inicio acaba con él (misma tirada). `estela_arp.c` `ARP_BAJA` 0,75 en arpegio, contra y alto.
  `tests/escucha/primera_a.amb`.
- **0.2.13.2**: `estela_arreglo.c` `nota_de_melodia`: si los tonos del acorde chocan todos con la melodía (nota de
  paso larga), arpegio, contra y alto tocan la nota de la melodía en su registro; la secuencia sigue callando.
- **0.2.13.3**: `ALT` {0,1,2,3} (antes sin la 3ª). `nota_de_escala` sustituye a `nota_de_melodia`: la nota de la
  escala local más cercana que no choque ni doble la melodía.
- **0.2.14**: la Mezcla. `amb.h` P_MEL, P_ARPM, P_ARPG, P_ARPA (28-31; def 70, también en las 8 recetas); `amb.c`
  `mel_lv`, `arpm_lv`, `arpg_lv`, `arpa_lv` (lv70); `estela_voz.c` y `estela_arp.c` los multiplican. `ui.c` V_MIX
  antes de V_REG (sin botón). `app.h` PROJ_FORMAT 5; `project.c` `from_v4` (con el Registro). `host.c` `storev4`;
  `tests/scenarios/migrate4.amb`; `registro.amb` espera view 8. `tests/escucha/mezcla.amb`.
- **0.2.14.1**: sin V_MIX (registro.amb vuelve a view 7). `ui.c`: `mix_sel`, `arp_sel`, `vista_ant`, `vol_t`;
  MIX_CAPA/MIX_PAR/MIX_NOMBRE y ARPV_PAR/ARPV_NOMBRE; SELECT en ENV y ARP elige, PRESETS cambia el volumen
  (`vol_decir`), SELECT ya no cambia de página; SAVE corto `reg_abrir` (o vuelve), mantenido `reg_guardar` (que guarda
  aunque ya fuera favorita). `draw_capas` marco y muesca; `draw_radar` los tres volúmenes. Tests: first.amb (SELECT y
  PRESETS en ENV y ARP), migrate*.amb y registro.amb con SAVE corto/largo.
- **0.2.15**: P_PADBRI, P_MELBRI, P_MELECO, P_MELVIB, P_SEQF, P_SEQECO (32-37, def 50; `pad_bri` en el paso bajo del
  bus del pad, `mel_bk`, `mel_eco`, `mel_vib`, `seq_fk`, `seq_eco`). `ui.c` MIX_KNOB/MIX_LABEL, `view_knob()` y
  `knob_label()` en lugar de VIEW_KNOB/KNOB_LABEL. PROJ_FORMAT 6; `project.c` macro VIEJO(N, NP) para los formatos 4 y
  5. `host.c` storev5; `tests/scenarios/migrate5.amb`; `tests/escucha/canal.amb`.
- **0.2.15.1**: VIEW_NAME y cabecera de V_PAD: "Mezcla" / "MEZCLA" (antes Capas).
- **0.2.16**: `app.h` fav_t con `mandos`, `nombre[12]`, `par[48]` (int8); fav_v1_t para los formatos 4-6; PROJ_FORMAT
  7; VIEJO(6) y conversión de favoritos. `ui.c` `fav_mandos`, `fav_global`; `reg_viajar` aplica los mandos; nombre:
  `nom_empezar/terminar/letra/decir`, EDIT en V_REG, SELECT cursor y PRESETS letra; `draw_registro` y la tira.
  Ojo: en `draw_knobs` el hash de `touched` (-1) llena los bits altos: lo nuevo, en otro `hash()`. `host.c` storev6,
  `expect fav0_nombre/fav0_mandos`. Tests favoritos.amb (corto abre el Registro) y favoritos2.amb.
- **0.2.17**: `estela_cuerdas.c` `pad_hs` (+1/-1/0), `pad_hs_d` (12-20 ms) de un hash de la semilla (0x9E3779B1, al
  cambiar de canción en `render_strings`); en `str_kernel` el centro `m` de un lado se cambia por `ens[ens_w - d]`.
  `tests/escucha/pad_retardo.amb`.
- **0.2.18**: `ui.c` `help_lines` en castellano (HOME, LFO, SEQ, FX, GLO, EDIT, REC, OCT-/OCT+), say/warn y la
  tabla de `speak_dump`; KNOB_LABEL de FX y GLO, Luces No/Si/Teclas. `amb.c` ETIME_NAME "1 comp"... y ONOFF No/Si
  (`amb_test.c` espera "1 comp"). EDIT dice SIGUIENTE CANCION sin "al compás": con canción, C_NEXT la acaba ya.
- **0.2.18.1**: `amb.c` en_set(P_BOCT) ya no llama a `bell_ring` (la campana de AMB-1). `tests/escucha/oct.amb`.
- **0.2.19**: `estela_glue.c` `est_cadena` (host 1 por defecto, FM-1 const 0): `est_siguiente` da
  `est_semilla_nueva(plat_ticks24() ^ plat_ms() << 8)`; `est_semilla_ant`. `ui.c` EDIT: `est_viajar(semilla nueva,
  est_estilo_de(...))`, "CANCION NUEVA". `host.c` comando `cadena N` y `expect seed_azar`. Test `azar.amb`. Ojo: en
  el host plat_ticks24 es el reloj real, así que con `cadena 0` las semillas cambian en cada ejecución.
- **0.2.20**: `estela_glue.c` historial `hs_sem/hs_est[8]`, `hs_poner`, `est_historial(d)`, `hs_ir` (lo limpia
  `est_viajar`; en el cambio de canción, si viene del historial no se añade). `ui.c` `cancion_nueva()` (EDIT y OCT+
  desde la última); OCT ya no toca P_BOCT. `draw_knobs` sin los puntos de página; VIEW_NAME Secuencia, Ajustes.
- **0.2.21**: `dsp/estela_teclado.c` (TK_N 4: sierra + SVF, `tk_on/off/quiet`, `tk_kernel` en RAM, MIDI canal
  12), `amb.c` C_TECLA y `en_tecla(n, vel)`, `en_tk_n`. `ui.c`: toggle_note quitado; `tk_ajustar` (a `pool_abs`),
  `tk_tocar`, `tk_tecla[NKEYS]`, `tk_midi[128]`; las teclas y el MIDI canal 1 tocan. `host.c` `expect teclado`. Test
  `teclado.amb` (en el simulador: `key N down/up`, no `key N 100`).
- **0.2.22**: `estela_cancion.c` `esc_tonica_de(semilla)` (los dos primeros sorteos de esc_generar; copiado a
  melodia/src). `ui.c` `cancion_nueva(tonica)`: busca semilla con esa tónica (hasta 400); EDIT mira `ui.keys`.
  `estela_glue.c` `est_pref` (0 azar, 1 Etérea, 2 Pulso) en `est_estilo_de`; `est_fijada` (la puso est_viajar: no
  se rehace). `ui.c` `estilo_elegir` en ALGO (set_mode quitado). `host.c` `expect estilo`.
- **0.2.23**: `estela_espacio.c` FX_LASER/CZ_LASER: el Haz (2 senos con batido `cz.ratio`, octava, temblor `cz.lfo`,
  envolvente seno², caída 0,5-1 oct en 2-4,5 s). `ui.c` CZ_NOMBRE "HAZ". `tests/escucha/haz.amb`.
- **0.2.24**: `ui.c` cabecera: TAG[NVIEWS] (una etiqueta por página); VIEW_NAME "Arpegios".
- **0.2.25**: `estela_cancion.c` tras "nada después del final": la última nota de la melodía a ~4 s (mín. 1 compás) y
  `total` = fin de la melodía (redondeado a compás) + ~6 s en compases (mín. 1; el último bloque, al menos 1 compás);
  `compases` del último bloque al día. Sin azar. Copiado a melodia/src.
- **0.2.26**: `estela_cuerdas.c` `cc` + `cc_elegir(semilla)` (hash propio), `phaser_coef` con `cc.rate/f_lo/oct/compas` y
  `cc_sec_v`; realimentación `cc_col` (antes 0,45) con `cc_sec_c` por sección; `str_kernel` estéreo (`dif`, x gB);
  wow de cinta en `inc`; `ens_amt * cc.ens_k`. `en_cc_*` para la cabecera de Mezcla (`ui.c`, ton[40]).
- **0.2.27**: `estela_voz.c` VC_N = 7 (THEREMIN, LEAD con suboctava, FLAUTA de cinta, LFASE, CFASE, CORO, SYNTHI);
  pesos por estilo en `vz_song_load` (`vz_azar`), `vz_color_set` con `mel_son` (P_MELSON 38, 0 al azar). Phaser de
  la voz (`ap[4]`, `vz_pa`), formantes del coro (VZ_F1/F2), wow común (`vz_wow`, `vz_wow2`), deriva del synthi.
  Proyecto formato 8 (`from_v7`); host `storev7`, `expect mel_color`; test `melodia.amb`. Mezcla, canal Melodía:
  mando 1 = Sonido. La cabecera de Mezcla entra en la firma (`en_cc_*`, `en_mel_color`).
- **0.2.28**: `estela_arp.c` `tb` por voz (TB_SIERRA, BERLIN, BURBUJA, PULSO, ORGANO, METAL) con pesos por voz y hash de
  la semilla; `ar_x` por trozo (ancho del pulso, relación del metal, coeficiente del phaser); 4 polos `s3/s4`; viaje
  `ar_viaje`; LFO común `ar_lfo`; ganancias TBG. ARP_ECO más pellizcado. Generador: `esc_arreglo.seq15` (flujo 11),
  la secuencia con `(t - sec.ini) % 15`. `en_ar_tb[]`, host `arptb N`, `expect arp_tbN`, `expect seq15`; test
  `arpegios.amb`. Página Arpegios: timbres abajo (`draw_radar`).
- **0.2.29**: `estela_espacio.c` CZ_LATIGO/LLUVIA/ONDA; paleta `sp_pal[4]` (hash en `sp_song_load`; el generador sigue
  con 4 tipos y `sp_fx_start` los cambia); variantes `sp_resp`, `sp_cinta`, `sp_asp`, `sp_boom` (estruendo: `boom`).
  `amb.c`: `eco_tipo` (oscuro/claro: `eco_lp`, `eco_fbk`; ida y vuelta: tercera lectura `tape_read(d*0.5)` a la
  derecha), `eco_fbx` del látigo, `rv_k` de la placa. `estela_cuerdas.c`: fase lenta (`cc_fl`, ventana en
  `cc_elegir`). Pantalla: `en_sp_var`, `en_fase_lenta`. Host: `fxprobar N`, `expect paleta|eco_tipo|cz|fase_lenta`;
  test `efectos.amb`.
- **0.2.30**: P_TKLV/TKSON/TKBRI/TKECO, P_ARPTB, P_SEQTB (formato 9; `NUEVO(7|8)` en project.c, host `storev8`).
  Mezcla: MIX_N 7 (TECLADO, `MIX_CAPA` 0xFF, sin barra); ARPEGIOS mando 1 Timbre, SECUENCIA mando 4 Timbre.
  `estela_teclado.c`: 4 sonidos, `tk_lv`, `tk_bk`, `tk_eco`. `estela_arp.c`: `ar_azar[]` + `ar_tb_set()` (se quita
  el `arptb` del simulador). `estela_voz.c`: VC_METAL (`fenv`). `estela_cuerdas.c`: `cc_r4` (4' en la capa A con
  la fase al doble; fuera con `en_shed`). Host: `expect cuerdas4`. Test `mandos030.amb`.
- **0.3.0**: generador v2, fase 1 (`../ESTUDIO_generador_v2.md`). `estela_cancion.h`: perfil de canción
  (`ESC_PERFIL`: estilo ESTX_* en los bits 0-3, variedad VAR_* en los 4-5; 0 y 1 son el v1 tal cual), `ESTX_*`
  (Hipnótico sobre Pulso; Deriva y Cántico sobre Etéreo), `CAR_*`, campos `perfil`, `caracter`, `gen`, `tema`,
  `crece`; formas 5 (arco) y 6 (crece). `esc_generar`: lo del v2 tira del flujo 12 (presupuesto de novedades,
  tempo de los estilos, forma, pedal, velocidad armónica, Deriva con bucles al doble, melodía escasa, tema que
  vuelve en la última estrofa, desarrollo en el puente y recuerdo en el final). `esc_arreglar`: flujo 13
  (capas por carácter, secuencia que no para en el Hipnótico, `arreglo_crece`); `gen_efectos`: la Deriva, olas y
  cósmicos en todas las secciones. Comprobado: 3000 canciones de cada perfil v1 dan lo mismo que la 0.2.30 (notas,
  acordes, arreglo). `estela_glue.c`: `est_estilo_de` da el perfil (flujo 13 para los estilos nuevos),
  `est_variedad()` de `proj.variedad` (0 MEDIO, 1 AVENTURERO, 2 CLASICO: lo guardado antes trae 0; el simulador
  empieza en 2). Sin cambio de formato: `variedad` ocupa `rsv0[0]`; los favoritos guardan el perfil en `estilo`.
  Ajustes: mando 1 Variedad (antes Tónica, que la pone la canción). ALGO: 6 posiciones. Viaje: el estilo con su
  color y ARCO/CRECE/TEMA. Host: `variedad N`, `algo N`, `generar N P`, `expect caracter|forma|tema|crece|gen|
  variedad|algo|fav0_estilo`; test `generador_v2.amb`. `melodia/pc/comprobar_canciones.c -g P`.
- **0.3.0.1**: `estela_glue.c` `est_rehacer_pedir()`: ALGO y Variedad ya no llaman a `est_preparar` en cada paso;
  `estela_frame` rehace la siguiente 800 ms después del último paso o al acabar la canción (EDIT). Test
  `generador_v2.amb` ampliado.
- **0.3.1**: P_RUI, P_COS (formato 10; `NUEVO(9)`, que conserva también `variedad`; host `storev9`). `amb.c`: `rui_lv`,
  `cos_lv` (lv70). `estela_espacio.c`: el ruido (bruma, viento, olas, barridos, estruendo) por `rg = dens_g *
  rui_lv`; los cósmicos por `cos_lv`. Mezcla: MIX_N 9 (RUIDO y COSMICOS antes de PERCUSION; TECLADO, 8). Tests
  `migrate9.amb`, `mandos030.amb` ampliado.
- **0.3.2**: P_RUIF, P_RUIECO, P_RUIREV, P_COSF, P_COSECO, P_COSALT (formato 11; FAV_NPAR 48 -> 56, `fav_v48_t` para
  los formatos 7 a 10 en `NUEVO`; `NUEVO(10)`, host `storev10`). `amb.c`: `rui_tilt`, `rui_eco`, `rui_rev`,
  `cos_tilt`, `cos_eco`, `cos_alt` (`tilt_de`, `envio_de`). `estela_espacio.c`: `sp_kernel` con inclinación (un polo
  a 600 Hz, `rf_lp`) y envíos del ruido; los cósmicos con un polo a 1,5 kHz (`cf_lp`), envío al eco y la altura en
  `sp_fx_start` y en el látigo, la lluvia (tope 9,5 kHz) y la onda. Tests `migrate10.amb`, `mandos030.amb`.
- **0.3.3**: `project.c` `project_fresh()`: cada `slot` a su receta (`recipe`) y `take` de la pieza que suena
  (Afinar y MIDI, globales, se quedan); `app.c` `app_init` lo llama tras `project_load()`. Lo guardado (Registro,
  Variedad, Luces, pieza) sigue cargándose; los mandos de la sesión no. Test `sesion.amb`; migraciones y `motion.amb`
  esperan la receta tras reiniciar.
- **0.3.4** (fase 2): `ESC_FASE2` (bit 6 del perfil; `ESC_PERFIL` lo pone con MEDIO y AVENTURERO; los perfiles sin
  él, idénticos a la 0.3.3). `esc_generar`: flujo 14 (`r3`): modulación si `nov < tope` (P 0,5): `ZONA_TONO`,
  `ZONA_RELATIVO` o la nueva `ZONA_DOMINANTE` (bucle del puente con `trans` 7, melodía con `dg` -4, frase C con centro
  -3); `c->modula`, `c->respira`, `info.resp_amp` (15-30 décimas); `sec[].resp` (décimas al acabar la sección) y
  `esc_resp_en()`, lineal en cada sección. `esc_arreglar`: subida y caída de ruido en las fronteras de zona si
  `modula`. Motor: `tempo_resp` en `tempo_set` (solo `step_len`; `echo_time` no se toca), `song_tick` lo pone en cada
  semicorchea, `song_load` lo vuelve a 0; el phaser al compás lo suma. UI: MOD en la Viaje. Host: `info`, `expect
  fase2|zona|modula|respira|tempo_resp`, `generar` cuenta zonas. Tests `fase2.amb`, `generador_v2.amb`.
- **0.3.5**: `estela_espacio.c`: `CZ_BURBUJAS, CZ_ANILLO, CZ_NEBULOSA, CZ_SONDA, CZ_DERIVA, CZ_ONDA` (CZ_N 7), con
  envolvente trapezoidal (`cz.sube`, `cz.cae`), `len` 8-15 s y paneo lento; paleta con pesos nuevos; `fxprobar` 1-6.
  `ui.c`: nombres y dibujos de los nuevos. `estela_arp.c`: Octava con `par[P_BOCT] - 1` y suelo 45 (contra 48).
  `estela_arreglo.c`: ácido 0,15 en Pulso; sin efectos propios en la modulación. Test `efectos.amb`.
- **0.3.6**: `esc_arreglo.escalera` (`ESCALERA_*`), `esc_g/esc_m/esc_a/esc_afin/esc_mfin`; `gen_escalera` (flujo 15)
  al final de `esc_arreglar`: el grave en la voz del contra (patrón de bajo, `nota_paso` con `grave`, 33-52), el alto
  copia (voz 0 + 12) o contrapunto (`alto`, generado si no había). `esc_capa_activa`: con escalera, CAPA_ARP es la
  ventana del medio y CAPA_BAJO calla desde el grave (sin secuencia). `estela_arp.c`: el grave con `12 * par[P_BOCT]`
  y 31-60. `estela_cuerdas.c`: `ens` int16[2048] (`ENS_K`), `pad_hs` 85 %, 15-25 ms, `hs_dl` con LFO 0,07 Hz ±1,5 ms,
  coro ×0,8; `en_haas_ms`. `estela_voz.c`: `vz_hbuf` int16[1024], `vz_hs` 35 %, 15-22 ms, lado contrario a `pad_hs`;
  `en_haas_mel`. Host: `haas_ms`, `haas_mel`, `expect escalera`. Test `escalera.amb`.
- **0.3.6.1**: la sonda fuera de la paleta (`W` con peso 0; el sorteo nunca elige un cósmico sin peso).
- **0.3.7**: `CZ_FILTRO/VOCES/PLANEO/ARMONICOS` (7-10), `CZ_N` 11; pesos `W` con la sonda a 0; `fxprobar 16-19`; `ui.c` nombres y dibujos 7-10; host `paleta` con dos cifras por cósmico.
- **0.3.7.1**: cuerdas como en la 0.3.3 (`pad_hs` 4/10, 12-20 ms, `HS_MUEVE 0`, `HS_CORO 1`); `ENS_K` 4096 (con 16384 recortaba a 2) y el retardo de la melodía también a 4096.
- **0.3.8**: `VC_FLANGER/VC_PWM/VC_CANTO` (8-10), `VC_N` 11; synthi nuevo (sierra + pulso, `fenv`); `vz_fl` int16[512] (flanger), `vz_pwm`; `GN[VC_N]` (sonoridad igualada, LUFS); `PESO[4]` (los nuevos solo con `fase2`); P_MELSON 0-11.
- **0.3.9**: compás por canción: `cb` (16 o 12) y `metro` (`METRO_44/34/68`) en `esc_cancion`; bit `ESC_COMPAS` del perfil (los favoritos sin él no cambian); flujo 16. 6/8 en Pulso/Hipnótico, 3/4 en Etéreas de ≤72 bpm, 30 %. `estela_cancion.c`: `cb`, `ft`, `tp`, `m68`; `estela_arreglo.c`: `pn`, `m68`, `patron_68`, percusión y escalera en 6/8. Host `compas 12|16|68`, `expect compas`; test `compas.amb`; `comprobar_canciones -c 12|68`.
- **0.3.9.1**: `draw_viaje` muestra "6/8" o "3/4" junto al tempo (provisional: se quita en la definitiva, con las indicaciones de CPU).
- **0.3.10**: polimetría: `arr.ciclo[3]` (arpegio, grave contra/escalera, secuencia), `gen_poli` (flujo 17), bit de perfil `ESC_POLI` 0x08 (el estilo pasa a los bits 0-2); `ciclo_de` en `esc_nota_arreglo` (también el eco). Pantalla "POLI" (provisional). Host `ciclo A C S`, `expect poli`. `generador_v2.amb` con el perfil +8.
- **0.3.10.1**: en 6/8 la percusión es solo el bombo en 1 y 4 (tras `gen_percusion`, sin cambiar el azar). Host `perc68 0|1|2` (solo bombo / la de la 0.3.9 / sin).
- **0.3.10.2**: `gen_poli`: Pulso 0,55, Hipnótico 0,7 (antes 0,35 y 0,5).
- **0.3.10.3**: `project_fresh` pone `proj.variedad = 0` (MEDIO) al encender (no en el simulador). Estudio 0.3.11 dentro, inactivo: `esc_motivo` (host `motivo N`, `expect temacm`, `comprobar_canciones -m N`).
- **0.3.11**: `c->motivo` (`MOT_LENTO/INVERTIDO/RECORTADO/VOZ`), flujo 18, con `ESC_POLI` y fase2; `WM[3][4]`; MOT_VOZ pasa las notas del puente a `imi` (-12) tras `poner_contra` y ordena `imi`. Host `motivo N` (0 el de la canción, 1-4 forzado), `expect motivo`; `comprobar_canciones -m`.
- **0.3.12**: `c->doce` (12/8): 40 % de las 6/8 con `ESC_POLI` (segunda tirada del flujo 16); acordes ×2 como la Deriva; bombo solo en el paso 0. Host `compas 128`. El 5/4 se probó (commit 053a58c) y se revirtió.
- **0.3.13**: RAM: `ESC_MAXMEL` 240, `ESC_MAXIMI` 140, `ESC_MAXACS` 150, `ESC_MAXMARCAS` 80, `ESC_MAXFX` 64 (máximos medidos 163/91/105/55/37 en 120 000 canciones); `vz_hbuf` y `vz_fl` con `EN_POOL`. El pool debe dejar 8 KB libres (comprobación del build). Pendiente: `ar_haas_d` llega a 1058 > `HAAS_N` 1024.
- **0.3.13.1**: `ar_haas_d` limitado a `HAAS_N - 2`.
- **0.4.0 (estudio)**: suites (`esc_suite`, host `suite S`, `expect suite`/`tonmodo`); sin activar en el aparato.
- **0.4.1**: `gen_efectos_mas` (flujo 20, `esc_mas_fx`, solo gen 2); `ESC_MAXFX` 96; `en_cfase_nueva` (cuerdas con fase sin batido). Estudio sin usar: `en_fase_suave`.
- **0.4.2**: suites en el aparato: `est_sui`/`est_sui_sig`, `est_suite_plan` (flujo 19), `est_mov_semilla`, `est_gen_mov` (regenera el 1.º si hace falta el gancho), `est_suite_toca` (flujo 21; no en la cadena del simulador), ALGO `PREF_SUITE`/`PREF_SIN`; favorito de suite: `rsv[0]` bit 0; historial `hs_sui`/`hs_mov`. Host: `suite S`, `algo 6`, expects `suite_mov`, `suite_n`, `sui_lo`, `fav0_suite`.
- **0.4.2.1**: AL AZAR sin suites; `PREF_AVECES` (A VECES SUITE) sustituye a `PREF_SIN`.
- **0.4.3**: `su_n` 3 o 4 (Aventura, forma acabada en cumbre, P 0,5; tiradas al final del flujo 19); `est_suite_plan(semilla, var)`; el guiño final, en el último movimiento.
- **0.4.3.1**: VC_CANTO segunda sierra 0,45 a +3 cents; VC_FLANGER realimentación 0,25, mezcla 0,8/0,45, barrido 2-3,5 ms.
- **0.4.3.2**: VC_CANTO: segunda sierra a la octava exacta (0,22).
- **0.4.4**: `draw_astro` en ui.c: la ruta del Viaje dibuja astros por tipo de sección en lugar de letras.
- **0.4.4.1**: `draw_radar`: los volúmenes de los arpegios con barra; gris si esa voz no toca.

- **0.4.4.2**: `draw_astro` monocromo (K_ACC/K_DIM), formas por silueta.
- **0.4.5**: `EN_MEDIDORES` (0) en ui.c oculta CPU, medidor por partes y POLI.
- **0.4.6**: textos de pantalla en inglés (ui.c, amb.c, ESC_NOMBRE_ESTX); ES_NOTA/ES_MODO ahora nombres ingleses.
- **0.4.6.1**: cósmicos largos (CZ_FILTRO..CZ_ARMONICOS) sobre la tónica de la zona (`sp_tonica_en`); armónicos sin 5.º y 7.º; filtro menos resonante.
- **0.4.6.2**: textos otra vez en castellano; `tools/ingles.py` genera el inglés. CZ_DERIVA en la tónica. La sección, en RUTA_Y-20.
- **0.4.6.3**: CY 66, etiquetas de notas a CR+11, RUTA_Y 127.
- **0.4.7**: `esc_mel3` (1): carácter melódico (flujo 22, `mc`) y elección entre las 5 mejores (`mc_top`); `est_sin_mel3` para favoritos sin rsv[0] bit 1.
- **0.4.7.1**: EN_SHED_UP 72, EN_SHED_DOWN 58 (antes 62/50).
- **1.0 (preparación)**: LICENSING.md, NOTICE, README.md, BUILDING.md y docs/MANUAL.md de ESTELA, en inglés; capturas en inglés en docs/img (las de AMB-1, fuera); cabecera "Modificado para ESTELA" en los ficheros de AMB-1 cambiados; fm1.toml: descripción, captura y créditos. `tools/ingles.py`: el bemol no se vuelve mayúscula ("Bb", no "BB"). El .fwsc no cambia.
- **0.4.7.2**: autor Carlos Lopez-Paez en las cabeceras; sonido de melodía 7 "Modular" (antes "Synthi").
- **0.4.8**: barra del teclado en la Mezcla (`en_tk_nivel`), P_TKOCT, 8 sonidos de teclado (TK_SOLISTA con 4 polos y phaser), timbre de la secuencia en el mando 1; PROJ_FORMAT 12.
- **0.4.9**: Sonido de la melodía "Tu" (P_MELSON 12, en_tu, proj.PROJ_TU = rsv[0]): el teclado toca la melodía.
- **1.0.0**: la primera publicada. En inglés con `tools/ingles.py` (BUILDING.md, Language); también en castellano. El remoto de AMB-1 pasa a `upstream`; el workflow de release, solo a mano.
- **1.1.0**: publicación desde GitHub con la etiqueta (workflow de release con castellano, inglés, firma y la web en GitHub Pages: `tools/make_pages.py`, job `pages`); hoja de resumen `docs/CHEATSHEET.md`; `repo`, `install` y `site` en `app/fm1.toml`; identidad de publicación FM-1_351010100; fmhub.json con play y cheat, tipo synth.
- **1.1.1**: la versión de GitHub con un solo `.fwsc` (inglés; el castellano en `-es.zip`); el emulador del navegador (PLAT_WEB) empieza en Variedad MEDIO, como el aparato.
