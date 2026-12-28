#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Builds and runs input_test.c for both games. usage: input_test.sh [folder of
# another version of components/game/port]
set -e
cd "$(dirname "$0")/../.."
port=${1:-components/game/port}
kit=port-kit/components/tpk_badge_hid w=build/input
mkdir -p $w/freertos $w/bsp $w/usb
cat > $w/esp_log.h <<'H'
#pragma once
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_NOT_SUPPORTED 0x106
#define ESP_LOGE(...) ((void)0)
#define ESP_LOGW(...) ((void)0)
#define ESP_LOGI(...) ((void)0)
#define esp_err_to_name(e) ""
H
echo '#include "esp_log.h"' > $w/esp_err.h
cat > $w/freertos/FreeRTOS.h <<'H'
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
H
for f in task queue semphr; do echo '#include "freertos/FreeRTOS.h"' > $w/freertos/$f.h; done
printf '#pragma once\n#include "esp_log.h"\n#include "freertos/FreeRTOS.h"\n#define bsp_input_get_queue(q) (*(q) = NULL)\n' > $w/bsp/input.h
printf '#pragma once\n#include <stdbool.h>\n#define bsp_power_set_usb_host_boost_enabled(on) ESP_OK\n' > $w/bsp/power.h
printf '#pragma once\ntypedef int hid_host_driver_event_t;\n' > $w/usb/hid.h
printf '#pragma once\n#include "usb/hid.h"\n#include "freertos/FreeRTOS.h"\ntypedef void* hid_host_device_handle_t;\n' > $w/usb/hid_host.h
result=0
for game in xwing tie; do
    engine=OpenXW flag=
    [ $game = xwing ] || { engine=OpenTIE; flag=-DSW_GAME_TIE=1; }
    cc -g -O1 -fsanitize=address,undefined $flag -I$w -I"$port" -Icomponents/game/shim -I$engine/aeron/include -I$engine/aeron/src \
        -I$kit/include -Imanaged_components/badgeteam__hid-host/include tools/host/input_test.c \
        "$port"/sw_input.c "$port"/sw_pad.c "$port"/sw_usb.c -lm -o $w/test-$game
    echo "$game:"; $w/test-$game || result=1
done
exit $result
