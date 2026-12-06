#pragma once

#include "display_driver.h"
#include "hk_data.h"
#include "ui_common.h"

void renderTrafficPage(DisplayType& d, const struct tm& nowTm,
                       const TrafficData& t, const WeatherData& w,
                       const SystemStatus& st, bool isAutoMorning);
