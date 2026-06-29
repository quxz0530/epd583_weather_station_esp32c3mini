set(ARDUINO_LIB_ROOT "${CMAKE_CURRENT_LIST_DIR}/vendor")

set(ARDUINO_LIB_SRCS
    "${ARDUINO_LIB_ROOT}/GxEPD2/src/GxEPD2_EPD.cpp"
    "${ARDUINO_LIB_ROOT}/GxEPD2/src/epd/GxEPD2_583_T8.cpp"
    "${ARDUINO_LIB_ROOT}/U8g2_for_Adafruit_GFX/src/U8g2_for_Adafruit_GFX.cpp"
    "${ARDUINO_LIB_ROOT}/U8g2_for_Adafruit_GFX/src/u8g2_fonts.c"
    "${ARDUINO_LIB_ROOT}/WiFiManager/WiFiManager.cpp"
    "${ARDUINO_LIB_ROOT}/Adafruit_GFX_Library/Adafruit_GFX.cpp"
    "${ARDUINO_LIB_ROOT}/Adafruit_GFX_Library/Adafruit_GrayOLED.cpp"
    "${ARDUINO_LIB_ROOT}/Adafruit_GFX_Library/Adafruit_SPITFT.cpp"
    "${ARDUINO_LIB_ROOT}/Adafruit_GFX_Library/glcdfont.c"
    "${ARDUINO_LIB_ROOT}/Adafruit_BusIO/Adafruit_BusIO_Register.cpp"
    "${ARDUINO_LIB_ROOT}/Adafruit_BusIO/Adafruit_I2CDevice.cpp"
    "${ARDUINO_LIB_ROOT}/Adafruit_BusIO/Adafruit_GenericDevice.cpp"
    "${ARDUINO_LIB_ROOT}/Adafruit_BusIO/Adafruit_SPIDevice.cpp"
)

idf_component_register(
    SRCS ${ARDUINO_LIB_SRCS}
    INCLUDE_DIRS
        "vendor/GxEPD2/src"
        "vendor/U8g2_for_Adafruit_GFX/src"
        "vendor/WiFiManager"
        "vendor/Adafruit_GFX_Library"
        "vendor/Adafruit_GFX_Library/Fonts"
        "vendor/Adafruit_BusIO"
        "vendor/ArduinoJson/src"
    REQUIRES arduino-esp32
)
