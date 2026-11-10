# Propiedades del motor de audio (PROPERTIES-1)

Lista de todas las propiedades que el motor de audio necesita para cumplir los requisitos
del proyecto `metronomy`. Es la referencia para diseñar `tickwave` hasta que cubra el motor
completo.

Fuentes leídas, todas en `../../docs/`:

- [ENGINE.md](../../docs/ENGINE.md): contrato del motor (§4 aritmética, §5 render, §6 salida, §7 visuales, §8 cambios, §9 cuenta atrás, temporizador y tempo trainer, §10 ciclo de vida).
- [REQUIREMENTS.md](../../docs/REQUIREMENTS.md), [DOMAIN.md](../../docs/DOMAIN.md), [DATA-FORMAT.md](../../docs/DATA-FORMAT.md), [PREFERENCES.md](../../docs/PREFERENCES.md), [TESTING.md](../../docs/TESTING.md).
- [UI-SPEC.md](../../docs/UI/UI-SPEC.md) §3 (máquina de estados del transporte) y §4.2 (hojas del temporizador, tempo trainer y mezclador).
- Las ADR del motor: [0002](../../docs/adr/0002-sample-domain-scheduling.md), [0003](../../docs/adr/0003-integer-tick-grid.md), [0004](../../docs/adr/0004-unified-bar-schedule.md), [0006](../../docs/adr/0006-immutable-config-snapshots.md), [0008](../../docs/adr/0008-foreground-service-playback.md).

---

## 0. Cómo leer este documento

**Dueño.** Cada propiedad tiene un dueño:

- **Librería**: `tickwave` (el motor). Es la parte que se puede probar sin dispositivo.
- **App**: preferencias y estado actual de la aplicación. El motor las recibe en un
  `PlaybackConfig` y no las guarda.
- **Sistema**: valores que da el dispositivo (frecuencia nativa, ráfaga, salida activa).

**Aplica en.** Momento en que un cambio llega al sonido, según
[ENGINE.md §8](../../docs/ENGINE.md):

| Código | Significado |
|---|---|
| **Inmediato** | Al momento, sin esperar a nada. Solo para inicio, pausa y parada. |
| **Clic** | En el siguiente clic. Decisión tomada por el usuario para tempo y ritmo (ver §14, C1). |
| **Bloque** | En el siguiente bloque de audio, unos 10 ms (ENGINE §8). |
| **Compás** | En el siguiente compás (ENGINE §8). Ver los conflictos de §14. |
| **Inicio** | En el siguiente `play()`. |
| **Lectura** | Valor que el motor expone y la UI consulta. No se ajusta. |

**En tickwave.** Estado de la propiedad en la librería actual:

- **Sí**: existe y coincide con la documentación.
- **Parcial**: existe, pero con otro alcance, otro valor por defecto o otro límite.
- **No**: no existe todavía.

**Unidades.** Posiciones en *ticks* (enteros, `720 720` por pulso) y *frames* (muestras, `Long`).
El tempo, en micro-BPM (`BPM × 1 000 000`, `Long`). Las ganancias, lineales (`0..1+`). Los
tiempos, en milisegundos. En el motor no hay `Float` para posiciones (ENGINE §12).

---

## 1. Constantes del motor (no ajustables)

Son fijas. El motor depende de ellas, y cambiarlas cambia el formato.

| Constante | Valor | Origen | En tickwave |
|---|---|---|---|
| `TICKS_PER_BEAT` | 720 720 (= mín. común múltiplo de 1…16) | ADR-0003, DOMAIN §4 | Sí |
| Frecuencia máxima de muestreo | 192 000 Hz | ENGINE §4.2 (16× de margen en `Long`) | Sí (en `framesForTicks`) |
| Pulsos por compás | 1–16 | ME-1, DOMAIN §3 | Sí |
| Clics por pulso | 1–16 | ME-2, DOMAIN §3 | Sí |
| Ticks de un compás | `720 720 × pulsos`, máx. 11 531 520 | DOMAIN §4 | Sí (implícito) |
| Tempo | 1 – 900 BPM | DOMAIN §3 (`Tempo.MIN`, `ABSOLUTE_MAX`), DATA-FORMAT §4.5 | Sí |
| Sonidos por clic | 0 – 3 (acento, pulso, subdivisión), sin repetir | DOMAIN §3, DATA-FORMAT §4.5 | Sí |
| Voces simultáneas | **16** | ENGINE §5 (`MAX_VOICES = 16`) | No: usa 64 (ver C4) |
| Lectura de underruns | cada 1 s | ENGINE §6 | No |

