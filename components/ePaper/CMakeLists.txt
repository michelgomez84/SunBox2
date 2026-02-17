idf_component_register(
    SRCS "epdif.c" "./lib/e-Paper/EPD_4in2_V2.c" "./lib/GUI/GUI_Paint.c" "./lib/GUI/GUI_BMPfile.c" "./lib/Fonts/font8.c" "./lib/Fonts/font12.c" "./lib/Fonts/font16.c" "./lib/Fonts/font20.c" "./lib/Fonts/font24.c"
    INCLUDE_DIRS "." "./lib/Config" "./lib/GUI" "./lib/Fonts" "./lib/e-Paper"
    REQUIRES driver esp_timer
)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error=format)

