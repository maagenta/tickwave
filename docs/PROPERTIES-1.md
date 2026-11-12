# Propiedades del motor de audio (PROPERTIES-1)

Lista de todas las propiedades que el motor de audio necesita para cumplir los requisitos
del proyecto `metronomy`. Es la referencia para diseñar `tickwave` hasta que cubra el motor
completo.

El motor solo hace sonido ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Lo que se ve
mientras suena (luces, contadores, tiempos, lo que falta de la cuenta atrás) lo calcula el render
de la app, aparte, y no está en esta lista. La regla para decidir dónde va algo es una pregunta:
**¿cambia lo que suena?** Si no, no es una propiedad del motor.

Fuentes leídas, todas en `../../docs/`:

- [ENGINE.md](../../docs/ENGINE.md): contrato del motor (§3 marcas, §4 aritmética, §5 render, §6 salida, §7 render visual, §8 cambios, §9 cuenta atrás, temporizador y tempo trainer, §10 ciclo de vida).
- [REQUIREMENTS.md](../../docs/REQUIREMENTS.md), [DOMAIN.md](../../docs/DOMAIN.md), [DATA-FORMAT.md](../../docs/DATA-FORMAT.md), [PREFERENCES.md](../../docs/PREFERENCES.md), [TESTING.md](../../docs/TESTING.md).
- [UI-SPEC.md](../../docs/UI/UI-SPEC.md) §3 (máquina de estados del transporte) y §4.2 (hojas del temporizador, tempo trainer y mezclador).
- Las ADR del motor: [0002](../../docs/adr/0002-sample-domain-scheduling.md), [0003](../../docs/adr/0003-integer-tick-grid.md), [0004](../../docs/adr/0004-unified-bar-schedule.md), [0006](../../docs/adr/0006-immutable-config-snapshots.md), [0008](../../docs/adr/0008-foreground-service-playback.md), [0021](../../docs/adr/0021-sound-only-engine.md).

---

## 0. Cómo leer este documento

**Dueño.** Cada propiedad tiene un dueño:

- **Librería**: `tickwave` (el motor). Es la parte que se puede probar sin dispositivo.
- **App**: preferencias y estado actual de la aplicación. El motor las recibe en un
  `PlaybackConfig` y no las guarda.
- **Sistema**: valores que da el dispositivo (frecuencia nativa, ráfaga).

El **render**, la parte de la app que dibuja, no es dueño de ninguna propiedad de esta lista.
Trabaja con lo que el motor deja en las marcas (§10) y con el frame que se oye, que da la salida.

**Aplica en.** Momento en que un cambio llega al sonido, según
[ENGINE.md §8](../../docs/ENGINE.md):

| Código | Significado |
|---|---|
| **Inmediato** | Al momento, sin esperar a nada. Solo para inicio, pausa y parada. |
| **Clic** | En el siguiente clic. Decisión tomada por el usuario para tempo y ritmo (ver §14, C1). |
| **Bloque** | En el siguiente bloque de audio, unos 10 ms (ENGINE §8). |
| **Compás** | En el siguiente compás (ENGINE §8). Ver los conflictos de §14. |
| **Inicio** | En el siguiente `play()`. |
| **Lectura** | Dato que se lee y no se ajusta. Del motor se leen las marcas (§10); de la salida, el frame que se oye. |

**En tickwave.** Si la propiedad es de la librería, tanto si ya existe como si no:

- **Sí**: va a estar en `tickwave`. Si la da otro (la app o la salida), `tickwave` la recibe y la usa.
- **No**: no va a estar en `tickwave`. Se dice de quién es (app, salida o render).
- **Pendiente**: falta decidirlo; se indica el conflicto de §14.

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
| `kTicksPerBeat` | Ticks por pulso; cada clic cae en un tick entero con 1–16 subdivisiones | 720720 (= mín. común múltiplo de 1…16) | ADR-0003, DOMAIN §4 | Sí | Sí (`src/Metronome.cpp`, privada) |
| Frecuencia máxima de muestreo | Tope que `framesForTicks` soporta sin desbordar; no hay constante con nombre | 192 000 Hz | ENGINE §4.2 (16× de margen en `Long`) | Sí | Sí (implícito en `framesForTicks`) |
| `Pattern::kMaxBeats` | Pulsos por compás | 1–16 | ME-1, DOMAIN §3 | Sí | Sí |
| `Pattern::kMaxSubdivisions` | Clics por pulso | 1–16 | ME-2, DOMAIN §3 | Sí | Sí |
| Ticks de un compás | Duración de un compás en ticks, implícita en el cálculo de clics | `kTicksPerBeat × pulsos`, máx. 11 531 520 | DOMAIN §4 | Sí | Sí (implícito) |
| `Metronome::kMinTempo` / `kMaxTempo` | Rango de tempo, en micro-BPM | 1 – 900 BPM | DOMAIN §3 (`Tempo.MIN`, `ABSOLUTE_MAX`), DATA-FORMAT §4.5 | Sí | Sí |
| `Pattern::kAccentBit` / `kBeatBit` / `kSubdivisionBit` | Bits de sonido de un clic: acento, pulso, subdivisión; sin repetir | 0 – 3 sonidos | DOMAIN §3, DATA-FORMAT §4.5 | Sí | Sí |
| `MAX_VOICES` | Voces simultáneas de la mezcla; en tickwave, `Metronome::kMaxVoices` | **16** | ENGINE §5 (`MAX_VOICES = 16`) | Sí | Parcial: usa 64 (ver C4) |

