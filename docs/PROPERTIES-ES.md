# Propiedades del motor de audio (PROPERTIES-1)

Lista de todas las propiedades que el motor de audio necesita para cumplir los requisitos
del proyecto `metronomy`, y de los métodos con los que `tickwave` las ofrece hoy. Es la
referencia para diseñar `tickwave` hasta que cubra el motor completo.

La librería tiene tres objetos, dos tipos de datos y dos funciones de apoyo, y dos piezas opcionales:
`tickwave_ogg`, dos funciones, y `tickwave_sync`, dos funciones:

| Objeto | Cabecera | Responsabilidad |
|---|---|---|
| `tickwave::Metronome` | `include/tickwave/Metronome.hpp` | **Cuándo suena**: tempo, ritmo, arranque, pausa, parada y presets dentro de una sesión. Es el único objeto del núcleo que usa la aplicación. |
| `tickwave::Preset` | `include/tickwave/Preset.hpp` | **Lo que se guarda con un preset**: ritmo, tempo, cuenta atrás (`CountIn`), temporizador (`Timer`) y Mute bars/beats (`MuteSpec`), en structs que se escriben con nombres. Lo recibe `startPreset` (§7.1); `CountIn`, `Timer` y `MuteSpec` también sus ajustes. |
| `tickwave::Mark` | `include/tickwave/Mark.hpp` | **Lo que ha sonado**: desde qué frame rige cada tempo, ritmo y posición (§10). Las copia `marks()`. |
| `tickwave::Pattern` | `include/tickwave/Pattern.hpp` | **Qué suena en cada pulso**: el ritmo de un compás, escrito como lista (§4.1). |
| `tickwave::ClickLibrary` | `include/tickwave/ClickLibrary.hpp` | **Cómo suena**: tiene los tres sonidos ya preparados (a la frecuencia de la salida, con su tono y su corte) y los mezcla en un buffer. Lo crea el `Metronome` internamente. Cada sonido está en varias duraciones, y cada clic suena con la que cabe hasta el siguiente ([ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)). Los prepara a partir de un `SoundSet` ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md), §13.3), que define `include/tickwave/SoundSet.hpp`; hasta que se llama a `setSound()`, a partir de tres clics sintetizados en el código. |
| `tickwave::fitLength` | `include/tickwave/FitLength.hpp` | **Cuánto dura**: acorta un sonido sin cambiar su tono, con el golpe intacto y el resto comprimido con Signalsmith Stretch. La usa `ClickLibrary` para hacer las duraciones de cada sonido ([ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md), §13.3). **Existe**, con sus tests. |
| `tickwave::shiftPitch` | `include/tickwave/PitchShift.hpp` | **A qué tono suena**: cambia el tono de un sonido sin cambiar su duración, con Signalsmith Stretch, copiado en `third_party/signalsmith/`. La usa `setSound()` al preparar el sonido ([ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md), §13.3). **Existe**, con sus tests. |
| `tickwave::decodeOgg`, `tickwave::load` | `include/tickwave/OggDecoder.hpp` (librería `tickwave_ogg`) | **De dónde sale el sonido**: convierte un archivo Ogg Vorbis en muestras mono, al cargar. `load()` lo lee de una ruta o de unos bytes y lo devuelve listo para un `SoundSet`; el `Metronome` no las usa ([ADR-0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md), [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md), §13.3). |
| `tickwave::markAt`, `tickwave::positionAt` | `include/tickwave/Sync.hpp` (librería `tickwave_sync`) | **Dónde va la música**: con las marcas y un frame, el compás, el pulso y la celda que suenan ahí, para quien sigue el sonido (§10.1, [ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md)). No suena; el `Metronome` no las usa. **Existe**, con sus tests. |

Las propiedades están en §1 a §9, lo que el motor publica (las marcas) en §10, dónde va la música en un frame (`tickwave_sync`) en
§10.1, y los métodos en §13.

El motor solo hace sonido ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Dice dónde va
el sonido, con las marcas y `tickwave_sync` ([ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md)),
y nunca qué se ve: las luces, los contadores, los tiempos y lo que falta de la cuenta atrás los
calcula el render de la app, aparte, y no están en esta lista. Tres preguntas colocan cualquier
cosa: **¿cambia lo que suena?** Entonces es una propiedad del motor. **¿Dice dónde va la música, o
qué suena, en un frame?** Entonces es de `tickwave_sync`. Si solo es cómo se muestra o se siente
eso, es de la app.

Fuentes leídas, todas en `../../docs/`:

- [ENGINE.md](../../docs/ENGINE.md): contrato del motor (§3 marcas, §4 aritmética, §5 render, §6 salida, §7 render visual, §8 cambios, §9 cuenta atrás, temporizador y tempo trainer, §10 ciclo de vida).
- [REQUIREMENTS.md](../../docs/REQUIREMENTS.md), [DOMAIN.md](../../docs/DOMAIN.md), [DATA-FORMAT.md](../../docs/DATA-FORMAT.md), [METRONOMY-FILE.md](../../docs/METRONOMY-FILE.md), [PREFERENCES.md](../../docs/PREFERENCES.md), [TESTING.md](../../docs/TESTING.md).
- [UI-SPEC.md](../../docs/UI/UI-SPEC.md) §3 (máquina de estados del transporte) y §4.2 (hojas del temporizador, tempo trainer y mezclador).
- Las ADR del motor: [0002](../../docs/adr/0002-sample-domain-scheduling.md), [0003](../../docs/adr/0003-integer-tick-grid.md), [0004](../../docs/adr/0004-unified-bar-schedule.md), [0006](../../docs/adr/0006-immutable-config-snapshots.md), [0008](../../docs/adr/0008-foreground-service-playback.md), [0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md), [0021](../../docs/adr/0021-sound-only-engine.md), [0022](../../docs/adr/0022-speed-trainer-split-app-engine.md), [0023](../../docs/adr/0023-previews-only-while-stopped.md), [0025](../../docs/adr/0025-mute-one-seed-a-die-per-number.md), [0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md), [0027](../../docs/adr/0027-custom-sound-recorded-sounds-and-my-sounds.md), [0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md).

---

## 0. Cómo leer este documento

**Dueño.** No hay columna para él: cuando una propiedad no está en `tickwave`, la columna
*En tickwave* dice de quién es. Los dueños posibles son tres:

- **Librería**: `tickwave` (el motor). Es la parte que se puede probar sin dispositivo.
- **App**: preferencias y estado actual de la aplicación. La app le pasa al motor lo que cambia el
  sonido con sus setters, `setSound()` y `startPreset` (§13.1); el motor no guarda nada entre un
  arranque y el siguiente (§5.2).
- **Sistema**: valores que da el dispositivo (frecuencia nativa, ráfaga).

El **render**, la parte de la app que dibuja, no es dueño de ninguna propiedad de esta lista.
Trabaja con lo que el motor deja en las marcas (§10) y con el frame que se oye, que da la salida.

**Aplica en.** Momento en que un cambio llega al sonido, según
[ENGINE.md §8](../../docs/ENGINE.md):

| Código | Significado |
|---|---|
| **Inmediato** | Al momento, sin esperar a nada. Solo para inicio, pausa y parada. |
| **Clic** | En el siguiente clic. Decisión tomada por el usuario para tempo y ritmo (ver §15, C1 y C17). |
| **Pulso** | En el siguiente pulso, como el silencio de Random beats (ENGINE §9). |
| **Bloque** | En el siguiente bloque de audio, unos 10 ms (ENGINE §8). |
| **Compás** | En el siguiente compás, como el silencio de Mute bars/beats, que se decide al empezar cada compás (ENGINE §9). |
| **Inicio** | En el siguiente `play()`. Un preset empezado con `startPreset` trae los suyos (§7.1). |
| **Lectura** | Dato que se lee y no se ajusta. Del motor se leen las marcas (§10); de la salida, el frame que se oye. |

**En tickwave.** Si la propiedad va a estar en la librería, tanto si ya existe como si no:

- **Sí**: va a estar en `tickwave`. Si la da otro (la app o la salida), `tickwave` la recibe y la usa.
- **No**: no va a estar en `tickwave`. Se dice de quién es (app, salida o render).
- **Pendiente**: falta decidirlo; se indica el conflicto de §15.

**Implementado.** Estado de la propiedad en la librería actual:

- **Sí**: existe y coincide con la documentación.
- **Parcial**: existe, pero con otro alcance, otro valor por defecto o otro límite.
- **No**: no existe todavía.
- **—**: no aplica, porque no es de `tickwave`.

**Unidades.** Posiciones en *ticks* (enteros, `720 720` por pulso) y *frames* (muestras, `Long`).
El tempo, en micro-BPM (`BPM × 1 000 000`, `Long`). Las ganancias, lineales (`0..1+`). Los
tiempos, en milisegundos. En el motor no hay `Float` para posiciones (ENGINE §12).

---

## 1. Constantes del motor (no ajustables)

Son fijas. El motor depende de ellas, y cambiarlas cambia el formato.

| Constante | Descripción | Valor | Origen | En tickwave | Implementado |
|---|---|---|---|---|---|
| `kTicksPerBeat` | Ticks por pulso; cada clic cae en un tick entero con 1–16 subdivisiones. En DOMAIN §4, en Kotlin, se llama `TICKS_PER_BEAT` | 720720 (= mín. común múltiplo de 1…16) | ADR-0003, DOMAIN §4 | Sí | Sí (`include/tickwave/Mark.hpp`, pública: los ticks de una marca se leen con ella) |
| Frecuencia máxima de muestreo | Tope que `ticksToFrames` soporta sin desbordar; no hay constante con nombre | 192 000 Hz | ENGINE §4.2 (el paso más grande es 8,3 × 10¹⁸ a 192 kHz, frente a un techo de 9,2 × 10¹⁸; ADR-0044) | Sí | Sí (implícito en `ticksToFrames`) |
| `Pattern::kMaxBeats` | Pulsos por compás | 1–16 | ME-1, DOMAIN §3 | Sí | Sí |
| `Pattern::kMaxSubdivisions` | Clics por pulso | 1–16 | ME-2, DOMAIN §3 | Sí | Sí |
| Ticks de un compás | Duración de un compás en ticks, implícita en el cálculo de clics | `kTicksPerBeat × pulsos`, máx. 11 531 520 | DOMAIN §4 | Sí | Sí (implícito) |
| `Metronome::kMinTempo` / `kMaxTempo` | Rango de tempo, en micro-BPM | 1 – 900 BPM | DOMAIN §3 (`Tempo.MIN`, `ABSOLUTE_MAX`), METRONOMY-FILE §6 | Sí | Sí |
| `Metronome::kMinTempoPercent` / `kMaxTempoPercent` | Rango del porcentaje de tempo | 10 – 200 % | TP-9 | Sí | Sí |
| `Metronome::kMinCountIn` / `kMaxCountIn` | Longitud de la cuenta atrás, en compases o en pulsos | 1 – 99 | TM-5 | Sí | Sí |
| `Metronome::kMinTimerBars` / `kMaxTimerBars` / `kMaxTimerSeconds` | Límites del temporizador | 1 – 9999 compases; 0 – 5999 s (99:59) | TM-1, TM-2, DOMAIN §6 | Sí | Sí |
| `Metronome::kMinMuteBars` / `kMaxMuteBars`, `kMinMutePercent` / `kMaxMutePercent` / `kMutePercentStep` | Límites de Mute bars/beats | N y M: 1 – 99; porcentaje: 5 – 95, de 5 en 5 | ST-7 a ST-9, ADR-0025 | Sí | Sí |
| `Metronome::kMaxMarks` | Marcas que guarda el anillo; una nueva se escribe sobre la más antigua (§10) | 64 | ENGINE §3, ADR-0021 | Sí | Sí |
| `Pattern::kAccentBit` / `kBeatBit` / `kSubdivisionBit` | Bits de sonido de un clic: acento, pulso, subdivisión; sin repetir | 0 – 3 sonidos | DOMAIN §3, METRONOMY-FILE §6 | Sí | Sí |
| `MAX_VOICES` | Clics a la vez en la mezcla: el que suena y los que se apagan donde los cortó otro clic; en tickwave, `Metronome::kMaxVoices` | **4** | ENGINE §5, ADR-0037 | Sí | Sí |
| `ClickLibrary::kMaxClicksPerSecond` | Clics por segundo como máximo: 900 BPM × 16 clics por pulso. La versión más corta de un sonido dura `sampleRate / 240` frames o menos, el hueco más corto (4,2 ms) | 240 | ADR-0037 | Sí | Sí |
| `ClickLibrary::kCutFadeMs` | Lo que tarda en apagarse un clic cuando el siguiente llega antes de lo previsto | 1,5 ms | ADR-0037 | Sí | Sí |
| `kCutFadeMs` | El fundido al final de un sonido cortado (`lengthMs`), hasta 0. No es el de arriba | 2 ms | ADR-0028, ADR-0029 | Sí | Sí (`tickwave/SoundSet.hpp`) |
| `kPrepareVersion` | Versión de la preparación: sube cuando el mismo `SoundSet` saldría en otras muestras, para que los bytes que guarda la app se preparen de nuevo (§5.2) | 1 | ADR-0038 | Sí | Sí (`tickwave/SoundSet.hpp`) |
| `Metronome::kMinVolume` / `kMaxVolume` | Rango del volumen maestro y de los faders | 0 – 150 % | SN-3, SN-4 | Sí | Sí |
| `Metronome::kGainRampMs` | Lo que tarda un cambio de volumen o de un fader en llegar a su ganancia nueva (§5) | 5 ms | §5 | Sí | Sí |
| `Metronome::kLimiterKnee` | Dónde empieza el limitador a curvar la salida (§5) | 0,9 | ENGINE §5 | Sí | Sí |
| `Metronome::kPreviewSetGapMs` | El espacio entre los tres sonidos de `previewSet()` | 250 ms | ADR-0023 | Sí | Sí |

### Precisión

- Las posiciones se miden en *ticks*, 720 720 por pulso (ADR-0003, DOMAIN §4). Esa cifra es
  divisible entre 1 y 16, así que cualquier subdivisión cae en un tick entero.
- El frame de cada clic se calcula desde el último punto de referencia (el último cambio de
  tempo), con aritmética entera exacta, y se redondea hacia abajo. El error no se acumula.
- `ticksToFrames` no se desborda con frecuencias de muestreo de hasta 192 kHz y más de mil
  millones de pulsos seguidos sin cambiar el tempo.
- No se arrastra nada de compás a compás: cada clic se calcula desde el ancla, el inicio o el
  último cambio de tempo, como dice ENGINE §4 desde [ADR-0044](../../docs/adr/0044-engine-plays-the-pattern-from-the-last-tempo-change.md) (C13).
  `tests/TimingTest.cpp` lo comprueba: cada celda de compases de 1 a 16 pulsos con 1 a 16 celdas a
  tempos de 1 a 900 BPM y frecuencias de 44,1 a 192 kHz, un millón de compases a 137 BPM, 300
  ritmos al azar y 30 minutos a 1, 60, 300 y 900 BPM, cada clic en su frame exacto.

---

