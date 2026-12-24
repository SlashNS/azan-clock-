idf_component_register(SRCS app.c api.c settings.c prayer.c library.c player.c mp3.c catalog.c secure.c update.c INCLUDE_DIRS . PRIV_REQUIRES json pthread mbedtls)
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wno-format-truncation)
set_source_files_properties(mp3.c PROPERTIES COMPILE_OPTIONS "-w")
