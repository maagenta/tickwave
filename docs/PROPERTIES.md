# Propiedades ajustables de `tickwave`

Este documento describe las propiedades de los objetos de la librería, sus valores por
defecto, sus restricciones y cuándo se aplican los cambios. Los límites coinciden con
`/docs` del proyecto principal (REQUIREMENTS, DOMAIN, DATA-FORMAT, ADR-0003).

| Objeto | Cabecera | Responsabilidad |
|---|---|---|
| `tickwave::Metronome` | `include/tickwave/Metronome.hpp` | **Cuándo suena**: tempo, ritmo, arranque, pausa y parada. Es el único objeto que usa la aplicación. |
| `tickwave::Pattern` | `include/tickwave/Pattern.hpp` | **Qué suena en cada pulso**: el ritmo de un compás, escrito como lista. |
| `tickwave::ClickLibrary` | `include/tickwave/ClickLibrary.hpp` | **Cómo suena**: sintetiza los clics y los mezcla en un buffer. Lo crea el `Metronome` internamente. |

---

## Parte A. `Pattern` (el ritmo)

Un ritmo es una lista entre corchetes con **entre 1 y 16 pulsos**. Cada elemento es un pulso:

- **un grupo de letras**: el pulso suena con todas esas letras a la vez;
- **una sublista**: el pulso se divide en partes iguales, una por cada grupo de la sublista.

```
[a, b, b, b]                  4 pulsos
[abc, abc, ab, ab, ac]        5 pulsos con varios sonidos a la vez
[a, [b,c,c], b, [b,s,c]]      4 pulsos; el 2.º y el 4.º se dividen en 3
```

| Letra | Sonido | Qué hace |
|---|---|---|
| `a` | Acento | Suena como acento. No hay acento automático. |
| `b` | Pulso | Suena como pulso. |
| `c` | Subdivisión | Suena como subdivisión. |
| `s` | Silencio | No suena nada, pero ocupa su tiempo. Se escribe solo. |

### A.1 Reglas

| Regla | Valor | Origen |
|---|---|---|
| Pulsos por compás | `1` a `16` | REQUIREMENTS ME-1 |
| Clics por pulso (sublista) | `1` a `16` | REQUIREMENTS ME-2 |
| Sonidos a la vez en un clic | `1` a `3`, sin repetir | DOMAIN §3 (celda); DATA-FORMAT (0–3, sin repetidos) |
| `s` mezclado con otras letras | No se admite | Un silencio no puede sonar a la vez que otra cosa |
| Sublistas dentro de sublistas | No se admiten | DOMAIN §4: una subdivisión por pulso |
| Espacios | Se ignoran entre elementos, pero no dentro de un grupo | — |
| Coma final | Se admite (`[a, b,]`) | — |

### A.2 Métodos

| Método | Descripción |
|---|---|
| `Pattern::parse(texto)` | Lee la notación. Lanza `std::invalid_argument` si el texto no es válido. |
| `Pattern()` | Ritmo por defecto: `[a, b, b, b]`. |
| `beats()` | Número de pulsos del compás. |
| `subdivisionsOf(pulso)` | Número de clics de ese pulso (1 si no es sublista). |
| `soundsOf(pulso, clic)` | Sonidos de ese clic como bits: `kAccentBit` (1), `kBeatBit` (2), `kSubdivisionBit` (4). `0` = silencio. |

---

## Parte B. `Metronome`

El `Metronome` se crea sin argumentos y crea su propio `ClickLibrary` en `play()`.

```cpp
tickwave::Metronome met;                                // 120 BPM, [a, b, b, b]
met.setPattern(tickwave::Pattern::parse("[a, b, b, b]"));
met.setTempo(tickwave::bpm(78));
met.play();
```

### B.1 Ajustes

| Método | Restricción | Por defecto | Cuándo se aplica |
|---|---|---|---|
| `setTempo(int64)` | `bpm(1)..bpm(900)`, en micro-BPM | `bpm(120)` = `120 000 000` | En el **siguiente clic**. Admite decimales: `123 300 000` es 123,3 BPM. |
| `setTempoPercent(int)` | `10..200` | `100` | En el **siguiente clic**. El tempo que suena es `tempoAfterPercent()` = tempo × % / 100, acotado a 1–900 BPM (puede pasar del máximo de la app). Se recalcula con cada cambio de tempo o de porcentaje. |
| `setPattern(Pattern)` | Ver Parte A | `[a, b, b, b]` | En el **siguiente clic**. |
| `setSound(ClickConfig)` | Ver Parte C | Sonido por defecto | En el **siguiente `play()`**, porque `play()` crea un `ClickLibrary` nuevo. |
| `setCountIn(CountInUnit, int)` | `Bars` o `Beats`; `1..99` | Apagado, `Bars`, `1` | En el **siguiente `play()`**. La enciende. |
| `setCountIn(bool)` | — | `false` | En el **siguiente `play()`**. Apaga o enciende sin cambiar la unidad ni la longitud. |

- `setTempo`, `setTempoPercent` y `setPattern` no lanzan excepciones. `setTempo` y `setTempoPercent`
  devuelven `false` si el valor está fuera de rango, y no cambian nada.
