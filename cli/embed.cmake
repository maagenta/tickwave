# Writes embedded.cpp: every built-in sound, by its id, and Knock prepared at each rate, as byte
# arrays, for Embedded.hpp. Run by CMakeLists.txt at build time:
#
#     cmake -DOUT=<embedded.cpp> -DSOUNDS_DIR=<sounds> -DBIN_DIR=<dir> "-DRATES=44100;48000" -P embed.cmake
#
# BIN_DIR holds knock_<rate>.bin, written by tickwave-cli-prepare. The ids follow sounds/README.md:
# the group and the name, in lower case, with `_` for the hyphens too: drums/013_Hi-Hat_Closed.ogg
# is drums.hi_hat_closed.

function(byte_array name file out_var)
    file(READ "${file}" hex HEX)
    string(LENGTH "${hex}" length)
    if(length EQUAL 0)
        message(FATAL_ERROR "${file} está vacío")
    endif()
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," hex "${hex}")
    # 32 bytes per line (5 characters each), so the file stays readable in an editor.
    string(REGEX REPLACE "((0x..,){32})" "\\1\n    " hex "${hex}")
    set(${out_var} "alignas(4) const std::uint8_t ${name}[] = {\n    ${hex}\n};\n" PARENT_SCOPE)
endfunction()

set(body "")
set(sounds "")
set(ids "")
set(knock "")
set(index 0)
foreach(group metronome drums)
    file(GLOB files "${SOUNDS_DIR}/${group}/*.ogg")  # sorted, so in the order of their NNN
    foreach(file IN LISTS files)
        get_filename_component(name "${file}" NAME_WE)
        # Only the leading NNN_: REGEX REPLACE would match ^ again after each replacement, and
        # 031_808_Clap would lose its 808 too.
        string(REGEX REPLACE "^[0-9]+_(.*)$" "\\1" name "${name}")
        string(TOLOWER "${name}" name)
        string(REPLACE "-" "_" name "${name}")
        set(id "${group}.${name}")
        if(id IN_LIST ids)
            message(FATAL_ERROR "Dos sonidos con el id ${id}")
        endif()
        list(APPEND ids "${id}")

        byte_array(kSound${index} "${file}" array)
        string(APPEND body "${array}\n")
        string(APPEND sounds "    {\"${id}\", {kSound${index}, sizeof kSound${index}}},\n")
        if(id STREQUAL "metronome.knock")
            set(knock "kSound${index}")
        endif()
        math(EXPR index "${index} + 1")
    endforeach()
endforeach()
if(knock STREQUAL "")
    message(FATAL_ERROR "No está metronome.knock en ${SOUNDS_DIR}/metronome")
endif()

set(prepared "")
foreach(rate IN LISTS RATES)
    byte_array(kKnock${rate} "${BIN_DIR}/knock_${rate}.bin" array)
    string(APPEND body "${array}\n")
    string(APPEND prepared "    {${rate}, {kKnock${rate}, sizeof kKnock${rate}}},\n")
endforeach()

# With no rates, no array: C++ has no empty ones, and the span stays empty.
if(prepared STREQUAL "")
    set(prepared_array "")
    set(prepared_span "extern const std::span<const Prepared> knockPrepared{};")
else()
    set(prepared_array "const Prepared kPrepared[] = {\n${prepared}};\n")
    set(prepared_span "extern const std::span<const Prepared> knockPrepared{kPrepared};")
endif()

file(WRITE "${OUT}.tmp"
"// Written by cli/embed.cmake at build time. Do not edit.

#include \"Embedded.hpp\"

namespace cli::embedded {
namespace {

${body}const Sound kSounds[] = {
${sounds}};

${prepared_array}
}  // namespace

extern const std::span<const Sound> builtInSounds{kSounds};
extern const std::span<const std::uint8_t> knockOgg{${knock}, sizeof ${knock}};
${prepared_span}

}  // namespace cli::embedded
")
# Only touch embedded.cpp when it changes, so unchanged sounds do not recompile it.
file(COPY_FILE "${OUT}.tmp" "${OUT}" ONLY_IF_DIFFERENT)
file(REMOVE "${OUT}.tmp")
