#include "Fail.hpp"

#include <cstdarg>
#include <cstdio>

#include "pico/stdlib.h"

void fail(const char* format, ...) {
    char message[160];
    va_list args;
    va_start(args, format);
    std::vsnprintf(message, sizeof(message), format, args);
    va_end(args);
    panic("%s", message);
}
