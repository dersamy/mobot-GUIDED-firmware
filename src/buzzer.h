#ifndef BUZZER_H
#define BUZZER_H

#include <Arduino.h>

class Buzzer {
public:
    Buzzer(int pin);
    void startTone(int frequency);
    void stopTone();
    void playHorn(int frequency, int duration);
    void update(unsigned long hornDuration); // Pass hornDuration as a parameter
    void setVolume(int volume); // Method to set the volume

private:
    int _pin;
    unsigned long _startTime;
    bool _isPlaying;
    int _frequency;
    int _volume; // Variable to store the volume
};

#endif // BUZZER_H