---

## 2. Lo que el motor recibe de la salida (dueño: sistema, a través de `AudioSink`)

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `sampleRate` | Frecuencia a la que el motor escribe; la da el dispositivo | Int, Hz | Frecuencia nativa del dispositivo (`PROPERTY_OUTPUT_SAMPLE_RATE`) | 44 100, 48 000, 96 000 (probados); hasta 192 000 | EN-2, ENGINE §6, TESTING L3 | Inicio | Sí: la recibe de la salida | Parcial: `ClickConfig.sampleRate`, por defecto 48 000 |
| `framesPerBlock` | Frames que `render` escribe de una vez | Int, frames | Múltiplo de la ráfaga del dispositivo | Ráfagas de 96–256 frames | ENGINE §5, §6 | Inicio | Sí: la recibe de la salida, que elige el tamaño | Sí: el argumento `frames` de `render`, de cualquier tamaño |

El motor escribe siempre un canal, mono (ENGINE §5). La salida (`:core:audio`) no es tickwave: pasa
esos frames a estéreo y los lleva al altavoz (ENGINE §6). Lo que es solo
suyo no está en esta lista, porque no cambia lo que suena:

- el búfer (`audioBufferProfile`), que se elige al arrancar y nunca cambia durante la
  reproducción, y la sugerencia de agrandarlo (`buffer_hint_shown`): ENGINE §6, PREFERENCES
  *Audio buffer*;
- los underruns, que la salida lee cada segundo (ENGINE §6, y §12 aquí);
- el frame que se oye (`presentedFrame`), que la salida calcula y el render usa (ENGINE §7).

El desfase de latencia (EN-5) y el tipo de salida que lo elige solo mueven lo que se ve: son del
render (ENGINE §7).

---

## 3. Tempo

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `tempo` | Tempo base de la sesión | Long, micro-BPM | 120 BPM (`120 000 000`) | 1 – 900 BPM (`1 000 000 … 900 000 000`) | TP-1, DOMAIN §3, DATA-FORMAT §4.5 | Clic | Sí | Sí (`setTempo`) |
| `tempoPercent` | Porcentaje del tempo que suena | Int, % | 100 | 10 – 200 (el 100 fijo) | TP-9, DOMAIN §6 | Clic | Sí | Sí (`setTempoPercent`) |
| `tempoAfterPercent` | Tempo que se calcula a partir del porcentaje del tiempo base definido | Long, micro-BPM | `tempo × tempoPercent / 100` | Acotado a 1 – 900 BPM, lo que el motor puede tocar. Puede pasar de `maxBpm`. Se recalcula con cada cambio de tempo (también los del speed trainer) o de porcentaje | DOMAIN §6, TP-9 | Clic | Sí | Sí (`tempoAfterPercent()`) |

Regla: el tempo cambia con **fase conservada**. Al cambiar, el clic siguiente sale a la nueva
distancia desde el último clic que sonó. Si esa posición ya pasó, suena en el momento actual
(ENGINE §8, EN-4). Hay test para ambos casos.

---

