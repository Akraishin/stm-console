/*
 * scheduler.h
 *
 * Cyclic tasks executed from the main loop. A task must never wait for
 * anything, because all of them share one thread.
 */

#ifndef INC_SCHEDULER_H_
#define INC_SCHEDULER_H_

#include <stdbool.h>
#include <stdint.h>

typedef struct {
	void (*run)(uint32_t now);
	uint32_t period_ms;
	uint32_t last_run;
} Task_t;

/* Returns true when the task has to be executed now and starts its next
 * period. */
bool Scheduler_IsDue(Task_t *task, uint32_t now);

#endif /* INC_SCHEDULER_H_ */
