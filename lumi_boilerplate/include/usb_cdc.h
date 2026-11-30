#ifndef LUMI_USB_CDC_H
#define LUMI_USB_CDC_H

#include <stdint.h>

void usb_cdc_init(void);
void usb_cdc_poll(void);
uint8_t usb_cdc_mounted(void);

#endif
