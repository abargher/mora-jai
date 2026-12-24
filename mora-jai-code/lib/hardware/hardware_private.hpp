#ifndef __HARDWARE_PRIVATE_H__
#define __HARDWARE_PRIVATE_H__
#include <ESP32Servo.h>
#include <FreeRTOS.h>
#include <semphr.h>
#include <Adafruit_NeoPixel.h>

#include <hardware.hpp>

#define LATCH_STATE_FILEPATH "/lockstate.txt"
#define LATCH_LOCKED_ANGLE 90
#define LATCH_UNLOCKED_ANGLE 0

#define MAX_BTN_CALLBACKS 5
#define INPUT_POLL_WAIT_MS 100

#define NO_FREE_CALLBACK_SLOT -1
#define INVALID_CALLBACK_ID -1

#define SERVO_MIN 500
#define SERVO_MAX 2500

#define QUEUE_SIZE 64

Servo servo;
Adafruit_NeoPixel pixels(NUM_PIXELS, LED_DATA_PIN, NEO_GRB + NEO_KHZ800);
QueueHandle_t ledUpdateQueue = NULL;
QueueHandle_t buttonUpdateQueue = NULL;

const uint32_t BTN_INDEX_TO_LEDS[][16] = {
    {0, 1},
    {2, 3},
    {4, 5},
    {6, 7},
    {8, 9},
    {10, 11},
    {12, 13},
    {14, 15},
    {16, 17},
    {18},
    {19},
    {20},
    {21}};

SemaphoreHandle_t btn_up_callback_lock_handle;
SemaphoreHandle_t btn_down_callback_lock_handle;
StaticSemaphore_t btn_up_callback_lock;
StaticSemaphore_t btn_down_callback_lock;
volatile BUTTON_CALLBACK btn_up_callbacks[MAX_BTN_CALLBACKS] = {NULL};
volatile BUTTON_CALLBACK btn_down_callbacks[MAX_BTN_CALLBACKS] = {NULL};

#endif // __HARDWARE_PRIVATE_H__