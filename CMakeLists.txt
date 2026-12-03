cmake_minimum_required(VERSION 3.16)
project(tickwave LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# A sanitizer for every target, to run the tests under it: thread (the tests that call from two
# threads, TESTING §3), address or undefined. Off by default.
set(TICKWAVE_SANITIZE "" CACHE STRING "Sanitizer to build with: thread, address, undefined, or empty")
if(TICKWAVE_SANITIZE)
    add_compile_options(-fsanitize=${TICKWAVE_SANITIZE} -fno-omit-frame-pointer -g)
    add_link_options(-fsanitize=${TICKWAVE_SANITIZE})
endif()

add_library(tickwave STATIC src/ClickLibrary.cpp src/FitLength.cpp src/Metronome.cpp src/Pattern.cpp
    src/PitchShift.cpp src/Resample.cpp src/SoundSet.cpp)
target_include_directories(tickwave PUBLIC include)
# Signalsmith Stretch: header-only, copied as is (third_party/signalsmith/README.md). SYSTEM, so
# tickwave's strict warnings do not apply to code that is not ours. PitchShift.cpp and FitLength.cpp
# use it.
target_include_directories(tickwave SYSTEM PRIVATE third_party/signalsmith)
target_compile_options(tickwave PRIVATE -Wall -Wextra -Wpedantic)

# stb_vorbis: Ogg Vorbis decoder, copied as is (third_party/stb_vorbis/README.md).
# Built apart so tickwave's strict warnings do not apply to code that is not ours.
add_library(stb_vorbis STATIC third_party/stb_vorbis/stb_vorbis.c)
target_include_directories(stb_vorbis SYSTEM INTERFACE third_party/stb_vorbis)
target_compile_definitions(stb_vorbis PUBLIC
    STB_VORBIS_NO_STDIO               # reads from memory only
    STB_VORBIS_NO_PUSHDATA_API        # decodes whole files only
    STB_VORBIS_NO_INTEGER_CONVERSION) # float output only
target_compile_options(stb_vorbis PRIVATE -w)
if(NOT APPLE AND NOT WIN32)
    target_link_libraries(stb_vorbis PRIVATE m)
endif()

# tickwave_ogg: optional. Turns an Ogg Vorbis file into mono floats; Metronome does not need it.
add_library(tickwave_ogg STATIC src/OggDecoder.cpp)
target_include_directories(tickwave_ogg PUBLIC include)
target_link_libraries(tickwave_ogg PRIVATE stb_vorbis)
target_compile_options(tickwave_ogg PRIVATE -Wall -Wextra -Wpedantic)

# tickwave_sync: optional. Where the music is at a frame, from the marks (ADR-0045). It makes no
# sound and needs nothing of the engine but its headers, so it builds alone: a web page loads it
# as a small WebAssembly module, without the engine.
add_library(tickwave_sync STATIC src/Sync.cpp)
target_include_directories(tickwave_sync PUBLIC include)
target_compile_options(tickwave_sync PRIVATE -Wall -Wextra -Wpedantic)

enable_testing()
add_executable(tickwave_tests tests/ClickLibraryTest.cpp)
target_link_libraries(tickwave_tests PRIVATE tickwave)
add_test(NAME click_library COMMAND tickwave_tests)

add_executable(tickwave_pitch_tests tests/PitchShiftTest.cpp)
target_link_libraries(tickwave_pitch_tests PRIVATE tickwave)
add_test(NAME pitch_shift COMMAND tickwave_pitch_tests)

# The marks and the timer (ADR-0021), Mute bars/beats (ADR-0025) and presets inside one run
# (ADR-0020). The marks test reads them from a second thread.
find_package(Threads REQUIRED)

add_executable(tickwave_marks_tests tests/MarksTest.cpp)
target_link_libraries(tickwave_marks_tests PRIVATE tickwave Threads::Threads)
target_compile_options(tickwave_marks_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME marks COMMAND tickwave_marks_tests)

add_executable(tickwave_mute_tests tests/MuteTest.cpp)
target_link_libraries(tickwave_mute_tests PRIVATE tickwave)
target_compile_options(tickwave_mute_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME mute COMMAND tickwave_mute_tests)

add_executable(tickwave_preset_tests tests/PresetTest.cpp)
target_link_libraries(tickwave_preset_tests PRIVATE tickwave)
target_compile_options(tickwave_preset_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME preset COMMAND tickwave_preset_tests)

# One channel and each sound in several lengths (ADR-0037).
add_executable(tickwave_one_channel_tests tests/OneChannelTest.cpp)
target_link_libraries(tickwave_one_channel_tests PRIVATE tickwave)
target_compile_options(tickwave_one_channel_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME one_channel COMMAND tickwave_one_channel_tests)

# The sound: SoundSet, setSound() and its preparation (ADR-0028 to ADR-0031).
add_executable(tickwave_sound_tests tests/SoundTest.cpp)
target_link_libraries(tickwave_sound_tests PRIVATE tickwave Threads::Threads)
target_compile_options(tickwave_sound_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sound COMMAND tickwave_sound_tests)

# The master volume, the mixer and the limiter (ENGINE §5).
add_executable(tickwave_mix_tests tests/MixTest.cpp)
target_link_libraries(tickwave_mix_tests PRIVATE tickwave)
target_compile_options(tickwave_mix_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME mix COMMAND tickwave_mix_tests)

# Previews, only while stopped (ADR-0023).
add_executable(tickwave_preview_tests tests/PreviewTest.cpp)
target_link_libraries(tickwave_preview_tests PRIVATE tickwave Threads::Threads)
target_compile_options(tickwave_preview_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME preview COMMAND tickwave_preview_tests)

# The prepared sound kept between launches (ADR-0038).
add_executable(tickwave_saved_sound_tests tests/SavedSoundTest.cpp)
target_link_libraries(tickwave_saved_sound_tests PRIVATE tickwave)
target_compile_options(tickwave_saved_sound_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME saved_sound COMMAND tickwave_saved_sound_tests)

# The speed trainer's step, setTempoAt (ADR-0022).
add_executable(tickwave_tempo_step_tests tests/TempoStepTest.cpp)
target_link_libraries(tickwave_tempo_step_tests PRIVATE tickwave)
target_compile_options(tickwave_tempo_step_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME tempo_step COMMAND tickwave_tempo_step_tests)

# 10 000 blocks with everything that can change while render() runs, and no allocation (R2).
add_executable(tickwave_allocation_tests tests/AllocationTest.cpp)
target_link_libraries(tickwave_allocation_tests PRIVATE tickwave)
target_compile_options(tickwave_allocation_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME allocation COMMAND tickwave_allocation_tests)

# The timing arithmetic and every click on its frame (ENGINE §4, ADR-0044, NF-1).
add_executable(tickwave_timing_tests tests/TimingTest.cpp)
target_link_libraries(tickwave_timing_tests PRIVATE tickwave)
target_compile_options(tickwave_timing_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME timing COMMAND tickwave_timing_tests)

# tickwave_sync alone: marks written by hand. It links tickwave_sync and Pattern.cpp, for
# Pattern::parse, and not the engine, which proves the library builds without it.
add_executable(tickwave_sync_alone_tests tests/SyncAloneTest.cpp src/Pattern.cpp)
target_link_libraries(tickwave_sync_alone_tests PRIVATE tickwave_sync)
target_compile_options(tickwave_sync_alone_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sync_alone COMMAND tickwave_sync_alone_tests)

# Where the music is at a frame, checked against the clicks tickwave renders (ADR-0045).
add_executable(tickwave_sync_tests tests/SyncTest.cpp)
target_link_libraries(tickwave_sync_tests PRIVATE tickwave_sync tickwave)
target_compile_options(tickwave_sync_tests PRIVATE -Wall -Wextra -Wpedantic)
add_test(NAME sync COMMAND tickwave_sync_tests)

add_executable(tickwave_ogg_tests tests/OggDecoderTest.cpp)
target_link_libraries(tickwave_ogg_tests PRIVATE tickwave_ogg)
target_compile_definitions(tickwave_ogg_tests PRIVATE
    TICKWAVE_TEST_DATA="${CMAKE_CURRENT_SOURCE_DIR}/tests/data")
add_test(NAME ogg_decoder COMMAND tickwave_ogg_tests)

# tickwave-cli: a metronome in the terminal (cli/docs/PROPERTIES-CLI.md). Off by default, so an app
# that adds tickwave never builds it nor gets miniaudio.
#     cmake -S . -B build-cli -DTICKWAVE_BUILD_CLI=ON -DCMAKE_BUILD_TYPE=Release
#     cmake --build build-cli --target tickwave-cli
option(TICKWAVE_BUILD_CLI "Build tickwave-cli, the terminal metronome" OFF)
# The output rates Knock comes prepared at, inside the binary. At any other, it prepares at start.
set(TICKWAVE_CLI_PREPARED_RATES 44100 48000 CACHE STRING "Rates Knock is prepared at, at build time")

if(TICKWAVE_BUILD_CLI)
    # miniaudio: the speaker output, for the CLI only (third_party/miniaudio/README.md). Built
    # apart, without tickwave's strict warnings. Only the device API: no decoders, no engine.
    add_library(miniaudio STATIC third_party/miniaudio/miniaudio.c)
    target_include_directories(miniaudio SYSTEM INTERFACE third_party/miniaudio)
    target_compile_definitions(miniaudio PUBLIC
        MA_NO_DECODING MA_NO_ENCODING MA_NO_GENERATION MA_NO_RESOURCE_MANAGER MA_NO_NODE_GRAPH
        MA_NO_ENGINE)
    target_compile_options(miniaudio PRIVATE -w)
    find_package(Threads REQUIRED)
    target_link_libraries(miniaudio PRIVATE Threads::Threads)
    if(APPLE)
        # Linked, not opened at run time: the frameworks show in `otool -L`, and it notarizes.
        target_compile_definitions(miniaudio PUBLIC MA_NO_RUNTIME_LINKING)
        target_link_libraries(miniaudio PUBLIC
            "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
    elseif(NOT WIN32)
        # ALSA and PulseAudio are opened at run time, whichever the system has.
        target_link_libraries(miniaudio PRIVATE ${CMAKE_DL_LIBS} m)
    endif()

    # Inside the binary: every built-in sound, and Knock prepared at build time. A small tool runs
    # setSound() and savePrepared() for each rate, and embed.cmake turns the bytes and the sounds
    # into embedded.cpp. Both run again when tickwave or a sound changes, so the bytes never fall
    # behind kPrepareVersion.
    set(cli_sounds_dir "${CMAKE_CURRENT_SOURCE_DIR}/sounds")
    file(GLOB cli_sounds CONFIGURE_DEPENDS "${cli_sounds_dir}/metronome/*.ogg" "${cli_sounds_dir}/drums/*.ogg")
    set(cli_knock "${cli_sounds_dir}/metronome/000_Knock.ogg")
    set(cli_out "${CMAKE_CURRENT_BINARY_DIR}/cli")
    add_executable(tickwave-cli-prepare cli/prepare.cpp)
    target_link_libraries(tickwave-cli-prepare PRIVATE tickwave tickwave_ogg)
    set(cli_prepared "")
    foreach(rate IN LISTS TICKWAVE_CLI_PREPARED_RATES)
        add_custom_command(OUTPUT "${cli_out}/knock_${rate}.bin"
            COMMAND ${CMAKE_COMMAND} -E make_directory "${cli_out}"
            COMMAND tickwave-cli-prepare "${cli_knock}" ${rate} "${cli_out}/knock_${rate}.bin"
            DEPENDS tickwave-cli-prepare "${cli_knock}"
            COMMENT "Preparing Knock at ${rate} Hz for tickwave-cli"
            VERBATIM)
        list(APPEND cli_prepared "${cli_out}/knock_${rate}.bin")
    endforeach()
    add_custom_command(OUTPUT "${cli_out}/embedded.cpp"
        COMMAND ${CMAKE_COMMAND} "-DOUT=${cli_out}/embedded.cpp" "-DSOUNDS_DIR=${cli_sounds_dir}"
            "-DBIN_DIR=${cli_out}" "-DRATES=${TICKWAVE_CLI_PREPARED_RATES}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cli/embed.cmake"
        DEPENDS ${cli_prepared} ${cli_sounds} cli/embed.cmake
        COMMENT "Embedding the built-in sounds in tickwave-cli"
        VERBATIM)

    # Everything the CLI does but the speaker and the terminal: the commands, the properties, the
    # speed trainer, the taps. A library of its own, so the tests can run it with no output.
    add_library(tickwave-cli-core STATIC
        cli/Session.cpp cli/Properties.cpp cli/PresetFile.cpp cli/PatternTools.cpp cli/SpeedTrainer.cpp
        cli/SoundFile.cpp "${cli_out}/embedded.cpp")
    target_include_directories(tickwave-cli-core PUBLIC cli)
    # nlohmann/json, to read --sound and the .tickwave file (third_party/nlohmann_json/README.md).
    # Header only; SYSTEM, so tickwave's strict warnings do not apply to it.
    target_include_directories(tickwave-cli-core SYSTEM PUBLIC third_party/nlohmann_json)
    target_link_libraries(tickwave-cli-core PUBLIC tickwave tickwave_ogg tickwave_sync)
    target_compile_options(tickwave-cli-core PRIVATE -Wall -Wextra -Wpedantic)

    add_executable(tickwave-cli cli/main.cpp cli/Console.cpp)
    target_link_libraries(tickwave-cli PRIVATE tickwave-cli-core miniaudio)
    target_compile_options(tickwave-cli PRIVATE -Wall -Wextra -Wpedantic)
    # Every library of ours is static already. On Linux the C++ runtime goes inside too; macOS
    # has no static libc++, and every Mac carries the system one.
    if(NOT APPLE AND NOT WIN32)
        target_link_options(tickwave-cli PRIVATE -static-libstdc++ -static-libgcc)
    endif()

    # The CLI's own tests: the pattern tools and the taps, the properties and the commands, and the
    # speed trainer against the engine.
    add_executable(tickwave_cli_pattern_tests tests/CliPatternTest.cpp)
    target_link_libraries(tickwave_cli_pattern_tests PRIVATE tickwave-cli-core)
    target_compile_options(tickwave_cli_pattern_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME cli_pattern COMMAND tickwave_cli_pattern_tests)

    add_executable(tickwave_cli_commands_tests tests/CliCommandsTest.cpp)
    target_link_libraries(tickwave_cli_commands_tests PRIVATE tickwave-cli-core)
    target_compile_options(tickwave_cli_commands_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME cli_commands COMMAND tickwave_cli_commands_tests)

    add_executable(tickwave_cli_speed_trainer_tests tests/CliSpeedTrainerTest.cpp)
    target_link_libraries(tickwave_cli_speed_trainer_tests PRIVATE tickwave-cli-core)
    target_compile_options(tickwave_cli_speed_trainer_tests PRIVATE -Wall -Wextra -Wpedantic)
    add_test(NAME cli_speed_trainer COMMAND tickwave_cli_speed_trainer_tests)
endif()
