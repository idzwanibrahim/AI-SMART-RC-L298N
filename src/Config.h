#pragma once

// Control state
extern volatile int desiredThrottle;
extern volatile int desiredSteering;
extern volatile bool crawlerMode;
extern int currentDrivePWM;
extern int currentSteeringPWM;

// L298N pins
extern const int driveEnablePin;
extern const int driveInput1Pin;
extern const int driveInput2Pin;
extern const int steeringEnablePin;
extern const int steeringInput1Pin;
extern const int steeringInput2Pin;

// Tuning constants
extern const int DEADZONE;
extern const int CRAWLER_FORWARD_LIMIT_PERCENT;
extern const int CRAWLER_REVERSE_LIMIT_PERCENT;
extern const float THROTTLE_EXPO;
extern const float STEERING_EXPO;
extern const float THROTTLE_SMOOTH_ALPHA;
extern const float STEERING_SMOOTH_ALPHA;
extern const unsigned long LOOP_MS;
extern const unsigned long DEBUG_INTERVAL;