---

## 2. Salida de audio (dueño: sistema, a través de `AudioSink`)

| Propiedad | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `sampleRate` | Int, Hz | Frecuencia nativa del dispositivo (`PROPERTY_OUTPUT_SAMPLE_RATE`) | 44 100, 48 000, 96 000 (probados); hasta 192 000 | EN-2, ENGINE §6, TESTING L3 | Inicio | Parcial: `ClickConfig.sampleRate`, por defecto 48 000 |
| `channelCount` | Int | 2 (estéreo) | 1 interno, 2 en la salida | ENGINE §2, §6 | Inicio | No |
| `framesPerBlock` | Int, frames | Múltiplo de la ráfaga del dispositivo | Ráfagas de 96–256 frames | ENGINE §5, §6 | Inicio | No (`render` recibe el tamaño del bloque) |
| `audioBufferProfile` | Enum | `BALANCED` | `LOW_LATENCY` (4 ráfagas, ~15–20 ms), `BALANCED` (8, ~30–40 ms), `STABLE` (16, ~60–80 ms) | EN-2, ENGINE §6, PREFERENCES *Audio buffer* | Inicio | No |
| `latencyOffset[speaker, wired, bluetooth]` | Int, ms | 0 cada una | −200 … +500 | EN-5, PREFERENCES *Latency offset* | Inmediato (solo visuales) | No |
| `outputType` | Enum | Según la salida activa | `SPEAKER`, `WIRED` (incluye USB, HDMI, dock), `BLUETOOTH` | EN-5, PREFERENCES | Cambio de salida | No |
| `bufferHintShown` | Bool (interno) | `false` | — | ENGINE §6, PREFERENCES §7 | Lectura/escritura al sugerir | No |
| `underrunCount` | Int (lectura) | — | — | ENGINE §6, TESTING L3 | Lectura | No |
| `presentedFrame` / `timestamp` | Long (lectura) | — | — | ENGINE §7 | Lectura | No |

Regla: el búfer se elige **al arrancar**. Nunca cambia durante la reproducción (ENGINE §6, PREFERENCES).

---

## 3. Tempo

| Propiedad | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `tempo` | Long, micro-BPM | 120 BPM (`120 000 000`) | 1 – 900 BPM (`1 000 000 … 900 000 000`) | TP-1, DOMAIN §3, DATA-FORMAT §4.5 | Clic | Sí (`setMicroBpm`, `setBpm`) |
| `maxBpm` (preferencia) | Int, BPM | 300 | 300 – 900, paso 10 | TP-1, PREFERENCES *Maximum BPM* | Inmediato: baja el tempo si queda por encima | No: la librería acepta hasta 900; el tope de la app es aparte |
| `tempoPercent` | Int, % | 100 | 10 – 200 (el 100 fijo) | TP-9, DOMAIN §6 | Clic | No |
| `tempoPercentValues` (preferencia) | Int × 4 | 50, 75, 85, 95 | Cada uno 10–200, distintos, nunca 100 | TP-9, TP-10, DATA-FORMAT §3 | Inmediato si el botón activo cambia | No |
| `effectiveMicroBpm` | Long, micro-BPM | `tempo × tempoPercent / 100` | Acotado a `[1 BPM, maxBpm]` | DOMAIN §6, TP-9 | Clic | No |
| `startOnTapTempo` (preferencia) | Bool | `true` | — | TP-7, PREFERENCES | Inicio | No |
| `tapTempoWindow` | Número de toques y ventana de tiempo | **No definido** | — | TP-6, TESTING §2.4 | — | No (ver C8) |
| `tapRealign` | Acción: fija la fase al toque | — | — | TP-8 | Clic | No |