## 4. Ritmo: compás, pulsos y subdivisiones

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `pattern` | Ritmo de un compás: lista de pulsos con sus clics y sonidos | Lista de pulsos; cada pulso es un grupo de sonidos o una sublista de grupos | `[a, b, b, b]` | 1–16 pulsos; sublista de 1–16 clics; grupos de `a`, `b`, `c` sin repetir; `s` solo | ME-1, ME-2, ME-3, MO-3, DOMAIN §5 | Clic (decisión C1) | Sí | Sí (`Pattern`) |
| `beatsPerBar` | Pulsos por compás | Int | 4 | 1 – 16 | ME-1 | Derivado de `pattern` | Sí | Sí (`Pattern::beats`) |
| `clicksPerBeat` | Clics de cada pulso | Int | 1 | 1 – 16 | ME-2 | Por pulso (ADR-0019); Clicks/beat fija todos los pulsos | Sí | Sí (`Pattern::subdivisionsOf`) |
| `soundsOfClick` | Sonidos que suenan en un clic (acento, pulso, subdivisión) | Bits: acento, pulso, subdivisión (0 = silencio) | Según `pattern` | 0 – 3 sonidos a la vez | DOMAIN §3 y §5.2, MO-3 | Clic | Sí | Sí (`Pattern::soundsOf`) |
| `polyrhythmSpec` | Especificación A/B/C de una polirritmia; la app la convierte en `pattern` | A = pulsos por compás (1–16); B = clics por compás (1–16); C = opcional, nulo = dos voces | — | Clics por pulso = mcm(A, B, C) ÷ A, que tiene que ser ≤ 16 (DOMAIN §5.3) | MO-4, UI-SPEC §4.2 | Lo escribe la app; el motor recibe el `pattern` | No: es de la app (el motor solo recibe el `pattern`) | — |
| `clickGain[accent, beat, subdivision]` | Ganancia de cada tipo de sonido | Float, lineal | `1.0`, `0.7`, `0.45` (valores de tickwave; ningún documento los fija) | 0 – 1+ | DOMAIN §5 (campo `gain`), SN-3 | Inicio (va en `ClickConfig`, ADR-0018) | Sí | Sí (`ClickConfig.*Gain`) |

Regla: en `ADVANCED` y `STANDARD` el motor compila lo mismo (ADR-0004). Una pauta
estándar y su rejilla equivalente tienen que sonar igual.

---

## 5. Sonido

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `soundSet` (preferencia) | Set de sonidos elegido: uno incorporado o el sonido propio | Id de un set incorporado, o `custom` | `woodblock` | Ids de SN-1 | SN-1, PREFERENCES *Sound set* | Inicio (ADR-0018) | Sí: recibe el set elegido. Pendiente quién carga los WAV (C9) | No: solo hay síntesis, no sets WAV (C9) |
| `customAccentHz` | Frecuencia del clic de acento del sonido propio | Int, Hz | 2 000 | 200 – 4 000 | SN-2, DATA-FORMAT §3 | Inicio (C2) | Sí | Parcial: `accentHz` = 1 500 (ver C6); solo valida > 0 |
| `customBeatHz` | Frecuencia del clic de pulso del sonido propio | Int, Hz | 1 000 | 200 – 4 000 | SN-2 | Inicio (C2) | Sí | Parcial: `beatHz` = 1 000; solo valida > 0, no 200 – 4 000 |
| `customSubdivisionHz` | Frecuencia del clic de subdivisión del sonido propio | Int, Hz | 750 | 200 – 4 000 | SN-2 | Inicio (C2) | Sí | Parcial: `subdivisionHz` = 750; solo valida > 0, no 200 – 4 000 |
| `customLengthMs` | Duración de los tres clics del sonido propio | Int, ms | 30 | 5 – 200 (compartida por los tres) | SN-2, DATA-FORMAT §3 | Inicio (C2) | Sí | Parcial: `lengthMs` = 30; solo valida > 0, no 5 – 200 |
| `attackMs` | Subida inicial del clic, para que el primer pulso suene íntegro | Float, ms | 1 (propio de tickwave) | ≥ 0 | EN-6 (primer clic íntegro) | Inicio | Sí | Sí (`attackMs`); no está en la documentación |
| `masterVolume` | Volumen maestro de la salida | Int, % | 100 | 0 – 150 | SN-4, DOMAIN §6, UI-SPEC §4.2 | Bloque | Sí (ganancia maestra, ENGINE §5) | No (ver C8) |
| `mixerFader[accent, beat, subdivision]` | Mezcla de cada tipo de sonido | Int, %, por sonido | **No definido** | 0 – 100 | SN-3, UI-SPEC §4.2 | Bloque | Sí | No (ver C8) |
| `limiter` | Limitador suave: la salida nunca pasa de ±1,0 | Tope de salida, 1.0 | — | La salida nunca pasa de ±1,0 | ENGINE §5, TESTING L1 (150 % sin pasarse) | Bloque | Sí | No (ver C5) |
| `sampleConversion` | Remuestreo de los WAV a la frecuencia del dispositivo, al cargar | Remuestreo a la frecuencia del dispositivo | — | 44,1 o 48 kHz, una vez al cargar | ENGINE §5 | Inicio (carga) | Pendiente (C9): depende de quién carga los WAV | No (no hay sets WAV) |

---

