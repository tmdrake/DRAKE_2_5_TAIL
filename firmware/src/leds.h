#pragma once

#include <Arduino.h>

void ledsBegin();
void ledsShow();
void ledsClear();
void ledsSet(uint16_t i, uint8_t r, uint8_t g, uint8_t b);
void ledsFill(uint8_t r, uint8_t g, uint8_t b);
void ledsShiftDown();
uint32_t ledsGet(uint16_t i);
uint16_t ledsCount();
uint32_t ledsWheel(uint8_t pos);
void ledsUnpack(uint32_t c, uint8_t* r, uint8_t* g, uint8_t* b);
void ledsFlashWhite();
void ledsSetFlash(uint32_t ms);
bool ledsFlashActive();
void ledsTickFlash();
