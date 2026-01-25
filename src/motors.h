#ifndef MOTORS_H
#define MOTORS_H

#include <Arduino.h>

class MotorControl {
public:
    MotorControl(int in1, int in2, int en);
    void setSpeed(int speed);
    void setDirection(bool direction);
    void drive(int signedSpeed); // -255..255 for compatibility with control modes
    void brake(bool hard = false); // hard brake or coast
    void update() {} // no-op for compatibility

private:
    int in1Pin;
    int in2Pin;
    int enPin;
    unsigned long lastDirectionChangeTime; // Instance-specific direction change time
    bool lastDirection; // Instance-specific last direction state
    static const unsigned long directionLockDelay = 10; // Minimum delay (in ms) between direction changes
    static const unsigned long stopDelay = 10; // Delay (in ms) to stop the motor before changing direction
};

// New class for DRV8833 (2-pin control: in1/in2 used for both direction and PWM speed)
class DRV8833MotorControl {
public:
    DRV8833MotorControl(int in1, int in2,
                        uint8_t chA, uint8_t chB,
                        uint32_t freq = 100, uint8_t resBits = 8);
    void drive(int signedSpeed); // -255..255 immediate
    void brake(bool hard = false); // hard=true: active brake, false: coast
    void update() {} // no-op

private:
    int in1Pin;
    int in2Pin;
    uint8_t chA;
    uint8_t chB;
    int lastSpeed = 0;
    uint8_t maxDuty; // (1<<resBits)-1
};

#endif // MOTORS_H
