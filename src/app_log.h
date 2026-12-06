#pragma once

#include <Arduino.h>

#define LOG_PRINT(x)    do { Serial1.print(x);    Serial.print(x);    } while (0)
#define LOG_PRINTLN(x)  do { Serial1.println(x);  Serial.println(x);  } while (0)
#define LOG_PRINTF(...) do { Serial1.printf(__VA_ARGS__); Serial.printf(__VA_ARGS__); } while (0)
