/* SPDX-License-Identifier: GPL-3.0-only
 * Battery management and charging detection for ARBI MIDI + SMK-37 */
#pragma once
#include <stdint.h>

/* Battery voltage levels (ADC 10-bit: 0..1023)
 * SMK-37 uses a voltage divider for battery monitoring on PB1
 * Typical lithium battery: 3.0V (empty) to 4.2V (full)
 * With divider, ADC ranges approximately:
 *   Empty: ~300 ADC (3.0V)
 *   Full:  ~430 ADC (4.2V) */
#define AM_BATT_EMPTY_ADC 300
#define AM_BATT_FULL_ADC  430
#define AM_BATT_LOW_THRESHOLD 15  /* battery % threshold for low warning */

/* Battery state structure */
typedef struct {
    uint16_t adc_raw;        /* raw ADC value (0..1023) */
    uint8_t percent;         /* calculated battery percentage (0..100) */
    uint8_t is_charging;     /* 1 if charging, 0 if on battery */
    uint8_t is_low;          /* 1 if battery % < AM_BATT_LOW_THRESHOLD */
    uint32_t last_sample_ms; /* timestamp of last sample */
} am_battery_state_t;

extern am_battery_state_t am_battery;

/* Initialize battery monitoring */
static inline void am_battery_init(void)
{
    am_battery.adc_raw = 0;
    am_battery.percent = 100;
    am_battery.is_charging = 0;
    am_battery.is_low = 0;
    am_battery.last_sample_ms = 0;
}

/* Update battery state from ADC reading
 * Call this when new battery ADC value is available (from fm1_an.batt) */
static inline void am_battery_update(uint16_t adc_value)
{
    int32_t range;
    int32_t percent;

    am_battery.adc_raw = adc_value;

    /* Calculate percentage: map ADC range to 0-100% */
    if (adc_value <= AM_BATT_EMPTY_ADC) {
        percent = 0;
    } else if (adc_value >= AM_BATT_FULL_ADC) {
        percent = 100;
    } else {
        range = AM_BATT_FULL_ADC - AM_BATT_EMPTY_ADC;
        percent = ((int32_t)adc_value - AM_BATT_EMPTY_ADC) * 100 / range;
    }

    am_battery.percent = (uint8_t)percent;
    am_battery.is_low = percent < AM_BATT_LOW_THRESHOLD;
}

