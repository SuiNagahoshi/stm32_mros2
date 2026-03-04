/* USER CODE BEGIN Header */
/**
 ******************************************************************************
  * File Name          : LWIP.c
  * Description        : This file provides initialization code for LWIP
  ******************************************************************************
  */
/* USER CODE END Header */

#include "lwip.h"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "ethernetif.h"
#include <string.h>

struct netif gnetif;
ip4_addr_t ipaddr;
ip4_addr_t netmask;
ip4_addr_t gw;

uint8_t IP_ADDRESS[4];
uint8_t NETMASK_ADDRESS[4];
uint8_t GATEWAY_ADDRESS[4];

static uint32_t s_last_link_poll_ms;

static void ethernet_link_status_updated(struct netif *netif)
{
  if (netif_is_link_up(netif)) {
    netif_set_up(netif);
  } else {
    netif_set_down(netif);
  }
}

void MX_LWIP_Init(void)
{
  IP_ADDRESS[0] = 192;
  IP_ADDRESS[1] = 168;
  IP_ADDRESS[2] = 0;
  IP_ADDRESS[3] = 103;

  NETMASK_ADDRESS[0] = 255;
  NETMASK_ADDRESS[1] = 255;
  NETMASK_ADDRESS[2] = 255;
  NETMASK_ADDRESS[3] = 0;

  GATEWAY_ADDRESS[0] = 0;
  GATEWAY_ADDRESS[1] = 0;
  GATEWAY_ADDRESS[2] = 0;
  GATEWAY_ADDRESS[3] = 0;

  lwip_init();

  IP4_ADDR(&ipaddr, IP_ADDRESS[0], IP_ADDRESS[1], IP_ADDRESS[2], IP_ADDRESS[3]);
  IP4_ADDR(&netmask, NETMASK_ADDRESS[0], NETMASK_ADDRESS[1], NETMASK_ADDRESS[2], NETMASK_ADDRESS[3]);
  IP4_ADDR(&gw, GATEWAY_ADDRESS[0], GATEWAY_ADDRESS[1], GATEWAY_ADDRESS[2], GATEWAY_ADDRESS[3]);

  netif_add(&gnetif, &ipaddr, &netmask, &gw, NULL, &ethernetif_init, &ethernet_input);
  netif_set_default(&gnetif);

  ethernet_link_check_state(&gnetif);
  ethernet_link_status_updated(&gnetif);
  netif_set_link_callback(&gnetif, ethernet_link_status_updated);

  s_last_link_poll_ms = HAL_GetTick();
}

void MX_LWIP_Process(void)
{
  ethernetif_input(&gnetif);
  sys_check_timeouts();

  const uint32_t now = HAL_GetTick();
  if ((now - s_last_link_poll_ms) >= 100U) {
    ethernet_link_check_state(&gnetif);
    s_last_link_poll_ms = now;
  }
}
