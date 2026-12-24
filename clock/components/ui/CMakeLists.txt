file(GLOB FONTS fonts/*.c)
idf_component_register(SRCS ui.c assets/ui_assets.c ${FONTS} INCLUDE_DIRS . REQUIRES lvgl PRIV_REQUIRES core)
target_compile_definitions(${COMPONENT_LIB} PRIVATE ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets")
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wno-format-truncation)
