#pragma once

// Starts the raise-to-wake detection (a background task).
// Call once at startup, after bsp_display_start() and screenSaverInit().
void raiseToWakeInit();