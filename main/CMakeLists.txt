# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-only
idf_component_register(
	SRCS
		"main.c"
		"entry.c"
	PRIV_REQUIRES
		esp_app_format
		fatfs
		nvs_flash
		badge-bsp
		pax-gfx
		game
		tpk_audio
		tpk_sdlog
		tpk_crashlog
	INCLUDE_DIRS
		"."
)
if(SW_TEST)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE SW_TEST=1 LOG_LOCAL_LEVEL=ESP_LOG_INFO)
endif()
if(SW_AUTORUN)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE SW_AUTORUN=1)
endif()
if(SW_RELEASE)
	target_compile_definitions(${COMPONENT_LIB} PRIVATE SW_RELEASE=1)
endif()

# entry.c runs before ESP-IDF's own start-up code.
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,-e,sw_call_start_cpu0" "-Wl,-u,sw_call_start_cpu0")
