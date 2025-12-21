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
#define IR_LINE_SENSORS_CHAR_UUID       "85caa068-d836-11f0-a3b0-c37d8a0dfec3"
#define ULTRASONIC_DISTANCE_CHAR_UUID   "8641fc30-d836-11f0-8d2a-4f6bb7b1746a"
#define COLOR_SENSOR_CHAR_UUID          "86a57b8e-d836-11f0-9790-9f40ce802d22"

// ========== Mobot Notification Characteristic UUIDs ==========
#define EVENT_NOTIFICATIONS_CHAR_UUID   "f618d63e-d528-11f0-8f75-cb894a52d3f3"

// ========== Device Info Constants ==========
#define MANUFACTURER_NAME   "Techmo"
#define MODEL_NUMBER        "Mobot-GUIDED"
#define SERIAL_NUMBER       "001"
#define FIRMWARE_REVISION   "1.0.0"

// ========== Motor Config Bit Masks ==========
#define MOTOR_DIR_RIGHT_BIT  0x01  // bit0: Right motor direction (1 = inverted)
#define MOTOR_DIR_LEFT_BIT   0x02  // bit1: Left motor direction (1 = inverted)

// ========== IR Line Sensor Bit Masks ==========
#define IR_SENSOR_0_BIT  0x01  // bit0: Far left sensor
#define IR_SENSOR_1_BIT  0x02  // bit1: Left sensor
#define IR_SENSOR_2_BIT  0x04  // bit2: Center sensor
#define IR_SENSOR_3_BIT  0x08  // bit3: Right sensor
#define IR_SENSOR_4_BIT  0x10  // bit4: Far right sensor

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

// ========== Motor Configuration Structure ==========
// Format: [Byte 0: directions (bit0=R, bit1=L)] [Byte 1 (optional): maxSpeed (0-255)]
struct MotorConfig {
    uint8_t directions;  // bit0 = right inverted, bit1 = left inverted (Byte 0)
    uint8_t maxSpeed;    // 0-255 speed limit (Byte 1, optional)
    
    bool isRightInverted() const { return directions & MOTOR_DIR_RIGHT_BIT; }
    bool isLeftInverted() const { return directions & MOTOR_DIR_LEFT_BIT; }
    void setRightInverted(bool inverted) {
        if (inverted) directions |= MOTOR_DIR_RIGHT_BIT;
        else directions &= ~MOTOR_DIR_RIGHT_BIT;
    }
    void setLeftInverted(bool inverted) {
        if (inverted) directions |= MOTOR_DIR_LEFT_BIT;
        else directions &= ~MOTOR_DIR_LEFT_BIT;
    }
};

// ========== IR Line Sensor Data Structure ==========
// Format: 1 byte, 5 bits used (one bit per sensor, digital)
// bit0=far left, bit1=left, bit2=center, bit3=right, bit4=far right
// Value: 0=line detected (black), 1=no line (white)
struct IRLineSensorData {
    uint8_t sensors;  // 5 bits: [4:0] = far right to far left
    
    void setAll(bool s0, bool s1, bool s2, bool s3, bool s4) {
        sensors = (s0 ? IR_SENSOR_0_BIT : 0) |
                  (s1 ? IR_SENSOR_1_BIT : 0) |
                  (s2 ? IR_SENSOR_2_BIT : 0) |
                  (s3 ? IR_SENSOR_3_BIT : 0) |
                  (s4 ? IR_SENSOR_4_BIT : 0);
    }
    void setRaw(uint8_t raw) { sensors = raw & 0x1F; }  // Mask to 5 bits
    void setSensor(uint8_t index, bool value) {
        if (index > 4) return;
        if (value) sensors |= (1 << index);
        else sensors &= ~(1 << index);
    }
    bool getSensor(uint8_t index) const {
        return (index < 5) ? (sensors & (1 << index)) != 0 : false;
    }
    bool getFarLeft() const { return sensors & IR_SENSOR_0_BIT; }
    bool getLeft() const { return sensors & IR_SENSOR_1_BIT; }
    bool getCenter() const { return sensors & IR_SENSOR_2_BIT; }
    bool getRight() const { return sensors & IR_SENSOR_3_BIT; }
    bool getFarRight() const { return sensors & IR_SENSOR_4_BIT; }
};

