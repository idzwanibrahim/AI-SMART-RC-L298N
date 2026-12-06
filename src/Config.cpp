#include "Config.h"

// Control state
volatile int desiredThrottle = 0;
volatile int desiredSteering = 0;
volatile bool crawlerMode = false;
int currentDrivePWM = 0;
int currentSteeringPWM = 0;

// L298N pins
const int driveEnablePin = 4;
const int driveInput1Pin = 5;
const int driveInput2Pin = 6;
const int steeringEnablePin = 7;
const int steeringInput1Pin = 15;
const int steeringInput2Pin = 16;

// Tuning constants
const int DEADZONE = 6;
const int CRAWLER_FORWARD_LIMIT_PERCENT = 50;
const int CRAWLER_REVERSE_LIMIT_PERCENT = 35;
const float THROTTLE_EXPO = 0.7f;
const float STEERING_EXPO = 0.45f;
const float THROTTLE_SMOOTH_ALPHA = 0.20f;
const float STEERING_SMOOTH_ALPHA = 0.35f;
const unsigned long LOOP_MS = 25;
const unsigned long DEBUG_INTERVAL = 1000;
