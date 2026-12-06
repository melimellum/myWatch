// buzzer.cpp
//
// Driver for the on-board passive buzzer.
//
// A passive buzzer makes sound only when it receives a signal with a
// frequency, so we generate a square wave with the LEDC (PWM) peripheral.
// The beeps are timed by an esp_timer, so playing them never blocks other
// code. Between beeps (and after the last one) the output is kept LOW, which
// also keeps the buzzer from wasting power.

#include "buzzer.h"

#include "driver/ledc.h"
#include "esp_timer.h"

// Everything in an anonymous namespace is private to this file.
namespace
{
    // The buzzer pin depends on the board version:
    //   new version (model name printed on the board): GPIO42
    //   old version:                                   GPIO33
    constexpr int BUZZER_GPIO = 42;

    // LEDC resources. The display backlight also uses LEDC (inside the board
    // support package), so we use a timer and a channel far from the usual
    // first ones to avoid a clash.
    constexpr ledc_mode_t      BUZZER_MODE    = LEDC_LOW_SPEED_MODE;
    constexpr ledc_timer_t     BUZZER_TIMER   = LEDC_TIMER_3;
    constexpr ledc_channel_t   BUZZER_CHANNEL = LEDC_CHANNEL_7;
    constexpr ledc_timer_bit_t BUZZER_RES     = LEDC_TIMER_10_BIT;   // duty range 0..1023

    constexpr uint32_t BUZZER_FREQ_HZ = 2700;   // tone frequency; try 2000..4000 if it is too quiet
    constexpr uint32_t BUZZER_DUTY    = 512;    // 50% duty cycle: a square wave
    constexpr int      STEP_MS        = 200;    // length of one beep and of one pause

    esp_timer_handle_t stepTimer = nullptr;   // timer that switches the tone on and off
    int step       = 0;                       // current step: even = tone on, odd = tone off
    int totalSteps = 0;                       // 2 steps per beep

    void toneOn()
    {
        ledc_set_duty(BUZZER_MODE, BUZZER_CHANNEL, BUZZER_DUTY);
        ledc_update_duty(BUZZER_MODE, BUZZER_CHANNEL);
    }

    // Duty 0 keeps the output LOW.
    void toneOff()
    {
        ledc_set_duty(BUZZER_MODE, BUZZER_CHANNEL, 0);
        ledc_update_duty(BUZZER_MODE, BUZZER_CHANNEL);
    }

    // Called by the esp_timer every STEP_MS while a melody is playing.
    void onStep(void *)
    {
        if (step >= totalSteps)
        {
            toneOff();
            esp_timer_stop(stepTimer);
            return;
        }

        if (step % 2 == 0)
        {
            toneOn();
        }
        else
        {
            toneOff();
        }

        ++step;
    }
}

void buzzerInit()
{
    // The PWM timer: sets the tone frequency.
    ledc_timer_config_t timer = {};
    timer.speed_mode      = BUZZER_MODE;
    timer.duty_resolution = BUZZER_RES;
    timer.timer_num       = BUZZER_TIMER;
    timer.freq_hz         = BUZZER_FREQ_HZ;
    timer.clk_cfg         = LEDC_AUTO_CLK;
    ledc_timer_config(&timer);

    // The PWM channel: connects the timer to the buzzer pin. Starts silent.
    ledc_channel_config_t channel = {};
    channel.gpio_num   = BUZZER_GPIO;
    channel.speed_mode = BUZZER_MODE;
    channel.channel    = BUZZER_CHANNEL;
    channel.timer_sel  = BUZZER_TIMER;
    channel.duty       = 0;
    channel.hpoint     = 0;
    ledc_channel_config(&channel);

    // The timer that sequences the beeps.
    esp_timer_create_args_t args = {};
    args.callback = onStep;
    args.name     = "buzzer";
    esp_timer_create(&args, &stepTimer);
}

void buzzerBeep(int times)
{
    if (stepTimer == nullptr || times <= 0)
    {
        return;
    }

    esp_timer_stop(stepTimer);   // restart if a melody is already playing (error if idle is ignored)

    step       = 0;
    totalSteps = times * 2;

    onStep(nullptr);   // the first beep starts at once
    esp_timer_start_periodic(stepTimer, STEP_MS * 1000);   // the argument is in microseconds
}

void buzzerStop()
{
    if (stepTimer == nullptr)
    {
        return;
    }

    esp_timer_stop(stepTimer);
    step = totalSteps;
    toneOff();
}