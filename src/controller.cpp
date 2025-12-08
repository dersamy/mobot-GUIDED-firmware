#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include <Arduino.h> // Include Arduino header for String class
#include "controller.h"
#include <Preferences.h> // Include Preferences for NVS

BLEService *pService = nullptr; // Store a reference to the BLEService

bool motorConfigChanged = false; // Flag to track if motor config has changed

CustomBLEController::CustomBLEController(const String& name) : advertisementName(name), bleOn(false), clientConnected(false) {}

esp_err_t CustomBLEController::initBLE() {
    // Initialize NVS
    preferences.begin("ble", false);
    advertisementName = preferences.getString("device_name", advertisementName);
    motorConfig = preferences.getString("motor_config", "LR;0;0"); // Retrieve motor config from NVS with default "0;0"

    // Initialize BLE
    BLEDevice::init(advertisementName.c_str());

    // Create BLE Server
    BLEServer *pServer = BLEDevice::createServer();
    pServer->setCallbacks(new MyServerCallbacks(*this)); // Pass reference to CustomBLEController

    // Create BLE Service
    pService = pServer->createService("12345678-1234-5678-1234-56789abcdef0");

    // Create a BLE Characteristic for data
    BLECharacteristic *pCharacteristic = pService->createCharacteristic(
        "45ab9ea2-d02a-11ef-9914-9fc0f07777f0",
        BLECharacteristic::PROPERTY_READ |
            BLECharacteristic::PROPERTY_WRITE);
    pCharacteristic->setCallbacks(new MyCallbacks(*this)); // Pass reference to CustomBLEController

    // Create a BLE Characteristic for changing the name
    BLECharacteristic *pNameCharacteristic = pService->createCharacteristic(
        "45ac2246-d02a-11ef-9288-e328064fc3ca",
        BLECharacteristic::PROPERTY_WRITE);
    pNameCharacteristic->setCallbacks(new NameChangeCallbacks(*this)); // Pass reference to CustomBLEController

    // Register the MODE_TX_CHAR_UUID characteristic
    BLECharacteristic *pModeTxCharacteristic = pService->createCharacteristic(
        "45aca0b8-d02a-11ef-bae9-235449ef61ec",
        BLECharacteristic::PROPERTY_NOTIFY | BLECharacteristic::PROPERTY_READ);
    pModeTxCharacteristic->addDescriptor(new BLE2902()); // Add descriptor for notifications

    // Start the service
    pService->start();

    // Start advertising
    BLEAdvertising *pAdvertising = BLEDevice::getAdvertising();
    pAdvertising->addServiceUUID(pService->getUUID());
    pAdvertising->setScanResponse(true);
    pAdvertising->setMinPreferred(0x06); // functions that help with iPhone connections issue
    pAdvertising->setMinPreferred(0x12);
    BLEDevice::startAdvertising();

    bleOn = true;

    return ESP_OK;
}

void CustomBLEController::setAdvertisementName(const String& name) {
    advertisementName = name;
    BLEDevice::init(advertisementName.c_str());
    preferences.putString("device_name", advertisementName); // Store the name in NVS
}

String CustomBLEController::getLastReceivedData() const {
    return lastReceivedData;
}

String CustomBLEController::getDirection() const {
    return direction;
}

String CustomBLEController::getMotorConfig() const {
    return preferences.getString("motor_config", "LR;0;0"); // Retrieve motor config from NVS with default "0;0"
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
    // Handle onConnect event
    BLEDevice::stopAdvertising();
    controller.clientConnected = true;

    // Write "READY" status to the client
    controller.writeStatus("READY");
}

void CustomBLEController::MyServerCallbacks::onDisconnect(BLEServer* pServer) {
    // Handle onDisconnect event
    BLEDevice::startAdvertising();
    controller.clientConnected = false;
}

void CustomBLEController::MyCallbacks::onWrite(BLECharacteristic *pCharacteristic) {
    // Handle onWrite event
    controller.lastReceivedData = pCharacteristic->getValue().c_str();
    controller.parseReceivedData(controller.lastReceivedData);
}

void CustomBLEController::NameChangeCallbacks::onWrite(BLECharacteristic *pCharacteristic) {
    // Handle onWrite event for name change
    String newName = pCharacteristic->getValue().c_str();
    controller.setAdvertisementName(newName);
}

void CustomBLEController::parseReceivedData(const String& data) {
    int firstDelimiter = data.indexOf(';');
    if (firstDelimiter == -1) return;

    String command = data.substring(0, firstDelimiter);
    String value = data.substring(firstDelimiter + 1);

    if (command == "data") {
        direction = value;
    } else if (command == "btn") {
        int secondDelimiter = value.indexOf(';');
        if (secondDelimiter == -1) return;

        String button = value.substring(0, secondDelimiter);
        String state = value.substring(secondDelimiter + 1);

        if (button == "A") {
            Astate = state;
        } else if (button == "B") {
            Bstate = state;
        } else if (button == "X") {
            Xstate = state;
        } else if (button == "Y") {
            Ystate = state;
        }
    } else if (command == "conf") {
        motorConfig = value;
        preferences.putString("motor_config", motorConfig); // Store motor config in NVS
        motorConfigChanged = true; // Set the flag to indicate a change
        Serial.print("Motor configuration updated and stored: ");
        Serial.println(motorConfig);
    }
}

bool CustomBLEController::hasMotorConfigChanged() {
    if (motorConfigChanged) {
        motorConfigChanged = false; // Reset the flag after checking
        return true;
    }
    return false;
}

void CustomBLEController::writeStatus(const String& status) {
    static BLECharacteristic *pModeTxCharacteristic = nullptr;

    if (!pModeTxCharacteristic && pService) {
        pModeTxCharacteristic = pService->getCharacteristic("45aca0b8-d02a-11ef-bae9-235449ef61ec");
    }

    if (pModeTxCharacteristic) {
        pModeTxCharacteristic->setValue(status.c_str());
        pModeTxCharacteristic->notify();
        Serial.print("Status written to MODE_TX_CHAR_UUID: ");
        Serial.println(status);
    } else {
        Serial.println("Failed to write status: MODE_TX_CHAR_UUID not found");
    }
}

