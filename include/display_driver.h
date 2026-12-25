#ifndef __DISPLAY_DRIVER_H__
#define __DISPLAY_DRIVER_H__

#include <Arduino.h>
#include <GxEPD2_3C.h>

GxEPD2_GFX* display_driver_create(const String& driver);

#endif
