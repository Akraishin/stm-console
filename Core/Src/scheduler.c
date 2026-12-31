/*
 * scheduler.c
 *
 * Cyclic tasks executed from the main loop.
 */

#include "scheduler.h"

bool Scheduler_IsDue(Task_t *task, uint32_t now) {
	/* Unsigned subtraction stays correct when the time counter overflows */
	if (now - task->last_run < task->period_ms) {
		return false;
	}

	/* Counting from the planned moment keeps the period free of drift */
	task->last_run += task->period_ms;
	if (now - task->last_run >= task->period_ms) {
		/* Late by more than one period: skip the missed runs */
		task->last_run = now;
	}
	return true;
}
