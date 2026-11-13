# Datos de los tests

Los OGG de esta carpeta los genera `make_fixtures.sh` con ffmpeg y libvorbis a partir de una
fórmula. Son propios: no hay audio de terceros (ADR-0013 §4). Si se cambia la fórmula, hay que
cambiarla también en `tests/OggDecoderTest.cpp`.

| Archivo | Contenido | Para qué |
|---|---|---|
| `click_mono_48k.ogg` | Clic de 30 ms, 1000 Hz, mono, 48 kHz (1440 muestras) | Decodifica bien: frecuencia, longitud, forma y primer frame |
| `click_mono_44k.ogg` | El mismo clic a 44,1 kHz (1323 muestras) | La frecuencia sale la del archivo, sin convertir |
| `click_stereo_48k.ogg` | El mismo clic en estéreo | Se rechaza: tickwave solo usa sonidos mono |
