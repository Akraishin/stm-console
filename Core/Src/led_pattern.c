/*
 * led_pattern.c
 *
 * Player of LED flash sequences written like Morse code.
 */

#include "led_pattern.h"

#include <stddef.h>

void LedPattern_Start(LedPattern_t *pattern, const char *symbols, uint32_t now) {
	pattern->symbols = symbols;
	pattern->on = false;
	pattern->changed_at = now;
}

void LedPattern_Stop(LedPattern_t *pattern) {
	pattern->symbols = NULL;
	pattern->on = false;
}

bool LedPattern_IsActive(const LedPattern_t *pattern) {
	return pattern->symbols != NULL;
}

void LedPattern_Update(LedPattern_t *pattern, uint32_t now) {
	if (!LedPattern_IsActive(pattern)) {
		return;
	}

	uint32_t duration = LED_PATTERN_GAP_MS;
	if (pattern->on) {
		duration = *pattern->symbols == '-' ?
				LED_PATTERN_LONG_MS : LED_PATTERN_SHORT_MS;
	}
	if (now - pattern->changed_at < duration) {
		return;
	}

	pattern->changed_at = now;
	if (pattern->on) {
		pattern->on = false;
		pattern->symbols++;
	} else if (*pattern->symbols != '\0') {
		pattern->on = true;
	} else {
		LedPattern_Stop(pattern);
	}
}
