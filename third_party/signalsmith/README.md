# Signalsmith Stretch

Cambia el tono de un sonido sin cambiar su duración, en `src/PitchShift.cpp` (`shiftPitch`), y
lo acorta sin cambiar su tono, en `src/FitLength.cpp` (`fitLength`, ADR-0037).
Solo se copiaron los tres archivos que hacen falta; el resto de las dos librerías (tests, web,
herramienta de línea de comandos, variantes para otras FFT) no.

| Archivo | Origen | Commit | SHA-256 |
|---|---|---|---|
| `signalsmith-stretch.h` | https://github.com/Signalsmith-Audio/signalsmith-stretch | `88061fd4eda56a2353c5d65c74aa3f4ccf76f9da` (22-10-2026) | `1188667959ac19dd40c0a6abbce694e44705615ec4f0e8db8af0f1cfb4c5dea7` |
| `signalsmith-linear/stft.h` | https://github.com/Signalsmith-Audio/linear | `7bb1c8f36794d6980080ce817c91f8da8fe56a66` (21-10-2026) | `20f3695bb8d162cf4b3f1aacdca477f0c8a301ffebd6fec53b437e9ce623462b` |
| `signalsmith-linear/fft.h` | igual que `stft.h` | igual | `fb55f69ac14cdbac66b9c76053069ff63bc36d18af20d8c028b9acc0aad6516a` |

- **Licencia:** MIT, las dos. Los textos están en `LICENSE-stretch.txt` y `LICENSE-linear.txt`.
- **Copiado:** 13-11-2026.
- **Dependencias:** ninguna, solo la librería estándar de C++. Las FFT externas (Accelerate,
  PFFFT…) solo se usan si se definen `SIGNALSMITH_USE_*`, y tickwave no las define.

## Reglas

- **Los archivos no se editan.** Están copiados tal cual, para que el SHA-256 diga si son los
  originales. La carpeta `signalsmith-linear/` mantiene el nombre porque `signalsmith-stretch.h`
  la incluye así.
- Son solo cabeceras. Se incluyen como `SYSTEM`, para que los avisos estrictos de tickwave no se
  apliquen a código que no es nuestro.
- Solo `src/PitchShift.cpp` y `src/FitLength.cpp` los incluyen. El resto de tickwave usa
  `tickwave/PitchShift.hpp` y `tickwave/FitLength.hpp`.

## Actualizarlos

1. Descargar cada archivo de un commit concreto, nunca de `main`:
   `https://raw.githubusercontent.com/Signalsmith-Audio/signalsmith-stretch/<commit>/signalsmith-stretch.h`,
   `https://raw.githubusercontent.com/Signalsmith-Audio/linear/<commit>/stft.h` y `.../fft.h`.
2. Cambiar en la tabla los commits, la fecha y los SHA-256 (`shasum -a 256 <archivo>`).
3. Compilar y pasar los tests: `ctest --test-dir build --output-on-failure`.
