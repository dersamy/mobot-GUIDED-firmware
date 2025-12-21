#ifndef MANUAL_MODE_H
#define MANUAL_MODE_H

#include "control_modes.h"

class ManualMode : public ControlMode {
public:
    ManualMode();
    void init() override;
    void update() override;
    void stop() override;
    const char* getName() override { return "manual"; }
    
    // Debug getters
    int getLastLeftSpeed() const { return lastLeftSpeed; }
    int getLastRightSpeed() const { return lastRightSpeed; }

private:
    void applyJoystickControl();
    void handleButtons();
    
    int lastLeftSpeed;
    int lastRightSpeed;
    
    // Buzzer config
    static const int HORN_FREQUENCY = 500;
    static const int HORN_DURATION = 100;
};

#endif // MANUAL_MODE_H
