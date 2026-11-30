#ifndef LUMI_PERIPHERALS_H
#define LUMI_PERIPHERALS_H

#include <stdint.h>

typedef enum {
    TEST_UNCHECKED = 0,
    TEST_PASS,
    TEST_NOT_PRESENT,
    TEST_FAIL
} test_status_t;

typedef struct {
    test_status_t status;
    uint32_t value;
} peripheral_result_t;

void peripheral_init(void);
void peripheral_poll(void);
peripheral_result_t peripheral_adc_vbat(void);
peripheral_result_t peripheral_i2c_scan(void);
peripheral_result_t peripheral_sd_probe(void);
peripheral_result_t peripheral_qspi_status(void);
peripheral_result_t peripheral_usb_status(void);
void peripheral_audio_start(void);
void peripheral_audio_stop(void);
void peripheral_audio_service(void);
uint8_t peripheral_audio_running(void);

const char *peripheral_status_text(test_status_t status);

#endif
