// De mentira: lo justo de lwip/dhcp.h (ESP-IDF v6.1).
#pragma once
#include <stdint.h>

struct netif {
    void *client_data[1];
};
struct dhcp {
    uint32_t offered_t0_lease;  // segundos que dura el préstamo
};
#define netif_dhcp_data(netif) ((struct dhcp *)(netif)->client_data[0])
