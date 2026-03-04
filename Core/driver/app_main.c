#include "app_main.h"

#include <stdio.h>

#include "lwip.h"
#include "udp_telemetry.h"
#include "usb_ds4_host.h"

static uint32_t s_last_tx_ms;

void app_init(void)
{
  MX_LWIP_Init();
  usb_ds4_host_init();
  udp_telemetry_init();

  s_last_tx_ms = HAL_GetTick();
  printf("[APP] init complete\r\n");
}

void app_poll(void)
{
  usb_ds4_host_process();
  MX_LWIP_Process();

  const uint32_t now = HAL_GetTick();
  if ((now - s_last_tx_ms) >= 10U) {
    ds4_state_t state;
    if (usb_ds4_get_state(&state)) {
      udp_telemetry_send(&state);
    }
    s_last_tx_ms = now;
  }
}
