/*
 * test_logic.c
 *
 * Unit tests of the modules without hardware access. Run with "make test".
 */

#include <stdio.h>
#include <string.h>

#include "button.h"
#include "commands.h"
#include "errors.h"
#include "led.h"
#include "led_driver.h"
#include "led_pattern.h"
#include "scheduler.h"
#include "settings.h"

static int checks;
static int failures;

#define CHECK(condition) do { \
	checks++; \
	if (!(condition)) { \
		failures++; \
		printf("FAILED %s:%d: %s\n", __FILE__, __LINE__, #condition); \
	} \
} while (0)

/* ---- scheduler ----------------------------------------------------------- */

static int CountRuns(Task_t *task, uint32_t from, uint32_t duration) {
	int runs = 0;

	for (uint32_t i = 0; i < duration; i++) {
		if (Scheduler_IsDue(task, from + i)) {
			runs++;
		}
	}
	return runs;
}

static void TestSchedulerPeriod(void) {
	Task_t task = { NULL, 500, 0 };

	CHECK(!Scheduler_IsDue(&task, 499));
	CHECK(Scheduler_IsDue(&task, 500));
	CHECK(!Scheduler_IsDue(&task, 500));
	CHECK(CountRuns(&task, 501, 5000) == 10);
}

static void TestSchedulerHasNoDrift(void) {
	Task_t task = { NULL, 100, 0 };

	CHECK(Scheduler_IsDue(&task, 130)); /* 30 ms late */
	CHECK(!Scheduler_IsDue(&task, 199));
	CHECK(Scheduler_IsDue(&task, 200));
}

static void TestSchedulerSkipsMissedRuns(void) {
	Task_t task = { NULL, 10, 0 };

	CHECK(Scheduler_IsDue(&task, 95));
	CHECK(!Scheduler_IsDue(&task, 96));
	CHECK(!Scheduler_IsDue(&task, 104));
	CHECK(Scheduler_IsDue(&task, 105));
}

static void TestSchedulerTimeOverflow(void) {
	Task_t task = { NULL, 100, 0xFFFFFFC0U };

	CHECK(!Scheduler_IsDue(&task, 0xFFFFFFFFU));
	CHECK(!Scheduler_IsDue(&task, 35));
	CHECK(Scheduler_IsDue(&task, 36));
}

/* ---- button -------------------------------------------------------------- */

static uint32_t button_time;

/* Holds the pin in one state and returns the last event */
static ButtonEvent_t Hold(Button_t *button, bool pressed, uint32_t duration) {
	ButtonEvent_t last = BUTTON_EVENT_NONE;

	for (uint32_t i = 0; i < duration; i++) {
		ButtonEvent_t event = Button_Update(button, pressed, button_time++);
		if (event != BUTTON_EVENT_NONE) {
			CHECK(last == BUTTON_EVENT_NONE);
			last = event;
		}
	}
	return last;
}

static ButtonEvent_t Click(int count) {
	Button_t button = { 0 };

	for (int i = 0; i < count; i++) {
		CHECK(Hold(&button, true, 100) == BUTTON_EVENT_NONE);
		CHECK(Hold(&button, false, 150) == BUTTON_EVENT_NONE);
	}
	return Hold(&button, false, 1000);
}

static void TestButtonSequences(void) {
	CHECK(Click(0) == BUTTON_EVENT_NONE);
	CHECK(Click(1) == BUTTON_EVENT_SINGLE_PRESS);
	CHECK(Click(2) == BUTTON_EVENT_DOUBLE_PRESS);
	CHECK(Click(3) == BUTTON_EVENT_TRIPLE_PRESS);
	CHECK(Click(4) == BUTTON_EVENT_NONE);
}

static void TestButtonLongPress(void) {
	Button_t button = { 0 };

	CHECK(Hold(&button, true, 4900) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, true, 200) == BUTTON_EVENT_LONG_PRESS);
	/* Reported once and not followed by a single press */
	CHECK(Hold(&button, true, 20000) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, false, 1000) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, true, 100) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, false, 1000) == BUTTON_EVENT_SINGLE_PRESS);
}

static void TestButtonIgnoresBouncing(void) {
	Button_t button = { 0 };

	for (int i = 0; i < 10; i++) {
		CHECK(Hold(&button, true, 5) == BUTTON_EVENT_NONE);
		CHECK(Hold(&button, false, 5) == BUTTON_EVENT_NONE);
	}
	CHECK(Hold(&button, false, 1000) == BUTTON_EVENT_NONE);

	CHECK(Hold(&button, true, 5) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, false, 3) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, true, 80) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, false, 4) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, true, 3) == BUTTON_EVENT_NONE);
	CHECK(Hold(&button, false, 1000) == BUTTON_EVENT_SINGLE_PRESS);
}

