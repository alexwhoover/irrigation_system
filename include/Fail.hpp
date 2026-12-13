#pragma once

/**
 * Report an unrecoverable error (printf-style message) and never return.
 *
 * Platform-neutral code calls this instead of the Pico SDK's panic(), so it
 * can also be compiled and tested on a PC. The implementation is chosen at
 * link time:
 *   - firmware: src/Fail.cpp calls panic() (halts the Pico)
 *   - host tests: tests/FailHost.cpp throws std::runtime_error
 */
[[noreturn]] void fail(const char* format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 1, 2)))
#endif
    ;
