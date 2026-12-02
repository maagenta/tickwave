#!/bin/sh
# Makes the OGG files that tests/OggDecoderTest.cpp uses. Needs ffmpeg with libvorbis.
#
# Each click is a 30 ms, 1000 Hz sine that falls in a straight line to 0:
#   x(t) = 0.5 · sin(2π · 1000 · t) · (1 − t / 0.03)
# The test computes the same formula and compares the decoded sound with it.
set -eu
cd "$(dirname "$0")"

CLICK='0.5*sin(2*PI*1000*t)*(1-t/0.03)'
# encode <lavfi source> <output file>
encode() {
    ffmpeg -loglevel error -y -f lavfi -i "$1" \
        -map_metadata -1 -fflags +bitexact -c:a libvorbis -q:a 6 "$2"
}

encode "aevalsrc=exprs=$CLICK:s=48000:d=0.03" click_mono_48k.ogg
encode "aevalsrc=exprs=$CLICK:s=44100:d=0.03" click_mono_44k.ogg
encode "aevalsrc=exprs=$CLICK|$CLICK:s=48000:d=0.03" click_stereo_48k.ogg
# The click in the left channel only: mixed to mono it is half the click.
encode "aevalsrc=exprs=$CLICK|0:s=48000:d=0.03" click_left_48k.ogg
# Three channels (layout 3.0, which Vorbis allows): always rejected.
encode "aevalsrc=exprs=${CLICK}|${CLICK}|${CLICK}:s=48000:d=0.03:c=3.0" click_3ch_48k.ogg