Regla: el tempo cambia con **fase conservada**. Al cambiar, el clic siguiente sale a la nueva
distancia desde el último clic que sonó. Si esa posición ya pasó, suena en el momento actual
(ENGINE §8, EN-4). Hay test para ambos casos.

---

## 4. Ritmo: compás, pulsos y subdivisiones

| Propiedad | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `pattern` | Lista de pulsos; cada pulso es un grupo de sonidos o una sublista de grupos | `[a, b, b, b]` | 1–16 pulsos; sublista de 1–16 clics; grupos de `a`, `b`, `c` sin repetir; `s` solo | ME-1, ME-2, ME-3, MO-3, DOMAIN §5 | Clic (decisión C1) | Sí (`Pattern`) |
| `beatsPerBar` | Int | 4 | 1 – 16 | ME-1 | Derivado de `pattern` | Sí (`Pattern::beats`) |
| `clicksPerBeat` | Int | 1 | 1 – 16 | ME-2 | Por pulso (ADR-0019); Clicks/beat fija todos los pulsos | Sí |
| `soundsOfClick` | Bits: acento, pulso, subdivisión (0 = silencio) | Según `pattern` | 0 – 3 sonidos a la vez | DOMAIN §3 y §5.2, MO-3 | Clic | Sí (`Pattern::soundsOf`) |
| `beatAccentState` | Enum `ACCENT` / `NORMAL` / `MUTED` por pulso | `NORMAL`; el pulso 1 es `ACCENT` en una nueva pauta | — | ME-5, DOMAIN §3 | Compás (ENGINE §8) | Parcial: se expresa con `a`, `b` y `s`; no hay estado explícito |
| `mode` | Enum `STANDARD` / `ADVANCED` | `STANDARD` | — | MO-1, ADR-0004 | Compás | No necesario en el motor: el motor solo ve el `pattern` (ADR-0004) |
| `polyrhythmSpec` | A = pulsos por compás (1–16); B = clics por compás (1–16); C = opcional, nulo = dos voces | — | Clics por pulso = mcm(A, B, C) ÷ A, que tiene que ser ≤ 16 (DOMAIN §5.3) | MO-4, UI-SPEC §4.2 | Lo escribe la app; el motor recibe el `pattern` | No (generador fuera del motor) |
| `clickGain[accent, beat, subdivision]` | Float, lineal | `1.0`, `0.7`, `0.45` (valores de tickwave; ningún documento los fija) | 0 – 1+ | DOMAIN §5 (campo `gain`), SN-3 | Bloque | Sí (`ClickConfig.*Gain`) |
| `muted` (silencio global) | Bool | `false` | — | SN-5, VI-5 | Bloque | No |

Regla: en `ADVANCED` y `STANDARD` el motor compila lo mismo (ADR-0004). Una pauta
estándar y su rejilla equivalente tienen que sonar igual.

---

## 5. Sonido

| Propiedad | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `soundSet` (preferencia) | Id de un set incorporado, o `custom` | `woodblock` | Ids de SN-1 | SN-1, PREFERENCES *Sound set* | Inicio (ADR-0018) | No: solo hay síntesis, no sets WAV (C9) |
| `customAccentHz` | Int, Hz | 2 000 | 200 – 4 000 | SN-2, DATA-FORMAT §3 | Inicio (C2) | Parcial: `accentHz` = 1 500 (ver C6) |
| `customBeatHz` | Int, Hz | 1 000 | 200 – 4 000 | SN-2 | Inicio (C2) | Sí (`beatHz` = 1 000) |
| `customSubdivisionHz` | Int, Hz | 750 | 200 – 4 000 | SN-2 | Inicio (C2) | Sí (`subdivisionHz` = 750) |
| `customLengthMs` | Int, ms | 30 | 5 – 200 (compartida por los tres) | SN-2, DATA-FORMAT §3 | Inicio (C2) | Parcial: `lengthMs` = 30, sin límites validados |
| `attackMs` | Float, ms | 1 (propio de tickwave) | ≥ 0 | EN-6 (primer clic íntegro) | Inicio | Sí (`attackMs`); no está en la documentación |
| `masterVolume` | Int, % | **No definido** (en la documentación solo el rango) | 0 – 150 | SN-4, DOMAIN §6, UI-SPEC §4.2 | Bloque | No (ver C8) |
| `mixerFader[accent, beat, subdivision]` | Float o %, por sonido | **No definido** | — | SN-3, UI-SPEC §4.2 | Bloque | No (ver C8) |
| `pan` (preferencia) | Enum `LEFT` / `CENTER` / `RIGHT` | `CENTER` | 3 valores | SN-6, PREFERENCES *Panning* | Bloque | No |
| `limiter` | Tope de salida, 1.0 | — | La salida nunca pasa de ±1,0 | ENGINE §5, TESTING L1 (150 % sin pasarse) | Bloque | No (ver C5) |
| `sampleConversion` | Remuestreo a la frecuencia del dispositivo | — | 44,1 o 48 kHz, una vez al cargar | ENGINE §5 | Inicio (carga) | No (no hay sets WAV) |

