# AI-SMART-RC-L298N

ESP32-S3 web-controlled RC car firmware using an L298N dual H-bridge for the
drive motor and a spring-centered brushed steering motor.

## L298N wiring

| L298N pin | ESP32-S3 GPIO | Function |
| --- | ---: | --- |
| ENA | 4 | Drive motor PWM |
| IN1 | 5 | Drive motor direction |
| IN2 | 6 | Drive motor direction |
| ENB | 7 | Steering motor PWM |
| IN3 | 15 | Steering motor direction |
| IN4 | 16 | Steering motor direction |

Connect the drive motor to OUT1/OUT2 and the spring-centered steering motor to
OUT3/OUT4. Remove the ENA and ENB jumpers to allow PWM speed control. Use an
appropriate external motor supply and connect its ground to ESP32 ground.

The steering motor is stopped when the steering control returns to zero. This
assumes a mechanical spring returns the steering to center; the L298N does not
measure steering position.

## Setup network password

Copy `include/local_config.example.h` to `include/local_config.h` and set a
private setup access-point password of at least eight characters. The real
`local_config.h` is ignored by Git and must not be committed.

## Build and upload

Open this folder in PlatformIO and build/upload the `esp32s3` environment.
