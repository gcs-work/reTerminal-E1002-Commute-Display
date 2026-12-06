#pragma once

#include "display_driver.h"
#include "hk_data.h"
#include "ui_common.h"

void renderTransitPage(DisplayType& d, const struct tm& nowTm,
                       const TransitData& tr, const TrafficData& tf,
                       const WeatherData& w, const SystemStatus& st,
                       bool isAutoRush);
