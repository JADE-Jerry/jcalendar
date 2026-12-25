#include "calendar.h"

#include "_preference.h"
#include "app_config.h"
#include "nongli.h"
#include "weather.h"

static int _calendar_status = -1;
static CalendarData _calendar_data;

const CalendarData& calendar_data() {
    return _calendar_data;
}

void si_calendar() {
    _calendar_status = 0;

    AppConfig config = config_load();
    _calendar_data.countdownLabel = config.countdownLabel;
    _calendar_data.countdownDate = config.countdownDate;
    _calendar_data.tagDays = config.tagDays;
    _calendar_data.weekFirstDay = config.weekFirstDay.toInt();
    _calendar_data.showWeekNumber = config.showWeekNumber == "1";
    _calendar_data.studySchedule = config.studySchedule;

    Preferences pref;
    pref.begin(PREF_NAMESPACE);
    _calendar_data.screenType = pref.getInt(PREF_SI_TYPE);
    if (_calendar_data.studySchedule.isEmpty()) {
        _calendar_data.screenType = 0;
    }

    size_t holidaySize = pref.getBytesLength(PREF_HOLIDAY);
    if (holidaySize == sizeof(Holiday)) {
        pref.getBytes(PREF_HOLIDAY, &_calendar_data.holiday, holidaySize);
    }
    pref.end();


    time_t now = 0;
    time(&now);
    localtime_r(&now, &_calendar_data.time);
    Serial.printf("System Time: %d-%02d-%02d %02d:%02d:%02d\n",
        _calendar_data.time.tm_year + 1900, _calendar_data.time.tm_mon + 1,
        _calendar_data.time.tm_mday, _calendar_data.time.tm_hour,
        _calendar_data.time.tm_min, _calendar_data.time.tm_sec);

    if (_calendar_data.time.tm_year + 1900 < 2025) {
        bool isSetOK = false;
        if (weather_status() == 1) {
            String apiTime = weather_type() == 1
                ? weather_data_now()->updateTime
                : weather_data_daily()->updateTime;
            Serial.printf("API Time: %s\n", apiTime.c_str());
            _calendar_data.time = {};
            if (strptime(apiTime.c_str(), "%Y-%m-%dT%H:%M", &_calendar_data.time) != NULL) {
                time_t set = mktime(&_calendar_data.time);
                timeval tv = {};
                tv.tv_sec = set;
                isSetOK = settimeofday(&tv, nullptr) == 0;
                Serial.println("WARN: Set system time by api time.");
            } else {
                Serial.println("ERR: Fail to format api time.");
            }
        } else {
            Serial.println("ERR: invalid time & not weather info got.");
        }
        if (!isSetOK) {
            _calendar_status = 2;
            return;
        }
    }

    if (_calendar_data.holiday.year != _calendar_data.time.tm_year + 1900
        || _calendar_data.holiday.month != _calendar_data.time.tm_mon + 1) {
        _calendar_data.holiday = {};
    }

    char buffer[64];
    strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", &_calendar_data.time);
    Serial.printf("Calendar Show Time: %s\n", buffer);

    nl_month_days(_calendar_data.time.tm_year + 1900, _calendar_data.time.tm_mon + 1, _calendar_data.lunarDates);
    nl_year_jq(_calendar_data.time.tm_year + 1900, _calendar_data.solarTermDates);

    _calendar_status = 1;
}

int si_calendar_status() {
    return _calendar_status;
}

void si_calendar_commit() {
    int32_t calendarDate = (_calendar_data.time.tm_year + 1900) * 10000
        + (_calendar_data.time.tm_mon + 1) * 100 + _calendar_data.time.tm_mday;

    Preferences pref;
    pref.begin(PREF_NAMESPACE);
    pref.putInt(PREF_SI_CAL_DATE, calendarDate);
    pref.end();
}
