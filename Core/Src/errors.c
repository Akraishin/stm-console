/*
 * errors.c
 *
 * Errors reported to the user.
 */

#include "errors.h"

static const struct {
	const char *text;
	const char *pattern;
} errors[ERROR_COUNT] = {
		[ERROR_NONE] = { "", "" },
		[ERROR_BAD_START] = { "Command must begin with a letter", "-.-." },
		[ERROR_UNKNOWN_COMMAND] = { "Unknown command", "---..." },
		[ERROR_UNKNOWN_PARAMETER] = { "Unknown second part of the command",
				"....." },
		[ERROR_INCOMPLETE] = { "Incomplete command", "..........-----" },
		[ERROR_TOO_MANY_ARGUMENTS] = { "Too many arguments", "--." },
		[ERROR_WRONG_VALUE] = { "Wrong value", "...---" },
		[ERROR_LINE_TOO_LONG] = { "Command too long", "----" },
		[ERROR_FLASH] = { "Flash operation failed", ".........." },
};

const char* Error_GetText(Error_t error) {
	return errors[error].text;
}

const char* Error_GetPattern(Error_t error) {
	return errors[error].pattern;
}
