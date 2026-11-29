#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LittleFS.h>
#include <ESP32Servo.h>

#include <pins.h>

#include <hardware.hpp>
#include <jaios.hpp>
#include <debug.h>

// OLED Example setup
#define OLED_RESET -1       // Reset pin # (or -1 if sharing Arduino reset pin)
#define SCREEN_ADDRESS 0x3C ///< See datasheet for Address; 0x3D for 128x64, 0x3C for 128x32
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

#define LOGO_HEIGHT 16
#define LOGO_WIDTH 16
static const unsigned char PROGMEM logo_bmp[] =
    {0b00000000, 0b11000000,
     0b00000001, 0b11000000,
     0b00000001, 0b11000000,
     0b00000011, 0b11100000,
     0b11110011, 0b11100000,
     0b11111110, 0b11111000,
     0b01111110, 0b11111111,
     0b00110011, 0b10011111,
     0b00011111, 0b11111100,
     0b00001101, 0b01110000,
     0b00011011, 0b10100000,
     0b00111111, 0b11100000,
     0b00111111, 0b11110000,
     0b01111100, 0b11110000,
     0b01110000, 0b01110000,
     0b00000000, 0b00110000};
// end OLED Example

void testdrawstyles(void)
{
    display.clearDisplay();

    display.setTextSize(1);              // Normal 1:1 pixel scale
    display.setTextColor(SSD1306_WHITE); // Draw white text
    display.setCursor(0, 0);             // Start at top-left corner
    display.println(F("Hello, world!"));

    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE); // Draw 'inverse' text
    display.println(3.141592, 6);                       // print a double with 6 decimal places

    display.setTextSize(2); // Draw 2X-scale text
    display.setTextColor(SSD1306_WHITE);
    display.print(F("0x"));
    display.println(0xDEADBEEF, HEX);

    display.display();
    delay(2000);
}

void SetupDisplay()
{
    vTaskDelay(500 / portTICK_PERIOD_MS); // wait for display
    if (!display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS))
    {
        Serial.println(F("SSD1306 allocation failed"));
        for (;;)
            ; // Don't proceed, loop forever
    }
    display.display();
    vTaskDelay(2000 / portTICK_PERIOD_MS);

    testdrawstyles(); // Draw 'stylized' characters
}

void setup()
{
    ESP32PWM::allocateTimer(0);
    ESP32PWM::allocateTimer(1);
    ESP32PWM::allocateTimer(2);
    ESP32PWM::allocateTimer(3);
    Serial.begin(115200);

    analogSetAttenuation(ADC_0db); // 0db attenuation for batt. voltage reading
    pinMode(BATT_V_PIN, INPUT);    // analog input pin for battery voltage

    pinMode(PWR_GOOD_PIN, INPUT);
    pinMode(CHARG_ON_PIN, INPUT);
    pinMode(CHARG_DONE_PIN, INPUT);

    pinMode(LED_PIN, OUTPUT);
    pinMode(LED_DATA_PIN, OUTPUT);

    pinMode(MUX_CH0, OUTPUT);
    pinMode(MUX_CH1, OUTPUT);
    pinMode(MUX_CH2, OUTPUT);
    pinMode(MUX_CH3, OUTPUT);
    pinMode(MUX_SIGNAL, INPUT);

    // TODO: remove this debugging light enable
    digitalWrite(LED_PIN, LOW); // built-in LED is active-low

    SetupQueues();
    SetupServo();
    SetupPixels();
    SetupDisplay();

    SetupEventLocks();

    if (!LittleFS.begin(true))
    {
        DEBUG_LOG("An Error has occurred while mounting LittleFS\n");
    }

    // RegisterButtonDownCallback(ToggleLights);
    // RegisterButtonUpCallback(ToggleLights);
    SetupJaiOS();

    // setup tasks
    xTaskCreatePinnedToCore(
        ButtonEventConsumerTask,        // Task function
        "ButtonEventConsumerTask",      // Task name
        3000,                           // Stack size (bytes)
        NULL,                           // Parameters
        1,                              // Priority
        &ButtonEventConsumerTaskHandle, // Task handle
        1                               // Core 1
    );

    xTaskCreatePinnedToCore(
        LEDUpdateTask,        // Task function
        "LEDUpdateTask",      // Task name
        3000,                 // Stack size (bytes)
        NULL,                 // Parameters
        1,                    // Priority
        &LEDUpdateTaskHandle, // Task handle
        1                     // Core 1
    );

    xTaskCreatePinnedToCore(
        ButtonPollTask,        // Task function
        "ButtonPollTask",      // Task name
        6000,                  // Stack size (bytes)
        NULL,                  // Parameters
        1,                     // Priority
        &ButtonPollTaskHandle, // Task handle
        0                      // Core 0
    );
}

void loop()
{
    // Empty because FreeRTOS scheduler runs the task
}
