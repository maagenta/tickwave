# Propiedades del motor de audio (PROPERTIES-1)

Lista de todas las propiedades que el motor de audio necesita para cumplir los requisitos
del proyecto `metronomy`, y de los métodos con los que `tickwave` las ofrece hoy. Es la
referencia para diseñar `tickwave` hasta que cubra el motor completo.

La librería tiene tres objetos:

| Objeto | Cabecera | Responsabilidad |
|---|---|---|
| `tickwave::Metronome` | `include/tickwave/Metronome.hpp` | **Cuándo suena**: tempo, ritmo, arranque, pausa y parada. Es el único objeto que usa la aplicación. |
| `tickwave::Pattern` | `include/tickwave/Pattern.hpp` | **Qué suena en cada pulso**: el ritmo de un compás, escrito como lista (§4.1). |
| `tickwave::ClickLibrary` | `include/tickwave/ClickLibrary.hpp` | **Cómo suena**: sintetiza los clics y los mezcla en un buffer. Lo crea el `Metronome` internamente. |

Las propiedades están en §1 a §9, lo que el motor publica (las marcas) en §10 y los métodos en §13.

El motor solo hace sonido ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Lo que se ve
mientras suena (luces, contadores, tiempos, lo que falta de la cuenta atrás) lo calcula el render
de la app, aparte, y no está en esta lista. La regla para decidir dónde va algo es una pregunta:
**¿cambia lo que suena?** Si no, no es una propiedad del motor.

Fuentes leídas, todas en `../../docs/`:

- [ENGINE.md](../../docs/ENGINE.md): contrato del motor (§3 marcas, §4 aritmética, §5 render, §6 salida, §7 render visual, §8 cambios, §9 cuenta atrás, temporizador y tempo trainer, §10 ciclo de vida).
- [REQUIREMENTS.md](../../docs/REQUIREMENTS.md), [DOMAIN.md](../../docs/DOMAIN.md), [DATA-FORMAT.md](../../docs/DATA-FORMAT.md), [PREFERENCES.md](../../docs/PREFERENCES.md), [TESTING.md](../../docs/TESTING.md).
- [UI-SPEC.md](../../docs/UI/UI-SPEC.md) §3 (máquina de estados del transporte) y §4.2 (hojas del temporizador, tempo trainer y mezclador).
- Las ADR del motor: [0002](../../docs/adr/0002-sample-domain-scheduling.md), [0003](../../docs/adr/0003-integer-tick-grid.md), [0004](../../docs/adr/0004-unified-bar-schedule.md), [0006](../../docs/adr/0006-immutable-config-snapshots.md), [0008](../../docs/adr/0008-foreground-service-playback.md), [0021](../../docs/adr/0021-sound-only-engine.md), [0022](../../docs/adr/0022-speed-trainer-split-app-engine.md), [0023](../../docs/adr/0023-previews-only-while-stopped.md).

---

## 0. Cómo leer este documento

**Dueño.** No hay columna para él: cuando una propiedad no está en `tickwave`, la columna
*En tickwave* dice de quién es. Los dueños posibles son tres:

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
| **Clic** | En el siguiente clic. Decisión tomada por el usuario para tempo y ritmo (ver §15, C1 y C17). |
| **Pulso** | En el siguiente pulso, como el silencio de Random beats (ENGINE §9). |
| **Bloque** | En el siguiente bloque de audio, unos 10 ms (ENGINE §8). |
| **Compás** | En el siguiente compás, como el silencio de Mute bars/beats, que se decide al empezar cada compás (ENGINE §9). |
| **Inicio** | En el siguiente `play()`. |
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
| `kTicksPerBeat` | Ticks por pulso; cada clic cae en un tick entero con 1–16 subdivisiones. En ENGINE §4.1 se llama `TICKS_PER_BEAT` | 720720 (= mín. común múltiplo de 1…16) | ADR-0003, DOMAIN §4 | Sí | Sí (`src/Metronome.cpp`, privada) |
| Frecuencia máxima de muestreo | Tope que `ticksToFrames` soporta sin desbordar; no hay constante con nombre | 192 000 Hz | ENGINE §4.2 (16× de margen en `Long` con su fórmula; la de tickwave es otra, ver *Precisión* y C13) | Sí | Sí (implícito en `ticksToFrames`) |
| `Pattern::kMaxBeats` | Pulsos por compás | 1–16 | ME-1, DOMAIN §3 | Sí | Sí |
| `Pattern::kMaxSubdivisions` | Clics por pulso | 1–16 | ME-2, DOMAIN §3 | Sí | Sí |
| Ticks de un compás | Duración de un compás en ticks, implícita en el cálculo de clics | `kTicksPerBeat × pulsos`, máx. 11 531 520 | DOMAIN §4 | Sí | Sí (implícito) |
| `Metronome::kMinTempo` / `kMaxTempo` | Rango de tempo, en micro-BPM | 1 – 900 BPM | DOMAIN §3 (`Tempo.MIN`, `ABSOLUTE_MAX`), DATA-FORMAT §4.5 | Sí | Sí |
| `Metronome::kMinTempoPercent` / `kMaxTempoPercent` | Rango del porcentaje de tempo | 10 – 200 % | TP-9 | Sí | Sí |
| `Metronome::kMinCountIn` / `kMaxCountIn` | Longitud de la cuenta atrás, en compases o en pulsos | 1 – 99 | TM-5 | Sí | Sí |
| `Pattern::kAccentBit` / `kBeatBit` / `kSubdivisionBit` | Bits de sonido de un clic: acento, pulso, subdivisión; sin repetir | 0 – 3 sonidos | DOMAIN §3, DATA-FORMAT §4.5 | Sí | Sí |
| `MAX_VOICES` | Voces simultáneas de la mezcla; en tickwave, `Metronome::kMaxVoices` | **16** | ENGINE §5 (`MAX_VOICES = 16`) | Sí | Parcial: usa 64 (ver C4) |

### Precisión

- Las posiciones se miden en *ticks*, 720 720 por pulso (ADR-0003, DOMAIN §4). Esa cifra es
  divisible entre 1 y 16, así que cualquier subdivisión cae en un tick entero.
