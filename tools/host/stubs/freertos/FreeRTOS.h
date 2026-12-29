// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
typedef void* QueueHandle_t;
typedef int   portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define taskENTER_CRITICAL(l) ((void)(l))
#define taskEXIT_CRITICAL(l) ((void)(l))
#define pdMS_TO_TICKS(n) (n)
#define vTaskDelay(n) ((void)0)
#define vTaskDelete(t) ((void)0)
#define xTaskCreatePinnedToCore(f, n, s, a, p, h, c) f(a)
