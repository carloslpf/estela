/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Charles Vestal
 * Modificado para ESTELA (c) 2026 Carlos Lopez-Paez */
/* AMB-1 in fm1-base's host simulator (host/plat_host.c, which includes app.c and so this): AMB-1's checks for
 * "expect", its command, a reboot and the screen reader's dump.
 *
 * AMB-1's checks: playing frozen view piece pool dirty sixteenths ext pad_level bass_level chordroot chordN loopnotes
 * parN battery (fm1-base's own: store_writes clocks_out midi_out peak_db_max peak_db_min). Its commands: storev3 N, storev4 N, storev5 N, storev6 N, storev7 N, storev8 N, storev9 N, storev10 N, storev11 N
 * (the project as AMB-1 0.9 before the layer pages wrote it, format 3, the playing piece's Pad at N); battery N (the
 * battery read as N, plat.h's plat_battery: -1..4; "battery off" the simulator's own, full). */

int app_expect(const char *what, int *got)
{
    int g;
    if (!strcmp(what, "playing"))
        g = en_playing;
    else if (!strcmp(what, "frozen"))
        g = en_frozen;
    else if (!strcmp(what, "view"))
        g = ui.view;
    else if (!strcmp(what, "contra"))            /* ESTELA 0.2.10: el contra-arpegio de la canción (CONTRA_*), y el estilo del arpegio x10 */
        g = est_buf[est_cur].arr.contra_en + 10 * est_buf[est_cur].arr.arp[0].estilo + 100 * est_buf[est_cur].arr.alto_en;
    else if (!strcmp(what, "fav0_nombre"))       /* ESTELA 0.2.16: las dos primeras letras del primer favorito */
        g = (int)((uint8_t)proj.fav[0].nombre[0] | (uint8_t)proj.fav[0].nombre[1] << 8);
    else if (!strcmp(what, "fav0_estilo"))       /* ESTELA 0.3.0: el perfil del primer favorito */
        g = proj.fav[0].estilo;
    else if (!strcmp(what, "suite_mov"))         /* ESTELA 0.4.2: el movimiento de la que suena (-1: suelta) */
        g = est_buf[est_cur].suite_n ? est_buf[est_cur].suite_mov : -1;
    else if (!strcmp(what, "suite_n"))
        g = est_buf[est_cur].suite_n;
    else if (!strcmp(what, "fav0_mel3"))         /* ESTELA 0.4.7: 1 si el primer favorito se guardó con el carácter */
        g = proj.nfav ? proj.fav[0].rsv[0] >> 1 & 1 : -1;
    else if (!strcmp(what, "melcar"))            /* ESTELA 0.4.7: el carácter melódico de la que suena */
        g = est_buf[est_cur].melcar;
    else if (!strcmp(what, "fav0_suite"))        /* ESTELA 0.4.2: 1 si el primer favorito es una suite */
        g = proj.nfav ? proj.fav[0].rsv[0] & 1 : -1;
    else if (!strcmp(what, "sui_lo"))            /* ESTELA 0.4.2: la suite de la que suena (16 bits bajos; 0 suelta) */
        g = (int)(est_sui & 0xFFFFu);
    else if (!strcmp(what, "fav0_mandos"))
        g = proj.fav[0].mandos;
    else if (!strcmp(what, "nfav"))              /* ESTELA 0.2.8: favoritos en el Registro */
        g = proj.nfav;
    else if (!strcmp(what, "piece"))
        g = proj.piece;
    else if (!strcmp(what, "pool"))               /* the scale, relative to the root (hex ok) */
        g = proj.pool;
    else if (!strcmp(what, "battery"))
        g = batt();
    else if (!strcmp(what, "dirty"))
        g = ui.dirty;
    else if (!strcmp(what, "seed_lo"))           /* ESTELA: la semilla que suena (16 bits bajos) y el guardián */
        g = (int)(est_semilla & 0xFFFFu);
    else if (!strcmp(what, "tonmodo"))           /* 0.4.0 (estudio): tónica*10 + modo de la que suena */
        g = est_buf[est_cur].tonica_pc * 10 + est_buf[est_cur].modo;
    else if (!strcmp(what, "suite"))             /* 0.4.0 (estudio): movimiento*10 + movimientos de la que suena */
        g = est_buf[est_cur].suite_mov * 10 + est_buf[est_cur].suite_n + 100 * est_buf[est_cur].cumbre;
    else if (!strcmp(what, "estilo"))            /* ESTELA 0.2.22: el estilo de la que suena (EST_*; 0.3.0: el perfil) */
        g = est_estilo;
    else if (!strcmp(what, "caracter"))          /* ESTELA 0.3.0: el generador v2: CAR_*, la forma, el tema, crece, gen */
        g = est_buf[est_cur].caracter;
    else if (!strcmp(what, "forma"))
        g = est_buf[est_cur].forma;
    else if (!strcmp(what, "tema"))
        g = est_buf[est_cur].tema;
    else if (!strcmp(what, "crece"))
        g = est_buf[est_cur].crece;
    else if (!strcmp(what, "gen"))
        g = est_buf[est_cur].gen;
    else if (!strcmp(what, "fase2"))             /* ESTELA 0.3.4: la fase 2: modulación (ZONA_*), tempo que respira */
        g = est_buf[est_cur].fase2;
    else if (!strcmp(what, "zona"))
        g = est_buf[est_cur].zona;
    else if (!strcmp(what, "modula"))
        g = est_buf[est_cur].modula;
    else if (!strcmp(what, "respira"))
        g = est_buf[est_cur].respira;
    else if (!strcmp(what, "compas"))            /* ESTELA 0.3.9: el compás de la que suena (16 o 12) */
        g = est_buf[est_cur].doce ? 128 : est_buf[est_cur].metro == METRO_68 ? 68 : ESC_CB(&est_buf[est_cur]);   /* (68: el 6/8; 128: el 12/8) */
    else if (!strcmp(what, "motivo"))            /* ESTELA 0.3.11: MOT_* de la que suena (+10 si tiene tema) */
        g = est_buf[est_cur].motivo + 10 * est_buf[est_cur].tema;
    else if (!strcmp(what, "temacm"))            /* ESTELA 0.3.11: el tema que vuelve, y la contramelodía (x100) */
        g = est_buf[est_cur].tema + 100 * est_buf[est_cur].contra;
    else if (!strcmp(what, "poli"))              /* ESTELA 0.3.10: los ciclos de la que suena, en cifras de dos (arpegio, grave, secuencia) */
        g = est_buf[est_cur].arr.ciclo[0] * 10000 + est_buf[est_cur].arr.ciclo[1] * 100 + est_buf[est_cur].arr.ciclo[2];
    else if (!strcmp(what, "escalera"))          /* ESTELA 0.3.6: ESCALERA_* de la que suena */
        g = est_buf[est_cur].arr.escalera;
    else if (!strcmp(what, "tempo_resp"))        /* décimas de bpm que el motor suma ahora al tempo */
        g = en_tempo_resp();
    else if (!strcmp(what, "variedad"))          /* VAR_*: 0 clásico, 1 medio, 2 aventurero */
        g = est_variedad();
    else if (!strcmp(what, "algo"))              /* ALGO: 0 al azar, 1-5 el estilo fijo */
        g = est_pref;
    else if (!strncmp(what, "arp_tb", 6))        /* ESTELA 0.2.28: arp_tbN, el timbre de la voz N (0 medio, 1 secuencia, 2 grave, 3 alto) */
        g = en_ar_tb[atoi(what + 6) & 3];
    else if (!strcmp(what, "seq15"))             /* ESTELA 0.2.28: la secuencia, 15 contra 16 */
        g = est_buf[est_cur].arr.seq15;
    else if (!strcmp(what, "eco_tipo"))          /* ESTELA 0.2.29: el eco (0 normal, 1 oscuro, 2 claro, 3 ida y vuelta) y */
        g = en_eco_tipo + 10 * en_rv_tipo;       /* la placa x10 (0 como siempre, 1 corta, 2 larga) */
    else if (!strcmp(what, "paleta"))            /* ESTELA 0.2.29: los cósmicos de la canción (CZ_*) */
        g = en_sp_pal[0] * 1000000 + en_sp_pal[1] * 10000 + en_sp_pal[2] * 100 + en_sp_pal[3];   /* 0.3.7: dos cifras cada uno */
    else if (!strcmp(what, "cz"))                /* ESTELA 0.2.29: el cósmico que suena */
        g = en_cz_tipo;
    else if (!strcmp(what, "fase_lenta"))
        g = en_fase_lenta;
    else if (!strcmp(what, "cuerdas4"))          /* ESTELA 0.2.30: las cuerdas llevan el registro de 4' */
        g = en_cc_r4;
    else if (!strcmp(what, "mel_color"))         /* ESTELA 0.2.27: el sonido de la melodía (VC_*) */
        g = en_mel_color;
    else if (!strcmp(what, "tu"))                /* ESTELA 0.4.9: la melodía la tocas tú (motor) y guardado (x10) */
        g = en_tu + 10 * proj.PROJ_TU;
    else if (!strcmp(what, "teclado"))           /* ESTELA 0.2.21: las voces del teclado que suenan */
        g = en_tk_n;
    else if (!strcmp(what, "seed_azar")) {       /* ESTELA 0.2.19: 1 si la que suena no es la siguiente de la cadena fija */
        est_rng r;
        est_rng_init(&r, est_semilla_ant, 7u);
        g = est_rnd(&r) != est_semilla && est_semilla != est_semilla_ant;
    } else if (!strcmp(what, "seed_hi"))           /* ESTELA 0.2.11: los 16 bits altos */
        g = (int)(est_semilla >> 16);
    else if (!strcmp(what, "song_pos"))
        g = en_song_pos;
    else if (!strcmp(what, "amb_voices"))        /* ESTELA 0.1.3.1: con canción, AMB-1 no suena */
        g = en_amb_voices();
    else if (!strcmp(what, "shed"))
        g = en_shed;
    else if (!strcmp(what, "sixteenths"))
        g = (int)en_bars;
    else if (!strcmp(what, "ext"))
        g = en_ext;
    else if (!strcmp(what, "pad_level"))
        g = (int)(en_pad_level * 100.0f);
    else if (!strcmp(what, "bass_level"))
        g = (int)(en_bass_level * 100.0f);
    else if (!strcmp(what, "chordroot"))
        g = en_chord_root;
    else if (!strncmp(what, "chord", 5))          /* chordN: pad voice N's note */
        g = en_chord[atoi(what + 5) & 3];
    else if (!strcmp(what, "loopnotes")) {        /* the notes in all the loops */
        int l, i;
        g = 0;
        for (l = 0; l < EN_NLOOP; l++)
            for (i = 0; i < EN_LOOP_MAX; i++)
                g += en_loop_note[l][i] >= 0;
    } else if (!strncmp(what, "par", 3))          /* parN: parameter N (amb.h P_*) */
        g = proj.par[atoi(what + 3)];
    else
        return 0;
    *got = g;
    return 1;
}

