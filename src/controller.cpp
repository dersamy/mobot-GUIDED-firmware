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
      controlMode(CONTROL_MODE_MANUAL),
      controlModeChanged(false),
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
    controlMode = preferences.getUChar("control_mode", CONTROL_MODE_MANUAL);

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
    pControlModeChar->setValue(&controlMode, 1);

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
    Serial.printf("Control mode: %d (%s)\n", controlMode, modeToString(controlMode));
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

void CustomBLEController::setControlMode(uint8_t mode) {
    if (mode >= CONTROL_MODE_MAX) {
        Serial.printf("Invalid control mode: %d\n", mode);
        notifyError(ERROR_INVALID_MODE);
        return;
    }
    controlMode = mode;
    preferences.putUChar("control_mode", controlMode);
    if (pControlModeChar) {
        pControlModeChar->setValue(&controlMode, 1);
    }
    Serial.printf("Control mode updated: %d (%s)\n", controlMode, modeToString(controlMode));
}

void CustomBLEController::setBatteryLevel(uint8_t level) {
    batteryLevel = level;
    if (pBatteryLevelChar) {
        pBatteryLevelChar->setValue(&batteryLevel, 1);
    }
}

const char* CustomBLEController::modeToString(uint8_t mode) {
    switch (mode) {
        case CONTROL_MODE_MANUAL:      return "manual";
        case CONTROL_MODE_FOLLOWER:    return "follower";
        case CONTROL_MODE_LINE_FOLLOW: return "line_follow";
        case CONTROL_MODE_AUTONOMOUS:  return "autonomous";
        default:                       return "unknown";
    }
}

const char* CustomBLEController::eventToString(EventType event) {
    switch (event) {
        case EVENT_MODE_CHANGED:          return "MODE_CHANGED";
        case EVENT_MODE_CHANGING:         return "MODE_CHANGING";
        case EVENT_MODE_CHANGING_RESTART: return "MODE_CHANGING_RESTART";
        case EVENT_CONNECTED:             return "CONNECTED";
        case EVENT_DISCONNECTED:          return "DISCONNECTED";
        case EVENT_CONFIG_UPDATED:        return "CONFIG_UPDATED";
        case EVENT_LOW_BATTERY:           return "LOW_BATTERY";
        case EVENT_ERROR:                 return "ERROR";
        default:                          return "UNKNOWN";
    }
}

