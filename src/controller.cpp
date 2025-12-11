#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Arduino.h>
#include "controller.h"
#include <Preferences.h>

bool motorConfigChanged = false;

CustomBLEController::CustomBLEController(const String& name) 
    : advertisementName(name), 
      bleOn(false), 
      clientConnected(false),
      batteryLevel(100),
      controlMode("manual"),
      pDeviceInfoService(nullptr),
      pControlService(nullptr),
      pConfigService(nullptr),
      pTelemetryService(nullptr),
      pNotificationService(nullptr),
      pEventNotificationChar(nullptr),
      pBatteryLevelChar(nullptr),
      pControlModeChar(nullptr),
      pMotorConfigChar(nullptr),
      pMobotNameChar(nullptr) {}

esp_err_t CustomBLEController::initBLE() {
    // Initialize NVS
    preferences.begin("ble", false);
    advertisementName = preferences.getString("device_name", advertisementName);
    motorConfig = preferences.getString("motor_config", "LR;0;0");
    controlMode = preferences.getString("control_mode", "manual");

    // Initialize BLE
    BLEDevice::init(advertisementName.c_str());

    // Create BLE Server
    BLEServer *pServer = BLEDevice::createServer();
    pServer->setCallbacks(new MyServerCallbacks(*this));

    // ========== Device Information Service (Standard) ==========
    pDeviceInfoService = pServer->createService(DEVICE_INFO_SERVICE_UUID);
    
    BLECharacteristic *pManufacturerChar = pDeviceInfoService->createCharacteristic(
        MANUFACTURER_NAME_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ
    );
    pManufacturerChar->setValue(MANUFACTURER_NAME);

    BLECharacteristic *pModelChar = pDeviceInfoService->createCharacteristic(
        MODEL_NUMBER_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ
    );
    pModelChar->setValue(MODEL_NUMBER);

    BLECharacteristic *pSerialChar = pDeviceInfoService->createCharacteristic(
        SERIAL_NUMBER_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ
    );
    pSerialChar->setValue(SERIAL_NUMBER);

    BLECharacteristic *pFirmwareChar = pDeviceInfoService->createCharacteristic(
        FIRMWARE_REVISION_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ
    );
    pFirmwareChar->setValue(FIRMWARE_REVISION);

    pDeviceInfoService->start();

    // ========== Mobot Control Service ==========
    pControlService = pServer->createService(MOBOT_CONTROL_SERVICE_UUID);

    BLECharacteristic *pGamepadChar = pControlService->createCharacteristic(
        GAMEPAD_COMMAND_CHAR_UUID,
        BLECharacteristic::PROPERTY_WRITE_NR  // write_without_response
    );
    pGamepadChar->setCallbacks(new GamepadCommandCallbacks(*this));

    pControlModeChar = pControlService->createCharacteristic(
        CONTROL_MODE_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE
    );
    pControlModeChar->setCallbacks(new ControlModeCallbacks(*this));
    pControlModeChar->setValue(controlMode.c_str());

    pControlService->start();

    // ========== Mobot Configuration Service ==========
    pConfigService = pServer->createService(MOBOT_CONFIG_SERVICE_UUID);

    pMobotNameChar = pConfigService->createCharacteristic(
        MOBOT_NAME_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE
    );
    pMobotNameChar->setCallbacks(new MobotNameCallbacks(*this));
    pMobotNameChar->setValue(advertisementName.c_str());

    pMotorConfigChar = pConfigService->createCharacteristic(
        MOTOR_CONFIG_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_WRITE
    );
    pMotorConfigChar->setCallbacks(new MotorConfigCallbacks(*this));
    pMotorConfigChar->setValue(motorConfig.c_str());

    pConfigService->start();

    // ========== Mobot Telemetry Service ==========
    pTelemetryService = pServer->createService(MOBOT_TELEMETRY_SERVICE_UUID);

    pBatteryLevelChar = pTelemetryService->createCharacteristic(
        BATTERY_LEVEL_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    pBatteryLevelChar->addDescriptor(new BLE2902());
    pBatteryLevelChar->setValue(&batteryLevel, 1);

    pTelemetryService->start();

    // ========== Mobot Notification Service ==========
    pNotificationService = pServer->createService(MOBOT_NOTIFICATION_SERVICE_UUID);

    pEventNotificationChar = pNotificationService->createCharacteristic(
        EVENT_NOTIFICATIONS_CHAR_UUID,
        BLECharacteristic::PROPERTY_NOTIFY
    );
    pEventNotificationChar->addDescriptor(new BLE2902());

    pNotificationService->start();

    // ========== Start Advertising ==========
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(DEVICE_INFO_SERVICE_UUID);
    pAdvertising->addServiceUUID(MOBOT_CONTROL_SERVICE_UUID);
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06);
    pAdvertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    bleOn = true;

    Serial.println("BLE GATT Server initialized with all services");
    return ESP_OK;
}

