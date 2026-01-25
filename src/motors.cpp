#include "motors.h"

const unsigned long directionLockDelay = 150; // Minimum delay (in ms) between direction changes
const unsigned long stopDelay = 160; // Delay (in ms) to stop the motor before changing direction

MotorControl::MotorControl(int in1, int in2, int en) 
    : in1Pin(in1), in2Pin(in2), enPin(en), lastDirectionChangeTime(0), lastDirection(false) {
    pinMode(in1Pin, OUTPUT);
    pinMode(in2Pin, OUTPUT);
    pinMode(enPin, OUTPUT);
}

void MotorControl::setSpeed(int speed) {
    analogWrite(enPin, speed);
}

void MotorControl::setDirection(bool direction) {
    unsigned long currentTime = millis();
    if (currentTime - lastDirectionChangeTime < directionLockDelay) {
        // Too soon to change direction, ignore the request
        return;
    }

    if (direction != lastDirection) {
        // Stop the motor briefly before changing direction
        analogWrite(enPin, 0);
        delay(stopDelay);
        lastDirectionChangeTime = currentTime;
        lastDirection = direction;
    }

    if (direction) {
        digitalWrite(in1Pin, HIGH);
        digitalWrite(in2Pin, LOW);
    } else {
        digitalWrite(in1Pin, LOW);
        digitalWrite(in2Pin, HIGH);
    }
}

void MotorControl::drive(int signedSpeed) {
    // Clamp speed to valid range
    if (signedSpeed > 255)  signedSpeed = 255;
    if (signedSpeed < -255) signedSpeed = -255;

    if (signedSpeed == 0) {
        // Stop motor
        setSpeed(0);
        return;
    }

    // Set direction based on sign
    bool direction = (signedSpeed > 0);
    setDirection(direction);
    
    // Set speed (absolute value)
    setSpeed(abs(signedSpeed));
}

void MotorControl::brake(bool hard) {
    if (hard) {
        // Active brake: both pins HIGH
        digitalWrite(in1Pin, HIGH);
        digitalWrite(in2Pin, HIGH);
        analogWrite(enPin, 255);
    } else {
        // Coast: just stop
        setSpeed(0);
    }
}

// Implementation for DRV8833MotorControl
DRV8833MotorControl::DRV8833MotorControl(int in1, int in2,
                                         uint8_t chA_, uint8_t chB_,
                                         uint32_t freq, uint8_t resBits)
    : in1Pin(in1), in2Pin(in2), chA(chA_), chB(chB_) {

    pinMode(in1Pin, OUTPUT);
    pinMode(in2Pin, OUTPUT);

    ledcSetup(chA, freq, resBits);
    ledcSetup(chB, freq, resBits);
    ledcAttachPin(in1Pin, chA);
    ledcAttachPin(in2Pin, chB);

    maxDuty = (1 << resBits) - 1;

    ledcWrite(chA, 0);
    ledcWrite(chB, 0);
    digitalWrite(in1Pin, LOW);
    digitalWrite(in2Pin, LOW);
}

void DRV8833MotorControl::drive(int signedSpeed) {
    if (signedSpeed > 255)  signedSpeed = 255;
    if (signedSpeed < -255) signedSpeed = -255;
    lastSpeed = signedSpeed;

    if (signedSpeed == 0) {
        // Coast: both low (no active brake)
        ledcWrite(chA, 0);
        ledcWrite(chB, 0);
        digitalWrite(in1Pin, LOW);
        digitalWrite(in2Pin, LOW);
        return;
    }

    int duty = map(abs(signedSpeed), 0, 255, 0, maxDuty);

    if (signedSpeed > 0) {
        // Forward: PWM A, B low
        ledcWrite(chB, 0);
        digitalWrite(in2Pin, LOW);
        ledcWrite(chA, duty);
    } else {
        // Reverse: PWM B, A low
        ledcWrite(chA, 0);
        digitalWrite(in1Pin, LOW);
        ledcWrite(chB, duty);
    }
}

void DRV8833MotorControl::brake(bool hard) {
    lastSpeed = 0;
    if (hard) {
        // Active brake: both HIGH (DRV8833 fast decay)
        ledcWrite(chA, maxDuty);
        ledcWrite(chB, maxDuty);
    } else {
        // Coast
        ledcWrite(chA, 0);
        ledcWrite(chB, 0);
        digitalWrite(in1Pin, LOW);
        digitalWrite(in2Pin, LOW);
    }
}