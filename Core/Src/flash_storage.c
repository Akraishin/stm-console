/*
 * flash_storage.c
 *
 * Access to the two Flash pages reserved for data.
 */

#include "flash_storage.h"

#include <string.h>

#include "main.h"

bool FlashStorage_ErasePage(uint32_t page_address) {
	FLASH_EraseInitTypeDef erase = {
			.TypeErase = FLASH_TYPEERASE_PAGES,
			.Banks = FLASH_BANK_1,
			.Page = (page_address - FLASH_BASE) / FLASH_PAGE_SIZE,
			.NbPages = 1,
	};
	uint32_t page_error = 0;

	if (HAL_FLASH_Unlock() != HAL_OK) {
		return false;
	}
	/* Flags left by an earlier failure would make the operation fail at once */
	__HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
	bool ok = HAL_FLASHEx_Erase(&erase, &page_error) == HAL_OK;
	(void) HAL_FLASH_Lock();
	return ok && FlashStorage_IsErased(page_address, STORAGE_PAGE_SIZE);
}

bool FlashStorage_IsErased(uint32_t address, uint32_t size) {
	const uint8_t *bytes = (const uint8_t*) address;

	for (uint32_t i = 0; i < size; i++) {
		if (bytes[i] != 0xFFU) {
			return false;
		}
	}
	return true;
}

bool FlashStorage_Write(uint32_t address, const void *data, uint32_t size) {
	bool ok = true;

	if (HAL_FLASH_Unlock() != HAL_OK) {
		return false;
	}
	__HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);
	for (uint32_t i = 0; ok && i < size; i += STORAGE_WORD_SIZE) {
		uint64_t word;

		memcpy(&word, (const uint8_t*) data + i, sizeof(word));
		ok = HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, address + i, word)
				== HAL_OK;
	}
	(void) HAL_FLASH_Lock();
	return ok && memcmp((const void*) address, data, size) == 0;
}