- `setCountIn(CountInUnit, int)` devuelve `false` si el número está fuera de rango, y no cambia
  nada.
- `setSound` lanza `std::invalid_argument` si el sonido no es válido (ver Parte C).
- En compases, el primer pulso de cada compás suena con el acento y el resto con el pulso. En
  pulsos, todos suenan con el pulso. No sigue el `Pattern`: ni sus silencios ni sus subdivisiones.
- Un compás de la cuenta dura lo que el `Pattern` en `play()`. Un `Pattern` nuevo durante la cuenta
  no la cambia, y empieza a sonar en el compás 1.
- Si se llaman varias veces antes de que se apliquen, gana el último valor.
- La velocidad (BPM) está en el **siguiente clic**: el clic siguiente se coloca a la nueva
  distancia desde el último que sonó. Si esa posición ya ha pasado, el clic suena en el
  momento actual.

Lo último pedido (puede que todavía no suene):

| Método | Devuelve |
|---|---|
| `tempo()` | `int64`, en micro-BPM: el tempo pedido, sin el porcentaje |
| `pattern()` | `const Pattern&` |
| `sound()` | `const ClickConfig&` |

### B.2 Control

| Método | Efecto |
|---|---|
| `play()` | Crea el `ClickLibrary` con el sonido actual y empieza desde el primer pulso, o desde la cuenta previa si está encendida. Siempre desde el principio, también en pausa. |
| `pause()` | Congela la posición: los clics que sonaban terminan y no suena nada nuevo. No hace nada si está parado. |
| `resume()` | Sigue desde donde quedó la pausa, sin cuenta previa. No hace nada si no está en pausa. |
| `stop()` | Detiene y descarta los clics que aún suenan. La salida queda en silencio hasta `play()`. |
| `isRunning()` | `true` entre `play()` y `stop()`, también en pausa. |
| `isPaused()` | `true` entre `pause()` y `resume()`, `play()` o `stop()`. |
| `render(float* dst, size_t frames)` | Sobrescribe `dst` con `frames` muestras mono. Acepta bloques de cualquier tamaño. |
| `framesForTicks(ticks, microBpm, sampleRate)` | Frame exacto de una posición en ticks (ver B.4). |

La pausa:

- En pausa, `render` solo termina los clics que ya sonaban. La posición no avanza, así que tras
  `resume()` el siguiente clic suena donde habría sonado: ni antes, ni dos veces, aunque la pausa
  caiga justo en un pulso (REQUIREMENTS EN-7).
- Un cambio de tempo o de ritmo hecho en pausa se aplica en el siguiente clic tras `resume()`,
  como si se hubiera hecho en ese momento.
- `pause()` funciona también durante la cuenta previa, que al reanudar sigue donde estaba. La app
  decide cuándo ofrecer la pausa: UI-SPEC §3 no la ofrece durante la cuenta previa.

### B.3 Cómo cambia el ritmo mientras suena

El cambio se aplica en el siguiente clic. Los clics ya sonados no cambian.

Cuando cambia el número de pulsos o la agrupación, los pulsos siguientes se cuentan desde
el inicio del compás que estaba sonando.

Ejemplo: se pasa de 7 pulsos a 3. El cambio se aplica en el siguiente clic, que es el pulso 6
(índice 5, marcado). Los compases nuevos se cuentan desde el inicio del compás que sonaba
([ADR-0017](../../docs/adr/0017-rhythm-changes-at-next-click.md)).

```
antes:   a b b b b [b] b          ([b] es el pulso 6, el siguiente en sonar)
después: | a b b | b b [b] | a b b | ...  (el pulso 6 es el 3.º de su compás nuevo)
```

El tempo no cambia con el ritmo: la distancia entre el clic siguiente y el anterior sigue
siendo la del tempo.

### B.4 Precisión

- Las posiciones se miden en *ticks* de 720 720 por pulso (ADR-0003, DOMAIN §4). Esa cifra es
  divisible entre 1 y 16, así que cualquier subdivisión cae en un tick entero.
- El frame de cada clic se calcula desde el último punto de referencia (el último cambio de
  tempo), con aritmética entera exacta. El error no se acumula.
- `framesForTicks` no se desborda para frecuencias de muestreo hasta 192 kHz y más de mil
  millones de pulsos seguidos sin cambiar el tempo.
- Requisito de referencia: TESTING.md §2.1 pide exactitud tras un millón de compases a 137 BPM. La
  librería no conoce el compás; `testFramesForTicksIsExact` prueba un millón de **pulsos** a 137 BPM,
  con la misma aritmética.

### B.5 Hilos

| Quién llama | Métodos |
|---|---|
| Hilo de control (UI) | `setTempo`, `setTempoPercent`, `setPattern`, `setSound`, `setCountIn`, `play`, `pause`, `resume`, `stop`, y los getters. |
| Hilo de audio | `render`. |

- `setTempo`, `setTempoPercent`, `setPattern`, `setCountIn`, `pause` y `resume` son seguros mientras
  suena.
- **`play()` y `stop()` no pueden ejecutarse a la vez que `render()`.** Si la UI los llama
  directamente, hay que enviarlos al hilo de audio.
