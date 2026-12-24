# LVGL 9.2.2, set up by ../ui/lv_conf.h
file(GLOB_RECURSE SRCS src/*.c)
list(FILTER SRCS EXCLUDE REGEX "/(vg_lite|nxp|renesas|sdl|dma2d|thorvg|drivers|nema_gfx)/")
idf_component_register(SRCS ${SRCS} INCLUDE_DIRS . ../ui REQUIRES esp_timer)
target_compile_definitions(${COMPONENT_LIB} PUBLIC LV_CONF_INCLUDE_SIMPLE)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -w)
