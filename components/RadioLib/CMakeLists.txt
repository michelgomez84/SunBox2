cmake_minimum_required(VERSION 3.13)

# first gather the files since this is needed for both ESP-IDF as well as other builds
file(GLOB_RECURSE RADIOLIB_SOURCES
  "lib/src/*.cpp"
)

# exclude all HAL source files
list(FILTER RADIOLIB_SOURCES EXCLUDE REGEX "lib/src/hal/.*\\.cpp")

#Include HAL for ESP32-S3
#list(APPEND RADIOLIB_SOURCES "lib/src/hal/ESP32S3/ESP32S3Hal.cpp")



  # Build RadioLib as an ESP-IDF component
  # required because ESP-IDF runs cmake in script mode
  # and needs idf_component_register()

  idf_component_register(
    SRCS ${RADIOLIB_SOURCES} "radiolib_driver.cpp"
    INCLUDE_DIRS . lib
    REQUIRES driver freertos spi_flash esp_timer esp_rom #not sure we need all of these

  )