- `render` no reserva memoria y no espera a ningún bloqueo. La única reserva (el
  `ClickLibrary`) ocurre en `play()`.

### B.6 Límites internos

- Como máximo hay 64 clics sonando a la vez. Si se supera, se descarta el más antiguo. Cada
  clic puede tener hasta 3 sonidos, pero eso sigue siendo bastante menos de 64 en la práctica.
- La suma de sonidos simultáneos no se limita. Si la suma pasa de 1,0, la salida debe
  limitarla.

---

## Parte C. `ClickLibrary` (el sonido)

Este objeto lo crea el `Metronome`. Solo hace falta usarlo directamente para sintetizar un
sonido suelto, por ejemplo para una previsualización.

### C.1 Configuración (`ClickConfig`)

Se fija al construir el objeto. No tiene setters.

| Propiedad | Tipo | Defecto | Restricción | Descripción |
|---|---|---|---|---|
| `sampleRate` | `int` | `48000` | `> 0` | Muestras por segundo. Debe coincidir con la frecuencia del dispositivo de audio. |
| `accentHz` | `float` | `1500.0` | `> 0` | Tono del acento. |
| `beatHz` | `float` | `1000.0` | `> 0` | Tono del pulso. |
| `subdivisionHz` | `float` | `750.0` | `> 0` | Tono de la subdivisión. |
| `accentGain` | `float` | `1.0` | ninguna | Amplitud del acento. |
| `beatGain` | `float` | `0.7` | ninguna | Amplitud del pulso. |
| `subdivisionGain` | `float` | `0.45` | ninguna | Amplitud de la subdivisión. |
| `lengthMs` | `float` | `30.0` | `> 0` | Duración de cada clic. |
| `attackMs` | `float` | `1.0` | `>= 0` | Subida inicial, para evitar un chasquido. `0` = sin subida. |

- Los tres sonidos se distinguen por tono, como pide el requisito SN-1.
- `1.0` = amplitud máxima. **No hay validación** de las ganancias: valores mayores que `1.0`
  pueden saturar.

### C.2 Métodos

| Método | Descripción |
|---|---|
| `samples(ClickType)` | PCM mono de ese clic, en [-1, 1]. |
| `length(ClickType)` | Número de muestras de ese clic. |
| `sampleRate()` | Frecuencia de muestreo configurada. |
| `mixInto(dst, dstFrames, dstOffset, type, gain)` | Suma el clic en `dst` desde `dstOffset`. Recorta lo que se salga del bloque. |
| `mixClick(dst, dstFrames, clickStart, type, gain)` | Igual, pero `clickStart` puede ser negativo (el clic empezó antes del bloque). |

Las funciones de mezcla **suman** el clic en el buffer; no reemplazan lo que hubiera.

`ClickLibrary` lanza `std::invalid_argument` si `sampleRate <= 0`, `lengthMs <= 0`,
`attackMs < 0`, o si alguna frecuencia es `<= 0`.

---

## Parte D. Lo que NO existe todavía

| Propiedad | Estado | Dónde debería vivir |
|---|---|---|
| Volumen maestro | No existe | Al final de `render`: un factor sobre el bloque (ENGINE §5). |
| Limitador de salida | No existe | Al final de `render`, para la suma de sonidos simultáneos (ENGINE §5). |
| Mute | No existe | Al final de `render`: ganancia 0. `render` se sigue llamando, porque la pantalla sigue los frames que suenan, también en silencio (ADR-0021). |
| Marcas: qué suena desde qué frame | No existe | En el `Metronome`, escritas por `render` en un anillo fijo (ENGINE §3, ADR-0021). |
| Salida PCM / dispositivo | No es de tickwave | La salida, `:core:audio`: recibe los bloques mono de `render`, los pasa a estéreo, los lleva al altavoz y sabe qué frame se oye (ADR-0005, ADR-0021, ENGINE §6). |

tickwave solo hace sonido. Lo que se ve mientras suena (luces, contadores, tiempos, lo que falta de
la cuenta atrás) no es de la librería: lo calcula la app con las marcas y el frame que se oye
([ENGINE.md §7](../../docs/ENGINE.md), [ADR-0021](../../docs/adr/0021-sound-only-engine.md)).

---

## Ejemplo

```cpp
#include "tickwave/Metronome.hpp"

tickwave::ClickConfig sonido;
sonido.sampleRate = 44100;
sonido.accentHz   = 2000.0f;   // acento más agudo

tickwave::Metronome met;
met.setSound(sonido);                                              // al siguiente play()
met.setPattern(tickwave::Pattern::parse("[abc, [b,c,c], b, [b,s,c]]"));
met.setTempo(tickwave::bpm(96));
met.play();

// En el hilo de audio, en cada bloque:
met.render(bloque, frames);

// En la UI, mientras suena:
met.setTempo(tickwave::bpm(84));                                   // al siguiente clic
met.setPattern(tickwave::Pattern::parse("[a, b, b]"));             // al siguiente clic
met.pause();                                                       // se queda donde está
met.resume();                                                      // sigue desde ahí
```