---

## 6. Voces y mezcla

| Propiedad | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `maxVoices` | Int | 16 | Fijo (`MAX_VOICES`) | ENGINE §5, TESTING L1 | Inicio | Parcial: 64 (ver C4) |
| `voiceStealingPolicy` | Política al llenarse | Descarta la voz más antigua | Nunca debe perderse el acento | ENGINE §5, TESTING L1 ("no drop a downbeat") | Clic | Parcial: descarta la más antigua, sin prioridad (C4) |
| `clickLength` | Frames | `lengthMs × sampleRate` | Derivado | ENGINE §5 | — | Sí |
| `sumOfSimultaneousSounds` | Suma sin límite | — | Puede pasar de 1,0; la salida la limita | DOMAIN §5.2, TESTING L1 | Bloque | Sí (suma sin límite; falta el limitador) |

---

## 7. Transporte y ciclo de vida

| Propiedad | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `transportState` | Enum `IDLE` / `COUNT_IN` / `PLAYING` / `PAUSED` | `IDLE` | Según UI-SPEC §3 | ENGINE §10, UI-SPEC §3 | Inmediato | Parcial: `isRunning` e `isPaused`; falta el estado de la cuenta atrás |
| `pause` / `resume` | Acción | — | — | EN-7, TM-6 | Inmediato; la pausa no hace avanzar el temporizador | Sí (`pause`, `resume`): la posición no avanza en pausa. El temporizador no existe todavía |
| `countIn` | `{ enabled, tipo: BARS \| BEATS, n }` | Apagado, `BARS`, 1 | `n`: 1 – 99 | TM-5, ENGINE §9, UI-SPEC §4.2, DOMAIN §6 | Inicio | Sí (`setCountIn`) |
| `countInLeft` | Compases y pulsos que faltan, para la pantalla | — (derivado) | Lectura; baja hasta 1, nunca 0 | TM-5, UI-SPEC §3 | Lectura | No |
| `stopOnScreenLock` (preferencia) | Bool | `true` | — | BG-3, PREFERENCES | Inmediato (parada) | No (la app) |
| `keepScreenAwake` (preferencia) | Bool | `false` | — | BG-4 | — | No (la app) |
| `ignoreAudioFocus` (preferencia) | Bool | `false` | — | BG-5, ENGINE §10 | Inicio y parada | No |
| `focusLossBehaviour` | Pausa al perder el foco | Pausa | — | UI-SPEC §3, ENGINE §10 | Inmediato | No |
| `releaseOnStop` | Libera la pista al parar | Sí | — | ENGINE §10 | Parada | No (la app) |
| `playbackService` | Servicio en primer plano | — | — | BG-1, BG-6, ADR-0008 | — | No (la app) |
| `hardwareMediaControls` (preferencia) | Bool | `true` | — | BG-7 | Inmediato | No (la app) |

Reglas de la máquina de estados (UI-SPEC §3, ENGINE §10):

