# tickwave

Librería C++20 para el metrónomo de la app. Prepara los sonidos del clic (acento, pulso y
subdivisión) a partir de sonidos grabados, con su tono y su corte, y los reproduce como PCM mono
en los tiempos del tempo y del compás. Sin sonidos, toca unos clics sintetizados en el código.
El núcleo (`tickwave`) solo usa Signalsmith Stretch, copiado en `third_party/`, para cambiar el
tono de un sonido sin cambiar su duración (ver *Cambiar el tono*) y para acortarlo sin cortarlo
(ver *Un solo canal*). La pieza opcional
`tickwave_ogg` decodifica sonidos OGG con stb_vorbis, también copiado en `third_party/` (ver
*Sonidos OGG*). La pieza opcional `tickwave_sync` dice dónde va la música en un frame, a partir de
las marcas (ver *Dónde va la música*).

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
met.play();                                               // toma el sonido preparado y empieza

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
- `setSound` recibe el sonido en un `SoundSet`: la frecuencia de la salida y, para cada tipo de
  clic, el sonido decodificado, su tono, su ganancia y su corte
  ([ADR-0028](../docs/adr/0028-sound-reaches-tickwave-decoded.md),
  [ADR-0031](../docs/adr/0031-sound-loaded-and-prepared-ahead.md)). Lo que no se pone queda como
  se grabó (`kC4Hz`), entero (`lengthMs = 0`) y con ganancia 1:

  ```cpp
  met.setSound({
      .sampleRate  = 48000,                                                          // la de la salida
      .accent      = { .sample = tickwave::load("knock.ogg"), .hz = 523.25f },       // una octava arriba
      .beat        = { .sample = tickwave::load("woodblock.ogg"), .lengthMs = 60 },  // cortado a 60 ms
      .subdivision = { .sample = tickwave::load("beep.ogg") },                       // como se grabó
  });                                                                                // suena en el siguiente play()
  ```

  Lo prepara en ese momento: cambia el tono (`shiftPitch`), lo pasa a la frecuencia de la salida
  (un sinc con ventana, que filtra lo que se plegaría) y lo corta con un fundido de 2 ms; después
  hace todas sus duraciones (ver *Un solo canal*). Lo que no cambió desde la última vez no se
  vuelve a hacer. Se llama desde el hilo de carga, también mientras se llama a `play()`, que toma
  el último sonido preparado del todo, así que Play no espera. Un sonido no válido lanza
  `std::invalid_argument` y deja el que había. Sin `setSound()`, suena `defaultSoundSet()`.
- `setCountIn` define la cuenta atrás y se aplica en el siguiente `play()`:
  `setCountIn(CountInUnit::Bars, 2)` o `setCountIn(CountInUnit::Beats, 4)`, de 1 a 99.
  `setCountIn(false)` la apaga y `setCountIn(true)` la vuelve a encender con el mismo valor.
  En compases se acentúa el primer pulso de cada compás; en pulsos, ninguno.
- `setTimer` define el temporizador y se aplica en el siguiente `play()`: `setTimer({.enabled =
  true, .bars = 16})` para tras 16 compases, `setTimer({.enabled = true, .unit =
  tickwave::TimerUnit::Time, .seconds = 90})` tras 1:30 tocados, en ese frame exacto. Cuenta
  desde el compás 1, sin la cuenta atrás ni las pausas.
- `setMute` define Mute bars/beats entero: compases regulares (tocar N, callar M) y compases y
  pulsos al azar, con un porcentaje que puede subir desde 0 % (*Increase over*). Callar un pulso
  calla sus subdivisiones; la cuenta atrás nunca se calla. Con la misma semilla (`.seed`) se callan
  siempre los mismos; sin ella, tickwave sortea una en cada `play()`, y `getMuteSeed()` la devuelve.
- `play()` empieza siempre desde el principio, también en pausa. `pause()` congela la
  posición: los clics que sonaban terminan y no suena nada nuevo. `resume()` sigue desde ahí,
  sin cuenta atrás. `stop()` termina la sesión.
