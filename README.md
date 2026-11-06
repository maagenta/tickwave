# tickwave

Librería C++17 para el metrónomo de la app. Sintetiza los sonidos del clic (acento, pulso,
subdivisión y silencio) como PCM mono y los reproduce en los tiempos del tempo y del compás.
No tiene dependencias externas.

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
met.setBpm(78);                                           // 1 a 900 pulsos por minuto
met.start();                                              // crea el sonido y empieza

// En el hilo de audio, en cada bloque de `frames` muestras:
met.render(bloque, frames);

met.stop();
```

- `setBpm` (pulsos por minuto, 1–900) y `setPattern` se aplican en el **siguiente clic**.
- `setMicroBpm` acepta tempos fraccionarios (BPM × 1 000 000), por ejemplo para el tempo %.
- `setSound` define el sonido y se aplica en el siguiente `start()`.
- `setCountIn` define la cuenta previa y se aplica en el siguiente `start()`:
  `setCountIn(CountInUnit::Bars, 2)` o `setCountIn(CountInUnit::Beats, 4)`, de 1 a 99.
  `setCountIn(false)` la apaga y `setCountIn(true)` la vuelve a encender con el mismo valor.
  En compases se acentúa el primer pulso de cada compás; en pulsos, ninguno.
- `start()` y `stop()` no pueden llamarse a la vez que `render()`.
- Si varios sonidos suenan a la vez, se suman. La suma puede pasar de 1,0; la salida
  debe limitarla.

La referencia completa de propiedades está en [docs/PROPERTIES.md](docs/PROPERTIES.md).

## Compilar y probar

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

## Nota sobre la arquitectura

`docs/ADR-0001` y `docs/ENGINE.md` del proyecto principal describen un motor 100 % Kotlin
sin NDK. Esta librería es una alternativa en C++ solicitada aparte y no sustituye
ese diseño hasta que se decida formalmente.
