#ifndef LED_H
#define LED_H

#include <Arduino.h>

class Led {
public:
    Led(uint8_t pin);
    void on();
    void off();
    void toggle();
    void setBrightness(uint8_t brightness);

private:
    uint8_t _pin;
    bool _isOn;
};

#endif // LED_H
