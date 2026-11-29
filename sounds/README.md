# Sonidos incorporados

Los sonidos grabados que trae la app para el sonido propio (Custom sound,
[ADR-0027](../../docs/adr/0027-custom-sound-recorded-sounds-and-my-sounds.md)): 9 del grupo
Metronome y 44 del grupo Drum kit. tickwave no los usa ni los lee: la app los lee con `load()` y
se los pasa a `setSound()` ([ADR-0028](../../docs/adr/0028-sound-reaches-tickwave-decoded.md),
[ADR-0031](../../docs/adr/0031-sound-loaded-and-prepared-ahead.md)). Están en este repositorio
mientras no se decida dónde viven para las tres apps
([ADR-0046](../../docs/adr/0046-apps-folder-one-per-platform-shared-c-bridge-esbuild.md), punto
abierto 2).

| Carpeta | Grupo en la pantalla | Empieza el id |
|---|---|---|
| `metronome/` | Metronome | `metronome.` |
| `drums/` | Drum kit | `drums.` |

Cada archivo se llama `NNN_Nombre.ogg`: `NNN` es su orden en la lista de la vista 5.2.2, y
`Nombre` es lo que muestra la pantalla. El id que guarda la app es el grupo y el nombre, en
minúsculas, con los espacios y los guiones como `_`
([DATA-FORMAT §3.2](../../docs/DATA-FORMAT.md#32-my-sounds)):

```
metronome/000_Clave ff.ogg        →  metronome.clave_ff
metronome/006_Hi-Hat Closed.ogg   →  metronome.hi_hat_closed
drums/029_808 Kick 2.ogg          →  drums.808_kick_2
```

- Un id no cambia una vez publicado, aunque cambie el nombre que se muestra: si se renombra un
  archivo después, la app tiene que seguir guardando su id de antes.
- Los dos grupos repiten cinco nombres (Cow Bell, Std Snr 1, Std Kick, Hi-Hat Closed y Hi-Hat
  Half-Open): el grupo los distingue.
- Todos son Ogg Vorbis mono y están afinados en C4 (261,63 Hz), así que a esa frecuencia suenan
  como se grabaron ([ADR-0030](../../docs/adr/0030-pitch-keeps-length-signalsmith-stretch.md)).
- Los del sonido propio por defecto son `metronome.clave_ff` para el acento, `metronome.wittner`
  para el pulso y `metronome.hi_hat_closed` para la subdivisión (DATA-FORMAT §3).
- Su origen y su licencia van en `ASSETS.md` antes de publicar la app (`DI-5`,
  [ADR-0013](../../docs/adr/0013-open-source-and-licensing.md)); todavía no está.
