idf_component_register(SRCS "game2048_screen.cpp" "game2048.cpp" "raise_to_wake.cpp" "edit_alarm_screen.cpp" "alarms_screen.cpp" "alarm_ring_screen.cpp" "alarm_store.cpp" "buzzer.cpp" "edit_date_screen.cpp" "edit_time_screen.cpp" "time_edit_common.cpp" "set_time_screen.cpp" "screen_saver.cpp" "flashlight_screen.cpp" "timer_screen.cpp" "time_digits.cpp" "stopwatch_screen.cpp" "apps_screen.cpp" "brightness_screen.cpp" "settings_screen.cpp" "navigation.cpp" "clock_screen_one.cpp" "main.cpp" "rtc.cpp" "fonts/science_gothic_48.c" "fonts/science_gothic_18.c"
                    INCLUDE_DIRS "."
                    REQUIRES esp32_s3_touch_lcd_1_69
                    PRIV_REQUIRES esp_timer nvs_flash esp_driver_ledc)
