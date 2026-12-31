/*
 * button.c
 *
 * Debouncing of the button and recognition of press sequences.
 */

#include "button.h"

static void OnRelease(Button_t *button, uint32_t held_ms) {
	if (held_ms > BUTTON_SHORT_PRESS_MS) {
		button->clicks = 0;
	} else if (button->clicks < UINT8_MAX) {
		button->clicks++;
	}
}

static ButtonEvent_t FinishSequence(Button_t *button) {
	uint8_t clicks = button->clicks;

	button->clicks = 0;
	switch (clicks) {
	case 1:
		return BUTTON_EVENT_SINGLE_PRESS;
	case 2:
		return BUTTON_EVENT_DOUBLE_PRESS;
	case 3:
		return BUTTON_EVENT_TRIPLE_PRESS;
	default:
		return BUTTON_EVENT_NONE;
	}
}

ButtonEvent_t Button_Update(Button_t *button, bool raw, uint32_t now) {
	if (raw != button->raw) {
		button->raw = raw;
		button->raw_since = now;
	}

	if (raw != button->pressed && now - button->raw_since >= BUTTON_DEBOUNCE_MS) {
		uint32_t previous_change = button->changed_at;

		button->pressed = raw;
		button->changed_at = now;
		if (raw) {
			button->long_reported = false;
		} else {
			OnRelease(button, now - previous_change);
		}
	}

	uint32_t elapsed = now - button->changed_at;
	if (button->pressed) {
		if (!button->long_reported && elapsed >= BUTTON_LONG_PRESS_MS) {
			button->long_reported = true;
			return BUTTON_EVENT_LONG_PRESS;
		}
	} else if (button->clicks > 0U && elapsed >= BUTTON_SEQUENCE_GAP_MS) {
		return FinishSequence(button);
	}
	return BUTTON_EVENT_NONE;
}
