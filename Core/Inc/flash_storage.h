/*
 * flash_storage.h
 *
 * Access to the two Flash pages reserved for data. They are excluded from the
 * FLASH region in STM32G491RETX_FLASH.ld, so the program cannot overlap them.
 */

#ifndef INC_FLASH_STORAGE_H_
#define INC_FLASH_STORAGE_H_

#include <stdbool.h>
#include <stdint.h>

#define STORAGE_PAGE_SIZE     2048U
#define STORAGE_TEST_PAGE     0x0807F000U /* for the commands "flash ..." */
#define STORAGE_SETTINGS_PAGE 0x0807F800U
#define STORAGE_WORD_SIZE     8U /* the smallest unit that can be programmed */

/* Erasing takes about 22 ms. The CPU executes the program from the same Flash
 * bank, so it is stopped by the hardware for that time; DMA keeps working. */
bool FlashStorage_ErasePage(uint32_t page_address);

bool FlashStorage_IsErased(uint32_t address, uint32_t size);

/* Address and size must be multiples of STORAGE_WORD_SIZE and the area has to
 * be erased. The written data is verified. */
bool FlashStorage_Write(uint32_t address, const void *data, uint32_t size);

#endif /* INC_FLASH_STORAGE_H_ */