void CustomBLEController::setAdvertisementName(const String& name) {
    advertisementName = name;
    preferences.putString("device_name", advertisementName);
    if (pMobotNameChar) {
        pMobotNameChar->setValue(advertisementName.c_str());
    }
    Serial.print("Device name updated: ");
    Serial.println(advertisementName);
}

void CustomBLEController::setControlMode(const String& mode) {
    controlMode = mode;
    preferences.putString("control_mode", controlMode);
    if (pControlModeChar) {
        pControlModeChar->setValue(controlMode.c_str());
    }
    Serial.print("Control mode updated: ");
    Serial.println(controlMode);
}

void CustomBLEController::setBatteryLevel(uint8_t level) {
    batteryLevel = level;
    if (pBatteryLevelChar) {
        pBatteryLevelChar->setValue(&batteryLevel, 1);
    }
}

String CustomBLEController::getLastReceivedData() const {
    return lastReceivedData;
}

String CustomBLEController::getDirection() const {
    return direction;
}

String CustomBLEController::getMotorConfig() const {
    return preferences.getString("motor_config", "LR;0;0");
}

String CustomBLEController::getControlMode() const {
    return controlMode;
}

String CustomBLEController::getAstate() const {
    return Astate;
}

String CustomBLEController::getBstate() const {
    return Bstate;
}

String CustomBLEController::getXstate() const {
    return Xstate;
}

String CustomBLEController::getYstate() const {
    return Ystate;
}

bool CustomBLEController::isBLEOn() const {
    return bleOn;
}

bool CustomBLEController::isClientConnected() const {
    return clientConnected;
}

void CustomBLEController::MyServerCallbacks::onConnect(BLEServer* pServer) {
    BLEDevice::stopAdvertising();
    controller.clientConnected = true;
    controller.notifyEvent("CONNECTED");
    Serial.println("Client connected");
}

void CustomBLEController::MyServerCallbacks::onDisconnect(BLEServer* pServer) {
    BLEDevice::startAdvertising();
    controller.clientConnected = false;
    Serial.println("Client disconnected, advertising restarted");
}

// ========== Gamepad Command Callbacks ==========
void CustomBLEController::GamepadCommandCallbacks::onWrite(BLECharacteristic *pCharacteristic) {
    std::string value = pCharacteristic->getValue();
    if (value.length() > 0) {
        controller.parseGamepadCommand((const uint8_t*)value.data(), value.length());
    }
}

// ========== Control Mode Callbacks ==========
void CustomBLEController::ControlModeCallbacks::onWrite(BLECharacteristic *pCharacteristic) {
    String newMode = pCharacteristic->getValue().c_str();
    controller.setControlMode(newMode);
}

void CustomBLEController::ControlModeCallbacks::onRead(BLECharacteristic *pCharacteristic) {
    pCharacteristic->setValue(controller.controlMode.c_str());
}

// ========== Mobot Name Callbacks ==========
void CustomBLEController::MobotNameCallbacks::onWrite(BLECharacteristic *pCharacteristic) {
    String newName = pCharacteristic->getValue().c_str();
    controller.setAdvertisementName(newName);
}