## 2. Lo que el motor recibe de la salida (dueño: sistema, a través de `AudioSink`)

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `sampleRate` | Frecuencia a la que el motor escribe; la da el dispositivo | Int, Hz | Frecuencia nativa del dispositivo: la del stream de Oboe, que se abre sin pedir frecuencia (`getSampleRate()`) | 44 100, 48 000, 96 000 (probados); hasta 192 000 | EN-2, ENGINE §6, TESTING §4 | Inicio | Sí: la app la pasa en `SoundSet.sampleRate` (ADR-0028); si la salida cambia de frecuencia entre dos reproducciones, la app vuelve a llamar a `setSound()` | Sí: `SoundSet.sampleRate`, por defecto 48 000 |
| `framesPerBlock` | Frames que la salida pide en cada llamada a `render` | Int, frames | Una ráfaga del dispositivo: Oboe llama una vez por ráfaga, y el número puede variar de una llamada a otra | Ráfagas de 96–256 frames | ENGINE §5, §6 | Inicio | Sí: la recibe de la salida, que elige el tamaño | Sí: el argumento `frames` de `render`, de cualquier tamaño |

El motor escribe siempre un canal, mono (ENGINE §5). La salida (`:core:audio`, con Oboe, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) no
es tickwave: tiene el hilo de audio, llama a `render` en cada bloque, pasa esos frames a estéreo y
los lleva al altavoz (ENGINE §6). Lo que es solo suyo no está en esta
lista, porque el motor no lo usa:

- el búfer (`audio_buffer_profile`), que se elige al arrancar y nunca cambia durante la
  reproducción: ENGINE §6, PREFERENCES *Audio buffer*;
- los underruns, que solo cuentan las pruebas, con `getXRunCount()` donde Oboe los cuenta (ENGINE §6, y §12 aquí);
- el frame que se oye (`presentedFrame`), que la salida calcula y el render usa (ENGINE §7);
- el paneo (SN-6), que la salida aplica al pasar a estéreo (ENGINE §6).

El desfase de latencia (EN-5) y el tipo de salida que lo elige solo mueven lo que se ve: son del
render (ENGINE §7).

---

## 3. Tempo

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `tempo` | Tempo base de la sesión | Long, micro-BPM | 120 BPM (`120 000 000`) | 1 – 900 BPM (`1 000 000 … 900 000 000`) | TP-1, DOMAIN §3, METRONOMY-FILE §6 | Clic | Sí | Sí (`setTempo`) |
| `tempoPercent` | Porcentaje del tempo que suena | Int, % | 100 | 10 – 200 (el 100 fijo) | TP-9, DOMAIN §6 | Clic | Sí | Sí (`setTempoPercent`) |
| `tempoAfterPercent` | Tempo que suena: el tempo base escalado por el porcentaje | Long, micro-BPM | `tempo × tempoPercent / 100` | Acotado a 1 – 900 BPM, lo que el motor puede tocar. Puede pasar de `maxBpm`. Se recalcula con cada cambio de tempo (también los del speed trainer) o de porcentaje | DOMAIN §6, TP-9 | Clic | Sí | Sí (`getTempoAfterPercent()`) |

Regla: al cambiar el tempo, el clic siguiente sale a la nueva distancia desde el último clic que
sonó. Si esa posición ya pasó, suena en el momento actual (EN-4). Hay test para ambos casos.
ENGINE §8 dice lo mismo desde [ADR-0043](../../docs/adr/0043-tempo-changes-at-next-click-from-last-click.md), que quitó la fase conservada
como fracción del compás (C17).

---

## 4. Ritmo: compás, pulsos y subdivisiones

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `pattern` | Ritmo de un compás: lista de pulsos con sus clics y sonidos | Lista de pulsos; cada pulso es un grupo de sonidos o una sublista de grupos | `[a, b, b, b]` | 1–16 pulsos; sublista de 1–16 clics; grupos de `a`, `b`, `c` sin repetir; `s` solo | ME-1, ME-2, ME-3, MO-3, DOMAIN §5 | Clic (decisión C1) | Sí | Sí (`Pattern`) |
| `beatsPerBar` | Pulsos por compás | Int | 4 | 1 – 16 | ME-1 | Derivado de `pattern` | Sí | Sí (`Pattern::getBeats`) |
| `clicksPerBeat` | Clics de cada pulso | Int | 1 | 1 – 16 | ME-2 | Por pulso (ADR-0019); Clicks/beat fija todos los pulsos | Sí | Sí (`Pattern::getSubdivisions`) |
| `soundsOfClick` | Sonidos que suenan en un clic (acento, pulso, subdivisión) | Bits: acento, pulso, subdivisión (0 = silencio) | Según `pattern` | 0 – 3 sonidos a la vez | DOMAIN §3 y §5.2, MO-3 | Clic | Sí | Sí (`Pattern::getSounds`) |
| `polyrhythmSpec` | Especificación A/B/C de una polirritmia; la app la convierte en `pattern` | A = pulsos por compás (1–16); B = clics por compás (1–16); C = opcional, nulo = dos voces | — | Clics por pulso = mcm(A, B, C) ÷ A, que tiene que ser ≤ 16 (DOMAIN §5.3) | MO-4, UI-SPEC §4.2 | Lo escribe la app; el motor recibe el `pattern` | No: es de la app (el motor solo recibe el `pattern`) | — |

Regla: en `Advanced` y `Standard` los editores escriben el mismo `Pattern`, y el motor lo toca tal
cual, sin compilarlo (ADR-0004, [ADR-0044](../../docs/adr/0044-engine-plays-the-pattern-from-the-last-tempo-change.md)). Una pauta estándar y su rejilla equivalente suenan igual.

### 4.1 Notación del `Pattern`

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

| Regla | Valor | Origen |
|---|---|---|
| Pulsos por compás | `1` a `16` | REQUIREMENTS ME-1 |
| Clics por pulso (sublista) | `1` a `16` | REQUIREMENTS ME-2 |
| Letras de un grupo | `1` a `3` de `a`, `b` y `c`, sin repetir. Un clic sin sonido se escribe `s` | DOMAIN §3 (celda); METRONOMY-FILE §6 (0–3, sin repetidos) |
| `s` mezclado con otras letras | No se admite | Un silencio no puede sonar a la vez que otra cosa |
| Sublistas dentro de sublistas | No se admiten | DOMAIN §4: una subdivisión por pulso |
| Mayúsculas | Se admiten: `A` es `a` | — |
| Espacios | Se ignoran entre elementos, pero no dentro de un grupo | — |
| Coma final | Se admite (`[a, b,]`) | — |

### 4.2 Cambio de ritmo mientras suena

El cambio se aplica en el siguiente clic. Los clics que ya han sonado no cambian.

Cuando cambia el número de pulsos o la agrupación, los pulsos siguientes se cuentan desde el
inicio del compás que estaba sonando
([ADR-0017](../../docs/adr/0017-rhythm-changes-at-next-click.md)).

Ejemplo: se pasa de 7 pulsos a 3. El siguiente clic es el pulso 6 (índice 5, marcado), y los
compases nuevos se cuentan desde el inicio del compás que sonaba:

```
antes:   a b b b b [b] b          ([b] es el pulso 6, el siguiente en sonar)
después: | a b b | b b [b] | a b b | ...  (el pulso 6 es el 3.º de su compás nuevo)
```

El tempo no cambia con el ritmo: la distancia entre el clic siguiente y el anterior sigue siendo
la del tempo.

---

## 5. Sonido

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `soundSet` (preferencia) | Set de sonidos elegido: uno incorporado o el sonido propio | Id de un set incorporado, o `custom` | `knock` | Ids de SN-1 | SN-1, PREFERENCES *Sound set* | Inicio (ADR-0018) | Sí: recibe sus tres sonidos ya decodificados, en un `SoundSet` (§5.2). El id y los archivos son de la app (ADR-0028) | Sí (`setSound()`) |
| `customSound[accent, beat, subdivision]` | El sonido grabado de cada tipo en el sonido propio: uno incorporado o uno de *My sounds* | `ClickSound.sample`: `shared_ptr<const DecodedSound>`, mono, a su propia frecuencia | Knock, Knock, Knock | Los incorporados (dos grupos) o los del usuario, hasta 2 s | SN-2, SN-9, PREFERENCES *Custom sound*, ADR-0027 | Inicio (ADR-0018) | Sí: lo recibe decodificado. Elegirlo, leerlo y decodificarlo es de la app; tickwave no guarda nada (ADR-0028) | Sí |
| `customAccentHz` | Tono del acento del sonido propio. El sonido se trata como C4 (`kC4Hz`, 261,63 Hz): a esa frecuencia suena como se grabó, sin tocarlo, y a otra sube o baja **sin cambiar su duración** (`pitchShift`, abajo; ADR-0027, [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)) | Float, Hz (`ClickSound.hz`) | `kC4Hz` (261,6256): como se grabó | C1 – C7: 32,70 – 2 093,00 | SN-2, DATA-FORMAT §3 | Inicio (C2) | Sí | Sí |
| `customBeatHz` | Tono del pulso del sonido propio, igual que `customAccentHz` | Float, Hz (`ClickSound.hz`) | `kC4Hz` | C1 – C7 | SN-2 | Inicio (C2) | Sí | Sí |
| `customSubdivisionHz` | Tono de la subdivisión del sonido propio, igual que `customAccentHz` | Float, Hz (`ClickSound.hz`) | `kC4Hz` | C1 – C7 | SN-2 | Inicio (C2) | Sí | Sí |
| `customAccentLengthMs` | Corte del acento del sonido propio, con un fundido lineal de `kCutFadeMs` (2 ms) que acaba en cero. `0` = sin cortar: suena entero, como en los sets. Una duración mayor que el sonido también lo deja entero. El tono no cambia la duración del sonido ([ADR-0029](../../docs/adr/0029-custom-sound-length-per-role-to-uncut.md), ADR-0030) | Float, ms (`ClickSound.lengthMs`) | `0`: sin cortar | `0`, o 5 – 2 000 | SN-2, DATA-FORMAT §3 | Inicio (C2) | Sí | Sí |
| `customBeatLengthMs` | Corte del pulso del sonido propio, igual que `customAccentLengthMs` | Float, ms (`ClickSound.lengthMs`) | `0` | `0`, o 5 – 2 000 | SN-2 | Inicio (C2) | Sí | Sí |
| `customSubdivisionLengthMs` | Corte de la subdivisión del sonido propio, igual que `customAccentLengthMs` | Float, ms (`ClickSound.lengthMs`) | `0` | `0`, o 5 – 2 000 | SN-2 | Inicio (C2) | Sí | Sí |
| `clickGain[accent, beat, subdivision]` | Ganancia de cada tipo de sonido | Float, lineal (`ClickSound.gain`) | `1.0`; en el set por defecto, `1.0`, `0.7` y `0.45` (valores de tickwave; ningún documento los fija) | 0 – 1+ | DOMAIN §5 (campo `gain`), SN-3 | Inicio (va en el `SoundSet`, ADR-0018) | Sí | Sí: se aplica al mezclar, no al preparar, así que un cambio de ganancia no vuelve a preparar nada |
| `attackMs` | Subida inicial del clic sintetizado. Desde ADR-0028 solo existe en el set por defecto: un sonido grabado empieza en su primer frame, el remuestreo no lo mueve y el cambio de tono lo mueve menos de 2 ms (0,38 ms medido, ADR-0030) | Float, ms | 1 (propio de tickwave) | ≥ 0 | EN-6 (primer clic íntegro) | Inicio | Solo en `defaultSoundSet()` | Sí (`attackMs`, ADR-0028 punto 5) |
| `masterVolume` | Volumen maestro: la ganancia final de cada bloque | Int, % | 100 | 0 – 150 | SN-4, DOMAIN §6, UI-SPEC §4.2 | Bloque, con una rampa corta (reglas, abajo) | Sí (ganancia maestra, ENGINE §5) | Sí (`setMasterVolume`) |
| `mixerFader[accent, beat, subdivision]` | Mezcla de cada tipo de sonido | Int, %, por sonido | 100 cada uno | 0 – 150 | SN-3, UI-SPEC §4.2 | Bloque, con la misma rampa | Sí | Sí (`setMixerFader`); no a los clics de la cuenta atrás, a los que solo llega el volumen maestro (C7) |
| `limiter` | Limitador suave: la salida nunca pasa de ±1,0 | Tope de salida, 1.0 | — | La salida nunca pasa de ±1,0 | ENGINE §5, TESTING §3 (150 % sin pasarse) | Bloque | Sí | Sí: hasta 0,9 (`kLimiterKnee`) la deja como está; por encima, la curva con una tanh hacia 1,0, sin pasarlo nunca. Un NaN sale como 0 |
| `pitchShift` | Cambio de tono de cada sonido **sin cambiar su duración**, con Signalsmith Stretch: bloques de 30 ms, uno nuevo cada 7,5 ms, y por encima de 8 kHz se trata como ruido, no como tono. Sale exactamente el mismo número de frames. A `kC4Hz` no se toca. Hacia arriba es exacto (±3 cents); hacia abajo, menos cuanto más grave queda: hasta 70 cents tres octavas abajo (ADR-0030) | Factor `hz / kC4Hz`, de 1/8 a 8 | — | C1 – C7 | ENGINE §5, ADR-0030 | Inicio: en `setSound()`, una vez, a la frecuencia del archivo | Sí (`shiftPitch`, §13.3) | Sí |
| `sampleConversion` | Remuestreo de cada sonido, ya con su tono, a la frecuencia de la salida, con un sinc enventanado; si la salida es más lenta que el archivo, primero quita lo que se plegaría por encima del nuevo Nyquist. El primer frame sigue siendo el de la grabación | Factor `frecuencia del sonido / frecuencia de salida` (solo las frecuencias; el tono ya no entra, ADR-0030) | — | Cualquier frecuencia de archivo, hasta 192 kHz de salida | ENGINE §5, ADR-0026, ADR-0028 | Inicio: en `setSound()`, una vez | Sí (ADR-0028) | Sí: un sinc con ventana de Kaiser, 64 cruces por cero de la frecuencia más baja a cada lado; lo que se plegaría sale por debajo de −80 dB (−98 dB medido) |
| `preview` | Clic de prueba: un sonido suelto, para oír lo que se ajusta (§5.1) | `{ sound: SoundSet, type: ClickType }` (ADR-0028) | Nada | Solo con el metrónomo parado | SN-2, SN-3, SN-6, UI-SPEC §4.1, §4.2, §4.4, ADR-0023 | Inmediato | Sí | Sí (`preview`, `previewSet`) |

Reglas:

- El silencio (SN-5, VI-5) no es una propiedad del motor: la app pone `masterVolume` a 0 y, al
  quitarlo, vuelve a poner el volumen que tenía. El volumen y el silencio son dos estados de la
  app, guardados aparte (PREFERENCES §1, *Not preferences*). `render()` se sigue llamando, así que
  las marcas siguen y el render tiene qué seguir (ADR-0021). El modo *Vibration only*
  (PREFERENCES *Vibration*) usa el mismo silencio.
- Un cambio de `masterVolume` no salta de golpe: la ganancia va hacia el valor nuevo en una rampa
  de 5 ms (`kGainRampMs`), para que un cambio en mitad de un clic no se oiga como un chasquido; la
  de un fader también. Si no suena nada, el valor nuevo se toma de golpe. Es lo
  mismo que hace `attackMs` al principio de cada clic. La rampa solo cambia la amplitud: no mueve
  ningún clic.

