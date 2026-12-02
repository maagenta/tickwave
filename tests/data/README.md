# Test data

The OGG files in this folder are made by `make_fixtures.sh` with ffmpeg and libvorbis from a
formula. They are our own: there is no third-party audio (ADR-0013 §4). If the formula is changed, it has to be
changed in `tests/OggDecoderTest.cpp` too.

| File | Content | What for |
|---|---|---|
| `click_mono_48k.ogg` | 30 ms click, 1000 Hz, mono, 48 kHz (1440 samples) | It decodes right: sample rate, length, shape and first frame |
| `click_mono_44k.ogg` | The same click at 44.1 kHz (1323 samples) | The sample rate comes out as the file's, not converted |
| `click_stereo_48k.ogg` | The same click in stereo | It is rejected without `Channels::MixDown`; with it, the click comes out |
| `click_left_48k.ogg` | The click in the left channel and silence in the right | With `Channels::MixDown` the average comes out: half the click |
| `click_3ch_48k.ogg` | The same click in three channels | It is always rejected: more than two channels |
