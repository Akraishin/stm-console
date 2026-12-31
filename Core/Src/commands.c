/*
 * commands.c
 *
 * Parser of the text commands received through UART.
 */

#include "commands.h"

#include <ctype.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "settings.h"

#define MAX_TOKENS 5 /* one more than the longest command, to detect extras */
#define ARRAY_LENGTH(array) (sizeof(array) / sizeof((array)[0]))

typedef struct {
	const char *module;
	const char *action;
	CommandId_t id;
	int argument_count;
	bool (*parse_arguments)(char *arguments[], Command_t *command);
} CommandFormat_t;

/* strtoul() alone would also accept spaces, signs and text after the number */
static bool ParseNumber(const char *text, int base, uint32_t min, uint32_t max,
		uint32_t *value) {
	char *end;

	if (!isxdigit((unsigned char) text[0])) {
		return false;
	}
	unsigned long number = strtoul(text, &end, base);
	*value = (uint32_t) number;
	return *end == '\0' && number >= min && number <= max;
}

static bool ParseButtonMode(char *arguments[], Command_t *command) {
	if (strcmp(arguments[0], "poll") == 0) {
		command->value = BUTTON_MODE_POLL;
		return true;
	}
	if (strcmp(arguments[0], "irq") == 0) {
		command->value = BUTTON_MODE_IRQ;
		return true;
	}
	return false;
}

static bool ParseDuty(char *arguments[], Command_t *command) {
	return ParseNumber(arguments[0], 10, 0, PWM_DUTY_MAX, &command->value);
}

static bool ParseFrequency(char *arguments[], Command_t *command) {
	return ParseNumber(arguments[0], 10, PWM_FREQUENCY_MIN_HZ,
			PWM_FREQUENCY_MAX_HZ, &command->value);
}

static bool ParseFloodSize(char *arguments[], Command_t *command) {
	return ParseNumber(arguments[0], 10, 1, UART_FLOOD_MAX, &command->value);
}

/* Only the test page can be accessed */
static bool ParseAddress(const char *text, Command_t *command) {
	return ParseNumber(text, 16, STORAGE_TEST_PAGE,
			STORAGE_TEST_PAGE + STORAGE_PAGE_SIZE - 1U, &command->address);
}

static uint8_t HexDigitValue(char digit) {
	if (isdigit((unsigned char) digit)) {
		return (uint8_t) (digit - '0');
	}
	return (uint8_t) (tolower((unsigned char) digit) - 'a' + 10);
}

/* "48656C6C6F" becomes the bytes 48 65 6C 6C 6F, in this order in the memory */
static bool ParseHexData(const char *text, uint8_t data[STORAGE_WORD_SIZE]) {
	if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X')) {
		text += 2;
	}

	size_t digits = strlen(text);
	if (digits == 0U || digits > 2U * STORAGE_WORD_SIZE) {
		return false;
	}

	/* With an odd number of digits the first byte has only the lower one */
	size_t position = digits % 2U;
	memset(data, 0xFF, STORAGE_WORD_SIZE);
	for (size_t i = 0; i < digits; i++, position++) {
		uint8_t *byte = &data[position / 2U];

		if (!isxdigit((unsigned char) text[i])) {
			return false;
		}
		if (i == 0U || position % 2U == 0U) {
			*byte = 0;
		}
		*byte = (uint8_t) (*byte << 4 | HexDigitValue(text[i]));
	}
	return true;
}

static bool ParseFlashWrite(char *arguments[], Command_t *command) {
	return ParseAddress(arguments[0], command)
			&& command->address % STORAGE_WORD_SIZE == 0U
			&& ParseHexData(arguments[1], command->data);
}

static bool ParseFlashRead(char *arguments[], Command_t *command) {
	return ParseAddress(arguments[0], command)
			&& ParseNumber(arguments[1], 10, 1, FLASH_READ_MAX, &command->value)
			&& command->address + command->value
					<= STORAGE_TEST_PAGE + STORAGE_PAGE_SIZE;
}

static const CommandFormat_t formats[] = {
		{ "gpio", "status", COMMAND_GPIO_STATUS, 0, NULL },
		{ "led", "on", COMMAND_LED_ON, 0, NULL },
		{ "led", "off", COMMAND_LED_OFF, 0, NULL },
		{ "led", "toggle", COMMAND_LED_TOGGLE, 0, NULL },
		{ "led", "blink", COMMAND_LED_BLINK, 0, NULL },
		{ "button", "mode", COMMAND_BUTTON_MODE, 1, ParseButtonMode },
		{ "pwm", "on", COMMAND_PWM_ON, 0, NULL },
		{ "pwm", "off", COMMAND_PWM_OFF, 0, NULL },
		{ "pwm", "set", COMMAND_PWM_SET, 1, ParseDuty },
		{ "pwm", "freq", COMMAND_PWM_FREQUENCY, 1, ParseFrequency },
		{ "pwm", "toggle", COMMAND_PWM_TOGGLE, 0, NULL },
		{ "dma", "stat", COMMAND_DMA_STAT, 0, NULL },
		{ "uart", "flood", COMMAND_UART_FLOOD, 1, ParseFloodSize },
		{ "flash", "write", COMMAND_FLASH_WRITE, 2, ParseFlashWrite },
		{ "flash", "read", COMMAND_FLASH_READ, 2, ParseFlashRead },
		{ "flash", "erase", COMMAND_FLASH_ERASE, 0, NULL },
};

static int Tokenize(char *line, char *tokens[MAX_TOKENS]) {
	int count = 0;

	for (char *token = strtok(line, " \t"); token != NULL && count < MAX_TOKENS;
			token = strtok(NULL, " \t")) {
		tokens[count++] = token;
	}
	return count;
}

/* Finds the format matching the first two words */
static Error_t FindFormat(char *tokens[], int count,
		const CommandFormat_t **format) {
	bool module_found = false;

	for (size_t i = 0; i < ARRAY_LENGTH(formats); i++) {
		if (strcmp(tokens[0], formats[i].module) != 0) {
			continue;
		}
		module_found = true;
		if (count > 1 && strcmp(tokens[1], formats[i].action) == 0) {
			*format = &formats[i];
			return ERROR_NONE;
		}
	}
	if (!module_found) {
		return ERROR_UNKNOWN_COMMAND;
	}
	return count > 1 ? ERROR_UNKNOWN_PARAMETER : ERROR_INCOMPLETE;
}

Error_t Command_Parse(char *line, Command_t *command) {
	char *tokens[MAX_TOKENS];
	const CommandFormat_t *format;

	if (!isalpha((unsigned char) line[0])) {
		return ERROR_BAD_START;
	}

	int count = Tokenize(line, tokens);
	Error_t error = FindFormat(tokens, count, &format);
	if (error != ERROR_NONE) {
		return error;
	}

	int argument_count = count - 2;
	if (argument_count < format->argument_count) {
		return ERROR_INCOMPLETE;
	}
	if (argument_count > format->argument_count) {
		return ERROR_TOO_MANY_ARGUMENTS;
	}

	memset(command, 0, sizeof(*command));
	command->id = format->id;
	if (format->parse_arguments != NULL
			&& !format->parse_arguments(&tokens[2], command)) {
		return ERROR_WRONG_VALUE;
	}
	return ERROR_NONE;
}