- El frame de cada clic se calcula desde el último punto de referencia (el último cambio de
  tempo), con aritmética entera exacta, y se redondea hacia abajo. El error no se acumula.
- `ticksToFrames` no se desborda con frecuencias de muestreo de hasta 192 kHz y más de mil
  millones de pulsos seguidos sin cambiar el tempo.
- tickwave no calcula compás a compás: no usa el acarreo de resto de ENGINE §4.3 (ver C13).
  TESTING §2.1 pide exactitud tras un millón de compases a 137 BPM para ese acarreo;
  `testFramesForTicksIsExact` prueba un millón de **pulsos** a 137 BPM con la aritmética de
  tickwave.

---

## 2. Lo que el motor recibe de la salida (dueño: sistema, a través de `AudioSink`)

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `sampleRate` | Frecuencia a la que el motor escribe; la da el dispositivo | Int, Hz | Frecuencia nativa del dispositivo: la del stream de Oboe, que se abre sin pedir frecuencia (`getSampleRate()`) | 44 100, 48 000, 96 000 (probados); hasta 192 000 | EN-2, ENGINE §6, TESTING §4 | Inicio | Sí: la recibe de la salida | Parcial: `ClickConfig.sampleRate`, por defecto 48 000 |
| `framesPerBlock` | Frames que la salida pide en cada llamada a `render` | Int, frames | Una ráfaga del dispositivo: Oboe llama una vez por ráfaga, y el número puede variar de una llamada a otra | Ráfagas de 96–256 frames | ENGINE §5, §6 | Inicio | Sí: la recibe de la salida, que elige el tamaño | Sí: el argumento `frames` de `render`, de cualquier tamaño |

El motor escribe siempre un canal, mono (ENGINE §5). La salida (`:core:audio`, con Oboe, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) no
es tickwave: tiene el hilo de audio, llama a `render` en cada bloque, pasa esos frames a estéreo y
los lleva al altavoz (ENGINE §6). Lo que es solo suyo no está en esta
lista, porque el motor no lo usa:

- el búfer (`audioBufferProfile`), que se elige al arrancar y nunca cambia durante la
  reproducción, y la sugerencia de agrandarlo (`buffer_hint_shown`): ENGINE §6, PREFERENCES
  *Audio buffer*;
- los underruns, que la salida lee cada segundo con `getXRunCount()` donde Oboe los cuenta (ENGINE §6, y §12 aquí);
- el frame que se oye (`presentedFrame`), que la salida calcula y el render usa (ENGINE §7);
- el paneo (SN-6), que la salida aplica al pasar a estéreo (ENGINE §6).

El desfase de latencia (EN-5) y el tipo de salida que lo elige solo mueven lo que se ve: son del
render (ENGINE §7).

---

## 3. Tempo

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `tempo` | Tempo base de la sesión | Long, micro-BPM | 120 BPM (`120 000 000`) | 1 – 900 BPM (`1 000 000 … 900 000 000`) | TP-1, DOMAIN §3, DATA-FORMAT §4.5 | Clic | Sí | Sí (`setTempo`) |
| `tempoPercent` | Porcentaje del tempo que suena | Int, % | 100 | 10 – 200 (el 100 fijo) | TP-9, DOMAIN §6 | Clic | Sí | Sí (`setTempoPercent`) |
| `tempoAfterPercent` | Tempo que suena: el tempo base escalado por el porcentaje | Long, micro-BPM | `tempo × tempoPercent / 100` | Acotado a 1 – 900 BPM, lo que el motor puede tocar. Puede pasar de `maxBpm`. Se recalcula con cada cambio de tempo (también los del speed trainer) o de porcentaje | DOMAIN §6, TP-9 | Clic | Sí | Sí (`getTempoAfterPercent()`) |

Regla: al cambiar el tempo, el clic siguiente sale a la nueva distancia desde el último clic que
sonó. Si esa posición ya pasó, suena en el momento actual (EN-4). Hay test para ambos casos.
ENGINE §8 pide otra regla, la fase conservada como fracción del compás, y ADR-0017 la mantiene
para el tempo: ver C17.

---

## 4. Ritmo: compás, pulsos y subdivisiones

| Propiedad | Descripción | Tipo y unidad | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `pattern` | Ritmo de un compás: lista de pulsos con sus clics y sonidos | Lista de pulsos; cada pulso es un grupo de sonidos o una sublista de grupos | `[a, b, b, b]` | 1–16 pulsos; sublista de 1–16 clics; grupos de `a`, `b`, `c` sin repetir; `s` solo | ME-1, ME-2, ME-3, MO-3, DOMAIN §5 | Clic (decisión C1) | Sí | Sí (`Pattern`) |
| `beatsPerBar` | Pulsos por compás | Int | 4 | 1 – 16 | ME-1 | Derivado de `pattern` | Sí | Sí (`Pattern::getBeats`) |
| `clicksPerBeat` | Clics de cada pulso | Int | 1 | 1 – 16 | ME-2 | Por pulso (ADR-0019); Clicks/beat fija todos los pulsos | Sí | Sí (`Pattern::getSubdivisions`) |
| `soundsOfClick` | Sonidos que suenan en un clic (acento, pulso, subdivisión) | Bits: acento, pulso, subdivisión (0 = silencio) | Según `pattern` | 0 – 3 sonidos a la vez | DOMAIN §3 y §5.2, MO-3 | Clic | Sí | Sí (`Pattern::getSounds`) |
| `polyrhythmSpec` | Especificación A/B/C de una polirritmia; la app la convierte en `pattern` | A = pulsos por compás (1–16); B = clics por compás (1–16); C = opcional, nulo = dos voces | — | Clics por pulso = mcm(A, B, C) ÷ A, que tiene que ser ≤ 16 (DOMAIN §5.3) | MO-4, UI-SPEC §4.2 | Lo escribe la app; el motor recibe el `pattern` | No: es de la app (el motor solo recibe el `pattern`) | — |

