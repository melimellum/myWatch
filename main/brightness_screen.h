#pragma once

#include "lvgl.h"

lv_obj_t *createBrightnessScreen();

void applyBrightness(int percent);
// Returns the brightness (in percent) that is currently set
int getBrightness();