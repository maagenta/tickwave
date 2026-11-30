# nlohmann/json

Librería de Niels Lohmann para leer y escribir JSON en C++. Solo la usa `tickwave-cli`, para leer
`--sound` (`cli/SoundFile.cpp`). La librería `tickwave` no la incluye.

| | |
|---|---|
| Origen | https://github.com/nlohmann/json, archivos `single_include/nlohmann/json.hpp` y `LICENSE.MIT` |
| Versión | v3.12.0 |
| Commit | `55f93686c01528224f448c19128836e7df245f72` (11-04-2025), el de la etiqueta `v3.12.0` |
| SHA-256 `nlohmann/json.hpp` | `aaf127c04cb31c406e5b04a63f1ae89369fccde6d8fa7cdda1ed4f32dfc5de63` |
| SHA-256 `LICENSE.MIT` | `46a65cffd1ea955132d95a8dd921640714a8d6b537d2e4e482d31145ae95b603` |
| Licencia | MIT. El texto está en `LICENSE.MIT`, que tiene que acompañar al código |
| Copiado | 29-11-2026 |

## Reglas

- **Los archivos no se editan.** Están copiados tal cual, para que el SHA-256 diga si son los
  originales.
- Solo cabecera: no hay nada que compilar aparte. `tickwave-cli` la incluye como `SYSTEM`, así que
  los avisos estrictos de tickwave no se aplican a ella.
- Solo la incluye `cli/SoundFile.cpp`: es una cabecera de casi 1 MB y tarda en compilar.

## Actualizarlo

1. Descargar los dos archivos de un commit concreto, nunca de `develop`:
   `https://raw.githubusercontent.com/nlohmann/json/<commit>/single_include/nlohmann/json.hpp`
   (y `LICENSE.MIT`)
2. Cambiar en esta tabla la versión, el commit, la fecha y los SHA-256.
3. Compilar el CLI y probar `--sound` con un JSON bueno y con uno malo.
