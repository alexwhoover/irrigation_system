#include "WifiLink.hpp"

#include <cstdio>

#include "lwip/ip4_addr.h"
#include "lwip/netif.h"
#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

namespace {
const char* describe(int status) {
    switch (status) {
        case CYW43_LINK_DOWN: return "down";
        case CYW43_LINK_JOIN: return "joined, waiting for IP";
        case CYW43_LINK_NOIP: return "joined, no IP";
        case CYW43_LINK_UP: return "connected";
        case CYW43_LINK_FAIL: return "connection failed";
        case CYW43_LINK_NONET: return "network not found";
        case CYW43_LINK_BADAUTH: return "wrong password";
        default: return "unknown";
    }
}
}  // namespace

WifiLink::WifiLink(const char* ssid, const char* password)
    : ssid_(ssid), password_(password), loggedStatus_(CYW43_LINK_DOWN) {
    if (cyw43_arch_init() != 0) {
        panic("WifiLink: CYW43 init failed");
    }
    cyw43_arch_enable_sta_mode();
}

bool WifiLink::poll(uint32_t nowMs) {
    const int status = cyw43_tcpip_link_status(&cyw43_state, CYW43_ITF_STA);

    if (status != loggedStatus_) {
        loggedStatus_ = status;
        if (status == CYW43_LINK_UP) {
            std::printf("# wifi: connected to %s as %s\n", ssid_,
                        ip4addr_ntoa(netif_ip4_addr(&cyw43_state.netif[CYW43_ITF_STA])));
        } else {
            std::printf("# wifi: %s\n", describe(status));
        }
    }

    if (status == CYW43_LINK_UP) {
        retry_.reset();  // after a later drop, reconnect straight away
        return true;
    }

    // Down, failed, or a join that has been in progress too long.
    if (retry_.tryStart(nowMs)) {
        std::printf("# wifi: joining %s\n", ssid_);
        if (cyw43_arch_wifi_connect_async(ssid_, password_, CYW43_AUTH_WPA2_AES_PSK) != 0) {
            std::printf("# wifi: join request rejected\n");
        }
    }
    return false;
}