- `setMasterVolume(0..150)` es el volumen maestro y `setMixerFader(tipo, 0..150)` el de cada tipo
  de clic. Se aplican en el siguiente bloque, con una rampa de 5 ms para que no se oiga un
  chasquido. El silencio de la app es el volumen a 0: `render()` sigue, y las marcas también.
  La cuenta atrás no pasa por los faders, solo por el volumen maestro, así que siempre se oye:
  con el pulso al 0 %, una cuenta atrás en pulsos suena igual.
- Si varios sonidos suenan a la vez, se suman. Al final de cada bloque, un limitador suave deja la
  salida en ±1,0: por debajo de 0,9 no toca nada, y por encima la curva hacia 1,0 sin pasarlo.
- `setTempoAt(tempo, pulso)` es el paso del speed trainer: el tempo base cambia en el primer clic
  de ese pulso, contado desde el compás 1, como hace `setTempo()`, y escribe su marca.
  `cancelTempoAt()` lo retira. La app decide qué tempo y cuándo; tickwave, que caiga en ese pulso
  ([ADR-0022](../docs/adr/0022-speed-trainer-split-app-engine.md)).
- `play()` y `stop()` no pueden llamarse a la vez que `render()`; los ajustes, `startPreset`,
  `setTempoAt`, `pause()`, `resume()` y `preview()` sí. `setSound()` y `savePrepared()` se llaman
  desde cualquier hilo menos el de audio. `marks()` e `isPreviewing()`, desde cualquiera.

La referencia completa de propiedades y métodos está en [docs/PROPERTIES.md](docs/PROPERTIES.md)
(en español, [docs/PROPERTIES-ES.md](docs/PROPERTIES-ES.md)).

## Escucha previa

Con el metrónomo parado, `preview(sonido, tipo)` hace sonar una vez un sonido de un `SoundSet`,
para oír lo que se ajusta, y `previewSet(sonido)` los tres seguidos, a 250 ms
([ADR-0023](../docs/adr/0023-previews-only-while-stopped.md)):

```cpp
tickwave::SoundSet probando = met.getSound();
probando.accent.hz = 600.0f;
met.preview(probando, tickwave::ClickType::Accent);  // suena ya; getSound() no cambia
```

- Sale por `render()`: le afectan el volumen, el fader de su sonido y el limitador. Mientras
  `isPreviewing()` sea `true`, la salida llama a `render()` aunque el metrónomo esté parado.
- Sonando o en pausa devuelve `false` y no hace nada. Una nueva corta a la que suena, y `play()`
  también. No escribe marcas.

## Presets dentro de una sesión

En el modo en vivo, una setlist suena sin parar entre una canción y la siguiente
([ADR-0020](../docs/adr/0020-live-mode-switches-presets-in-one-run.md)). `startPreset` empieza
otro preset desde su principio, con su cuenta atrás, en un momento musical, y su primer clic cae
justo donde habría caído el siguiente primer pulso:

```cpp
const tickwave::Preset slowBlues{
    .pattern = tickwave::Pattern::parse("[a, b, s, b]"),
    .tempo   = tickwave::bpm(74),
    .countIn = {.enabled = true, .n = 2},           // lo que no se pone queda por defecto
    .timer   = {.enabled = true, .bars = 12},
};

met.startPreset(slowBlues, tickwave::At::Now);       // parado: lo que empieza el siguiente play()
met.play();
met.startPreset(funkGroove, tickwave::At::EndOfPreset);  // cuando acaben los 12 compases
met.startPreset(funkGroove, tickwave::At::EndOfBar);     // ⏭: al final de este compás
met.startPreset(encore, tickwave::At::Now);              // ⏭ otra vez: ya
met.cancelPending();                                     // retira el que espera: nada empieza
```

- Hay un solo preset pendiente: otro `startPreset` lo sustituye, `cancelPending()` lo retira y
  `stop()` lo descarta. Si no hay ninguno, `cancelPending()` no hace nada. Un preset que ya ha
  empezado no se deshace.
- El porcentaje de tempo y el sonido no son del preset: siguen como estaban.
- Un ajuste mientras hay un preset pendiente cambia lo que suena, no el preset que espera.

## Marcas

tickwave solo hace sonido. Lo que se ve lo calcula la app con las marcas y el frame que se oye.
Una marca dice *desde este frame, suena esto*: el tempo, el ritmo, la posición, los frames tocados
y el preset. Se escribe cuando algo de eso cambia, en el frame donde cambia:

