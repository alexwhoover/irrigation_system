#pragma once

#include <cstdint>

#include "RetryTimer.hpp"

/**
 * WiFi station connection on the Pico 2 W's CYW43 chip.
 *
 * Non-blocking: poll() is called once per sampling cycle and starts or
 * restarts the join in the background, so sensor sampling and USB CSV output
 * carry on even when the network is down. State changes are logged to stdout
 * as "# wifi: ..." lines (comments in the CSV stream).
 *
 * Constructing it initialises the CYW43 driver and lwIP (cyw43_arch_init);
 * create exactly one, early in main().
 */
class WifiLink {
public:
    /** `ssid` and `password` must outlive the WifiLink. Panics if the chip fails to init. */
    WifiLink(const char* ssid, const char* password);

    /** Advance the connection state machine. Returns true when connected with an IP. */
    bool poll(uint32_t nowMs);

private:
    // A join plus DHCP normally takes a few seconds; if we are still not up
    // after this long (or the join failed), start again.
    static constexpr uint32_t kRetryIntervalMs = 30000;

    const char* ssid_;
    const char* password_;
    RetryTimer retry_{kRetryIntervalMs};
    int loggedStatus_;
};
