#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Arduino.h>
#include <Preferences.h>

// ========== Service UUIDs ==========
#define DEVICE_INFO_SERVICE_UUID        "0000180A-0000-1000-8000-00805F9B34FB"
#define MOBOT_CONTROL_SERVICE_UUID      "65f9d146-d50c-11f0-8ded-1fe6a9688a75"
#define MOBOT_CONFIG_SERVICE_UUID       "74663f30-d50c-11f0-947d-9fa03434533e"
#define MOBOT_TELEMETRY_SERVICE_UUID    "a3a4a660-d50c-11f0-995f-93d5b29d76d4"
#define MOBOT_NOTIFICATION_SERVICE_UUID "f0eaeba2-d528-11f0-9116-036e09a7adc9"

// ========== Device Info Characteristic UUIDs ==========
#define MANUFACTURER_NAME_CHAR_UUID     "00002A29-0000-1000-8000-00805F9B34FB"
#define MODEL_NUMBER_CHAR_UUID          "00002A24-0000-1000-8000-00805F9B34FB"
#define SERIAL_NUMBER_CHAR_UUID         "00002A25-0000-1000-8000-00805F9B34FB"
#define FIRMWARE_REVISION_CHAR_UUID     "00002A26-0000-1000-8000-00805F9B34FB"

// ========== Mobot Control Characteristic UUIDs ==========
#define GAMEPAD_COMMAND_CHAR_UUID       "6a535230-d50c-11f0-8aa6-6792ba9e3ea1"
#define CONTROL_MODE_CHAR_UUID          "6fa95ae0-d50c-11f0-9610-fbdb652f0ce2"

// ========== Mobot Configuration Characteristic UUIDs ==========
#define MOBOT_NAME_CHAR_UUID            "78d552ea-d50c-11f0-907b-1f20946bd7be"
#define MOTOR_CONFIG_CHAR_UUID          "7cf4052e-d50c-11f0-a29b-770cce794b36"

// ========== Mobot Telemetry Characteristic UUIDs ==========
#define BATTERY_LEVEL_CHAR_UUID         "af797b50-d50c-11f0-91aa-e7c0fe4acc23"

// ========== Mobot Notification Characteristic UUIDs ==========
#define EVENT_NOTIFICATIONS_CHAR_UUID   "f618d63e-d528-11f0-8f75-cb894a52d3f3"

// ========== Device Info Constants ==========
#define MANUFACTURER_NAME   "Techmo"
#define MODEL_NUMBER        "Mobot-GUIDED"
#define SERIAL_NUMBER       "001"
#define FIRMWARE_REVISION   "1.0.0"

// ========== Control Mode Enum ==========
enum ControlModeValue : uint8_t {
    CONTROL_MODE_MANUAL = 0,
    CONTROL_MODE_FOLLOWER = 1,
    CONTROL_MODE_LINE_FOLLOW = 2,
    CONTROL_MODE_AUTONOMOUS = 3,
    CONTROL_MODE_MAX  // Keep last for validation
};

// ========== Event Types ==========
enum EventType : uint8_t {
    EVENT_MODE_CHANGED = 1,           // Mode changed successfully, payload: new mode
    EVENT_MODE_CHANGING = 34,         // Mode changing (no restart needed), no payload
    EVENT_MODE_CHANGING_RESTART = 35, // Mode changing (restart needed), no payload
    EVENT_CONNECTED = 2,              // Client connected, no payload
    EVENT_DISCONNECTED = 3,           // Client disconnected, no payload
    EVENT_CONFIG_UPDATED = 4,         // Configuration updated, payload: config type
    EVENT_LOW_BATTERY = 5,            // Low battery warning, payload: battery level
    EVENT_ERROR = 255                 // Error occurred, payload: error code
};

