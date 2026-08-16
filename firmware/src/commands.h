#pragma once

#include <Arduino.h>

void processCommand(const String& raw);
String buildStat();
String buildHback();
void notifyPhone(const String& line);
bool phoneSubscribed();
