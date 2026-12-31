/*
 * errors.h
 *
 * Errors reported to the user: a text for the console and a sequence of flashes
 * for the LED.
 */

#ifndef INC_ERRORS_H_
#define INC_ERRORS_H_

typedef enum {
	ERROR_NONE,
	ERROR_BAD_START,         /* the line does not begin with a letter */
	ERROR_UNKNOWN_COMMAND,   /* wrong first word */
	ERROR_UNKNOWN_PARAMETER, /* wrong second word */
	ERROR_INCOMPLETE,        /* something is missing at the end */
	ERROR_TOO_MANY_ARGUMENTS,
	ERROR_WRONG_VALUE,       /* not a number, out of range, wrong address */
	ERROR_LINE_TOO_LONG,
	ERROR_FLASH,
	ERROR_COUNT
} Error_t;

const char* Error_GetText(Error_t error);

/* '.' is a short flash, '-' a long one, see led_pattern.h */
const char* Error_GetPattern(Error_t error);

#endif /* INC_ERRORS_H_ */
