#include "app_config.h"

#include "_preference.h"

static const ConfigField CONFIG_FIELDS[] = {
    { "wifi_ssid", "Wi-Fi SSID", PREF_WIFI_SSID, 32, "title='要连接的Wi-Fi名称'", &AppConfig::wifiSsid },
    { "wifi_password", "Wi-Fi密码", PREF_WIFI_PASSWORD, 63, "title='开放网络可留空，其他网络密码为8-63字节'", &AppConfig::wifiPassword },
    { "si_driver", "屏幕驱动", PREF_SI_DRIVER, 4, "pattern='(1680|z98|z21|z15)' data-options='1680|z98|z21|z15' title='请选择屏幕驱动，默认1680'", &AppConfig::displayDriver },
    { "si_week_1st", "每周起始（0:周日，1:周一）", PREF_SI_WEEK_1ST, 2, "pattern='[01]' inputmode='numeric' title='0 表示周日，1 表示周一'", &AppConfig::weekFirstDay },
    { "si_show_week", "是否显示周数（0:隐藏，1:显示）", PREF_SI_SHOW_WEEK, 2, "pattern='[01]' inputmode='numeric' title='0 表示隐藏，1 表示显示'", &AppConfig::showWeekNumber },
    { "qweather_host", "和风天气Host", PREF_QWEATHER_HOST, 64, "pattern='[A-Za-z0-9.-]+' title='只填写主机名，不要包含协议或路径'", &AppConfig::weatherHost },
    { "qweather_key", "和风天气API Key", PREF_QWEATHER_KEY, 32, "title='Key 与位置ID需同时填写；留空则关闭天气'", &AppConfig::weatherKey },
    { "qweather_type", "天气类型（0:每日天气，1:实时天气）", PREF_QWEATHER_TYPE, 2, "pattern='[01]' inputmode='numeric' title='0 表示每日天气，1 表示实时天气'", &AppConfig::weatherType },
    { "qweather_loc", "位置ID", PREF_QWEATHER_LOC, 64, "title='城市ID或经纬度，例如 101010100 或 116.41,39.92'", &AppConfig::weatherLocation },
    { "cd_day_label", "倒数日（4字以内）", PREF_CD_DAY_LABLE, 48, "title='名称和日期需同时填写，名称最多4个字符'", &AppConfig::countdownLabel },
    { "cd_day_date", "日期（yyyyMMdd）", PREF_CD_DAY_DATE, 8, "pattern='[0-9]{8}' inputmode='numeric' title='8位真实日期，例如 20270101'", &AppConfig::countdownDate },
    { "tag_days", "日期Tag（yyyyMMddx，详见README）", PREF_TAG_DAYS, 30, "pattern='[0-9]{8}[abcd](;[0-9]{8}[abcd]){0,2};?' title='最多3个Tag，使用英文分号分隔'", &AppConfig::tagDays },
    { "study_schedule", "课程表", PREF_STUDY_SCHEDULE, 4000, "title='格式：上午下午晚上课程数;星期,课程...;，详见README'", &AppConfig::studySchedule }
};

constexpr uint8_t CONFIG_FIELD_COUNT = sizeof(CONFIG_FIELDS) / sizeof(CONFIG_FIELDS[0]);

static bool isDigits(const String& value) {
    if (value.isEmpty()) return false;
    for (size_t i = 0; i < value.length(); i++) {
        if (value.charAt(i) < '0' || value.charAt(i) > '9') return false;
    }
    return true;
}

static int daysInMonth(int year, int month) {
    static const uint8_t days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (month == 2 && (year % 400 == 0 || (year % 4 == 0 && year % 100 != 0))) return 29;
    return days[month - 1];
}

static bool isValidDate(int year, int month, int day, bool allowWildcards = false) {
    if (year < 0 || year > 9999 || (!allowWildcards && year == 0)) return false;
    if (allowWildcards && month == 0) return day >= 1 && day <= 31;
    if (month < 1 || month > 12) return false;
    return day >= 1 && day <= daysInMonth(year == 0 ? 2000 : year, month);
}

static bool isValidDate(const String& value) {
    return value.length() == 8 && isDigits(value)
        && isValidDate(value.substring(0, 4).toInt(), value.substring(4, 6).toInt(), value.substring(6, 8).toInt());
}

static bool utf8Length(const String& value, size_t& length) {
    length = 0;
    for (size_t i = 0; i < value.length(); length++) {
        uint8_t first = value.charAt(i);
        size_t charLength = 1;
        if ((first & 0xE0) == 0xC0) charLength = 2;
        else if ((first & 0xF0) == 0xE0) charLength = 3;
        else if ((first & 0xF8) == 0xF0) charLength = 4;
        else if (first >= 0x80) return false;
        if (i + charLength > value.length()) return false;
        for (size_t j = 1; j < charLength; j++) {
            if ((value.charAt(i + j) & 0xC0) != 0x80) return false;
        }
        i += charLength;
    }
    return true;
}

