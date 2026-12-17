idf_component_register(
    SRCS
        "EMG_Gabungan_LED.cpp"
        "Acquisition.cpp"
        "Display.cpp"
        "SerialReport.cpp"
        "DFS.cpp"

    INCLUDE_DIRS
        "."

    REQUIRES
        arduino-esp32
        Adafruit_SSD1306
        Adafruit-GFX-Library

    PRIV_REQUIRES
        esp_timer
        esp_pm
)