/* ---- commands ------------------------------------------------------------ */

static Error_t Parse(const char *text, Command_t *command) {
	char line[80];

	strcpy(line, text);
	return Command_Parse(line, command);
}

static Error_t GetError(const char *text) {
	Command_t command;

	return Parse(text, &command);
}

static void CheckCommand(const char *text, CommandId_t id, uint32_t value) {
	Command_t command;
	Error_t error = Parse(text, &command);

	checks++;
	if (error != ERROR_NONE || command.id != id || command.value != value) {
		failures++;
		printf("FAILED command \"%s\"\n", text);
	}
}

static void TestValidCommands(void) {
	CheckCommand("gpio status", COMMAND_GPIO_STATUS, 0);
	CheckCommand("led on", COMMAND_LED_ON, 0);
	CheckCommand("led off", COMMAND_LED_OFF, 0);
	CheckCommand("led toggle", COMMAND_LED_TOGGLE, 0);
	CheckCommand("led blink", COMMAND_LED_BLINK, 0);
	CheckCommand("button mode poll", COMMAND_BUTTON_MODE, BUTTON_MODE_POLL);
	CheckCommand("button mode irq", COMMAND_BUTTON_MODE, BUTTON_MODE_IRQ);
	CheckCommand("pwm on", COMMAND_PWM_ON, 0);
	CheckCommand("pwm off", COMMAND_PWM_OFF, 0);
	CheckCommand("pwm set 0", COMMAND_PWM_SET, 0);
	CheckCommand("pwm  set   100 ", COMMAND_PWM_SET, 100);
	CheckCommand("pwm freq 1", COMMAND_PWM_FREQUENCY, 1);
	CheckCommand("pwm freq 10000", COMMAND_PWM_FREQUENCY, 10000);
	CheckCommand("pwm toggle", COMMAND_PWM_TOGGLE, 0);
	CheckCommand("dma stat", COMMAND_DMA_STAT, 0);
	CheckCommand("uart flood 5000", COMMAND_UART_FLOOD, 5000);
	CheckCommand("flash read 0x0807F000 128", COMMAND_FLASH_READ, 128);
	CheckCommand("flash read 807F7FF 1", COMMAND_FLASH_READ, 1);
	CheckCommand("flash erase", COMMAND_FLASH_ERASE, 0);
}

static void TestCommandErrors(void) {
	CHECK(GetError("") == ERROR_BAD_START);
	CHECK(GetError(" led on") == ERROR_BAD_START);
	CHECK(GetError("+led on") == ERROR_BAD_START);
	CHECK(GetError("1led on") == ERROR_BAD_START);
	CHECK(GetError("\xC4\x85") == ERROR_BAD_START);

	CHECK(GetError("lamp on") == ERROR_UNKNOWN_COMMAND);
	CHECK(GetError("ledon") == ERROR_UNKNOWN_COMMAND);
	CHECK(GetError("lamp") == ERROR_UNKNOWN_COMMAND);

	CHECK(GetError("led blue") == ERROR_UNKNOWN_PARAMETER);
	CHECK(GetError("dma start") == ERROR_UNKNOWN_PARAMETER);

	CHECK(GetError("led") == ERROR_INCOMPLETE);
	CHECK(GetError("pwm") == ERROR_INCOMPLETE);
	CHECK(GetError("pwm set") == ERROR_INCOMPLETE);
	CHECK(GetError("button mode") == ERROR_INCOMPLETE);
	CHECK(GetError("flash write 0x0807F000") == ERROR_INCOMPLETE);

	CHECK(GetError("led on now") == ERROR_TOO_MANY_ARGUMENTS);
	CHECK(GetError("pwm set 10 20 30 40 50") == ERROR_TOO_MANY_ARGUMENTS);
	CHECK(GetError("flash write 0807F000 1 2") == ERROR_TOO_MANY_ARGUMENTS);

	CHECK(GetError("button mode pull") == ERROR_WRONG_VALUE);
	CHECK(GetError("pwm set 101") == ERROR_WRONG_VALUE);
	CHECK(GetError("pwm set -1") == ERROR_WRONG_VALUE);
	CHECK(GetError("pwm set 5x") == ERROR_WRONG_VALUE);
	CHECK(GetError("pwm set abc") == ERROR_WRONG_VALUE);
	CHECK(GetError("pwm set 99999999999999999999") == ERROR_WRONG_VALUE);
	CHECK(GetError("pwm freq 0") == ERROR_WRONG_VALUE);
	CHECK(GetError("pwm freq 10001") == ERROR_WRONG_VALUE);
	CHECK(GetError("uart flood 0") == ERROR_WRONG_VALUE);
}