```cpp
tickwave::Mark marcas[tickwave::Metronome::kMaxMarks];
const std::size_t n = met.marks(marcas, tickwave::Metronome::kMaxMarks);  // de la más antigua a la más nueva
```

El anillo guarda 64 marcas; con el anillo lleno, la nueva se escribe sobre la más antigua.

## Dónde va la música

`tickwave_sync` es una librería aparte ([ADR-0045](../docs/adr/0045-tickwave-sync-says-where-the-music-is.md)):
con las marcas y el frame que se oye, que da la salida, dice qué clic suena. No hace sonido, no
guarda nada y no necesita el motor, solo sus cabeceras, así que en la web la página la carga sola,
como un WebAssembly pequeño.

```cpp
#include "tickwave/Sync.hpp"

if (const tickwave::Mark* marca = tickwave::markAt(marcas, n, frameQueSeOye)) {
    const tickwave::Position pos = tickwave::positionAt(*marca, frameQueSeOye, sampleRate);
    // pos.bar, pos.beat, pos.cell: compás, pulso y celda, desde 0
    // pos.sounds: lo que toca esa celda; pos.muted: si Mute la calla
    // un pos.cellTick nuevo es el clic siguiente
}
```

Durante la cuenta atrás `pos.bar` es negativo: −1 es el último compás antes del compás 1. Cada clic
sale con menos de un frame de diferencia respecto a donde lo tocó el motor. Lo que se muestra (luces,
contadores, tiempos, el desfase de latencia) lo decide la app. Al bajar el tempo, el siguiente clic
suena más tarde: el motor lo dice enseguida con una marca que retiene la posición antes de ese clic
(`holdTick`), así que nada se adelanta (PROPERTIES C20).

```cmake
target_link_libraries(mi_app PRIVATE tickwave tickwave_sync)
```

## Un solo canal

Suena un clic cada vez: un clic nuevo para el que estaba sonando
([ADR-0037](../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)). Los sonidos de un mismo
clic, como una celda `abc`, suenan juntos. Para que un clic no se corte de golpe, `setSound()`
prepara cada sonido en varias duraciones, cada una la mitad de la anterior, hasta el hueco más
corto posible (900 BPM con 16 clics por pulso: 4,2 ms). Cada clic suena con la más larga que
termina antes del siguiente clic que suena:

```
Knock, 180 ms: versiones de 180, 90, 45, 23, 11, 6 y 3 ms
 120 BPM, un clic cada 500 ms  →  suena entero
 400 BPM, un clic cada 150 ms  →  la de 90 ms
 900 BPM, un clic cada 67 ms   →  la de 45 ms
```

- Cada versión deja los primeros 12 ms, el golpe, como se grabaron, y comprime el resto en el
  tiempo con Signalsmith Stretch, sin cambiar el tono (`fitLength`, en
  `tickwave/FitLength.hpp`). Por debajo de 32 ms no hay sitio para Signalsmith y se corta.
  Siempre termina con un fundido.
- Un silencio (`s`) no acorta el clic de antes: cuenta el siguiente clic que suena. Un clic que
  calla *Mute bars/beats* sí cuenta, porque cuando empieza el de antes todavía no se sabe.
- Si el siguiente clic llega antes de lo previsto (un tempo o un ritmo cambiado después de
  empezar el clic, un preset con `At::Now`), el que sonaba se apaga en 1,5 ms.
- Las versiones están en memoria (RAM): entre todas, como mucho el doble del sonido entero.
  `render()` solo elige una y la copia; no reserva memoria.
- tickwave no escribe en disco, pero la app puede guardar el sonido preparado entre un arranque
  y el siguiente ([ADR-0038](../docs/adr/0038-prepared-sound-kept-between-launches.md)): `savePrepared()` se lo da como bytes, y al arrancar
  `setSound(set, guardado)` los usa si salieron de ese mismo sonido, o lo prepara de nuevo. Los
  bytes llevan una huella (FNV-1a de 64 bits) de todo lo que lee la preparación y de
  `kPrepareVersion`, y un CRC-32; unos bytes cortados, dañados o de otro sonido nunca lanzan.

  ```cpp
  std::vector<std::uint8_t> guardado = leerArchivo(cache / "prepared.bin");  // vacío si no hay
  if (!met.setSound(set, guardado)) {                     // no valían: lo ha preparado de nuevo
      escribirArchivo(cache / "prepared.bin", met.savePrepared());
  }
  ```