## 6. Voces y mezcla

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `maxVoices` | Clics que suenan a la vez como máximo | Int | 16 | Fijo (`MAX_VOICES`) | ENGINE §5, TESTING L1 | Inicio | Sí | Parcial: 64 (ver C4) |
| `voiceStealingPolicy` | Qué voz se sacrifica al llenarse; nunca un acento | Política al llenarse | Descarta la voz más antigua | Nunca debe perderse el acento | ENGINE §5, TESTING L1 ("no drop a downbeat") | Clic | Sí | Parcial: descarta la más antigua, sin prioridad (C4) |
| `clickLength` | Longitud de un clic en frames, derivada | Frames | `lengthMs × sampleRate` | Derivado | ENGINE §5 | — | Sí | Sí |
| `sumOfSimultaneousSounds` | Suma de los sonidos que coinciden en un clic; puede pasar de 1,0 | Suma sin límite | — | Puede pasar de 1,0; la salida la limita | DOMAIN §5.2, TESTING L1 | Bloque | Sí | Sí (suma sin límite; falta el limitador) |

---

## 7. Transporte y ciclo de vida

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `state` | Estado del motor | Enum `Playing` / `Paused` / `Ended`, en cada marca (§10) | Parado hasta `play()` | Lo cambian `play`, `pause`, `resume`, `stop` y el fin del temporizador | TM-6, ENGINE §3, §10, ADR-0021 | Inmediato | Sí | Parcial: `isRunning` e `isPaused`; faltan las marcas |
| `pause` / `resume` | Acciones que congelan la posición y la reanudan desde ahí | Acción | — | — | EN-7, TM-6 | Inmediato; la pausa no hace avanzar el temporizador | Sí | Sí (`pause`, `resume`): la posición no avanza en pausa. El temporizador no existe todavía |
| `countIn` | Cuenta atrás antes del compás 1: si suena, en compases o en pulsos, y cuántos | `{ enabled, tipo: BARS \| BEATS, n }` | Apagado, `BARS`, 1 | `n`: 1 – 99 | TM-5, ENGINE §9, UI-SPEC §4.2, DOMAIN §6 | Inicio | Sí | Sí (`setCountIn`) |

Reglas (ENGINE §9, §10):

- La cuenta atrás no es un estado del motor: son los pulsos antes del compás 1. Mientras suena, la
  posición está por debajo de cero, el temporizador no corre y los frames tocados no cuentan.
- Apagar `countIn` conserva su unidad y su longitud: el motor solo lo tiene en cuenta si `enabled` es verdadero.
- Sonido de `countIn`: con `BARS`, acento en el primer pulso de cada compás y pulso en el resto; con `BEATS`, pulso en todos (ENGINE §9).
- En pausa no avanzan la posición, el temporizador ni los frames tocados. `resume()` sigue desde
  ahí, sin cuenta atrás.
- Cada `play()` empieza desde cero: posición, temporizador y frames tocados.
- Al llegar al temporizador, el motor termina y escribe una marca `Ended` en ese frame.

Los estados de la pantalla (`IDLE`, `COUNT_IN`, `PLAYING`, `PAUSED`, UI-SPEC §3), lo que falta de
la cuenta atrás y lo que se conserva al parar (`keepCountersAfterStop`) los calcula el render con
las marcas (ENGINE §7).

---

## 8. Tiempo medido: temporizador y frames tocados

Todo se mide en **frames**, nunca con un reloj de pared (ENGINE §9, ADR-0002).

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `timer` | Temporizador: si está armado, en compases o en segundos, y cuántos | `{ enabled, tipo: BARS \| TIME, bars, seconds }` | Apagado, `BARS`, 16, 0 | `bars`: 1 – 9999; `seconds`: 0 – 5999 (99:59); 0 = sin tiempo | TM-1, TM-2, ENGINE §9, DOMAIN §6 | Inicio: se convierte a un frame absoluto | Sí | No |
| `timerExpiryFrame` | Frame absoluto en el que el temporizador termina el sonido | Long, frames | — (derivado) | — | TM-1, TM-2, TESTING §2.4 | Inicio | Sí | No |
| `playedFrames` | Frames realmente tocados desde el compás 1, sin pausas ni cuenta atrás | Long, frames | 0 | Desde el primer frame del compás 1, sin cuenta atrás ni pausas. Va en cada marca (§10) | TM-4, ENGINE §9 | Lectura | Sí | No |

Reglas (ENGINE §9, TESTING §2.4):

- Los frames tocados empiezan en el primer pulso del compás 1 y no avanzan en pausa.
- La cuenta atrás no entra en los frames tocados.
- Un temporizador de N segundos termina exactamente en el frame de N segundos.
- Pausar justo en un pulso no hace avanzar el temporizador.
- El temporizador solo se arma si `enabled` es verdadero y, con `TIME`, si `seconds` es mayor que 0. Apagarlo conserva sus valores.

Los contadores (TM-8), el tiempo transcurrido (TM-4), los tiempos del modo en vivo (TM-7), el
reinicio del contador de compases y lo que se conserva al parar (TM-9) son del render: los hace con
`playedFrames` y la posición de las marcas (ENGINE §7). Sus preferencias no están aquí. Con
ADR-0020, todavía propuesta, cada marca lleva además `runPlayedFrames`, para el tiempo de la
setlist.

