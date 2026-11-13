# stb_vorbis

Decodificador de Ogg Vorbis de Sean Barrett. Lo usa `tickwave_ogg` (`src/OggDecoder.cpp`) para
convertir un archivo OGG en muestras mono. El metrónomo no lo necesita.

| | |
|---|---|
| Origen | https://github.com/nothings/stb, archivo `stb_vorbis.c` |
| Versión | v1.24 |
| Commit | `9600522de53973336fa033a289858a4354cbb04c` (12-11-2026) |
| SHA-256 | `b52cf518355f7b2d181f18b97b812f361ffeb26299d935c8cf29e842401d60a6` |
| Licencia | MIT o dominio público (Unlicense), a elegir. El texto está al final de `stb_vorbis.c` |
| Copiado | 13-11-2026 |

## Reglas

- **El archivo no se edita.** Está copiado tal cual, para que el SHA-256 diga si es el original.
- Se compila aparte, en el target `stb_vorbis` de `CMakeLists.txt`, sin los avisos estrictos de
  tickwave. Solo lee de memoria y solo da floats: `STB_VORBIS_NO_STDIO`,
  `STB_VORBIS_NO_PUSHDATA_API` y `STB_VORBIS_NO_INTEGER_CONVERSION`.
- `src/OggDecoder.cpp` lo incluye con `STB_VORBIS_HEADER_ONLY`: solo las declaraciones.

## Actualizarlo

1. Descargar `stb_vorbis.c` de un commit concreto, nunca de `master`:
   `https://raw.githubusercontent.com/nothings/stb/<commit>/stb_vorbis.c`
2. Cambiar en esta tabla la versión, el commit, la fecha y el SHA-256 (`shasum -a 256 stb_vorbis.c`).
3. Compilar y pasar los tests: `ctest --test-dir build --output-on-failure`.
