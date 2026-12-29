#if defined(__APPLE__)
#define _XOPEN_SOURCE 700
#define _DARWIN_C_SOURCE
#include <TargetConditionals.h>
#endif

#include "Slices.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <exception>
#include <thread>
#include <utility>

// On iOS swapcontext can return without entering the loader. No studio
// is made, and stop() then waits forever. Use the inline path there.
#if (defined(__APPLE__) && TARGET_OS_OSX) || (defined(__linux__) && !defined(__EMSCRIPTEN__))
#define CRUISER_SLICES 1
#include <ucontext.h>
#endif

#if defined(__clang__)
#pragma clang diagnostic ignored "-Wdeprecated-declarations" // ucontext on Apple platforms
#endif

namespace demo {
namespace {
using Clock = std::chrono::steady_clock;
#if CRUISER_SLICES
struct Stopped {};
thread_local Slices::Stack* g_running = nullptr; // whose stack this is
#endif
} // namespace

struct Slices::Stack {
    std::function<void()> work;
    std::exception_ptr failure;
    Clock::time_point until;
    bool ended = false, stopping = false, begun = false;
#if CRUISER_SLICES
    static constexpr std::size_t kBytes = 8u << 20; // as the main thread's
    // Zeros above the stack. Metal takes a backtrace when it makes a command queue (MetalFX's upscaler has one), and the
    // walk reads the record past the first frame: with nothing mapped there it crashed, a zero ends it.
    static constexpr std::size_t kEnd = 256;
    std::unique_ptr<std::byte[]> memory{new std::byte[kBytes + kEnd]};
    Stack() { std::memset(memory.get() + kBytes, 0, kEnd); }
    ucontext_t caller{}, inside{};

    static void enter(unsigned high, unsigned low) {
        auto* s = reinterpret_cast<Stack*>(std::uintptr_t(std::uint64_t(high) << 32 | low));
        try {
            if (!s->stopping) s->work();
        } catch (const Stopped&) {
        } catch (...) { s->failure = std::current_exception(); }
        s->ended = true;
        swapcontext(&s->inside, &s->caller);
    }
#endif
};

Slices::Slices() = default;
Slices::~Slices() { stop(); }

void Slices::start(std::function<void()> work) {
    stop();
    m_stack = std::make_unique<Stack>();
    m_stack->work = std::move(work);
}

bool Slices::running() const { return m_stack != nullptr; }

bool Slices::run(double seconds) {
    if (!m_stack) return false;
    Stack& s = *m_stack;
#if CRUISER_SLICES
    if (!s.begun) {
        s.begun = true;
        getcontext(&s.inside);
        s.inside.uc_stack.ss_sp = s.memory.get();
        s.inside.uc_stack.ss_size = Stack::kBytes;
        s.inside.uc_link = nullptr;
        const auto self = std::uint64_t(reinterpret_cast<std::uintptr_t>(&s));
        makecontext(&s.inside, reinterpret_cast<void (*)()>(&Stack::enter), 2, unsigned(self >> 32), unsigned(self));
    }
    s.until = Clock::now() + std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(seconds));
    g_running = &s;
    swapcontext(&s.caller, &s.inside);
    g_running = nullptr;
    if (!s.ended) return true;
#else
    (void)seconds;
    s.work();
#endif
    const std::exception_ptr failure = s.failure;
    m_stack.reset();
    if (failure) std::rethrow_exception(failure);
    return false;
}

void Slices::stop() {
    if (!m_stack) return;
    m_stack->stopping = true;
    if (m_stack->begun)
        while (run(0)) {}
    m_stack.reset();
}

void Slices::breathe(bool now) {
#if CRUISER_SLICES
    Stack* s = g_running;
    if (!s || (!now && !s->stopping && Clock::now() < s->until)) return;
    if (!s->stopping) swapcontext(&s->inside, &s->caller);
    if (s->stopping) throw Stopped{};
#else
    (void)now;
#endif
}

void Slices::compiling() {
#if CRUISER_SLICES
    Stack* s = g_running;
    if (s && !s->stopping && Clock::now() >= s->until) {
        swapcontext(&s->inside, &s->caller);
        return;
    }
#endif
    std::this_thread::sleep_for(std::chrono::microseconds(50));
}

} // namespace demo
