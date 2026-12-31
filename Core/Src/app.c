/*
 * app.c
 *
 * Application logic of the command console.
 */

#include "app.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "main.h"
#include "tim.h"

#include "button.h"
#include "commands.h"
#include "console.h"
#include "errors.h"
#include "flash_storage.h"
#include "led.h"
#include "log.h"
#include "scheduler.h"
#include "settings.h"

/* Part of the TX buffer that "uart flood" leaves for logs and answers */
#define FLOOD_RESERVED_SPACE 1024U

#define FLASH_BYTES_PER_LINE 16U

static void LogTask(uint32_t now);
static void ButtonTask(uint32_t now);

enum {
	TASK_BLINK,
	TASK_DOUBLE_FLASH,
	TASK_LOG,
	TASK_BUTTON,
	TASK_LED_PATTERN,
	TASK_PWM_RAMP,
	TASK_COUNT
};

static Task_t tasks[TASK_COUNT] = {
		[TASK_BLINK] = { Led_BlinkTask, DEFAULT_BLINK_PERIOD_MS, 0 },
		[TASK_DOUBLE_FLASH] = { Led_DoubleFlashTask, 2200, 0 },
		[TASK_LOG] = { LogTask, 1000, 0 },
		[TASK_BUTTON] = { ButtonTask, 5, 0 },
		[TASK_LED_PATTERN] = { Led_PatternTask, 10, 0 },
		[TASK_PWM_RAMP] = { Led_RampTask, 10, 0 },
};

static volatile uint32_t time_ms; /* counted by TIM7 */

static Settings_t settings;      /* in use */
static Settings_t base_settings; /* saved in Flash or default */
static SettingsStatus_t settings_status;

static Button_t button;
static volatile bool button_irq_state; /* pin state read in the interrupt */

static uint32_t flood_left; /* bytes still to be sent by "uart flood" */

/* The measurement channel: PA6 is high while a task or a command is executed,
 * so a logic analyser shows its duration. */
static void ProbeStart(void) {
	probe_GPIO_Port->BSRR = probe_Pin;
}

static void ProbeStop(void) {
	probe_GPIO_Port->BRR = probe_Pin;
}

static void ReportError(Error_t error) {
	LOGE("%s", Error_GetText(error));
	Led_ShowError(Error_GetPattern(error), time_ms);
}

/* ---- button -------------------------------------------------------------- */

static bool ReadButtonPin(void) {
	return HAL_GPIO_ReadPin(b1_GPIO_Port, b1_Pin) == GPIO_PIN_SET;
}

static void SetButtonMode(ButtonMode_t mode) {
	settings.button_mode = mode;
	if (mode == BUTTON_MODE_POLL) {
		HAL_NVIC_DisableIRQ(b1_EXTI_IRQn);
		return;
	}

	/* An edge between these steps stays pending and is handled afterwards */
	uint32_t primask = __get_PRIMASK();
	__disable_irq();
	__HAL_GPIO_EXTI_CLEAR_IT(b1_Pin);
	HAL_NVIC_ClearPendingIRQ(b1_EXTI_IRQn);
	button_irq_state = ReadButtonPin();
	HAL_NVIC_EnableIRQ(b1_EXTI_IRQn);
	__set_PRIMASK(primask);
}

static const char* GetButtonModeName(void) {
	return settings.button_mode == BUTTON_MODE_IRQ ? "irq" : "poll";
}

static const char* GetButtonStateName(void) {
	return button.pressed ? "pressed" : "released";
}

/* ---- settings ------------------------------------------------------------ */

static void ApplySettings(void) {
	tasks[TASK_BLINK].period_ms = settings.blink_period_ms;
	Led_SetPwmFrequency(settings.pwm_frequency_hz);
	Led_SetPwmDuty(settings.pwm_duty);
	SetButtonMode(settings.button_mode);
}

static void SetBlinkPeriod(void) {
	tasks[TASK_BLINK].period_ms = settings.blink_period_ms;
	LOGI("Blink period: %lu ms", (unsigned long) settings.blink_period_ms);
}

static void SaveBaseSettings(void) {
	if (!Settings_Save(&settings)) {
		ReportError(ERROR_FLASH);
		return;
	}
	base_settings = settings;
	settings_status = SETTINGS_OK;
	LOGI("Settings saved as base, save count: %lu",
			(unsigned long) settings.save_count);
}

static void RestoreBaseSettings(void) {
	settings = base_settings;
	ApplySettings();
	Led_StartBlinking();
	LOGI("Base settings restored");
}

