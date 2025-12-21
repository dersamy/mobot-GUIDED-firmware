#ifndef FOLLOWER_MODE_H
#define FOLLOWER_MODE_H

#include "control_modes.h"

// IR Sensor pins (IR1..IR5)
#define IR_SENSOR_COUNT 5
#define IR1_PIN 36
#define IR2_PIN 39
#define IR3_PIN 34
#define IR4_PIN 35
#define IR5_PIN 32

class FollowerMode : public ControlMode {
public:
    FollowerMode();
    void init() override;
    void update() override;
    void stop() override;
    const char* getName() override { return "follower"; }
    
    // Debug getters
    bool* getSensorStates() { return sensorStates; }
    int getLastLeftSpeed() const { return lastLeftSpeed; }
    int getLastRightSpeed() const { return lastRightSpeed; }

private:
    void readSensors();
    void followLine();
    void printDebugInfo();
    void updateTelemetry();  // Send IR sensor data via BLE
    
    // Sensor states (true = line detected / black)
    bool sensorStates[IR_SENSOR_COUNT];
    static const int sensorPins[IR_SENSOR_COUNT];
    
    // Motor speeds
    int lastLeftSpeed;
    int lastRightSpeed;
    
    // PID / control parameters
    int baseSpeed;
    int turnSpeed;
    
    // Debug timing
    unsigned long lastDebugTime;
    static const unsigned long DEBUG_INTERVAL = 200;
    
    // Telemetry timing
    unsigned long lastTelemetryTime;
    static const unsigned long TELEMETRY_INTERVAL = 100;  // 10Hz update rate
};

#endif // FOLLOWER_MODE_H