### 5.1 Escucha previa

Varias pantallas hacen sonar un clic para que el usuario oiga lo que ajusta: el sonido propio, la
lista de sets, el mezclador y los nombres de fila de la rejilla
([ADR-0023](../../docs/adr/0023-previews-only-while-stopped.md)). Ese clic lo hace tickwave con
`preview(sound, type)` (§13.1).

Ejemplos, con el metrónomo parado:

- En el mezclador bajas *Subdivisión* al 40 % y tocas su nombre. La app llama a
  `preview(getSound(), ClickType::Subdivision)` y suena un clic de subdivisión al 40 %.
- En el sonido propio, cada tipo de clic tiene su ▶, junto a su sonido (vista 5.2.2). Subes el
  acento una octava, a 523,25 Hz (C5): no suena nada y la app llama a `setSound()`. Pulsas el ▶
  del acento: la app llama a `preview(getSound(), ClickType::Accent)`, y el acento suena con su
  tono y su duración.

Reglas:

- **Solo con el metrónomo parado.** Sonando o en pausa, `preview` devuelve `false` y no hace nada.
  La app ya lo garantiza: entrar en Preferencias o en Sonidos para el metrónomo, cambiar entre las
  pestañas Metronome y Pattern también, y el mezclador solo hace sonar un nombre con el metrónomo
  parado (ADR-0023).
- **Recibe el sonido entero**, no solo el tipo: así suena el sonido propio que se está editando, o
  un set antes de elegirlo.
- **No cambia `getSound()`.** Para quedarse con el sonido nuevo, la app llama además a `setSound()`,
  que se oye en el siguiente `play()` (ADR-0018).
- **Sale por `render()`**, como cualquier clic: le afectan `masterVolume`, el `mixerFader` de su
  sonido y el `limiter`, y después la salida lo panea (§2).
- **No escribe marcas** (§10): no es una reproducción y no hay nada que mostrar.
- **Uno nuevo corta al que suena, sin fundido.** Cada prueba sale de un toque, así que solo pasa
  si se pulsa dos veces mientras el primero suena todavía: un sonido sin cortar puede durar hasta
  2 s (ADR-0030). Mientras se arrastra
  una barra no suena nada.
- **`play()` lo corta** y empieza la reproducción normal.
- **El cambio de sonido lo hace `preview()`**, en el hilo de control, con dos avisos atómicos:
  *cambiando*, que pone `preview()`, y *mezclando*, que `render()` pone al empezar cada bloque y
  quita al terminarlo. `preview()` pone *cambiando*, espera mientras *mezclando* esté puesto (como
  mucho un bloque, unos 5 ms), libera el sonido viejo, pone el nuevo, quita *cambiando* y deja el
  pedido. Mientras ve *cambiando*, `render()` no toca el sonido de prueba. `render()` nunca espera,
  ni reserva ni libera memoria (R2, §16). Si la salida no está llamando a `render()`, *mezclando*
  está quitado y `preview()` cambia el sonido sin esperar.
- **La salida lo hace sonar.** Parado, nadie llama a `render()`. Para un clic de prueba, la salida
  abre la pista, llama a `render()` mientras `isPreviewing()` sea `true` y la suelta. Cuándo abrirla
  y soltarla es cosa suya.

---

### 5.2 Cómo llega el sonido ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md), [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md), [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md))

tickwave no guarda nada entre un arranque de la app y el siguiente: ni archivos ni preferencias.
Lo que guarda la app es el sonido ya preparado, en bytes que le da tickwave ([ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)).
La app lee cada sonido con `load()` en el hilo de carga y le pasa a tickwave los tres en un
`SoundSet` (§13.3), cada uno con su tono, su ganancia y su corte, y la frecuencia de la salida. Se
escribe en una sola llamada; lo que no se pone queda como se grabó (`hz = kC4Hz`), entero
(`lengthMs = 0`) y con ganancia 1. Un set incorporado llega igual que el sonido propio: un solo
sonido, el acento una quinta arriba (G4), el pulso tal cual y la subdivisión una cuarta abajo (G3),
sin corte ([ADR-0047](../../docs/adr/0047-built-in-sets-are-the-metronome-sounds-at-three-pitches.md)).

```cpp
met.setSound({
    .sampleRate  = 48000,                                                          // la frecuencia de la salida
    .accent      = { .sample = tickwave::load("knock.ogg"), .hz = 523.25f },       // una octava arriba, entero
    .beat        = { .sample = tickwave::load("woodblock.ogg"), .lengthMs = 60 },  // como se grabó, cortado a 60 ms
    .subdivision = { .sample = tickwave::load("beep.ogg") },                       // como se grabó y entero
});                                                                                // listo para el siguiente play()
```

En Android los sonidos incorporados van dentro del APK y no tienen ruta: la app lee los bytes con
`AAssetManager` (los de *My sounds*, de `filesDir/sounds/`) y llama a `load(bytes, size)`. Guarda
cada sonido decodificado en su caché, por id.

Reglas:

- **`setSound()` prepara el sonido, en tres pasos**, para cada tipo de clic: cambia el tono con
  `shiftPitch` (`pitchShift`, §5), sin cambiar la duración, si no es `kC4Hz`; lo convierte a la
  frecuencia de la salida (`sampleConversion`, §5), si es otra; y lo corta en su `lengthMs`, con su
  fundido, si no es 0 (ADR-0029, ADR-0030). Si el sonido y el tono de un tipo no han cambiado desde
  la última vez, reutiliza el sonido ya afinado y solo vuelve a cortar.
- **Y después, en varias duraciones** ([ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)):
  la versión 0 es el sonido entero, ya preparado; cada una de las siguientes dura la mitad que la
  anterior, hasta `sampleRate / kMaxClicksPerSecond` frames o menos. Cada una se hace desde el
  sonido entero con `fitLength` (§13.3): los primeros 12 ms tal cual, el resto comprimido en el
  tiempo con Signalsmith Stretch, o cortado por debajo de 32 ms, y un fundido final. Knock,
  180 ms: 180, 90, 45, 23, 11, 6 y 3 ms. Todas juntas ocupan como mucho el doble del sonido
  entero, en RAM.
- **Se prepara antes de Play, nunca al pulsarlo.** La app llama a `setSound()` al arrancar, con las
  preferencias guardadas, y en cuanto cambia un sonido, un tono o una duración, en el hilo de carga.
  `setSound()` puede ejecutarse en cualquier hilo menos el de audio, también a la vez que `play()`:
  `play()` pone en uso el último sonido que esté preparado del todo, así que el primer clic no se
  retrasa. Un sonido que todavía se está preparando suena en el `play()` siguiente (ADR-0018,
  ADR-0031).
- **La app guarda lo preparado entre arranques** ([ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)). `savePrepared()` da el
  sonido preparado, sus tres tipos con todas sus duraciones, en bytes; la app los guarda en su
  caché (`cacheDir/tickwave/prepared.bin` en Android, OPFS en la web), un solo archivo que cambia
  cuando cambia el sonido. Al arrancar llama a `setSound(set, bytes)`: si los bytes salieron de
  ese mismo `set` y están enteros, los usa sin preparar nada. Lo comprueba con la *huella*, un hash
  de 64 bits (FNV-1a) de todo lo que lee la preparación (las muestras, su frecuencia, el tono, el
  corte, la frecuencia de la salida) y de `kPrepareVersion`, que tickwave sube cuando el mismo
  sonido saldría distinto; y con un CRC-32 de los bytes. Si algo no coincide, prepara como
  `setSound(set)` y devuelve `false`, y la app guarda los nuevos. Unos bytes malos nunca lanzan.
- **`render()` nunca toca un `shared_ptr`.** Lee solo los arrays de floats ya preparados. Los
  `shared_ptr` se copian y se sueltan fuera del hilo de audio, y el sonido viejo se libera en
  `play()` o en `preview()` después del cambio: el bucle de render no libera nada (R2, §16).
- **Las ganancias no son parte de la preparación**: se aplican al mezclar, así que un cambio solo
  de ganancia toma los mismos bytes y no vuelve a preparar nada.
- **Sin `setSound()`, suena el set por defecto**: tres clics sintetizados en el código (1 500,
  1 000 y 750 Hz, 30 ms, subida de 1 ms, ganancias 1,0, 0,7 y 0,45), preparados al crear el
  `Metronome`. Así los tests en el ordenador
  no necesitan archivos. La app siempre llama a `setSound()` antes del primer `play()`.
- **Un archivo estéreo** se convierte a mono con `Channels::MixDown` (la media de los dos
  canales), para *My sounds*: `load()` lo hace siempre. `decodeOgg` lo rechaza por defecto, y el
  test de los sets lo sigue exigiendo.

## 6. Voces y mezcla

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `oneChannel` | Suena un clic cada vez: uno nuevo para el que sonaba. Los sonidos de un mismo clic (`abc`) suenan juntos. No hay robo de voces: ningún clic se pierde. Un `s` o un clic que calla *Mute bars/beats* no para nada | Fijo | — | — | ENGINE §5, TESTING §3, ADR-0037 | Clic | Sí | Sí |
| `clickVersion` | Versión que suena de cada sonido de un clic: la más larga que termina antes del siguiente clic que suena, con el tempo y el ritmo que tendrá; si ninguna, la más corta. Un clic que calla *Mute bars/beats* cuenta, porque aún no se sabe. Si el siguiente llega antes (un cambio posterior, `At::Now`), el que sonaba se apaga en `kCutFadeMs` | Índice de versión | — | 0 (entera) a la más corta | ADR-0037 | Clic | Sí | Sí |
| `clickLength` | Longitud de un clic en frames, derivada | Frames | La de su versión (`clickVersion`): la 0 es el sonido preparado, tras el cambio de tono (que no la cambia) y el remuestreo, y cortado en su `lengthMs` si no es 0 | Derivado | ENGINE §5, ADR-0028, ADR-0037 | Clic | Sí | Sí |
| `sumOfSimultaneousSounds` | Suma de los sonidos que coinciden en un clic; puede pasar de 1,0 | Suma sin límite | — | Puede pasar de 1,0; el `limiter` la deja en ±1,0 (§5) | DOMAIN §5.2, TESTING §3 | Bloque | Sí | Sí: la suma no tiene límite, y el `limiter` al final del bloque la deja en ±1,0 |

---

## 7. Transporte y ciclo de vida

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `state` | Estado del motor | Enum `Playing` / `Paused` / `Ended`, en cada marca (§10) | Parado hasta `play()` | Lo cambian `play`, `pause`, `resume`, `stop` y el fin del temporizador | TM-6, ENGINE §3, §10, ADR-0021 | Inmediato | Sí | Sí: en cada marca, y `isRunning()` e `isPaused()` |
| `countIn` | Cuenta atrás antes del compás 1: si suena, en compases o en pulsos, y cuántos | `CountIn { enabled, unit: Bars \| Beats, n }` | Apagado, `Bars`, 1 | `n`: 1 – 99 | TM-5, ENGINE §9, UI-SPEC §4.2, DOMAIN §6 | Inicio | Sí | Sí (`setCountIn`) |

Reglas (ENGINE §9, §10):

- La cuenta atrás no es un estado del motor: son los pulsos antes del compás 1. Mientras suena, la
  posición está por debajo de cero, el temporizador no corre y los frames tocados no cuentan.
- Apagar `countIn` conserva su unidad y su longitud: el motor solo lo tiene en cuenta si `enabled` es verdadero.
- Sonido de `countIn`: con `Bars`, acento en el primer pulso de cada compás y pulso en el resto; con `Beats`, pulso en todos (ENGINE §9). No sigue el `pattern`: ni sus silencios ni sus subdivisiones.
- Los faders del mezclador no se aplican a la cuenta atrás: solo `masterVolume`, y el silencio con
  él, así que siempre se oye, también con el acento o el pulso al 0 % (C7).
- Un compás de la cuenta atrás dura lo que el `pattern` en `play()`. Un `pattern` nuevo durante la
  cuenta atrás no la cambia, y empieza a sonar en el compás 1.
- En pausa no avanzan la posición, el temporizador ni los frames tocados. Los clics que sonaban
  terminan y no suena nada nuevo, así que tras `resume()` el siguiente clic suena donde habría
  sonado: ni antes, ni dos veces, aunque la pausa caiga justo en un pulso (EN-7).
- `resume()` sigue desde ahí sin añadir otra cuenta atrás. Si la pausa cayó durante la cuenta
  atrás, esta sigue donde estaba. La app decide cuándo ofrecer la pausa: UI-SPEC §3 no la ofrece
  durante la cuenta atrás.
- Un cambio de tempo o de ritmo hecho en pausa se aplica en el siguiente clic tras `resume()`,
  como si se hubiera hecho en ese momento.
- Cada `play()` empieza desde cero, también desde la pausa: posición, temporizador y frames
  tocados.
- Al llegar al temporizador, el motor termina y escribe una marca `Ended` en ese frame, salvo que
  haya un preset pendiente (§7.1). `stop()` también escribe una marca `Ended`, donde para.

Los estados de la pantalla (`IDLE`, `COUNT_IN`, `PLAYING`, `PAUSED`, UI-SPEC §3), lo que falta de
la cuenta atrás y lo que se conserva al parar (`keep_counters_after_stop`) los calcula el render con
las marcas (ENGINE §7).

Las acciones que cambian `state` son métodos: `play()`, `pause()`, `resume()` y `stop()` (§13.1).

### 7.1 Presets dentro de una sesión ([ADR-0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md))

En el modo en vivo, una setlist suena en una sola sesión: `play()` la empieza, `stop()` la termina
y los presets cambian dentro, sin parar. `startPreset(preset, At)` empieza otro preset desde su
principio, con su cuenta atrás, en un momento musical:

| `At` | Cuándo empieza |
|---|---|
| `EndOfBar` | En el primer frame del compás siguiente. Durante una cuenta atrás, al terminarla |
| `EndOfPreset` | Al llegar al temporizador del preset que suena: en ese frame si es en compases, y al final de ese compás si es en segundos. Sin temporizador, nunca |
| `Now` | En el bloque siguiente |

Ejemplo, con la setlist de la vista 4.5:

```cpp
const tickwave::Preset slowBlues{
    .pattern = tickwave::Pattern::parse("[a, b, s, b]"),
    .tempo   = tickwave::bpm(74),
    .countIn = {.enabled = true, .n = 2},              // la unidad no se pone: compases
    .timer   = {.enabled = true, .bars = 12},
};                                                     // sin mute: apagado, como en el modo en vivo

met.startPreset(slowBlues, tickwave::At::Now);         // parado: lo que empieza el siguiente play()
met.play();                                            // la cuenta atrás y después el compás 1
met.startPreset(funkGroove, tickwave::At::EndOfPreset);  // al acabar los 12 compases
met.startPreset(funkGroove, tickwave::At::EndOfBar);     // ⏭: al final de este compás
met.cancelPending();                                   // retira el que espera: nada empieza
met.stop();                                            // lo pendiente se descarta
```

Reglas:

- El primer clic del preset nuevo cae justo donde habría caído el siguiente primer pulso del que
  sonaba: sin hueco y sin doble clic.
- Ahí empiezan de nuevo la posición, los frames tocados y el temporizador, y una marca lo dice
  (§10): `preset` sube en uno y `runPlayedFrames` sigue sumando.