- `COUNT_IN` no avanza contadores, tiempo transcurrido ni temporizador.
- Apagar `countIn` conserva su unidad y su longitud: el motor solo lo tiene en cuenta si `enabled` es verdadero.
- Sonido de `countIn`: con `BARS`, acento en el primer pulso de cada compás y pulso en el resto; con `BEATS`, pulso en todos (ENGINE §9).
- `PAUSED` detiene contadores y tiempo, y mantiene el estado.
- Cualquier vuelta a `IDLE` pone contadores y tiempo a cero, salvo `keepCountersAfterStop`.
- Parar al terminar el temporizador lleva a `IDLE`.

---

## 8. Tiempo medido: temporizador, contadores y tiempo transcurrido

Todo se mide en **frames**, nunca con un reloj de pared (ENGINE §9, ADR-0002).

| Propiedad | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `timer` | `{ enabled, tipo: BARS \| TIME, bars, seconds }` | Apagado, `BARS`, 16, 0 | `bars`: 1 – 9999; `seconds`: 0 – 5999 (99:59); 0 = sin tiempo | TM-1, TM-2, ENGINE §9, DOMAIN §6 | Inicio: se convierte a un frame absoluto | No |
| `timerExpiryFrame` | Long, frames | — (derivado) | — | TM-1, TM-2, TESTING §2.4 | Inicio | No |
| `elapsedFrames` | Long, frames | 0 | Lectura | TM-4, ENGINE §9 | Lectura | No |
| `showElapsedTime` (preferencia) | Bool | `false` | — | TM-4, PREFERENCES | — | No (la app) |
| `showBeatCounter` (preferencia) | Bool | `false` | — | TM-8 | — | No (la app) |
| `showBarCounter` (preferencia) | Bool | `false` | — | TM-8 | — | No (la app) |
| `barCounterResetBars` (preferencia) | Int | 0 (nunca) | 0 – 999 | TM-8, DATA-FORMAT §3 | Clic | No |
| `keepCountersAfterStop` (preferencia) | Bool | `false` | — | TM-9, PREFERENCES | Parada | No |
| `songTime`, `setlistTime` | Long, frames | — | Lectura | TM-7 | Lectura (la app los suma) | No |

Reglas (ENGINE §9, TESTING §2.4):

- El tiempo transcurrido empieza en el primer pulso del compás 1 y se queda parado en pausa.
- La cuenta atrás no entra en el tiempo transcurrido.
- Un temporizador de N segundos termina exactamente en el frame de N segundos.
- Pausar justo en un pulso no hace avanzar el temporizador.
- El temporizador solo se arma si `enabled` es verdadero y, con `TIME`, si `seconds` es mayor que 0. Apagarlo conserva sus valores.

---

## 9. Tempo trainer

El tempo trainer es el conjunto del speed trainer, que hace crecer o decrecer el tempo, y de Mute bars/beats, que silencia clics. Cada uno tiene su interruptor; apagarlo conserva sus valores.

| Propiedad | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `speedTrainerEnabled` | Bool | `false` | — | ST-5 | Inicio | No |
| `maximumTempoOn`, `maximumBpm`, `stepBpm` | Bool, Int BPM, Int BPM | `maximumTempoOn` `false`; `maximumBpm` y `stepBpm` **No definidos** | `maximumBpm` y `stepBpm` dentro de `[1, maxBpm]`; escritos en campos de texto. Apagado `maximumTempoOn`, el máximo es la preferencia Max BPM y `maximumBpm` conserva su valor. El inicio es el tempo actual | ST-3, UI-SPEC §4.2 | Clic | No |
| `trigger` | `EveryBars(n)` o `EverySeconds(n)` | — | `EverySeconds` debe funcionar con compases de menos de 1 s | ST-1, ST-2, ENGINE §9 | Clic: se evalúa en cada pulso | No |
| `shape` | `UP`, `DOWN`, `UP_THEN_DOWN` | `UP` | — | ST-4 | Clic | No |
| `muteEnabled` | Bool | `false` | — | ST-5, ST-7 a ST-9 | Compás o pulso | No |
| `regularBars` | Activo; tocar N compases y silenciar M | Apagado; 3 y 1 | **No definido** | ST-7 | Compás | No |
| `randomBars` | Activo; porcentaje; `increaseOver` | Apagado; 20 %; Off | Porcentaje **no definido**; `increaseOver`: Off, 30 s, 1 m, 2 m, 5 m | ST-8 | Compás | No |
| `randomBeats` | Activo; porcentaje; `increaseOver` | Apagado; 20 %; Off | Como `randomBars` | ST-9 | Pulso | No |

