/*
 * commands.h
 *
 * Parser of the text commands received through UART.
 *
 * Format: <module> <action> [argument 1] [argument 2]
 */

#ifndef INC_COMMANDS_H_
#define INC_COMMANDS_H_

#include <stdint.h>

#include "errors.h"
#include "flash_storage.h"

#define UART_FLOOD_MAX 100000U /* about 9 s at 115200 baud */
#define FLASH_READ_MAX 128U    /* the answer has to fit into the TX buffer */

typedef enum {
	COMMAND_GPIO_STATUS,
	COMMAND_LED_ON,
	COMMAND_LED_OFF,
	COMMAND_LED_TOGGLE,
	COMMAND_LED_BLINK,
	COMMAND_BUTTON_MODE,
	COMMAND_PWM_ON,
	COMMAND_PWM_OFF,
	COMMAND_PWM_SET,
	COMMAND_PWM_FREQUENCY,
	COMMAND_PWM_TOGGLE,
	COMMAND_DMA_STAT,
	COMMAND_UART_FLOOD,
	COMMAND_FLASH_WRITE,
	COMMAND_FLASH_READ,
	COMMAND_FLASH_ERASE
} CommandId_t;

typedef struct {
	CommandId_t id;
	uint32_t value;   /* percent, Hz, number of bytes or ButtonMode_t */
	uint32_t address; /* flash read, flash write */
	uint8_t data[STORAGE_WORD_SIZE]; /* flash write, padded with 0xFF */
} Command_t;

/* Modifies the line. The command is valid only if ERROR_NONE is returned. */
Error_t Command_Parse(char *line, Command_t *command);

#endif /* INC_COMMANDS_H_ */
