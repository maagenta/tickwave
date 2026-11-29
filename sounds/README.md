# Sonidos incorporados

Los sonidos que trae la app para el sonido propio (Custom sound,
[ADR-0027](../../docs/adr/0027-custom-sound-recorded-sounds-and-my-sounds.md)): 9 del grupo
Metronome y 45 del grupo Drum kit. tickwave no los usa ni los lee: la app los lee con `load()` y
se los pasa a `setSound()` ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md),
[ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)). Están en este repositorio
mientras no se decida dónde viven para las tres apps
([ADR-0046](../../docs/adr/0046-apps-folder-one-per-platform-shared-c-bridge-esbuild.md), punto
abierto 2).

| Carpeta | Grupo en la pantalla | Empieza el id |
|---|---|---|
| `metronome/` | Metronome | `metronome.` |
| `drums/` | Drum kit | `drums.` |

Cada archivo se llama `NNN_Nombre.ogg`, con `_` en lugar de los espacios: `NNN` es su orden en la
lista de la vista 5.2.2, y `Nombre` es lo que muestra la pantalla, con espacios donde el archivo
lleva `_`. El id que guarda la app es el grupo y el nombre, en minúsculas, con los guiones también
como `_` ([DATA-FORMAT §3.2](../../docs/DATA-FORMAT.md#32-my-sounds)):

```
metronome/000_Woodblock.ogg      →  Woodblock       →  metronome.woodblock
metronome/001_Clave.ogg          →  Clave           →  metronome.clave
drums/013_Hi-Hat_Closed.ogg      →  Hi-Hat Closed   →  drums.hi_hat_closed
drums/029_808_Kick_2.ogg         →  808 Kick 2      →  drums.808_kick_2
```

- Un id no cambia una vez publicado, aunque cambie el nombre que se muestra: si se renombra un
  archivo después, la app tiene que seguir guardando su id de antes.
- Cow Bell está en los dos grupos, con dos grabaciones distintas: el grupo las distingue
  (`metronome.cow_bell` y `drums.cow_bell`).
- Woodblock, Marimba, Beep, Ping y Knock (Metronome 000 y 005–008) no son grabaciones: los
  sintetiza [`generar.py`](generar.py), en esta carpeta, solo con Python y ffmpeg. Volver a
  ejecutarlo los escribe otra vez en `metronome/`. Salen de este repositorio, así que no tienen
  licencia de nadie más.
- Todos son Ogg Vorbis mono y están afinados en C4 (261,63 Hz), así que a esa frecuencia suenan
  como se grabaron ([ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)).
- Los del sonido propio por defecto son `metronome.woodblock` para el acento, `metronome.wittner`
  para el pulso y `drums.hi_hat_closed` para la subdivisión (DATA-FORMAT §3).
- Su origen y su licencia van en `ASSETS.md` antes de publicar la app (`DI-5`,
  [ADR-0013](../../docs/adr/0013-open-source-and-licensing.md)); todavía no está.
