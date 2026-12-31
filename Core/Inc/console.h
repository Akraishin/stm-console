/*
 * console.h
 *
 * Text console on USART2 (ST-LINK virtual COM port, 115200 8N1).
 */

#ifndef INC_CONSOLE_H_
#define INC_CONSOLE_H_

#include <stdbool.h>
#include <stdint.h>

typedef enum {
	CONSOLE_NO_LINE,
	CONSOLE_LINE,
	CONSOLE_LINE_TOO_LONG
} ConsoleResult_t;

typedef struct {
	uint32_t rx_head;    /* position in the buffer written next by the DMA */
	uint32_t rx_tail;    /* position in the buffer read next by the program */
	uint32_t rx_bytes;   /* received since start */
	uint32_t overruns;   /* how many times received data has been lost */
	uint32_t tx_dropped; /* messages that did not fit into the TX buffer */
} ConsoleStats_t;

void Console_Init(void);

/* Both functions queue the data for transmission and return immediately. Data
 * that does not fit into the buffer is dropped as a whole. Not for ISRs. */
bool Console_Write(const char *data, uint32_t size);
void Console_Printf(const char *format, ...)
		__attribute__((format(printf, 1, 2)));

/* Number of bytes that can be queued now */
uint32_t Console_GetFreeSpace(void);

/* Returns the next line without its ending (CR, LF or both); empty lines are
 * skipped. The text is valid until the next call. */
ConsoleResult_t Console_ReadLine(char **line);

ConsoleStats_t Console_GetStats(void);

#endif /* INC_CONSOLE_H_ */