int app_host_cmd(const char *cmd, const char *a, const char *b, const char *c, const char *d)
{
    (void)b, (void)c, (void)d;
    if (!strcmp(cmd, "battery")) {               /* battery N: plat_battery as N (-1..4), "battery off" its own */
        batt_host = (int8_t)(strcmp(a, "off") ? atoi(a) : -2);
        return 1;
    }
    if (!strcmp(cmd, "par")) {                  /* ESTELA: par N V, el parámetro N a V (como una pieza vieja) */
        proj.par[atoi(a)] = (int16_t)atoi(b);
        en_set(atoi(a), atoi(b));
        return 1;
    }
    if (!strcmp(cmd, "cfasenueva")) {            /* ESTELA 0.4.1 (estudio): cfasenueva 0/1 */
        extern volatile uint8_t en_cfase_nueva;
        en_cfase_nueva = (uint8_t)atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "fasesuave")) {             /* ESTELA 0.4.1 (estudio): fasesuave 0/1 */
        extern volatile uint8_t en_fase_suave;
        en_fase_suave = (uint8_t)atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "favvieja")) {              /* ESTELA 0.4.7: el primer favorito, como si se hubiera guardado antes */
        proj.fav[0].rsv[0] &= (uint8_t)~2u;
        return 1;
    }
    if (!strcmp(cmd, "mel3")) {                  /* ESTELA 0.4.7 (estudio): mel3 0/1, el carácter melódico (A + B) */
        esc_mel3 = atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "masfx")) {                 /* ESTELA 0.4.1 (estudio): masfx 0/1, más efectos */
        esc_mas_fx = atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "suite")) {                 /* ESTELA 0.4.0 (estudio): suite S, la siguiente es la suite S (hex), primer movimiento */
        const uint32_t su = (uint32_t)strtoul(a, 0, 16);      /* 0.4.2: la siguiente, el primer movimiento */
        if (est_lista && !est_esperando && !en_song_done) {
            est_sui_sig = su;
            est_semilla_sig = su;
            est_estilo_sig = est_mov_perfil(su, 0, est_variedad());
            est_gen_mov(su, 0, est_estilo_sig, &est_buf[est_cur ^ 1]);
            est_fijada = 1;
        }
        return 1;
    }
    if (!strcmp(cmd, "cadena")) {                /* ESTELA 0.2.19: cadena 1, las siguientes de siempre; 0, al azar */
        est_cadena = (uint8_t)atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "load")) {                  /* ESTELA: load N, la carga del audio leída como N % (el guardián) */
        est_carga_host = (uint32_t)atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "variedad")) {             /* ESTELA 0.3.0: variedad N (VAR_*), como el mando de Ajustes */
        est_variedad_poner(atoi(a));
        if (est_lista && !est_esperando && !est_fijada && !en_song_done)
            est_preparar();
        return 1;
    }
    if (!strcmp(cmd, "algo")) {                 /* ESTELA 0.3.0: algo N, el estilo de las siguientes (0 al azar, 1-5) */
        est_pref = (uint8_t)(atoi(a) % (ESTX_N + 3));
        if (est_lista && !est_esperando && !est_fijada && !en_song_done)
            est_preparar();
        return 1;
    }
    if (!strcmp(cmd, "generar")) {              /* ESTELA 0.3.0: generar N P: N canciones del perfil P, sus cuentas */
        static esc_cancion cc;
        int n = atoi(a), p = atoi(b), i, k, forma[ESC_NFORMAS] = {0}, tema = 0, crece = 0, car[4] = {0}, zona[4] = {0},
            modula = 0, respira = 0;
        long notas = 0, secs = 0, vacias = 0, llenas = 0, bpm_min = 999, bpm_max = 0, sin_mel = 0, arp_n = 0, seq_n = 0;
        uint32_t sem = 74565u;     /* (una semilla cualquiera) */
        for (i = 0; i < n; i++) {
            sem = sem * 1664525u + 1013904223u;
            esc_generar(sem, p, EST_INV_A, &cc);
            forma[cc.forma % ESC_NFORMAS]++;
            tema += cc.tema;
            zona[cc.zona & 3]++;
            modula += cc.modula;
            respira += cc.respira;
            crece += cc.crece;
            car[cc.caracter & 3]++;
            notas += cc.nmel;
            secs += cc.bpm ? (long)cc.total * 15 / cc.bpm : 0;
            if (cc.nmel == 0) sin_mel++;
            if (cc.nmel >= ESC_MAXMEL || cc.nacs >= ESC_MAXACS || cc.arr.nfx >= ESC_MAXFX) llenas++;
            if (cc.total <= 0) vacias++;
            if (cc.bpm < bpm_min) bpm_min = cc.bpm;
            if (cc.bpm > bpm_max) bpm_max = cc.bpm;
            arp_n += cc.arr.arp[0].estilo != ARP_NO;
            seq_n += cc.arr.seq.estilo != ARP_NO;
        }
        printf("generar %d perfil %d: notas/cancion %ld, s/cancion %ld, bpm %ld-%ld, sin melodia %ld, llenas %ld, vacias %ld\n",
               n, p, notas / (n ? n : 1), secs / (n ? n : 1), bpm_min, bpm_max, sin_mel, llenas, vacias);
        printf("  formas:");
        for (k = 0; k < ESC_NFORMAS; k++) printf(" %d", forma[k]);
        printf("  tema %d crece %d  caracter %d %d %d %d  arp %ld seq %ld\n", tema, crece, car[0], car[1], car[2], car[3],
               arp_n, seq_n);
        printf("  zona %d %d %d %d  modula %d respira %d\n", zona[0], zona[1], zona[2], zona[3], modula, respira);
        return 1;
    }
    if (!strcmp(cmd, "compas")) {               /* ESTELA 0.3.9: compas 12|16, el de las canciones nuevas (0: el suyo) */
        esc_compas_forzado = atoi(a);   /* (0.3.9: 68, el 6/8) */
        return 1;
    }
    if (!strcmp(cmd, "motivo")) {               /* ESTELA 0.3.11: motivo N, fuerza el desarrollo del tema (0: el de la canción; 1 lento, 2 invertido, 3 recortado, 4 en otra voz) */
        esc_motivo = atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "perc68")) {               /* ESTELA 0.3.10.1: la percusión del 6/8 (0 solo el bombo, 1 la de la 0.3.9, 2 sin) */
        esc_perc68 = atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "ciclo")) {                /* ESTELA 0.3.10 (estudio): ciclo A C S, los pasos del arpegio, el contra y
                                                 * la secuencia (0: el compás) */
        esc_ciclo[0] = a ? atoi(a) : 0;
        esc_ciclo[1] = b ? atoi(b) : 0;
        esc_ciclo[2] = c ? atoi(c) : 0;
        return 1;
    }
    if (!strcmp(cmd, "haas_ms")) {              /* ESTELA 0.3.6: haas_ms N, el retardo de las cuerdas (0: el de la canción) */
        en_haas_ms = atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "haas_mel")) {             /* ESTELA 0.3.6: haas_mel 0|1, la melodía con retardo (-1: el de la canción) */
        en_haas_mel = atoi(a);
        return 1;
    }
    if (!strcmp(cmd, "info")) {                 /* ESTELA 0.3.4: la que suena: semilla, perfil, zona, respira, secciones (ms) */
        const esc_cancion *c = &est_buf[est_cur];
        int s;
        printf("info semilla %08lX perfil %d bpm %d zona %d modula %d respira %d amp %d:", (unsigned long)c->semilla,
               c->perfil, c->bpm, c->zona, c->modula, c->respira, c->info.resp_amp);
        for (s = 0; s < c->nsec; s++)
            printf(" %s%s@%ld", ESC_NOMBRE_SECCION[c->sec[s].tipo], c->sec[s].zona ? "*" : "",
                   (long)c->sec[s].ini * 15000L / (c->bpm ? c->bpm : 70));
        printf("\n");
        return 1;
    }
    if (!strcmp(cmd, "fxprobar")) {             /* ESTELA 0.2.29: fxprobar N, un efecto ahora (estela_espacio.c) */
        en_fx_probar(atoi(a));
        return 1;
    }
    if (!strcmp(cmd, "storev3")) {
        static project_v3_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 3u;
        for (k = 0; k < V3_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V3_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev4")) {              /* ESTELA 0.2.14: storev4 N, un proyecto de la 0.2.13 (formato 4, con
                                                 * el Registro), con Pad a N y dos favoritos */
        static project_v4_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 4u;
        for (k = 0; k < V4_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V4_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        o.nfav = 2;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300;
        o.fav[1].semilla = 0x9ABCDEF0u, o.fav[1].dur_s = 280;
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev5")) {              /* ESTELA 0.2.15: storev5 N, lo mismo de la 0.2.14 (formato 5) */
        static project_v5_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 5u;
        for (k = 0; k < V5_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V5_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        o.nfav = 2;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300;
        o.fav[1].semilla = 0x9ABCDEF0u, o.fav[1].dur_s = 280;
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev6")) {              /* ESTELA 0.2.16: storev6 N, lo mismo de la 0.2.15 (formato 6) */
        static project_v6_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 6u;
        for (k = 0; k < V6_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V6_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        o.nfav = 2;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300;
        o.fav[1].semilla = 0x9ABCDEF0u, o.fav[1].dur_s = 280;
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev7")) {              /* ESTELA 0.2.27: storev7 N, lo mismo de la 0.2.26 (formato 7: favoritos
                                                 * con mandos y nombre) */
        static project_v7_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 7u;
        for (k = 0; k < V7_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V7_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        o.nfav = 1;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300, o.fav[0].mandos = 1;
        o.fav[0].nombre[0] = 'A', o.fav[0].nombre[1] = 'B';
        for (k = 0; k < V7_NPARAMS; k++)
            o.fav[0].par[k] = (int8_t)proj.par[k];
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev8")) {              /* ESTELA 0.2.30: storev8 N, lo mismo de la 0.2.29 (formato 8) */
        static project_v8_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 8u;
        for (k = 0; k < V8_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V8_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        o.nfav = 1;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300, o.fav[0].mandos = 1;
        o.fav[0].nombre[0] = 'A', o.fav[0].nombre[1] = 'B';
        for (k = 0; k < V8_NPARAMS; k++)
            o.fav[0].par[k] = (int8_t)proj.par[k];
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev9")) {              /* ESTELA 0.3.1: storev9 N, lo mismo de la 0.3.0 (formato 9) */
        static project_v9_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 9u;
        o.rsv0[0] = 1;                           /* la Variedad en AVENTURERO */
        for (k = 0; k < V9_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V9_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        o.nfav = 1;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300, o.fav[0].mandos = 1;
        o.fav[0].nombre[0] = 'A', o.fav[0].nombre[1] = 'B';
        for (k = 0; k < V9_NPARAMS; k++)
            o.fav[0].par[k] = (int8_t)proj.par[k];
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev10")) {              /* ESTELA 0.3.2: storev10 N, lo mismo de la 0.3.1 (formato 10) */
        static project_v10_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 10u;
        o.rsv0[0] = 1;                           /* la Variedad en AVENTURERO */
        for (k = 0; k < V10_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V10_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.slot[proj.piece].par[P_PAD] = o.par[P_PAD];
        o.nfav = 1;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300, o.fav[0].mandos = 1;
        o.fav[0].nombre[0] = 'A', o.fav[0].nombre[1] = 'B';
        for (k = 0; k < V10_NPARAMS; k++)
            o.fav[0].par[k] = (int8_t)proj.par[k];
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    if (!strcmp(cmd, "storev11")) {              /* ESTELA 0.4.8: storev11 N, lo mismo de la 0.4.7 (formato 11) */
        static project_v11_t o;
        int i, k;
        memset(&o, 0, sizeof o);
        o.magic = PROJ_MAGIC;
        o.format = 11u;
        o.variedad = 1;
        for (k = 0; k < V11_NPARAMS; k++)
            o.par[k] = proj.par[k];
        o.par[P_PAD] = (int16_t)atoi(a);
        o.pool = proj.pool;
        o.leds = proj.leds;
        o.piece = proj.piece;
        for (i = 0; i < NPIECES; i++) {
            for (k = 0; k < V11_NPARAMS; k++)
                o.slot[i].par[k] = proj.slot[i].par[k];
            o.slot[i].pool = proj.slot[i].pool;
        }
        o.nfav = 1;
        o.fav[0].semilla = 0x12345678u, o.fav[0].dur_s = 300, o.fav[0].mandos = 1, o.fav[0].rsv[0] = 2;
        o.fav[0].nombre[0] = 'C', o.fav[0].nombre[1] = 'D';
        for (k = 0; k < V11_NPARAMS; k++)
            o.fav[0].par[k] = (int8_t)proj.par[k];
        o.fav[0].par[P_TKSON] = 2;
        plat_store_save(OBJ_PROJ, &o, sizeof o);
        return 1;
    }
    return 0;
}

void app_host_reboot(void) { memset(&proj, 0, sizeof proj); }

void app_speak_dump(void) { speak_dump(); }
