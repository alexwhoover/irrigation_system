#pragma once

#include <cstdint>
#include <string>

#include "lwip/apps/mqtt.h"
#include "lwip/ip_addr.h"

#include "RetryTimer.hpp"

/**
 * Publishes messages to an MQTT broker (Mosquitto on the Raspberry Pi) using
 * lwIP's MQTT client.
 *
 * Non-blocking like WifiLink: poll() (re)connects in the background while the
 * network is up. On connect it publishes a retained "online" to
 * `<topicPrefix>/status`, and registers a retained "offline" last-will there,
 * so subscribers can tell when the Pico has gone away.
 *
 * lwIP callbacks run in the CYW43 background context, so they only set flags;
 * logging ("# mqtt: ...") happens from poll() on the main loop.
 */
class MqttPublisher {
public:
    struct Config {
        const char* brokerIp;  // dotted IPv4, e.g. "192.168.40.153"
        uint16_t port;
        const char* clientId;  // also used as the device id in topics
        const char* user;
        const char* password;
    };

    /** Panics if the broker IP cannot be parsed or the client cannot be allocated. */
    explicit MqttPublisher(const Config& config);

    /** Connect or reconnect as needed. Call once per loop with the WiFi state. */
    void poll(uint32_t nowMs, bool networkUp);

    bool connected() const { return connected_; }

    /** Topic under this device, e.g. topic("readings") -> "irrigation/pico1/readings". */
    std::string topic(const char* leaf) const;

    /** QoS 0 publish. Returns false if not connected or lwIP rejected it (e.g. buffer full). */
    bool publish(const std::string& topic, const std::string& payload);

private:
    static void onConnection(mqtt_client_t* client, void* arg,
                             mqtt_connection_status_t status);

    static constexpr uint32_t kRetryIntervalMs = 10000;
    static constexpr uint16_t kKeepAliveS = 60;

    Config config_;
    std::string statusTopic_;
    ip_addr_t broker_;
    mqtt_client_t* client_;
    RetryTimer retry_{kRetryIntervalMs};

    // Written from the lwIP callback, read from the main loop.
    volatile bool connected_ = false;
    volatile bool connecting_ = false;
    volatile int lastStatus_ = -1;  // mqtt_connection_status_t, -1 = none yet
    int loggedStatus_ = -1;
};