- El porcentaje de tempo y el sonido no son del preset: siguen como estaban.
- Hay un solo preset pendiente: otro `startPreset` lo sustituye y `stop()` lo descarta.
- `cancelPending()` retira el preset que espera, sea cual sea su `At`: no empieza nada y la sesión
  sigue como si no se hubiera pedido. Si no hay ninguno, no hace nada; tampoco hace nada parado,
  donde `startPreset` no deja un preset esperando sino el que empezará el siguiente `play()`. Un
  preset que ya ha empezado no se deshace: la marca con el `preset` siguiente lo dice. Es seguro
  mientras suena. Si el temporizador estaba ya alcanzado con el preset esperando, la sesión termina
  al final de ese compás. Lo último pedido (las lecturas y lo que empieza el siguiente `play()`) no
  cambia: sigue siendo el del preset retirado hasta que algo pida otro.
- Un ajuste llamado mientras hay un preset pendiente cambia lo que suena, no el preset que espera.
  Uno llamado antes del `startPreset` ya no se aplica cuando el preset ha empezado.
- Al llegar al temporizador sin nada pendiente, la sesión termina. Con un preset pendiente, sea cual
  sea su `At`, ese preset empieza al final del compás donde se llega al temporizador.
- En pausa, el preset pendiente espera. Con `Now` se pone en su principio, todavía en pausa, y
  `resume()` toca su cuenta atrás.
- Parado, `startPreset` deja el preset que empezará el siguiente `play()`, sea cual sea `At`.
- `getTempo()`, `getPattern()` y lo que empieza el siguiente `play()` son lo último que se pidió,
  con un ajuste o con `startPreset`.
- Devuelve `false` y no cambia nada si un valor del preset está fuera de rango, como los ajustes.
- La pantalla principal usa los ajustes. Un preset de la biblioteca tocado mientras suena es
  `startPreset(…, At::EndOfBar)`, como una fila del modo en vivo.

---

## 8. Tiempo medido: temporizador y frames tocados

Todo se mide en **frames**, nunca con un reloj de pared (ENGINE §9, ADR-0002).

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `timer` | Temporizador: si está armado, en compases o en segundos, y cuántos | `Timer { enabled, unit: Bars \| Time, bars, seconds }` | Apagado, `Bars`, 16, 0 | `bars`: 1 – 9999; `seconds`: 0 – 5999 (99:59); 0 = sin tiempo | TM-1, TM-2, ENGINE §9, DOMAIN §6 | Inicio | Sí | Sí (`setTimer`) |
| `timerExpiryFrame` | Frame en el que el temporizador termina el sonido: en compases, el primero del compás que sigue al último; en segundos, el frame exacto en que los frames tocados llegan a ellos | Long, frames | — (derivado) | — | TM-1, TM-2, TESTING §2.4 | Inicio | Sí | Sí (la marca `Ended` está en él) |
| `playedFrames` | Frames realmente tocados desde el compás 1 del preset, sin pausas ni cuenta atrás | Long, frames | 0 | Desde el primer frame del compás 1, sin cuenta atrás ni pausas; empieza de nuevo con cada preset. Va en cada marca (§10) | TM-4, ENGINE §9 | Lectura | Sí | Sí |
| `runPlayedFrames` | Frames tocados en toda la sesión, desde `play()`, sumando cada preset, sin pausas ni cuentas atrás | Long, frames | 0 | Va en cada marca (§10) | TM-7, ADR-0020 | Lectura | Sí | Sí |

Reglas (ENGINE §9, TESTING §2.4):

- Los frames tocados empiezan en el primer pulso del compás 1 y no avanzan en pausa.
- La cuenta atrás no entra en los frames tocados.
- Un temporizador de N segundos termina exactamente en el frame de N segundos.
- Pausar justo en un pulso no hace avanzar el temporizador.
- El temporizador solo se arma si `enabled` es verdadero y, con `Time`, si `seconds` es mayor que 0. Apagarlo conserva sus valores.
- `setTimer` se aplica en el siguiente `play()`; un preset empezado con `startPreset` trae el suyo.
- Con un preset pendiente, el temporizador no termina la sesión: empieza ese preset (§7.1).

Los contadores (TM-8), el tiempo transcurrido (TM-4), los tiempos del modo en vivo (TM-7), el
reinicio del contador de compases y lo que se conserva al parar (TM-9) son del render: los hace con
`playedFrames` y la posición de las marcas (ENGINE §7). Sus preferencias no están aquí. El tiempo
de la setlist sale de `runPlayedFrames`, que también va en cada marca (ADR-0020).

---

## 9. Tempo trainer

El tempo trainer es el conjunto del speed trainer, que hace crecer o decrecer el tempo, y de Mute bars/beats, que silencia clics. Cada uno tiene su interruptor; apagarlo conserva sus valores. En el modo en vivo no se aplica ninguno de los dos ([ADR-0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md)): la app manda Mute bars/beats apagado y no programa pasos.

El speed trainer está repartido entre la app y el motor (C18): la app decide **qué** tempo suena y
**cuándo**; el motor garantiza que cada paso cae **en el pulso exacto**. Mute bars/beats es entero
del motor.

### 9.1 Speed trainer: la parte del motor

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `scheduledTempo` | Paso programado: un tempo base que empieza a sonar en un pulso concreto. Lo pone `setTempoAt` (§13.1) | `{ tempo: Long micro-BPM, beat: Long }`, o nada | Nada | `tempo`: 1 – 900 BPM; `beat`: pulso absoluto desde el compás 1 (`tick ÷ kTicksPerBeat`, como en las marcas), posterior al que suena | ST-1 a ST-4, ENGINE §9 | En el primer clic del pulso `beat` | Sí | Sí (`setTempoAt`) |

Reglas del motor:

- Solo hay un paso pendiente: un `setTempoAt` nuevo sustituye al anterior. `cancelTempoAt()` lo
  borra.
- El paso cambia el tempo base, como `setTempo()`: lo que suena es `tempoAfterPercent` (§3).
- Su clic sale a la nueva distancia desde el clic anterior, como con un `setTempo()` (§3).
- Al aplicarse, escribe su marca (§10), con el tempo nuevo en `microBpm`; también cuando ese tempo
  es el que ya sonaba, porque la app espera esa marca para programar el paso siguiente.
- Un `setTempo()` a mano no borra el paso pendiente: la app lo vuelve a programar desde el tempo
  nuevo (§9.2).
- Si un `setTempo()` a mano y el paso caen en el mismo clic, gana el del usuario y el paso se
  descarta; la app programa el del ciclo siguiente.
- En pausa, el paso pendiente se conserva: el pulso no avanza. `play()` y `stop()` lo borran, y
  también un preset que empieza dentro de la sesión (§7.1), cuyos pulsos cuentan desde su compás 1.
- Parado, `setTempoAt` devuelve `false`: no hay sesión en la que esté el pulso.

### 9.2 Speed trainer: la parte de la app

