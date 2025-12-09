#include <Arduino.h> 
#include "motors.h"
#include "controller.h"
#include "Led.h"
#include "buzzer.h"
#include <Adafruit_NeoPixel.h>

// Motor configuration cache
int motor1DirectionSetting = 0;
int motor2DirectionSetting = 0;
int dirFactor1 = 1;
int dirFactor2 = 1;

// DRV8833 Motor Control - using PWM channels
DRV8833MotorControl motor1(18, 19, 0, 1);  // in1, in2, channelA, channelB
DRV8833MotorControl motor2(16, 17, 2, 3);  // in1, in2, channelA, channelB
CustomBLEController bleController("Team XX");
Led led1(2);
Led led2(15);
Buzzer buzzer(23);

// WS2812B RGB LED on pin 5
#define RGB_PIN 5
#define NUM_PIXELS 1
Adafruit_NeoPixel rgbLed(NUM_PIXELS, RGB_PIN, NEO_GRB + NEO_KHZ800);

const int heavyHornFrequency = 500;
const int hornDuration = 100;

String currentMotorConfig = "";

unsigned long lastBLEStatePrintTime = 0;
unsigned long lastClientStatePrintTime = 0;
unsigned long lastRgbUpdate = 0;
const unsigned long statePrintInterval = 300;
const unsigned long rgbUpdateInterval = 50;

// RGB LED animation state
uint8_t rgbHue = 0;
enum RgbMode { RGB_OFF, RGB_IDLE, RGB_CONNECTED, RGB_MOVING, RGB_ERROR };
RgbMode currentRgbMode = RGB_OFF;

void updateRgbLed() {
  unsigned long currentTime = millis();
  if (currentTime - lastRgbUpdate < rgbUpdateInterval) return;
  lastRgbUpdate = currentTime;

  switch (currentRgbMode) {
    case RGB_OFF:
      rgbLed.setPixelColor(0, 0, 0, 0);
      break;
    
    case RGB_IDLE:
      // Slow blue pulse when BLE is on but not connected
      {
        uint8_t brightness = (sin(millis() / 1000.0) + 1.0) * 64;
        rgbLed.setPixelColor(0, 0, 0, brightness);
      }
      break;
    
    case RGB_CONNECTED:
      // Solid green when connected but not moving
      rgbLed.setPixelColor(0, 0, 255, 0);
      break;
    
    case RGB_MOVING:
      // Rainbow cycle when moving
      {
        rgbHue += 2;
        uint32_t color = rgbLed.ColorHSV(rgbHue * 256);
        rgbLed.setPixelColor(0, color);
      }
      break;
    
    case RGB_ERROR:
      // Blinking red for errors
      {
        bool blink = (millis() / 250) % 2;
        rgbLed.setPixelColor(0, blink ? 255 : 0, 0, 0);
      }
      break;
  }
  
  rgbLed.show();
}

void printBLEState() {
    unsigned long currentTime = millis();
    if (currentTime - lastBLEStatePrintTime >= statePrintInterval) {
        lastBLEStatePrintTime = currentTime;
        if (bleController.isBLEOn()) {
            led1.on();
        } else {
            led1.off();
        }
    }
}

void printClientState() {
    unsigned long currentTime = millis();
    if (currentTime - lastClientStatePrintTime >= statePrintInterval) {
        lastClientStatePrintTime = currentTime;
        if (bleController.isClientConnected()) {
            led2.on();
        } else {
            led2.off();
        }
    }
}

