/*
 * led.c
 *
 * Decides what the LED shows.
 */

#include "led.h"

#include "led_driver.h"
#include "led_pattern.h"

#define DOUBLE_FLASH ".."

static LedMode_t mode;
static LedPattern_t error;

/* LED_MODE_BLINK */
static bool blink_on;
static LedPattern_t double_flash;

/* LED_MODE_MANUAL */
static bool manual_on;

/* LED_MODE_PWM, all values in percent */
static uint32_t duty;
static uint32_t target_duty;
static bool fading;
static bool fading_up;

/* State selected by the mode, regardless of a running error sequence */
static bool IsModeOn(void) {
	switch (mode) {
	case LED_MODE_MANUAL:
		return manual_on;
	case LED_MODE_PWM:
		return duty > 0U;
	default:
		return LedPattern_IsActive(&double_flash) ? double_flash.on : blink_on;
	}
}

static void Refresh(void) {
	if (mode == LED_MODE_PWM && !LedPattern_IsActive(&error)) {
		LedDriver_SetDuty(duty);
	} else {
		LedDriver_SetState(Led_IsOn());
	}
}

void Led_Init(void) {
	LedPattern_Stop(&error);
	LedDriver_Init();
	Led_StartBlinking();
}

void Led_StartBlinking(void) {
	mode = LED_MODE_BLINK;
	blink_on = false;
	LedPattern_Stop(&double_flash);
	Refresh();
}

void Led_SetManual(bool on) {
	mode = LED_MODE_MANUAL;
	manual_on = on;
	Refresh();
}

void Led_ToggleManual(void) {
	Led_SetManual(!IsModeOn());
}

void Led_StartPwm(void) {
	if (mode != LED_MODE_PWM) {
		mode = LED_MODE_PWM;
		duty = 0;
	}
	fading = false;
	Refresh();
}

void Led_SetPwmDuty(uint32_t percent) {
	target_duty = percent;
}

void Led_SetPwmFrequency(uint32_t hz) {
	LedDriver_SetFrequency(hz);
	/* The compare value depends on the length of the period */
	Refresh();
}

bool Led_ToggleFading(void) {
	fading = !fading;
	fading_up = false;
	return fading;
}

void Led_ShowError(const char *symbols, uint32_t now) {
	LedPattern_Start(&error, symbols, now);
	Refresh();
}

LedMode_t Led_GetMode(void) {
	return mode;
}

const char* Led_GetModeName(void) {
	switch (mode) {
	case LED_MODE_MANUAL:
		return "manual";
	case LED_MODE_PWM:
		return fading ? "pwm-fade" : "pwm";
	default:
		return "blink";
	}
}

bool Led_IsOn(void) {
	return LedPattern_IsActive(&error) ? error.on : IsModeOn();
}

void Led_BlinkTask(uint32_t now) {
	(void) now;
	/* The double flash would not be recognisable together with the blinking */
	if (mode == LED_MODE_BLINK && !LedPattern_IsActive(&double_flash)) {
		blink_on = !blink_on;
		Refresh();
	}
}

void Led_DoubleFlashTask(uint32_t now) {
	if (mode == LED_MODE_BLINK) {
		LedPattern_Start(&double_flash, DOUBLE_FLASH, now);
		Refresh();
	}
}

void Led_PatternTask(uint32_t now) {
	if (LedPattern_IsActive(&error) || LedPattern_IsActive(&double_flash)) {
		LedPattern_Update(&error, now);
		LedPattern_Update(&double_flash, now);
		Refresh();
	}
}

void Led_RampTask(uint32_t now) {
	(void) now;
	if (mode != LED_MODE_PWM) {
		return;
	}

	uint32_t goal = fading && !fading_up ? 0U : target_duty;
	if (duty < goal) {
		duty++;
	} else if (duty > goal) {
		duty--;
	} else if (fading) {
		fading_up = !fading_up;
	} else {
		return;
	}
	Refresh();
}
