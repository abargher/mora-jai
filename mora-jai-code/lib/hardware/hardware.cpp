#include <ESP32Servo.h>
#include <FreeRTOS.h>
#include <semphr.h>
#include <LittleFS.h>

#include <jaios.hpp>

#include <pins.h>
#include <hardware.hpp>
#include <hardware_private.hpp>
#include <debug.h>

volatile jaios_t OS_CTX = {};
TaskHandle_t LEDUpdateTaskHandle = NULL;
TaskHandle_t ButtonPollTaskHandle = NULL;
TaskHandle_t ButtonEventConsumerTaskHandle = NULL;

void SetupJaiOS()
{
    jaios_init((jaios_t *)&OS_CTX);
}

/* For OS only, do not call from user code */
void SetupEventLocks()
{
    btn_down_callback_lock_handle = xSemaphoreCreateMutexStatic(&btn_down_callback_lock);
    if (btn_down_callback_lock_handle == NULL)
    {
        LOG(LOG_CRITICAL, "Could not allocate memory for btn_down_callback_lock mutex\n");
    }
    btn_up_callback_lock_handle = xSemaphoreCreateMutexStatic(&btn_up_callback_lock);
    if (btn_up_callback_lock_handle == NULL)
    {
        LOG(LOG_CRITICAL, "Could not allocate memory for btn_up_callback_lock mutex\n");
    }
}

/* For OS only, do not call from user code */
void ExecuteCallbacks(button_update_t data)
{
    volatile BUTTON_CALLBACK *callbacks;
    SemaphoreHandle_t lock;
    if (data.isPressed)
    {
        callbacks = btn_down_callbacks;
        lock = btn_down_callback_lock_handle;
    }
    else
    {
        callbacks = btn_up_callbacks;
        lock = btn_up_callback_lock_handle;
    }

    for (uint32_t i = 0; i < MAX_BTN_CALLBACKS; i++)
    {
        BUTTON_CALLBACK callback = NULL;
        xSemaphoreTake(lock, portMAX_DELAY);
        callback = callbacks[i];
        xSemaphoreGive(lock);
        if (callback != NULL)
        {
            callback((void *)&OS_CTX, data);
        }
    }
}

bool _RegisterCallback(volatile BUTTON_CALLBACK *callback_set, SemaphoreHandle_t lock, BUTTON_CALLBACK handler)
{
    xSemaphoreTake(lock, portMAX_DELAY);
    for (uint32_t i = 0; i < MAX_BTN_CALLBACKS; i++)
    {
        if (callback_set[i] == NULL)
        {
            callback_set[i] = handler;
            xSemaphoreGive(lock);
            return true;
        }
    }
    xSemaphoreGive(lock);

    LOG(LOG_CRITICAL, "No free callback slot found.\n");
    return false;
}

bool _UnregisterCallback(volatile BUTTON_CALLBACK *callback_set, SemaphoreHandle_t lock, BUTTON_CALLBACK handler)
{
    for (uint32_t i = 0; i < MAX_BTN_CALLBACKS; i++)
    {
        xSemaphoreTake(lock, portMAX_DELAY);
        if (callback_set[i] == handler)
        {
            callback_set[i] = NULL;
            xSemaphoreGive(lock);
            return true;
        }
        xSemaphoreGive(lock);
    }

    return false;
}

bool RegisterButtonDownCallback(BUTTON_CALLBACK handler)
{
    return _RegisterCallback(btn_down_callbacks, btn_down_callback_lock_handle, handler);
}

bool RegisterButtonUpCallback(BUTTON_CALLBACK handler)
{
    return _RegisterCallback(btn_up_callbacks, btn_up_callback_lock_handle, handler);
}

bool UnregisterButtonDownCallback(BUTTON_CALLBACK handler)
{
    return _UnregisterCallback(btn_down_callbacks, btn_down_callback_lock_handle, handler);
}

bool UnregisterButtonUpCallback(BUTTON_CALLBACK handler)
{
    return _UnregisterCallback(btn_up_callbacks, btn_up_callback_lock_handle, handler);
}

