/*
 * settings.h
 *
 * Settings kept in Flash: default values, allowed ranges and the record format.
 */

#ifndef INC_SETTINGS_H_
#define INC_SETTINGS_H_

#include <stdbool.h>
#include <stdint.h>

/* Time between two changes of the LED state */
#define DEFAULT_BLINK_PERIOD_MS 500U
#define BLINK_PERIOD_MIN_MS     100U
#define BLINK_PERIOD_MAX_MS     2000U
#define BLINK_PERIOD_STEP_MS    50U

#define DEFAULT_PWM_FREQUENCY_HZ 1000U
#define PWM_FREQUENCY_MIN_HZ     1U
#define PWM_FREQUENCY_MAX_HZ     10000U /* 100 timer steps, i.e. 1 % each */

#define DEFAULT_PWM_DUTY 100U
#define PWM_DUTY_MAX     100U

typedef enum {
	BUTTON_MODE_POLL,
	BUTTON_MODE_IRQ
} ButtonMode_t;

typedef struct {
	uint32_t magic;
	uint32_t version;    /* of the layout, change it together with the fields */
	uint32_t save_count;
	uint32_t blink_period_ms;
	uint32_t pwm_frequency_hz;
	uint32_t pwm_duty;
	uint32_t button_mode;
	uint32_t crc;        /* must stay the last field */
} Settings_t;

/* Flash is programmed in 64-bit words */
_Static_assert(sizeof(Settings_t) % 8U == 0U,
		"Settings_t must be a multiple of 8 bytes");

typedef enum {
	SETTINGS_OK,
	SETTINGS_EMPTY,
	SETTINGS_CRC_FAIL,
	SETTINGS_WRONG_VERSION
} SettingsStatus_t;

/* settings.c - no hardware access */
void Settings_SetDefaults(Settings_t *settings);
uint32_t Settings_CalculateCrc(const Settings_t *settings);
SettingsStatus_t Settings_Check(const Settings_t *settings);
const char* Settings_GetStatusText(SettingsStatus_t status);
void Settings_BlinkFaster(Settings_t *settings);
void Settings_BlinkSlower(Settings_t *settings);

/* settings_flash.c */
/* Loads the default values when the record is missing or damaged. */
SettingsStatus_t Settings_Load(Settings_t *settings);
bool Settings_Save(Settings_t *settings); /* returns true on success */

#endif /* INC_SETTINGS_H_ */
