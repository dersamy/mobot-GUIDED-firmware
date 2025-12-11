#include <Arduino.h> 
#include "motors.h"
#include "controller.h"
#include "Led.h"
#include "buzzer.h"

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
const unsigned long DEBUG_PRINT_INTERVAL = 500;  // Print debug every 500ms

// ========== Debug State Tracking ==========
bool lastBLEState = false;
bool lastClientState = false;
String lastDirection = "";
String lastAState = "";
String lastBState = "";
String lastXState = "";
String lastYState = "";
int lastLeftSpeed = 0;
int lastRightSpeed = 0;

// ========== Function Declarations ==========
void updateStatusLEDs();
void handleMotorConfigChange();
void applyJoystickControl();
void handleButtons();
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
    
    Serial.println("========================================");
    Serial.println("       Mobot GUIDED - Ready!            ");
    Serial.println("========================================");
    Serial.println();
}

void loop() {
    // Handle configuration changes
    handleMotorConfigChange();
    
    // Apply joystick/dpad control to motors
    applyJoystickControl();
    
    // Handle button inputs
    handleButtons();
    
    // Update status LEDs
    updateStatusLEDs();
    
    // Update buzzer state
    buzzer.update(HORN_DURATION);
    
    // Print debug info periodically
    printDebugInfo();
    
    delay(10);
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
    String controlMode = bleController.getControlMode();
    String rawData = bleController.getLastReceivedData();
    
    // Check if any state changed
    bool stateChanged = (bleOn != lastBLEState) ||
                        (clientConnected != lastClientState) ||
                        (direction != lastDirection) ||
                        (aState != lastAState) ||
                        (bState != lastBState) ||
                        (xState != lastXState) ||
                        (yState != lastYState);
    
    // Always print periodic status, highlight changes
    Serial.println("----------------------------------------");
    Serial.printf("[DEBUG] Time: %lu ms\n", currentTime);
    
    // BLE Status
    Serial.printf("[BLE] Status: %s | Client: %s\n", 
                  bleOn ? "ON" : "OFF",
                  clientConnected ? "CONNECTED" : "DISCONNECTED");
    
    // Control Mode
    Serial.printf("[MODE] Control Mode: %s\n", controlMode.c_str());
    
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
    
    // Motor speeds (calculated in applyJoystickControl)
    Serial.printf("[MOTORS] Left: %4d | Right: %4d\n", lastLeftSpeed, lastRightSpeed);
    Serial.printf("[MOTORS] DirFactor1: %d | DirFactor2: %d\n", dirFactor1, dirFactor2);
    
    // Motor config
    Serial.printf("[CONFIG] Motor Config: %s\n", currentMotorConfig.c_str());
    
    // Update last states
    lastBLEState = bleOn;
    lastClientState = clientConnected;
    lastDirection = direction;
    lastAState = aState;
    lastBState = bState;
    lastXState = xState;
    lastYState = yState;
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
    // Format: "LR;dir1;dir2" where dir1/dir2 are 0 or 1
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

// ========== Joystick Control ==========
// Differential drive: converts joystick X,Y to left/right motor speeds
void applyJoystickControl() {
    String dirStr = bleController.getDirection();
    
    // Parse "X;Y" format
    int delimiter = dirStr.indexOf(';');
    if (delimiter == -1) {
        motor1.setSpeed(0);
        motor2.setSpeed(0);
        lastLeftSpeed = 0;
        lastRightSpeed = 0;
        return;
    }
    
    int joystickX = dirStr.substring(0, delimiter).toInt();   // -128 to 127 (left/right)
    int joystickY = dirStr.substring(delimiter + 1).toInt();  // -128 to 127 (forward/back)
    
    // Dead zone
    const int DEADZONE = 10;
    if (abs(joystickX) < DEADZONE && abs(joystickY) < DEADZONE) {
        motor1.setSpeed(0);
        motor2.setSpeed(0);
        lastLeftSpeed = 0;
        lastRightSpeed = 0;
        return;
    }
    
    // Differential drive mixing
    // Y = forward/backward, X = turning
    // Left motor  = Y + X
    // Right motor = Y - X
    int leftSpeed  = joystickY + joystickX;
    int rightSpeed = joystickY - joystickX;
    
    // Clamp to -255 to 255 range (scale from -128..127 to motor range)
    leftSpeed  = constrain(leftSpeed * 2, -255, 255);
    rightSpeed = constrain(rightSpeed * 2, -255, 255);
    
    // Apply direction factors
    leftSpeed  *= dirFactor1;
    rightSpeed *= dirFactor2;
    
    // Store for debug
    lastLeftSpeed = leftSpeed;
    lastRightSpeed = rightSpeed;
    
    // Set motor 1 (left)
    if (leftSpeed >= 0) {
        motor1.setDirection(true);
        motor1.setSpeed(leftSpeed);
    } else {
        motor1.setDirection(false);
        motor1.setSpeed(-leftSpeed);
    }
    
    // Set motor 2 (right)
    if (rightSpeed >= 0) {
        motor2.setDirection(true);
        motor2.setSpeed(rightSpeed);
    } else {
        motor2.setDirection(false);
        motor2.setSpeed(-rightSpeed);
    }
}

// ========== Button Handling ==========
void handleButtons() {
    // X button = Horn
    if (bleController.getXstate() == "1") {
        Serial.println("[BUTTON] X pressed - Horn!");
        buzzer.playHorn(HORN_FREQUENCY, HORN_DURATION);
    }
    
    // A button - available for custom action
    if (bleController.getAstate() == "1") {
        Serial.println("[BUTTON] A pressed");
        // Custom action for A button
    }
    
    // B button - available for custom action
    if (bleController.getBstate() == "1") {
        Serial.println("[BUTTON] B pressed");
        // Custom action for B button
    }
    
    // Y button - available for custom action
    if (bleController.getYstate() == "1") {
        Serial.println("[BUTTON] Y pressed");
        // Custom action for Y button
    }
}