/* ---- cyclic tasks -------------------------------------------------------- */

static void ButtonTask(uint32_t now) {
	bool pressed = settings.button_mode == BUTTON_MODE_IRQ ?
			button_irq_state : ReadButtonPin();

	switch (Button_Update(&button, pressed, now)) {
	case BUTTON_EVENT_SINGLE_PRESS:
		Settings_BlinkFaster(&settings);
		SetBlinkPeriod();
		break;
	case BUTTON_EVENT_DOUBLE_PRESS:
		Settings_BlinkSlower(&settings);
		SetBlinkPeriod();
		break;
	case BUTTON_EVENT_TRIPLE_PRESS:
		SaveBaseSettings();
		break;
	case BUTTON_EVENT_LONG_PRESS:
		RestoreBaseSettings();
		break;
	case BUTTON_EVENT_NONE:
		break;
	}
}

static void LogTask(uint32_t now) {
	ConsoleStats_t stats = Console_GetStats();

	LOGI("t=%lu led=%s,%s blink=%lums pwm=%lu%%,%luHz button=%s,%s rx=%lu "
			"overruns=%lu flash=%s", (unsigned long) now, Led_GetModeName(),
			Led_IsOn() ? "on" : "off",
			(unsigned long) settings.blink_period_ms,
			(unsigned long) settings.pwm_duty,
			(unsigned long) settings.pwm_frequency_hz, GetButtonStateName(),
			GetButtonModeName(), (unsigned long) stats.rx_bytes,
			(unsigned long) stats.overruns,
			Settings_GetStatusText(settings_status));
}

/* Sends the data requested with "uart flood" in lines of 64 bytes, as fast as
 * the DMA makes space in the buffer. */
static void ContinueFlood(void) {
	static const char text[] = "0123456789abcdefghijklmnopqrstuvwxyz"
			"ABCDEFGHIJKLMNOPQRSTUVWXYZ\r\n";
	uint32_t size = sizeof(text) - 1U;

	if (flood_left == 0U || Console_GetFreeSpace() < FLOOD_RESERVED_SPACE + size) {
		return;
	}
	if (size > flood_left) {
		size = flood_left;
	}
	(void) Console_Write(text, size);
	flood_left -= size;
	if (flood_left == 0U) {
		Console_Printf("\r\n[OK] uart flood finished\r\n");
	}
}

/* ---- commands ------------------------------------------------------------ */

static void PrintGpioStatus(void) {
	Console_Printf("[OK] button=%s led=%s led_mode=%s button_mode=%s\r\n",
			GetButtonStateName(), Led_IsOn() ? "on" : "off", Led_GetModeName(),
			GetButtonModeName());
}

static void PrintDmaStatistics(void) {
	ConsoleStats_t stats = Console_GetStats();

	Console_Printf("[OK] rx_head=%lu rx_tail=%lu rx_bytes=%lu overruns=%lu "
			"tx_dropped=%lu\r\n", (unsigned long) stats.rx_head,
			(unsigned long) stats.rx_tail, (unsigned long) stats.rx_bytes,
			(unsigned long) stats.overruns, (unsigned long) stats.tx_dropped);
}

static void PrintFlash(uint32_t address, uint32_t size) {
	while (size > 0U) {
		uint32_t count = size < FLASH_BYTES_PER_LINE ?
				size : FLASH_BYTES_PER_LINE;
		char text[3U * FLASH_BYTES_PER_LINE + 1U];

		for (uint32_t i = 0; i < count; i++) {
			(void) snprintf(&text[3U * i], 4, " %02X",
					((const uint8_t*) address)[i]);
		}
		Console_Printf("[OK] 0x%08lX:%s\r\n", (unsigned long) address, text);
		address += count;
		size -= count;
	}
}

static void WriteFlash(const Command_t *command) {
	/* A word cannot be programmed again before the page has been erased */
	if (!FlashStorage_IsErased(command->address, sizeof(command->data))) {
		LOGW("This address is already used, run \"flash erase\" first");
		ReportError(ERROR_FLASH);
		return;
	}
	if (!FlashStorage_Write(command->address, command->data,
			sizeof(command->data))) {
		ReportError(ERROR_FLASH);
		return;
	}
	PrintFlash(command->address, sizeof(command->data));
}

static void EraseFlash(void) {
	if (!FlashStorage_ErasePage(STORAGE_TEST_PAGE)) {
		ReportError(ERROR_FLASH);
		return;
	}
	Console_Printf("[OK] test page erased\r\n");
}

