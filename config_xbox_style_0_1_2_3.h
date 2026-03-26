#pragma once

// Xbox-style layout for the available four PWM inputs:
// Pin 3 -> Left Stick X
// Pin 2 -> Left Stick Y
// Pin 1 -> A
// Pin 0 -> B

#define PWM_PIN_LX 3
#define PWM_PIN_LY 2
#define PWM_PIN_BUTTON_A 1
#define PWM_PIN_BUTTON_B 0

#define SERVO_MIN_US 1000
#define SERVO_MAX_US 2000
#define SERVO_NEUTRAL_US 1500
#define SERVO_VALID_MIN_US 800
#define SERVO_VALID_MAX_US 2200

#define SIGNAL_LOSS_TIMEOUT_US 50000UL
#define REPORT_INTERVAL_MS 5
#define DEBUG_SERIAL 0

#define DEADBAND_VALUE 2500
#define BUTTON_PRESS_DELTA_US 250
#define BUTTON_A_INVERT 0
#define BUTTON_B_INVERT 0

#define INVERT_AXIS 0
