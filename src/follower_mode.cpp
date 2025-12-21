#include "follower_mode.h"

// Static sensor pin array
const int FollowerMode::sensorPins[IR_SENSOR_COUNT] = {
    IR1_PIN, IR2_PIN, IR3_PIN, IR4_PIN, IR5_PIN
};

FollowerMode::FollowerMode() 
    : lastLeftSpeed(0), 
      lastRightSpeed(0),
      baseSpeed(150),
      turnSpeed(100),
      lastDebugTime(0),
      lastTelemetryTime(0) {
    for (int i = 0; i < IR_SENSOR_COUNT; i++) {
        sensorStates[i] = false;
    }
}

void FollowerMode::init() {
    // Initialize IR sensor pins as inputs
    for (int i = 0; i < IR_SENSOR_COUNT; i++) {
        pinMode(sensorPins[i], INPUT);
    }
    
    lastLeftSpeed = 0;
    lastRightSpeed = 0;
    lastTelemetryTime = 0;
    
    Serial.println("[FOLLOWER] Follower mode initialized");
    Serial.printf("[FOLLOWER] IR Pins: %d, %d, %d, %d, %d\n", 
                  IR1_PIN, IR2_PIN, IR3_PIN, IR4_PIN, IR5_PIN);
    Serial.printf("[FOLLOWER] Base speed: %d, Turn speed: %d\n", baseSpeed, turnSpeed);
}

void FollowerMode::update() {
    readSensors();
    followLine();
    updateTelemetry();
    printDebugInfo();
}

void FollowerMode::stop() {
    if (hwCtx.motor1) hwCtx.motor1->setSpeed(0);
    if (hwCtx.motor2) hwCtx.motor2->setSpeed(0);
    lastLeftSpeed = 0;
    lastRightSpeed = 0;
    Serial.println("[FOLLOWER] Follower mode stopped");
}

void FollowerMode::readSensors() {
    // Read all IR sensors
    // Digital sensors: LOW = line detected (black), HIGH = no line (white)
    // Adjust logic if your sensors work differently
    for (int i = 0; i < IR_SENSOR_COUNT; i++) {
        sensorStates[i] = (digitalRead(sensorPins[i]) == LOW);
    }
}

void FollowerMode::updateTelemetry() {
    unsigned long now = millis();
    if (now - lastTelemetryTime < TELEMETRY_INTERVAL) return;
    lastTelemetryTime = now;
    
    if (!hwCtx.bleController || !hwCtx.bleController->isClientConnected()) return;
    
    // Convert sensor states to packed byte format
    // bit0=far left (sensor 0), bit4=far right (sensor 4)
    // Note: sensorStates[] true = line detected, but BLE format: 0=line, 1=no line
    // So we invert: !sensorStates[i]
    uint8_t rawValue = 0;
    for (int i = 0; i < IR_SENSOR_COUNT; i++) {
        if (!sensorStates[i]) {  // Invert: true (line) -> 0, false (no line) -> 1
            rawValue |= (1 << i);
        }
    }
    
    // Update and notify
    hwCtx.bleController->setIRLineSensors(rawValue);
    hwCtx.bleController->notifyIRLineSensors();
}

void FollowerMode::followLine() {
    if (!hwCtx.motor1 || !hwCtx.motor2) return;
    
    // Sensor layout: IR1 (left) ... IR3 (center) ... IR5 (right)
    // sensorStates[0] = IR1 (far left)
    // sensorStates[1] = IR2 (left)
    // sensorStates[2] = IR3 (center)
    // sensorStates[3] = IR4 (right)
    // sensorStates[4] = IR5 (far right)
    
    bool farLeft   = sensorStates[0];
    bool left      = sensorStates[1];
    bool center    = sensorStates[2];
    bool right     = sensorStates[3];
    bool farRight  = sensorStates[4];
    
    int leftSpeed = 0;
    int rightSpeed = 0;
    
    // Calculate error based on sensor positions
    // Weighted position: -2 (far left) to +2 (far right)
    int error = 0;
    int activeCount = 0;
    
    if (farLeft)  { error += -2; activeCount++; }
    if (left)     { error += -1; activeCount++; }
    if (center)   { error +=  0; activeCount++; }
    if (right)    { error +=  1; activeCount++; }
    if (farRight) { error +=  2; activeCount++; }
    
    // No line detected - stop or search
    if (activeCount == 0) {
        leftSpeed = 0;
        rightSpeed = 0;
        Serial.println("[FOLLOWER] No line detected - stopping");
    }
    // All sensors on line (junction or wide line) - go straight
    else if (activeCount >= 4) {
        leftSpeed = baseSpeed;
        rightSpeed = baseSpeed;
    }
    // Normal line following
    else {
        // Normalize error
        float normalizedError = (float)error / activeCount;
        
        // Proportional control
        float Kp = 50.0;  // Proportional gain - adjust for your robot
        int correction = (int)(Kp * normalizedError);
        
        leftSpeed = baseSpeed + correction;
        rightSpeed = baseSpeed - correction;
        
        // Clamp speeds
        leftSpeed = constrain(leftSpeed, -255, 255);
        rightSpeed = constrain(rightSpeed, -255, 255);
    }
    
    // Apply direction factors
    leftSpeed *= hwCtx.dirFactor1;
    rightSpeed *= hwCtx.dirFactor2;
    
    // Store for debug
    lastLeftSpeed = leftSpeed;
    lastRightSpeed = rightSpeed;
    
    // Set motor 1 (left)
    if (leftSpeed >= 0) {
        hwCtx.motor1->setDirection(true);
        hwCtx.motor1->setSpeed(leftSpeed);
    } else {
        hwCtx.motor1->setDirection(false);
        hwCtx.motor1->setSpeed(-leftSpeed);
    }
    
    // Set motor 2 (right)
    if (rightSpeed >= 0) {
        hwCtx.motor2->setDirection(true);
        hwCtx.motor2->setSpeed(rightSpeed);
    } else {
        hwCtx.motor2->setDirection(false);
        hwCtx.motor2->setSpeed(-rightSpeed);
    }
}

void FollowerMode::printDebugInfo() {
    unsigned long now = millis();
    if (now - lastDebugTime < DEBUG_INTERVAL) return;
    lastDebugTime = now;
    
    Serial.printf("[FOLLOWER] Sensors: %d %d %d %d %d | L:%4d R:%4d\n",
                  sensorStates[0], sensorStates[1], sensorStates[2],
                  sensorStates[3], sensorStates[4],
                  lastLeftSpeed, lastRightSpeed);
}