static bool isValidHost(const String& value) {
    if (value.isEmpty()) return true;
    if (value.startsWith(".") || value.startsWith("-")
        || value.endsWith(".") || value.endsWith("-") || value.indexOf("..") >= 0) return false;
    for (size_t i = 0; i < value.length(); i++) {
        char c = value.charAt(i);
        if (!((c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '.' || c == '-')) {
            return false;
        }
    }
    return true;
}

static bool isDecimal(const String& value) {
    if (value.isEmpty()) return false;
    bool hasDigit = false;
    bool hasDot = false;
    for (size_t i = 0; i < value.length(); i++) {
        char c = value.charAt(i);
        if ((c == '-' || c == '+') && i == 0) continue;
        if (c == '.' && !hasDot) {
            hasDot = true;
            continue;
        }
        if (c < '0' || c > '9') return false;
        hasDigit = true;
    }
    return hasDigit;
}

static bool isValidLocation(const String& value) {
    if (isDigits(value)) return true;
    int comma = value.indexOf(',');
    if (comma <= 0 || comma != value.lastIndexOf(',') || comma == value.length() - 1) return false;
    String longitude = value.substring(0, comma);
    String latitude = value.substring(comma + 1);
    if (!isDecimal(longitude) || !isDecimal(latitude)) return false;
    float longitudeValue = longitude.toFloat();
    float latitudeValue = latitude.toFloat();
    return longitudeValue >= -180 && longitudeValue <= 180 && latitudeValue >= -90 && latitudeValue <= 90;
}

static bool hasNoWhitespace(const String& value) {
    for (size_t i = 0; i < value.length(); i++) {
        if (isspace(static_cast<unsigned char>(value.charAt(i)))) return false;
    }
    return true;
}

static bool validateTags(String& value, String& error) {
    if (value.endsWith(";")) value.remove(value.length() - 1);
    if (value.isEmpty()) return true;

    int begin = 0;
    uint8_t count = 0;
    while (begin < value.length()) {
        int end = value.indexOf(';', begin);
        if (end < 0) end = value.length();
        String tag = value.substring(begin, end);
        if (tag.length() != 9 || !isDigits(tag.substring(0, 8))) {
            error = "日期Tag格式应为yyyyMMddx";
            return false;
        }
        if (!isValidDate(tag.substring(0, 4).toInt(), tag.substring(4, 6).toInt(), tag.substring(6, 8).toInt(), true)) {
            error = "日期Tag包含无效日期";
            return false;
        }
        char icon = tag.charAt(8);
        if (icon < 'a' || icon > 'd') {
            error = "日期Tag图标仅支持a、b、c、d";
            return false;
        }
        if (++count > 3) {
            error = "日期Tag最多设置3个";
            return false;
        }
        begin = end + 1;
    }
    return true;
}

static int weekDayIndex(const String& value) {
    static const char* weekDays[] = { "日", "一", "二", "三", "四", "五", "六" };
    for (uint8_t i = 0; i < 7; i++) {
        if (value == weekDays[i]) return i;
    }
    return -1;
}

static bool validateSchedule(const String& value, String& error) {
    if (value.isEmpty()) return true;
    int firstEnd = value.indexOf(';');
    if (firstEnd != 3 || !isDigits(value.substring(0, 3))) {
        error = "课程表应以3位课程数和英文分号开头";
        return false;
    }

    int morningCount = value.charAt(0) - '0';
    int afternoonCount = value.charAt(1) - '0';
    int nightCount = value.charAt(2) - '0';
    int classCount = morningCount + afternoonCount + nightCount;
    if (classCount == 0) {
        error = "课程表至少需要一节课程";
        return false;
    }

    bool weekDaysSeen[7] = {};
    int begin = 4;
    uint8_t dayCount = 0;
    while (begin < value.length()) {
        int end = value.indexOf(';', begin);
        if (end < 0) {
            error = "课程表每日课程后需要英文分号";
            return false;
        }
        String day = value.substring(begin, end);
        int comma = day.indexOf(',');
        if (comma <= 0) {
            error = "课程表每日课程应以星期和英文逗号开头";
            return false;
        }
        int dayIndex = weekDayIndex(day.substring(0, comma));
        if (dayIndex < 0 || weekDaysSeen[dayIndex]) {
            error = "课程表星期无效或重复";
            return false;
        }
        weekDaysSeen[dayIndex] = true;
        if (++dayCount > 7) {
            error = "课程表最多设置7天";
            return false;
        }

        int courseBegin = comma + 1;
        uint8_t courses = 0;
        while (true) {
            int courseEnd = day.indexOf(',', courseBegin);
            String course = day.substring(courseBegin, courseEnd < 0 ? day.length() : courseEnd);
            course.trim();
            if (course.isEmpty()) {
                error = "课程名称不能为空";
                return false;
            }
            if (++courses > classCount) {
                error = "每日课程数超过课程设置的总数";
                return false;
            }
            if (courseEnd < 0) break;
            courseBegin = courseEnd + 1;
        }
        begin = end + 1;
    }

    if (dayCount == 0) {
        error = "课程表至少需要一天课程";
        return false;
    }
    return true;
}

static bool config_validate(AppConfig& config, String& error) {
    for (uint8_t i = 0; i < CONFIG_FIELD_COUNT; i++) {
        String& value = config.*(CONFIG_FIELDS[i].member);
        if (CONFIG_FIELDS[i].member != &AppConfig::wifiSsid
            && CONFIG_FIELDS[i].member != &AppConfig::wifiPassword) {
            value.trim();
        }
        if (value.length() > CONFIG_FIELDS[i].maxLength) {
            error = String(CONFIG_FIELDS[i].label) + "长度超出限制";
            return false;
        }
    }

    if (config.wifiSsid.isEmpty() && !config.wifiPassword.isEmpty()) {
        error = "填写Wi-Fi密码时必须同时填写SSID";
        return false;
    }
    if (!config.wifiPassword.isEmpty()
        && (config.wifiPassword.length() < 8 || config.wifiPassword.length() > 63)) {
        error = "Wi-Fi密码应为8-63字节，开放网络可留空";
        return false;
    }
    if (config.displayDriver != "1680" && config.displayDriver != "z98"
        && config.displayDriver != "z21" && config.displayDriver != "z15") {
        error = "屏幕驱动仅支持1680、z98、z21、z15";
        return false;
    }
    if (!isValidHost(config.weatherHost)) {
        error = "和风天气Host格式无效，只填写主机名";
        return false;
    }
    if (config.weatherType != "0" && config.weatherType != "1") {
        error = "天气类型仅支持0或1";
        return false;
    }
    if (!hasNoWhitespace(config.weatherKey)) {
        error = "和风天气API Key不能包含空白字符";
        return false;
    }
    if (config.weatherKey.isEmpty() != config.weatherLocation.isEmpty()) {
        error = "和风天气API Key和位置ID需同时填写或同时留空";
        return false;
    }
    if (!config.weatherLocation.isEmpty() && !isValidLocation(config.weatherLocation)) {
        error = "位置ID应为城市ID或有效经纬度";
        return false;
    }
    if (config.weekFirstDay != "0" && config.weekFirstDay != "1") {
        error = "每周起始仅支持0或1";
        return false;
    }
    if (config.showWeekNumber != "0" && config.showWeekNumber != "1") {
        error = "是否显示周数仅支持0或1";
        return false;
    }
    if (config.countdownLabel.isEmpty() != config.countdownDate.isEmpty()) {
        error = "倒数日名称和日期需同时填写或同时留空";
        return false;
    }
    size_t labelLength = 0;
    if (!utf8Length(config.countdownLabel, labelLength) || labelLength > 4) {
        error = "倒数日名称最多4个字符";
        return false;
    }
    if (!config.countdownDate.isEmpty() && !isValidDate(config.countdownDate)) {
        error = "倒数日日期无效，应为真实的yyyyMMdd日期";
        return false;
    }
    if (!validateTags(config.tagDays, error)) return false;
    return validateSchedule(config.studySchedule, error);
}

const ConfigField* config_fields() {
    return CONFIG_FIELDS;
}

uint8_t config_field_count() {
    return CONFIG_FIELD_COUNT;
}

AppConfig config_load() {
    AppConfig config;
    AppConfig defaults;
    Preferences pref;
    pref.begin(PREF_NAMESPACE);
    for (uint8_t i = 0; i < CONFIG_FIELD_COUNT; i++) {
        const ConfigField& field = CONFIG_FIELDS[i];
        config.*(field.member) = pref.getString(field.preferenceKey, defaults.*(field.member));
    }
    pref.end();
    return config;
}

bool config_save(AppConfig config, String& error) {
    error = "";
    if (!config_validate(config, error)) return false;

    Preferences pref;
    if (!pref.begin(PREF_NAMESPACE)) {
        error = "无法打开配置存储";
        return false;
    }
    for (uint8_t i = 0; i < CONFIG_FIELD_COUNT; i++) {
        const ConfigField& field = CONFIG_FIELDS[i];
        pref.putString(field.preferenceKey, config.*(field.member));
    }
    pref.end();
    return true;
}
