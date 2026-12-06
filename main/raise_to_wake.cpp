// raise_to_wake.cpp
//
// Raise-to-wake: turns the screen on when the user lifts the wrist to look at
// the watch.
//
// How it works:
//   - The on-board accelerometer (QMI8658C, I2C) is read every SAMPLE_MS.
//   - "facing" is the acceleration along the axis that is perpendicular to the
//     screen, in g. It is about +1 when the screen looks up, about 0 when the
//     screen looks sideways (arm hanging down).
//   - A raise is detected when "facing" goes from low (below LOW_FACING) to
//     high (above HIGH_FACING) within MAX_RAISE_MS, and then stays high and
//     steady for STABLE_SAMPLES samples. "Steady" means the total acceleration
//     is close to 1 g, so shaking the arm does not count.
//   - A watch that just lies on a table with the screen up never goes from low
//     to high, so it does not trigger.
//   - After a trigger, there is a pause of COOLDOWN_MS.
//
// The detection is a simple rule that may need tuning for your wrist: see the
// constants below.

#include "raise_to_wake.h"

#include <math.h>
#include "bsp/esp32_s3_touch_lcd_1_69.h"   // bsp_i2c_get_handle(), bsp_display_lock()
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "screen_saver.h"                  // screenSaverWake()

// Everything in an anonymous namespace is private to this file.
namespace
{
    const char *TAG = "RAISE";

    // ---- Accelerometer chip (QMI8658C) ----
    constexpr uint8_t IMU_ADDRESS        = 0x6B;   // I2C address (some boards use 0x6A)
    constexpr uint8_t REG_WHO_AM_I       = 0x00;   // chip identifier
    constexpr uint8_t WHO_AM_I_VALUE     = 0x05;
    constexpr uint8_t REG_CTRL1          = 0x02;   // interface settings
    constexpr uint8_t REG_CTRL2          = 0x03;   // accelerometer range and data rate
    constexpr uint8_t REG_CTRL7          = 0x08;   // sensor enable
    constexpr uint8_t REG_AX_L           = 0x35;   // first data register: X low byte
    constexpr uint8_t CTRL1_ADDR_AUTO_INC = 0x40;  // read several registers in a row
    constexpr uint8_t CTRL2_RANGE_4G     = 0x10;   // measuring range +-4 g
    constexpr uint8_t CTRL2_ODR_62_5HZ   = 0x07;   // data rate 62.5 Hz
    constexpr uint8_t CTRL7_ACCEL_ENABLE = 0x01;   // switch the accelerometer on
    constexpr float   G_PER_LSB          = 1.0f / 8192.0f;   // +-4 g over 16 bits: 8192 counts per g
    constexpr int     I2C_SPEED_HZ       = 100000;
    constexpr int     I2C_TIMEOUT_MS     = 100;

    // ---- Detection settings (tune these) ----
    // +1 if the axis reads about +1 g when the watch lies screen UP,
    // -1 if it reads about -1 g in that position. Check it with LOG_AXES.
    constexpr float   SCREEN_FACING_SIGN = -1.0f;
    constexpr float   LOW_FACING         = 0.30f;   // az above this: the arm is NOT raised
    constexpr float   HIGH_FACING        = 0.75f;   // az below this: the screen faces the user
    constexpr float   MIN_G              = 0.75f;   // total acceleration must stay in this range
    constexpr float   MAX_G              = 1.25f;   // (about 1 g means: not shaking)
    constexpr int     STABLE_SAMPLES     = 4;       // how many samples in a row must be "high and steady"
    constexpr int64_t MAX_RAISE_MS       = 1500;    // the low -> high change must happen within this time
    constexpr int64_t COOLDOWN_MS        = 2000;    // pause after a trigger
    constexpr int     SAMPLE_MS          = 50;      // how often the accelerometer is read

    // true: print the acceleration to the log twice a second. Use it to find
    // SCREEN_FACING_SIGN and to tune the thresholds, then set it to false.
    constexpr bool    LOG_AXES           = true;

    i2c_master_dev_handle_t imu = nullptr;

    esp_err_t writeRegister(uint8_t reg, uint8_t value)
    {
        uint8_t data[2] = { reg, value };
        return i2c_master_transmit(imu, data, sizeof(data), I2C_TIMEOUT_MS);
    }

    esp_err_t readRegister(uint8_t reg, uint8_t *value)
    {
        return i2c_master_transmit_receive(imu, &reg, 1, value, 1, I2C_TIMEOUT_MS);
    }

