#pragma once
#include "buttons.h"

extern bool titleScrolling;

void initOLED();
void menuLogic(ButtonEvent btn); 
void drawScreen();

void uiTask(void* pvParameters);