Regla: en `ADVANCED` y `STANDARD` el motor compila lo mismo (ADR-0004). Una pauta
estándar y su rejilla equivalente tienen que sonar igual.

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
| Letras de un grupo | `1` a `3` de `a`, `b` y `c`, sin repetir. Un clic sin sonido se escribe `s` | DOMAIN §3 (celda); DATA-FORMAT §4.5 (0–3, sin repetidos) |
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
| `soundSet` (preferencia) | Set de sonidos elegido: uno incorporado o el sonido propio | Id de un set incorporado, o `custom` | `woodblock` | Ids de SN-1 | SN-1, PREFERENCES *Sound set* | Inicio (ADR-0018) | Sí: recibe el set elegido. Pendiente quién carga los WAV (C9) | No: solo hay síntesis, no sets WAV (C9) |
| `customAccentHz` | Frecuencia del clic de acento del sonido propio | Int, Hz | 2 000 | 200 – 4 000 | SN-2, DATA-FORMAT §3 | Inicio (C2) | Sí | Parcial: `accentHz` = 1 500 (ver C6); solo valida > 0 |
| `customBeatHz` | Frecuencia del clic de pulso del sonido propio | Int, Hz | 1 000 | 200 – 4 000 | SN-2 | Inicio (C2) | Sí | Parcial: `beatHz` = 1 000; solo valida > 0, no 200 – 4 000 |
| `customSubdivisionHz` | Frecuencia del clic de subdivisión del sonido propio | Int, Hz | 750 | 200 – 4 000 | SN-2 | Inicio (C2) | Sí | Parcial: `subdivisionHz` = 750; solo valida > 0, no 200 – 4 000 |
| `customLengthMs` | Duración de los tres clics del sonido propio | Int, ms | 30 | 5 – 200 (compartida por los tres) | SN-2, DATA-FORMAT §3 | Inicio (C2) | Sí | Parcial: `lengthMs` = 30; solo valida > 0, no 5 – 200 |
| `clickGain[accent, beat, subdivision]` | Ganancia de cada tipo de sonido | Float, lineal | `1.0`, `0.7`, `0.45` (valores de tickwave; ningún documento los fija) | 0 – 1+ | DOMAIN §5 (campo `gain`), SN-3 | Inicio (va en `ClickConfig`, ADR-0018) | Sí | Sí (`ClickConfig.*Gain`) |
| `attackMs` | Subida inicial del clic, para que el primer pulso suene íntegro | Float, ms | 1 (propio de tickwave) | ≥ 0 | EN-6 (primer clic íntegro) | Inicio | Sí | Sí (`attackMs`); no está en la documentación |
| `masterVolume` | Volumen maestro: la ganancia final de cada bloque | Int, % | 100 | 0 – 150 | SN-4, DOMAIN §6, UI-SPEC §4.2 | Bloque, con una rampa corta (reglas, abajo) | Sí (ganancia maestra, ENGINE §5) | No (ver C10) |
| `mixerFader[accent, beat, subdivision]` | Mezcla de cada tipo de sonido | Int, %, por sonido | 100 cada uno | 0 – 150 | SN-3, UI-SPEC §4.2 | Bloque | Sí | No (ver C10) |
| `limiter` | Limitador suave: la salida nunca pasa de ±1,0 | Tope de salida, 1.0 | — | La salida nunca pasa de ±1,0 | ENGINE §5, TESTING §3 (150 % sin pasarse) | Bloque | Sí | No (ver C5) |
| `sampleConversion` | Remuestreo de los WAV a la frecuencia del dispositivo, al cargar | Remuestreo a la frecuencia del dispositivo | — | 44,1 o 48 kHz, una vez al cargar | ENGINE §5 | Inicio (carga) | Pendiente (C9): depende de quién carga los WAV | No (no hay sets WAV) |
| `preview` | Clic de prueba: un sonido suelto, para oír lo que se ajusta (§5.1) | `{ sound: ClickConfig, type: ClickType }` | Nada | Solo con el metrónomo parado | SN-2, SN-3, SN-6, UI-SPEC §4.1, §4.2, §4.4, ADR-0023 | Inmediato | Sí | No (C19) |

Reglas:

- El silencio (SN-5, VI-5) no es una propiedad del motor: la app pone `masterVolume` a 0 y, al
  quitarlo, vuelve a poner el volumen que tenía. El volumen y el silencio son dos estados de la
  app, guardados aparte (PREFERENCES §1, *Not preferences*). `render()` se sigue llamando, así que
  las marcas siguen y el render tiene qué seguir (ADR-0021). El modo *Vibration only*
  (PREFERENCES *Vibration*) usa el mismo silencio.
- Un cambio de `masterVolume` no salta de golpe: la ganancia va hacia el valor nuevo en una rampa
  de unos milisegundos, para que un cambio en mitad de un clic no se oiga como un chasquido. Es lo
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
- En el sonido propio, cada barra tiene su ▶ (vista 5.2.2). Subes el acento a 2 500 Hz: no suena
  nada y la app llama a `setSound()`. Pulsas el ▶ del acento: la app llama a
  `preview(getSound(), ClickType::Accent)`. El ▶ de la duración hace sonar el pulso.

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
  si se pulsa dos veces en menos de lo que dura un clic, 30 ms por defecto. Mientras se arrastra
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

## 6. Voces y mezcla

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `maxVoices` | Voces que suenan a la vez como máximo. Cada sonido de un clic ocupa una voz: un clic `abc` ocupa tres | Int | 16 | Fijo (`MAX_VOICES`) | ENGINE §5, TESTING §3 | Inicio | Sí | Parcial: 64 (ver C4) |
| `voiceStealingPolicy` | Qué voz se sacrifica al llenarse; nunca un acento | Política al llenarse | Descarta la voz más antigua | Nunca debe perderse el acento | ENGINE §5, TESTING §3 ("no drop a downbeat") | Clic | Sí | Parcial: descarta la más antigua, sin prioridad (C4) |
| `clickLength` | Longitud de un clic en frames, derivada | Frames | `lengthMs × sampleRate` | Derivado | ENGINE §5 | — | Sí | Sí |
| `sumOfSimultaneousSounds` | Suma de los sonidos que coinciden en un clic; puede pasar de 1,0 | Suma sin límite | — | Puede pasar de 1,0; el `limiter` la deja en ±1,0 (§5) | DOMAIN §5.2, TESTING §3 | Bloque | Sí | Sí (suma sin límite; falta el limitador) |