void SetupQueues()
{
    buttonUpdateQueue = xQueueCreate(QUEUE_SIZE, sizeof(button_update_t));
    if (buttonUpdateQueue == NULL)
    {
        LOG(LOG_CRITICAL, "failed to create button queue!");
        while (1)
            ;
    }
    ledUpdateQueue = xQueueCreate(QUEUE_SIZE, sizeof(ledUpdate_t));
    if (ledUpdateQueue == NULL)
    {
        LOG(LOG_CRITICAL, "failed to create LED queue!");
        while (1)
            ;
    }
}

void SetupPixels()
{
    pixels.begin();
    pixels.clear();
    pixels.show();

    pixels.setBrightness(10);
    for (int i = 0; i < NUM_PIXELS; i++)
    {
        uint32_t color = pixels.Color(0xFF, 0x00, 0x00);
        pixels.setPixelColor(i, color);
    }
    pixels.show();
}

void LEDUpdateTask(void *parameter)
{
    // consume LED Update events
    // set LED colors accordingly
    while (true)
    {
        ledUpdate_t lightUpdate;
        if (xQueueReceive(ledUpdateQueue, &lightUpdate, portMAX_DELAY))
        {
            uint32_t index = lightUpdate.index;
            uint32_t color = lightUpdate.color;
            pixels.setPixelColor(index, color);
            pixels.show();
            LOG(LOG_INFO, "LEDUpdateTask: %d to %x\n", index, color);
        }
    }
}

void ButtonEventConsumerTask(void *parameter)
{
    // consume button state events
    // dispatch corresponding LED Update events
    while (true)
    {
        button_update_t updateEvent;
        if (xQueueReceive(buttonUpdateQueue, &updateEvent, portMAX_DELAY))
        {
            ExecuteCallbacks(updateEvent);
        }
    }
}

bool ledToggleStates[7] = {false, false, false, false, false, false, false};

void ToggleLights(void *_ctx, button_update_t updateEvent)
{
    uint32_t buttonIndex = updateEvent.button;
    bool isButtonPressed = updateEvent.isPressed;
    if (buttonIndex < 4 && isButtonPressed)
    {
        ledToggleStates[buttonIndex] = !ledToggleStates[buttonIndex];
        LOG(LOG_EVENTS, "sent event: toggled light %d\n", buttonIndex);

        uint32_t color = ledToggleStates[buttonIndex] ? pixels.Color(0, 100, 100) : pixels.Color(0, 100, 0);
        ledUpdate_t lightUpdate = {buttonIndex, color};
        SetRGBSingle(buttonIndex, color);
    }
    if (buttonIndex == 4 && isButtonPressed)
    {
        ForceLatchUnlock();
    }
    if (buttonIndex == 5 && isButtonPressed)
    {
        ForceLatchLock();
    }
}

void SetRGBMatrix(uint32_t *colors)
{
    for (uint32_t i = 0; i < 9; i++)
    {
        SetRGBSingle(BTN_INDEX_TO_LEDS[i][0], colors[i]);
        SetRGBSingle(BTN_INDEX_TO_LEDS[i][1], colors[i]);
    }
    for (uint32_t i = 9; i < 13; i++)
    {
        SetRGBSingle(BTN_INDEX_TO_LEDS[i][0], colors[i]);
    }
}

void SetRGBSingle(uint32_t index, uint32_t color)
{
    LOG(LOG_INFO, "SetRGBSingle: %d to %x\n", index, color);
    ledUpdate_t lightUpdate = {index, color};
    xQueueSend(ledUpdateQueue, &lightUpdate, 0);
}

void SetColorMatrix(BUTTON_COLOR *colors)
{
    return SetRGBMatrix((uint32_t *)colors);
}

void SetColorSingle(uint32_t index, BUTTON_COLOR color)
{
    return SetRGBSingle(index, (uint32_t)color);
}

void LatchUnlock()
{
    /* Check latch state file, if unlocked, do nothing.

    If locked, move servo to unlock position and update file.
    */
}

void LatchLock()
{
    /* Check latch state file, if locked, do nothing.

    If unlocked, move servo to lock position and update file.
    */
}

void ForceLatchUnlock()
{
    /*
    Move servo to unlock position and update file, regardless of last state.
    */
    servo.write(LATCH_UNLOCKED_ANGLE);
    // TODO: update latch file
}

void ForceLatchLock()
{
    /*
    Move servo to lock position and update file, regardless of last state.
    */
    servo.write(LATCH_LOCKED_ANGLE);
    // TODO: update latch file
}

