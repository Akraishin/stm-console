/*
 * led_pattern.h
 *
 * Player of LED flash sequences written like Morse code:
 * '.' is a short flash, '-' is a long flash.
 */

#ifndef INC_LED_PATTERN_H_
#define INC_LED_PATTERN_H_

#include <stdbool.h>
#include <stdint.h>

#define LED_PATTERN_SHORT_MS 100U
#define LED_PATTERN_LONG_MS  500U
#define LED_PATTERN_GAP_MS   150U /* before, between and after the flashes */

/* A zero-initialised structure is an idle player. */
typedef struct {
	const char *symbols; /* the current symbol, NULL when idle */
	bool on;
	uint32_t changed_at;
} LedPattern_t;

void LedPattern_Start(LedPattern_t *pattern, const char *symbols, uint32_t now);
void LedPattern_Stop(LedPattern_t *pattern);
bool LedPattern_IsActive(const LedPattern_t *pattern);
void LedPattern_Update(LedPattern_t *pattern, uint32_t now);

#endif /* INC_LED_PATTERN_H_ */
