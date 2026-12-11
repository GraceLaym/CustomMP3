//button logic and interrupts
#include <Arduino.h>
#include "pins.h"
#include "buttons.h"

/*
https://www.freertos.org/Documentation/02-Kernel/04-API-references/06-Queues/00-QueueManagement](https://www.freertos.org/Documentation/02-Kernel/04-API-references/06-Queues/00-QueueManagement
https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/freertos.html](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/freertos.html
*/

//reminder: QueueHandle_t creates thread-safe shared buffer
static QueueHandle_t buttonQueue = nullptr;

//tracks if button is currently pressed
static volatile bool currPressed[6] = {false}; 
//ISR debounce times (1 per button) 
static volatile uint32_t lastIsrTime[6] = {0};
//both arrays follow the order U,D,L,R,E,B
static const uint32_t DEBOUNCE_TIME = 40000; //40 ms

//button ISR
static void IRAM_ATTR btnISR(uint8_t idx, uint8_t pin, ButtonEvent event) {
    uint32_t currTime = micros();
    if ((currTime - lastIsrTime[idx]) < DEBOUNCE_TIME) {
        return;
    }

    bool isLow = (digitalRead(pin) == LOW);
    
    if (isLow && !currPressed[idx]) {

        currPressed[idx] = true;
        lastIsrTime[idx] = currTime;
    
        //BaseType_t is RTOS signed 8 bit int type for flags/priorities,
        //xHigherPriorityTaskWoken is one of them & pdFALSE is one of it's values
        BaseType_t xHigherPriorityTaskWoken = pdFALSE;

        if(buttonQueue != nullptr) {
            //posts item to the back of queue from an ISR without blocking (queue, item, flag)
            //flag is set true if sent item is higher priority than curr task
            xQueueSendFromISR(buttonQueue, &event, &xHigherPriorityTaskWoken);
            if (xHigherPriorityTaskWoken == pdTRUE) {
                portYIELD_FROM_ISR(); //switch to a higher-priority task unblocked from interrupt
            }
        }
    } else if (!isLow && currPressed[idx]) {
        currPressed[idx] = false;
        lastIsrTime[idx] = currTime;
    }
}

static void IRAM_ATTR upPress()    { btnISR(0, UP_INPT_PIN,   UP_INPT); }
static void IRAM_ATTR downPress()  { btnISR(1, DOWN_INPT_PIN, DOWN_INPT); }
static void IRAM_ATTR leftPress()  { btnISR(2, LEFT_INPT_PIN, LEFT_INPT); }
static void IRAM_ATTR rightPress() { btnISR(3, RIGHT_INPT_PIN,RIGHT_INPT); }
static void IRAM_ATTR enterPress() { btnISR(4, ENTR_INPT_PIN, ENTER_INPT); }
static void IRAM_ATTR backPress()  { btnISR(5, BACK_INPT_PIN, BACK_INPT); }

//outside access
void initButtons() {
    //queue length and item size
    buttonQueue = xQueueCreate(10, sizeof(ButtonEvent));

    pinMode(UP_INPT_PIN, INPUT_PULLUP);
    pinMode(DOWN_INPT_PIN, INPUT_PULLUP);
    pinMode(LEFT_INPT_PIN, INPUT_PULLUP);
    pinMode(RIGHT_INPT_PIN, INPUT_PULLUP);
    pinMode(ENTR_INPT_PIN, INPUT_PULLUP);
    pinMode(BACK_INPT_PIN, INPUT_PULLUP);

    attachInterrupt(digitalPinToInterrupt(UP_INPT_PIN),    upPress,    CHANGE);
    attachInterrupt(digitalPinToInterrupt(DOWN_INPT_PIN),  downPress,  CHANGE);
    attachInterrupt(digitalPinToInterrupt(LEFT_INPT_PIN),  leftPress,  CHANGE);
    attachInterrupt(digitalPinToInterrupt(RIGHT_INPT_PIN), rightPress, CHANGE);
    attachInterrupt(digitalPinToInterrupt(ENTR_INPT_PIN),  enterPress, CHANGE);
    attachInterrupt(digitalPinToInterrupt(BACK_INPT_PIN),  backPress,  CHANGE);
}

bool recieveBtnInpt(ButtonEvent& outEvent, TickType_t ticksToWait) {
    //check recommended by Gemini in case an ISR is triggered before init is done
    if (buttonQueue != nullptr) { 
        return xQueueReceive(buttonQueue, &outEvent, ticksToWait) == pdTRUE;
    }
    return false;
}