La app guarda y usa estos valores; el motor no los recibe. Sus preferencias son de PREFERENCES y
DATA-FORMAT §3. En el archivo `.metronomy` van en `speedTrainer`, con estos nombres
([METRONOMY-FILE §3](../../docs/METRONOMY-FILE.md#3-fields)), y en el `.tickwave` del CLI
([TICKWAVE-FILE §3](../cli/TICKWAVE-FILE.md#3-fields)).

| Valor (app) | Qué es | Defecto | Rango | Requisitos |
|---|---|---|---|---|
| `enabled` | Interruptor del speed trainer | `false` | — | ST-5 |
| `stepBpm` | Tamaño de cada paso | 5 BPM | `[1, maxBpm]` | ST-1, ST-3 |
| `maximumTempoOn`, `maximumBpm` | Tope propio del trainer. Apagado, el tope es la preferencia Max BPM y `maximumBpm` conserva su valor | `false`; 135 BPM | `[1, maxBpm]` | ST-3 |
| `trigger` | Cada N compases o cada N segundos: `{ unit: Bars \| Seconds, bars, seconds }`. Cada unidad guarda su número: al cambiar de unidad vuelve el suyo | Cada 4 compases; 30 s en segundos | Compases: 1 – 99; segundos: 1 – 600 (10 min). Los segundos deben funcionar con compases de menos de 1 s | ST-1, ST-2 |
| `shape` | Subir, bajar, o subir y bajar | `Up` | `Up`, `Down`, `UpThenDown` | ST-4 |

Cómo lo programa la app:

- Empieza en el tempo actual (ST-3) y programa siempre **un paso por delante** con `setTempoAt`.
  Cuando la marca del paso llega, programa el siguiente.
- **Cada N compases:** el paso cae en el primer pulso del compás que está N compases después del
  último paso.
- **Cada N segundos:** la app calcula en qué pulso se cumplen los N segundos tocados, con
  `playedFrames` y el tempo de las marcas, y programa ese pulso. El motor no tiene un modo por
  segundos. Como el paso cae en un pulso, nunca hay más de uno por pulso: si los segundos son menos
  de lo que dura un pulso, el trainer sube en cada pulso.
- **El usuario cambia el tempo:** el paso sigue en el mismo lugar, con el tempo nuevo como base.
  La app llama a `setTempoAt` con el mismo pulso y el tempo recalculado. Con N segundos, el momento
  no se mueve, pero el pulso sí, porque los pulsos duran distinto: la app lo recalcula.
- **El usuario cambia el ritmo:** si el paso ya no cae en un primer pulso, la app lo reprograma
  contando los N compases desde el último paso con la longitud nueva; si ese pulso ya pasó, en el
  primer pulso del compás siguiente.
- **En el tope:** con `Up` deja de subir; con `UpThenDown` empieza a bajar hasta el tempo de
  inicio; con `Down`, para en el mínimo. Si el usuario pone un tempo en el tope o por encima, se
  aplica lo mismo desde ahí.
- **Al apagarlo:** `cancelTempoAt()`, y el tempo se queda donde está. La app lo toma de la última
  marca como tempo de la sesión.
- **En cada `play()`:** el pulso vuelve a 0, así que la app programa el primer paso de nuevo.

Ejemplo, +5 BPM cada 2 compases de 4 pulsos:

```
pulso   0        8        16       24   25       32       40
tempo   100 ──── 105 ──── 110 ──── 115 ─ 130 ──── 135 ──── 140
                                         ↑        ↑
                              el usuario pone 130  el paso sigue en el pulso 32: 130 + 5
```

### 9.3 Mute bars/beats

Son los campos de `Preset.mute` (`MuteSpec`), y del objeto `mute` del archivo `.metronomy` con los
mismos nombres ([METRONOMY-FILE §3](../../docs/METRONOMY-FILE.md#3-fields)), y del `.tickwave` del CLI
([TICKWAVE-FILE §3](../cli/TICKWAVE-FILE.md#3-fields)); `seed` no se guarda.

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `enabled` | Interruptor de Mute bars/beats | Bool | `false` | — | ST-5, ST-7 a ST-9 | Encenderlo: compás o pulso siguiente. Apagarlo: clic siguiente | Sí | Sí (`setMute`) |
| `regularBars` | Silencia M compases de cada N tocados | Activo; tocar N compases y silenciar M | Apagado; 3 y 1 | N y M: 1 – 99 | ST-7 | Compás | Sí | Sí |
| `randomBars` | Silencia compases al azar con un porcentaje que puede crecer | Activo; porcentaje; `increaseOverSeconds` | Apagado; 20 %; Off | Porcentaje: 5 – 95 %, en pasos de 5; `increaseOverSeconds`: 0 (Off), 30, 60, 120, 300 | ST-8 | Compás | Sí | Sí |
| `randomBeats` | Silencia pulsos al azar con un porcentaje que puede crecer | Activo; porcentaje; `increaseOverSeconds` | Apagado; 20 %; Off | Como `randomBars` | ST-9 | Pulso | Sí | Sí |
| `seed` | Semilla del azar de `randomBars` y `randomBeats`: con la misma semilla se callan siempre los mismos compases y pulsos | `uint64`, opcional | Vacía: tickwave genera una en cada `play()` | Cualquier `uint64` | TESTING §2.4 | `play()`; dada mientras suena, desde el compás o pulso siguiente | Sí | Sí (`getMuteSeed`) |

Reglas de Mute bars/beats (ENGINE §9, [ADR-0025](../../docs/adr/0025-mute-one-seed-a-die-per-number.md)):

- Los tres modos se combinan y un clic calla si cualquiera lo silencia. Un pulso silenciado calla también sus subdivisiones.
- **`regularBars`** empieza su ciclo en el compás 1, y otra vez en el compás donde entra un cambio cuando se enciende o cambian N o M, tocando primero sus N compases. Un cambio de ritmo no lo reinicia.
- **`randomBars` y `randomBeats`** tiran un dado al empezar cada compás o pulso. Compases y pulsos se numeran desde el compás 1, sin la cuenta atrás; los pulsos, seguidos, sin volver a 0 en cada compás. El dado mezcla la semilla, el modo (compases o pulsos), el preset (el `preset` de la marca: 1 tras `play()` y uno más en cada preset empezado dentro de la sesión, para que no repita su principio, §7.1) y el número, y da de 0 a 9999, siempre lo mismo para los mismos cuatro. Calla si sale por debajo de la probabilidad en vigor, en centésimas de punto: 20 % es 2000. Los dos dados son independientes: un modo nunca cambia lo que calla el otro. No guarda estado ni reserva memoria.
- **`increaseOverSeconds`** sube el porcentaje desde 0 % en ese tiempo tocado, medido en frames tocados desde donde empieza la subida: el compás 1, o el compás o pulso donde se enciende el modo o cambia su `increaseOverSeconds`. Cambiar solo el porcentaje no la reinicia: sigue donde iba, hacia el porcentaje nuevo. Ejemplo: `randomBars` al 20 % con 2 minutos, encendido en el minuto 5 de la sesión: 0 % en el 5, 10 % en el 6 y 20 % en el 7.
- **La semilla:** un `setMute()` sin semilla mientras suena conserva la de la sesión, así que mover un slider nunca vuelve a sortear. Con semilla, se usa desde el compás o pulso siguiente y en cada `play()` después, hasta un `setMute()` sin ella. `getMuteSeed()` la devuelve también después de `stop()`.
- **Cambios mientras suena:** encender o cambiar un valor se aplica en el compás siguiente (`regularBars`, `randomBars`) o en el pulso siguiente (`randomBeats`); apagar Mute bars/beats, o desmarcar el modo que calla lo que suena, en el clic siguiente.
- Solo se calla el sonido: la posición, el temporizador y el speed trainer siguen, y con ellos las luces y los contadores del render. El destello y la vibración callan con el sonido (campo `muted` de las marcas, §10). La cuenta atrás nunca se silencia.

---

## 10. Marcas: lo que el motor dice de su sonido

Es lo único que el motor publica mientras suena (ENGINE §3,
[ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Una marca dice: *desde este frame, suena
esto*. Se escribe cada vez que eso cambia, en el frame donde el cambio entra en vigor: al empezar,
al llegar al compás 1 tras la cuenta atrás, al cambiar el tempo o el ritmo (también con un paso
programado del speed trainer, §9.1), cuando Mute
bars/beats empieza o deja de callar, en una pausa, al reanudar, al empezar otro preset (§7.1) y
al terminar, con `stop()` o con el temporizador. Y entre dos clics, cuando el motor toma un cambio
que hace sonar el siguiente clic más tarde de lo que el tempo en vigor lo alcanzaría: esa marca
retiene la posición antes del clic (`holdTick`, C20).

| Campo | Tipo | Qué dice | Para qué la usa el render | En tickwave | Implementado |
|---|---|---|---|---|---|
| `frame` | Long, frames | Primer frame en el que vale. Se cuentan desde `play()`, todos, también los de la pausa: es la cuenta que la salida devuelve como oída | Elegir la marca que vale para el frame que se oye | Sí | Sí |
| `state` | `Playing` / `Paused` / `Ended` | Si la posición avanza (§7) | El estado de la pantalla (UI-SPEC §3) | Sí | Sí |
| `microBpm` | Long, micro-BPM | Tempo desde ese frame | Avanzar la posición; la lectura de BPM mientras el speed trainer la mueve | Sí | Sí |
| `pattern` | `Pattern` | Ritmo desde ese frame | Luces, rejilla, destello, vibración | Sí | Sí |
| `tick` | Long, ticks | Posición en ese frame, desde el primer pulso del compás 1; negativa durante la cuenta atrás | Todo lo que se mueve; lo que falta de la cuenta atrás (TM-5) | Sí | Sí |
| `bar`, `barTick` | Long | El compás `bar` (0 es el compás 1) empieza en el tick `barTick` | Bar y Beat (TM-8) | Sí | Sí |
| `countInBar` | Int | Pulsos entre dos acentos de la cuenta atrás; 0 si no hay | La cuenta atrás en compases: 4.4 … 1.1 (TM-5) | Sí | Sí |
| `playedFrames` | Long, frames | Frames tocados del preset hasta ese frame (§8) | El tiempo transcurrido y lo que se conserva al parar (TM-4, TM-9) | Sí | Sí |
| `muted` | Bool | Si Mute bars/beats calla el compás o el pulso que empieza en ese frame (§9) | No dar destello ni vibración en lo que no suena | Sí | Sí |
| `preset` | Int | 1 tras `play()`, uno más en cada preset empezado dentro de la sesión (§7.1) | En la marca del frame que se oye, el preset que suena; en la más nueva, que el preset ya ha empezado | Sí | Sí |
| `runPlayedFrames` | Long, frames | Frames tocados en toda la sesión hasta ese frame (§8) | El tiempo de la setlist (TM-7) | Sí | Sí |
| `holdTick` | Long, ticks | La posición se queda antes de este tick mientras vale la marca: la siguiente celda del `pattern` tras el último clic, cuando un cambio tomado desde entonces hace sonar el siguiente clic más tarde de lo que `microBpm` lo alcanzaría. `kNoHold` si no. Se cuenta como `tick` | No encender, destellar ni vibrar por una celda antes de que suene (C20) | Sí | Sí |

Reglas:

- La posición de una marca es absoluta, nunca un paso desde la anterior. Perder una marca solo
  equivoca al lector hasta la siguiente.
- El hilo de audio las escribe en un anillo fijo, sin reservar memoria ni esperar a un bloqueo.
  Se leen enteras, desde cualquier hilo.
- El anillo guarda 64 marcas (`kMaxMarks`). Con el anillo lleno, la marca nueva se escribe sobre la
  más antigua: el hilo de audio nunca espera a que haya sitio ni descarta la nueva.
- `marks(out, max)` copia las más nuevas, como mucho `max`, de la más antigua a la más nueva, y
  devuelve cuántas.
- **Un cambio que retrasa el siguiente clic se dice enseguida** (C20). Un tempo o un tempo % más
  lentos, un paso del speed trainer hacia abajo o un ritmo con menos celdas entran en el siguiente
  clic, que entonces suena más tarde de lo que el tempo en vigor lo alcanzaría. En el bloque donde
  el motor toma el cambio, o en el clic anterior a un paso, escribe una marca con `holdTick`, y la
  posición espera antes de ese clic. El clic escribe su propia marca, también si el cambio se
  retiró antes. Una sola marca así entre dos clics, vengan los cambios que vengan; ninguna para uno
  más rápido, cuyo clic llega antes que la posición.
- Nada para la pantalla: ni contadores, ni tiempos con formato, ni lo que falta de la cuenta
  atrás, ni el estado de un botón.

Lo visual y la háptica no son del motor: el desfase de latencia (EN-5), el límite de animación
(VI-3), el destello (VI-4) y la vibración (SN-8). El render los calcula con la posición que da
`tickwave_sync` en el frame que se oye (§10.1, ENGINE §7). Sus preferencias están en PREFERENCES y
en DATA-FORMAT §3.

### 10.1 Dónde va la música en un frame: `tickwave_sync` ([ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md))

**Existe**, con sus tests (`tests/SyncAloneTest.cpp`, `tests/SyncTest.cpp`). Una librería propia
junto al motor, como `tickwave_ogg`: objetivo `tickwave_sync`, cabecera `include/tickwave/Sync.hpp`,
fuente `src/Sync.cpp`. Lee marcas y contesta dónde va la música en un frame. No suena, no arranca
hilos, no guarda estado, no lee relojes y no reserva memoria, y no necesita del motor más que sus
cabeceras: `SyncAloneTest` la enlaza sin el motor. El `Metronome` no la usa.

| Función | Qué hace |
|---|---|
| `markAt(marks, count, frame)` | La marca que vale para `frame`: la más nueva que no es posterior, con las marcas de la más antigua a la más nueva, como las copia `marks()`; `nullptr` si no hay ninguna |
| `positionAt(mark, frame, sampleRate)` | Dónde va la música en `frame`, desde esa marca: una `Position` |

`Position`:

| Campo | Qué dice |
|---|---|
| `state` | El de la marca; la posición solo avanza en `Playing` |
| `tick` | El último tick cuyo frame ya ha llegado, desde el primer pulso del compás 1: los clics hasta él han sonado. Negativo en la cuenta atrás |
| `bar`, `beat`, `cell` | Dónde está `tick`, desde 0. Desde el compás 1, el compás 0 es el compás 1. En la cuenta atrás `bar` es negativo, −1 es el último compás antes del compás 1, y `cell` es 0; una cuenta atrás en pulsos no tiene compases, así que cada pulso es un compás de un pulso |
| `beatTick`, `cellTick` | Dónde empiezan ese pulso y esa celda; un `cellTick` nuevo es el clic siguiente |
| `sounds` | Lo que toca esa celda (`Pattern::kAccentBit`, `kBeatBit`, `kSubdivisionBit`); 0 si es una celda en silencio. La cuenta atrás toca un acento en el primer pulso de cada compás suyo, y pulsos en los demás |
| `muted` | Si Mute bars/beats la calla |
| `microBpm` | El tempo |
| `playedFrames`, `runPlayedFrames` | Los frames tocados dentro de compases hasta ese frame, del preset y de la sesión |
| `preset` | El preset que suena |

Reglas:

- `tick` es la inversa exacta de `ticksToFrames`: el mayor tick cuyo frame, calculado como lo calcula
  el motor, no es posterior al frame pedido, con enteros de 64 bits y el producto en 128
  (`src/MulDiv.hpp`, compartido con el motor). Desde una marca donde empezó el tempo (el inicio de un
  preset, un cambio de tempo) cada clic sale exactamente en su frame; desde una marca escrita en otro
  clic (un cambio de ritmo, el compás 1, Mute bars/beats), como mucho un frame antes; desde una marca
  escrita entre clics (al reanudar), como mucho un frame después.
- Los pulsos de la cuenta atrás salen sin dejar al lector ninguna división de un número negativo:
  `bar` y `beat` como arriba.
- Desde la propia marca de la cuenta atrás, pasado el compás 1, como para un lector que todavía no ha
  leído la marca del compás 1, los compases del ritmo se cuentan desde el tick 0 y los frames tocados
  desde el compás 1.
- Nada para la pantalla, como en §10: ni tiempos con formato, ni lo que falta de la cuenta atrás, ni
  el reinicio del contador, ni colores. La app resta el desfase de latencia (EN-5) del frame antes de
  preguntar.
- Android la llama por JNI, iOS por las funciones C sobre tickwave, y la web la carga en la página
  como un módulo WebAssembly propio, compilado junto con el tickwave del worklet. Las funciones C
  llegan con el puente de cada plataforma.
- Una marca con `holdTick` deja la posición antes de él: tras un tempo más lento, un paso hacia
  abajo o menos celdas, nada avanza antes de que suene el siguiente clic, y los frames tocados
  siguen contando (C20).
- `kTicksPerBeat` es público, en `Mark.hpp`, porque los ticks de una marca se leen con él; el
  constructor por defecto de `Pattern` está en su cabecera, para poder crear una `Mark` solo con las
  cabeceras.

---

## 11. Controles externos (la app)

La notificación, los pedales, las teclas, MIDI y la orientación son de la app y no cambian lo que
suena. Sus preferencias están en PREFERENCES §4 a §6 y en DATA-FORMAT §3.

Al motor llegan sus acciones (DATA-FORMAT §3.1), que la app convierte en llamadas: `PLAY_STOP` en
`play()` o `stop()`; `TEMPO_UP_1`, `TEMPO_UP_5`, `TEMPO_DOWN_1` y `TEMPO_DOWN_5` en `setTempo()`;
`TAP_TEMPO` en `setTempo()`, con el tempo que la app calcula de los toques (TP-6), y además en
`play()` al segundo toque si está parado y la preferencia lo pide (TP-7); `MUTE` en `masterVolume` a 0, o de vuelta al volumen
que tenía (§5); y `PREVIOUS_ITEM` / `NEXT_ITEM`, en modo en vivo, en un cambio de preset
(`startPreset` con `At::EndOfBar`, §7.1). El motor no sabe de dónde vienen (PREFERENCES §5).

El tap tempo es de la app: mide los toques con la hora del evento, y el motor no usa relojes de
pared (R1, §16). Un toque mientras suena solo cambia el tempo, en el siguiente clic (ADR-0043);
realinear el pulso con los toques (TP-8) se descartó (C16).

---

## 12. Diagnóstico

Ninguna propiedad del motor. Los underruns son de la salida, y la app no los vigila: nunca sugiere
un búfer mayor, y el búfer solo cambia cuando lo cambia el usuario (ENGINE §6, PREFERENCES
*Audio buffer*, [ADR-0048](../../docs/adr/0048-no-dropout-warning-minimum-buffer-everywhere.md)). Solo los cuentan las pruebas, donde Oboe los cuenta
(con AAudio; no con OpenSL ES, en Android 8.0).

---

## 13. Métodos

Lo que se le pide a la librería hoy. Un ajuste cambia una propiedad: aquí solo van su firma y qué
hace con un valor inválido. El valor por defecto, el rango y cuándo se aplica están en la fila de
la propiedad. Las propiedades que `tickwave` todavía no tiene tendrán su método cuando se
implementen.

**Nombres.** Para que se distinga de un vistazo qué lee y qué hace algo: lo que cambia un valor
empieza por `set` (`setTempo`), lo que lo lee por `get` (`getTempo`) y una pregunta de sí o no por
`is` (`isPaused`). Las acciones son un verbo (`play`, `render`, `mixClick`), y una conversión que no
lee el objeto dice qué convierte en qué (`ticksToFrames`).

### 13.1 `Metronome`

Se crea sin argumentos, con 120 BPM, el ritmo `[a, b, b, b]` y el sonido por defecto, y no se
puede copiar. El `ClickLibrary` lo prepara `setSound()` y `play()` lo pone en uso (ADR-0028).

**Ajustes**

| Método | Propiedad | Con un valor inválido |
|---|---|---|
| `setTempo(int64)` | `tempo` (§3), en micro-BPM: `setTempo(bpm(78))`, o `setTempo(123300000)` para 123,3 BPM | Devuelve `false` y no cambia nada |
| `setTempoPercent(int)` | `tempoPercent` (§3) | Devuelve `false` y no cambia nada |
| `setPattern(Pattern)` | `pattern` (§4). Copia el ritmo | No lo hay: el ritmo ya lo validó `Pattern::parse` (§13.2) |
| `setSound(SoundSet)` | El sonido (§5, §5.2). Lo prepara ya (tono, frecuencia, corte y todas sus duraciones, ADR-0037) y suena en el siguiente `play()`. Se puede llamar desde el hilo de carga, también a la vez que `play()` (§13.4) | Lanza `std::invalid_argument` y no cambia nada (§13.3) |
| `setSound(SoundSet, span<const uint8_t> guardado)` | Como `setSound(SoundSet)`, pero usa `guardado`, los bytes de un `savePrepared()` anterior, si salieron de ese mismo sonido y están enteros, sin preparar nada, y devuelve `true`. Si no, prepara y devuelve `false` (§5.2, [ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)) | Lanza `std::invalid_argument` si el sonido no es válido, como `setSound()`. Unos bytes malos no lanzan: devuelve `false` |
| `savePrepared()` | `std::vector<uint8_t>`: el último sonido que preparó `setSound()`, con todas sus duraciones, para que la app lo guarde (§5.2, [ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)) | No tiene valores |
| `setCountIn(CountInUnit, int)` | `countIn` (§7): la unidad (`CountInUnit::Bars` o `Beats`) y la longitud. La enciende | Devuelve `false` y no cambia nada |
| `setCountIn(bool)` | `countIn.enabled` (§7). La apaga o la enciende sin cambiar la unidad ni la longitud | — |
| `setTempoAt(int64 tempo, int64 beat)` | `scheduledTempo` (§9.1) | Devuelve `false` y no cambia nada si el tempo está fuera de rango, no está sonando ni en pausa, o el pulso ya se alcanzó |
| `cancelTempoAt()` | Borra `scheduledTempo` (§9.1) | — |
| `setMasterVolume(int)` | `masterVolume` (§5), 0 – 150 | Devuelve `false` y no cambia nada |
| `setMixerFader(ClickType, int)` | `mixerFader` de ese tipo de clic (§5), 0 – 150 | Devuelve `false` y no cambia nada |
| `setTimer(const Timer&)` | `timer` (§8). Se aplica en el siguiente `play()` | Devuelve `false` y no cambia nada si `bars` no está entre 1 y 9999 o `seconds` entre 0 y 5999 |
| `setMute(const MuteSpec&)` | Mute bars/beats entero (§9.3): `enabled`, `regularBars`, `randomBars`, `randomBeats` y `seed`. Sustituye todo: lo que no se rellena vuelve a su valor por defecto, así que la app manda siempre su copia completa | Devuelve `false` y no cambia nada si N o M no está entre 1 y 99, un porcentaje no está entre 5 y 95 o no es múltiplo de 5, o `increaseOverSeconds` no es 0, 30, 60, 120 o 300 |

**Presets** (§7.1, ADR-0020)

| Método | Qué hace | Con un valor inválido |
|---|---|---|
| `startPreset(const Preset&, At)` | Empieza otro preset desde su principio, sin parar, en el momento `At`: `EndOfBar`, `EndOfPreset` o `Now`. Parado, deja el preset que empieza el siguiente `play()` | Devuelve `false` y no cambia nada si el tempo, la cuenta atrás, el temporizador o Mute bars/beats del preset está fuera de rango |
| `cancelPending()` | Retira el preset que espera, sea cual sea su `At`. Sin preset esperando, o parado, no hace nada. Un preset que ya ha empezado se queda | No tiene valores |

- `tickwave::bpm(n)` da *n* BPM en micro-BPM: `bpm(120)` es `120 000 000`.
- Si un ajuste se llama varias veces antes de aplicarse, gana el último valor.

**Lecturas.** Devuelven lo último pedido, con un ajuste o con `startPreset` (§7.1), que puede no
estar sonando todavía.

| Método | Devuelve |
|---|---|
| `getTempo()` | `int64`, en micro-BPM: el tempo pedido, sin el porcentaje |
| `getTempoPercent()` | `int`: el porcentaje pedido |
| `getTempoAfterPercent()` | `int64`, en micro-BPM: el tempo con el porcentaje (§3) |
| `getPattern()` | `const Pattern&` |
| `getSound()` | `SoundSet`: el último que preparó `setSound()`. Una copia, porque `setSound()` puede cambiarlo desde otro hilo |
| `getMasterVolume()` | `int`: el volumen maestro pedido |
| `getMixerFader(ClickType)` | `int`: el fader de ese tipo de clic pedido |
| `getMuteSeed()` | `std::optional<uint64_t>`: la semilla de Mute bars/beats en uso, la dada o la generada, también después de `stop()`; vacía antes del primer `play()`, porque 0 es una semilla válida (§9.3) |
| `marks(Mark*, size_t max)` | `size_t`: copia en el array las marcas más nuevas, como mucho `max` y `kMaxMarks`, de la más antigua a la más nueva, y devuelve cuántas (§10). Desde cualquier hilo; cada marca copiada está entera |

**Transporte**

| Método | Qué hace | Requisitos | Aplica en |
|---|---|---|---|
| `play()` | Pone en uso el sonido que preparó `setSound()` y empieza desde el primer pulso, o desde la cuenta atrás si está encendida. Siempre desde el principio, también en pausa | EN-6 | Inmediato |
| `pause()` | Congela la posición: los clics que sonaban terminan y no suena nada nuevo. No hace nada si está parado | EN-7, TM-6 | Inmediato; la pausa no hace avanzar el temporizador |
| `resume()` | Sigue desde donde quedó la pausa, sin añadir cuenta atrás. No hace nada si no está en pausa | EN-7, TM-6 | Inmediato |
| `stop()` | Termina la sesión: descarta el preset pendiente, el paso de tempo y los clics que aún suenan, y escribe una marca `Ended`. Silencio hasta el siguiente `play()` | — | Inmediato |
| `isRunning()` | `true` entre `play()` y `stop()` o el final del temporizador, también en pausa | — | Lectura |
| `isPaused()` | `true` entre `pause()` y `resume()`, `play()` o `stop()` | — | Lectura |

Las reglas de la pausa y de la cuenta atrás están en §7.

**Escucha previa** (§5.1, ADR-0023)

| Método | Qué hace | Con un valor inválido |
|---|---|---|
| `preview(SoundSet, ClickType)` | Con el metrónomo parado, hace sonar una vez el sonido `type` de ese `SoundSet`, ya, preparado como en `setSound()`. No cambia `getSound()`. Es seguro mientras `render()` se ejecuta: si está mezclando, espera como mucho un bloque (§5.1) | Devuelve `false` y no hace nada si no está parado o si el sonido no es válido (los mismos casos en que `setSound()` lanza) |
| `previewSet(SoundSet)` | Como `preview`, pero hace sonar el acento, el pulso y la subdivisión, en ese orden, con 250 ms entre uno y otro (ADR-0023) | Igual que `preview` |
| `isPreviewing()` | `true` mientras al clic de prueba le quedan muestras por escribir. Desde cualquier hilo | — |

**Audio**

| Método | Qué hace |
|---|---|
| `render(float* dst, size_t frames)` | Hilo de audio. Sobrescribe `dst` con `frames` muestras mono: los clics de la sesión y los de la escucha previa, con los faders, el volumen maestro y el limitador. Acepta bloques de cualquier tamaño. Silencio si está parado y sin escucha previa |
| `ticksToFrames(ticks, microBpm, sampleRate)` | Estática. Frame de una posición `ticks` después del punto de referencia, redondeado hacia abajo y exacto (§1, *Precisión*) |

### 13.2 `Pattern`

La notación está en §4.1.

| Método | Qué hace |
|---|---|
| `Pattern::parse(texto)` | Lee la notación. Lanza `std::invalid_argument` si el texto no es válido |
| `Pattern()` | Ritmo por defecto: `[a, b, b, b]` |
| `getBeats()` | Número de pulsos del compás |
| `getSubdivisions(pulso)` | Número de clics de ese pulso (1 si no es sublista) |
| `getSounds(pulso, clic)` | Sonidos de ese clic como bits: `kAccentBit` (1), `kBeatBit` (2), `kSubdivisionBit` (4). `0` es silencio |

`getSubdivisions` y `getSounds` no comprueban que el pulso y el clic existan en el ritmo.

### 13.3 `SoundSet`, `ClickSound`, `ClickLibrary` y `decodeOgg`

Decidido en [ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md), con el corte de
cada sonido de [ADR-0029](../../docs/adr/0029-custom-sound-length-per-role-to-uncut.md), el tono y
los rangos de [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md) y `load()`
de [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md). `SoundSet`, `ClickSound` y
`defaultSoundSet` están en `tickwave/SoundSet.hpp`. `ClickConfig`, los parámetros de un tono
sintetizado que recibía antes `setSound()`, ya no existe.

**`SoundSet`** es el sonido: lo que reciben `setSound()`, `preview()` y `previewSet()`.

| Campo | Tipo | Defecto | Restricción | Descripción | Propiedad |
|---|---|---|---|---|---|
| `sampleRate` | `int` | `48000` | 1 – 192 000 | La frecuencia de la salida | `sampleRate` (§2) |
| `accent`, `beat`, `subdivision` | `ClickSound` | — | Cada uno válido (abajo) | El sonido de cada tipo de clic | `customSound`, `customAccentHz`… (§5) |

**`ClickSound`** es lo que suena en un tipo de clic.

| Campo | Tipo | Defecto | Restricción | Descripción | Propiedad |
|---|---|---|---|---|---|
| `sample` | `shared_ptr<const DecodedSound>` | — | No nulo, no vacío, con frecuencia | El sonido decodificado, compartido y nunca copiado | `customSound` (§5) |
| `hz` | `float` | `kC4Hz` (261,6256) | C1 – C7: 32,70 – 2 093,00 | El tono; a `kC4Hz` suena como se grabó, sin tocarlo. Cambiarlo no cambia la duración | `customAccentHz`… (§5) |
| `gain` | `float` | `1.0` | ninguna | Amplitud | `clickGain` (§5) |
| `lengthMs` | `float` | `0` | `0`, o 5 – 2 000 | El corte, con fundido; `0` = entero. Si es más largo que el sonido, también suena entero | `customAccentLengthMs`… (§5) |

Escrito en una llamada, como en §5.2: `met.setSound({ .sampleRate = …, .accent = { .sample = …,
.hz = …, .lengthMs = … }, … })`. Los campos van en este orden; el que no se pone queda con su
defecto.

**`DecodedSound`** (`sampleRate`, la del archivo; `samples`, mono, un float por frame) está en su
propia cabecera del núcleo, `tickwave/DecodedSound.hpp`, para que el núcleo lo reciba sin
depender de `tickwave_ogg`. **Existe**; `OggDecoder.hpp` la incluye.

**Constantes** (`tickwave/PitchShift.hpp` las de tono): `kC4Hz` = 261,6256;
`kMinPitchHz` / `kMaxPitchHz` = `kC4Hz / 8` / `kC4Hz * 8` (C1 / C7, 32,70 / 2 093,00). En
`tickwave/SoundSet.hpp`: `kMinLengthMs` / `kMaxLengthMs` = 5 / 2 000 (el sonido más largo
admitido, ADR-0027); `kCutFadeMs` = 2; `kMinSampleRate` / `kMaxSampleRate` = 1 / 192 000; `kPrepareVersion`.

- `setSound()` lanza `std::invalid_argument`, y `preview()` y `previewSet()` devuelven `false`,
  si la frecuencia de salida no está entre 1 y 192 000, si un `sample` es nulo, está vacío o no
  tiene frecuencia, si un `hz` está fuera de C1 – C7, o si un `lengthMs` no es 0 ni está entre
  5 y 2 000.
- Las ganancias **no se validan**: con más de `1.0`, el clic puede saturar.
- `defaultSoundSet(sampleRate)` da el set por defecto: tres clics sintetizados (§5.2).

**`ClickLibrary`** tiene los tres sonidos preparados. Lo crea el `Metronome`; no cambia después de
construirse, así que se puede leer desde cualquier hilo. La ganancia de cada sonido no está en sus
muestras: la aplican las funciones de mezcla.

| Método | Qué hace |
|---|---|
| `ClickLibrary(SoundSet)` | Prepara los tres sonidos: tono, remuestreo y corte, y cada uno en todas sus duraciones (§5.2, ADR-0037). `versionFor(tipo, hueco)` da la más larga que cabe en `hueco` frames, `getVersionCount`, `getSamples(tipo, versión)` y `getLength(tipo, versión)` cada una, y `mixClick(…, versión, corte)` la mezcla, apagándola desde `corte`. Lanza `std::invalid_argument` si el sonido no es válido |
| `ClickLibrary(SoundSet, {librerías})` | Igual, tomando de esas librerías lo que no hay que volver a hacer (ADR-0031 punto 3): un sonido con la misma muestra, tono, corte y frecuencia se comparte; uno con la misma muestra, tono y frecuencia solo se vuelve a cortar. La misma muestra, tono y corte en dos tipos se prepara una vez. `setSound()` y `preview()` le pasan lo último que preparó cada uno |
| `restore(SoundSet, bytes)` | Estática. La librería que dio `save()`, si los bytes coinciden con el `SoundSet` en todas las comprobaciones de §5.2; si no, `nullptr`. Nunca lanza por unos bytes malos, y no reserva nada mayor que lo que contienen |
| `save()` | Los bytes de todas las duraciones de los tres sonidos (§5.2): `TWPS`, el formato (1), la huella, la frecuencia de la salida, las duraciones y muestras de cada sonido, en little-endian, y un CRC-32 |
| `getGain(ClickType)` | La ganancia que da el `SoundSet` a ese sonido |
| `getSamples(ClickType)` | PCM mono de ese clic (`Accent`, `Beat` o `Subdivision`), ya preparado |
| `getLength(ClickType)` | Número de muestras de ese clic |
| `getSampleRate()` | Frecuencia de salida |
| `mixInto(dst, dstFrames, dstOffset, type, gain)` | Suma el clic en `dst` desde `dstOffset`, con la ganancia de su sonido y por `gain`. Recorta lo que se salga del bloque |
| `mixClick(dst, dstFrames, clickStart, type, gain)` | Igual, pero `clickStart` puede ser negativo (el clic empezó antes del bloque) |
| `mixClick(…, versión, corte, GainRamp)` | Igual, con una ganancia que va en línea recta a lo largo del bloque: la rampa de los faders |

Las funciones de mezcla **suman** el clic en el buffer: no reemplazan lo que hubiera.

**`shiftPitch`** (núcleo, `tickwave/PitchShift.hpp`, [ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)).
**Existe**, con sus tests (`tests/PitchShiftTest.cpp`).
Signalsmith Stretch está copiado tal cual en `third_party/signalsmith/` (tres cabeceras, MIT, con
su commit y su SHA-256 en el README de esa carpeta) y solo lo incluyen `src/PitchShift.cpp` y
`src/FitLength.cpp`.

| Función | Qué hace |
|---|---|
| `shiftPitch(sound, hz)` | Devuelve el sonido a `hz` en lugar de C4, con la misma duración, frame a frame: Knock a 523,25 Hz suena una octava más agudo y sigue durando 180 ms. A `kC4Hz` lo devuelve sin tocar. Reserva memoria y tarda unos milisegundos: se llama al cargar, nunca en el hilo de audio. Lanza `std::invalid_argument` si `hz` está fuera del rango o el sonido está vacío o no tiene frecuencia |

**`fitLength`** (núcleo, `tickwave/FitLength.hpp`, [ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md)).
**Existe**, con sus tests (`tests/OneChannelTest.cpp`). También incluye Signalsmith Stretch.

| Función | Qué hace |
|---|---|
| `fitLength(sound, frames)` | Devuelve el sonido con `frames` de duración, sin cambiar su tono. Si ya es así de corto, sin tocar. Si no, deja los primeros 12 ms como se grabaron y comprime el resto en el tiempo con Signalsmith Stretch (bloques de 30 ms), unido con un fundido cruzado de 3 ms a la misma intensidad; por debajo de 32 ms, lo corta. Termina con un fundido de hasta 4 ms, en 0. Reserva memoria y tarda unos milisegundos: se llama al cargar, nunca en el hilo de audio. Lanza `std::invalid_argument` si el sonido está vacío o no tiene frecuencia, o `frames` es 0 |

**`decodeOgg`** y **`load`** (librería opcional `tickwave_ogg`, [ADR-0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md), [ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)).
Las dos **existen**, con sus tests (`tests/OggDecoderTest.cpp`); `channels` es de ADR-0028 y
`load()` de ADR-0031.

| Función | Qué hace |
|---|---|
| `load(path)` | Lee un archivo del disco y hace lo mismo que `load(data, size)`. Para los tests y para usar tickwave en un ordenador. Lanza también si la ruta no se puede leer |
| `load(data, size)` | Decodifica unos bytes ya leídos, convierte a mono un archivo estéreo (`Channels::MixDown`) y devuelve un `shared_ptr<const DecodedSound>`, listo para `.sample`. En Android, con los bytes que la app lee del APK o de `filesDir/sounds/`. Lanza donde lanza `decodeOgg` |
| `decodeOgg(data, size, channels = Channels::MonoOnly)` | Decodifica un archivo Ogg Vorbis entero que ya está en memoria. Se llama al cargar, nunca en el hilo de audio. Devuelve un `DecodedSound` a la frecuencia del archivo. Lanza `std::invalid_argument` si no es Ogg Vorbis, si está cortado en las cabeceras o si no da muestras. Un archivo cortado dentro del audio no se detecta: se decodifica hasta donde llega, y lo detecta la prueba de los sonidos al comparar la longitud (TESTING §3). Con `MonoOnly` rechaza un archivo estéreo; con `Channels::MixDown` lo convierte a mono con la media de los dos canales (ADR-0028). Más de dos canales se rechaza siempre |

### 13.4 Hilos

| Quién llama | Métodos |
|---|---|
| Hilo de control (UI) | `setTempo`, `setTempoPercent`, `setPattern`, `setCountIn`, `setTimer`, `setMute`, `setTempoAt`, `cancelTempoAt`, `setMasterVolume`, `setMixerFader`, `startPreset`, `cancelPending`, `play`, `pause`, `resume`, `stop`, `preview`, `previewSet` y las lecturas |
| Hilo de carga (IO), o cualquier otro que no sea el de audio | `setSound` ([ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)) y `savePrepared` ([ADR-0038](../../docs/adr/0038-prepared-sound-kept-between-launches.md)), y las funciones `load`, `decodeOgg` y `shiftPitch` |
| Hilo de audio: el de la salida, que en Android es el callback de Oboe ([ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) | `render` |
| Cualquier hilo | `marks`, `isPreviewing` |

- Todos los ajustes, `setTempoAt`, `cancelTempoAt`, `startPreset`, `cancelPending`, `pause` y
  `resume` son seguros mientras suena.
- La semilla de Mute bars/beats se genera en `play()`, en el hilo de control: `std::random_device`
  puede tardar, y el hilo de audio no puede esperar.
- **`setSound()` puede ejecutarse a la vez que `play()`** (ADR-0031). Prepara el sonido sin tocar
  lo que leen `play()` y `render()`, y lo entrega al terminar, con un bloqueo que solo comparten
  `setSound()`, `preview()` y `play()`, nunca `render()`. `play()` usa el último sonido preparado
  del todo. Dos `setSound()` a la vez se ejecutan uno tras otro, y gana el último.
- `preview` y `previewSet` son seguros aunque `render()` se esté ejecutando: esperan como mucho un
  bloque a que `render()` suelte el sonido de prueba (§5.1).
- **`play()` y `stop()` no pueden ejecutarse a la vez que `render()`.** Si la UI los llama
  directamente, hay que enviarlos al hilo de audio.
- `render` no reserva memoria y no espera a ningún bloqueo (R2, §16). Los ajustes le llegan como
  una copia entera de la configuración, y el preset pendiente en otra, cada una en dos huecos y un
  índice atómico (ADR-0020): si el hilo de control está escribiendo justo el hueco que lee,
  `render` se queda con lo que tenía y lo toma en el bloque siguiente (C14). La única reserva, el
  `ClickLibrary` con todas sus duraciones, ocurre en `setSound()` y en `preview()`, fuera del hilo
  de audio. `render` nunca copia ni suelta un `shared_ptr` (§5.2). El volumen maestro y los faders
  le llegan en una tercera copia, de la misma forma.

### 13.5 Ejemplo

```cpp
#include "tickwave/Metronome.hpp"
#include "tickwave/OggDecoder.hpp"                                 // load()

tickwave::Metronome met;
met.setSound({                                                     // en el hilo de carga, antes de play()
    .sampleRate  = 44100,
    .accent      = { .sample = tickwave::load("knock.ogg"), .hz = 2 * tickwave::kC4Hz },  // una octava arriba
    .beat        = { .sample = tickwave::load("woodblock.ogg") },                         // como se grabó
    .subdivision = { .sample = tickwave::load("beep.ogg"), .lengthMs = 120 },             // cortado a 120 ms
});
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
met.startPreset({.pattern = tickwave::Pattern::parse("[a, b, b]"),
                 .tempo   = tickwave::bpm(120)},
                tickwave::At::EndOfBar);                           // otro preset, al final del compás

// En cualquier hilo, para dibujar:
tickwave::Mark marcas[tickwave::Metronome::kMaxMarks];
const std::size_t n = met.marks(marcas, tickwave::Metronome::kMaxMarks);   // de la más antigua a la más nueva
```

---

## 14. Trazabilidad: requisitos del motor y propiedades que los cumplen

| Requisito | Propiedades | En tickwave | Implementado |
|---|---|---|---|
| EN-1 Escalonamiento exacto, sin deriva | `kTicksPerBeat`, `ticksToFrames`, `tempo` | Sí | Sí |
| EN-2 Latencia baja en la salida | `sampleRate`: el motor escribe a la frecuencia nativa. El búfer y el callback de Oboe son de la salida (§2, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) | Solo `sampleRate`; el búfer y la latencia son de la salida | Sí: `sampleRate` llega en el `SoundSet`; la salida no es de tickwave |
| EN-3 Motor en C++, sin asignaciones en el bucle | Reglas de `render` (en tickwave, sin reserva) | Sí | Sí: motor en C++20 (ADR-0016) y `render` sin reserva, con su test: 10 000 bloques con todo lo que puede cambiar, 0 reservas (`tests/AllocationTest.cpp`) |
| EN-4 Cambios en vivo sin parar ni perder fase (sin el sonido) | `tempo`, `pattern` (C1); el sonido en el siguiente start (ADR-0018) | Sí | Sí: tempo y ritmo |
| EN-6 Primer pulso íntegro | Arranque al primer frame; un sonido grabado empieza en su primer frame, el remuestreo no lo mueve (ADR-0028) y el cambio de tono lo mueve menos de 2 ms (ADR-0030); el sonido se prepara antes de `play()` (ADR-0031); `attackMs` en el set por defecto | Sí | Sí |
| EN-7 Pausa sin doble disparo | `pause()` (§13.1), `timerExpiryFrame` | Sí | Sí |
| TP-1 Rango de tempo | `tempo` (1 – 900 BPM). El tope de la preferencia Max BPM lo aplica la app antes de llamar a `setTempo()` | Sí: el rango 1–900. Max BPM es de la app | Sí |
| TP-6 y TP-7 Tap tempo y tap-to-start | `tempo` (`setTempo()`), `play()` | No: la app calcula el tempo de los toques y llama al motor (§11) | — |
| TP-9 Porcentajes | `tempoPercent`, `tempoAfterPercent`. Los valores de los botones (TP-10) son de la interfaz | Sí: el porcentaje. Los botones son de la app | Sí |
| ME-1 y ME-2 Pulsos y subdivisiones | `beatsPerBar`, `clicksPerBeat`, `pattern` | Sí | Sí (ADR-0019) |
| ME-3 Modelo sin compás fijo | `tempo` y `pattern` sin ninguna suposición de figura | Sí | Sí |
| ME-5 Acento por pulso | `pattern`: la app escribe el estado de cada pulso con `a`, `b` o `s` | Sí | Parcial: con `a`, `b` y `s` en el `pattern` |
| ME-6 Compás solo audible con acentos | Regla del `pattern` | Sí | Sí |
| MO-3 Rejilla avanzada | `soundsOfClick`, `pattern` | Sí | Sí (ADR-0019) |
| MO-4 Generador de polirritmias | `polyrhythmSpec` (en la app) | No: es de la app | — |
| Lo que se ve: VI-1 a VI-4, EN-5, TM-3, TM-8, TM-9, y en pantalla TM-4 y TM-5 | Las marcas (§10). Lo demás es del render | Solo las marcas; lo demás es del render | Sí: las marcas |
| VI-5 Modo silencioso | `masterVolume` a 0, que pone la app (§5). `render()` sigue escribiendo frames, así que el render tiene qué seguir | Sí: `masterVolume`. El silencio es de la app | Sí |
| SN-1 Sets de sonido | `soundSet`, `sampleConversion`; el `SoundSet` (§5.2) | Sí: recibe los sonidos decodificados. Los archivos los lee la app (ADR-0028) | Sí |
| SN-2 Sonido propio | `customSound`, `customAccentHz`, `customBeatHz`, `customSubdivisionHz`, `customAccentLengthMs`, `customBeatLengthMs`, `customSubdivisionLengthMs`, `pitchShift`, `sampleConversion`; el clic de prueba, con `preview` (§5.1) | Sí | Sí |
| SN-9 Mis sonidos | `decodeOgg` con `Channels::MixDown` (§13.3). Los archivos, la lista y los límites (Ogg Vorbis, 1 MB, 2 s) son de la app | Solo la decodificación | Sí: `load()`, y `decodeOgg` con `Channels::MixDown` |
| SN-3 Mezclador por tipo de clic | `mixerFader`; tocar un nombre, con `preview` (§5.1) | Sí | Sí |
| SN-4 Volumen maestro hasta 150 % | `masterVolume`, `limiter` | Sí | Sí |
| SN-5 Silencio | `masterVolume` a 0, que pone la app (§5) | Sí: `masterVolume`. El silencio es de la app | Sí |
| SN-6 Paneo | Ninguna: lo aplica la salida al pasar a estéreo (§2). Los clics de prueba también se panean, porque salen por `render()` (§5.1) | No: es de la salida | — |
| ST-1 a ST-4 Speed trainer | `scheduledTempo` (§9.1); en la app, `enabled`, `stepBpm`, `maximumTempoOn`, `maximumBpm`, `trigger`, `shape` (§9.2) | Solo `scheduledTempo`; el resto es de la app (C18) | Sí: `setTempoAt`, `cancelTempoAt` |
| ST-7 a ST-9 Mute bars/beats | `enabled`, `regularBars`, `randomBars`, `randomBeats`, `seed`; `setMute()`, `getMuteSeed()` ([ADR-0025](../../docs/adr/0025-mute-one-seed-a-die-per-number.md)) | Sí | Sí |
| TM-1 y TM-2 Temporizador | `timer`, `timerExpiryFrame` | Sí | Sí |
| TM-4 Tiempo transcurrido | `playedFrames` (§8) | Sí: `playedFrames`. Lo que se ve es del render | Sí |
| TM-5 Cuenta atrás | `countIn` | Sí: los clics. Lo que se ve es del render | Sí |
| TM-6 Pausa | `pause()`, `resume()` (§13.1) | Sí | Sí |
| TM-7 El modo en vivo: temporizador y tiempos | `startPreset` con `At::EndOfPreset` (§7.1), `runPlayedFrames` (§8) | Sí: el cambio de preset y los frames de la sesión. Lo que se ve es del render | Sí |
| NF-1 Exactitud de 30 min a 1, 60, 300 y 900 BPM | `kTicksPerBeat`, `ticksToFrames` | Sí | Sí: 30 minutos a cada uno de los cuatro tempos, cada clic en su frame exacto (`tests/TimingTest.cpp`) |
| NF-4 Estabilidad en casos frágiles (1 pulso, números extremos) | Validación de rangos | Sí | Parcial |

---

## 15. Conflictos y decisiones pendientes

Estas son las diferencias entre la documentación y lo que está implementado en tickwave, o
huecos que hay que decidir antes de implementar.

**C1. Momento del cambio de tempo y de patrón. Resuelto (2026-11-05): siguiente clic.**
ENGINE §8 dice que `beatsPerBar`, `clicksPerBeat` y el patrón cambian en el **siguiente
compás**. Tú pediste el **siguiente clic**, y así está implementado. Según
[docs/adr/README.md](../../docs/adr/README.md), un cambio de decisión se registra con una ADR
nueva que sustituye a la anterior. Hecho: [ADR-0017](../../docs/adr/0017-rhythm-changes-at-next-click.md) sustituye la regla de ENGINE §8 para el ritmo. Para el tempo, [ADR-0043](../../docs/adr/0043-tempo-changes-at-next-click-from-last-click.md) hace lo mismo (2026-11-28, C17).

**C2. Momento del cambio de sonido. Resuelto (2026-11-05): siguiente start, [ADR-0018](../../docs/adr/0018-sound-changes-at-next-start.md). EN-4 enmendado: solo BPM, compás y subdivisión cambian en caliente.**
ENGINE §8 y PREFERENCES dicen que cambiar el sonido (set o sonido propio) se aplica en el
**siguiente bloque**, y que los clics que suenan terminan con el sonido anterior. En tickwave se
aplica en el **siguiente `play()`**. Un cambio en el bloque habría exigido publicar un
`ClickLibrary` nuevo sin bloquear el audio (ADR-0006).

**C3. Subdivisiones variables por pulso. Resuelto (2026-11-05): flexible, [ADR-0019](../../docs/adr/0019-flexible-beat-cells.md).**
Cada pulso puede tener cualquier número de clics (1–16), y cada clic cualquier combinación de sonidos, en cualquier posición. Clicks/beat fija todos los pulsos a la vez. El motor ya lo hacía así; el cambio afecta a la documentación. Los clics nuevos suenan como subdivisión. Silenciar un pulso silencia también todos sus clics.
Antes, DOMAIN y DATA-FORMAT exigían una rejilla rectangular. Ahora lo describen como se ha decidido.

**C4. Número de voces y robo de voces. Resuelto (2026-11-27): un solo canal, [ADR-0037](../../docs/adr/0037-one-channel-sounds-prepared-in-lengths.md).**
ENGINE §5 fijaba `MAX_VOICES = 16` con robo de la voz más antigua, TESTING §3 exigía que el robo
no perdiera un acento, y tickwave usaba 64 voces sin prioridad. Ahora suena un clic cada vez, con
la versión de cada sonido que termina antes del siguiente: no hay robo, y ningún clic se pierde.

**C5. Limitador de salida. Resuelto (2026-11-28): implementado.**
ENGINE §5 (`finish`: ganancia maestra y limitador suave) y TESTING §3 (150 % no pasa de
±1,0) lo exigen, y tickwave sumaba sin límite. Con los faders y el volumen maestro en 150 %, un clic puede salir 2,25 veces más fuerte que su muestra. Ahora, al final de cada bloque, el
volumen maestro y después un limitador suave, sin estado y sin retraso: hasta 0,9
(`kLimiterKnee`) deja la salida como está; por encima, la curva con una tanh hacia 1,0, sin
pasarlo nunca. Nada sale tarde, y el tamaño del bloque no cambia el resultado.

**C6. Acento por defecto. Resuelto (2026-11-13), [ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md).**
DATA-FORMAT fijaba `custom_accent_hz` en 2 000 Hz, y tickwave usaba 1 500 Hz. Desde ADR-0028, los
1 500 Hz son del set por defecto sintetizado, que no es el sonido propio: el tono del sonido
propio lo pasa la app en el `SoundSet`. Desde
[ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md) es C4 por defecto
(`kC4Hz`, 261,63 Hz), el sonido como se grabó, en los tres tipos de clic (DATA-FORMAT §3).

**C7. Clics de cuenta atrás. Resuelto (2026-11-05): no siguen el patrón de la sesión.**
En compases, el primer pulso de cada compás usa el acento y el resto el pulso. En pulsos, todos
usan el pulso (ENGINE §9). El silencio global sí los calla: es `masterVolume` a 0, que vale para
toda la salida (§5). El mezclador no (decidido el 2026-11-29): los faders del acento y del pulso
no llegan a los clics de la cuenta atrás, así que un fader al 0 % nunca quita la cuenta atrás; con
el pulso al 0 %, una cuenta atrás en pulsos se habría quedado muda. Solo les afecta el volumen
maestro, y el silencio con él (§7). Lo comprueba `tests/MixTest.cpp`.

**C8. Valores que la documentación no define.**
Hay que decidirlos antes de implementar:

- Nada pendiente.

Decidido (2026-11-12): los faders del mezclador empiezan en 100 % (§5). El 2026-11-13 su rango pasa de 0 – 100 % a 0 – 150 %, como el volumen maestro (§5, SN-3); el speed trainer, en
`stepBpm` 5 BPM y `maximumBpm` 135 BPM (§9.2), que son de la app (C18); y Mute bars/beats va con N
y M de 1 a 99 y el porcentaje de 5 a 95 %, en pasos de 5 (§9.3).

Tres valores sin definir ya no son del motor: el umbral de underruns, de la salida (ENGINE §6), que desapareció con el aviso (ADR-0048); la
duración de los pulsos de vibración, del render (PREFERENCES §8); y la ventana y el rechazo de
valores extremos del tap tempo, de la app (TP-6, TESTING §2.4).

**C9. Sets de sonido. Resuelto (2026-11-13): [ADR-0026](../../docs/adr/0026-sound-sets-ogg-vorbis.md) y [ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md).**
ENGINE §5 y SN-1 pedían tres WAV por set, generados por un script del repositorio, y tickwave solo
sintetizaba. Decidido: los sets son Ogg Vorbis y `tickwave_ogg` los decodifica (ADR-0026); la app
lee los archivos, los decodifica y le pasa a tickwave los tres sonidos en un `SoundSet`, que
`setSound()` prepara (ADR-0028, §5.2). El sonido propio llega igual (ADR-0027). Desde
[ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md), el tono ya no va en el
mismo paso que la frecuencia: primero `shiftPitch`, que no cambia la duración, luego la frecuencia
de la salida y luego el corte. Implementado (2026-11-28).

**C10. Partes del motor que tickwave no tenía. Resuelto (2026-11-28).**
`setTempoAt` (§9.1), volumen maestro, mezclador, limitador y `preview` (§5.1) existen desde el
2026-11-28; el temporizador, Mute bars/beats, los frames tocados, las marcas y `startPreset`, desde
el 2026-11-24 (ADR-0020). El volumen maestro y el limitador están al final de `render()`, como
`finish` en ENGINE §5.

La cuenta atrás ya suena; lo que se ve de ella es del render. La salida a dispositivo no es de
tickwave: es `:core:audio`, que recibe los bloques mono de `render()`, los pasa a estéreo, los
lleva al altavoz y sabe qué frame se oye (ADR-0005, ADR-0021, ENGINE §6).

**C11. Lenguaje del motor. Resuelto (2026-11-05, ADR-0016).**
El motor es una biblioteca C++17. ADR-0016 sustituye a ADR-0001 (Kotlin). REQUIREMENTS EN-3, ENGINE.md,
TESTING.md, DOMAIN.md, README.md y las ADR 0005, 0006 y 0013 se han actualizado en consecuencia.
Cambiado (2026-11-13): C++20 en lugar de C++17, para escribir los structs con nombres,
`{.tempo = bpm(74)}` (ADR-0016, enmendada).

**C12. Backend de salida en Android. Resuelto (2026-11-13): Oboe con callback, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md).**
ADR-0016 fija el motor en C++, pero no decidía cómo llega el audio al altavoz desde C++: AudioTrack vía
JNI, o AAudio/Oboe. ADR-0001 descartó Oboe por latencia, y el MVP de REQUIREMENTS dice «native Oboe
engine». Decidido: Oboe, porque la menor latencia en Android es uno de los dos motivos de ADR-0016, y
con callback de datos, no con escritura bloqueante: Oboe llama a `render` en su hilo cada vez que el
dispositivo necesita un bloque, así que tickwave no tiene hilo propio y `render` nunca espera (R2).
Si el stream se desconecta a mitad de sesión (cambio de auriculares o de Bluetooth), la salida
abre otro a la frecuencia de la sesión y Oboe convierte si el dispositivo nuevo va a otra, así que
tickwave no se entera; el siguiente `play()` abre a la frecuencia nativa del dispositivo nuevo.
El frame que se oye sigue donde iba: el stream nuevo cuenta desde 0, y la salida le suma los
frames que tickwave llevaba cuando llegó su primer callback. Lo que el stream viejo tenía en cola
se pierde (unos 32 ms con Balanced): un tropiezo, y después el pulso sigue exacto. Y hay un cuarto
perfil de búfer, Minimum (2 ráfagas), que desde el ADR-0048 se ofrece en todos los dispositivos.

**C13. Forma del motor: BarSchedule o Pattern. Resuelto (2026-11-28): el `Pattern`, [ADR-0044](../../docs/adr/0044-engine-plays-the-pattern-from-the-last-tempo-change.md).**
DOMAIN §5 y ADR-0004 decían que el motor solo entiende un `BarSchedule` compilado fuera del hilo de audio.
tickwave lee el `Pattern` directamente y calcula el siguiente clic.
La aritmética va con la forma: ENGINE §4.2 a §4.4 colocaba cada clic desde el inicio de su compás, con el
acarreo de resto de §4.3; tickwave lo coloca desde el último cambio de tempo, con `ticksToFrames`
(§1, *Precisión*). Las dos tienen un error de menos de una muestra que no se acumula.
Decidido: el motor toca el `Pattern`, como hace tickwave; funciona, y con él un cambio de ritmo en
el siguiente clic es sencillo. ADR-0044 sustituye el `BarSchedule` de ADR-0004 y DOMAIN §5 y la
aritmética por compases de ENGINE §4, y ENGINE §4, DOMAIN §5 y TESTING §2.1 a §2.3 describen ahora
tickwave. En tickwave no cambia nada salvo un test nuevo, `tests/TimingTest.cpp`.

**C14. Liberación de las instantáneas de configuración. Resuelto (2026-11-24), [ADR-0020](../../docs/adr/0020-live-mode-switches-presets-in-one-run.md).**
ADR-0006 y ENGINE §3 usan una referencia atómica a una instantánea inmutable. El hilo de audio no puede
liberar la instantánea anterior, así que hay que decidir cómo se libera (cola de retirada, doble buffer u
otro mecanismo).
Decidido: la instantánea es de tickwave. Cada ajuste publica la configuración entera, un valor sin
nada en el heap (`Pattern` tiene tamaño fijo), en dos huecos y un índice atómico, así que no hay
nada que liberar. El `std::mutex` y el `try_lock` del ritmo ya no existen.

**C15. Marcas ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Resuelto (2026-11-28): `tickwave_sync`, [ADR-0045](../../docs/adr/0045-tickwave-sync-says-where-the-music-is.md).**
Los campos de §10 son los que el render necesita hoy. Decidido (2026-11-24): el anillo guarda 64
marcas y una nueva se escribe sobre la más antigua; las marcas llevan además `preset` y
`runPlayedFrames` (ADR-0020). Decidido (2026-11-28): tickwave da la conversión de una marca y un
frame a una posición, en una librería propia junto al motor, `tickwave_sync` (§10.1): una sola
copia para Android, iOS y la web, probada contra `render` en el host. La API del motor no cambia,
y no entra en ella nada para la pantalla. Decidido (2026-11-11): el destello y la vibración callan con Mute bars/beats, así que
la marca lleva `muted`, porque los compases y pulsos al azar se sortean dentro de tickwave.

**C16. Realinear con los toques (TP-8). Resuelto (2026-11-28): descartado.**
Mientras suena, un toque tenía que mover la fase para que el pulso cayera donde se toca. La app
sabe medir los toques y qué frame se oye, pero el motor no tiene ningún método para mover la fase
sin cambiar el tempo. Decidido: TP-8 se descarta, y `TP-8` queda como hueco en REQUIREMENTS.
Mientras suena, el botón Tap tempo no está en pantalla, así que solo se llegaba con un pedal, una
tecla o MIDI; un toque cae 20 o 30 ms antes o después del pulso que quiere marcar; y una grabación
rara vez va exactamente al tempo del metrónomo, así que el pulso se vuelve a separar a los pocos
compases. Era P2. Un toque mientras suena solo cambia el tempo, con `setTempo()`, en el siguiente
clic (ADR-0043), y tap-to-start (TP-7) arranca al segundo toque, en ese momento, con `setTempo()` y
`play()`. En tickwave no cambia nada. Si volviera, sería un ancla nueva con el mismo tempo
(ADR-0044).

**C17. Momento del cambio de tempo. Resuelto (2026-11-28): la regla de tickwave, [ADR-0043](../../docs/adr/0043-tempo-changes-at-next-click-from-last-click.md).**
§3 y tickwave colocan el clic siguiente a la nueva distancia desde el último que sonó (decisión
C1). ENGINE §8 pedía conservar la fase: la posición dentro del compás se mantenía como fracción. Y
ADR-0017, que cambió la regla para el ritmo, decía que el tempo seguía con la de ENGINE §8. Las dos
reglas dan clics distintos: a 60 BPM, si el tempo pasa a 120 BPM medio pulso después del último
clic, tickwave hace sonar el siguiente en ese momento y ENGINE §8, 0,25 s después. Decidido: ENGINE
describe el motor, y el motor es tickwave, así que vale la regla de tickwave. ADR-0043 sustituye el
cambio con la fase conservada de ENGINE §8 y la línea del tempo de ADR-0017; ENGINE §8, UI-SPEC y
REQUIREMENTS la siguen. En tickwave no cambia nada.

**C18. El speed trainer, repartido entre el motor y la app. Resuelto (2026-11-12), [ADR-0022](../../docs/adr/0022-speed-trainer-split-app-engine.md).**
ENGINE §2 y §9 ponen todo el speed trainer en el motor. Ahora se reparte así (§9.1 y §9.2):

- **La app** decide **qué** tempo suena y **cuándo**: el tope, el paso, cada cuánto, la dirección,
  qué pasa al apagarlo y qué pasa cuando el usuario cambia el tempo o el ritmo. Calcula cada paso y
  lo programa uno por delante.
- **El motor** garantiza que cada paso cae **en el pulso exacto**: lo recibe con
  `setTempoAt(tempo, pulso)`, lo aplica en ese pulso aunque el hilo de la app vaya con retraso, y
  escribe la marca.

Así la app siempre sabe el tempo que suena, y el motor mantiene la precisión que pide ENGINE §9.
Con `setTempo()` solo, la app no podría elegir el clic en el que cae el cambio. ADR-0022 sustituye
esa parte de ENGINE §2 y §9, y ENGINE.md, ADR-0021, DOMAIN, DATA-FORMAT, TESTING y UI-SPEC ya lo
recogen.

**C19. Escucha previa. Resuelto (2026-11-12), [ADR-0023](../../docs/adr/0023-previews-only-while-stopped.md).**
Varias pantallas hacen sonar un clic de prueba, y el paneo tiene que aplicarse también a él
(PREFERENCES *Panning*). Ningún documento decía quién lo hacía sonar ni qué pasaba con el
metrónomo sonando. Decidido:

- Entrar en Preferencias o en Sonidos para el metrónomo. Audio latency lo vuelve a arrancar con su
  propio botón.
- Cambiar entre las pestañas Metronome y Pattern para el metrónomo, en los dos sentidos.
- En el mezclador, tocar un nombre suena solo con el metrónomo parado.
- tickwave hace sonar el clic con `preview(sound, type)` (§5.1, §13.1), solo con el metrónomo
  parado.
- El Play de la rejilla avanzada es el `play()` normal: la rejilla y la pestaña Pattern usan el
  mismo `pattern`, y un cambio se aplica en el siguiente clic.
- En el sonido propio, cada tipo de clic tiene su ▶, que hace sonar su sonido con su tono y su
  duración ([ADR-0029](../../docs/adr/0029-custom-sound-length-per-role-to-uncut.md) quitó el ▶
  propio de la duración). Mientras se arrastra una barra no suena nada.
- Un `preview` nuevo corta al que suena, sin fundido.
- El cambio de sonido lo hace la librería, dentro de `preview()`, con dos avisos atómicos (§5.1).
  Para la escucha previa, eso resolvió lo que C14 tenía abierto para las instantáneas. El
  mismo mecanismo podría quitar a `play()` y `stop()` la regla de no ejecutarse a la vez que
  `render()` (§13.4); no está decidido.

Resuelto después, así que no queda nada abierto:

- Tocar un set de la lista hace sonar sus tres sonidos seguidos, a 250 ms: `previewSet(sound)`,
  que los separa en tickwave (§13.1, ADR-0023).
- El clic del mezclador suena bien, con el volumen maestro y los faders (C10), y un set se prueba
  con sus sonidos en un `SoundSet` (C9).


**C20. Un tempo más lento, antes de su clic. Resuelto (2026-11-29): una marca que retiene la posición.**
Un cambio de tempo entra en el siguiente clic, a la distancia del tempo nuevo desde el último clic
(ADR-0043), y su marca se escribe en ese clic. Hasta entonces valía la marca anterior, y `positionAt`
seguía al tempo de antes. Al bajar el tempo, la posición llegaba por tanto al siguiente clic antes de
que sonara. A 120 BPM, si el tempo pasa a 60 BPM justo después de un clic en el segundo 1, el siguiente
clic suena en el segundo 2; a 120 BPM habría caído en el 1,5. Del 1,5 al 2 la posición decía que ya
había sonado: una luz o un destello medio segundo antes, y nada nuevo en el 2, cuando suena. Con una
bajada mayor se adelantaba varios pulsos y saltaba atrás: de 120 a 30 BPM llegaba al compás 2 antes
de que sonara el pulso 4 del compás 1. Lo mismo con el tempo %, el slider, un paso del speed trainer
hacia abajo y un cambio de ritmo a menos celdas. Más rápido no pasa nada: el clic llega antes de que
la posición lo alcance. Decidido: cuando el motor toma un cambio que retrasa el siguiente clic,
escribe una marca enseguida, en el bloque donde lo toma (para un paso, en el clic anterior), con
`holdTick`, la siguiente celda del patrón en vigor, y `positionAt` deja la posición antes de ella
hasta que el clic escribe su propia marca (§10, §10.1). La posición del propio motor, para una pausa
o un stop, tampoco la pasa. `tests/SyncTest.cpp` lo comprueba en cada frame: más lento, mucho más
lento, en una cuenta atrás, menos celdas, un paso hacia abajo, varios cambios antes de un clic, un
cambio retirado y una pausa.

**C21. Poner en uso un sonido preparado en otro sitio (la web). Pendiente.**
En la web el sonido se prepara en un Web Worker, con una segunda copia de tickwave, que manda al
AudioWorklet los bytes de `savePrepared()` ([ADR-0040](../../docs/adr/0040-web-app-lit-typescript-tickwave-in-audioworklet.md)
punto 4). El `Metronome` del worklet solo puede tomarlos con `setSound(set, saved)` (§5.2), que
necesita el `SoundSet`, decodificado, para calcular la huella: en el worklet eso cuesta el tiempo de
varios bloques, de unos 2,7 ms cada uno. ADR-0040 pide a tickwave un método más antes de construir
la web: uno que ponga en uso los bytes sin el `SoundSet`, comprobando solo que están enteros,
mientras el Worker comprueba la huella. Hay que decidir con él qué devuelve entonces `getSound()`,
sin `SoundSet` en el worklet, y de dónde toman su sonido `preview()` y `previewSet()`. Android e
iOS preparan en un hilo del mismo proceso y no necesitan nada de esto.

---

## 16. Reglas que no son propiedades

Son restricciones del motor. Cualquier cambio tiene que cumplirlas (ENGINE §1, §5 y §12):

- **R1.** Las posiciones se calculan en enteros desde un índice. Nunca se acumulan, nunca salen de un reloj de pared y nunca son `Float`.
- **R2.** El bucle de render no reserva memoria, no bloquea y nunca espera: se ejecuta dentro del callback de la salida ([ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)).
- **R3.** Una configuración solo se publica cuando todo lo que referencia ya está cargado (ADR-0006, ENGINE §3).
- **R4.** Un cambio nuevo tiene que tener su punto de aplicación definido en la tabla de ENGINE §8 (ENGINE §12).
  Si mueve el tempo, el ritmo o la posición, escribe su marca (ENGINE §3).
- **R5.** Lo que solo se ve o se siente no es del motor (ADR-0021).
