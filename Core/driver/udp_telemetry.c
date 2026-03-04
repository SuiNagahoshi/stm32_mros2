#include "udp_telemetry.h"

#include <string.h>

#include "lwip/ip_addr.h"
#include "lwip/pbuf.h"
#include "lwip/udp.h"

#define TELEMETRY_PAYLOAD_SIZE 24U
#define TELEMETRY_REMOTE_PORT 5005U

static struct udp_pcb *s_pcb;
static ip_addr_t s_remote_ip;
static uint32_t s_seq;
static uint32_t s_tx_errors;

static uint16_t crc16_ccitt(const uint8_t *data, uint16_t len)
{
  uint16_t crc = 0xFFFFU;

  for (uint16_t i = 0; i < len; ++i) {
    crc ^= ((uint16_t)data[i] << 8);
    for (uint8_t bit = 0; bit < 8U; ++bit) {
      if ((crc & 0x8000U) != 0U) {
        crc = (uint16_t)((crc << 1) ^ 0x1021U);
      } else {
        crc <<= 1;
      }
    }
  }

  return crc;
}

void udp_telemetry_init(void)
{
  s_seq = 0U;
  s_tx_errors = 0U;
  s_pcb = udp_new_ip_type(IPADDR_TYPE_V4);

  IP4_ADDR(ip_2_ip4(&s_remote_ip), 192, 168, 0, 2);
}

void udp_telemetry_send(const ds4_state_t *state)
{
  if (s_pcb == NULL || state == NULL) {
    return;
  }

  struct pbuf *p = pbuf_alloc(PBUF_TRANSPORT, TELEMETRY_PAYLOAD_SIZE, PBUF_RAM);
  if (p == NULL) {
    s_tx_errors++;
    return;
  }

  uint8_t payload[TELEMETRY_PAYLOAD_SIZE] = {0};
  payload[0] = 'D';
  payload[1] = '4';
  payload[2] = 1U;
  payload[3] = state->connected ? 0x01U : 0x00U;

  payload[4] = (uint8_t)(s_seq & 0xFFU);
  payload[5] = (uint8_t)((s_seq >> 8) & 0xFFU);
  payload[6] = (uint8_t)((s_seq >> 16) & 0xFFU);
  payload[7] = (uint8_t)((s_seq >> 24) & 0xFFU);

  payload[8] = (uint8_t)(state->buttons & 0xFFU);
  payload[9] = (uint8_t)((state->buttons >> 8) & 0xFFU);
  payload[10] = (uint8_t)((state->buttons >> 16) & 0xFFU);
  payload[11] = (uint8_t)((state->buttons >> 24) & 0xFFU);

  payload[12] = state->lx;
  payload[13] = state->ly;
  payload[14] = state->rx;
  payload[15] = state->ry;
  payload[16] = state->l2;
  payload[17] = state->r2;

  const uint16_t crc = crc16_ccitt(payload, TELEMETRY_PAYLOAD_SIZE - 2U);
  payload[22] = (uint8_t)(crc & 0xFFU);
  payload[23] = (uint8_t)((crc >> 8) & 0xFFU);

  (void)memcpy(p->payload, payload, TELEMETRY_PAYLOAD_SIZE);

  if (udp_sendto(s_pcb, p, &s_remote_ip, TELEMETRY_REMOTE_PORT) != ERR_OK) {
    s_tx_errors++;
  } else {
    s_seq++;
  }

  pbuf_free(p);
}

uint32_t udp_telemetry_get_tx_error_count(void)
{
  return s_tx_errors;
}
