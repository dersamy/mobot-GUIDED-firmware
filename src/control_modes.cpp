#include "control_modes.h"
#include "manual_mode.h"
#include "follower_mode.h"

// Global hardware context
HardwareContext hwCtx;

// Mode instances
static ManualMode manualMode;
static FollowerMode followerMode;

// Current mode
static ControlMode* currentMode = nullptr;
static ControlModeType currentModeType = MODE_MANUAL;

void initModeManager(HardwareContext& ctx) {
    hwCtx = ctx;
    
    // Initialize all modes
    manualMode.init();
    followerMode.init();
    
    // Set default mode
    currentMode = &manualMode;
    currentModeType = MODE_MANUAL;
    
    Serial.println("[MODE] Mode manager initialized");
    Serial.printf("[MODE] Default mode: %s\n", currentMode->getName());
}

void setControlMode(ControlModeType mode) {
    // Stop current mode
    if (currentMode) {
        currentMode->stop();
        Serial.printf("[MODE] Stopped mode: %s\n", currentMode->getName());
    }
    
    // Switch to new mode
    switch (mode) {
        case MODE_MANUAL:
            currentMode = &manualMode;
            break;
        case MODE_FOLLOWER:
            currentMode = &followerMode;
            break;
        default:
            Serial.printf("[MODE] Unknown mode %d, defaulting to manual\n", mode);
            currentMode = &manualMode;
            mode = MODE_MANUAL;
            break;
    }
    
    currentModeType = mode;
    currentMode->init();
    
    Serial.printf("[MODE] Switched to: %s\n", currentMode->getName());
}

ControlModeType getCurrentModeType() {
    return currentModeType;
}

ControlMode* getCurrentMode() {
    return currentMode;
}

void updateCurrentMode() {
    if (currentMode) {
        currentMode->update();
    }
}