## Cambiar el tono

Cada sonido se trata como C4 (`kC4Hz`, 261,63 Hz): a esa frecuencia suena como se grabó.
`shiftPitch` lo pone a otra frecuencia, de C1 a C7, **sin cambiar su duración**
([ADR-0030](../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)):

```cpp
#include "tickwave/PitchShift.hpp"

// Al cargar (nunca en el hilo de audio): tarda unos milisegundos
tickwave::DecodedSound agudo = tickwave::shiftPitch(knock, 523.25f);     // una octava arriba
// agudo.samples.size() == knock.samples.size(): sigue durando lo mismo
```

- Usa Signalsmith Stretch con bloques de 30 ms, que mantienen el golpe seco: en el test, un clic
  subido tres octavas mueve su ataque 0,38 ms.
- Hacia arriba el tono es exacto; hacia abajo, menos cuanto más grave queda: hasta 70 cents tres
  octavas abajo.
- A `kC4Hz` devuelve el sonido sin tocar.
- El rango va de C1 a C7: `kMinPitchHz` (32,70 Hz) a `kMaxPitchHz` (2 093 Hz).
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

- Lanza `std::invalid_argument` si no es un OGG Vorbis, si tiene más de dos canales o si es
  estéreo. Con `decodeOgg(datos, tamaño, tickwave::Channels::MixDown)` un estéreo sale como la
  media de sus dos canales, para *My sounds*.
- Un archivo cortado dentro del audio no se detecta: se decodifica hasta donde llega.
- Suena igual que el original salvo la pérdida de la compresión: en el test, el clic decodificado
  tiene la misma longitud y empieza en el mismo frame, con una correlación de 0,999.
- `load()` hace en un paso lo que la app necesita: `load("knock.ogg")` lee el archivo, lo
  decodifica, lo pasa a mono si es estéreo y lo devuelve listo para `.sample`. En Android, donde
  los sonidos van dentro del APK y no tienen ruta, se usa con los bytes: `load(bytes, size)`
  ([ADR-0031](../docs/adr/0031-sound-loaded-and-prepared-ahead.md)).
- stb_vorbis: versión, commit y cómo actualizarlo en
  [third_party/stb_vorbis/README.md](third_party/stb_vorbis/README.md).
- Los sonidos grabados que trae la app para el sonido propio están en `sounds/`, en dos grupos,
  con el nombre del que sale su id: ver [sounds/README.md](sounds/README.md). tickwave no los usa.

```cmake
target_link_libraries(mi_app PRIVATE tickwave tickwave_ogg)
```

## Compilar y probar

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Los tests que llaman desde dos hilos (sonido, escucha previa, marcas) se pasan además con
ThreadSanitizer, y todos con AddressSanitizer y UBSan, en otra carpeta:

```sh
cmake -S . -B build-tsan -DTICKWAVE_SANITIZE=thread && cmake --build build-tsan && ctest --test-dir build-tsan
cmake -S . -B build-asan -DTICKWAVE_SANITIZE=address,undefined && cmake --build build-asan && ctest --test-dir build-asan
```

## Nota sobre la arquitectura

El proyecto principal decide que el motor de audio es esta biblioteca C++20
([ADR-0016](../docs/adr/0016-cpp-audio-engine.md)). Sustituye a
[ADR-0001](../docs/adr/0001-pure-kotlin-audio-engine.md), que fijaba un motor en Kotlin.
El contrato del motor está en [ENGINE.md](../docs/ENGINE.md).

tickwave solo hace sonido ([ADR-0021](../docs/adr/0021-sound-only-engine.md)): decide en qué frame
suena cada clic y lo escribe ahí. Lo que se ve mientras suena (luces, contadores, tiempos, lo que
falta de la cuenta atrás) lo calcula la app a partir de los frames que han sonado y de las marcas
(ver *Marcas*). Dónde va la música en cada frame lo dice `tickwave_sync`, junto al motor (ver *Dónde
va la música*).
