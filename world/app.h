/* SPDX-License-Identifier: MPL-2.0 */
/* Little World: every key wakes a friend, always in the same place, with a sound that always fits. */
#pragma once
#include <stdint.h>
#include "plat.h"
#define APP_NAME "LITTLE WORLD"
#define APP_SPLASH_RGB RGB(242, 140, 40)
#define APP_BLOCK 256u
#define APP_CANVAS_PX (240u * 64u)       /* the kit's own small canvas: the world draws on its own two */
#define APP_TOUCH                        /* how hard a key lands (lib/touch.h) */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u}
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
