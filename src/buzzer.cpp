#include "buzzer.h"

Buzzer::Buzzer(int pin) : _pin(pin), _startTime(0), _isPlaying(false), _frequency(0), _volume(128) {
    pinMode(_pin, OUTPUT);
}

void Buzzer::startTone(int frequency) {
    _frequency = frequency;
    analogWrite(_pin, _volume); // Start PWM with the specified volume
}

void Buzzer::stopTone() {
    analogWrite(_pin, 0); // Stop PWM
    _frequency = 0;
}

void Buzzer::playHorn(int frequency, int duration) {
    startTone(frequency);
    _startTime = millis();
    _isPlaying = true;
}

void Buzzer::update(unsigned long hornDuration) {
    if (_isPlaying && (millis() - _startTime >= hornDuration)) {
        stopTone();
        _isPlaying = false;
    }
}

void Buzzer::setVolume(int volume) {
    _volume = constrain(volume, 0, 255); // Ensure volume is within valid range
}
