#pragma once

// Set unused controls to PIN_UNUSED.
// Example digital pins on Arduino Micro: 0-13. You can also try A0/A1/etc if needed.
#define PIN_UNUSED 255

// Axes
#define PWM_PIN_LX 3
#define PWM_PIN_LY 2
#define PWM_PIN_RX PIN_UNUSED
#define PWM_PIN_RY PIN_UNUSED

// Face buttons
#define PWM_PIN_A 1
#define PWM_PIN_B 0
#define PWM_PIN_X PIN_UNUSED
#define PWM_PIN_Y PIN_UNUSED

// Shoulder buttons
#define PWM_PIN_LB PIN_UNUSED
#define PWM_PIN_RB PIN_UNUSED

// Center / stick buttons
#define PWM_PIN_BACK  PIN_UNUSED
#define PWM_PIN_START PIN_UNUSED
#define PWM_PIN_LS    PIN_UNUSED
#define PWM_PIN_RS    PIN_UNUSED

// Optional D-pad as four digital-style PWM button channels
#define PWM_PIN_DPAD_UP    PIN_UNUSED
#define PWM_PIN_DPAD_DOWN  PIN_UNUSED
#define PWM_PIN_DPAD_LEFT  PIN_UNUSED
#define PWM_PIN_DPAD_RIGHT PIN_UNUSED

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
#define INVERT_ALL_AXES 0

// Per-control inversion for PWM buttons if a channel is active on the low side.
#define INVERT_A 0
#define INVERT_B 0
#define INVERT_X 0
#define INVERT_Y 0
#define INVERT_LB 0
#define INVERT_RB 0
#define INVERT_BACK 0
#define INVERT_START 0
#define INVERT_LS 0
#define INVERT_RS 0
#define INVERT_DPAD_UP 0
#define INVERT_DPAD_DOWN 0
#define INVERT_DPAD_LEFT 0
#define INVERT_DPAD_RIGHT 0
