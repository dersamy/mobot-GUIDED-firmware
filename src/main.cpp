#include <Arduino.h> 
#include "motors.h"
#include "controller.h"
#include "Led.h"
#include "buzzer.h"

// Motor configuration cache
int motor1DirectionSetting = 0;
int motor2DirectionSetting = 0;
int dirFactor1 = 1;
int dirFactor2 = 1;

MotorControl motor1(18, 19, 5);  // in1, in2, en (adjust EN pin as needed)
MotorControl motor2(16, 17, 4); // in1, in2, en (adjust EN pin as needed)
CustomBLEController bleController("Team XX");
Led led1(2);
Led led2(15);
Buzzer buzzer(23);

const int heavyHornFrequency = 500;
const int hornDuration = 100;

String currentMotorConfig = "";

unsigned long lastBLEStatePrintTime = 0;
unsigned long lastClientStatePrintTime = 0;
const unsigned long statePrintInterval = 300;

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

  bleController.initBLE();
  led1.off();
  led2.off();
  buzzer.setVolume(255);

  currentMotorConfig = bleController.getMotorConfig();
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

  motor1.setSpeed(0);
  motor2.setSpeed(0);

  Serial.println("Init OK");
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
  int baseSpeed = 150;
  
  if (d == "FORWARD") {
    motor1.setDirection(dirFactor1 > 0);
    motor2.setDirection(dirFactor2 > 0);
    motor1.setSpeed(baseSpeed);
    motor2.setSpeed(baseSpeed);
  } else if (d == "BACKWARD") {
    motor1.setDirection(dirFactor1 < 0);
    motor2.setDirection(dirFactor2 < 0);
    motor1.setSpeed(baseSpeed);
    motor2.setSpeed(baseSpeed);
  } else if (d == "LEFT") {
    motor1.setDirection(dirFactor1 < 0);
    motor2.setDirection(dirFactor2 > 0);
    motor1.setSpeed(baseSpeed);
    motor2.setSpeed(baseSpeed);
  } else if (d == "RIGHT") {
    motor1.setDirection(dirFactor1 > 0);
    motor2.setDirection(dirFactor2 < 0);
    motor1.setSpeed(baseSpeed);
    motor2.setSpeed(baseSpeed);
  } else {
    motor1.setSpeed(0);
    motor2.setSpeed(0);
  }
}

void loop() {
  handleMotorConfigChange();
  applyDirection();

  printBLEState();
  printClientState();

  if (bleController.getXstate() == "PRESSED") {
    buzzer.playHorn(heavyHornFrequency, hornDuration);
  }
  buzzer.update(hornDuration);

  delay(10);
}