---

## 7. Transporte y ciclo de vida

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `state` | Estado del motor | Enum `Playing` / `Paused` / `Ended`, en cada marca (§10) | Parado hasta `play()` | Lo cambian `play`, `pause`, `resume`, `stop` y el fin del temporizador | TM-6, ENGINE §3, §10, ADR-0021 | Inmediato | Sí | Parcial: `isRunning` e `isPaused`; faltan las marcas |
| `countIn` | Cuenta atrás antes del compás 1: si suena, en compases o en pulsos, y cuántos | `{ enabled, tipo: BARS \| BEATS, n }` | Apagado, `BARS`, 1 | `n`: 1 – 99 | TM-5, ENGINE §9, UI-SPEC §4.2, DOMAIN §6 | Inicio | Sí | Sí (`setCountIn`) |

Reglas (ENGINE §9, §10):

- La cuenta atrás no es un estado del motor: son los pulsos antes del compás 1. Mientras suena, la
  posición está por debajo de cero, el temporizador no corre y los frames tocados no cuentan.
- Apagar `countIn` conserva su unidad y su longitud: el motor solo lo tiene en cuenta si `enabled` es verdadero.
- Sonido de `countIn`: con `BARS`, acento en el primer pulso de cada compás y pulso en el resto; con `BEATS`, pulso en todos (ENGINE §9). No sigue el `pattern`: ni sus silencios ni sus subdivisiones.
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
- Al llegar al temporizador, el motor termina y escribe una marca `Ended` en ese frame.

Los estados de la pantalla (`IDLE`, `COUNT_IN`, `PLAYING`, `PAUSED`, UI-SPEC §3), lo que falta de
la cuenta atrás y lo que se conserva al parar (`keepCountersAfterStop`) los calcula el render con
las marcas (ENGINE §7).

Las acciones que cambian `state` son métodos: `play()`, `pause()`, `resume()` y `stop()` (§13.1).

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

El speed trainer está repartido entre la app y el motor (C18): la app decide **qué** tempo suena y
**cuándo**; el motor garantiza que cada paso cae **en el pulso exacto**. Mute bars/beats es entero
del motor.

### 9.1 Speed trainer: la parte del motor

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `scheduledTempo` | Paso programado: un tempo base que empieza a sonar en un pulso concreto. Lo pone `setTempoAt` (§13.1) | `{ tempo: Long micro-BPM, beat: Long }`, o nada | Nada | `tempo`: 1 – 900 BPM; `beat`: pulso absoluto desde el compás 1 (`tick ÷ kTicksPerBeat`, como en las marcas), posterior al que suena | ST-1 a ST-4, ENGINE §9 | En el primer clic del pulso `beat` | Sí | No |

Reglas del motor:

- Solo hay un paso pendiente: un `setTempoAt` nuevo sustituye al anterior. `cancelTempoAt()` lo
  borra.
- El paso cambia el tempo base, como `setTempo()`: lo que suena es `tempoAfterPercent` (§3).
- Al aplicarse, escribe su marca (§10), con el tempo nuevo en `microBpm`.
- Un `setTempo()` a mano no borra el paso pendiente: la app lo vuelve a programar desde el tempo
  nuevo (§9.2).
- Si un `setTempo()` a mano y el paso caen en el mismo clic, gana el del usuario y el paso se
  descarta; la app programa el del ciclo siguiente.
- En pausa, el paso pendiente se conserva: el pulso no avanza. `play()` y `stop()` lo borran.

### 9.2 Speed trainer: la parte de la app

La app guarda y usa estos valores; el motor no los recibe. Sus preferencias son de PREFERENCES y
DATA-FORMAT §3.

| Valor (app) | Qué es | Defecto | Rango | Requisitos |
|---|---|---|---|---|
| `speedTrainerEnabled` | Interruptor del speed trainer | `false` | — | ST-5 |
| `stepBpm` | Tamaño de cada paso | 5 BPM | `[1, maxBpm]` | ST-1, ST-3 |
| `maximumTempoOn`, `maximumBpm` | Tope propio del trainer. Apagado, el tope es la preferencia Max BPM y `maximumBpm` conserva su valor | `false`; 135 BPM | `[1, maxBpm]` | ST-3 |
| `trigger` | Cada N compases o cada N segundos. Cada unidad guarda su número: al cambiar de unidad vuelve el suyo | Cada 4 compases; 30 s en segundos | Compases: 1 – 99; segundos: 1 – 600 (10 min). Los segundos deben funcionar con compases de menos de 1 s | ST-1, ST-2 |
| `shape` | Subir, bajar, o subir y bajar | `UP` | `UP`, `DOWN`, `UP_THEN_DOWN` | ST-4 |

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
- **En el tope:** con `UP` deja de subir; con `UP_THEN_DOWN` empieza a bajar hasta el tempo de
  inicio; con `DOWN`, para en el mínimo. Si el usuario pone un tempo en el tope o por encima, se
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

| Propiedad | Descripción | Tipo | Defecto | Rango | Requisitos | Aplica en | En tickwave | Implementado |
|---|---|---|---|---|---|---|---|---|
| `muteEnabled` | Interruptor de Mute bars/beats | Bool | `false` | — | ST-5, ST-7 a ST-9 | Compás o pulso | Sí | No |
| `regularBars` | Silencia M compases de cada N tocados | Activo; tocar N compases y silenciar M | Apagado; 3 y 1 | N y M: 1 – 99 | ST-7 | Compás | Sí | No |
| `randomBars` | Silencia compases al azar con un porcentaje que puede crecer | Activo; porcentaje; `increaseOver` | Apagado; 20 %; Off | Porcentaje: 5 – 95 %, en pasos de 5; `increaseOver`: Off, 30 s, 1 m, 2 m, 5 m | ST-8 | Compás | Sí | No |
| `randomBeats` | Silencia pulsos al azar con un porcentaje que puede crecer | Activo; porcentaje; `increaseOver` | Apagado; 20 %; Off | Como `randomBars` | ST-9 | Pulso | Sí | No |

