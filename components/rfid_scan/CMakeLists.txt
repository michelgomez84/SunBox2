idf_component_register(
    SRCS "rfid_driver.cpp" "./lib/MFRC522_I2C.cpp" "./rfid_driver.cpp"
    INCLUDE_DIRS "./lib" "."
    REQUIRES arduino-esp32
)


target_compile_options(${COMPONENT_LIB} PRIVATE -Wno-error=maybe-uninitialized)
