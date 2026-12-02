#ifndef TICKWAVE_CLI_AUDIO_SHARED_HPP
#define TICKWAVE_CLI_AUDIO_SHARED_HPP

// What the audio thread and the control thread share, apart from the Metronome itself.
//
//   - play() and stop() must not run while render() does (PROPERTIES §13.4). The device stays
//     open the whole time, so a preview can sound while stopped, and this flag keeps them apart:
//     the control thread takes it for the length of the call, and the audio thread, which may
//     never wait, writes silence for that block if it finds it taken.
//   - The pan is the output's (SN-6): it is applied when going from mono to stereo.
//   - The frames rendered since play() are what the marks count, so the control thread knows
//     where the run is. The latency is how far behind that the speaker is.

#include <atomic>
#include <chrono>
#include <cstdint>
#include <thread>

namespace cli {

struct AudioShared {
    std::atomic_flag busy;
    std::atomic<int> pan{0};                  // -100 left, 0 centre, 100 right
    std::atomic<std::int64_t> frames{0};      // rendered since the last play()
    std::int64_t latencyFrames = 0;           // what the output still holds, set before it starts

    // Audio thread: true if it may call render(); then it must call leave().
    bool tryEnter() noexcept { return !busy.test_and_set(std::memory_order_acquire); }
    void leave() noexcept { busy.clear(std::memory_order_release); }

    // Control thread: runs `body` while render() is not running.
    template <class Body>
    void exclusive(Body&& body) {
        while (!tryEnter()) std::this_thread::sleep_for(std::chrono::microseconds(100));
        struct Leave {
            AudioShared& shared;
            ~Leave() { shared.leave(); }
        } leave{*this};
        body();
    }
};

}  // namespace cli

#endif  // TICKWAVE_CLI_AUDIO_SHARED_HPP
