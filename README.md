# tickwave

Librería C++20 para el metrónomo de la app. Sintetiza los sonidos del clic (acento, pulso,
subdivisión y silencio) como PCM mono y los reproduce en los tiempos del tempo y del compás.
El núcleo (`tickwave`) solo usa Signalsmith Stretch, copiado en `third_party/`, para cambiar el
tono de un sonido sin cambiar su duración (ver *Cambiar el tono*). La pieza opcional
`tickwave_ogg` decodifica sonidos OGG con stb_vorbis, también copiado en `third_party/` (ver
*Sonidos OGG*).

## Uso

El ritmo de un compás se escribe como una lista. Cada elemento es un pulso (1 a 16 por
compás). Dentro de un pulso, las letras que van juntas suenan a la vez, y una sublista
divide el pulso en partes iguales:

```
[a, b, b, b]                  4 pulsos: acento, pulso, pulso, pulso
[abc, abc, ab, ab, ac]        5 pulsos; cada uno suena con varios sonidos a la vez
[a, [b,c,c], b, [b,s,c]]      4 pulsos; el 2.º y el 4.º se dividen en 3 clics
```

Letras: `a` acento, `b` pulso, `c` subdivisión, `s` silencio (solo, nunca mezclado).
No hay acento automático: suena como acento lo que escribas con `a`.

```cpp
#include "tickwave/Metronome.hpp"

tickwave::Metronome met;                                  // 120 BPM, [a, b, b, b]
met.setPattern(tickwave::Pattern::parse("[a, [b,c,c], b, [b,s,c]]"));
met.setTempo(tickwave::bpm(78));                          // 1 a 900 pulsos por minuto
met.play();                                               // crea el sonido y empieza

// En el hilo de audio, en cada bloque de `frames` muestras:
met.render(bloque, frames);

met.pause();                                              // se queda donde está
met.resume();                                             // sigue desde ahí, sin cuenta atrás
met.stop();
```

- `setTempo` (micro-BPM: `bpm(78)` son 78 BPM, de 1 a 900) y `setPattern` se aplican en el **siguiente clic**.
- `setTempo` admite decimales: `setTempo(123300000)` son 123,3 BPM.
- `setTempoPercent` (10–200 %) escala el tempo para practicar: `setTempo(bpm(137))` y
  `setTempoPercent(90)` suenan a 123,3 BPM. Se aplica en el **siguiente clic**, y cada cambio
  de tempo se vuelve a escalar con el porcentaje activo. `getTempoAfterPercent()` da el tempo que
  suena; puede pasar del máximo de la app, pero no de 900 BPM.
- `setSound` define el sonido y se aplica en el siguiente `play()`. Hoy recibe los parámetros de
  un clic sintetizado (`ClickConfig`). Con
  [ADR-0028](../docs/adr/0028-sound-reaches-tickwave-decoded.md) y
  [ADR-0031](../docs/adr/0031-sound-loaded-and-prepared-ahead.md) recibirá los sonidos ya
  decodificados, cada uno con su tono y su corte, en una sola llamada, y los preparará antes de
  `play()`, desde el hilo de carga:

  ```cpp
  met.setSound({
      .sampleRate  = 48000,
      .accent      = { .sample = tickwave::load("clave.ogg"), .hz = 523.25f },     // una octava arriba
      .beat        = { .sample = tickwave::load("wittner.ogg"), .lengthMs = 60 },  // cortado a 60 ms
      .subdivision = { .sample = tickwave::load("hihat.ogg") },                    // como se grabó
  });
  ```
- `setCountIn` define la cuenta atrás y se aplica en el siguiente `play()`:
  `setCountIn(CountInUnit::Bars, 2)` o `setCountIn(CountInUnit::Beats, 4)`, de 1 a 99.
  `setCountIn(false)` la apaga y `setCountIn(true)` la vuelve a encender con el mismo valor.
  En compases se acentúa el primer pulso de cada compás; en pulsos, ninguno.
- `play()` empieza siempre desde el principio, también en pausa. `pause()` congela la
  posición: los clics que sonaban terminan y no suena nada nuevo. `resume()` sigue desde ahí,
  sin cuenta atrás.
- `play()` y `stop()` no pueden llamarse a la vez que `render()`; `pause()` y `resume()` sí.
- Si varios sonidos suenan a la vez, se suman. La suma puede pasar de 1,0: el limitador que la
  dejará en ±1,0 todavía no existe (C5 en la referencia).

