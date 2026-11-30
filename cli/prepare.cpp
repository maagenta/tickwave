// Build-time tool: prepares Knock at one output rate and writes savePrepared()'s bytes, for
// embed.cmake to put inside tickwave-cli. CMake runs it again whenever tickwave changes, so the
// bytes never fall behind kPrepareVersion.
//
//     tickwave-cli-prepare <Knock.ogg> <sampleRate> <out.bin>

#include "KnockSet.hpp"
#include "tickwave/Metronome.hpp"
#include "tickwave/OggDecoder.hpp"

#include <cstdio>
#include <cstdlib>
#include <exception>
#include <fstream>

int main(int argc, char** argv) {
    if (argc != 4) {
        std::fprintf(stderr, "uso: %s <Knock.ogg> <sampleRate> <salida.bin>\n", argv[0]);
        return 2;
    }
    try {
        const int sampleRate = std::atoi(argv[2]);
        tickwave::Metronome met;
        met.setSound(cli::knockSet(tickwave::load(argv[1]), sampleRate));
        const auto bytes = met.savePrepared();

        std::ofstream out(argv[3], std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!out) {
            std::fprintf(stderr, "no se pudo escribir %s\n", argv[3]);
            return 1;
        }
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    return 0;
}
