#pragma once
#include <Arduino.h>


enum ButtonEvent {
    NO_INPT,    //0
    UP_INPT,
    DOWN_INPT,
    LEFT_INPT,
    RIGHT_INPT,
    ENTER_INPT, //also toggles play/pause
    BACK_INPT,  //also pulls up menut
};


void initButtons();
//we can go ahead and set tick time to max since we're making it sleep perminately
//until a button is pressed
bool recieveBtnInpt(ButtonEvent& outEvent, TickType_t ticksToWait = portMAX_DELAY);