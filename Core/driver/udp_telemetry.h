#ifndef UDP_TELEMETRY_H
#define UDP_TELEMETRY_H

#include <stdbool.h>
#include <stdint.h>

#include "usb_ds4_host.h"

#ifdef __cplusplus
extern "C" {
#endif

void udp_telemetry_init(void);
void udp_telemetry_send(const ds4_state_t *state);
uint32_t udp_telemetry_get_tx_error_count(void);

#ifdef __cplusplus
}
#endif

#endif /* UDP_TELEMETRY_H */