Reglas de Mute bars/beats: los tres modos se combinan y un clic calla si cualquiera lo silencia; un pulso silenciado calla también sus subdivisiones; `increaseOver` sube el porcentaje desde 0 % en ese tiempo tocado; solo se calla el sonido, y el reloj, los contadores, el temporizador y el speed trainer siguen; la cuenta previa nunca se silencia (ENGINE §9).

Reglas del speed trainer: respeta los límites, da pasos de 1 BPM hasta 900 BPM, y `UP_THEN_DOWN`
sube hasta el máximo y baja hasta el mínimo (ENGINE §9, TESTING §2.4).

---

## 10. Visuales y háptica (el motor da el reloj, la UI lo consume)

| Propiedad | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave |
|---|---|---|---|---|---|---|
| `visualOffset` | Véase §2 (`latencyOffset`) | 0 ms | −200 … +500 | EN-5 | Inmediato (solo visuales) | No |
| `animationCutoffBpm` (preferencia) | Int, BPM | 300 | 30 – 900, paso 10; en 900 es «Nunca» | VI-3, PREFERENCES | Clic: compara con el tempo efectivo | No |
| `flashScreen` (preferencia) | Bool | `false` | — | VI-4 | Clic | No |
| `flashOnAccent`, `flashOnBeat`, `flashOnSubdivision` | Bool | `true`, `true`, `false` | — | VI-4, PREFERENCES | Clic | No |
| `flashColour[accent, beat, subdivision]` | Nombre de un color de la paleta | `RED`, `YELLOW`, `BLUE` | 7 colores | VI-4, DATA-FORMAT §3 | Clic | No |
| `flashDuration` (derivado) | Ms | — | `min(mitad del intervalo, 150 ms)` | PREFERENCES *Screen flash* | Clic | No |
| `vibrationMode` (preferencia) | Enum `OFF` / `WITH_SOUND` / `ONLY` | `OFF` | — | SN-8, PREFERENCES | Clic | No |
| `vibrationStrength` (preferencia) | Enum `LIGHT` / `MEDIUM` / `STRONG` | `STRONG` | — | SN-8 | Clic | No |
| `vibrationPulseMs` | Ms | **No definido**: acento más largo que pulso; subdivisión no vibra; máximo medio pulso | ≤ ½ pulso | SN-8, PREFERENCES | Clic | No (ver C8) |
| `visualClock` | `currentFrame`, `barIndex`, `beatIndex`, `firstBarFrame` (volátiles) | — | Lectura | ENGINE §3, §7, ADR-0006 | Lectura | No |
| `presentedFrame` | Long, frames | — | Derivado del `timestamp` del sistema (y de `currentFrame − búfer` si no hay) | ENGINE §7 | Lectura | No |

Reglas: la animación no tiene temporizador propio (ENGINE §7). La vibración no es exacta a la
muestra; el clic es la referencia (PREFERENCES *Vibration*).

---

## 11. Notificación y controles externos (la app y el servicio)

Estas propiedades no cambian el sonido. El motor tiene que responder a sus acciones.

| Propiedad | Tipo | Defecto | Requisitos |
|---|---|---|---|
| `showBpmInNotification` | Bool | `true` | BG-2 |
| `bluetoothPedalControls` | Bool | `false` | EX-1 |
| `keyMapping` | Mapa acción → teclas | Teclas de EX-1 | EX-2, DATA-FORMAT §3.1 |
| `midiControl`, `midiChannel`, `midiMapping` | Bool; 0–16; mapa | `false`; `0`; vacío | EX-3, DATA-FORMAT §3.1 |
| `tabletOrientation` | Enum `AUTO` / `PORTRAIT` / `LANDSCAPE` | `AUTO` | BG-9 |