Reglas de Mute bars/beats: los tres modos se combinan y un clic calla si cualquiera lo silencia; un pulso silenciado calla también sus subdivisiones; `increaseOver` sube el porcentaje desde 0 % en ese tiempo tocado; solo se calla el sonido: la posición, el temporizador y el speed trainer siguen, y con ellos las luces y los contadores del render; el destello y la vibración callan con el sonido (campo `muted` de las marcas, §10); la cuenta atrás nunca se silencia (ENGINE §9).

---

## 10. Marcas: lo que el motor dice de su sonido

Es lo único que el motor publica mientras suena (ENGINE §3,
[ADR-0021](../../docs/adr/0021-sound-only-engine.md)). Una marca dice: *desde este frame, suena
esto*. Se escribe cada vez que eso cambia, en el frame donde el cambio entra en vigor: al empezar,
al llegar al compás 1 tras la cuenta atrás, al cambiar el tempo o el ritmo (también con un paso
programado del speed trainer, §9.1), cuando Mute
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

Al motor llegan sus acciones (DATA-FORMAT §3.1), que la app convierte en llamadas: `PLAY_STOP` en
`play()` o `stop()`; `TEMPO_UP_1`, `TEMPO_UP_5`, `TEMPO_DOWN_1` y `TEMPO_DOWN_5` en `setTempo()`;
`TAP_TEMPO` en `setTempo()`, con el tempo que la app calcula de los toques (TP-6), o en `play()` si
está parado y la preferencia lo pide (TP-7); `MUTE` en `masterVolume` a 0, o de vuelta al volumen
que tenía (§5); y `PREVIOUS_ITEM` / `NEXT_ITEM`, en modo en vivo, en un cambio de preset
(ADR-0020, propuesta). El motor no sabe de dónde vienen (PREFERENCES §5).

El tap tempo es de la app: mide los toques con la hora del evento, y el motor no usa relojes de
pared (R1, §16). Realinear la fase con los toques mientras suena (TP-8) sí necesita al motor: un
método que todavía no existe (C16).

---

## 12. Diagnóstico

Ninguna propiedad del motor. Los underruns son de la salida: los lee cada segundo, donde Oboe los
cuenta (con AAudio; no con OpenSL ES, en Android 8.0), y, si suben de forma sostenida, la app sugiere **una vez** un búfer mayor. Nunca cambia el búfer sola (ENGINE §6,
PREFERENCES *Audio buffer*). Cuándo un aumento cuenta como sostenido sigue sin definir (ENGINE §6).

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
puede copiar. Crea su propio `ClickLibrary` en `play()`.

**Ajustes**

| Método | Propiedad | Con un valor inválido |
|---|---|---|
| `setTempo(int64)` | `tempo` (§3), en micro-BPM: `setTempo(bpm(78))`, o `setTempo(123300000)` para 123,3 BPM | Devuelve `false` y no cambia nada |
| `setTempoPercent(int)` | `tempoPercent` (§3) | Devuelve `false` y no cambia nada |
| `setPattern(Pattern)` | `pattern` (§4). Copia el ritmo | No lo hay: el ritmo ya lo validó `Pattern::parse` (§13.2) |
| `setSound(ClickConfig)` | El sonido (§5) | Lanza `std::invalid_argument` (§13.3) |
| `setCountIn(CountInUnit, int)` | `countIn` (§7): la unidad (`CountInUnit::Bars` o `Beats`) y la longitud. La enciende | Devuelve `false` y no cambia nada |
| `setCountIn(bool)` | `countIn.enabled` (§7). La apaga o la enciende sin cambiar la unidad ni la longitud | — |
| `setTempoAt(int64 tempo, int64 beat)` | `scheduledTempo` (§9.1). **No existe todavía** | Devuelve `false` y no cambia nada si el tempo está fuera de rango o el pulso ya pasó |
| `cancelTempoAt()` | Borra `scheduledTempo` (§9.1). **No existe todavía** | — |

- `tickwave::bpm(n)` da *n* BPM en micro-BPM: `bpm(120)` es `120 000 000`.
- Si un ajuste se llama varias veces antes de aplicarse, gana el último valor.

**Lecturas.** Devuelven lo último pedido, que puede no estar sonando todavía.

| Método | Devuelve |
|---|---|
| `getTempo()` | `int64`, en micro-BPM: el tempo pedido, sin el porcentaje |
| `getTempoPercent()` | `int`: el porcentaje pedido |
| `getTempoAfterPercent()` | `int64`, en micro-BPM: el tempo con el porcentaje (§3) |
| `getPattern()` | `const Pattern&` |
| `getSound()` | `const ClickConfig&` |

**Transporte**

| Método | Qué hace | Requisitos | Aplica en |
|---|---|---|---|
| `play()` | Crea el `ClickLibrary` con el sonido actual y empieza desde el primer pulso, o desde la cuenta atrás si está encendida. Siempre desde el principio, también en pausa | EN-6 | Inmediato |
| `pause()` | Congela la posición: los clics que sonaban terminan y no suena nada nuevo. No hace nada si está parado | EN-7, TM-6 | Inmediato; la pausa no hace avanzar el temporizador |
| `resume()` | Sigue desde donde quedó la pausa, sin añadir cuenta atrás. No hace nada si no está en pausa | EN-7, TM-6 | Inmediato |
| `stop()` | Para y descarta los clics que aún suenan. Silencio hasta el siguiente `play()` | — | Inmediato |
| `isRunning()` | `true` entre `play()` y `stop()`, también en pausa | — | Lectura |
| `isPaused()` | `true` entre `pause()` y `resume()`, `play()` o `stop()` | — | Lectura |

Las reglas de la pausa y de la cuenta atrás están en §7.

**Escucha previa** (§5.1, ADR-0023). **No existen todavía.**

| Método | Qué hace | Con un valor inválido |
|---|---|---|
| `preview(ClickConfig, ClickType)` | Con el metrónomo parado, hace sonar una vez el sonido `type` de ese `ClickConfig`, ya. No cambia `getSound()`. Es seguro mientras `render()` se ejecuta: si está mezclando, espera como mucho un bloque (§5.1) | Devuelve `false` y no hace nada si no está parado o si el sonido no es válido (los mismos casos en que `setSound()` lanza) |
| `isPreviewing()` | `true` mientras al clic de prueba le quedan muestras por escribir | — |

