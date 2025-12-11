#include <Arduino.h> 
#include "motors.h"
#include "controller.h"
#include "Led.h"
#include "buzzer.h"
#include "control_modes.h"
#include "manual_mode.h"
#include "follower_mode.h"

// ========== Hardware Configuration ==========
MotorControl motor1(18, 19, 5);   // Left motor: in1, in2, en
MotorControl motor2(16, 17, 4);   // Right motor: in1, in2, en
CustomBLEController bleController("Team XX");
Led ledBLE(2);                     // BLE status LED
Led ledClient(15);                 // Client connected LED
Buzzer buzzer(23);

// ========== Motor Configuration ==========
int motor1DirectionSetting = 0;
int motor2DirectionSetting = 0;
int dirFactor1 = 1;
int dirFactor2 = 1;
String currentMotorConfig = "";

// ========== Buzzer Configuration ==========
const int HORN_FREQUENCY = 500;
const int HORN_DURATION = 100;

// ========== Timing ==========
unsigned long lastStatusUpdateTime = 0;
const unsigned long STATUS_UPDATE_INTERVAL = 300;

unsigned long lastDebugPrintTime = 0;
const unsigned long DEBUG_PRINT_INTERVAL = 500;

// ========== Function Declarations ==========
void updateStatusLEDs();
void handleMotorConfigChange();
void handleModeChange();
void parseMotorConfig(const String& config);
void printDebugInfo();

void setup() {
    Serial.begin(115200);
    
    Serial.println("========================================");
    Serial.println("       Mobot GUIDED - Starting Up       ");
    Serial.println("========================================");
    
    // Initialize BLE
    Serial.println("[INIT] Initializing BLE...");
    bleController.initBLE();
    Serial.println("[INIT] BLE initialized");
    
    // Initialize LEDs
    ledBLE.off();
    ledClient.off();
    Serial.println("[INIT] LEDs initialized");
    
    // Initialize buzzer
    buzzer.setVolume(255);
    Serial.println("[INIT] Buzzer initialized (volume: 255)");
    
    // Load motor configuration from NVS
    currentMotorConfig = bleController.getMotorConfig();
    Serial.print("[INIT] Loaded motor config: ");
    Serial.println(currentMotorConfig);
    parseMotorConfig(currentMotorConfig);
    
    // Stop motors initially
    motor1.setSpeed(0);
    motor2.setSpeed(0);
    Serial.println("[INIT] Motors stopped");
    
    // Initialize mode manager with hardware context
    HardwareContext ctx;
    ctx.motor1 = &motor1;
    ctx.motor2 = &motor2;
    ctx.bleController = &bleController;
    ctx.buzzer = &buzzer;
    ctx.dirFactor1 = dirFactor1;
    ctx.dirFactor2 = dirFactor2;
    initModeManager(ctx);
    
    // Start with the mode saved in NVS (or default to manual)
    uint8_t savedMode = bleController.getControlMode();
    setControlMode((ControlModeType)savedMode);
    
    Serial.println("========================================");
    Serial.println("       Mobot GUIDED - Ready!            ");
    Serial.println("========================================");
    Serial.println();
}

void loop() {
    // Handle configuration changes
    handleMotorConfigChange();
    
    // Handle mode changes from BLE
    handleModeChange();
    
    // Update current control mode
    updateCurrentMode();
    
    // Update status LEDs
    updateStatusLEDs();
    
    // Update buzzer state
    buzzer.update(HORN_DURATION);
    
    // Print debug info periodically
    printDebugInfo();
    
    delay(10);
}

// ========== Mode Change Handler ==========
void handleModeChange() {
    // Check if mode changed via BLE
    if (!bleController.hasControlModeChanged()) return;
    
    uint8_t newMode = bleController.getControlMode();
    Serial.printf("[MAIN] Mode change requested: %d (%s)\n", 
                  newMode, CustomBLEController::modeToString(newMode));
    
    // Map BLE control mode values to ControlModeType enum
    bool success = true;
    switch (newMode) {
        case CONTROL_MODE_MANUAL:
            setControlMode(MODE_MANUAL);
            break;
        case CONTROL_MODE_FOLLOWER:
            setControlMode(MODE_FOLLOWER);
            break;
        default:
            Serial.printf("[MAIN] Unsupported mode: %d, defaulting to manual\n", newMode);
            setControlMode(MODE_MANUAL);
            newMode = CONTROL_MODE_MANUAL;
            break;
    }
    
    // Notify mode changed successfully
    bleController.notifyModeChanged(newMode);
}

