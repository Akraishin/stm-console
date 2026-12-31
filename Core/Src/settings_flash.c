/*
 * settings_flash.c
 *
 * Storage of the settings record in Flash.
 */

#include "settings.h"

#include <string.h>

#include "flash_storage.h"

SettingsStatus_t Settings_Load(Settings_t *settings) {
	memcpy(settings, (const void*) STORAGE_SETTINGS_PAGE, sizeof(*settings));

	SettingsStatus_t status = Settings_Check(settings);
	if (status != SETTINGS_OK) {
		Settings_SetDefaults(settings);
	}
	return status;
}

bool Settings_Save(Settings_t *settings) {
	/* Do not wear the Flash when nothing has changed */
	if (memcmp((const void*) STORAGE_SETTINGS_PAGE, settings, sizeof(*settings))
			== 0) {
		return true;
	}

	settings->save_count++;
	settings->crc = Settings_CalculateCrc(settings);
	return FlashStorage_ErasePage(STORAGE_SETTINGS_PAGE)
			&& FlashStorage_Write(STORAGE_SETTINGS_PAGE, settings,
					sizeof(*settings));
}
