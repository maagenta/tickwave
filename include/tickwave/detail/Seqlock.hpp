#ifndef TICKWAVE_DETAIL_SEQLOCK_HPP
#define TICKWAVE_DETAIL_SEQLOCK_HPP

// How values cross between the control thread and the audio thread without a lock (ENGINE §3,
// R2). Not part of the API: the Metronome uses these, the app never does.

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <thread>
#include <type_traits>

namespace tickwave::detail {

// R2: an atomic that falls back to a lock would let the audio thread wait.
static_assert(std::atomic<std::uint32_t>::is_always_lock_free, "tickwave needs lock-free atomics");
static_assert(std::atomic<std::uint64_t>::is_always_lock_free, "tickwave needs lock-free atomics");

// A copy of a value, kept as relaxed atomic words. One thread can write it while another reads
// it with no data race; whether the copy read is whole is for the caller to check (Seqlock, Ring).
template <class T>
class AtomicCopy {
    static_assert(std::is_trivially_copyable_v<T>, "only plain values cross between threads");

public:
    void store(const T& value) noexcept {
        std::uint64_t words[kWords] = {};
        std::memcpy(words, &value, sizeof(T));
        for (std::size_t i = 0; i < kWords; ++i) {
            words_[i].store(words[i], std::memory_order_relaxed);
        }
    }

    void load(T& out) const noexcept {
        std::uint64_t words[kWords];
        for (std::size_t i = 0; i < kWords; ++i) {
            words[i] = words_[i].load(std::memory_order_relaxed);
        }
        std::memcpy(&out, words, sizeof(T));
    }

private:
    static constexpr std::size_t kWords = (sizeof(T) + 7) / 8;
    std::atomic<std::uint64_t> words_[kWords]{};
};

// One value, written by one thread at a time and read by any. The sequence number is odd while a
// write is under way and changes with every write, so a reader knows whether its copy is whole.
template <class T>
class Seqlock {
public:
    void write(const T& value) noexcept {
        const std::uint32_t s = seq_.load(std::memory_order_relaxed);
        seq_.store(s + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
        data_.store(value);
        seq_.store(s + 2, std::memory_order_release);
    }

    // false if a write crossed the copy; `out` is then left unchanged.
    bool tryRead(T& out) const noexcept {
        const std::uint32_t before = seq_.load(std::memory_order_acquire);
        if ((before & 1u) != 0) {
            return false;
        }
        T copy;
        data_.load(copy);
        std::atomic_thread_fence(std::memory_order_acquire);
        if (seq_.load(std::memory_order_relaxed) != before) {
            return false;
        }
        out = copy;
        return true;
    }

private:
    std::atomic<std::uint32_t> seq_{0};
    AtomicCopy<T> data_;
};

// The control thread's copy of a value, handed to the audio thread (ADR-0020 item 2): two slots
// and an atomic index. The writer fills the slot the reader is not meant to use and then points
// the index at it. The reader never waits: if the writer is filling the slot it reads, the reader
// keeps what it had and takes the value on its next try, the next block.
template <class T>
class Handoff {
public:
    // One writer at a time.
    void publish(const T& value) noexcept {
        const std::uint32_t next = newest_.load(std::memory_order_relaxed) ^ 1u;
        slots_[next].write(value);
        newest_.store(next, std::memory_order_release);
        published_.fetch_add(1, std::memory_order_release);
    }

    // How many values have been published.
    std::uint64_t getPublished() const noexcept {
        return published_.load(std::memory_order_acquire);
    }

    // The newest value, if one was published since `seen`; then `seen` moves up to it. false if
    // there is nothing new, or if it was being written: then nothing changes.
    bool take(std::uint64_t& seen, T& out) const noexcept {
        const std::uint64_t published = published_.load(std::memory_order_acquire);
        if (published == seen) {
            return false;
        }
        if (!slots_[newest_.load(std::memory_order_acquire)].tryRead(out)) {
            return false;
        }
        seen = published;
        return true;
    }

private:
    Seqlock<T> slots_[2];
    std::atomic<std::uint32_t> newest_{0};
    std::atomic<std::uint64_t> published_{0};
};

// A fixed ring of values: one writer at a time, readers on any thread. When it is full, a new
// value is written over the oldest; the writer never waits for room and never drops the new one.
template <class T, std::size_t N>
class Ring {
public:
    void clear() noexcept {
        begin();
        count_.store(0, std::memory_order_relaxed);
        end();
    }

    void push(const T& value) noexcept {
        begin();
        const std::uint64_t n = count_.load(std::memory_order_relaxed);
        slots_[n % N].store(value);
        count_.store(n + 1, std::memory_order_relaxed);
        end();
    }

    // Copies the newest values into `out`, oldest first, at most `max`; returns how many. Reads
    // again if a write crossed the copy, so every value copied is whole and they follow on.
    std::size_t copyNewest(T* out, std::size_t max) const noexcept {
        if (out == nullptr || max == 0) {
            return 0;
        }
        for (;;) {
            const std::uint32_t before = seq_.load(std::memory_order_acquire);
            if ((before & 1u) != 0) {
                std::this_thread::yield();  // a write is under way: a few hundred bytes
                continue;
            }
            const std::uint64_t n = count_.load(std::memory_order_relaxed);
            const std::size_t m = static_cast<std::size_t>(
                std::min<std::uint64_t>(n, std::min<std::uint64_t>(N, max)));
            for (std::size_t i = 0; i < m; ++i) {
                slots_[(n - m + i) % N].load(out[i]);
            }
            std::atomic_thread_fence(std::memory_order_acquire);
            if (seq_.load(std::memory_order_relaxed) == before) {
                return m;
            }
        }
    }

private:
    void begin() noexcept {
        const std::uint32_t s = seq_.load(std::memory_order_relaxed);
        seq_.store(s + 1, std::memory_order_relaxed);
        std::atomic_thread_fence(std::memory_order_release);
    }

    void end() noexcept {
        seq_.store(seq_.load(std::memory_order_relaxed) + 1, std::memory_order_release);
    }

    std::atomic<std::uint32_t> seq_{0};
    std::atomic<std::uint64_t> count_{0};
    AtomicCopy<T> slots_[N];
};

}  // namespace tickwave::detail

#endif  // TICKWAVE_DETAIL_SEQLOCK_HPP
