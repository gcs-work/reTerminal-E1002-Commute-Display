#pragma once

#include "display_driver.h"
#include "hk_data.h"
#include "ui_common.h"

void renderWeatherPage(DisplayType& d, const struct tm& nowTm,
                       const WeatherData& w, const SystemStatus& st);

void renderForecastPage(DisplayType& d, const struct tm& nowTm,
                        const WeatherData& w, const SystemStatus& st,
                        const char* ssid, const char* jtisLoc);
