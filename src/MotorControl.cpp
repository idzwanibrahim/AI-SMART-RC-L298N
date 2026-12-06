#include "MotorControl.h"
#include "Config.h"

namespace {
int driveDirection = 0;
int steeringDirection = 0;

void stopMotor(int enablePin, int input1Pin, int input2Pin, int& currentPwm) {
    digitalWrite(input1Pin, LOW);
    digitalWrite(input2Pin, LOW);
    analogWrite(enablePin, 0);
    currentPwm = 0;
}

void setMotor(int command, float expo, int enablePin, int input1Pin,
              int input2Pin, float smoothing, int& currentPwm,
              int& currentDirection, int limitPercent) {
    command = applyDeadzone(command);
    if (command == 0) {
        stopMotor(enablePin, input1Pin, input2Pin, currentPwm);
        currentDirection = 0;
        return;
    }

    int shapedCommand = expoMap(command, expo);
    shapedCommand = (shapedCommand * limitPercent) / 100;
    const int nextDirection = shapedCommand > 0 ? 1 : -1;
    if (nextDirection != currentDirection) {
        analogWrite(enablePin, 0);
        currentPwm = 0;
        currentDirection = nextDirection;
    }

    digitalWrite(input1Pin, nextDirection > 0 ? HIGH : LOW);
    digitalWrite(input2Pin, nextDirection > 0 ? LOW : HIGH);

    const int targetPwm = map(abs(shapedCommand), 0, 50, 0, 255);
    currentPwm = (int)round(currentPwm +
                            (targetPwm - currentPwm) * smoothing);
    analogWrite(enablePin, currentPwm);
}
}

void initMotors() {
    pinMode(driveEnablePin, OUTPUT);
    pinMode(driveInput1Pin, OUTPUT);
    pinMode(driveInput2Pin, OUTPUT);
    pinMode(steeringEnablePin, OUTPUT);
    pinMode(steeringInput1Pin, OUTPUT);
    pinMode(steeringInput2Pin, OUTPUT);

    stopMotor(driveEnablePin, driveInput1Pin, driveInput2Pin,
              currentDrivePWM);
    stopMotor(steeringEnablePin, steeringInput1Pin, steeringInput2Pin,
              currentSteeringPWM);
    driveDirection = 0;
    steeringDirection = 0;
}

int expoMap(int val, float expo) {
    float norm = constrain(val, -50, 50) / 50.0f;
    float sign = (norm < 0) ? -1.0f : 1.0f;
    float mag = fabs(norm);
    float out = sign * pow(mag, 1.0f + expo);
    int mapped = (int)round(out * 50.0f);
    return constrain(mapped, -50, 50);
}

int applyDeadzone(int v) {
    if (abs(v) <= DEADZONE) return 0;
    return v;
}

void updateMotors(int thr, int str, bool crawlerModeEnabled) {
    const int throttleLimit = crawlerModeEnabled
        ? (thr >= 0 ? CRAWLER_FORWARD_LIMIT_PERCENT
                    : CRAWLER_REVERSE_LIMIT_PERCENT)
        : 100;
    setMotor(thr, THROTTLE_EXPO, driveEnablePin,
             driveInput1Pin, driveInput2Pin, THROTTLE_SMOOTH_ALPHA,
             currentDrivePWM, driveDirection, throttleLimit);
    setMotor(str, STEERING_EXPO, steeringEnablePin,
             steeringInput1Pin, steeringInput2Pin, STEERING_SMOOTH_ALPHA,
             currentSteeringPWM, steeringDirection, 100);
}