static void ExecutePwmCommand(const Command_t *command) {
	if (Led_GetMode() != LED_MODE_PWM) {
		LOGW("Turn on the PWM first: \"pwm on\"");
		return;
	}

	switch (command->id) {
	case COMMAND_PWM_SET:
		settings.pwm_duty = command->value;
		Led_SetPwmDuty(settings.pwm_duty);
		Console_Printf("[OK] pwm duty=%lu%%\r\n",
				(unsigned long) settings.pwm_duty);
		break;
	case COMMAND_PWM_FREQUENCY:
		settings.pwm_frequency_hz = command->value;
		Led_SetPwmFrequency(settings.pwm_frequency_hz);
		Console_Printf("[OK] pwm freq=%luHz\r\n",
				(unsigned long) settings.pwm_frequency_hz);
		break;
	default:
		Console_Printf("[OK] pwm fading %s\r\n",
				Led_ToggleFading() ? "on" : "off");
		break;
	}
}

static void ExecuteCommand(const Command_t *command) {
	switch (command->id) {
	case COMMAND_GPIO_STATUS:
		PrintGpioStatus();
		break;
	case COMMAND_LED_ON:
		Led_SetManual(true);
		Console_Printf("[OK] led on\r\n");
		break;
	case COMMAND_LED_OFF:
		Led_SetManual(false);
		Console_Printf("[OK] led off\r\n");
		break;
	case COMMAND_LED_TOGGLE:
		Led_ToggleManual();
		Console_Printf("[OK] led toggled\r\n");
		break;
	case COMMAND_LED_BLINK:
		Led_StartBlinking();
		Console_Printf("[OK] led blinking\r\n");
		break;
	case COMMAND_BUTTON_MODE:
		SetButtonMode(command->value);
		Console_Printf("[OK] button mode %s\r\n", GetButtonModeName());
		break;
	case COMMAND_PWM_ON:
		Led_StartPwm();
		Console_Printf("[OK] pwm on\r\n");
		break;
	case COMMAND_PWM_OFF:
		Led_StartBlinking();
		Console_Printf("[OK] pwm off\r\n");
		break;
	case COMMAND_PWM_SET:
	case COMMAND_PWM_FREQUENCY:
	case COMMAND_PWM_TOGGLE:
		ExecutePwmCommand(command);
		break;
	case COMMAND_DMA_STAT:
		PrintDmaStatistics();
		break;
	case COMMAND_UART_FLOOD:
		flood_left = command->value;
		break;
	case COMMAND_FLASH_WRITE:
		WriteFlash(command);
		break;
	case COMMAND_FLASH_READ:
		PrintFlash(command->address, command->value);
		break;
	case COMMAND_FLASH_ERASE:
		EraseFlash();
		break;
	}
}

static void HandleConsole(void) {
	char *line;
	ConsoleResult_t result = Console_ReadLine(&line);

	if (result == CONSOLE_NO_LINE) {
		return;
	}
	if (result == CONSOLE_LINE_TOO_LONG) {
		ReportError(ERROR_LINE_TOO_LONG);
		return;
	}

	ProbeStart();
	Command_t command;
	Error_t error = Command_Parse(line, &command);
	if (error == ERROR_NONE) {
		ExecuteCommand(&command);
	} else {
		ReportError(error);
	}
	ProbeStop();
}

/* ---- interrupts ---------------------------------------------------------- */

void HAL_TIM_PeriodElapsedCallback(TIM_HandleTypeDef *htim) {
	if (htim == &htim7) {
		time_ms++;
	}
}

void HAL_GPIO_EXTI_Callback(uint16_t pin) {
	if (pin == b1_Pin) {
		button_irq_state = ReadButtonPin();
	}
}

/* ---- main ---------------------------------------------------------------- */

void App_Init(void) {
	Console_Init();
	Led_Init();

	settings_status = Settings_Load(&settings);
	base_settings = settings;
	ApplySettings();
	LOGI("Started, settings record in Flash: %s",
			Settings_GetStatusText(settings_status));

	if (HAL_TIM_Base_Start_IT(&htim7) != HAL_OK) {
		Error_Handler();
	}
}

void App_Process(void) {
	HandleConsole();
	ContinueFlood();

	for (uint32_t i = 0; i < TASK_COUNT; i++) {
		uint32_t now = time_ms;

		if (Scheduler_IsDue(&tasks[i], now)) {
			ProbeStart();
			tasks[i].run(now);
			ProbeStop();
		}
	}
}