const char* CustomBLEController::errorToString(ErrorCode error) {
    switch (error) {
        case ERROR_NONE:                  return "NONE";
        case ERROR_INVALID_MODE:          return "INVALID_MODE";
        case ERROR_INVALID_CONFIG:        return "INVALID_CONFIG";
        case ERROR_MOTOR_FAULT:           return "MOTOR_FAULT";
        case ERROR_SENSOR_FAULT:          return "SENSOR_FAULT";
        case ERROR_BLE_FAULT:             return "BLE_FAULT";
        case ERROR_MEMORY_FULL:           return "MEMORY_FULL";
        case ERROR_TIMEOUT:               return "TIMEOUT";
        case ERROR_NOT_READY:             return "NOT_READY";
        case ERROR_CALIBRATION_REQUIRED:  return "CALIBRATION_REQUIRED";
        case ERROR_UNKNOWN:               return "UNKNOWN";
        default:                          return "UNDEFINED";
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

uint8_t CustomBLEController::getControlMode() const {
    return controlMode;
}

bool CustomBLEController::hasControlModeChanged() {
    if (controlModeChanged) {
        controlModeChanged = false;
        return true;
    }
    return false;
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
    controller.notifyEvent(EVENT_CONNECTED);
    Serial.println("Client connected");
}

void CustomBLEController::MyServerCallbacks::onDisconnect(BLEServer* pServer) {
    BLEDevice::startAdvertising();
    controller.clientConnected = false;
    // Note: Can't notify disconnect since client is gone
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
    std::string value = pCharacteristic->getValue();
    if (value.length() >= 1) {
        uint8_t newMode = (uint8_t)value[0];
        if (newMode < CONTROL_MODE_MAX) {
            // Notify that mode is changing (no restart needed for now)
            controller.notifyModeChanging(false);
            
            controller.controlMode = newMode;
            controller.controlModeChanged = true;
            controller.preferences.putUChar("control_mode", controller.controlMode);
            Serial.printf("Control mode received: %d (%s)\n", newMode, CustomBLEController::modeToString(newMode));
        } else {
            Serial.printf("Invalid control mode received: %d\n", newMode);
            controller.notifyError(ERROR_INVALID_MODE);
        }
    }
}

void CustomBLEController::ControlModeCallbacks::onRead(BLECharacteristic *pCharacteristic) {
    pCharacteristic->setValue(&controller.controlMode, 1);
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
    
    // Notify config updated
    controller.notifyEvent(EVENT_CONFIG_UPDATED, CONFIG_MOTOR);
}

void CustomBLEController::MotorConfigCallbacks::onRead(BLECharacteristic *pCharacteristic) {
    pCharacteristic->setValue(controller.motorConfig.c_str());
}

// Parse binary gamepad command packet
void CustomBLEController::parseGamepadCommand(const uint8_t* data, size_t length) {
    if (length < 3) {
        Serial.println("Invalid gamepad command length");
        return;
    }

    uint8_t buttons = data[0];
    int8_t joystickX = (int8_t)data[1];
    int8_t joystickY = (int8_t)data[2];

    char dirBuffer[16];
    snprintf(dirBuffer, sizeof(dirBuffer), "%d;%d", joystickX, joystickY);
    direction = String(dirBuffer);

    Astate = (buttons & 0x10) ? "1" : "0";
    Bstate = (buttons & 0x20) ? "1" : "0";
    Xstate = (buttons & 0x40) ? "1" : "0";
    Ystate = (buttons & 0x80) ? "1" : "0";

    bool dpadRight = (buttons & 0x01);
    bool dpadLeft  = (buttons & 0x02);
    bool dpadDown  = (buttons & 0x04);
    bool dpadUp    = (buttons & 0x08);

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

// ========== Event Notification Methods ==========

// Send event with no payload
void CustomBLEController::notifyEvent(EventType eventType) {
    if (pEventNotificationChar && clientConnected) {
        uint8_t data[1] = { (uint8_t)eventType };
        pEventNotificationChar->setValue(data, 1);
        pEventNotificationChar->notify();
        Serial.printf("[EVENT] Sent: %d (%s)\n", eventType, eventToString(eventType));
    }
}

// Send event with single byte payload
void CustomBLEController::notifyEvent(EventType eventType, uint8_t payload) {
    if (pEventNotificationChar && clientConnected) {
        uint8_t data[2] = { (uint8_t)eventType, payload };
        pEventNotificationChar->setValue(data, 2);
        pEventNotificationChar->notify();
        Serial.printf("[EVENT] Sent: %d (%s), payload: 0x%02X\n", 
                      eventType, eventToString(eventType), payload);
    }
}

// Send event with multi-byte payload
void CustomBLEController::notifyEvent(EventType eventType, const uint8_t* payload, size_t length) {
    if (pEventNotificationChar && clientConnected) {
        uint8_t data[20];  // Max 20 bytes for BLE
        data[0] = (uint8_t)eventType;
        size_t copyLen = (length > 19) ? 19 : length;
        memcpy(&data[1], payload, copyLen);
        pEventNotificationChar->setValue(data, 1 + copyLen);
        pEventNotificationChar->notify();
        Serial.printf("[EVENT] Sent: %d (%s), payload length: %d\n", 
                      eventType, eventToString(eventType), copyLen);
    }
}

// Convenience: Send error notification
void CustomBLEController::notifyError(ErrorCode errorCode) {
    notifyEvent(EVENT_ERROR, (uint8_t)errorCode);
    Serial.printf("[ERROR] Notified: %d (%s)\n", errorCode, errorToString(errorCode));
}

// Convenience: Send mode changed notification
void CustomBLEController::notifyModeChanged(uint8_t newMode) {
    notifyEvent(EVENT_MODE_CHANGED, newMode);
}

// Convenience: Send mode changing notification
void CustomBLEController::notifyModeChanging(bool requiresRestart) {
    if (requiresRestart) {
        notifyEvent(EVENT_MODE_CHANGING_RESTART);
    } else {
        notifyEvent(EVENT_MODE_CHANGING);
    }
}

// Send battery level notification
void CustomBLEController::notifyBatteryLevel(uint8_t level) {
    setBatteryLevel(level);
    if (pBatteryLevelChar && clientConnected) {
        pBatteryLevelChar->notify();
        Serial.printf("Battery level notification: %d%%\n", level);
        
        // Also send low battery event if below threshold
        if (level <= 20) {
            notifyEvent(EVENT_LOW_BATTERY, level);
        }
    }
}