// ========== Error Codes ==========
enum ErrorCode : uint8_t {
    ERROR_NONE = 0,
    ERROR_INVALID_MODE = 1,           // Invalid control mode requested
    ERROR_INVALID_CONFIG = 2,         // Invalid configuration data
    ERROR_MOTOR_FAULT = 3,            // Motor driver fault detected
    ERROR_SENSOR_FAULT = 4,           // Sensor read failure
    ERROR_BLE_FAULT = 5,              // BLE communication error
    ERROR_MEMORY_FULL = 6,            // NVS/memory full
    ERROR_TIMEOUT = 7,                // Operation timeout
    ERROR_NOT_READY = 8,              // System not ready
    ERROR_CALIBRATION_REQUIRED = 9,   // Calibration needed
    ERROR_UNKNOWN = 255               // Unknown error
};

// ========== Config Types (for EVENT_CONFIG_UPDATED) ==========
enum ConfigType : uint8_t {
    CONFIG_MOTOR = 1,
    CONFIG_NAME = 2,
    CONFIG_MODE = 3
};

class CustomBLEController {
public:
    CustomBLEController(const String& name);
    esp_err_t initBLE();
    
    // Setters
    void setAdvertisementName(const String& name);
    void setControlMode(uint8_t mode);
    void setBatteryLevel(uint8_t level);
    
    // Getters
    String getLastReceivedData() const;
    String getDirection() const;
    String getMotorConfig() const;
    uint8_t getControlMode() const;
    bool hasControlModeChanged();
    String getAstate() const;
    String getBstate() const;
    String getXstate() const;
    String getYstate() const;
    bool isBLEOn() const;
    bool isClientConnected() const;
    bool hasMotorConfigChanged();
    
    // Event Notifications (binary format)
    void notifyEvent(EventType eventType);
    void notifyEvent(EventType eventType, uint8_t payload);
    void notifyEvent(EventType eventType, const uint8_t* payload, size_t length);
    void notifyError(ErrorCode errorCode);
    void notifyModeChanged(uint8_t newMode);
    void notifyModeChanging(bool requiresRestart = false);
    void notifyBatteryLevel(uint8_t level);
    
    // Utility
    static const char* modeToString(uint8_t mode);
    static const char* eventToString(EventType event);
    static const char* errorToString(ErrorCode error);

private:
    String advertisementName;
    String lastReceivedData;
    String direction;
    String motorConfig;
    uint8_t controlMode;
    bool controlModeChanged;
    String Astate, Bstate, Xstate, Ystate;
    mutable Preferences preferences;
    bool bleOn;
    bool clientConnected;
    uint8_t batteryLevel;

    // Service pointers
    BLEService *pDeviceInfoService;
    BLEService *pControlService;
    BLEService *pConfigService;
    BLEService *pTelemetryService;
    BLEService *pNotificationService;

    // Characteristic pointers for notifications
    BLECharacteristic *pEventNotificationChar;
    BLECharacteristic *pBatteryLevelChar;
    BLECharacteristic *pControlModeChar;
    BLECharacteristic *pMotorConfigChar;
    BLECharacteristic *pMobotNameChar;

    void parseGamepadCommand(const uint8_t* data, size_t length);

    class MyServerCallbacks : public BLEServerCallbacks {
    public:
        MyServerCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onConnect(BLEServer* pServer);
        void onDisconnect(BLEServer* pServer);
    private:
        CustomBLEController& controller;
    };

    class GamepadCommandCallbacks : public BLECharacteristicCallbacks {
    public:
        GamepadCommandCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onWrite(BLECharacteristic *pCharacteristic);
    private:
        CustomBLEController& controller;
    };

    class ControlModeCallbacks : public BLECharacteristicCallbacks {
    public:
        ControlModeCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onWrite(BLECharacteristic *pCharacteristic);
        void onRead(BLECharacteristic *pCharacteristic);
    private:
        CustomBLEController& controller;
    };

    class MobotNameCallbacks : public BLECharacteristicCallbacks {
    public:
        MobotNameCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onWrite(BLECharacteristic *pCharacteristic);
        void onRead(BLECharacteristic *pCharacteristic);
    private:
        CustomBLEController& controller;
    };

    class MotorConfigCallbacks : public BLECharacteristicCallbacks {
    public:
        MotorConfigCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onWrite(BLECharacteristic *pCharacteristic);
        void onRead(BLECharacteristic *pCharacteristic);
    private:
        CustomBLEController& controller;
    };
};

#endif // CONTROLLER_H
