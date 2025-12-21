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
      notificationsEnabled(false),
      batteryLevel(100),
      controlMode(CONTROL_MODE_MANUAL),
      controlModeChanged(false),
      pServer(nullptr),
      pDeviceInfoService(nullptr),
      pControlService(nullptr),
      pConfigService(nullptr),
      pTelemetryService(nullptr),
      pNotificationService(nullptr),
      pEventNotificationChar(nullptr),
      pBatteryLevelChar(nullptr),
      pControlModeChar(nullptr),
      pMotorConfigChar(nullptr),
      pMobotNameChar(nullptr),
      pIRLineSensorsChar(nullptr),
      pUltrasonicDistanceChar(nullptr),
      pColorSensorChar(nullptr) {
    // Initialize motor config with defaults
    motorConfig.maxSpeed = 255;
    motorConfig.directions = 0;
    
    // Initialize sensor data with defaults
    irLineSensorData.sensors = 0;
    ultrasonicData.distanceCm = ULTRASONIC_OUT_OF_RANGE;
    colorSensorData = {0, 0, 0, 0};
}

esp_err_t CustomBLEController::initBLE() {
    preferences.begin("mobot", false);
    controlMode = preferences.getUChar("control_mode", CONTROL_MODE_MANUAL);
    
    // Load motor config from NVS (2 bytes: speed, directions)
    motorConfig.maxSpeed = preferences.getUChar("motor_speed", 255);
    motorConfig.directions = preferences.getUChar("motor_dir", 0);
    
    advertisementName = preferences.getString("device_name", advertisementName);

    // Initialize BLE
    BLEDevice::init(advertisementName.c_str());

    // Create BLE Server (store in member variable)
    pServer = BLEDevice::createServer();
    pServer->setCallbacks(new MyServerCallbacks(*this));

    // ========== Device Information Service (Standard) ==========
    pDeviceInfoService = pServer->createService(DEVICE_INFO_SERVICE_UUID);

    BLECharacteristic *pManufacturerChar = pDeviceInfoService->createCharacteristic(
        MANUFACTURER_NAME_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ
    );
    pManufacturerChar->setValue(MANUFACTURER_NAME);

    BLECharacteristic *pModelNumberChar = pDeviceInfoService->createCharacteristic(
        MODEL_NUMBER_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ
    );
    pModelNumberChar->setValue(MODEL_NUMBER);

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
    // Set initial value as 2 bytes [directions, speed]
    uint8_t configData[2] = { motorConfig.directions, motorConfig.maxSpeed };
    pMotorConfigChar->setValue(configData, 2);

    pConfigService->start();

    // ========== Mobot Telemetry Service ==========
    pTelemetryService = pServer->createService(BLEUUID(MOBOT_TELEMETRY_SERVICE_UUID), 20);

    pBatteryLevelChar = pTelemetryService->createCharacteristic(
        BATTERY_LEVEL_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    pBatteryLevelChar->addDescriptor(new BLE2902());
    pBatteryLevelChar->setValue(&batteryLevel, 1);

    // IR Line Sensors Characteristic (1 byte: 5 bits, one per sensor)
    pIRLineSensorsChar = pTelemetryService->createCharacteristic(
        IR_LINE_SENSORS_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    pIRLineSensorsChar->addDescriptor(new BLE2902());
    pIRLineSensorsChar->setValue(&irLineSensorData.sensors, 1);

    // Ultrasonic Distance Characteristic (2 bytes: uint16_t cm, little-endian)
    pUltrasonicDistanceChar = pTelemetryService->createCharacteristic(
        ULTRASONIC_DISTANCE_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    pUltrasonicDistanceChar->addDescriptor(new BLE2902());
    uint8_t ultrasonicBytes[2] = { 
        (uint8_t)(ultrasonicData.distanceCm & 0xFF), 
        (uint8_t)((ultrasonicData.distanceCm >> 8) & 0xFF) 
    };
    pUltrasonicDistanceChar->setValue(ultrasonicBytes, 2);

    // Color Sensor Characteristic (4 bytes: R, G, B, intensity)
    pColorSensorChar = pTelemetryService->createCharacteristic(
        COLOR_SENSOR_CHAR_UUID,
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    pColorSensorChar->addDescriptor(new BLE2902());
    uint8_t colorBytes[4] = { 
        colorSensorData.red, colorSensorData.green, 
        colorSensorData.blue, colorSensorData.intensity 
    };
    pColorSensorChar->setValue(colorBytes, 4);

    pTelemetryService->start();

    // ========== Mobot Notification Service ==========
    pNotificationService = pServer->createService(MOBOT_NOTIFICATION_SERVICE_UUID);

    pEventNotificationChar = pNotificationService->createCharacteristic(
        EVENT_NOTIFICATIONS_CHAR_UUID,
        BLECharacteristic::PROPERTY_NOTIFY
    );

    // Add descriptor with callback to detect when client subscribes
    BLE2902 *pDescriptor = new BLE2902();
    pDescriptor->setCallbacks(new EventNotificationDescriptorCallbacks(*this));
    pEventNotificationChar->addDescriptor(pDescriptor);

    pNotificationService->start();

    // ========== Start Advertising ==========
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    
    // Add service UUID to advertising
    pAdvertising->addServiceUUID(MOBOT_CONTROL_SERVICE_UUID);
    
    // Configure Manufacturer Specific Data
    // Format: [Company ID (2 bytes LE)] [Device Type (1 byte)] [Firmware Version (1 byte)]
    // Company ID: 0x0F63 -> bytes: 0x63, 0x0F (Little Endian)
    // Device Type: 0x01 (Mobot)
    // Firmware Version: parsed from FIRMWARE_REVISION "1.0.0" -> 0x10 (v1.0)
    uint8_t firmwareVersionByte = 0x10;  // v1.0 encoded as 0x10 (high nibble=major, low nibble=minor)
    
    // Build manufacturer data: [Company ID LE][Device Type][Firmware Version]
    std::string manufacturerData;
    manufacturerData += (char)(COMPANY_ID & 0xFF);         // Company ID low byte
    manufacturerData += (char)((COMPANY_ID >> 8) & 0xFF);  // Company ID high byte
    manufacturerData += (char)DEVICE_TYPE_MOBOT;           // Device type
    manufacturerData += (char)firmwareVersionByte;         // Firmware version
    
    // Create advertisement data
    BLEAdvertisementData advData;
    advData.setFlags(ESP_BLE_ADV_FLAG_GEN_DISC | ESP_BLE_ADV_FLAG_BREDR_NOT_SPT);
    advData.setManufacturerData(manufacturerData);
    advData.setName(advertisementName.c_str());
    
    pAdvertising->setAdvertisementData(advData);
    
    // Configure scan response (additional data if needed)
    BLEAdvertisementData scanResponseData;
    scanResponseData.setCompleteServices(BLEUUID(MOBOT_CONTROL_SERVICE_UUID));
    pAdvertising->setScanResponseData(scanResponseData);
    
    // Set advertising parameters
    pAdvertising->setAdvertisementType(ADV_TYPE_IND);  // Connectable undirected (ADV_IND)
    pAdvertising->setMinInterval(ADV_INTERVAL_MIN);    // 100ms
    pAdvertising->setMaxInterval(ADV_INTERVAL_MAX);    // 100ms
    pAdvertising->setMinPreferred(0x06);  // Connection interval min (7.5ms)
    pAdvertising->setMaxPreferred(0x12);  // Connection interval max (22.5ms)
    
    BLEDevice::startAdvertising();

    bleOn = true;
    Serial.println("BLE initialized with all services");
    Serial.printf("Advertising: Company ID=0x%04X, Device Type=0x%02X, FW=0x%02X\n",
                  COMPANY_ID, DEVICE_TYPE_MOBOT, firmwareVersionByte);
    Serial.printf("Control mode: %d (%s)\n", controlMode, modeToString(controlMode));
    Serial.printf("Motor config: speed=%d, dir=0x%02X (R:%s L:%s)\n", 
                  motorConfig.maxSpeed,
                  motorConfig.directions,
                  motorConfig.isRightInverted() ? "INV" : "NRM",
                  motorConfig.isLeftInverted() ? "INV" : "NRM");

    return ESP_OK;
}

void CustomBLEController::setAdvertisementName(const String& name) {
    advertisementName = name;
    preferences.putString("device_name", advertisementName);
    if (pMobotNameChar) {
        pMobotNameChar->setValue(advertisementName.c_str());
    }
}

void CustomBLEController::setControlMode(uint8_t mode) {
    if (mode >= CONTROL_MODE_MAX) {
        Serial.printf("Invalid control mode: %d\n", mode);
        return;
    }
    controlMode = mode;
    controlModeChanged = true;
    preferences.putUChar("control_mode", controlMode);
    if (pControlModeChar) {
        pControlModeChar->setValue(&controlMode, 1);
    }
    Serial.printf("Control mode set to: %s\n", modeToString(controlMode));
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

MotorConfig CustomBLEController::getMotorConfig() const {
    return motorConfig;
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

bool CustomBLEController::isNotificationsEnabled() const {
    return notificationsEnabled;
}

void CustomBLEController::MyServerCallbacks::onConnect(BLEServer* pServer) {
    BLEDevice::stopAdvertising();
    controller.clientConnected = true;
    controller.notificationsEnabled = false;  // Reset until client subscribes
    Serial.println("Client connected");
}

void CustomBLEController::MyServerCallbacks::onDisconnect(BLEServer* pServer) {
    BLEDevice::startAdvertising();
    controller.clientConnected = false;
    controller.notificationsEnabled = false;
    Serial.println("Client disconnected, advertising restarted");
}

// ========== Descriptor Callback - Detect when client subscribes ==========
void CustomBLEController::EventNotificationDescriptorCallbacks::onWrite(BLEDescriptor* pDescriptor) {
    uint8_t* data = pDescriptor->getValue();
    size_t len = pDescriptor->getLength();
    
    if (len >= 2) {
        uint16_t value = data[0] | (data[1] << 8);
        if (value == 0x0001) {
            // Client enabled notifications
            controller.notificationsEnabled = true;
            Serial.println("[BLE] Client subscribed to notifications");
            
            // Now send the current state
            delay(50);  // Small delay to ensure ready
            controller.sendCurrentState();
        } else if (value == 0x0000) {
            // Client disabled notifications
            controller.notificationsEnabled = false;
            Serial.println("[BLE] Client unsubscribed from notifications");
        }
    }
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
            // Save the new mode to NVS first
            controller.controlMode = newMode;
            controller.preferences.putUChar("control_mode", controller.controlMode);
            Serial.printf("Control mode received: %d (%s)\n", newMode, CustomBLEController::modeToString(newMode));
            
            // Notify that mode is changing (restart required)
            controller.notifyModeChanging(true);  // Sends EVENT_MODE_CHANGING_RESTART (35)
            
            // Small delay to ensure notification is sent before disconnect
            delay(100);
            
            // Explicitly disconnect client before restart
            controller.disconnectClient();
            
            // Stop BLE advertising
            BLEDevice::stopAdvertising();
            
            // Restart the ESP32
            Serial.println("Restarting ESP32 for mode change...");
            ESP.restart();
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
    std::string value = pCharacteristic->getValue();
    
    if (value.length() < 1) {
        Serial.println("Invalid motor config: expected at least 1 byte");
        controller.notifyError(ERROR_INVALID_CONFIG);
        return;
    }
    
    // Parse motor config
    // Byte 0: directions (bit0 = right inverted, bit1 = left inverted)
    // Byte 1 (optional): max speed (0-255) - if not provided, keep existing speed
    uint8_t newDirections = (uint8_t)value[0];
    
    // Only use bits 0 and 1 for directions
    newDirections &= (MOTOR_DIR_RIGHT_BIT | MOTOR_DIR_LEFT_BIT);
    controller.motorConfig.directions = newDirections;
    
    // Only update speed if second byte is provided
    if (value.length() >= 2) {
        controller.motorConfig.maxSpeed = (uint8_t)value[1];
    }
    
    // Save to NVS
    controller.preferences.putUChar("motor_dir", controller.motorConfig.directions);
    controller.preferences.putUChar("motor_speed", controller.motorConfig.maxSpeed);
    
    motorConfigChanged = true;
    
    Serial.printf("Motor config updated: dir=0x%02X (R:%s L:%s), speed=%d\n",
                  controller.motorConfig.directions,
                  controller.motorConfig.isRightInverted() ? "INV" : "NRM",
                  controller.motorConfig.isLeftInverted() ? "INV" : "NRM",
                  controller.motorConfig.maxSpeed);
    
    // Notify config updated
    controller.notifyEvent(EVENT_CONFIG_UPDATED, CONFIG_MOTOR);
}

void CustomBLEController::MotorConfigCallbacks::onRead(BLECharacteristic *pCharacteristic) {
    uint8_t configData[2] = { controller.motorConfig.directions, controller.motorConfig.maxSpeed };
    pCharacteristic->setValue(configData, 2);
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
    if (pEventNotificationChar && clientConnected && notificationsEnabled) {
        uint8_t data[1] = { (uint8_t)eventType };
        pEventNotificationChar->setValue(data, 1);
        pEventNotificationChar->notify();
        Serial.printf("[EVENT] Sent: %d (%s)\n", eventType, eventToString(eventType));
    }
}

// Send event with single byte payload
void CustomBLEController::notifyEvent(EventType eventType, uint8_t payload) {
    if (pEventNotificationChar && clientConnected && notificationsEnabled) {
        uint8_t data[2] = { (uint8_t)eventType, payload };
        pEventNotificationChar->setValue(data, 2);
        pEventNotificationChar->notify();
        Serial.printf("[EVENT] Sent: %d (%s), payload: 0x%02X\n", 
                      eventType, eventToString(eventType), payload);
    }
}

// Send event with multi-byte payload
void CustomBLEController::notifyEvent(EventType eventType, const uint8_t* payload, size_t length) {
    if (pEventNotificationChar && clientConnected && notificationsEnabled) {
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
    }
}

// Send current state to client (call after client subscribes to notifications)
void CustomBLEController::sendCurrentState() {
    if (clientConnected && notificationsEnabled) {
        notifyEvent(EVENT_CONNECTED);
        delay(20);  // Small delay between notifications
        notifyModeChanged(controlMode);
        Serial.printf("[STATE] Sent current state: connected, mode=%d (%s)\n", 
                      controlMode, modeToString(controlMode));
    }
}

// Disconnect current client
void CustomBLEController::disconnectClient() {
    if (clientConnected && pServer != nullptr) {
        uint16_t connId = pServer->getConnId();
        if (connId != 0xFFFF) {
            Serial.printf("[BLE] Disconnecting client (connId: %d)...\n", connId);
            pServer->disconnect(connId);
            delay(50);  // Small delay to allow disconnect to complete
        }
        clientConnected = false;
        notificationsEnabled = false;
    }
}

// ========== IR Line Sensors Methods ==========
void CustomBLEController::setIRLineSensors(uint8_t rawValue) {
    irLineSensorData.setRaw(rawValue);
    if (pIRLineSensorsChar) {
        pIRLineSensorsChar->setValue(&irLineSensorData.sensors, 1);
    }
}

void CustomBLEController::setIRLineSensors(bool s0, bool s1, bool s2, bool s3, bool s4) {
    irLineSensorData.setAll(s0, s1, s2, s3, s4);
    if (pIRLineSensorsChar) {
        pIRLineSensorsChar->setValue(&irLineSensorData.sensors, 1);
    }
}

IRLineSensorData CustomBLEController::getIRLineSensors() const {
    return irLineSensorData;
}

void CustomBLEController::notifyIRLineSensors() {
    if (pIRLineSensorsChar && clientConnected) {
        pIRLineSensorsChar->setValue(&irLineSensorData.sensors, 1);
        pIRLineSensorsChar->notify();
    }
}

// ========== Ultrasonic Distance Methods ==========
void CustomBLEController::setUltrasonicDistance(uint16_t distanceCm) {
    ultrasonicData.distanceCm = distanceCm;
    if (pUltrasonicDistanceChar) {
        uint8_t bytes[2] = { 
            (uint8_t)(distanceCm & 0xFF), 
            (uint8_t)((distanceCm >> 8) & 0xFF) 
        };
        pUltrasonicDistanceChar->setValue(bytes, 2);
    }
}

UltrasonicData CustomBLEController::getUltrasonicDistance() const {
    return ultrasonicData;
}

void CustomBLEController::notifyUltrasonicDistance() {
    if (pUltrasonicDistanceChar && clientConnected) {
        uint8_t bytes[2] = { 
            (uint8_t)(ultrasonicData.distanceCm & 0xFF), 
            (uint8_t)((ultrasonicData.distanceCm >> 8) & 0xFF) 
        };
        pUltrasonicDistanceChar->setValue(bytes, 2);
        pUltrasonicDistanceChar->notify();
    }
}

// ========== Color Sensor Methods ==========
void CustomBLEController::setColorSensor(const ColorSensorData& data) {
    colorSensorData = data;
    if (pColorSensorChar) {
        uint8_t bytes[4] = { data.red, data.green, data.blue, data.intensity };
        pColorSensorChar->setValue(bytes, 4);
    }
}

void CustomBLEController::setColorSensor(uint8_t r, uint8_t g, uint8_t b, uint8_t intensity) {
    colorSensorData.setAll(r, g, b, intensity);
    if (pColorSensorChar) {
        uint8_t bytes[4] = { r, g, b, intensity };
        pColorSensorChar->setValue(bytes, 4);
    }
}

ColorSensorData CustomBLEController::getColorSensor() const {
    return colorSensorData;
}

void CustomBLEController::notifyColorSensor() {
    if (pColorSensorChar && clientConnected) {
        uint8_t bytes[4] = { 
            colorSensorData.red, colorSensorData.green, 
            colorSensorData.blue, colorSensorData.intensity 
        };
        pColorSensorChar->setValue(bytes, 4);
        pColorSensorChar->notify();
    }
}