// ========== Debug Print ==========
void printDebugInfo() {
    unsigned long currentTime = millis();
    if (currentTime - lastDebugPrintTime < DEBUG_PRINT_INTERVAL) {
        return;
    }
    lastDebugPrintTime = currentTime;
    
    bool bleOn = bleController.isBLEOn();
    bool clientConnected = bleController.isClientConnected();
    String direction = bleController.getDirection();
    String aState = bleController.getAstate();
    String bState = bleController.getBstate();
    String xState = bleController.getXstate();
    String yState = bleController.getYstate();
    uint8_t controlMode = bleController.getControlMode();
    String rawData = bleController.getLastReceivedData();
    
    Serial.println("----------------------------------------");
    Serial.printf("[DEBUG] Time: %lu ms\n", currentTime);
    
    // BLE Status
    Serial.printf("[BLE] Status: %s | Client: %s\n", 
                  bleOn ? "ON" : "OFF",
                  clientConnected ? "CONNECTED" : "DISCONNECTED");
    
    // Control Mode
    ControlMode* mode = getCurrentMode();
    Serial.printf("[MODE] Active: %s | BLE Mode: %d (%s)\n", 
                  mode ? mode->getName() : "none",
                  controlMode,
                  CustomBLEController::modeToString(controlMode));
    
    // Raw data received
    if (rawData.length() > 0) {
        Serial.printf("[RAW] Last Data: %s\n", rawData.c_str());
    }
    
    // Joystick
    Serial.printf("[JOYSTICK] Direction: %s\n", direction.c_str());
    
    // Parse joystick for display
    int delimiter = direction.indexOf(';');
    if (delimiter != -1) {
        int joyX = direction.substring(0, delimiter).toInt();
        int joyY = direction.substring(delimiter + 1).toInt();
        Serial.printf("[JOYSTICK] X: %4d | Y: %4d\n", joyX, joyY);
    }
    
    // Buttons
    Serial.printf("[BUTTONS] A:%s  B:%s  X:%s  Y:%s\n",
                  aState.c_str(), bState.c_str(), 
                  xState.c_str(), yState.c_str());
    
    // Motor config
    Serial.printf("[CONFIG] Motor Config: %s | Dir1: %d | Dir2: %d\n", 
                  currentMotorConfig.c_str(), dirFactor1, dirFactor2);
}

// ========== Status LED Update ==========
void updateStatusLEDs() {
    unsigned long currentTime = millis();
    if (currentTime - lastStatusUpdateTime < STATUS_UPDATE_INTERVAL) {
        return;
    }
    lastStatusUpdateTime = currentTime;
    
    // BLE status LED
    if (bleController.isBLEOn()) {
        ledBLE.on();
    } else {
        ledBLE.off();
    }
    
    // Client connection LED
    if (bleController.isClientConnected()) {
        ledClient.on();
    } else {
        ledClient.off();
    }
}

// ========== Motor Configuration ==========
void parseMotorConfig(const String& config) {
    int firstDelimiter = config.indexOf(';');
    if (firstDelimiter == -1) {
        Serial.println("[CONFIG] Invalid motor config format (no first delimiter)");
        return;
    }
    
    String directions = config.substring(firstDelimiter + 1);
    int secondDelimiter = directions.indexOf(';');
    if (secondDelimiter == -1) {
        Serial.println("[CONFIG] Invalid motor config format (no second delimiter)");
        return;
    }
    
    motor1DirectionSetting = directions.substring(0, secondDelimiter).toInt();
    motor2DirectionSetting = directions.substring(secondDelimiter + 1).toInt();
    
    dirFactor1 = (motor1DirectionSetting == 0) ? 1 : -1;
    dirFactor2 = (motor2DirectionSetting == 0) ? 1 : -1;
    
    // Update hardware context
    hwCtx.dirFactor1 = dirFactor1;
    hwCtx.dirFactor2 = dirFactor2;
    
    Serial.printf("[CONFIG] Parsed - M1 Dir: %d (factor: %d) | M2 Dir: %d (factor: %d)\n", 
                  motor1DirectionSetting, dirFactor1, 
                  motor2DirectionSetting, dirFactor2);
}

void handleMotorConfigChange() {
    if (!bleController.hasMotorConfigChanged()) return;
    
    Serial.println("[CONFIG] Motor configuration changed!");
    currentMotorConfig = bleController.getMotorConfig();
    Serial.printf("[CONFIG] New config: %s\n", currentMotorConfig.c_str());
    parseMotorConfig(currentMotorConfig);
}

