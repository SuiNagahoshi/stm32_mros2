#ifndef USB_DS4_HOST_H
#define USB_DS4_HOST_H

#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  DS4_BTN_DPAD_UP = (1u << 0),
  DS4_BTN_DPAD_RIGHT = (1u << 1),
  DS4_BTN_DPAD_DOWN = (1u << 2),
  DS4_BTN_DPAD_LEFT = (1u << 3),
  DS4_BTN_SQUARE = (1u << 4),
  DS4_BTN_CROSS = (1u << 5),
  DS4_BTN_CIRCLE = (1u << 6),
  DS4_BTN_TRIANGLE = (1u << 7),
  DS4_BTN_L1 = (1u << 8),
  DS4_BTN_R1 = (1u << 9),
  DS4_BTN_L3 = (1u << 10),
  DS4_BTN_R3 = (1u << 11),
  DS4_BTN_SHARE = (1u << 12),
  DS4_BTN_OPTIONS = (1u << 13),
  DS4_BTN_PS = (1u << 14),
  DS4_BTN_TOUCHPAD = (1u << 15),
  DS4_BTN_L2_DIGITAL = (1u << 16),
  DS4_BTN_R2_DIGITAL = (1u << 17),
} ds4_button_bits_t;

typedef struct {
  bool connected;
  uint32_t buttons;
  uint8_t lx;
  uint8_t ly;
  uint8_t rx;
  uint8_t ry;
  uint8_t l2;
  uint8_t r2;
} ds4_state_t;

void usb_ds4_host_init(void);
void usb_ds4_host_process(void);
bool usb_ds4_get_state(ds4_state_t *out_state);

#ifdef __cplusplus
}
#endif

#endif /* USB_DS4_HOST_H */
