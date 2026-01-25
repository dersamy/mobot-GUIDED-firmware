#include "manual_mode.h"

ManualMode::ManualMode() : lastLeftSpeed(0), lastRightSpeed(0) {}

void ManualMode::init() {
    lastLeftSpeed = 0;
    lastRightSpeed = 0;
    Serial.println("[MANUAL] Manual mode initialized");
}

void ManualMode::update() {
    applyJoystickControl();
    handleButtons();
}

void ManualMode::stop() {
    // Stop motors using drive(0)
    if (hwCtx.motor1) hwCtx.motor1->drive(0);
    if (hwCtx.motor2) hwCtx.motor2->drive(0);
    lastLeftSpeed = 0;
    lastRightSpeed = 0;
    Serial.println("[MANUAL] Manual mode stopped");
}

void ManualMode::applyJoystickControl() {
    if (!hwCtx.bleController || !hwCtx.motor1 || !hwCtx.motor2) return;
    
    String dirStr = hwCtx.bleController->getDirection();
    
    // Parse "X;Y" format
    int delimiter = dirStr.indexOf(';');
    if (delimiter == -1) {
        hwCtx.motor1->drive(0);
        hwCtx.motor2->drive(0);
        lastLeftSpeed = 0;
        lastRightSpeed = 0;
        return;
    }
    
    int joystickX = dirStr.substring(0, delimiter).toInt();   // -127 to 127 (left/right)
    int joystickY = dirStr.substring(delimiter + 1).toInt();  // -127 to 127 (forward/back)
    
    // Dead zone
    const int DEADZONE = 10;
    if (abs(joystickX) < DEADZONE && abs(joystickY) < DEADZONE) {
        hwCtx.motor1->drive(0);
        hwCtx.motor2->drive(0);
        lastLeftSpeed = 0;
        lastRightSpeed = 0;
        return;
    }
    
    // Differential drive mixing
    // Y = forward/backward, X = turning
    // Left motor  = Y - X (inverted X for correct turning)
    // Right motor = Y + X (inverted X for correct turning)
    int leftSpeed  = joystickY - joystickX;
    int rightSpeed = joystickY + joystickX;
    
    // Scale from -254..254 to -255..255 range
    leftSpeed  = map(leftSpeed, -127, 127, -255, 255);
    rightSpeed = map(rightSpeed, -127, 127, -255, 255);
    
    // Clamp to valid range
    leftSpeed  = constrain(leftSpeed, -255, 255);
    rightSpeed = constrain(rightSpeed, -255, 255);
    
    // Apply direction factors
    leftSpeed  *= hwCtx.dirFactor1;
    rightSpeed *= hwCtx.dirFactor2;
    
    // Store for debug
    lastLeftSpeed = leftSpeed;
    lastRightSpeed = rightSpeed;
    
    // Drive motors directly with signed speed
    hwCtx.motor1->drive(leftSpeed);
    hwCtx.motor2->drive(rightSpeed);
}

void ManualMode::handleButtons() {
    if (!hwCtx.bleController || !hwCtx.buzzer) return;
    
    // X button = Horn
    if (hwCtx.bleController->getXstate() == "1") {
        Serial.println("[MANUAL] X pressed - Horn!");
        hwCtx.buzzer->playHorn(HORN_FREQUENCY, HORN_DURATION);
    }
    
    // A button - available for custom action
    if (hwCtx.bleController->getAstate() == "1") {
        Serial.println("[MANUAL] A pressed");
    }
    
    // B button - available for custom action
    if (hwCtx.bleController->getBstate() == "1") {
        Serial.println("[MANUAL] B pressed");
    }
    
    // Y button - available for custom action
    if (hwCtx.bleController->getYstate() == "1") {
        Serial.println("[MANUAL] Y pressed");
    }
}