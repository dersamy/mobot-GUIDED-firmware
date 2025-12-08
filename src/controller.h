#ifndef CONTROLLER_H
#define CONTROLLER_H

#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Arduino.h> // Include Arduino header for String class
#include <Preferences.h> // Include Preferences for NVS

class CustomBLEController {
public:
    CustomBLEController(const String& name);
    esp_err_t initBLE();
    void setAdvertisementName(const String& name);
    String getLastReceivedData() const;
    String getDirection() const;
    String getMotorConfig() const; // Add method to get motor configuration
    String getAstate() const;
    String getBstate() const;
    String getXstate() const;
    String getYstate() const;
    bool isBLEOn() const; // Check if Bluetooth is on
    bool isClientConnected() const; // Check if a client is connected
    void writeStatus(const String& status); // Add function to write status
    bool hasMotorConfigChanged(); // Add method to check if motor config has changed

private:
    String advertisementName;
    String lastReceivedData;
    String direction;
    String motorConfig; // Add variable to store motor configuration
    String Astate, Bstate, Xstate, Ystate;
    mutable Preferences preferences; // Make preferences mutable to allow modification in const methods
    bool bleOn; // Bluetooth status
    bool clientConnected; // Client connection status

    void parseReceivedData(const String& data);

    class MyServerCallbacks : public BLEServerCallbacks {
    public:
        MyServerCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onConnect(BLEServer* pServer);
        void onDisconnect(BLEServer* pServer);
    private:
        CustomBLEController& controller;
    };

    class MyCallbacks : public BLECharacteristicCallbacks {
    public:
        MyCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onWrite(BLECharacteristic *pCharacteristic);
    private:
        CustomBLEController& controller;
    };

    class NameChangeCallbacks : public BLECharacteristicCallbacks {
    public:
        NameChangeCallbacks(CustomBLEController& controller) : controller(controller) {}
        void onWrite(BLECharacteristic *pCharacteristic);
    private:
        CustomBLEController& controller;
    };
};

#endif // CONTROLLER_H
