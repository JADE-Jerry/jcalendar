#include "weather.h"

#include "app_config.h"

TaskHandle_t WEATHER_HANDLER;

String _qweather_host;
String _qweather_key;
String _qweather_loc;

int8_t _weather_status = -1;
int8_t _weather_type = -1;
Weather _weather_now = {};
DailyWeather dailyWeather = {};
DailyForecast _daily_forecast = {
    .weather = &dailyWeather,
    .length = 1
};

int8_t weather_type() {
    return _weather_type;
}

int8_t weather_status() {
    return _weather_status;
}
Weather* weather_data_now() {
    return &_weather_now;
}
DailyForecast* weather_data_daily() {
    return &_daily_forecast;
}

void task_weather(void* param) {
    Serial.println("[Task] get weather begin...");

    AppConfig config = config_load();
    _weather_type = config.weatherType.toInt();

    Serial.printf("Weather Type: %d\n", _weather_type);

    API<> api;

    // 实时天气
    bool success;
    if (_weather_type == 0) {
        success = api.getForecastDaily(_daily_forecast, _qweather_host.c_str(), _qweather_key.c_str(), _qweather_loc.c_str());
    } else {
        success = api.getWeatherNow(_weather_now, _qweather_host.c_str(), _qweather_key.c_str(), _qweather_loc.c_str());
    }
    if (success) {
        _weather_status = 1;
    } else {
        _weather_status = 2;
    }

    Serial.println("[Task] get weather end...");
    WEATHER_HANDLER = NULL;
    vTaskDelete(NULL);
}

void weather_exec(int status) {
    _weather_status = status;
    if (status > 0) {
        return;
    }

    if (!WiFi.isConnected()) {
        _weather_status = 2;
        return;
    }

    AppConfig config = config_load();
    _qweather_host = config.weatherHost;
    _qweather_key = config.weatherKey;
    _qweather_loc = config.weatherLocation;

    if (_qweather_key.length() == 0 || _qweather_loc.length() == 0) {
        Serial.println("Qweather key/locationID invalid.");
        _weather_status = 3;
        return;
    }

    if (WEATHER_HANDLER != NULL) {
        vTaskDelete(WEATHER_HANDLER);
        WEATHER_HANDLER = NULL;
    }
    xTaskCreate(task_weather, "WeatherData", 1024 * 8, NULL, 2, &WEATHER_HANDLER);
}

void weather_stop() {
    if (WEATHER_HANDLER != NULL) {
        vTaskDelete(WEATHER_HANDLER);
        WEATHER_HANDLER = NULL;
    }
    _weather_status = 2;
}