static void TestFlashCommands(void) {
	static const uint8_t hello[] = { 0x48, 0x65, 0x6C, 0x6C, 0x6F, 0xFF, 0xFF,
			0xFF };
	static const uint8_t odd[] = { 0x0A, 0xBC, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF,
			0xFF };
	static const uint8_t full[] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD,
			0xEF };
	Command_t command;

	CHECK(Parse("flash write 0x0807F008 48656C6C6F", &command) == ERROR_NONE);
	CHECK(command.id == COMMAND_FLASH_WRITE && command.address == 0x0807F008U);
	CHECK(memcmp(command.data, hello, sizeof(hello)) == 0);
	CHECK(Parse("flash write 0807F7F8 0xabc", &command) == ERROR_NONE);
	CHECK(memcmp(command.data, odd, sizeof(odd)) == 0);
	CHECK(Parse("flash write 0807F000 0123456789abcdef", &command)
			== ERROR_NONE);
	CHECK(memcmp(command.data, full, sizeof(full)) == 0);

	CHECK(GetError("flash write 0807F000 0123456789abcdef0") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash write 0807F000 0x") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash write 0807F000 12g4") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash write 0807F004 12") == ERROR_WRONG_VALUE);
	/* The program and the settings record must stay out of reach */
	CHECK(GetError("flash write 08000000 12") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash write 0807F800 12") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash read 0807F800 1") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash read 0807F7FF 2") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash read 0807F000 129") == ERROR_WRONG_VALUE);
	CHECK(GetError("flash read 0807F000 0") == ERROR_WRONG_VALUE);
}

static void TestErrorPatternsAreUnique(void) {
	for (int i = ERROR_NONE + 1; i < ERROR_COUNT; i++) {
		CHECK(strlen(Error_GetText(i)) > 0U);
		CHECK(strlen(Error_GetPattern(i)) > 0U);
		for (int j = i + 1; j < ERROR_COUNT; j++) {
			CHECK(strcmp(Error_GetPattern(i), Error_GetPattern(j)) != 0);
		}
	}
}

/* ---- settings ------------------------------------------------------------ */

static void TestSettingsRecord(void) {
	Settings_t settings;

	memset(&settings, 0xFF, sizeof(settings));
	CHECK(Settings_Check(&settings) == SETTINGS_EMPTY);

	Settings_SetDefaults(&settings);
	CHECK(Settings_Check(&settings) == SETTINGS_OK);
	settings.blink_period_ms = 450;
	CHECK(Settings_Check(&settings) == SETTINGS_CRC_FAIL);
	settings.crc = Settings_CalculateCrc(&settings);
	CHECK(Settings_Check(&settings) == SETTINGS_OK);
	settings.version++;
	settings.crc = Settings_CalculateCrc(&settings);
	CHECK(Settings_Check(&settings) == SETTINGS_WRONG_VERSION);
}

static void TestBlinkPeriod(void) {
	Settings_t settings;

	Settings_SetDefaults(&settings);
	Settings_BlinkFaster(&settings);
	CHECK(settings.blink_period_ms == 450U);
	Settings_BlinkSlower(&settings);
	Settings_BlinkSlower(&settings);
	CHECK(settings.blink_period_ms == 550U);
	for (int i = 0; i < 100; i++) {
		Settings_BlinkFaster(&settings);
	}
	CHECK(settings.blink_period_ms == BLINK_PERIOD_MIN_MS);
	for (int i = 0; i < 100; i++) {
		Settings_BlinkSlower(&settings);
	}
	CHECK(settings.blink_period_ms == BLINK_PERIOD_MAX_MS);
}

/* ---- LED ----------------------------------------------------------------- */

/* Replacement of led_driver.c */
static bool pin_on;
static bool pin_is_pwm;
static uint32_t pin_duty;

void LedDriver_Init(void) {
}

void LedDriver_SetState(bool on) {
	pin_is_pwm = false;
	pin_on = on;
}

void LedDriver_SetDuty(uint32_t percent) {
	pin_is_pwm = true;
	pin_duty = percent;
}

void LedDriver_SetFrequency(uint32_t hz) {
	(void) hz;
}

static uint32_t led_time;

/* Runs the 10 ms LED tasks and writes down the flashes as '.' and '-' */
static void RecordFlashes(uint32_t duration, char *flashes) {
	uint32_t on_since = 0;
	bool previous = pin_on;

	for (uint32_t i = 0; i < duration; i += 10U) {
		led_time += 10U;
		Led_PatternTask(led_time);
		Led_RampTask(led_time);
		if (pin_on && !previous) {
			on_since = led_time;
		} else if (!pin_on && previous) {
			*flashes++ = led_time - on_since >= LED_PATTERN_LONG_MS ? '-' : '.';
		}
		previous = pin_on;
	}
	*flashes = '\0';
}

static void RunLed(uint32_t duration) {
	char flashes[64];

	RecordFlashes(duration, flashes);
}

