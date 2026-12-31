/*
 * console.c
 *
 * Text console on USART2 (ST-LINK virtual COM port, 115200 8N1).
 *
 * Both directions use DMA. Received bytes are only counted in the interrupts
 * and processed in the main loop, so no command is executed in an interrupt.
 */

#include "console.h"

#include <stdarg.h>
#include <stdio.h>

#include "main.h"
#include "usart.h"

/* Has to hold everything that arrives while the CPU is stopped by erasing the
 * Flash (~22 ms, i.e. ~250 bytes at 115200 baud). */
#define RX_BUFFER_SIZE  512U
#define TX_BUFFER_SIZE  2048U
#define LINE_SIZE       64U
#define MESSAGE_SIZE    192U

static uint8_t rx_buffer[RX_BUFFER_SIZE];
static uint32_t rx_head;
static uint32_t rx_tail;
static uint32_t rx_unread; /* more than RX_BUFFER_SIZE: data has been lost */
static uint32_t rx_bytes;
static uint32_t overruns;
static volatile bool rx_stopped;

static uint8_t tx_buffer[TX_BUFFER_SIZE];
static volatile uint32_t tx_head;   /* next free position */
static volatile uint32_t tx_tail;   /* first byte that has not been sent yet */
static volatile uint32_t tx_active; /* bytes being sent by the DMA */
static uint32_t tx_dropped;

static char line[LINE_SIZE];
static uint32_t line_length;
static bool line_damaged; /* too long or with missing bytes */

static uint32_t EnterCritical(void) {
	uint32_t primask = __get_PRIMASK();

	__disable_irq();
	return primask;
}

static void ExitCritical(uint32_t primask) {
	__set_PRIMASK(primask);
}

/* ---- reception ----------------------------------------------------------- */

static void StartReception(void) {
	rx_head = 0;
	rx_tail = 0;
	rx_unread = 0;
	line_length = 0; /* the rest of an interrupted line will not come */
	rx_stopped = HAL_UARTEx_ReceiveToIdle_DMA(&huart2, rx_buffer,
			RX_BUFFER_SIZE) != HAL_OK;
}

/* Counts the bytes stored by the DMA since the last call. The DMA interrupts
 * come at least twice per buffer, so a full lap is never overlooked. Call with
 * interrupts disabled or from the UART and DMA interrupts. */
static void UpdateRxHead(void) {
	uint32_t head = (RX_BUFFER_SIZE - __HAL_DMA_GET_COUNTER(huart2.hdmarx))
			% RX_BUFFER_SIZE;
	uint32_t received = (head + RX_BUFFER_SIZE - rx_head) % RX_BUFFER_SIZE;

	rx_head = head;
	rx_unread += received;
	rx_bytes += received;
}

static bool ReadByte(char *byte) {
	uint32_t primask = EnterCritical();

	if (!rx_stopped) {
		UpdateRxHead();
	}
	if (rx_unread > RX_BUFFER_SIZE) {
		overruns++;
		rx_unread = 0;
		rx_tail = rx_head;
		line_damaged = true;
	}

	bool available = rx_unread > 0U;
	if (available) {
		*byte = (char) rx_buffer[rx_tail];
		rx_tail = (rx_tail + 1U) % RX_BUFFER_SIZE;
		rx_unread--;
	}
	ExitCritical(primask);
	return available;
}

static ConsoleResult_t FinishLine(void) {
	ConsoleResult_t result = CONSOLE_NO_LINE;

	if (line_damaged) {
		result = CONSOLE_LINE_TOO_LONG;
	} else if (line_length > 0U) {
		result = CONSOLE_LINE;
	}
	line[line_length] = '\0';
	line_length = 0;
	line_damaged = false;
	return result;
}

