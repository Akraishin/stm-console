/*
 * log.h
 *
 * Diagnostic messages. The format is the same as in printf.
 */

#ifndef INC_LOG_H_
#define INC_LOG_H_

#include "console.h"

#define LOGI(format, ...) Console_Printf("[INFO] " format "\r\n", ##__VA_ARGS__)
#define LOGW(format, ...) Console_Printf("[WARN] " format "\r\n", ##__VA_ARGS__)
#define LOGE(format, ...) Console_Printf("[ERROR] " format "\r\n", ##__VA_ARGS__)

#endif /* INC_LOG_H_ */