static void TestLedBlinking(void) {
	char flashes[64];

	Led_Init();
	CHECK(!pin_on);
	Led_BlinkTask(0);
	CHECK(pin_on && Led_IsOn());
	Led_BlinkTask(0);
	CHECK(!pin_on);

	Led_DoubleFlashTask(led_time);
	Led_BlinkTask(0); /* paused during the double flash */
	RecordFlashes(1000, flashes);
	CHECK(strcmp(flashes, "..") == 0);
	CHECK(!pin_on);
	Led_BlinkTask(0);
	CHECK(pin_on);
}

static void TestLedManual(void) {
	Led_Init();
	Led_SetManual(true);
	CHECK(pin_on);
	Led_BlinkTask(0);
	Led_DoubleFlashTask(led_time);
	RunLed(1000);
	CHECK(pin_on);
	Led_ToggleManual();
	CHECK(!pin_on);
	Led_ToggleManual();
	CHECK(pin_on);
	Led_StartBlinking();
	CHECK(!pin_on && Led_GetMode() == LED_MODE_BLINK);
}

static void TestLedErrorSequences(void) {
	for (int error = ERROR_NONE + 1; error < ERROR_COUNT; error++) {
		char flashes[64];

		Led_Init();
		Led_ShowError(Error_GetPattern(error), led_time);
		RecordFlashes(10000, flashes);
		CHECK(strcmp(flashes, Error_GetPattern(error)) == 0);
	}
}

static void TestLedErrorHasPriority(void) {
	Led_Init();
	Led_SetPwmDuty(60);
	Led_StartPwm();
	RunLed(1000);
	CHECK(pin_is_pwm && pin_duty == 60U);
	Led_ShowError("--", led_time);
	CHECK(!pin_is_pwm && !pin_on);
	RunLed(200);
	CHECK(!pin_is_pwm && pin_on);
	Led_SetPwmDuty(30); /* commands do not interrupt the sequence */
	CHECK(!pin_is_pwm && pin_on);
	RunLed(2000);
	CHECK(pin_is_pwm && pin_duty == 30U);

	Led_SetManual(true);
	Led_ShowError(".", led_time);
	CHECK(!pin_on);
	Led_ToggleManual(); /* changes the state shown after the sequence */
	RunLed(1000);
	CHECK(!pin_on);
}

static void TestLedNewErrorRestartsSequence(void) {
	char flashes[64];

	Led_Init();
	Led_ShowError("-----", led_time);
	RunLed(300);
	Led_ShowError("...", led_time);
	RecordFlashes(3000, flashes);
	CHECK(strcmp(flashes, "...") == 0);
}

static void TestLedPwmRamp(void) {
	Led_Init();
	Led_SetPwmDuty(50);
	Led_StartPwm();
	CHECK(pin_is_pwm && pin_duty == 0U);
	RunLed(250);
	CHECK(pin_duty == 25U);
	RunLed(1000);
	CHECK(pin_duty == 50U);
	Led_StartPwm(); /* repeated command does not restart the ramp */
	CHECK(pin_duty == 50U);
	Led_StartBlinking();
	CHECK(!pin_is_pwm);
}

static void TestLedFading(void) {
	uint32_t min = 100;
	uint32_t max = 0;
	int turns = 0;

	Led_Init();
	Led_SetPwmDuty(80);
	Led_StartPwm();
	RunLed(1000);
	CHECK(Led_ToggleFading());
	for (uint32_t previous = pin_duty, falling = 1, i = 0; i < 500U; i++) {
		RunLed(10);
		min = pin_duty < min ? pin_duty : min;
		max = pin_duty > max ? pin_duty : max;
		if (pin_duty != previous && falling != (pin_duty < previous)) {
			falling = !falling;
			turns++;
		}
		previous = pin_duty;
	}
	CHECK(min == 0U && max == 80U);
	CHECK(turns == 6);
	CHECK(!Led_ToggleFading());
	RunLed(1000);
	CHECK(pin_duty == 80U);
}

int main(void) {
	TestSchedulerPeriod();
	TestSchedulerHasNoDrift();
	TestSchedulerSkipsMissedRuns();
	TestSchedulerTimeOverflow();
	TestButtonSequences();
	TestButtonLongPress();
	TestButtonIgnoresBouncing();
	TestValidCommands();
	TestCommandErrors();
	TestFlashCommands();
	TestErrorPatternsAreUnique();
	TestSettingsRecord();
	TestBlinkPeriod();
	TestLedBlinking();
	TestLedManual();
	TestLedErrorSequences();
	TestLedErrorHasPriority();
	TestLedNewErrorRestartsSequence();
	TestLedPwmRamp();
	TestLedFading();

	printf("%d checks, %d failed\n", checks, failures);
	return failures == 0 ? 0 : 1;
}
