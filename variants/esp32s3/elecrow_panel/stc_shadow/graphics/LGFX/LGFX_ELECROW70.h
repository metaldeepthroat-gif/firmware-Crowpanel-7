#pragma once
// Shadow header: device-ui's DisplayDriverFactory.cpp hardcodes this include path for ELECROW_PANEL.
// For hardware V1.2+ (STC8H1K28 backlight controller) we substitute our own driver.
#include "LGFX_ELECROW70_STC.h"
using LGFX_ELECROW70 = LGFX_ELECROW70_STC;
