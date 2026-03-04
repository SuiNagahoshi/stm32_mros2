/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * File Name          : LWIP.h
  * Description        : This file provides code for the configuration of the LWIP
  ******************************************************************************
  */
/* USER CODE END Header */

#ifndef __MX_LWIP_H
#define __MX_LWIP_H

#ifdef __cplusplus
extern "C" {
#endif

#include "lwip/opt.h"
#include "lwip/mem.h"
#include "lwip/memp.h"
#include "netif/etharp.h"
#include "lwip/netif.h"
#include "lwip/timeouts.h"
#include "ethernetif.h"

extern struct netif gnetif;
extern ETH_HandleTypeDef heth;

void MX_LWIP_Init(void);
void MX_LWIP_Process(void);

#ifdef __cplusplus
}
#endif

#endif /* __MX_LWIP_H */
