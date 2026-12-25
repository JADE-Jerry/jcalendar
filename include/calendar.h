#ifndef __CALENDAR_H__
#define __CALENDAR_H__

#include <Arduino.h>

#include "holiday.h"

struct CalendarData {
    struct tm time = {};
    String countdownLabel;
    String countdownDate;
    String tagDays;
    String studySchedule;
    int weekFirstDay = 0;
    bool showWeekNumber = true;
    int screenType = 0;
    int lunarDates[31] = {};
    int solarTermDates[24] = {};
    Holiday holiday = {};
};

const CalendarData& calendar_data();

int si_calendar_status();
void si_calendar();
void si_calendar_commit();

#endif