**Audio**

| Método | Qué hace |
|---|---|
| `render(float* dst, size_t frames)` | Hilo de audio. Sobrescribe `dst` con `frames` muestras mono. Acepta bloques de cualquier tamaño. Silencio si está parado |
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

### 13.3 `ClickLibrary` y `ClickConfig`

El `ClickLibrary` lo crea el `Metronome` en `play()`. Solo hace falta usarlo directamente para
sintetizar un sonido suelto, por ejemplo para una previsualización. No cambia después de
construirse, así que se puede leer desde cualquier hilo.

**`ClickConfig`** es el sonido: lo que recibe `setSound()`. Se fija al construir el
`ClickLibrary` y no tiene setters.

| Campo | Tipo | Defecto | Restricción | Descripción | Propiedad |
|---|---|---|---|---|---|
| `sampleRate` | `int` | `48000` | `> 0` | Muestras por segundo. Debe coincidir con la frecuencia del dispositivo de audio | `sampleRate` (§2) |
| `accentHz` | `float` | `1500.0` | `> 0` | Tono del acento | `customAccentHz` (§5) |
| `beatHz` | `float` | `1000.0` | `> 0` | Tono del pulso | `customBeatHz` (§5) |
| `subdivisionHz` | `float` | `750.0` | `> 0` | Tono de la subdivisión | `customSubdivisionHz` (§5) |
| `accentGain` | `float` | `1.0` | ninguna | Amplitud del acento | `clickGain` (§5) |
| `beatGain` | `float` | `0.7` | ninguna | Amplitud del pulso | `clickGain` (§5) |
| `subdivisionGain` | `float` | `0.45` | ninguna | Amplitud de la subdivisión | `clickGain` (§5) |
| `lengthMs` | `float` | `30.0` | `> 0` | Duración de cada clic | `customLengthMs` (§5) |
| `attackMs` | `float` | `1.0` | `>= 0` | Subida inicial, para evitar un chasquido. `0` = sin subida | `attackMs` (§5) |

- Los tres sonidos se distinguen por tono, como pide SN-1.
- `1.0` es la amplitud máxima. Las ganancias **no se validan**: con más de `1.0`, el clic puede
  saturar.
- El constructor de `ClickLibrary` y `setSound()` lanzan `std::invalid_argument` si
  `sampleRate <= 0`, `lengthMs <= 0`, `attackMs < 0` o alguna frecuencia es `<= 0`.

**Métodos de `ClickLibrary`**

| Método | Qué hace |
|---|---|
| `ClickLibrary(ClickConfig)` | Sintetiza los tres clics. Lanza `std::invalid_argument` si el sonido no es válido |
| `getSamples(ClickType)` | PCM mono de ese clic (`Accent`, `Beat` o `Subdivision`), en [-1, 1] |
| `getLength(ClickType)` | Número de muestras de ese clic |
| `getSampleRate()` | Frecuencia de muestreo configurada |
| `getConfig()` | El `ClickConfig` con el que se creó |
| `mixInto(dst, dstFrames, dstOffset, type, gain)` | Suma el clic en `dst` desde `dstOffset`. Recorta lo que se salga del bloque |
| `mixClick(dst, dstFrames, clickStart, type, gain)` | Igual, pero `clickStart` puede ser negativo (el clic empezó antes del bloque) |

Las funciones de mezcla **suman** el clic en el buffer: no reemplazan lo que hubiera.

### 13.4 Hilos