ConsoleResult_t Console_ReadLine(char **text) {
	char byte;

	*text = line;
	while (ReadByte(&byte)) {
		if (byte == '\r' || byte == '\n') {
			ConsoleResult_t result = FinishLine();
			if (result != CONSOLE_NO_LINE) {
				return result;
			}
		} else if (byte == '\b' || byte == 0x7F) {
			if (line_length > 0U) {
				line_length--;
			}
		} else if (line_length < LINE_SIZE - 1U) {
			line[line_length++] = byte;
		} else {
			line_damaged = true;
		}
	}

	if (rx_stopped) {
		StartReception();
	}
	return CONSOLE_NO_LINE;
}

/* ---- transmission -------------------------------------------------------- */

/* Call with interrupts disabled or from the UART interrupt */
static void StartTransmission(void) {
	if (tx_active != 0U || tx_head == tx_tail) {
		return;
	}

	/* The DMA needs a continuous block: stop at the end of the buffer */
	uint32_t end = tx_head > tx_tail ? tx_head : TX_BUFFER_SIZE;
	tx_active = end - tx_tail;
	if (HAL_UART_Transmit_DMA(&huart2, &tx_buffer[tx_tail],
			(uint16_t) tx_active) != HAL_OK) {
		tx_active = 0;
	}
}

static void FinishTransmission(void) {
	tx_tail = (tx_tail + tx_active) % TX_BUFFER_SIZE;
	tx_active = 0;
	StartTransmission();
}

uint32_t Console_GetFreeSpace(void) {
	/* One position stays empty to tell a full buffer from an empty one */
	return (tx_tail + TX_BUFFER_SIZE - tx_head - 1U) % TX_BUFFER_SIZE;
}

bool Console_Write(const char *data, uint32_t size) {
	if (size > Console_GetFreeSpace()) {
		tx_dropped++;
		return false;
	}

	/* Only this function moves tx_head and the ISR can only free space, so the
	 * copying itself does not need a critical section. */
	uint32_t head = tx_head;
	for (uint32_t i = 0; i < size; i++) {
		tx_buffer[head] = (uint8_t) data[i];
		head = (head + 1U) % TX_BUFFER_SIZE;
	}

	uint32_t primask = EnterCritical();
	tx_head = head;
	StartTransmission();
	ExitCritical(primask);
	return true;
}

void Console_Printf(const char *format, ...) {
	char message[MESSAGE_SIZE];
	va_list args;

	va_start(args, format);
	int length = vsnprintf(message, sizeof(message), format, args);
	va_end(args);
	if (length <= 0) {
		return;
	}
	if ((uint32_t) length >= sizeof(message)) {
		length = sizeof(message) - 1;
	}
	(void) Console_Write(message, (uint32_t) length);
}

/* ---- common -------------------------------------------------------------- */

void Console_Init(void) {
	StartReception();
}

ConsoleStats_t Console_GetStats(void) {
	uint32_t primask = EnterCritical();
	ConsoleStats_t stats = {
			.rx_head = rx_head,
			.rx_tail = rx_tail,
			.rx_bytes = rx_bytes,
			.overruns = overruns,
			.tx_dropped = tx_dropped,
	};
	ExitCritical(primask);
	return stats;
}

/* Half of the buffer, the end of the buffer or silence on the line */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t size) {
	(void) size;
	if (huart == &huart2) {
		UpdateRxHead();
	}
}

void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart) {
	if (huart == &huart2) {
		FinishTransmission();
	}
}

/* Any reception error (e.g. a framing error while the terminal is being
 * connected) makes the HAL stop the DMA. Reception is restarted from the main
 * loop, otherwise the device would not accept commands until reset. */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart) {
	if (huart != &huart2) {
		return;
	}
	if ((huart->ErrorCode & HAL_UART_ERROR_ORE) != 0U) {
		overruns++;
	}
	if (huart->RxState == HAL_UART_STATE_READY) {
		rx_stopped = true;
	}
	if (tx_active != 0U && huart->gState == HAL_UART_STATE_READY) {
		FinishTransmission();
	}
}