---

## 9. Tempo trainer

El tempo trainer es el conjunto del speed trainer, que hace crecer o decrecer el tempo, y de Mute bars/beats, que silencia clics. Cada uno tiene su interruptor; apagarlo conserva sus valores.

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `speedTrainerEnabled` | Interruptor del speed trainer | Bool | `false` | — | ST-5 | Inicio | Sí | No |
| `maximumTempoOn`, `maximumBpm`, `stepBpm` | Tope propio del trainer y tamaño del paso en BPM | Bool, Int BPM, Int BPM | `maximumTempoOn` `false`; `maximumBpm` y `stepBpm` **No definidos** | `maximumBpm` y `stepBpm` dentro de `[1, maxBpm]`; escritos en campos de texto. Apagado `maximumTempoOn`, el máximo es la preferencia Max BPM y `maximumBpm` conserva su valor. El inicio es el tempo actual | ST-3, UI-SPEC §4.2 | Clic | Sí | No |
| `trigger` | Cuándo cambia el tempo: cada N compases o cada N segundos | `EveryBars(n)` o `EverySeconds(n)` | — | `EverySeconds` debe funcionar con compases de menos de 1 s | ST-1, ST-2, ENGINE §9 | Clic: se evalúa en cada pulso | Sí | No |
| `shape` | Dirección del cambio: subir, bajar o subir y bajar | `UP`, `DOWN`, `UP_THEN_DOWN` | `UP` | — | ST-4 | Clic | Sí | No |
| `muteEnabled` | Interruptor de Mute bars/beats | Bool | `false` | — | ST-5, ST-7 a ST-9 | Compás o pulso | Sí | No |
| `regularBars` | Silencia M compases de cada N tocados | Activo; tocar N compases y silenciar M | Apagado; 3 y 1 | **No definido** | ST-7 | Compás | Sí | No |
| `randomBars` | Silencia compases al azar con un porcentaje que puede crecer | Activo; porcentaje; `increaseOver` | Apagado; 20 %; Off | Porcentaje **no definido**; `increaseOver`: Off, 30 s, 1 m, 2 m, 5 m | ST-8 | Compás | Sí | No |
| `randomBeats` | Silencia pulsos al azar con un porcentaje que puede crecer | Activo; porcentaje; `increaseOver` | Apagado; 20 %; Off | Como `randomBars` | ST-9 | Pulso | Sí | No |

Reglas de Mute bars/beats: los tres modos se combinan y un clic calla si cualquiera lo silencia; un pulso silenciado calla también sus subdivisiones; `increaseOver` sube el porcentaje desde 0 % en ese tiempo tocado; solo se calla el sonido: la posición, el temporizador y el speed trainer siguen, y con ellos las luces y los contadores del render; el destello y la vibración callan con el sonido (campo `muted` de las marcas, §10); la cuenta previa nunca se silencia (ENGINE §9).

Reglas del speed trainer: respeta los límites, da pasos de 1 BPM hasta 900 BPM, y `UP_THEN_DOWN`
sube hasta el máximo y baja hasta el mínimo (ENGINE §9, TESTING §2.4).

---

## 10. Marcas: lo que el motor dice de su sonido

