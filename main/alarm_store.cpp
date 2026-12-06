// alarm_store.cpp
//
// Stores the alarms: in RAM while the program runs, and in the NVS flash
// storage so they survive a restart.
//
// Thread safety rule: all alarm data is used only while the display lock is
// held (the clock task checks the alarms inside its locked block, and the
// screens run inside LVGL callbacks), so no extra mutex is needed.

#include "alarm_store.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

// Everything in an anonymous namespace is private to this file.
namespace
{
    const char *TAG = "ALARMS";

    // Where the alarms are kept in the flash storage. The "_v1" in the key
    // lets a future version of the data format use a new key.
    const char *NVS_NAMESPACE = "watch";
    const char *NVS_KEY       = "alarms_v1";

    Alarm alarms[ALARM_COUNT];

    // The last minute (hour * 60 + minute) that was checked. Used to report an
    // alarm only once, even though alarmsCheck() is called every second.
    int lastCheckedMinute = -1;

    // Default alarms: all switched off, sound on, at different hours.
    void setDefaults()
    {
        static const uint8_t DEFAULT_HOURS[ALARM_COUNT] = { 7, 8, 9, 12, 22 };

        for (int i = 0; i < ALARM_COUNT; ++i)
        {
            alarms[i].hour    = DEFAULT_HOURS[i];
            alarms[i].minute  = 0;
            alarms[i].enabled = false;
            alarms[i].sound   = true;
        }
    }

    // Writes all alarms to the flash storage.
    void save()
    {
        nvs_handle_t handle;

        if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK)
        {
            ESP_LOGE(TAG, "cannot open NVS for writing");
            return;
        }

        esp_err_t err = nvs_set_blob(handle, NVS_KEY, alarms, sizeof(alarms));
        if (err == ESP_OK)
        {
            err = nvs_commit(handle);
        }

        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "saving alarms failed: %s", esp_err_to_name(err));
        }

        nvs_close(handle);
    }

    int clampIndex(int index)
    {
        if (index < 0) return 0;
        if (index >= ALARM_COUNT) return ALARM_COUNT - 1;
        return index;
    }
}

void alarmsInit()
{
    // Start the flash storage. If it is full or has an old format, erase it.
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND)
    {
        nvs_flash_erase();
        err = nvs_flash_init();
    }

    setDefaults();

    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "NVS init failed: %s", esp_err_to_name(err));
        return;
    }

    // Try to load the saved alarms.
    nvs_handle_t handle;
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    {
        return;   // nothing saved yet: keep the defaults
    }

    Alarm  loaded[ALARM_COUNT];
    size_t size = sizeof(loaded);

    if (nvs_get_blob(handle, NVS_KEY, loaded, &size) == ESP_OK && size == sizeof(loaded))
    {
        for (int i = 0; i < ALARM_COUNT; ++i)
        {
            // Ignore an entry with impossible values.
            if (loaded[i].hour < 24 && loaded[i].minute < 60)
            {
                alarms[i] = loaded[i];
            }
        }
    }

    nvs_close(handle);
}

Alarm alarmGet(int index)
{
    return alarms[clampIndex(index)];
}

void alarmSet(int index, const Alarm &alarm)
{
    Alarm &target = alarms[clampIndex(index)];

    target         = alarm;
    target.hour    = alarm.hour   < 24 ? alarm.hour   : 23;
    target.minute  = alarm.minute < 60 ? alarm.minute : 59;

    save();
}

int alarmsCheck(const RTC_Time *now)
{
    int minuteOfDay = now->hours * 60 + now->minutes;

    // Already checked during this minute.
    if (minuteOfDay == lastCheckedMinute)
    {
        return -1;
    }

    lastCheckedMinute = minuteOfDay;

    for (int i = 0; i < ALARM_COUNT; ++i)
    {
        if (alarms[i].enabled &&
            alarms[i].hour == now->hours &&
            alarms[i].minute == now->minutes)
        {
            return i;
        }
    }

    return -1;
}