void setup() {
  Serial.begin(115200);
  delay(1000); // Give serial time to initialize
  
  Serial.println("Starting initialization...");

  // Initialize RGB LED
  rgbLed.begin();
  rgbLed.setBrightness(50); // Set to 50/255 brightness
  rgbLed.show();
  currentRgbMode = RGB_OFF;

  Serial.println("Initializing BLE...");
  esp_err_t result = bleController.initBLE();
  if (result == ESP_OK) {
    Serial.println("BLE initialized successfully");
    currentRgbMode = RGB_IDLE; // Set to IDLE mode after successful BLE init
  } else {
    Serial.println("BLE initialization failed!");
    currentRgbMode = RGB_ERROR;
  }
  
  led1.off();
  led2.off();
  buzzer.setVolume(255);

  currentMotorConfig = bleController.getMotorConfig();
  Serial.print("Motor config: ");
  Serial.println(currentMotorConfig);
  
  if (currentMotorConfig.length() > 0) {
    int firstDelimiter = currentMotorConfig.indexOf(';');
    if (firstDelimiter != -1) {
      String directions = currentMotorConfig.substring(firstDelimiter + 1);
      int secondDelimiter = directions.indexOf(';');
      if (secondDelimiter != -1) {
        motor1DirectionSetting = directions.substring(0, secondDelimiter).toInt();
        motor2DirectionSetting = directions.substring(secondDelimiter + 1).toInt();
      }
    }
  }
  dirFactor1 = (motor1DirectionSetting == 0) ? 1 : -1;
  dirFactor2 = (motor2DirectionSetting == 0) ? 1 : -1;

  motor1.drive(0);
  motor2.drive(0);

  Serial.println("Init OK - BLE should be advertising now");
  Serial.print("Device name: Team XX");
  Serial.println();
}

static void handleMotorConfigChange() {
  if (!bleController.hasMotorConfigChanged()) return;

  currentMotorConfig = bleController.getMotorConfig();
  int m1 = motor1DirectionSetting;
  int m2 = motor2DirectionSetting;

  int firstDelimiter = currentMotorConfig.indexOf(';');
  if (firstDelimiter != -1) {
    String directions = currentMotorConfig.substring(firstDelimiter + 1);
    int secondDelimiter = directions.indexOf(';');
    if (secondDelimiter != -1) {
      m1 = directions.substring(0, secondDelimiter).toInt();
      m2 = directions.substring(secondDelimiter + 1).toInt();
    }
  }
  motor1DirectionSetting = m1;
  motor2DirectionSetting = m2;
  dirFactor1 = (motor1DirectionSetting == 0) ? 1 : -1;
  dirFactor2 = (motor2DirectionSetting == 0) ? 1 : -1;
}

static void applyDirection() {
  String d = bleController.getDirection();
  int baseSpeed = 255;  // Full speed (max PWM value)
  
  if (d == "FORWARD") {
    motor1.drive(baseSpeed * dirFactor1);
    motor2.drive(baseSpeed * dirFactor2);
    currentRgbMode = RGB_MOVING;
  } else if (d == "BACKWARD") {
    motor1.drive(-baseSpeed * dirFactor1);
    motor2.drive(-baseSpeed * dirFactor2);
    currentRgbMode = RGB_MOVING;
  } else if (d == "LEFT") {
    motor1.drive(-baseSpeed * dirFactor1);
    motor2.drive(baseSpeed * dirFactor2);
    currentRgbMode = RGB_MOVING;
  } else if (d == "RIGHT") {
    motor1.drive(baseSpeed * dirFactor1);
    motor2.drive(-baseSpeed * dirFactor2);
    currentRgbMode = RGB_MOVING;
  } else {
    motor1.drive(0);
    motor2.drive(0);
    
    // Update RGB mode based on connection state
    if (bleController.isClientConnected()) {
      currentRgbMode = RGB_CONNECTED;
    } else if (bleController.isBLEOn()) {
      currentRgbMode = RGB_IDLE;
    } else {
      currentRgbMode = RGB_OFF;
    }
  }
}

void loop() {
  handleMotorConfigChange();
  applyDirection();

  printBLEState();
  printClientState();
  updateRgbLed();

  if (bleController.getXstate() == "PRESSED") {
    buzzer.playHorn(heavyHornFrequency, hornDuration);
  }
  buzzer.update(hornDuration);

  delay(10);
}