    // Reads the acceleration on three axes, in g.
    esp_err_t readAcceleration(float *ax, float *ay, float *az)
    {
        uint8_t reg = REG_AX_L;
        uint8_t data[6];   // X low, X high, Y low, Y high, Z low, Z high

        esp_err_t result = i2c_master_transmit_receive(
            imu, &reg, 1, data, sizeof(data), I2C_TIMEOUT_MS);

        if (result != ESP_OK)
        {
            return result;
        }

        // Every value is a signed 16-bit number, low byte first.
        int16_t rawX = static_cast<int16_t>((data[1] << 8) | data[0]);
        int16_t rawY = static_cast<int16_t>((data[3] << 8) | data[2]);
        int16_t rawZ = static_cast<int16_t>((data[5] << 8) | data[4]);

        *ax = rawX * G_PER_LSB;
        *ay = rawY * G_PER_LSB;
        *az = rawZ * G_PER_LSB;

        return ESP_OK;
    }

    // Wakes the screen. The screen saver and LVGL need the display lock.
    void wakeScreen()
    {
        if (bsp_display_lock(100))
        {
            screenSaverWake();
            bsp_display_unlock();
        }
    }

    // The detection task.
    void raiseTask(void *)
    {
        int     stableCount     = 0;
        int64_t lastLowMs       = -100000;   // the last time the screen was NOT facing up (far in the past)
        int64_t cooldownUntilMs = 0;
        int64_t lastLogMs       = 0;
        int     failCount       = 0;

        while (true)
        {
            vTaskDelay(pdMS_TO_TICKS(SAMPLE_MS));

            float ax, ay, az;
            if (readAcceleration(&ax, &ay, &az) != ESP_OK)
            {
                if (++failCount == 10)
                {
                    ESP_LOGE(TAG, "accelerometer read keeps failing");
                }
                continue;
            }
            failCount = 0;

            int64_t nowMs = esp_timer_get_time() / 1000;

            float facing    = SCREEN_FACING_SIGN * az;                      // how much the screen looks up
            float magnitude = sqrtf(ax * ax + ay * ay + az * az);           // total acceleration, about 1 g at rest

            if (LOG_AXES && nowMs - lastLogMs >= 500)
            {
                lastLogMs = nowMs;
                ESP_LOGI(TAG, "ax=%.2f ay=%.2f az=%.2f  facing=%.2f  total=%.2f",
                         ax, ay, az, facing, magnitude);
            }

            // Remember when the screen was last NOT facing the user.
            if (facing < LOW_FACING)
            {
                lastLowMs = nowMs;
            }

            // Count the samples in a row that are "facing the user and steady".
            bool steady = (magnitude >= MIN_G && magnitude <= MAX_G);

            if (facing > HIGH_FACING && steady)
            {
                ++stableCount;
            }
            else
            {
                stableCount = 0;
            }

            // The raise is complete: the change from low to high was recent and
            // the new position is stable.
            if (stableCount >= STABLE_SAMPLES &&
                nowMs - lastLowMs <= MAX_RAISE_MS &&
                nowMs >= cooldownUntilMs)
            {
                ESP_LOGI(TAG, "raise detected");
                wakeScreen();

                cooldownUntilMs = nowMs + COOLDOWN_MS;
                lastLowMs       = -100000;   // require a new "low" before the next trigger
                stableCount     = 0;
            }
        }
    }
}

void raiseToWakeInit()
{
    // Reuse the I2C bus that the board support package already opened (the
    // same bus as the RTC and the touch controller).
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();

    if (bus == nullptr)
    {
        ESP_LOGE(TAG, "no I2C bus");
        return;
    }

    i2c_device_config_t config = {};
    config.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    config.device_address  = IMU_ADDRESS;
    config.scl_speed_hz    = I2C_SPEED_HZ;

    if (i2c_master_bus_add_device(bus, &config, &imu) != ESP_OK)
    {
        ESP_LOGE(TAG, "cannot add the accelerometer to the I2C bus");
        return;
    }

    // Check that the chip answers.
    uint8_t id = 0;
    if (readRegister(REG_WHO_AM_I, &id) != ESP_OK)
    {
        ESP_LOGE(TAG, "the accelerometer does not answer at address 0x%02X (try 0x6A)", IMU_ADDRESS);
        return;
    }

    if (id != WHO_AM_I_VALUE)
    {
        ESP_LOGW(TAG, "unexpected chip id 0x%02X (expected 0x%02X), trying anyway", id, WHO_AM_I_VALUE);
    }

    // Configure: auto-increment, range +-4 g at 62.5 Hz, then switch it on.
    writeRegister(REG_CTRL1, CTRL1_ADDR_AUTO_INC);
    writeRegister(REG_CTRL2, CTRL2_RANGE_4G | CTRL2_ODR_62_5HZ);
    writeRegister(REG_CTRL7, CTRL7_ACCEL_ENABLE);

    xTaskCreate(raiseTask, "raise", 3072, nullptr, 2, nullptr);
}