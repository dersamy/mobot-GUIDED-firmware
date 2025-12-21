#ifndef CONTROL_MODES_H
#define CONTROL_MODES_H

#include <Arduino.h>
#include "motors.h"
#include "controller.h"
#include "buzzer.h"

// ========== Control Mode Types ==========
enum ControlModeType {
    MODE_MANUAL = 0,
    MODE_FOLLOWER = 1,
    MODE_LINE_FOLLOW = 2,  // Future
    MODE_AUTONOMOUS = 3    // Future
};

// ========== Base Mode Interface ==========
class ControlMode {
public:
    virtual ~ControlMode() {}
    virtual void init() = 0;
    virtual void update() = 0;
    virtual void stop() = 0;
    virtual const char* getName() = 0;
};

// ========== Shared Hardware References ==========
struct HardwareContext {
    DRV8833MotorControl* motor1;  // Changed to DRV8833MotorControl
    DRV8833MotorControl* motor2;  // Changed to DRV8833MotorControl
    CustomBLEController* bleController;
    Buzzer* buzzer;
    int dirFactor1;
    int dirFactor2;
};

// ========== Global Hardware Context ==========
extern HardwareContext hwCtx;

// ========== Mode Manager ==========
void initModeManager(HardwareContext& ctx);
void setControlMode(ControlModeType mode);
ControlModeType getCurrentModeType();
ControlMode* getCurrentMode();
void updateCurrentMode();

#endif // CONTROL_MODES_H