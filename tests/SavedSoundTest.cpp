// The prepared sound kept between launches: savePrepared() and setSound(set, saved) (ADR-0038,
// TESTING §3).

#include "TestSupport.hpp"

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <new>
#include <stdexcept>
#include <vector>

// The largest single allocation is tracked while `tracking` is on: forged bytes must never make
// tickwave allocate more than they hold.
namespace {
std::atomic<bool> tracking{false};
std::atomic<std::size_t> largest{0};

void* allocate(std::size_t n) {
    if (tracking.load(std::memory_order_relaxed)) {
        std::size_t was = largest.load(std::memory_order_relaxed);
        while (n > was && !largest.compare_exchange_weak(was, n)) {
        }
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

using Bytes = std::vector<std::uint8_t>;
using tickwave::ClickType;
using tickwave::DecodedSound;
using tickwave::Metronome;
using tickwave::SoundSet;

// The bytes of the default set as tickwave prepares it with kPrepareVersion 1: their CRC-32, the
// last four bytes. If this test fails while kPrepareVersion has not changed, the preparation
// changed and kPrepareVersion must be raised, or kept files would play an old sound. Made on the
// development Mac; other compilers or maths libraries can round differently.
constexpr std::uint32_t kGoldenVersion = 1;
constexpr std::uint32_t kGoldenCrc = 0x194315C4u;

std::uint32_t crc32(const std::uint8_t* data, std::size_t size) {
    std::uint32_t c = 0xFFFFFFFFu;
    for (std::size_t i = 0; i < size; ++i) {
        c ^= data[i];
        for (int k = 0; k < 8; ++k) c = (c & 1u) != 0 ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xFFFFFFFFu;
}

// Writes the right CRC-32 at the end of `b`, as a forger who knows the format would.
void reseal(Bytes& b) {
    const std::uint32_t c = crc32(b.data(), b.size() - 4);
    for (int i = 0; i < 4; ++i) b[b.size() - 4 + i] = static_cast<std::uint8_t>(c >> (8 * i));
}

void put32(Bytes& b, std::size_t at, std::uint32_t v) {
    for (int i = 0; i < 4; ++i) b[at + i] = static_cast<std::uint8_t>(v >> (8 * i));
}

std::uint32_t get32(const Bytes& b, std::size_t at) {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= static_cast<std::uint32_t>(b[at + i]) << (8 * i);
    return v;
}

std::shared_ptr<const DecodedSound> tone(double hz, int rate, std::size_t frames) {
    auto d = std::make_shared<DecodedSound>();
    d->sampleRate = rate;
    for (std::size_t i = 0; i < frames; ++i) {
        const double t = static_cast<double>(i) / rate;
        d->samples.push_back(static_cast<float>(0.6 * std::exp(-t / 0.05) * std::sin(6.283185307179586 * hz * t)));
    }
    return d;
}

// A Custom sound: recorded sounds, one pitched, one cut, one at another rate.
SoundSet custom() {
    static const auto a = tone(900, 48000, 9600);
    static const auto b = tone(1200, 44100, 4410);
    static const auto c = tone(2000, 48000, 2400);
    return SoundSet{.sampleRate = 48000,
                    .accent = {.sample = a, .hz = 523.25f},
                    .beat = {.sample = b, .gain = 0.7f},
                    .subdivision = {.sample = c, .gain = 0.45f, .lengthMs = 20.0f}};
}

std::vector<float> runOf(Metronome& m) {
    m.setPattern(tickwave::Pattern::parse("[abc, [b, c], b, [b, c, c, c]]"));
    m.setTempo(tickwave::bpm(173));
    m.play();
    return test::renderAll(m, 3 * 48000, 512);
}

// Whether `bytes` are taken for `set`, and whether that threw. ClickLibrary::restore() is what
// setSound(set, bytes) asks first; when it refuses, setSound() prepares, which is slow, so the
// thousands of bad bytes below go to it directly.
bool restoreWith(const SoundSet& set, const Bytes& bytes, bool& threw) {
    threw = false;
    try {
        return tickwave::ClickLibrary::restore(set, bytes) != nullptr;
    } catch (...) {
        threw = true;
        return false;
    }
}

void testTheBytesGiveTheSameSound() {
    // The second launch: the same output, sample for sample, without preparing.
    Metronome first;
    first.setSound(custom());
    const Bytes saved = first.savePrepared();
    const auto expected = runOf(first);

    Metronome second;
    CHECK(second.setSound(custom(), saved));
    CHECK(second.savePrepared() == saved);
    CHECK(runOf(second) == expected);
    CHECK(second.getSound().accent.hz == 523.25f);
}

void testTheDefaultSetIsAboutThirtyFourKilobytes() {
    Metronome m;
    const Bytes saved = m.savePrepared();
    std::printf("default set: %zu bytes, CRC-32 %08X\n", saved.size(), get32(saved, saved.size() - 4));
    CHECK(saved.size() > 30000 && saved.size() < 40000);
    CHECK(std::memcmp(saved.data(), "TWPS", 4) == 0);
    CHECK(get32(saved, 4) == 1);  // the format
}

void testAnyChangeOfWhatIsPreparedPreparesAgain() {
    Metronome first;
    first.setSound(custom());
    const Bytes saved = first.savePrepared();

    std::vector<SoundSet> changed;
    auto with = [&](auto change) {
        SoundSet s = custom();
        change(s);
        changed.push_back(s);
    };
    with([](SoundSet& s) {  // one sample, under the same object as far as the app knows
        auto d = std::make_shared<DecodedSound>(*s.beat.sample);
        d->samples[100] += 0.001f;
        s.beat.sample = d;
    });
    with([](SoundSet& s) { s.accent.hz = 523.0f; });
    with([](SoundSet& s) { s.subdivision.lengthMs = 21.0f; });
    with([](SoundSet& s) { s.sampleRate = 44100; });
    with([](SoundSet& s) {  // the file's rate
        auto d = std::make_shared<DecodedSound>(*s.accent.sample);
        d->sampleRate = 44100;
        s.accent.sample = d;
    });
    for (const SoundSet& s : changed) {
        Metronome m;
        CHECK(!m.setSound(s, saved));
        Metronome fresh;
        fresh.setSound(s);
        CHECK(m.savePrepared() == fresh.savePrepared());  // prepared as setSound(s) prepares
    }
}

void testAGainIsNotPartOfThePreparation() {
    // The gains are applied when mixing: the same bytes serve, and the new gain is heard.
    Metronome first;
    first.setSound(custom());
    const Bytes saved = first.savePrepared();
    SoundSet quieter = custom();
    quieter.accent.gain = 0.25f;
    Metronome m;
    CHECK(m.setSound(quieter, saved));
    Metronome fresh;
    fresh.setSound(quieter);
    CHECK(runOf(m) == runOf(fresh));
}

void testBadBytesNeverThrowAndPrepareAgain() {
    Metronome first;
    first.setSound(custom());
    const Bytes saved = first.savePrepared();
    bool threw = false;
    int accepted = 0;
    int threwCount = 0;
    auto tryBytes = [&](const Bytes& b) {
        if (restoreWith(custom(), b, threw)) ++accepted;
        if (threw) ++threwCount;
    };

    tryBytes({});
    // Cut short: every length near both ends, and one in every 97 in between.
    for (std::size_t n = 0; n < saved.size(); n = n < 64 || n + 64 > saved.size() ? n + 1 : n + 97) {
        tryBytes(Bytes(saved.begin(), saved.begin() + static_cast<std::ptrdiff_t>(n)));
    }
    // Longer: one byte too many.
    Bytes longer = saved;
    longer.push_back(0);
    tryBytes(longer);
    // One bit flipped: every bit of the first 64 bytes and of the CRC, and one byte in 101.
    for (std::size_t at = 0; at < saved.size(); at = at < 64 || at + 8 > saved.size() ? at + 1 : at + 101) {
        for (int bit = 0; bit < 8; ++bit) {
            Bytes b = saved;
            b[at] ^= static_cast<std::uint8_t>(1u << bit);
            tryBytes(b);
        }
    }
    CHECK(accepted == 0);
    CHECK(threwCount == 0);

    // Through setSound(): false, no throw, and the sound it leaves is the one setSound() prepares.
    for (const Bytes& b : {Bytes{}, Bytes(saved.begin(), saved.begin() + 1000), longer}) {
        Metronome m;
        CHECK(!m.setSound(custom(), b));
        CHECK(m.savePrepared() == saved);
    }
    Metronome m;
    Bytes bad = saved;
    bad[200] ^= 0x10;
    CHECK(!m.setSound(custom(), bad));
    CHECK(m.savePrepared() == saved);
}

void testForgedBytesAreRefused() {
    // Bytes with a right CRC-32, made by someone who knows the format.
    Metronome first;
    first.setSound(custom());
    const Bytes saved = first.savePrepared();
    bool threw = false;

    Bytes version = saved;
    put32(version, 4, 2);  // another format
    reseal(version);
    CHECK(!restoreWith(custom(), version, threw));
    CHECK(!threw);

    Bytes print = saved;
    print[8] ^= 1;  // another fingerprint: made from another sound, or by another kPrepareVersion
    reseal(print);
    CHECK(!restoreWith(custom(), print, threw));
    CHECK(!threw);

    Bytes rate = saved;
    put32(rate, 16, 44100);
    reseal(rate);
    CHECK(!restoreWith(custom(), rate, threw));

    // A length that claims 2^31 samples: refused, with nothing that size allocated.
    Bytes huge = saved;
    put32(huge, 24, 0x7FFFFFFFu);  // the length of the accent's version 0
    reseal(huge);
    largest = 0;
    tracking = true;
    const bool used = restoreWith(custom(), huge, threw);
    tracking = false;
    CHECK(!used);
    CHECK(!threw);
    CHECK(largest.load() < 4u * 1024 * 1024);

    // A count of versions that claims four billion.
    Bytes many = saved;
    put32(many, 20, 0xFFFFFFFFu);
    reseal(many);
    largest = 0;
    tracking = true;
    CHECK(!restoreWith(custom(), many, threw));
    tracking = false;
    CHECK(largest.load() < 4u * 1024 * 1024);

    // Samples changed, CRC made right: every mark, length and check still matches, so tickwave
    // takes them, as it would any bytes it gave out itself. Only preparing again could tell; the
    // checks are against damage and against bytes made from another sound, not against someone
    // who writes the app's private cache on purpose.
    Bytes samples = saved;
    samples[40] ^= 0x01;
    reseal(samples);
    CHECK(restoreWith(custom(), samples, threw));
    CHECK(!threw);
}

void testAnInvalidSetThrowsEvenWithGoodBytes() {
    Metronome first;
    first.setSound(custom());
    const Bytes saved = first.savePrepared();
    SoundSet bad = custom();
    bad.beat.hz = 5.0f;
    Metronome m;
    bool threw = false;
    try {
        (void)m.setSound(bad, saved);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
    CHECK(m.getSound().sampleRate == 48000);
    CHECK(m.getSound().beat.hz == tickwave::kC4Hz);  // the default sound stays
}

void testTheGoldenBytes() {
    Metronome m;
    const Bytes saved = m.savePrepared();
    const std::uint32_t crc = get32(saved, saved.size() - 4);
    if (tickwave::kPrepareVersion == kGoldenVersion) {
        CHECK(crc == kGoldenCrc);
    }
}

}  // namespace

int main() {
    testTheBytesGiveTheSameSound();
    testTheDefaultSetIsAboutThirtyFourKilobytes();
    testAnyChangeOfWhatIsPreparedPreparesAgain();
    testAGainIsNotPartOfThePreparation();
    testBadBytesNeverThrowAndPrepareAgain();
    testForgedBytesAreRefused();
    testAnInvalidSetThrowsEvenWithGoodBytes();
    testTheGoldenBytes();
    return test::finish("saved_sound");
}
