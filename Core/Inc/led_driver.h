/*
 * led_driver.h
 *
 * Hardware access for the LED LD2 (PA5). The pin works either as a GPIO output
 * or as the PWM output TIM2_CH1.
 */

#ifndef INC_LED_DRIVER_H_
#define INC_LED_DRIVER_H_

#include <stdbool.h>
#include <stdint.h>

void LedDriver_Init(void);
void LedDriver_SetState(bool on);          /* switches the pin to GPIO */
void LedDriver_SetDuty(uint32_t percent);  /* switches the pin to PWM */
void LedDriver_SetFrequency(uint32_t hz);

#endif /* INC_LED_DRIVER_H_ */
