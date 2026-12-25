#ifndef __APP_CONFIG_H__
#define __APP_CONFIG_H__

#include <Arduino.h>

struct AppConfig {
    String wifiSsid;
    String wifiPassword;
    String displayDriver = "1680";
    String weatherHost = "api.qweather.com";
    String weatherKey;
    String weatherType = "0";
    String weatherLocation;
    String countdownLabel;
    String countdownDate;
    String tagDays;
    String weekFirstDay = "0";
    String showWeekNumber = "1";
    String studySchedule;
};

struct ConfigField {
    const char* id;
    const char* label;
    const char* preferenceKey;
    uint16_t maxLength;
    const char* htmlAttributes;
    String AppConfig::* member;
};

const ConfigField* config_fields();
uint8_t config_field_count();
AppConfig config_load();
bool config_save(AppConfig config, String& error);

#endif
