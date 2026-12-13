// Host (PC) implementation of fail(): throw so tests can assert on it.
#include "Fail.hpp"

#include <cstdarg>
#include <cstdio>
#include <stdexcept>

void fail(const char* format, ...) {
    char message[160];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    throw std::runtime_error(message);
}
