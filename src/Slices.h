#pragma once

#include <functional>
#include <memory>

namespace demo {

// Long work on the main thread in slices, so that a loading screen draws in between. The work runs on a stack of its
// own and leaves it in breathe(). There is one thread: the work sees the thread it would see without this.
class Slices {
public:
    Slices();
    ~Slices(); // stops what still runs
    // Starts the work with the first run(). Where a system has no such stacks, run() does all of it at once.
    void start(std::function<void()> work);
    // Goes on for about `seconds`. False once the work has ended.
    bool run(double seconds);
    // Ends the work at its next breathe(), its destructors included.
    void stop();
    bool running() const;

    // Inside the work: back to run()'s caller if this slice's time is over, or in any case with `now`. Elsewhere and
    // in games without a loading screen it does nothing. Not inside a catch block or an autorelease pool.
    static void breathe(bool now = false);
    // The same while another thread compiles for the work, never stopped here. It waits a moment while the slice has
    // time left, so that a pipeline the driver has cached does not cost a frame, and outside the work.
    static void compiling();

    struct Stack; // of the running work
private:
    std::unique_ptr<Stack> m_stack;
};

} // namespace demo
