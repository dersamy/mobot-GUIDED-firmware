#include "Led.h"

Led::Led(uint8_t pin) : _pin(pin), _isOn(false) {
    pinMode(_pin, OUTPUT);
    off();
}

void Led::on() {
    analogWrite(_pin, 255);
    _isOn = true;
}

void Led::off() {
    analogWrite(_pin, 0);
    _isOn = false;
}

void Led::toggle() {
    if (_isOn) {
        off();
    } else {
        on();
    }
}

void Led::setBrightness(uint8_t brightness) {
    analogWrite(_pin, brightness);
    _isOn = (brightness > 0);
}
