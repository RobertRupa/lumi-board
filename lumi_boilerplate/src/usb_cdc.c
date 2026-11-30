#include "usb_cdc.h"

#include <stddef.h>

#include "tusb.h"

#define TUD_CDC_TOTAL_LENGTH (TUD_CONFIG_DESC_LEN + TUD_CDC_DESC_LEN)

uint32_t SystemCoreClock = 216000000U;

static const tusb_desc_device_t device_descriptor = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = TUSB_CLASS_MISC,
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = 0x1209,
    .idProduct = 0x5730,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1
};

static const uint8_t configuration_descriptor[] = {
    TUD_CONFIG_DESCRIPTOR(1, 2, 0, TUD_CDC_TOTAL_LENGTH,
                          TUSB_DESC_CONFIG_ATT_REMOTE_WAKEUP, 100),
    TUD_CDC_DESCRIPTOR(0, 4, 0x81, 8, 0x02, 0x82, 64)
};

static const char *const strings[] = {
    "Lunii Labs",
    "STM32F730 LVGL Diagnostics",
    "F730-DEMO-01",
    "USB CDC diagnostics"
};

static uint16_t string_descriptor[32];

const uint8_t *tud_descriptor_device_cb(void)
{
    return (const uint8_t *)&device_descriptor;
}

const uint8_t *tud_descriptor_configuration_cb(uint8_t index)
{
    (void)index;
    return configuration_descriptor;
}

const uint16_t *tud_descriptor_string_cb(uint8_t index, uint16_t langid)
{
    (void)langid;
    if (index == 0U) {
        string_descriptor[0] =
            (TUSB_DESC_STRING << 8U) | 4U;
        string_descriptor[1] = 0x0409U;
        return string_descriptor;
    }
    if (index > (sizeof(strings) / sizeof(strings[0]))) {
        return 0;
    }
    const char *text = strings[index - 1U];
    uint32_t length = 0U;
    while (text[length] != '\0' && length < 30U) {
        string_descriptor[length + 1U] = (uint8_t)text[length];
        ++length;
    }
    string_descriptor[0] =
        (uint16_t)((TUSB_DESC_STRING << 8U) | (2U * length + 2U));
    return string_descriptor;
}

void OTG_FS_IRQHandler(void)
{
    tud_int_handler(0);
}

void usb_cdc_init(void)
{
    tusb_init(0, NULL);
}

void usb_cdc_poll(void)
{
    tud_task();
    if (tud_cdc_connected() == 0U) {
        return;
    }
    uint8_t buffer[32];
    const uint32_t count = tud_cdc_read(buffer, sizeof(buffer));
    if (count != 0U) {
        tud_cdc_write(buffer, count);
        tud_cdc_write_flush();
    }
}

uint8_t usb_cdc_mounted(void)
{
    return (uint8_t)tud_mounted();
}