volatile uint32_t buttonsState[16] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

int readMux(int channel)
{
    // Tell the mux which channel's value to show on MUX_SIGNAL
    digitalWrite(MUX_CH0, (channel >> 0) & 0x1);
    digitalWrite(MUX_CH1, (channel >> 1) & 0x1);
    digitalWrite(MUX_CH2, (channel >> 2) & 0x1);
    digitalWrite(MUX_CH3, (channel >> 3) & 0x1);
    vTaskDelay(0.1 / portTICK_PERIOD_MS);

    int val = digitalRead(MUX_SIGNAL);

    return val;
}

void ButtonPollTask(void *parameter)
{
    while (true)
    {
        uint32_t readings[16];
        for (int i = 0; i < 16; i++)
        {
            readings[i] = (uint32_t)(!readMux(i));
        }

        for (uint32_t i = 0; i < 16; i++)
        {
            if (readings[i] != buttonsState[i])
            {
                buttonsState[i] = readings[i];
                button_update_t updateEvent = {(BUTTON_NAME)i, (bool)readings[i]};
                xQueueSend(buttonUpdateQueue, &updateEvent, 0); // 0 returns immediate if queue is full

                LOG(LOG_EVENTS, "sent event: button %d changed to %d\n", i, readings[i]);
            }
        }
        vTaskDelay(INPUT_POLL_WAIT_MS / portTICK_PERIOD_MS);
    }
}

uint32_t GetBatteryMilliVolts()
{
    uint32_t raw_reading = analogReadMilliVolts(BATT_V_PIN);
    uint32_t batt_mv = raw_reading * (BATT_V_R1_VALUE + BATT_V_R2_VALUE) / BATT_V_R2_VALUE;

    LOG(LOG_BATTERY, "raw battery reading: %lumV\n", raw_reading);
    LOG(LOG_BATTERY, "battery voltage reading: %lumV\n", batt_mv);

    return batt_mv;
}

uint32_t GetBatteryPercentage()
{
    // uint32_t batt_mv = GetBatteryMilliVolts();
    // TODO: experiment with readings, see what range we get for real battery
    // Perhaps do some logging to a file on flash and determine ideal range
    // that way?
    return 0; // TODO: remove when implemented
}

// TODO: can we set an interrupt on PWR_GOOD to detect cable plug/unplug?
BATTERY_STATE GetBatteryState()
{
    int pwr_good_val = digitalRead(PWR_GOOD_PIN);

    // PWR_GOOD is high, then no cable is plugged in.
    if (pwr_good_val == HIGH)
    {
        return NO_CABLE;
    }

    int charging_on_val = digitalRead(CHARG_ON_PIN);
    int charging_done_val = digitalRead(CHARG_DONE_PIN);

    // PWR_GOOD is low, but nothing else is, then we have no battery.
    // TODO: check behavior above with datasheet
    if (charging_on_val == HIGH && charging_done_val == HIGH)
    {
        return CABLE_ONLY;
    }
    // STAT1 is low, then battery is currently charging.
    else if (charging_on_val == LOW && charging_done_val == HIGH)
    {
        return CHARGING;
    }
    // STAT2 is low, then battery has finished charging.
    else if (charging_on_val == HIGH && charging_done_val == LOW)
    {
        return CHARGE_DONE;
    }
    else
    {
        return ERROR;
    }
}

LATCH_STATE GetLastLatchState()
{
    LOG(LOG_INFO, "opening latch state file\n");
    File file = LittleFS.open(LATCH_STATE_FILEPATH);
    if (!file)
    {
        LOG(LOG_INFO, "Failed to open latch state file for reading\n");
        return LATCH_UNKNOWN;
    }

    LOG(LOG_INFO, "File Content:\n");
    while (file.available())
    {
        // TODO: instead, copy file content into buffer, with bounds checks
        Serial.write(file.read());
    }

    // TODO: based on file content, return locked or unlocked state
    // If unreadable or other error, return UNKNOWN

    file.close();
    return LATCH_UNKNOWN; // TODO: remove when finished
}

void SetupServo()
{
    servo.setPeriodHertz(50);
    servo.attach(SERVO_CTRL_PIN, SERVO_MIN, SERVO_MAX);
}
