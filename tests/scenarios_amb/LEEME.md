# Guiones de AMB-1 retirados en ESTELA 0.1.1

`pieces.amb`, `reader.amb` y `scale.amb` comprueban las 8 piezas de AMB-1 (sus recetas exactas), la escala tocada
con las teclas y ALGORITHM, y las frases del lector de pantalla que nombran esas piezas. En ESTELA 0.1.1 las piezas
son otras (cuerdas solas) y la tonalidad y el modo los pone la canción del generador (`app/estela_glue.c`
`est_escala`), así que esas comprobaciones ya no valen tal cual. Se reescribirán con la interfaz espacial (0.2.x).
Lo de ESTELA lo comprueba `tests/scenarios/estela.amb`.
