/* SPDX-License-Identifier: GPL-3.0-only
 * Battery management implementation for ARBI MIDI */
#include "am_battery.h"

/* usb struct is defined globally in am_usb.c (included before this file in unity build).
 * We can reference it directly without redeclaring. */

/* Global battery state */
am_battery_state_t am_battery = {
    .adc_raw = 0,
    .percent = 100,
    .is_charging = 0,
    .is_low = 0,
    .last_sample_ms = 0
};

/* Call from firmware input scan when new battery ADC value arrives
 * This is called from fm1_input.h:501 where fm1_an.batt is set */
void am_battery_on_adc_update(uint16_t adc_value)
{
    am_battery_update(adc_value);
    /* Update charging status: check if USB is configured */
    am_battery.is_charging = usb.config ? 1 : 0;
}
