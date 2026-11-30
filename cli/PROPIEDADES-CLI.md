# Qué propiedades de tickwave puede usar `tickwave-cli`

Repaso de [PROPERTIES-ES.md](../docs/PROPERTIES-ES.md), sección por sección, para decidir qué
puede hacer un metrónomo de terminal. La primera versión (`main.cpp`) ya usa el tempo, el ritmo, el sonido
(`--sound`) y la pausa; el resto es la lista de lo que puede venir.

En el CLI, el propio programa hace de app. Pide el sonido a tickwave, lo saca por el altavoz con
miniaudio ([`third_party/miniaudio/`](../third_party/miniaudio/README.md)) y lee el teclado. Lo
que la app hace en Android (calcular el tap tempo, programar el speed trainer, decidir los sonidos)
lo tiene que hacer aquí el CLI.

Las opciones de la columna *Cómo* son una **propuesta**, para ver cómo quedaría. No están decididas.

## Qué significa cada respuesta

| Respuesta | Significado |
|---|---|
| **Sí** | Se puede usar desde el principio, con una opción al arrancar o una tecla mientras suena |
| **Sí, hecho** | Ya está en el CLI |
| **Sí, automático** | Lo hace tickwave o miniaudio por dentro; el usuario no tiene nada que ajustar |
| **Más adelante** | Se puede, pero hay que escribir en el CLI una parte que en Metronomy es de la app |
| **Opcional** | Se puede, pero aporta poco a un metrónomo de terminal |
| **No** | No tiene sentido sin pantalla, o necesita algo que el CLI no tiene |

## La tabla

