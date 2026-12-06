#pragma once

// Initializes the buzzer output. Call once at startup.
void buzzerInit();

// Plays the given number of short beeps (non-blocking).
void buzzerBeep(int times);

// Stops the sound immediately.
void buzzerStop();