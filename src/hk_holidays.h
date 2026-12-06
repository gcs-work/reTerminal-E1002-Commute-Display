#pragma once

#include <Arduino.h>
#include <time.h>

enum AutoSlot : uint8_t {
    SLOT_NORMAL       = 0,  // Every 30 min: alternate Weather Main (:00) & 5-Day Forecast (:30)
    SLOT_RUSH_TRAFFIC = 1,  // 07:45 - 08:45 HK Working Days -> Road Sign Tunnel Traffic (5 min)
    SLOT_RUSH_TRANSIT = 2   // 08:45 - 09:30 HK Working Days -> TKO MTR & Bus Transit (5 min)
};

struct SchedulePlan {
    AutoSlot autoSlot;
    bool isTrafficMode;      // true during 07:45 - 08:45 working days
    bool isTransitRushMode;  // true during 08:45 - 09:30 working days
    bool isWorkingDay;
    bool isPublicHoliday;
    uint64_t sleepSeconds;   // deep sleep duration until next scheduled update
    int nextWakeHour;
    int nextWakeMin;
};

// Ensures /holidays.txt is populated (refreshes weekly over Wi-Fi if needed).
void ensureHkHolidaysCached();

// Returns true if YYYYMMDD is a gazetted HK public holiday.
bool isHkPublicHoliday(int year, int month, int day);

// Returns true if Mon-Fri and not a HK public holiday.
bool isHkWorkingDay(const struct tm& nowTm);

// Computes auto-switch slot and aligned deep-sleep duration.
// Pass forceFiveMin=true when user is viewing the Transit tab outside rush hours.
SchedulePlan computeSchedulePlan(const struct tm& nowTm, bool forceFiveMin = false);
