#include "MqttPublisher.hpp"

#include <cstdio>

#include "pico/cyw43_arch.h"
#include "pico/stdlib.h"

namespace {
constexpr char kTopicRoot[] = "irrigation/";
constexpr char kOnline[] = "online";
constexpr char kOffline[] = "offline";

const char* describe(int status) {
    switch (status) {
        case MQTT_CONNECT_ACCEPTED: return "connected";
        case MQTT_CONNECT_REFUSED_PROTOCOL_VERSION: return "refused: protocol version";
        case MQTT_CONNECT_REFUSED_IDENTIFIER: return "refused: client id";
        case MQTT_CONNECT_REFUSED_SERVER: return "refused: server unavailable";
        case MQTT_CONNECT_REFUSED_USERNAME_PASS: return "refused: bad username or password";
        case MQTT_CONNECT_REFUSED_NOT_AUTHORIZED_: return "refused: not authorised";
        case MQTT_CONNECT_DISCONNECTED: return "disconnected";
        case MQTT_CONNECT_TIMEOUT: return "timed out";
        default: return "unknown";
    }
}
}  // namespace

MqttPublisher::MqttPublisher(const Config& config)
    : config_(config), statusTopic_(topic("status")) {
    if (!ipaddr_aton(config_.brokerIp, &broker_)) {
        panic("MqttPublisher: bad broker IP '%s'", config_.brokerIp);
    }
    cyw43_arch_lwip_begin();
    client_ = mqtt_client_new();
    cyw43_arch_lwip_end();
    if (client_ == nullptr) {
        panic("MqttPublisher: out of memory");
    }
}

std::string MqttPublisher::topic(const char* leaf) const {
    return std::string(kTopicRoot) + config_.clientId + "/" + leaf;
}

void MqttPublisher::onConnection(mqtt_client_t* client, void* arg,
                                 mqtt_connection_status_t status) {
    auto* self = static_cast<MqttPublisher*>(arg);
    self->lastStatus_ = status;
    self->connecting_ = false;
    self->connected_ = (status == MQTT_CONNECT_ACCEPTED);
    if (self->connected_) {
        // Already in the lwIP context here, so no lwip_begin/end.
        mqtt_publish(client, self->statusTopic_.c_str(), kOnline, sizeof(kOnline) - 1,
                     1, 1, nullptr, nullptr);
    }
}

void MqttPublisher::poll(uint32_t nowMs, bool networkUp) {
    const int status = lastStatus_;
    if (status != loggedStatus_) {
        loggedStatus_ = status;
        std::printf("# mqtt: %s\n", describe(status));
    }

    if (connected_ || connecting_ || !networkUp || !retry_.tryStart(nowMs)) {
        return;
    }

    mqtt_connect_client_info_t info = {};
    info.client_id = config_.clientId;
    info.client_user = config_.user;
    info.client_pass = config_.password;
    info.keep_alive = kKeepAliveS;
    info.will_topic = statusTopic_.c_str();
    info.will_msg = kOffline;
    info.will_qos = 1;
    info.will_retain = 1;

    std::printf("# mqtt: connecting to %s:%u\n", config_.brokerIp, config_.port);
    connecting_ = true;
    cyw43_arch_lwip_begin();
    const err_t err = mqtt_client_connect(client_, &broker_, config_.port,
                                          &MqttPublisher::onConnection, this, &info);
    cyw43_arch_lwip_end();
    if (err != ERR_OK) {
        connecting_ = false;
        std::printf("# mqtt: connect failed to start (lwIP error %d)\n", err);
    }
}

bool MqttPublisher::publish(const std::string& topic, const std::string& payload) {
    if (!connected_) {
        return false;
    }
    cyw43_arch_lwip_begin();
    const err_t err = mqtt_publish(client_, topic.c_str(), payload.data(),
                                   static_cast<u16_t>(payload.size()), 0, 0,
                                   nullptr, nullptr);
    cyw43_arch_lwip_end();
    return err == ERR_OK;
}