// ========== Ultrasonic Distance Data Structure ==========
// Format: 2 bytes (uint16_t little-endian) representing distance in centimeters
// Range: 0-65535cm (0xFFFF = out of range / no object detected)
#define ULTRASONIC_OUT_OF_RANGE 0xFFFF
struct UltrasonicData {
    uint16_t distanceCm;  // Distance in centimeters
    
    void setDistance(uint16_t cm) { distanceCm = cm; }
    uint16_t getDistance() const { return distanceCm; }
    bool isInRange() const { return distanceCm != ULTRASONIC_OUT_OF_RANGE; }
};

// ========== Color Sensor Data Structure ==========
// Format: 4 bytes [R, G, B, intensity]
// R, G, B: 0-255 color components
// intensity: 0-255 reflected light intensity
struct ColorSensorData {
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t intensity;
    
    void setRGB(uint8_t r, uint8_t g, uint8_t b) {
        red = r; green = g; blue = b;
    }
    void setIntensity(uint8_t i) { intensity = i; }
    void setAll(uint8_t r, uint8_t g, uint8_t b, uint8_t i) {
        red = r; green = g; blue = b; intensity = i;
    }
};

class CustomBLEController {
public:
    CustomBLEController(const String& name);
    esp_err_t initBLE();
    
    // Setters
    void setAdvertisementName(const String& name);
    void setControlMode(uint8_t mode);
    void setBatteryLevel(uint8_t level);
    void setIRLineSensors(uint8_t rawValue);
    void setIRLineSensors(bool s0, bool s1, bool s2, bool s3, bool s4);
    void setUltrasonicDistance(uint16_t distanceCm);
    void setColorSensor(const ColorSensorData& data);
    void setColorSensor(uint8_t r, uint8_t g, uint8_t b, uint8_t intensity);
    
    // Getters
    String getLastReceivedData() const;
    String getDirection() const;
    MotorConfig getMotorConfig() const;
    uint8_t getControlMode() const;
    bool hasControlModeChanged();
    String getAstate() const;
    String getBstate() const;
    String getXstate() const;
    String getYstate() const;
    bool isBLEOn() const;
    bool isClientConnected() const;
    bool hasMotorConfigChanged();
    bool isNotificationsEnabled() const;
    IRLineSensorData getIRLineSensors() const;
    UltrasonicData getUltrasonicDistance() const;
    ColorSensorData getColorSensor() const;
    
    // Notifications
    void notifyEvent(EventType eventType);
    void notifyEvent(EventType eventType, uint8_t payload);
    void notifyEvent(EventType eventType, const uint8_t* payload, size_t length);
    void notifyError(ErrorCode errorCode);
    void notifyModeChanged(uint8_t newMode);
    void notifyModeChanging(bool requiresRestart = false);
    void notifyBatteryLevel(uint8_t level);
    void notifyIRLineSensors();
    void notifyUltrasonicDistance();
    void notifyColorSensor();
    void sendCurrentState();
    void disconnectClient();

    // Utility
    static const char* modeToString(uint8_t mode);
    static const char* eventToString(EventType event);
    static const char* errorToString(ErrorCode error);

private:
    String advertisementName;
    String lastReceivedData;
    String direction;
    MotorConfig motorConfig;
    uint8_t controlMode;
    bool controlModeChanged;
    String Astate, Bstate, Xstate, Ystate;
    mutable Preferences preferences;
    bool bleOn;
    bool clientConnected;
    uint8_t batteryLevel;
    bool notificationsEnabled;
    
    // Sensor data
    IRLineSensorData irLineSensorData;
    UltrasonicData ultrasonicData;
    ColorSensorData colorSensorData;

    // Server pointer
    BLEServer *pServer;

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
    BLECharacteristic *pIRLineSensorsChar;
    BLECharacteristic *pUltrasonicDistanceChar;
    BLECharacteristic *pColorSensorChar;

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

    class EventNotificationDescriptorCallbacks : public BLEDescriptorCallbacks {
    public:
        EventNotificationDescriptorCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onWrite(BLEDescriptor* pDescriptor);
    private:
        CustomBLEController& controller;
    };
};

// ========== Advertising Configuration ==========
#define COMPANY_ID              0x0F63  // Techmo Company ID (Little Endian in packet)
#define DEVICE_TYPE_MOBOT       0x01    // Device type: Mobot
#define ADV_INTERVAL_MIN        160     // 100ms in 0.625ms units (100 / 0.625 = 160)
#define ADV_INTERVAL_MAX        160     // 100ms

#endif // CONTROLLER_H