void CustomBLEController::MobotNameCallbacks::onRead(BLECharacteristic *pCharacteristic) {
    pCharacteristic->setValue(controller.advertisementName.c_str());
}

// ========== Motor Config Callbacks ==========
void CustomBLEController::MotorConfigCallbacks::onWrite(BLECharacteristic *pCharacteristic) {
    String newConfig = pCharacteristic->getValue().c_str();
    controller.motorConfig = newConfig;
    controller.preferences.putString("motor_config", controller.motorConfig);
    motorConfigChanged = true;
    Serial.print("Motor configuration updated: ");
    Serial.println(controller.motorConfig);
}

void CustomBLEController::MotorConfigCallbacks::onRead(BLECharacteristic *pCharacteristic) {
    pCharacteristic->setValue(controller.motorConfig.c_str());
}

// Parse binary gamepad command packet
// Byte 0 (Buttons): Bit7=Y, Bit6=X, Bit5=B, Bit4=A, Bit3=Up, Bit2=Down, Bit1=Left, Bit0=Right
// Byte 1 (X): -128 to 127 (0x00 in digital mode)
// Byte 2 (Y): -128 to 127 (0x00 in digital mode)
void CustomBLEController::parseGamepadCommand(const uint8_t* data, size_t length) {
    if (length < 3) {
        Serial.println("Invalid gamepad command length");
        return;
    }

    uint8_t buttons = data[0];            // Button bitmask
    int8_t joystickX = (int8_t)data[1];   // -128 to 127
    int8_t joystickY = (int8_t)data[2];   // -128 to 127

    // Convert joystick to direction string (for backward compatibility)
    char dirBuffer[16];
    snprintf(dirBuffer, sizeof(dirBuffer), "%d;%d", joystickX, joystickY);
    direction = String(dirBuffer);

    // Parse button states from bitmask
    // Bit 4 = A, Bit 5 = B, Bit 6 = X, Bit 7 = Y
    Astate = (buttons & 0x10) ? "1" : "0";  // Bit 4
    Bstate = (buttons & 0x20) ? "1" : "0";  // Bit 5
    Xstate = (buttons & 0x40) ? "1" : "0";  // Bit 6
    Ystate = (buttons & 0x80) ? "1" : "0";  // Bit 7

    // D-pad (bits 0-3) - available for digital mode
    bool dpadRight = (buttons & 0x01);  // Bit 0
    bool dpadLeft  = (buttons & 0x02);  // Bit 1
    bool dpadDown  = (buttons & 0x04);  // Bit 2
    bool dpadUp    = (buttons & 0x08);  // Bit 3

    // If in digital mode (joystick values are 0), use D-pad for direction
    if (joystickX == 0 && joystickY == 0) {
        int8_t digitalX = 0;
        int8_t digitalY = 0;
        
        if (dpadRight) digitalX = 127;
        if (dpadLeft)  digitalX = -128;
        if (dpadUp)    digitalY = 127;
        if (dpadDown)  digitalY = -128;
        
        snprintf(dirBuffer, sizeof(dirBuffer), "%d;%d", digitalX, digitalY);
        direction = String(dirBuffer);
    }

    // Store raw data for debugging
    char rawBuffer[32];
    snprintf(rawBuffer, sizeof(rawBuffer), "B:0x%02X X:%d Y:%d", buttons, joystickX, joystickY);
    lastReceivedData = String(rawBuffer);
}

bool CustomBLEController::hasMotorConfigChanged() {
    if (motorConfigChanged) {
        motorConfigChanged = false;
        return true;
    }
    return false;
}

void CustomBLEController::notifyEvent(const String& event) {
    if (pEventNotificationChar && clientConnected) {
        pEventNotificationChar->setValue(event.c_str());
        pEventNotificationChar->notify();
        Serial.print("Event notification sent: ");
        Serial.println(event);
    }
}

void CustomBLEController::notifyBatteryLevel(uint8_t level) {
    setBatteryLevel(level);
    if (pBatteryLevelChar && clientConnected) {
        pBatteryLevelChar->notify();
        Serial.print("Battery level notification: ");
        Serial.println(level);
    }
}