| § | Propiedad | ¿En el CLI? | Cómo (propuesta) | Por qué |
|---|---|---|---|---|
| 1 | Constantes y límites (1–900 BPM, 1–16 pulsos, etc.) | Sí, automático | `--help` los muestra | tickwave ya comprueba los rangos: si un ajuste devuelve `false`, el CLI muestra el error y no arranca |
| 2 | `sampleRate` | Sí, automático | — | miniaudio abre el altavoz a su frecuencia nativa y el CLI se la pasa a tickwave en el `SoundSet` |
| 2 | `framesPerBlock` | Sí, automático | — | miniaudio decide cuántos frames pide cada vez, y `render()` acepta bloques de cualquier tamaño |
| 2 | Tamaño del búfer | Opcional | `--buffer 20` (ms) | miniaudio deja elegirlo. Solo hace falta si se oyen cortes |
| 2 | Underruns (contarlos y sugerir un búfer mayor) | No | — | miniaudio no ofrece un contador de underruns común a todos los sistemas, como el `getXRunCount()` de Oboe |
| 2 | Paneo (SN-6) | Sí | `--pan -30` | La salida lo aplica al pasar de mono a estéreo, y en el CLI la salida es la función que llama miniaudio. Es multiplicar cada muestra por dos ganancias |
| 3 | `tempo` | Sí | `--bpm 120`; teclas ↑ ↓ (±1) y ← → (±5) | Es lo básico de un metrónomo. Mientras suena, el cambio entra en el siguiente clic, como en la app |
| 3 | `tempoPercent` | Sí | `--percent 80`; teclas `[` `]` | Útil para practicar más despacio sin perder el tempo original |
| 3 | `tempoAfterPercent` | Sí | Se muestra en la línea de estado | Es una lectura: dice el tempo que suena de verdad |
| 4 | `pattern` | Sí | `--pattern "[a, [b,c], b, b]"` | El CLI le pasa el texto a `Pattern::parse` tal cual. Así se puede escribir cualquier ritmo sin pantalla |
| 4 | `beatsPerBar`, `clicksPerBeat` | Sí | `--beats 3 --clicks 2` | Atajo para lo habitual: el CLI escribe el `pattern` por el usuario (`[[a,c], [b,c], [b,c]]`) |
| 4 | `soundsOfClick` | Sí, automático | — | Va dentro del `pattern`, con las letras `a`, `b`, `c` y `s` |
| 4 | `polyrhythmSpec` (A/B/C) | Más adelante | `--poly 3:2` | En Metronomy, la app convierte la polirritmia en un `pattern`. El CLI tendría que hacer esa cuenta (DOMAIN §5.3) |
| 5 | El sonido: set, sonido propio, tono y corte de cada tipo de clic | Sí, hecho | `--sound clave.json`, o el JSON en el comando | Un solo JSON describe el `SoundSet` entero: `sound` (un id incorporado o un `.ogg`), `hz` y `ms` por tipo de clic ([README.md](README.md), *El sonido*). Se guarda en un archivo y se reutiliza, y no hay dos formas de decir lo mismo: por eso no hay `--accent-hz` ni `--sound woodblock` |
| 5 | `clickGain` | Opcional | — | Los faders del mezclador hacen lo mismo y se entienden mejor |
| 5 | `attackMs` | No | — | Solo existe en el set sintetizado por defecto, y no se ajusta |
| 5 | `masterVolume` | Sí | `--volume 80`; teclas `-` `+` | Un ajuste de tickwave. Entra con una rampa de 5 ms, sin chasquido |
| 5 | Silencio (SN-5) | Sí | Tecla `m` | Igual que la app: volumen a 0 y de vuelta al que tenía. La posición sigue avanzando |
| 5 | `mixerFader` (acento, pulso, subdivisión) | Sí | `--mix 100,70,45` | Un ajuste de tickwave por tipo de clic |
| 5 | `limiter`, `pitchShift`, `sampleConversion` | Sí, automático | — | Pasan dentro de tickwave al preparar o al mezclar |
| 5.1 | `preview`, `previewSet` | Sí | `tickwave-cli --preview clave.json` | Hace sonar un set o un sonido y termina. El CLI llama a `render()` mientras `isPreviewing()` sea `true` |
| 5.2 | `savePrepared` y `setSound(set, bytes)` | Sí, hecho, para Knock | — | Knock va preparado dentro del binario a 44 100 y 48 000 Hz ([README.md](README.md)). Para otro sonido, prepararlo tarda de 17 a 60 ms al arrancar: una caché en disco no merece la pena |
| 6 | Voces, versiones y mezcla | Sí, automático | — | Todo es interno de tickwave |
| 7 | `play`, `pause`, `resume`, `stop` | Sí | Arranca al ejecutar; espacio pausa y reanuda; `q` o Ctrl+C para | Es el transporte. Ver *Lo que hay que tener en cuenta*, punto 1 |
| 7 | `countIn` | Sí | `--count-in 1` (compases) o `--count-in 4b` (pulsos) | Un ajuste de tickwave. Útil para arrancar a tocar a tiempo |
| 7.1 | `startPreset`, `cancelPending` | Más adelante | Varios `--preset`, o un archivo de lista; tecla `n` para el siguiente | Funciona igual que el modo en vivo. Pero si el CLI lee archivos `.metronomy`, ya usa el formato de Metronomy y debería ir en `apps/` (ver abajo) |
| 8 | `timer` | Sí | `--bars 16` o `--time 5:00` | Un ajuste de tickwave. Cuando llega la marca `Ended`, el CLI termina solo |
| 8 | `playedFrames`, `runPlayedFrames` | Sí | Tiempo tocado en la línea de estado y al terminar | Van en cada marca. El CLI los pasa a minutos y segundos con `sampleRate` |
| 9.1 | `setTempoAt`, `cancelTempoAt` | Más adelante | — | Solo sirven con el speed trainer (fila siguiente) |
| 9.2 | Speed trainer (paso, tope, cada cuánto, dirección) | Más adelante | `--trainer +5/4c --max 140` | En Metronomy esta lógica es de la app (C18): programar un paso por delante, leer la marca y programar el siguiente. El CLI tendría que escribirla entera. Es la parte más grande |
| 9.3 | Mute bars/beats | Sí | `--mute 3:1`, `--mute-random-bars 20`, `--mute-random-beats 20` | Es entero de tickwave: el CLI solo rellena el `MuteSpec` |
| 9.3 | `seed` | Sí | `--seed 42` | Con la misma semilla callan siempre los mismos compases. Permite repetir un ejercicio |
| 10 | Marcas | Sí | — | Son la única forma de saber qué ha sonado: el CLI las lee para la línea de estado y para saber cuándo ha terminado |
| 10.1 | `tickwave_sync` (`markAt`, `positionAt`) | Sí | Línea `Compás 3 · Pulso 2 · 120 BPM` que se reescribe | Da el compás y el pulso sin repetir la cuenta. El frame que se oye es aproximado (punto 3 de abajo), y para un texto en la terminal basta |
| 10 | Destello, vibración, límite de animación | No | — | Sin pantalla ni motor de vibración. Una línea de texto no es un destello |
| 10 | Desfase de latencia (EN-5) | No | — | Solo mueve lo que se ve. Para una línea de texto no hace falta esa precisión |
| 11 | Teclas (`PLAY_STOP`, `TEMPO_UP_1`…) | Sí | Las de arriba | El modo interactivo del CLI son estas mismas acciones, con el teclado |
| 11 | Tap tempo (TP-6, TP-7) | Sí | Tecla `t` | Es de la app: mide los toques con un reloj (`steady_clock`) y llama a `setTempo()`. El motor no usa relojes, y no hace falta |
| 11 | Pedales | Sí | — | La mayoría de pedales Bluetooth mandan teclas, así que funcionan con las teclas del CLI |
| 11 | MIDI | No | — | Necesitaría otra librería. Se puede añadir más adelante si hace falta |
| 11 | Notificación, orientación | No | — | No existen en una terminal |
| 12 | Diagnóstico | No | — | Depende de los underruns, que miniaudio no cuenta |
| 13.4 | `render()` | Sí | — | Se llama dentro de la función que miniaudio llama para pedir sonido |
| 15 | C21 (sonido preparado en otro sitio) | No | — | Es un problema solo de la web |

