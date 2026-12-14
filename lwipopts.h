#pragma once

// lwIP configuration for the Pico 2 W (pico_cyw43_arch_lwip_threadsafe_background).
// Based on the pico-examples defaults, plus the settings the MQTT client needs.

// --- Runtime model: no RTOS, lwIP driven from the CYW43 background context ---
#define NO_SYS 1
#define LWIP_SOCKET 0
#define LWIP_NETCONN 0

// --- Memory ---
#define MEM_LIBC_MALLOC 0
#define MEM_ALIGNMENT 4
#define MEM_SIZE 4000
#define MEMP_NUM_TCP_SEG 32
#define MEMP_NUM_ARP_QUEUE 10
#define PBUF_POOL_SIZE 24

// --- Protocols ---
#define LWIP_ARP 1
#define LWIP_ETHERNET 1
#define LWIP_ICMP 1
#define LWIP_RAW 1
#define LWIP_IPV4 1
#define LWIP_TCP 1
#define LWIP_UDP 1
#define LWIP_DNS 1
#define LWIP_DHCP 1
#define DHCP_DOES_ARP_CHECK 0
#define LWIP_DHCP_DOES_ACD_CHECK 0
#define LWIP_TCP_KEEPALIVE 1

#define TCP_MSS 1460
#define TCP_WND (8 * TCP_MSS)
#define TCP_SND_BUF (8 * TCP_MSS)
#define TCP_SND_QUEUELEN ((4 * (TCP_SND_BUF) + (TCP_MSS - 1)) / (TCP_MSS))

// --- Network interface ---
#define LWIP_NETIF_STATUS_CALLBACK 1
#define LWIP_NETIF_LINK_CALLBACK 1
#define LWIP_NETIF_HOSTNAME 1
#define LWIP_NETIF_TX_SINGLE_PBUF 1
#define LWIP_CHKSUM_ALGORITHM 3

// --- Stats off ---
#define MEM_STATS 0
#define SYS_STATS 0
#define MEMP_STATS 0
#define LINK_STATS 0

// --- MQTT client ---
// The MQTT client uses one extra lwIP timer (keep-alive / timeouts).
#define MEMP_NUM_SYS_TIMEOUT (LWIP_NUM_SYS_TIMEOUT_INTERNAL + 1)
// Default is 256 bytes; one readings payload is ~180 bytes per sensor
// (see JsonFormatter.hpp) plus topic and headers.
#define MQTT_OUTPUT_RINGBUF_SIZE 1024
#define MQTT_REQ_MAX_IN_FLIGHT 5