| Quién llama | Métodos |
|---|---|
| Hilo de control (UI) | `setTempo`, `setTempoPercent`, `setPattern`, `setSound`, `setCountIn`, `play`, `pause`, `resume`, `stop`, `preview` (cuando exista) y las lecturas |
| Hilo de audio: el de la salida, que en Android es el callback de Oboe ([ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) | `render` |

- `setTempo`, `setTempoPercent`, `setPattern`, `setCountIn`, `pause` y `resume` son seguros
  mientras suena.
- `preview` (cuando exista) es seguro aunque `render()` se esté ejecutando: espera como mucho un
  bloque a que `render()` suelte el sonido de prueba (§5.1).
- **`play()` y `stop()` no pueden ejecutarse a la vez que `render()`.** Si la UI los llama
  directamente, hay que enviarlos al hilo de audio.
- `render` no reserva memoria y no espera a ningún bloqueo (R2, §16): si el hilo de control está
  escribiendo un ritmo, `render` lo toma en el bloque siguiente (ver C14). La única reserva, el
  `ClickLibrary`, ocurre en `play()`.

### 13.5 Ejemplo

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

---

## 14. Trazabilidad: requisitos del motor y propiedades que los cumplen

| Requisito | Propiedades | En tickwave | Implementado |
|---|---|---|---|
| EN-1 Escalonamiento exacto, sin deriva | `kTicksPerBeat`, `ticksToFrames`, `tempo` | Sí | Sí |
| EN-2 Latencia baja en la salida | `sampleRate`: el motor escribe a la frecuencia nativa. El búfer y el callback de Oboe son de la salida (§2, [ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)) | Solo `sampleRate`; el búfer y la latencia son de la salida | Parcial: `sampleRate` llega en `ClickConfig`, no de la salida, que no existe |
| EN-3 Motor en C++, sin asignaciones en el bucle | Reglas de `render` (en tickwave, sin reserva) | Sí | Parcial: motor en C++20 (ADR-0016) y `render` sin reserva, pero no hay test de asignaciones (TESTING §3) |
| EN-4 Cambios en vivo sin parar ni perder fase (sin el sonido) | `tempo`, `pattern` (C1); el sonido en el siguiente start (ADR-0018) | Sí | Sí: tempo y ritmo |
| EN-6 Primer pulso íntegro | `attackMs`, arranque al primer frame | Sí | Sí |
| EN-7 Pausa sin doble disparo | `pause()` (§13.1), `timerExpiryFrame` | Sí | Parcial: la pausa no pierde ni repite clics; falta el temporizador |
| TP-1 Rango de tempo | `tempo` (1 – 900 BPM). El tope de la preferencia Max BPM lo aplica la app antes de llamar a `setTempo()` | Sí: el rango 1–900. Max BPM es de la app | Sí |
| TP-6 y TP-7 Tap tempo y tap-to-start | `tempo` (`setTempo()`), `play()` | No: la app calcula el tempo de los toques y llama al motor (§11) | — |
| TP-8 Tap-to-realign | Un método que mueva la fase sin cambiar el tempo; no existe todavía | Pendiente (C16) | No |
| TP-9 Porcentajes | `tempoPercent`, `tempoAfterPercent`. Los valores de los botones (TP-10) son de la interfaz | Sí: el porcentaje. Los botones son de la app | Sí |
| ME-1 y ME-2 Pulsos y subdivisiones | `beatsPerBar`, `clicksPerBeat`, `pattern` | Sí | Sí (ADR-0019) |
| ME-3 Modelo sin compás fijo | `tempo` y `pattern` sin ninguna suposición de figura | Sí | Sí |
| ME-5 Acento por pulso | `pattern`: la app escribe el estado de cada pulso con `a`, `b` o `s` | Sí | Parcial: con `a`, `b` y `s` en el `pattern` |
| ME-6 Compás solo audible con acentos | Regla del `pattern` | Sí | Sí |
| MO-3 Rejilla avanzada | `soundsOfClick`, `pattern` | Sí | Sí (ADR-0019) |
| MO-4 Generador de polirritmias | `polyrhythmSpec` (en la app) | No: es de la app | — |
| Lo que se ve: VI-1 a VI-4, EN-5, TM-3, TM-8, TM-9, y en pantalla TM-4 y TM-5 | Las marcas (§10). Lo demás es del render | Solo las marcas; lo demás es del render | No |
| VI-5 Modo silencioso | `masterVolume` a 0, que pone la app (§5). `render()` sigue escribiendo frames, así que el render tiene qué seguir | Sí: `masterVolume`. El silencio es de la app | No (C10) |
| SN-1 Sets de sonido | `soundSet` | Sí; pendiente quién carga los WAV (C9) | No (C9) |
| SN-2 Sonido propio | `customAccentHz`, `customBeatHz`, `customSubdivisionHz`, `customLengthMs`; el clic de prueba, con `preview` (§5.1) | Sí | Parcial (C6; sin los rangos de SN-2; falta `preview`, C19) |
| SN-3 Mezclador por tipo de clic | `mixerFader`; tocar un nombre, con `preview` (§5.1) | Sí | No (C10, C19) |
| SN-4 Volumen maestro hasta 150 % | `masterVolume`, `limiter` | Sí | No (C5, C10) |
| SN-5 Silencio | `masterVolume` a 0, que pone la app (§5) | Sí: `masterVolume`. El silencio es de la app | No (C10) |
| SN-6 Paneo | Ninguna: lo aplica la salida al pasar a estéreo (§2). Los clics de prueba también se panean, porque salen por `render()` (§5.1) | No: es de la salida | — |
| ST-1 a ST-4 Speed trainer | `scheduledTempo` (§9.1); en la app, `speedTrainerEnabled`, `stepBpm`, `maximumTempoOn`, `maximumBpm`, `trigger`, `shape` (§9.2) | Solo `scheduledTempo`; el resto es de la app (C18) | No |
| ST-7 a ST-9 Mute bars/beats | `muteEnabled`, `regularBars`, `randomBars`, `randomBeats` | Sí | No |
| TM-1 y TM-2 Temporizador | `timer`, `timerExpiryFrame` | Sí | No |
| TM-4 Tiempo transcurrido | `playedFrames` (§8) | Sí: `playedFrames`. Lo que se ve es del render | No |
| TM-5 Cuenta atrás | `countIn` | Sí: los clics. Lo que se ve es del render | Sí |
| TM-6 Pausa | `pause()`, `resume()` (§13.1) | Sí | Sí |
| NF-1 Exactitud de 30 min a 1, 60, 300 y 900 BPM | `kTicksPerBeat`, `ticksToFrames` | Sí | Sí (probado para un millón de pulsos a 137 BPM) |
| NF-4 Estabilidad en casos frágiles (1 pulso, números extremos) | Validación de rangos | Sí | Parcial |

---

## 15. Conflictos y decisiones pendientes

Estas son las diferencias entre la documentación y lo que está implementado en tickwave, o
huecos que hay que decidir antes de implementar.

**C1. Momento del cambio de tempo y de patrón. Resuelto (2026-11-05): siguiente clic.**
ENGINE §8 dice que `beatsPerBar`, `clicksPerBeat` y el patrón cambian en el **siguiente
compás**. Tú pediste el **siguiente clic**, y así está implementado. Según
[docs/adr/README.md](../../docs/adr/README.md), un cambio de decisión se registra con una ADR
nueva que sustituye a la anterior. Hecho: [ADR-0017](../../docs/adr/0017-rhythm-changes-at-next-click.md) sustituye la regla de ENGINE §8 para el ritmo. Para el tempo falta registrarlo: ADR-0017 deja el tempo con la regla de ENGINE §8 (C17).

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
±1,0) lo exigen. tickwave suma sin límite. Con los faders y el volumen maestro en 150 %, un clic puede salir 2,25 veces más fuerte que su muestra, así que el limitador hace más falta.

**C6. Acento por defecto.**
DATA-FORMAT fija `custom_accent_hz` en 2 000 Hz. tickwave usa 1 500 Hz. Hay que alinearlos.

**C7. Clics de cuenta atrás. Resuelto (2026-11-05): no siguen el patrón de la sesión.**
En compases, el primer pulso de cada compás usa el acento y el resto el pulso. En pulsos, todos
usan el pulso (ENGINE §9). El silencio global sí los calla: es `masterVolume` a 0, que vale para
toda la salida (§5). Sigue sin definir si el mezclador los afecta.

**C8. Valores que la documentación no define.**
Hay que decidirlos antes de implementar:

- Nada pendiente.