Es lo único que el motor publica mientras suena (ENGINE §3,
[ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Una marca dice: *desde este frame, suena
esto*. Se escribe cada vez que eso cambia, en el frame donde el cambio entra en vigor: al empezar,
al llegar al compás 1 tras la cuenta atrás, al cambiar el tempo o el ritmo, cuando Mute
bars/beats empieza o deja de callar, en una pausa, al reanudar y al terminar.

| Campo | Tipo | Qué dice | Para qué la usa el render | En tickwave | Implementado |
|---|---|---|---|---|---|
| `frame` | Long, frames | Primer frame en el que vale. Se cuentan desde `play()`, todos, también los de la pausa: es la cuenta que la salida devuelve como oída | Elegir la marca que vale para el frame que se oye | Sí | No |
| `state` | `Playing` / `Paused` / `Ended` | Si la posición avanza (§7) | El estado de la pantalla (UI-SPEC §3) | Sí | No |
| `microBpm` | Long, micro-BPM | Tempo desde ese frame | Avanzar la posición; la lectura de BPM mientras el speed trainer la mueve | Sí | No |
| `pattern` | `Pattern` | Ritmo desde ese frame | Luces, rejilla, destello, vibración | Sí | No |
| `tick` | Long, ticks | Posición en ese frame, desde el primer pulso del compás 1; negativa durante la cuenta atrás | Todo lo que se mueve; lo que falta de la cuenta atrás (TM-5) | Sí | No |
| `bar`, `barTick` | Long | El compás `bar` (0 es el compás 1) empieza en el tick `barTick` | Bar y Beat (TM-8) | Sí | No |
| `countInBar` | Int | Pulsos entre dos acentos de la cuenta atrás; 0 si no hay | La cuenta atrás en compases: 4.4 … 1.1 (TM-5) | Sí | No |
| `playedFrames` | Long, frames | Frames tocados hasta ese frame (§8) | El tiempo transcurrido y lo que se conserva al parar (TM-4, TM-9) | Sí | No |
| `muted` | Bool | Si Mute bars/beats calla el compás o el pulso que empieza en ese frame (§9) | No dar destello ni vibración en lo que no suena | Sí | No |

Reglas:

- La posición de una marca es absoluta, nunca un paso desde la anterior. Perder una marca solo
  equivoca al lector hasta la siguiente.
- El hilo de audio las escribe en un anillo fijo, sin reservar memoria ni esperar a un bloqueo.
  Se leen enteras, desde cualquier hilo.
- Nada para la pantalla: ni contadores, ni tiempos con formato, ni lo que falta de la cuenta
  atrás, ni el estado de un botón.

Lo visual y la háptica no son del motor: el desfase de latencia (EN-5), el límite de animación
(VI-3), el destello (VI-4) y la vibración (SN-8). El render los calcula con las marcas y el frame
que se oye (ENGINE §7). Sus preferencias están en PREFERENCES y en DATA-FORMAT §3.

---

## 11. Controles externos (la app)

La notificación, los pedales, las teclas, MIDI y la orientación son de la app y no cambian lo que
suena. Sus preferencias están en PREFERENCES §4 a §6 y en DATA-FORMAT §3.

Al motor llegan sus acciones, que la app convierte en llamadas: `PLAY_STOP` en `play()` o
`stop()`; `TEMPO_UP_1`, `TEMPO_UP_5`, `TEMPO_DOWN_1` y `TEMPO_DOWN_5` en un tempo nuevo;
`TAP_TEMPO` en un tempo nuevo y, mientras suena, en `tapRealign` (§3); `MUTE` en el silencio (§4);
y `PREVIOUS_ITEM` / `NEXT_ITEM`, en modo en vivo, en un cambio de preset (ADR-0020, propuesta). El
motor no sabe de dónde vienen (PREFERENCES §5).

---

## 12. Diagnóstico

Ninguna propiedad del motor. Los underruns son de la salida: los lee cada segundo y, si suben de
forma sostenida, la app sugiere **una vez** un búfer mayor. Nunca cambia el búfer sola (ENGINE §6,
PREFERENCES *Audio buffer*). Cuándo un aumento cuenta como sostenido sigue sin definir (ENGINE §6).

---

## 13. Trazabilidad: requisitos del motor y propiedades que los cumplen

| Requisito | Propiedades | En tickwave | Implementado |
|---|---|---|---|
| EN-1 Escalonamiento exacto, sin deriva | `TICKS_PER_BEAT`, `framesForTicks`, `tempo` | Sí | Sí |
| EN-2 Latencia baja en la salida | `sampleRate`: el motor escribe a la frecuencia nativa. El búfer es de la salida (§2) | Solo `sampleRate`; el búfer y la latencia son de la salida | Parcial: `sampleRate` llega en `ClickConfig`, no de la salida, que no existe |
| EN-3 Motor en C++, sin asignaciones en el bucle | Reglas de `render` (en tickwave, sin reserva) | Sí | Parcial: motor en C++17 (ADR-0016) y `render` sin reserva, pero no hay test de asignaciones (TESTING §3) |
| EN-4 Cambios en vivo sin parar ni perder fase (sin el sonido) | `tempo`, `pattern` (C1); el sonido en el siguiente start (ADR-0018) | Sí | Sí: tempo y ritmo |
| EN-6 Primer pulso íntegro | `attackMs`, arranque al primer frame | Sí | Sí |
| EN-7 Pausa sin doble disparo | `pause`, `timerExpiryFrame` | Sí | Parcial: la pausa no pierde ni repite clics; falta el temporizador |
| TP-1 Rango de tempo | `tempo`, `maxBpm` | Sí: el rango 1–900. `maxBpm` es de la app | Sí |
| TP-6 a TP-8 Tap tempo | `tapTempoWindow`, `tapRealign` | Pendiente: ya no están en §3 | No (C8) |
| TP-9 Porcentajes | `tempoPercent`, `tempoAfterPercent`. Los valores de los botones (TP-10) son de la interfaz | Sí: el porcentaje. Los botones son de la app | Sí |
| ME-1 y ME-2 Pulsos y subdivisiones | `beatsPerBar`, `clicksPerBeat`, `pattern` | Sí | Sí (ADR-0019) |
| ME-3 Modelo sin compás fijo | `tempo` y `pattern` sin ninguna suposición de figura | Sí | Sí |
| ME-5 Acento por pulso | `beatAccentState`, `pattern` | Sí | Parcial: con `a`, `b` y `s` en el `pattern` |
| ME-6 Compás solo audible con acentos | Regla del `pattern` | Sí | Sí |
| MO-3 Rejilla avanzada | `soundsOfClick`, `pattern` | Sí | Sí (ADR-0019) |
| MO-4 Generador de polirritmias | `polyrhythmSpec` (en la app) | No: es de la app | — |
| Lo que se ve: VI-1 a VI-4, EN-5, TM-3, TM-8, TM-9, y en pantalla TM-4 y TM-5 | Las marcas (§10). Lo demás es del render | Solo las marcas; lo demás es del render | No |
| VI-5 Modo silencioso | `muted`: silencio, sin dejar de escribir frames, para que el render tenga qué seguir | Sí | No |
| SN-1 Sets de sonido | `soundSet` | Sí; pendiente quién carga los WAV (C9) | No (C9) |
| SN-2 Sonido propio | `customAccentHz`, `customBeatHz`, `customSubdivisionHz`, `customLengthMs` | Sí | Parcial (C6; sin los rangos de SN-2) |
| SN-3 Mezclador por tipo de clic | `mixerFader` | Sí | No (C8) |
| SN-4 Volumen maestro hasta 150 % | `masterVolume`, `limiter` | Sí | No (C5, C8) |
| SN-5 Silencio | `muted` | Sí | No |
| ST-1 a ST-4 Speed trainer | `speedTrainerEnabled`, `maximumTempoOn`, `maximumBpm`, `stepBpm`, `trigger`, `shape` | Sí | No |
| ST-7 a ST-9 Mute bars/beats | `muteEnabled`, `regularBars`, `randomBars`, `randomBeats` | Sí | No |
| TM-1 y TM-2 Temporizador | `timer`, `timerExpiryFrame` | Sí | No |
| TM-4 Tiempo transcurrido | `playedFrames` (§8) | Sí: `playedFrames`. Lo que se ve es del render | No |
| TM-5 Cuenta atrás | `countIn` | Sí: los clics. Lo que se ve es del render | Sí |
| TM-6 Pausa | `pause` | Sí | Sí |
| NF-1 Exactitud de 30 min a 1, 60, 300 y 900 BPM | `TICKS_PER_BEAT`, `framesForTicks` | Sí | Sí (probado para un millón de pulsos a 137 BPM) |
| NF-4 Estabilidad en casos frágiles (1 pulso, números extremos) | Validación de rangos | Sí | Parcial |

---

## 14. Conflictos y decisiones pendientes

Estas son las diferencias entre la documentación y lo que está implementado en tickwave, o
huecos que hay que decidir antes de implementar.

**C1. Momento del cambio de tempo y de patrón. Resuelto (2026-11-05): siguiente clic.**
ENGINE §8 dice que `beatsPerBar`, `clicksPerBeat` y el patrón cambian en el **siguiente
compás**. Tú pediste el **siguiente clic**, y así está implementado. Según
[docs/adr/README.md](../../docs/adr/README.md), un cambio de decisión se registra con una ADR
nueva que sustituye a la anterior. Hecho: [ADR-0017](../../docs/adr/0017-rhythm-changes-at-next-click.md) sustituye la regla de ENGINE §8 para el ritmo.

**C2. Momento del cambio de sonido. Resuelto (2026-11-05): siguiente start, [ADR-0018](../../docs/adr/0018-sound-changes-at-next-start.md). EN-4 enmendado: solo BPM, compás y subdivisión cambian en caliente.**
ENGINE §8 y PREFERENCES dicen que cambiar el sonido (set o sonido propio) se aplica en el
**siguiente bloque**, y que los clics que suenan terminan con el sonido anterior. En tickwave se
aplica en el **siguiente `play()`**. Un cambio en el bloque habría exigido publicar un
`ClickLibrary` nuevo sin bloquear el audio (ADR-0006).

**C3. Subdivisiones variables por pulso. Resuelto (2026-11-05): flexible, [ADR-0019](../../docs/adr/0019-flexible-beat-cells.md).**
Cada pulso puede tener cualquier número de clics (1–16), y cada clic cualquier combinación de sonidos, en cualquier posición. Clicks/beat fija todos los pulsos a la vez. El motor ya lo hacía así; el cambio afecta a la documentación. Los clics nuevos suenan como subdivisión. Silenciar un pulso silencia también todos sus clics.
Antes, DOMAIN y DATA-FORMAT exigían una rejilla rectangular. Ahora lo describen como se ha decidido.

**C4. Número de voces y robo de voces.**
ENGINE §5 fija `MAX_VOICES = 16` con robo de la voz más antigua. TESTING §3 exige que el robo
**no pierda un acento** con los tres sonidos en cada celda a 16 clics por pulso. tickwave usa
64 voces y descarta la más antigua, sin prioridad. Hay que fijar 16 y dar prioridad al acento.

**C5. Limitador de salida.**
ENGINE §5 (`finish`: ganancia maestra y limitador suave) y TESTING §3 (150 % no pasa de
±1,0) lo exigen. tickwave suma sin límite.

**C6. Acento por defecto.**
DATA-FORMAT fija `custom_accent_hz` en 2 000 Hz. tickwave usa 1 500 Hz. Hay que alinearlos.

**C7. Clics de cuenta atrás. Resuelto (2026-11-05): no siguen el patrón de la sesión.**
En compases, el primer pulso de cada compás usa el acento y el resto el pulso. En pulsos, todos
usan el pulso (ENGINE §9). Sigue sin definir si el silencio global (`muted`) y el mezclador los
afectan.

**C8. Valores que la documentación no define.**
Hay que decidirlos antes de implementar:

- Ventana y rechazo de valores extremos del tap tempo (TP-6, TESTING §2.4).
- Valor por defecto de los faders del mezclador (SN-3). El rango ya está: 0 – 100 %.
- Valores mínimos y máximos del speed trainer y límites de Mute bars/beats (`maximumBpm`, `stepBpm`).

Dos valores sin definir ya no son del motor: el umbral de underruns, de la salida (ENGINE §6), y la
duración de los pulsos de vibración, del render (PREFERENCES §8).

**C9. Sets de sonido WAV.**
ENGINE §5 y SN-1 piden tres WAV por set, generados por un script del repositorio. tickwave solo
sintetiza. Hay que decidir si la librería carga WAV o si la app los pasa ya decodificados.

**C10. Partes del motor que tickwave no tiene todavía.**
Temporizador, tempo trainer, frames tocados, marcas, volumen maestro, mezclador, silencio y
limitador. Cada una está marcada como **Sí** en *En tickwave* y **No** en *Implementado*. La cuenta atrás ya suena; lo
que se ve de ella es del render. La salida a dispositivo no es de tickwave: es `:core:audio`
(ADR-0005, ADR-0021).

**C11. Lenguaje del motor. Resuelto (2026-11-05, ADR-0016).**
El motor es una biblioteca C++17. ADR-0016 sustituye a ADR-0001 (Kotlin). REQUIREMENTS EN-3, ENGINE.md,
TESTING.md, DOMAIN.md, README.md y las ADR 0005, 0006 y 0013 se han actualizado en consecuencia.

**C12. Backend de salida en Android.**
ADR-0016 fija el motor en C++, pero no decide cómo llega el audio al altavoz desde C++: AudioTrack vía
JNI, o AAudio/Oboe. ADR-0001 descartó Oboe por latencia, y el MVP de REQUIREMENTS dice «native Oboe
engine».

**C13. Forma del motor: BarSchedule o Pattern.**
DOMAIN §5 y ADR-0004 dicen que el motor solo entiende un `BarSchedule` compilado fuera del hilo de audio.
tickwave lee el `Pattern` directamente y calcula el siguiente clic. Hay que decidir cuál de las dos formas
es la del motor.

**C14. Liberación de las instantáneas de configuración.**
ADR-0006 y ENGINE §3 usan una referencia atómica a una instantánea inmutable. El hilo de audio no puede
liberar la instantánea anterior, así que hay que decidir cómo se libera (cola de retirada, doble buffer u
otro mecanismo).

**C15. Marcas ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)).**
Los campos de §10 son los que el render necesita hoy. Quedan abiertos el tamaño del anillo; si
tickwave da también la conversión de una marca y un frame a una posición, probada contra `render`
en el host. Decidido (2026-11-11): el destello y la vibración callan con Mute bars/beats, así que
la marca lleva `muted`, porque los compases y pulsos al azar se sortean dentro de tickwave.

---

## 15. Reglas que no son propiedades

Son restricciones del motor. Cualquier cambio tiene que cumplirlas (ENGINE §1, §5 y §12):

- **R1.** Las posiciones se calculan en enteros desde un índice. Nunca se acumulan, nunca salen de un reloj de pared y nunca son `Float`.
- **R2.** El bucle de render no reserva memoria, no bloquea y solo espera en la escritura del sink.
- Una configuración solo se publica cuando todo lo que referencia ya está cargado (ADR-0006, ENGINE §3).
- Un cambio nuevo tiene que tener su punto de aplicación definido en la tabla de ENGINE §8 (ENGINE §12).
  Si mueve el tempo, el ritmo o la posición, escribe su marca (ENGINE §3).
- Lo que solo se ve o se siente no es del motor (ADR-0021).
