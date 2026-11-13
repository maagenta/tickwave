#!/bin/sh
# Genera los OGG que usa tests/OggDecoderTest.cpp. Necesita ffmpeg con libvorbis.
#
# Cada clic es un seno de 1000 Hz de 30 ms que baja en línea recta hasta 0:
#   x(t) = 0.5 · sin(2π · 1000 · t) · (1 − t / 0.03)
# El test calcula la misma fórmula y compara el sonido decodificado con ella.
set -eu
cd "$(dirname "$0")"

CLICK='0.5*sin(2*PI*1000*t)*(1-t/0.03)'
# encode <fuente lavfi> <archivo de salida>
encode() {
    ffmpeg -loglevel error -y -f lavfi -i "$1" \
        -map_metadata -1 -fflags +bitexact -c:a libvorbis -q:a 6 "$2"
}

encode "aevalsrc=exprs=$CLICK:s=48000:d=0.03" click_mono_48k.ogg
encode "aevalsrc=exprs=$CLICK:s=44100:d=0.03" click_mono_44k.ogg
encode "aevalsrc=exprs=$CLICK|$CLICK:s=48000:d=0.03" click_stereo_48k.ogg
