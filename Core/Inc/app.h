/*
 * app.h
 *
 * Application logic of the command console.
 */

#ifndef INC_APP_H_
#define INC_APP_H_

void App_Init(void);

/* One pass of the main loop. Never waits. */
void App_Process(void);

#endif /* INC_APP_H_ */
