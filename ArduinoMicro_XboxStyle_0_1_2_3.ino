#include <Arduino.h>
#include "config_xbox_style_0_1_2_3.h"
#include <HID.h>

typedef struct __attribute__((packed)) {
  uint16_t buttons;
  uint8_t hat;
  int16_t x;
  int16_t y;
  int16_t rx;
  int16_t ry;
  int16_t z;
  int16_t rz;
} GamepadReport_t;

static const uint8_t REPORT_ID_GAMEPAD = 0x03;

static const uint8_t hidReportDescriptor[] PROGMEM = {
  0x05,0x01, 0x09,0x05, 0xA1,0x01, 0x85,REPORT_ID_GAMEPAD,

  0x05,0x09, 0x19,0x01, 0x29,0x10,
  0x15,0x00, 0x25,0x01,
  0x95,0x10, 0x75,0x01,
  0x81,0x02,

  0x05,0x01, 0x09,0x39,
  0x15,0x00, 0x25,0x07,
  0x35,0x00, 0x46,0x3B,0x01,
  0x65,0x14,
  0x75,0x04, 0x95,0x01, 0x81,0x42,
  0x75,0x04, 0x95,0x01, 0x81,0x03,

  0x16,0x01,0x80, 0x26,0xFF,0x7F,
  0x75,0x10, 0x95,0x06,
  0x09,0x30, 0x09,0x31, 0x09,0x33,
  0x09,0x34, 0x09,0x32, 0x09,0x35,
  0x81,0x02,

  0xC0
};

class CustomGamepad_ {
public:
  CustomGamepad_() {
    static HIDSubDescriptor node(hidReportDescriptor, sizeof(hidReportDescriptor));
    HID().AppendDescriptor(&node);
  }

  void send(const GamepadReport_t& report) {
    HID().SendReport(REPORT_ID_GAMEPAD, &report, sizeof(report));
  }
};

CustomGamepad_ CustomGamepad;

struct PwmInputState {
  uint8_t pin;
  bool lastLevel;
  uint32_t riseUs;
  uint16_t pulseUs;
  uint32_t lastValidUs;
};

static inline uint16_t clampU16(uint16_t value, uint16_t lo, uint16_t hi) {
  if(value < lo) return lo;
  if(value > hi) return hi;
  return value;
}

static inline int16_t applyDeadband(int16_t value) {
  if(abs(value) < DEADBAND_VALUE) return 0;
  return value;
}

static int16_t pwmToAxis(uint16_t pulseUs) {
  pulseUs = clampU16(pulseUs, SERVO_MIN_US, SERVO_MAX_US);
  long axis = map((long)pulseUs, SERVO_MIN_US, SERVO_MAX_US, -32767L, 32767L);
  if(INVERT_AXIS) axis = -axis;
  return applyDeadband((int16_t)axis);
}

static bool pwmToButton(uint16_t pulseUs, bool invert) {
  uint16_t pressedHighUs = SERVO_NEUTRAL_US + BUTTON_PRESS_DELTA_US;
  uint16_t pressedLowUs = SERVO_NEUTRAL_US - BUTTON_PRESS_DELTA_US;

  if(invert) return pulseUs <= pressedLowUs;
  return pulseUs >= pressedHighUs;
}

static void initPwmInput(PwmInputState& input, uint8_t pin, uint32_t nowUs) {
  input.pin = pin;
  input.lastLevel = digitalRead(pin);
  input.riseUs = nowUs;
  input.pulseUs = SERVO_NEUTRAL_US;
  input.lastValidUs = 0;
}

static void updatePwmInput(PwmInputState& input, uint32_t nowUs) {
  bool level = digitalRead(input.pin);

  if(!input.lastLevel && level) {
    input.riseUs = nowUs;
  } else if(input.lastLevel && !level) {
    uint32_t pulseWidthUs = nowUs - input.riseUs;
    if(pulseWidthUs >= SERVO_VALID_MIN_US && pulseWidthUs <= SERVO_VALID_MAX_US) {
      input.pulseUs = (uint16_t)pulseWidthUs;
      input.lastValidUs = nowUs;
    }
  }

  input.lastLevel = level;
}

static uint16_t getPulseOrNeutral(const PwmInputState& input, uint32_t nowUs) {
  if(input.lastValidUs == 0 || (nowUs - input.lastValidUs) > SIGNAL_LOSS_TIMEOUT_US) {
    return SERVO_NEUTRAL_US;
  }
  return input.pulseUs;
}

static PwmInputState inputLX{};
static PwmInputState inputLY{};
static PwmInputState inputButtonA{};
static PwmInputState inputButtonB{};
static uint32_t lastReportMs = 0;
static uint32_t lastDebugMs = 0;

void setup() {
  pinMode(PWM_PIN_LX, INPUT_PULLUP);
  pinMode(PWM_PIN_LY, INPUT_PULLUP);
  pinMode(PWM_PIN_BUTTON_A, INPUT_PULLUP);
  pinMode(PWM_PIN_BUTTON_B, INPUT_PULLUP);

  uint32_t nowUs = micros();
  initPwmInput(inputLX, PWM_PIN_LX, nowUs);
  initPwmInput(inputLY, PWM_PIN_LY, nowUs);
  initPwmInput(inputButtonA, PWM_PIN_BUTTON_A, nowUs);
  initPwmInput(inputButtonB, PWM_PIN_BUTTON_B, nowUs);

#if DEBUG_SERIAL
  Serial.begin(115200);
#endif
}

void loop() {
  uint32_t nowUs = micros();
  updatePwmInput(inputLX, nowUs);
  updatePwmInput(inputLY, nowUs);
  updatePwmInput(inputButtonA, nowUs);
  updatePwmInput(inputButtonB, nowUs);

  uint32_t nowMs = millis();
  if((uint32_t)(nowMs - lastReportMs) < REPORT_INTERVAL_MS) {
    return;
  }
  lastReportMs = nowMs;

  int16_t axX = pwmToAxis(getPulseOrNeutral(inputLX, nowUs));
  int16_t axY = pwmToAxis(getPulseOrNeutral(inputLY, nowUs));
  uint16_t buttonAPulseUs = getPulseOrNeutral(inputButtonA, nowUs);
  uint16_t buttonBPulseUs = getPulseOrNeutral(inputButtonB, nowUs);

  GamepadReport_t report{};
  report.buttons = 0;
  report.hat = 8;

  report.x = axX;
  report.y = axY;
  report.rx = 0;
  report.ry = 0;
  report.z = 0;
  report.rz = 0;

  // Xbox-style button order: A=bit0, B=bit1
  if(pwmToButton(buttonAPulseUs, BUTTON_A_INVERT)) report.buttons |= (1u << 0);
  if(pwmToButton(buttonBPulseUs, BUTTON_B_INVERT)) report.buttons |= (1u << 1);

  CustomGamepad.send(report);

#if DEBUG_SERIAL
  if((uint32_t)(nowMs - lastDebugMs) >= 100) {
    lastDebugMs = nowMs;
    Serial.print("A=");
    Serial.print(buttonAPulseUs);
    Serial.print(" B=");
    Serial.print(buttonBPulseUs);
    Serial.print(" BTN=");
    Serial.println(report.buttons, HEX);
  }
#endif
}
