# miniaudio

Librería de David Reid para sacar sonido por el altavoz en macOS, Windows, Linux y BSD con el mismo
código. Solo la usa `tickwave-cli` (`cli/`). La librería `tickwave` no la incluye ni la enlaza: el
motor no saca el sonido, y las apps usan su propia salida (Oboe en Android, ADR-0024).

| | |
|---|---|
| Origen | https://github.com/mackron/miniaudio, archivos `miniaudio.h` y `miniaudio.c` |
| Versión | v0.11.26 |
| Commit | `877ea4a7c2601c7b0f2a44e83dfac42e6470fea6` (31-10-2026), el de la etiqueta `0.11.26` |
| SHA-256 `miniaudio.h` | `6b376c7fbb1352ba1e0e432ab66069b335ea9405e45cb6c30b97ef0f3c9c3e0e` |
| SHA-256 `miniaudio.c` | `ab1984bb9804ffd7b0303813595d0b345a8a86c34da1daffc353a14b34102a65` |
| Licencia | Dominio público (Unlicense) o MIT-0, a elegir. El texto está al final de `miniaudio.h` |
| Copiado | 29-11-2026 |

## Reglas

- **Los archivos no se editan.** Están copiados tal cual, para que el SHA-256 diga si son los
  originales.
- `miniaudio.c` solo define `MINIAUDIO_IMPLEMENTATION` e incluye `miniaudio.h`: es la parte que se
  compila. Va en su propio target, `miniaudio`, sin los avisos estrictos de tickwave, como
  `stb_vorbis`, y solo con la parte de dispositivos: `MA_NO_DECODING`, `MA_NO_ENGINE` y el resto
  en `CMakeLists.txt`. En macOS, con `MA_NO_RUNTIME_LINKING` y los frameworks enlazados.
- Solo lo enlaza `tickwave-cli`. Ningún target de la librería puede depender de él.

## Actualizarlo

1. Descargar los dos archivos de un commit concreto, nunca de `master`:
   `https://raw.githubusercontent.com/mackron/miniaudio/<commit>/miniaudio.h` (y `miniaudio.c`)
2. Cambiar en esta tabla la versión, el commit, la fecha y los SHA-256 (`shasum -a 256 miniaudio.*`).
3. Compilar el CLI y comprobar que suena.