Acciones que llegan al motor: `PLAY_STOP`, `TEMPO_UP_1`, `TEMPO_UP_5`, `TEMPO_DOWN_1`,
`TEMPO_DOWN_5`, `TAP_TEMPO`, `MUTE`, y `PREVIOUS_ITEM` / `NEXT_ITEM` en modo en vivo
(PREFERENCES §5).

---

## 12. Diagnóstico

| Propiedad | Tipo | Defecto | Requisitos | En tickwave |
|---|---|---|---|---|
| `underrunPollIntervalMs` | Ms | 1 000 | ENGINE §6 | No |
| `underrunSuggestionRule` | Aumento sostenido de underruns | **No definido** (C8) | ENGINE §6 | No |
| `underrunCount` | Int (lectura) | — | ENGINE §6, TESTING L3 | No |

Regla: si hay underruns, se sugiere un búfer mayor **una vez**. Nunca se cambia el búfer solo
(ENGINE §6, PREFERENCES *Audio buffer*).

---

## 13. Trazabilidad: requisitos del motor y propiedades que los cumplen

| Requisito | Propiedades | Estado |
|---|---|---|
| EN-1 Escalonamiento exacto, sin deriva | `TICKS_PER_BEAT`, `framesForTicks`, `tempo` | Sí |
| EN-2 Latencia baja en la salida | `sampleRate`, `audioBufferProfile` | No (la salida no existe) |
| EN-3 Motor en C++, sin asignaciones en el bucle | Reglas de `render` (en tickwave, sin reserva) | Parcial: motor en C++17 (ADR-0016) y `render` sin reserva, pero no hay test de asignaciones (TESTING §3) |
| EN-4 Cambios en vivo sin parar ni perder fase (sin el sonido) | `tempo`, `pattern` (C1); el sonido en el siguiente start (ADR-0018) | Sí: tempo y ritmo |
| EN-5 Desfase de los visuales | `visualOffset` por salida | No |
| EN-6 Primer pulso íntegro | `attackMs`, arranque al primer frame | Sí |
| EN-7 Pausa sin doble disparo | `pause`, `timerExpiryFrame` | Parcial: la pausa no pierde ni repite clics; falta el temporizador |
| TP-1 Rango de tempo | `tempo`, `maxBpm` | Sí (librería: 1–900; app: `maxBpm`) |
| TP-6 a TP-8 Tap tempo | `tapTempoWindow`, `tapRealign` | No (C8) |
| TP-9 y TP-10 Porcentajes | `tempoPercent`, `tempoPercentValues`, `effectiveMicroBpm` | No |
| ME-1 y ME-2 Pulsos y subdivisiones | `beatsPerBar`, `clicksPerBeat`, `pattern` | Sí (ADR-0019) |
| ME-3 Modelo sin compás fijo | `tempo` y `pattern` sin ninguna suposición de figura | Sí |
| ME-5 Acento por pulso | `beatAccentState`, `pattern` | Parcial |
| ME-6 Compás solo audible con acentos | Regla del `pattern` | Sí |
| MO-3 Rejilla avanzada | `soundsOfClick`, `pattern` | Sí (ADR-0019) |
| MO-4 Generador de polirritmias | `polyrhythmSpec` (en la app) | No |
| VI-2 Animación sincronizada | `visualClock`, `presentedFrame` | No |
| VI-3 Límite de animación | `animationCutoffBpm` | No |
| VI-4 Destello de pantalla | `flashScreen`, `flashOn*`, `flashColour`, `flashDuration` | No |
| VI-5 Modo silencioso | `muted`, `vibrationMode` | No |
| SN-1 Sets de sonido | `soundSet` | No (C9) |
| SN-2 Sonido propio | `customAccentHz`, `customBeatHz`, `customSubdivisionHz`, `customLengthMs` | Parcial (C6) |
| SN-3 Mezclador por tipo de clic | `mixerFader` | No (C8) |
| SN-4 Volumen maestro hasta 150 % | `masterVolume`, `limiter` | No (C5, C8) |
| SN-5 Silencio | `muted` | No |
| SN-6 Paneo | `pan` | No |
| ST-1 a ST-4 Speed trainer | `speedTrainerEnabled`, `maximumTempoOn`, `maximumBpm`, `stepBpm`, `trigger`, `shape` | No |
| ST-7 a ST-9 Mute bars/beats | `muteEnabled`, `regularBars`, `randomBars`, `randomBeats` | No |
| TM-1 a TM-3 Temporizador | `timer`, `timerExpiryFrame` | No |
| TM-4 Tiempo transcurrido | `elapsedFrames`, `showElapsedTime` | No |
| TM-5 Cuenta atrás | `countIn`, `countInLeft` | Parcial: los clics sí; falta `countInLeft` |
| TM-6 Pausa | `pause` | Sí |
| TM-8 y TM-9 Contadores | `barCounterResetBars`, `keepCountersAfterStop` | No |
| BG-1 Sigue sonando al salir | `playbackService` | No (la app) |
| BG-3 Parar con la pantalla bloqueada | `stopOnScreenLock` | No (la app) |
| BG-5 Ignorar el foco de audio | `ignoreAudioFocus`, `focusLossBehaviour` | No (la app) |
| NF-1 Exactitud de 30 min a 1, 60, 300 y 900 BPM | `TICKS_PER_BEAT`, `framesForTicks` | Sí (probado para un millón de pulsos a 137 BPM) |
| NF-4 Estabilidad en casos frágiles (1 pulso, números extremos) | Validación de rangos | Parcial |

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
ENGINE §5 (`finish`: ganancia maestra, paneo y limitador suave) y TESTING §3 (150 % no pasa de
±1,0) lo exigen. tickwave suma sin límite.

