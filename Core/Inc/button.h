/*
 * button.h
 *
 * Debouncing of the button and recognition of press sequences.
 */

#ifndef INC_BUTTON_H_
#define INC_BUTTON_H_

#include <stdbool.h>
#include <stdint.h>

#define BUTTON_DEBOUNCE_MS     20U
#define BUTTON_SHORT_PRESS_MS  800U  /* a longer press cancels the sequence */
#define BUTTON_LONG_PRESS_MS   5000U
#define BUTTON_SEQUENCE_GAP_MS 300U  /* silence that ends a sequence */

typedef enum {
	BUTTON_EVENT_NONE,
	BUTTON_EVENT_SINGLE_PRESS,
	BUTTON_EVENT_DOUBLE_PRESS,
	BUTTON_EVENT_TRIPLE_PRESS,
	BUTTON_EVENT_LONG_PRESS
} ButtonEvent_t;

/* A zero-initialised structure is a released button. */
typedef struct {
	bool raw;            /* last reading of the pin */
	bool pressed;        /* debounced state */
	bool long_reported;
	uint8_t clicks;
	uint32_t raw_since;
	uint32_t changed_at; /* time of the last debounced change */
} Button_t;

/* Call periodically (every few ms) with the current state of the pin. */
ButtonEvent_t Button_Update(Button_t *button, bool raw, uint32_t now);

#endif /* INC_BUTTON_H_ */
