# ESTELA sobre AMB-1

Copia de trabajo de AMB-1 (charlesvestal/fm1-amb, commit 9157f76, MPL-2.0) para construir ESTELA por versiones.
Rama `estela`. Los ficheros cambiados conservan su cabecera MPL-2.0 de Charles Vestal y añaden la nuestra. El diseño
está en `../../DISENO.md`; las pruebas, en `../PRUEBAS.md`.

Compilar (la toolchain y el SDK de JieLi están en la copia de `compilacion/`, fuera de este árbol):

    T="/home/carlos/Mi Firmware Mvave Fm1/compilacion/fm1-amb/base/.toolchain"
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