**C6. Acento por defecto.**
DATA-FORMAT fija `custom_accent_hz` en 2 000 Hz. tickwave usa 1 500 Hz. Hay que alinearlos.

**C7. Clics de cuenta atrás. Resuelto (2026-11-05): no siguen el patrón de la sesión.**
En compases, el primer pulso de cada compás usa el acento y el resto el pulso. En pulsos, todos
usan el pulso (ENGINE §9). Sigue sin definir si el silencio global (`muted`) y el mezclador los
afectan.

**C8. Valores que la documentación no define.**
Hay que decidirlos antes de implementar:

- Volumen maestro por defecto (SN-4). El rango está (0–150 %), pero no el valor inicial.
- Ventana y rechazo de valores extremos del tap tempo (TP-6, TESTING §2.4).
- Umbral de «aumento sostenido» de underruns (ENGINE §6).
- Duración de los pulsos de vibración (PREFERENCES *Vibration*). Solo hay reglas relativas.
- Rango de los faders del mezclador (SN-3).
- Valores mínimos y máximos del speed trainer y límites de Mute bars/beats (`maximumBpm`, `stepBpm`).

**C9. Sets de sonido WAV.**
ENGINE §5 y SN-1 piden tres WAV por set, generados por un script del repositorio. tickwave solo
sintetiza. Hay que decidir si la librería carga WAV o si la app los pasa ya decodificados.

**C10. Partes del motor que tickwave no tiene todavía.**
El estado `COUNT_IN` y `countInLeft` (los clics de la cuenta atrás ya están), temporizador, tempo trainer, contadores, tiempo transcurrido, volumen maestro,
mezclador, paneo, silencio, limitador, reloj para la UI y la salida a dispositivo. Cada una está
marcada como **No** en las tablas anteriores.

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

---

## 15. Reglas que no son propiedades

Son restricciones del motor. Cualquier cambio tiene que cumplirlas (ENGINE §1, §5 y §12):

- **R1.** Las posiciones se calculan en enteros desde un índice. Nunca se acumulan, nunca salen de un reloj de pared y nunca son `Float`.
- **R2.** El bucle de render no reserva memoria, no bloquea y solo espera en la escritura del sink.
- Una configuración solo se publica cuando todo lo que referencia ya está cargado (ADR-0006, ENGINE §3).
- Un cambio nuevo tiene que tener su punto de aplicación definido en la tabla de §14 (ENGINE §12).
