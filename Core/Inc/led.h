/*
 * led.h
 *
 * Decides what the LED shows. An error sequence always has priority; when it
 * ends, the LED returns to the selected mode.
 */

#ifndef INC_LED_H_
#define INC_LED_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum {
	LED_MODE_BLINK,  /* cyclic blinking and a double flash */
	LED_MODE_MANUAL, /* constant state set with a command */
	LED_MODE_PWM     /* brightness controlled with PWM */
} LedMode_t;

void Led_Init(void);

void Led_StartBlinking(void);
void Led_SetManual(bool on);
void Led_ToggleManual(void);
void Led_StartPwm(void);
void Led_SetPwmDuty(uint32_t percent); /* reached gradually */
void Led_SetPwmFrequency(uint32_t hz);
bool Led_ToggleFading(void); /* returns the new state */
void Led_ShowError(const char *symbols, uint32_t now);

LedMode_t Led_GetMode(void);
const char* Led_GetModeName(void);
bool Led_IsOn(void);

/* Cyclic tasks */
void Led_BlinkTask(uint32_t now);
void Led_DoubleFlashTask(uint32_t now);
void Led_PatternTask(uint32_t now);
void Led_RampTask(uint32_t now);

#endif /* INC_LED_H_ */
