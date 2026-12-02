# Sonidos incorporados

Los sonidos que trae la app: 5 del grupo Metronome y 45 del grupo Drum kit. Los dos grupos se
eligen en el sonido propio (Custom sound,
[ADR-0027](../../docs/adr/0027-custom-sound-recorded-sounds-and-my-sounds.md)), y cada sonido de
Metronome es además uno de los sets incorporados
([ADR-0047](../../docs/adr/0047-built-in-sets-are-the-metronome-sounds-at-three-pitches.md)).
La biblioteca tickwave no los usa ni los lee: la app los lee con `load()` y se los pasa a
`setSound()` ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md),
[ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)).

Viven aquí, una sola copia para las tres apps y para `tickwave-cli`, que los lleva dentro
([ADR-0046](../../docs/adr/0046-apps-folder-one-per-platform-shared-c-bridge-esbuild.md) punto 5).
Cada una toma al compilar los `.ogg` de `metronome/` y `drums/`, y nada más de esta carpeta:

| App | Cómo le llegan |
|---|---|
| Android | Gradle añade esta carpeta a los assets de la app |
| iOS | El proyecto de Xcode la añade como carpeta de recursos |
| Web | El script de compilación copia `metronome/` y `drums/` a `dist/sounds/` |

| Carpeta | Grupo en la pantalla | Empieza el id |
|---|---|---|
| `metronome/` | Metronome | `metronome.` |
| `drums/` | Drum kit | `drums.` |

Cada archivo se llama `NNN_Nombre.ogg`, con `_` en lugar de los espacios: `NNN` es su orden en la
lista de la vista 5.2.2, y `Nombre` es lo que muestra la pantalla, con espacios donde el archivo
lleva `_`. El id que guarda la app es el grupo y el nombre, en minúsculas, con los guiones también
como `_` ([DATA-FORMAT §3.2](../../docs/DATA-FORMAT.md#32-my-sounds)):

```
metronome/000_Knock.ogg          →  Knock           →  metronome.knock
drums/013_Hi-Hat_Closed.ogg      →  Hi-Hat Closed   →  drums.hi_hat_closed
drums/029_808_Kick_2.ogg         →  808 Kick 2      →  drums.808_kick_2
```

- Un id no cambia una vez publicado, aunque cambie el nombre que se muestra: si se renombra un
  archivo después, la app tiene que seguir guardando su id de antes.
- Los cinco de Metronome (Knock, Woodblock, Marimba, Beep y Ping) no son grabaciones: los
  sintetiza [`generate.py`](generate.py), en esta carpeta, solo con Python y ffmpeg. Volver a
  ejecutarlo los escribe otra vez en `metronome/`. Salen de este repositorio, así que no tienen
  licencia de nadie más.
- Todos son Ogg Vorbis mono y están afinados en C4 (261,63 Hz), así que a esa frecuencia suenan
  tal como son ([ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)).
- Knock es el predeterminado: el set incorporado `knock` y el sonido propio, que lo usa en los
  tres papeles, acento, pulso y subdivisión (DATA-FORMAT §3).
- Los de Drum kit se renderizaron de TimGM6mb.sf2 (GPL-2); el origen, la licencia y el proceso
  van en `drums/CREDITS.txt` y `drums/LICENSE-GPL-2.txt` (`DI-5`,
  [ADR-0013](../../docs/adr/0013-open-source-and-licensing.md)). Los sonidos sin tono (aplausos,
  hi-hats cerrados, ride 808, Brush Snr 2) se movieron por la razón de su pico más bajo, no
  quedan afinados en C4.