La referencia completa de propiedades y métodos está en [docs/PROPERTIES-1.md](docs/PROPERTIES-1.md).

## Cambiar el tono

Cada sonido se trata como C4 (`kC4Hz`, 261,63 Hz): a esa frecuencia suena como se grabó.
`shiftPitch` lo pone a otra frecuencia, de C1 a C7, **sin cambiar su duración**
([ADR-0030](../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)):

```cpp
#include "tickwave/PitchShift.hpp"

// Al cargar (nunca en el hilo de audio): tarda unos milisegundos
tickwave::DecodedSound agudo = tickwave::shiftPitch(wittner, 523.25f);   // una octava arriba
// agudo.samples.size() == wittner.samples.size(): sigue durando lo mismo
```

- Usa Signalsmith Stretch con bloques de 30 ms, que mantienen el golpe seco: en el test, un clic
  subido tres octavas mueve su ataque 0,38 ms.
- Hacia arriba el tono es exacto; hacia abajo, menos cuanto más grave queda: hasta 70 cents tres
  octavas abajo.
- A `kC4Hz` devuelve el sonido sin tocar.
- Hoy el rango del código todavía es 200 – 4 000 Hz; pasará a C1 – C7 (32,70 – 2 093 Hz).
- Signalsmith Stretch: commits, SHA-256 y cómo actualizarlo en
  [third_party/signalsmith/README.md](third_party/signalsmith/README.md).

## Sonidos OGG

Los sets de sonidos de la app son archivos Ogg Vorbis
([ADR-0026](../docs/adr/0026-sound-sets-ogg-vorbis.md)). `tickwave_ogg` los convierte en muestras
mono, una vez, al cargar:

```cpp
#include "tickwave/OggDecoder.hpp"

// Al cargar (nunca en el hilo de audio): bytes del archivo → muestras mono
tickwave::DecodedSound s = tickwave::decodeOgg(bytes.data(), bytes.size());
// s.sampleRate: la frecuencia del archivo, sin convertir
// s.samples: un float por frame, tan largo como dice el archivo
```

- Lanza `std::invalid_argument` si no es un OGG Vorbis o si no es mono.
- Un archivo cortado dentro del audio no se detecta: se decodifica hasta donde llega.
- Suena igual que el original salvo la pérdida de la compresión: en el test, el clic decodificado
  tiene la misma longitud y empieza en el mismo frame, con una correlación de 0,999.
- Que el `Metronome` toque estas muestras todavía no existe. Está decidido cómo: la app se las
  pasa en un `SoundSet` a `setSound()`, que las prepara
  ([ADR-0028](../docs/adr/0028-sound-reaches-tickwave-decoded.md), §5.2 de la referencia).
- `load()`, todavía no existe, hará en un paso lo que la app necesita: `load("clave.ogg")` lee el
  archivo, lo decodifica, lo pasa a mono si es estéreo y lo devuelve listo para `.sample`. En
  Android, donde los sonidos van dentro del APK y no tienen ruta, se usa con los bytes:
  `load(bytes, size)` ([ADR-0031](../docs/adr/0031-sound-loaded-and-prepared-ahead.md)).
- stb_vorbis: versión, commit y cómo actualizarlo en
  [third_party/stb_vorbis/README.md](third_party/stb_vorbis/README.md).

```cmake
target_link_libraries(mi_app PRIVATE tickwave tickwave_ogg)
```

## Compilar y probar

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Nota sobre la arquitectura

El proyecto principal decide que el motor de audio es esta biblioteca C++20
([ADR-0016](../docs/adr/0016-cpp-audio-engine.md)). Sustituye a
[ADR-0001](../docs/adr/0001-pure-kotlin-audio-engine.md), que fijaba un motor en Kotlin.
El contrato del motor está en [ENGINE.md](../docs/ENGINE.md).

tickwave solo hace sonido ([ADR-0021](../docs/adr/0021-sound-only-engine.md)): decide en qué frame
suena cada clic y lo escribe ahí. Lo que se ve mientras suena (luces, contadores, tiempos, lo que
falta de la cuenta atrás) lo calcula la app a partir de los frames que han sonado. Para eso
tickwave escribirá marcas: desde qué frame rige cada tempo y cada ritmo. Todavía no existen.
