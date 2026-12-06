#pragma once
#include <Arduino.h>

// Initialize L298N motor driver outputs
void initMotors();
void updateMotors(int thr, int str, bool crawlerModeEnabled);
int expoMap(int val, float expo);
int applyDeadzone(int v);