**En resumen:** casi todo lo que cambia el sonido se puede usar desde el principio. Lo que no tiene
sentido es lo que se ve o se siente (destello, vibración, latencia visual) y lo que depende de cosas
que una terminal no tiene (MIDI, notificación, contador de underruns). Lo que queda para más
adelante es lo que en Metronomy hace la app: el speed trainer, las polirritmias y las listas de
presets.

## Lo que hay que tener en cuenta al escribirlo

1. **`play()` y `stop()` no pueden ejecutarse a la vez que `render()`** (PROPERTIES §13.4). Lo más
   sencillo es llamar a `play()` antes de arrancar miniaudio (`ma_device_start`) y a `stop()`
   después de pararlo (`ma_device_stop`). Los ajustes, `pause()` y `resume()` sí se pueden llamar
   mientras suena, desde el hilo que lee el teclado.
2. **Dónde están los sonidos.** Resuelto: los 50 sonidos incorporados van dentro del binario, y
   `--sound` los nombra por su id. Un `.ogg` propio se busca junto al archivo JSON.
3. **El frame que se oye.** miniaudio no lo da exacto como Oboe. Se puede aproximar: los frames que
   ha pedido `render()` menos lo que está en el búfer. Para la línea de estado basta.
4. **Compilar.** El target `tickwave-cli` está en `CMakeLists.txt`, detrás de la opción
   `TICKWAVE_BUILD_CLI`, apagada por defecto. miniaudio solo se enlaza a ese target, para que las
   apps no lo reciban nunca. Cómo se compila, en [README.md](README.md).
5. **¿Herramienta de tickwave o app de Metronomy?** Mientras el CLI solo use opciones y archivos
   `.ogg`, es una herramienta del motor y su sitio es esta carpeta. Si un día lee archivos
   `.metronomy`, preferencias o listas de Metronomy, pasaría a `apps/cli/`.
