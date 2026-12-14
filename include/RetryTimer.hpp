#pragma once

#include <cstdint>

/**
 * Rate-limits retries of something that can fail (WiFi join, MQTT connect).
 *
 * tryStart() returns true on the first call and then at most once per
 * interval, recording that an attempt was made. Times are ms since boot;
 * unsigned subtraction keeps this correct across the 32-bit wraparound.
 */
class RetryTimer {
public:
    explicit constexpr RetryTimer(uint32_t intervalMs) : intervalMs_(intervalMs) {}

    bool tryStart(uint32_t nowMs) {
        if (started_ && nowMs - lastStartMs_ < intervalMs_) {
            return false;
        }
        started_ = true;
        lastStartMs_ = nowMs;
        return true;
    }

    /** Forget the last attempt, so the next tryStart() succeeds immediately. */
    void reset() { started_ = false; }

private:
    uint32_t intervalMs_;
    uint32_t lastStartMs_ = 0;
    bool started_ = false;
};
