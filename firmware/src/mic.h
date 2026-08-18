#pragma once

#include <Arduino.h>

void micBegin();
void micTick();
uint16_t micRaw();
float micNorm01();
bool micHot();
void micNoteQuietClock();
void micForceIdle();
bool micQuietLong(uint32_t holdMs);
