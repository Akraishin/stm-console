/*
 * led_driver.c
 *
 * Hardware access for the LED LD2 (PA5).
 */

#include "led_driver.h"

#include "main.h"
#include "tim.h"

#define TIMER_CLOCK_HZ 1000000U /* TIM2: 170 MHz / (169 + 1) */

static bool pin_is_pwm;

static void SelectPinFunction(bool pwm) {
	if (pwm == pin_is_pwm) {
		return;
	}
	pin_is_pwm = pwm;

	GPIO_InitTypeDef init = {
			.Pin = ld2_Pin,
			.Mode = pwm ? GPIO_MODE_AF_PP : GPIO_MODE_OUTPUT_PP,
			.Pull = GPIO_NOPULL,
			.Speed = GPIO_SPEED_FREQ_LOW,
			.Alternate = GPIO_AF1_TIM2,
	};
	HAL_GPIO_Init(ld2_GPIO_Port, &init);
}

void LedDriver_Init(void) {
	if (HAL_TIM_PWM_Start(&htim2, TIM_CHANNEL_1) != HAL_OK) {
		Error_Handler();
	}
}

void LedDriver_SetState(bool on) {
	HAL_GPIO_WritePin(ld2_GPIO_Port, ld2_Pin,
			on ? GPIO_PIN_SET : GPIO_PIN_RESET);
	SelectPinFunction(false);
	/* The same PWM channel is also connected to PA0 */
	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, 0U);
}

void LedDriver_SetDuty(uint32_t percent) {
	uint32_t period = __HAL_TIM_GET_AUTORELOAD(&htim2) + 1U;

	/* A compare value equal to the period gives a constant high level */
	__HAL_TIM_SET_COMPARE(&htim2, TIM_CHANNEL_1, period * percent / 100U);
	SelectPinFunction(true);
}

void LedDriver_SetFrequency(uint32_t hz) {
	__HAL_TIM_SET_AUTORELOAD(&htim2, TIMER_CLOCK_HZ / hz - 1U);

	/* Restart the counter: if it were already above the new limit, it would
	 * count up to 2^32 before the next period. */
	(void) HAL_TIM_GenerateEvent(&htim2, TIM_EVENTSOURCE_UPDATE);
}
