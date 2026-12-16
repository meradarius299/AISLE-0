#pragma once
#include <chrono>
#include <thread>
#ifdef _WIN32
#ifdef GLFW_APIENTRY_DEFINED
#undef APIENTRY
#endif
#include <windows.h>
#endif

namespace gps {
class FrameLimiter {
    using Clock=std::chrono::steady_clock;
    Clock::time_point deadline{};
    int previousLimit=0;

#ifdef _WIN32
    // A normal Sleep can round a 4 ms frame up to a 15.6 ms scheduler tick.
    HANDLE timer=CreateWaitableTimerExW(nullptr,nullptr,CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
                                       TIMER_MODIFY_STATE | SYNCHRONIZE);
#endif
public:
    FrameLimiter()=default;
    FrameLimiter(const FrameLimiter&)=delete;
    FrameLimiter& operator=(const FrameLimiter&)=delete;
    ~FrameLimiter() {
#ifdef _WIN32
        if(timer) CloseHandle(timer);
#endif
    }

    void wait(Clock::time_point frameStart,int limit) {
        using namespace std::chrono;
        if(limit<=0) {
            previousLimit=0;
            return;
        }

        // Carry over scheduling jitter, but reset after a missed frame.
        const auto period=nanoseconds(1'000'000'000/limit);
        if(limit!=previousLimit || frameStart-deadline>=period)
            deadline=frameStart;
        previousLimit=limit;
        deadline+=period;
        const auto now=Clock::now();
        if(now>=deadline) {
            deadline=now;
            return;
        }

#ifdef _WIN32
        // Block for most of the remaining frame, then finish the short tail
        // against the same monotonic clock that measured the rendering work.
        const auto delay=duration_cast<nanoseconds>(deadline-now-microseconds(500));
        if(timer && delay.count()>=100) {
            LARGE_INTEGER due;
            due.QuadPart=-(delay.count()/100); // relative time in 100 ns units
            if(SetWaitableTimer(timer,&due,0,nullptr,nullptr,FALSE))
                WaitForSingleObject(timer,INFINITE);
        }
        while(Clock::now()<deadline) {
            if(timer) YieldProcessor();
            else std::this_thread::yield();
        }
#else
        std::this_thread::sleep_until(deadline);
#endif
    }
};
}
