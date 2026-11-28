// The render loop allocates nothing (R2, ENGINE §5, TESTING §3 *Allocation*): 10 000 blocks with
// everything that can change while it runs, under an allocation counter.

#include "TestSupport.hpp"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <new>
#include <vector>

namespace {
std::atomic<bool> counting{false};
std::atomic<long> allocations{0};

void* allocate(std::size_t n) {
    if (counting.load(std::memory_order_relaxed)) {
        allocations.fetch_add(1, std::memory_order_relaxed);
    }
    if (void* p = std::malloc(n == 0 ? 1 : n)) {
        return p;
    }
    throw std::bad_alloc();
}
}  // namespace

void* operator new(std::size_t n) { return allocate(n); }
void* operator new[](std::size_t n) { return allocate(n); }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, std::size_t) noexcept { std::free(p); }
void operator delete[](void* p, std::size_t) noexcept { std::free(p); }

namespace {

using tickwave::At;
using tickwave::ClickType;
using tickwave::DecodedSound;
using tickwave::Mark;
using tickwave::Metronome;
using tickwave::SoundSet;

std::shared_ptr<const DecodedSound> tone(double hz, std::size_t frames) {
    auto d = std::make_shared<DecodedSound>();
    d->sampleRate = 48000;
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / 48000.0;
        d->samples.push_back(static_cast<float>(0.9 * std::exp(-t / 0.08) * std::sin(6.283185307179586 * hz * t)));
    }
    return d;
}

// Counted: what the audio thread does, and the calls documented as safe while it runs.
template <class F>
void counted(F f) {
    counting = true;
    f();
    counting = false;
}

void testTenThousandBlocksAllocateNothing() {
    Metronome m;
    const SoundSet sound{.accent = {.sample = tone(800, 19200), .hz = 600.0f},
                         .beat = {.sample = tone(1200, 9600), .gain = 0.7f},
                         .subdivision = {.sample = tone(2000, 4800), .gain = 0.45f, .lengthMs = 40.0f}};
    m.setSound(sound);
    m.setPattern(tickwave::Pattern::parse("[abc, [b, c], b, [b, c, c, c]]"));
    m.setTempo(tickwave::bpm(180));
    const tickwave::MuteSpec mute{.enabled = true,
                                  .regularBars = {.enabled = true, .playBars = 3, .muteBars = 1},
                                  .randomBars = {.enabled = true, .percent = 25, .increaseOverSeconds = 30},
                                  .randomBeats = {.enabled = true, .percent = 15},
                                  .seed = 3};
    tickwave::Preset preset = test::presetOf("[a, b, [b, c]]", 140);
    preset.countIn = {.enabled = true, .n = 1};
    const tickwave::Pattern dense =
        tickwave::Pattern::parse("[[a, c, b, c, b, c, b, c, b, c, b, c, b, c, b, c], abc]");
    std::vector<float> buf(4096);
    std::vector<Mark> marks(Metronome::kMaxMarks);
    std::int64_t beat = 2;
    bool finite = true;

    m.play();
    for (int i = 0; i < 10000; ++i) {
        if (i % 2000 == 1500) {
            // Stopped for a while: a preview, rendered as the output does, and the run again.
            // preview() and play() are the control thread's: not counted (preview() allocates).
            counted([&] { m.stop(); });
            m.preview(sound, static_cast<ClickType>(i % 3));
            for (int k = 0; k < 20 && m.isPreviewing(); ++k) {
                counted([&] { m.render(buf.data(), 512); });
            }
            m.previewSet(sound);
            while (m.isPreviewing()) {
                counted([&] { m.render(buf.data(), 777); });
            }
            m.play();
            beat = 2;
            continue;
        }
        counted([&] {
            if (i % 97 == 0) m.setMasterVolume(i % 194 == 0 ? 150 : 40);
            if (i % 61 == 0) m.setMixerFader(static_cast<ClickType>(i % 3), i % 150);
            if (i % 43 == 0) m.setTempo(tickwave::bpm(100 + i % 9 * 50));
            if (i % 89 == 0) m.setTempoPercent(70 + i % 4 * 20);
            if (i % 71 == 0) m.setPattern(i % 142 == 0 ? dense : tickwave::Pattern::parse("[a, b]"));
            if (i % 113 == 0) m.setMute(mute);
            if (i % 29 == 0 && m.setTempoAt(tickwave::bpm(120 + i % 5 * 30), beat + 4)) beat += 4;
            if (i % 211 == 0) m.cancelTempoAt();
            if (i % 300 == 100) m.startPreset(preset, i % 600 == 100 ? At::Now : At::EndOfBar);
            if (i % 300 == 200) m.cancelPending();
            if (i % 500 == 250) m.pause();
            if (i % 500 == 300) m.resume();
            m.render(buf.data(), i % 7 == 0 ? buf.size() : 64 + static_cast<std::size_t>(i % 5) * 50);
            (void)m.marks(marks.data(), marks.size());
        });
        for (float x : buf) finite = finite && std::isfinite(x) && std::fabs(x) <= 1.0f;
    }
    std::printf("10 000 blocks: %ld allocations\n", allocations.load());
    CHECK(allocations.load() == 0);
    CHECK(finite);
}

}  // namespace

int main() {
    testTenThousandBlocksAllocateNothing();
    return test::finish("allocation");
}