Decidido (2026-11-12): los faders del mezclador empiezan en 100 % (§5). El 2026-11-13 su rango pasa de 0 – 100 % a 0 – 150 %, como el volumen maestro (§5, SN-3); el speed trainer, en
`stepBpm` 5 BPM y `maximumBpm` 135 BPM (§9.2), que son de la app (C18); y Mute bars/beats va con N
y M de 1 a 99 y el porcentaje de 5 a 95 %, en pasos de 5 (§9.3).

Tres valores sin definir ya no son del motor: el umbral de underruns, de la salida (ENGINE §6); la
duración de los pulsos de vibración, del render (PREFERENCES §8); y la ventana y el rechazo de
valores extremos del tap tempo, de la app (TP-6, TESTING §2.4).

**C9. Sets de sonido WAV.**
ENGINE §5 y SN-1 piden tres WAV por set, generados por un script del repositorio. tickwave solo
sintetiza. Hay que decidir si la librería carga WAV o si la app los pasa ya decodificados.

**C10. Partes del motor que tickwave no tiene todavía.**
Temporizador, Mute bars/beats y `setTempoAt` (§9), frames tocados, marcas, volumen maestro, mezclador, limitador y `preview` (§5.1). Cada
una está marcada como **Sí** en *En tickwave* y **No** en *Implementado*. Dónde van:

- El volumen maestro y el limitador, al final de `render()`, en `finish` (ENGINE §5).
- Las marcas, en el `Metronome`: las escribe `render()` en un anillo fijo (ENGINE §3, ADR-0021).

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
perfil de búfer, Minimum (2 ráfagas), que solo se ofrece donde la salida cuenta los underruns.

**C13. Forma del motor: BarSchedule o Pattern.**
DOMAIN §5 y ADR-0004 dicen que el motor solo entiende un `BarSchedule` compilado fuera del hilo de audio.
tickwave lee el `Pattern` directamente y calcula el siguiente clic. Hay que decidir cuál de las dos formas
es la del motor.
La aritmética va con la forma: ENGINE §4.2 a §4.4 coloca cada clic desde el inicio de su compás, con el
acarreo de resto de §4.3; tickwave lo coloca desde el último cambio de tempo, con `ticksToFrames`
(§1, *Precisión*). Las dos tienen un error de menos de una muestra que no se acumula, pero ENGINE §4
se declara normativa.

**C14. Liberación de las instantáneas de configuración.**
ADR-0006 y ENGINE §3 usan una referencia atómica a una instantánea inmutable. El hilo de audio no puede
liberar la instantánea anterior, así que hay que decidir cómo se libera (cola de retirada, doble buffer u
otro mecanismo).
Hoy tickwave no usa instantáneas: el tempo pasa por un atómico y el ritmo por un `std::mutex` que
`render()` toma con `try_lock`. Nunca espera, pero ENGINE §3 pide comunicar sin bloqueos y ENGINE §5
prohíbe `std::mutex` en el hilo de audio.

**C15. Marcas ([ADR-0021](../../docs/adr/0021-sound-only-engine.md)).**
Los campos de §10 son los que el render necesita hoy. Quedan abiertos el tamaño del anillo; si
tickwave da también la conversión de una marca y un frame a una posición, probada contra `render`
en el host. Decidido (2026-11-11): el destello y la vibración callan con Mute bars/beats, así que
la marca lleva `muted`, porque los compases y pulsos al azar se sortean dentro de tickwave.

**C16. Realinear con los toques (TP-8).**
Mientras suena, un toque tiene que mover la fase para que el pulso caiga donde se toca. La app
sabe medir los toques y qué frame se oye, pero el motor no tiene ningún método para mover la fase
sin cambiar el tempo. Falta decidir cuál; por ejemplo, *el siguiente pulso cae en este frame*.

**C17. Momento del cambio de tempo.**
§3 y tickwave colocan el clic siguiente a la nueva distancia desde el último que sonó (decisión
C1). ENGINE §8 pide conservar la fase: la posición dentro del compás se mantiene como fracción. Y
ADR-0017, que cambió la regla para el ritmo, dice que el tempo sigue con la de ENGINE §8. Las dos
reglas dan clics distintos: a 60 BPM, si el tempo pasa a 120 BPM medio pulso después del último
clic, tickwave hace sonar el siguiente en ese momento y ENGINE §8, 0,25 s después. Hay que decidir
cuál vale y registrarlo con una ADR, o cambiar tickwave.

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
- En el sonido propio, cada barra tiene su ▶; el de la duración hace sonar el pulso. Mientras se
  arrastra una barra no suena nada.
- Un `preview` nuevo corta al que suena, sin fundido.
- El cambio de sonido lo hace la librería, dentro de `preview()`, con dos avisos atómicos (§5.1).
  Para la escucha previa, eso resuelve lo que C14 sigue teniendo abierto para las instantáneas. El
  mismo mecanismo podría quitar a `play()` y `stop()` la regla de no ejecutarse a la vez que
  `render()` (§13.4); no está decidido.

Queda abierto:

- Qué suena al tocar un set de la lista: solo el acento, o los tres sonidos seguidos. Si son los
  tres, `preview` recibe una lista corta de sonidos y tickwave los separa.
- Para que el clic del mezclador suene bien hacen falta el volumen maestro y los faders (C10).
  Para probar un set, sus WAV (C9).

---

## 16. Reglas que no son propiedades

Son restricciones del motor. Cualquier cambio tiene que cumplirlas (ENGINE §1, §5 y §12):

- **R1.** Las posiciones se calculan en enteros desde un índice. Nunca se acumulan, nunca salen de un reloj de pared y nunca son `Float`.
- **R2.** El bucle de render no reserva memoria, no bloquea y nunca espera: se ejecuta dentro del callback de la salida ([ADR-0024](../../docs/adr/0024-android-output-oboe-callback.md)).
- **R3.** Una configuración solo se publica cuando todo lo que referencia ya está cargado (ADR-0006, ENGINE §3).
- **R4.** Un cambio nuevo tiene que tener su punto de aplicación definido en la tabla de ENGINE §8 (ENGINE §12).
  Si mueve el tempo, el ritmo o la posición, escribe su marca (ENGINE §3).
- **R5.** Lo que solo se ve o se siente no es del motor (ADR-0021).
