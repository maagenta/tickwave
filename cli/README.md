# tickwave-cli

Un metrónomo de terminal hecho con tickwave. tickwave genera el sonido y
[miniaudio](../third_party/miniaudio/README.md) lo saca por el altavoz. Funciona en macOS y Linux;
las teclas todavía no funcionan en Windows. Lo que puede llegar a hacer está en
[PROPIEDADES-CLI.md](PROPIEDADES-CLI.md).

```sh
tickwave-cli --bpm 96 --pattern "[a, [b,c], b, b]" --sound clave.json
```

Mientras suena: espacio pausa y reanuda, `q` o Ctrl+C para. `--help` muestra las opciones.

## El sonido

Sin `--sound`, suena Knock, como el set incorporado `knock` de Metronomy: el acento en G4, el pulso
como se grabó (C4) y la subdivisión en G3 (ADR-0047).

`--sound` recibe un JSON con el sonido de cada tipo de clic, en un archivo o escrito en el comando:

```json
{
  // los comentarios se admiten
  "accent":      { "sound": "clave.ogg", "hz": 500, "ms": 200 },
  "beat":        { "sound": "metronome.woodblock" },
  "subdivision": { "sound": "drums.hi_hat_closed", "hz": 196, "ms": 150 }
}
```

```sh
tickwave-cli --sound clave.json
tickwave-cli --sound '{"accent": {"sound": "drums.808_clap", "hz": 392}}'
```

Si empieza por `{`, es JSON; si no, es la ruta de un archivo. En el comando va entre comillas
simples, para que la terminal no toque las comillas dobles ni las llaves.

| Campo | Qué es | Por defecto | Rango |
|---|---|---|---|
| `sound` | Un sonido incorporado, por su id (`tickwave-cli --list-sounds`), o la ruta de un Ogg Vorbis | `metronome.knock` | Un id que empieza por `metronome.` o `drums.`, o un `.ogg` |
| `hz` | El tono. A 261,626 Hz (C4) suena como se grabó; a otro, sube o baja sin cambiar la duración | 261,626 (C4) | 32,7032 (C1) – 2 093 (C7) |
| `ms` | Dónde se corta, con un fundido de 2 ms. `0` lo deja entero | `0` | `0`, o 5 – 2 000 |

- Los tipos de clic son `accent`, `beat` y `subdivision`. **Un tipo que no está** suena como sin
  `--sound`: Knock, en su tono de siempre. **Un campo que no está**, dentro de un tipo que sí está,
  toma el valor por defecto de la tabla.
- **Las rutas son relativas al archivo JSON**, no a la carpeta desde donde se ejecuta. Así
  `clave.json` y `clave.ogg` se pueden mover juntos. Con el JSON en el comando, son relativas a la
  carpeta actual.
- Los ids son los de Metronomy ([sounds/README.md](../sounds/README.md)): el grupo y el nombre, en
  minúsculas, con `_`. `drums/013_Hi-Hat_Closed.ogg` es `drums.hi_hat_closed`.
- Todo se comprueba antes de abrir la salida. Un error dice dónde está y no arranca:

  ```
  --sound: accent.hz: 3000 está fuera de rango: de 32.7032 (C1) a 2093 (C7)
  --sound: accent.duration: no existe. Cada tipo de clic admite sound, hz y ms
  ```

En Metronomy el sonido no forma parte de un preset (DATA-FORMAT §1), y aquí tampoco: el archivo
de `--sound` es solo el sonido.

## Compilar

El CLI está detrás de una opción apagada por defecto. Sin ella, se compila solo la librería, como
lo usan las apps:

```sh
# Solo la librería y sus tests
cmake -S . -B build
cmake --build build

# La librería y el CLI, optimizado, en otra carpeta
cmake -S . -B build-cli -DTICKWAVE_BUILD_CLI=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-cli --target tickwave-cli
./build-cli/tickwave-cli
```

## Un solo archivo

El binario no necesita ningún archivo para sonar.

- **Los 50 sonidos incorporados van dentro**: los 5 de `sounds/metronome/` y los 45 de
  `sounds/drums/`, como `.ogg` (390 KB en total). Al arrancar, solo se decodifican los que usa
  `--sound`.
- **Knock va dentro, además, ya preparado** a 44 100 y 48 000 Hz, con sus tres tonos y todas sus
  duraciones (unos 190 KB por frecuencia). Al arrancar, el CLI abre la salida a su frecuencia
  propia y le da a tickwave el sonido con esos bytes, `setSound(set, bytes)`. tickwave comprueba
  que salieron de ese mismo sonido: si es así, no prepara nada; si no (otra frecuencia, u otro
  sonido con `--sound`), lo prepara en ese momento, que tarda entre 17 y 60 ms. Siempre dice qué
  ha pasado:

  ```
  Sonido: Knock, preparado al compilar (44100 Hz)
  Sonido: clave.json, preparado ahora (44100 Hz)
  ```

  Se prepara **al compilar**, nunca a mano: `tickwave-cli-prepare` (`prepare.cpp`) llama a
  `setSound()` y `savePrepared()` para cada frecuencia, y `embed.cmake` escribe los bytes y los
  sonidos en `embedded.cpp`, en la carpeta de compilación. CMake lo repite cuando cambia tickwave o
  un sonido, así que los bytes nunca se quedan atrás de `kPrepareVersion`. Los dos lados construyen
  el set con la misma función, `knockSet()` (`KnockSet.hpp`). Las frecuencias se cambian con
  `-DTICKWAVE_CLI_PREPARED_RATES="44100;48000;96000"`, o se quitan con `""`.

- **Nuestras librerías van dentro**: tickwave, tickwave_ogg, tickwave_sync, stb_vorbis, Signalsmith,
  miniaudio y nlohmann/json se enlazan estáticas. Fuera quedan solo las del sistema, que tiene
  cualquier ordenador. En macOS, `otool -L` muestra CoreFoundation, CoreAudio, AudioToolbox, libc++
  y libSystem: Apple no permite enlazar estáticas libc++ ni libSystem. En Linux, libstdc++ y libgcc
  también van dentro (`-static-libstdc++ -static-libgcc`); glibc no, porque miniaudio abre ALSA o
  PulseAudio con `dlopen`, y eso no funciona en un binario estático del todo.

En macOS, en Release, el binario ocupa unos 1,5 MB: unos 390 KB son los sonidos y otros 390 KB,
Knock preparado.

## Archivos

| Archivo | Qué es |
|---|---|
| `main.cpp` | El CLI: opciones, salida con miniaudio y teclas |
| `SoundFile.hpp`, `SoundFile.cpp` | Lee `--sound` y lo convierte en un `SoundSet`, comprobando cada valor |
| `KnockSet.hpp` | El sonido por defecto: Knock en G4, C4 y G3 (ADR-0047) |
| `Embedded.hpp` | Lo que va dentro del binario |
| `prepare.cpp` | Herramienta de compilación: prepara Knock a una frecuencia |
| `embed.cmake` | Convierte los sonidos y los bytes preparados en `embedded.cpp` |
| `PROPIEDADES-CLI.md` | Qué propiedades de tickwave puede usar el CLI, y por qué |
