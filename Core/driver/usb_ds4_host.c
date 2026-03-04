#include "usb_ds4_host.h"

#include <string.h>

#include "main.h"
#include "usbh_core.h"
#include "usbh_hid.h"

static USBH_HandleTypeDef s_usb_host;
static ds4_state_t s_state;

static void clear_state(void)
{
  memset(&s_state, 0, sizeof(s_state));
}

static void decode_dpad(uint8_t value, uint32_t *buttons)
{
  switch (value & 0x0FU) {
    case 0x0: *buttons |= DS4_BTN_DPAD_UP; break;
    case 0x1: *buttons |= DS4_BTN_DPAD_UP | DS4_BTN_DPAD_RIGHT; break;
    case 0x2: *buttons |= DS4_BTN_DPAD_RIGHT; break;
    case 0x3: *buttons |= DS4_BTN_DPAD_RIGHT | DS4_BTN_DPAD_DOWN; break;
    case 0x4: *buttons |= DS4_BTN_DPAD_DOWN; break;
    case 0x5: *buttons |= DS4_BTN_DPAD_DOWN | DS4_BTN_DPAD_LEFT; break;
    case 0x6: *buttons |= DS4_BTN_DPAD_LEFT; break;
    case 0x7: *buttons |= DS4_BTN_DPAD_LEFT | DS4_BTN_DPAD_UP; break;
    default: break;
  }
}

static void parse_ds4_report(const uint8_t *report, uint16_t len)
{
  if (report == NULL || len < 10U) {
    return;
  }

  if (report[0] != 0x01U) {
    return;
  }

  uint32_t buttons = 0U;

  s_state.lx = report[1];
  s_state.ly = report[2];
  s_state.rx = report[3];
  s_state.ry = report[4];

  const uint8_t b0 = report[5];
  const uint8_t b1 = report[6];
  const uint8_t b2 = report[7];

  decode_dpad(b0, &buttons);

  if (b0 & (1U << 4)) buttons |= DS4_BTN_SQUARE;
  if (b0 & (1U << 5)) buttons |= DS4_BTN_CROSS;
  if (b0 & (1U << 6)) buttons |= DS4_BTN_CIRCLE;
  if (b0 & (1U << 7)) buttons |= DS4_BTN_TRIANGLE;

  if (b1 & (1U << 0)) buttons |= DS4_BTN_L1;
  if (b1 & (1U << 1)) buttons |= DS4_BTN_R1;
  if (b1 & (1U << 2)) buttons |= DS4_BTN_L2_DIGITAL;
  if (b1 & (1U << 3)) buttons |= DS4_BTN_R2_DIGITAL;
  if (b1 & (1U << 4)) buttons |= DS4_BTN_SHARE;
  if (b1 & (1U << 5)) buttons |= DS4_BTN_OPTIONS;
  if (b1 & (1U << 6)) buttons |= DS4_BTN_L3;
  if (b1 & (1U << 7)) buttons |= DS4_BTN_R3;

  if (b2 & (1U << 0)) buttons |= DS4_BTN_PS;
  if (b2 & (1U << 1)) buttons |= DS4_BTN_TOUCHPAD;

  s_state.l2 = report[8];
  s_state.r2 = report[9];
  s_state.buttons = buttons;
}

static void usb_host_user_process(USBH_HandleTypeDef *phost, uint8_t id)
{
  (void)phost;

  switch (id) {
    case HOST_USER_CONNECTION:
      s_state.connected = false;
      break;
    case HOST_USER_DISCONNECTION:
      clear_state();
      break;
    case HOST_USER_CLASS_ACTIVE:
      s_state.connected = true;
      break;
    default:
      break;
  }
}

void usb_ds4_host_init(void)
{
  clear_state();

  if (USBH_Init(&s_usb_host, usb_host_user_process, HOST_HS) != USBH_OK) {
    Error_Handler();
  }

  if (USBH_RegisterClass(&s_usb_host, USBH_HID_CLASS) != USBH_OK) {
    Error_Handler();
  }

  if (USBH_Start(&s_usb_host) != USBH_OK) {
    Error_Handler();
  }
}

void usb_ds4_host_process(void)
{
  USBH_Process(&s_usb_host);
}

bool usb_ds4_get_state(ds4_state_t *out_state)
{
  if (out_state == NULL) {
    return false;
  }

  *out_state = s_state;
  return true;
}

void USBH_HID_EventCallback(USBH_HandleTypeDef *phost)
{
  if (phost == NULL || phost->pActiveClass == NULL || phost->pActiveClass->pData == NULL) {
    return;
  }

  HID_HandleTypeDef *hid = (HID_HandleTypeDef *)phost->pActiveClass->pData;
  if (hid->length == 0U) {
    return;
  }

  uint8_t report[64];
  const uint16_t read_len = (hid->length > sizeof(report)) ? sizeof(report) : hid->length;
  const uint16_t popped = USBH_HID_FifoRead(&hid->fifo, report, read_len);

  if (popped > 0U) {
    parse_ds4_report(report, popped);
    s_state.connected = true;
  }
}
