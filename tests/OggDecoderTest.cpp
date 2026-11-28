#include "tickwave/OggDecoder.hpp"

#include <cmath>
#include <cstddef>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

// The fixtures are made by tests/data/make_fixtures.sh. TICKWAVE_TEST_DATA is set by CMake.
#ifndef TICKWAVE_TEST_DATA
#error "TICKWAVE_TEST_DATA must point to tests/data"
#endif

namespace {

int failures = 0;

#define CHECK(cond)                                                        \
    do {                                                                   \
        if (!(cond)) {                                                     \
            std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);    \
            ++failures;                                                    \
        }                                                                  \
    } while (0)

constexpr double kPi = 3.141592653589793238462643383279502884;

std::vector<unsigned char> readFixture(const char* name) {
    const std::string path = std::string(TICKWAVE_TEST_DATA) + "/" + name;
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        std::printf("FAIL cannot open %s\n", path.c_str());
        ++failures;
        return {};
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The click make_fixtures.sh encodes: 0.5 · sin(2π · 1000 · t) · (1 − t / 0.03), 30 ms.
std::vector<float> expectedClick(int sampleRate) {
    const auto frames = static_cast<std::size_t>(std::lround(sampleRate * 0.03));
    std::vector<float> out(frames);
    for (std::size_t n = 0; n < frames; ++n) {
        const double t = static_cast<double>(n) / sampleRate;
        out[n] = static_cast<float>(0.5 * std::sin(2.0 * kPi * 1000.0 * t) * (1.0 - t / 0.03));
    }
    return out;
}

// Normalised correlation of two sounds of the same length: 1.0 is the same shape.
// A shift of one frame at 48 kHz already drops a 1000 Hz tone to about 0.991.
double correlation(const std::vector<float>& a, const std::vector<float>& b) {
    double ab = 0.0, aa = 0.0, bb = 0.0;
    for (std::size_t i = 0; i < a.size() && i < b.size(); ++i) {
        ab += static_cast<double>(a[i]) * b[i];
        aa += static_cast<double>(a[i]) * a[i];
        bb += static_cast<double>(b[i]) * b[i];
    }
    return ab / std::sqrt(aa * bb);
}

bool throwsInvalid(const std::vector<unsigned char>& bytes) {
    try {
        (void)tickwave::decodeOgg(bytes.data(), bytes.size());
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

// The same click comes back: same rate, same length, same shape, on the same frames.
void checkClick(const char* fixture, int sampleRate) {
    const auto bytes = readFixture(fixture);
    const tickwave::DecodedSound sound = tickwave::decodeOgg(bytes.data(), bytes.size());
    const std::vector<float> expected = expectedClick(sampleRate);

    CHECK(sound.sampleRate == sampleRate);
    // Exactly as long as what was encoded: the encoder's padding at the end is dropped.
    CHECK(sound.samples.size() == expected.size());

    float peak = 0.0f;
    for (const float s : sound.samples) {
        CHECK(std::isfinite(s));
        peak = std::fmax(peak, std::fabs(s));
    }
    // The click's peak is about 0.496; lossy coding moves it a little, not much.
    CHECK(peak > 0.45f && peak < 0.55f);
    // Same shape and not shifted by even one frame.
    CHECK(correlation(sound.samples, expected) > 0.995);
}

void testDecodesMonoClickAt48k() { checkClick("click_mono_48k.ogg", 48000); }

void testDecodesMonoClickAt44k() { checkClick("click_mono_44k.ogg", 44100); }

void testStartsOnItsFirstFrame() {
    // The first crest of a 1000 Hz tone at 48 kHz is frame 12: no silence was added in front.
    const auto bytes = readFixture("click_mono_48k.ogg");
    const tickwave::DecodedSound sound = tickwave::decodeOgg(bytes.data(), bytes.size());
    std::size_t crest = 0;
    for (std::size_t i = 0; i < 24 && i < sound.samples.size(); ++i) {
        if (sound.samples[i] > sound.samples[crest]) {
            crest = i;
        }
    }
    CHECK(crest >= 11 && crest <= 13);
}

void testStereoIsRejected() {
    CHECK(throwsInvalid(readFixture("click_stereo_48k.ogg")));
}

void testEmptyInputIsRejected() {
    CHECK(throwsInvalid({}));
    bool threw = false;
    try {
        (void)tickwave::decodeOgg(nullptr, 100);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

void testNotOggIsRejected() {
    // The first bytes of a WAV file.
    const std::vector<unsigned char> wav = {'R', 'I', 'F', 'F', 0x24, 0, 0, 0,
                                            'W', 'A', 'V', 'E', 'f', 'm', 't', ' '};
    CHECK(throwsInvalid(wav));
}

void testCutHeadersAreRejected() {
    // An Ogg file cut before its headers end cannot be decoded at all.
    auto bytes = readFixture("click_mono_48k.ogg");
    bytes.resize(100);
    CHECK(throwsInvalid(bytes));
}

// ---- Channels::MixDown and load() (ADR-0028 item 7, ADR-0031 item 2) ----

tickwave::DecodedSound mixedDown(const char* fixture) {
    const auto bytes = readFixture(fixture);
    return tickwave::decodeOgg(bytes.data(), bytes.size(), tickwave::Channels::MixDown);
}

void testMixDownAveragesTheTwoChannels() {
    // The same click in both channels: the average is the click.
    const tickwave::DecodedSound both = mixedDown("click_stereo_48k.ogg");
    const std::vector<float> expected = expectedClick(48000);
    CHECK(both.sampleRate == 48000);
    CHECK(both.samples.size() == expected.size());
    CHECK(correlation(both.samples, expected) > 0.995);

    // The click on the left and silence on the right: half the click, same shape.
    const tickwave::DecodedSound left = mixedDown("click_left_48k.ogg");
    CHECK(left.samples.size() == expected.size());
    CHECK(correlation(left.samples, expected) > 0.99);
    float peak = 0.0f;
    for (const float x : left.samples) {
        peak = std::fmax(peak, std::fabs(x));
    }
    CHECK(peak > 0.22f && peak < 0.28f);  // half of about 0.496
}

void testMixDownLeavesMonoAlone() {
    const auto bytes = readFixture("click_mono_48k.ogg");
    const auto a = tickwave::decodeOgg(bytes.data(), bytes.size());
    const auto b = tickwave::decodeOgg(bytes.data(), bytes.size(), tickwave::Channels::MixDown);
    CHECK(a.samples == b.samples);
}

void testThreeChannelsAreAlwaysRejected() {
    const auto bytes = readFixture("click_3ch_48k.ogg");
    CHECK(throwsInvalid(bytes));
    bool threw = false;
    try {
        (void)tickwave::decodeOgg(bytes.data(), bytes.size(), tickwave::Channels::MixDown);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

void testLoadReadsAFileAndMixesItDown() {
    const std::string path = std::string(TICKWAVE_TEST_DATA) + "/click_left_48k.ogg";
    const std::shared_ptr<const tickwave::DecodedSound> fromFile = tickwave::load(path.c_str());
    const auto bytes = readFixture("click_left_48k.ogg");
    const std::shared_ptr<const tickwave::DecodedSound> fromBytes = tickwave::load(bytes.data(), bytes.size());
    CHECK(fromFile != nullptr && fromBytes != nullptr);
    CHECK(fromFile->sampleRate == 48000);
    CHECK(fromFile->samples == fromBytes->samples);
    CHECK(fromFile->samples == mixedDown("click_left_48k.ogg").samples);
}

void testLoadRejectsWhatDecodeOggRejects() {
    auto throws = [](auto f) {
        try {
            f();
        } catch (const std::invalid_argument&) {
            return true;
        }
        return false;
    };
    const std::string missing = std::string(TICKWAVE_TEST_DATA) + "/no_such_file.ogg";
    CHECK(throws([&] { (void)tickwave::load(missing.c_str()); }));
    CHECK(throws([] { (void)tickwave::load(static_cast<const char*>(nullptr)); }));
    const auto three = readFixture("click_3ch_48k.ogg");
    CHECK(throws([&] { (void)tickwave::load(three.data(), three.size()); }));
    const std::vector<unsigned char> junk = {'n', 'o', 't', ' ', 'o', 'g', 'g'};
    CHECK(throws([&] { (void)tickwave::load(junk.data(), junk.size()); }));
}

}  // namespace

int main() {
    testDecodesMonoClickAt48k();
    testDecodesMonoClickAt44k();
    testStartsOnItsFirstFrame();
    testStereoIsRejected();
    testEmptyInputIsRejected();
    testNotOggIsRejected();
    testCutHeadersAreRejected();
    testMixDownAveragesTheTwoChannels();
    testMixDownLeavesMonoAlone();
    testThreeChannelsAreAlwaysRejected();
    testLoadReadsAFileAndMixesItDown();
    testLoadRejectsWhatDecodeOggRejects();

    if (failures == 0) {
        std::printf("All tickwave_ogg tests passed\n");
        return 0;
    }
    std::printf("%d check(s) failed\n", failures);
    return 1;
}
