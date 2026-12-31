/*
 * settings.c
 *
 * Default values and validation of the settings record.
 */

#include "settings.h"

#include <stddef.h>
#include <string.h>

#define SETTINGS_MAGIC   0x4363A9EFU
#define SETTINGS_VERSION 1U

static bool IsErased(const Settings_t *settings) {
	const uint8_t *bytes = (const uint8_t*) settings;

	for (size_t i = 0; i < sizeof(*settings); i++) {
		if (bytes[i] != 0xFFU) {
			return false;
		}
	}
	return true;
}

void Settings_SetDefaults(Settings_t *settings) {
	memset(settings, 0, sizeof(*settings));
	settings->magic = SETTINGS_MAGIC;
	settings->version = SETTINGS_VERSION;
	settings->blink_period_ms = DEFAULT_BLINK_PERIOD_MS;
	settings->pwm_frequency_hz = DEFAULT_PWM_FREQUENCY_HZ;
	settings->pwm_duty = DEFAULT_PWM_DUTY;
	settings->button_mode = BUTTON_MODE_POLL;
	settings->crc = Settings_CalculateCrc(settings);
}

/* CRC-32 (IEEE 802.3) of everything in front of the crc field */
uint32_t Settings_CalculateCrc(const Settings_t *settings) {
	const uint8_t *bytes = (const uint8_t*) settings;
	uint32_t crc = 0xFFFFFFFFU;

	for (size_t i = 0; i < offsetof(Settings_t, crc); i++) {
		crc ^= bytes[i];
		for (uint8_t bit = 0; bit < 8U; bit++) {
			crc = (crc & 1U) ? (crc >> 1) ^ 0xEDB88320U : crc >> 1;
		}
	}
	return ~crc;
}

SettingsStatus_t Settings_Check(const Settings_t *settings) {
	if (IsErased(settings)) {
		return SETTINGS_EMPTY;
	}
	if (settings->crc != Settings_CalculateCrc(settings)) {
		return SETTINGS_CRC_FAIL;
	}
	if (settings->magic != SETTINGS_MAGIC
			|| settings->version != SETTINGS_VERSION) {
		return SETTINGS_WRONG_VERSION;
	}
	return SETTINGS_OK;
}

const char* Settings_GetStatusText(SettingsStatus_t status) {
	switch (status) {
	case SETTINGS_OK:
		return "OK";
	case SETTINGS_EMPTY:
		return "EMPTY";
	case SETTINGS_CRC_FAIL:
		return "CRC FAIL";
	default:
		return "WRONG VERSION";
	}
}

void Settings_BlinkFaster(Settings_t *settings) {
	if (settings->blink_period_ms >= BLINK_PERIOD_MIN_MS + BLINK_PERIOD_STEP_MS) {
		settings->blink_period_ms -= BLINK_PERIOD_STEP_MS;
	}
}

void Settings_BlinkSlower(Settings_t *settings) {
	if (settings->blink_period_ms + BLINK_PERIOD_STEP_MS <= BLINK_PERIOD_MAX_MS) {
		settings->blink_period_ms += BLINK_PERIOD_STEP_MS;
	}
}
