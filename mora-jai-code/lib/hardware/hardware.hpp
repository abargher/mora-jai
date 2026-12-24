#ifndef __HARDWARE_H__
#define __HARDWARE_H__

#include <stdint.h>
#include <stdbool.h>
#include <FreeRTOS.h>
#include <semphr.h>

#define LOG_NONE 0
#define LOG_CRITICAL 1 << 0
#define LOG_EVENTS 1 << 1
#define LOG_BATTERY 1 << 2
#define LOG_INFO 1 << 3

#define LOG_STATE (LOG_CRITICAL | LOG_BATTERY | LOG_INFO)

#define LOG(LEVEL, ...)             \
    {                               \
        if ((LOG_STATE) & (LEVEL))  \
        {                           \
            DEBUG_LOG(__VA_ARGS__); \
        }                           \
    }

typedef enum
{
    BT_FACE_0 = 0,
    BT_FACE_1 = 1,
    BT_FACE_2 = 2,
    BT_FACE_3 = 3,
    BT_FACE_4 = 4,
    BT_FACE_5 = 5,
    BT_FACE_6 = 6,
    BT_FACE_7 = 7,
    BT_FACE_8 = 8,

    BT_CORNER_TL = 9,
    BT_CORNER_TR = 10,
    BT_CORNER_BL = 11,
    BT_CORNER_BR = 12,

    BT_AUX_LEFT = 13,
    BT_AUX_MID = 14,
    BT_AUX_RIGHT = 15,
} BUTTON_NAME;

/* Button input types and functions */
typedef struct
{
    BUTTON_NAME button;
    bool isPressed; // pressed = true, released = false;
} button_update_t;

typedef void (*BUTTON_CALLBACK)(void *ctx, button_update_t data);

/*
Returns TRUE on success, else FALSE.
*/
bool RegisterButtonDownCallback(BUTTON_CALLBACK handler);

/*
Returns TRUE on success, else FALSE.
*/
bool RegisterButtonUpCallback(BUTTON_CALLBACK handler);
// TODO: define error values for not enough space, mutex wait timeout, etc

/*
Returns TRUE on success, else FALSE
*/
bool UnregisterButtonDownCallback(BUTTON_CALLBACK handler);
bool UnregisterButtonUpCallback(BUTTON_CALLBACK handler);

void SetupServo();
void SetupEventLocks();
void ExecuteCallbacks(button_update_t data);
void SetupJaiOS();

typedef enum
{
    BTN_GRAY = 0x3A3A3A,
    BTN_WHITE = 0xFFFFFF,
    BTN_VIOLET = 0xFF00FF,
    BTN_YELLOW = 0xFFFF00,
    BTN_GREEN = 0x00FF00,
    BTN_BLACK = 0x000000,
    BTN_RED = 0xFF0000,
    BTN_PINK = 0xFFADEB,
    BTN_ORANGE = 0xFFAD00,
    BTN_BLUE = 0x0000FF,

    BTN_WHITE_PREVIEW = 0xFFFFFF,
    BTN_VIOLET_PREVIEW = 0xFF00FF,
    BTN_YELLOW_PREVIEW = 0xFFFF00,
    BTN_GREEN_PREVIEW = 0x00FF00,
    BTN_BLACK_PREVIEW = 0x000000,
    BTN_RED_PREVIEW = 0xFF0000,
    BTN_PINK_PREVIEW = 0xFFADEB,
    BTN_ORANGE_PREVIEW = 0xFFAD00,
    BTN_BLUE_PREVIEW = 0x0000FF,
} BUTTON_COLOR;

/* RGB LED types and functions */
typedef struct
{
    uint32_t index;
    uint32_t color;
} ledUpdate_t;

// TODO: logically couple the LEDs for each button together
// e.g., there are only 13 addressable LED zones
// Match the button orders with order in jai_board_t:
// 0-8: face buttons, left to right, top to bottom
// 9: top left
// 10: top right
// 11: bottom right
// 12: bottom left
void SetRGBMatrix(uint32_t *colors);
void SetRGBSingle(uint32_t index, uint32_t color);

void SetColorMatrix(BUTTON_COLOR *colors);
void SetColorSingle(uint32_t index, BUTTON_COLOR color);

void LEDUpdateTask(void *parameter);
void ButtonEventConsumerTask(void *parameter);

/* Latch (servo) functions */

void LatchUnlock();
void LatchLock();
void ForceLatchUnlock();
void ForceLatchLock();

typedef enum
{
    NO_CABLE,    // USB cable is not plugged in, battery discharging
    CABLE_ONLY,  // USB cable is plugged in, but battery does not seem connected
    CHARGING,    // Battery is currently charging
    CHARGE_DONE, // Battery has finished charging
    ERROR        // we are in some error state (both STAT1 and STAT2 are low)
} BATTERY_STATE;

typedef enum
{
    LATCH_OPEN,
    LATCH_LOCKED,
    LATCH_UNKNOWN
} LATCH_STATE;

/* LED functions */
void SetupPixels();

/* Hardware info functions */
uint32_t GetBatteryMilliVolts();
uint32_t GetBatteryPercentage();
BATTERY_STATE GetBatteryState();

LATCH_STATE GetLastLatchState();

/* Display functions */
// write text to screen
// .... more to come

/* Queue/events */
void SetupQueues();
extern TaskHandle_t LEDUpdateTaskHandle;
extern TaskHandle_t ButtonPollTaskHandle;
extern TaskHandle_t ButtonEventConsumerTaskHandle;
void ToggleLights(void *_ctx, button_update_t updateEvent);
void ButtonPollTask(void *parameter);

#endif // __HARDWARE_H__
