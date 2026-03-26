#include <Arduino.h>
#include "config_xbox_flexible.h"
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
  bool enabled;
  bool lastLevel;
  uint32_t riseUs;
  uint16_t pulseUs;
  uint32_t lastValidUs;
};

enum HatDirection : uint8_t {
  HAT_UP = 0,
  HAT_UP_RIGHT = 1,
  HAT_RIGHT = 2,
  HAT_DOWN_RIGHT = 3,
  HAT_DOWN = 4,
  HAT_DOWN_LEFT = 5,
  HAT_LEFT = 6,
  HAT_UP_LEFT = 7,
  HAT_CENTER = 8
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
  if(INVERT_ALL_AXES) axis = -axis;
  return applyDeadband((int16_t)axis);
}

static bool pwmToButton(uint16_t pulseUs, bool invert) {
  const uint16_t pressedHighUs = SERVO_NEUTRAL_US + BUTTON_PRESS_DELTA_US;
  const uint16_t pressedLowUs = SERVO_NEUTRAL_US - BUTTON_PRESS_DELTA_US;
  if(invert) return pulseUs <= pressedLowUs;
  return pulseUs >= pressedHighUs;
}

static void initPwmInput(PwmInputState& input, uint8_t pin, uint32_t nowUs) {
  input.pin = pin;
  input.enabled = (pin != PIN_UNUSED);
  input.lastLevel = false;
  input.riseUs = nowUs;
  input.pulseUs = SERVO_NEUTRAL_US;
  input.lastValidUs = 0;

  if(input.enabled) {
    pinMode(pin, INPUT_PULLUP);
    input.lastLevel = digitalRead(pin);
  }
}

static void updatePwmInput(PwmInputState& input, uint32_t nowUs) {
  if(!input.enabled) return;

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
  if(!input.enabled) return SERVO_NEUTRAL_US;
  if(input.lastValidUs == 0 || (nowUs - input.lastValidUs) > SIGNAL_LOSS_TIMEOUT_US) {
    return SERVO_NEUTRAL_US;
  }
  return input.pulseUs;
}

static bool readButton(const PwmInputState& input, uint32_t nowUs, bool invert) {
  if(!input.enabled) return false;
  return pwmToButton(getPulseOrNeutral(input, nowUs), invert);
}

static uint8_t composeHat(bool up, bool down, bool left, bool right) {
  if(up && right && !down && !left) return HAT_UP_RIGHT;
  if(down && right && !up && !left) return HAT_DOWN_RIGHT;
  if(down && left && !up && !right) return HAT_DOWN_LEFT;
  if(up && left && !down && !right) return HAT_UP_LEFT;
  if(up && !down) return HAT_UP;
  if(down && !up) return HAT_DOWN;
  if(left && !right) return HAT_LEFT;
  if(right && !left) return HAT_RIGHT;
  return HAT_CENTER;
}

static PwmInputState inputLX{};
static PwmInputState inputLY{};
static PwmInputState inputRX{};
static PwmInputState inputRY{};
static PwmInputState inputA{};
static PwmInputState inputB{};
static PwmInputState inputX{};
static PwmInputState inputY{};
static PwmInputState inputLB{};
static PwmInputState inputRB{};
static PwmInputState inputBack{};
static PwmInputState inputStart{};
static PwmInputState inputLS{};
static PwmInputState inputRS{};
static PwmInputState inputDpadUp{};
static PwmInputState inputDpadDown{};
static PwmInputState inputDpadLeft{};
static PwmInputState inputDpadRight{};
static uint32_t lastReportMs = 0;
static uint32_t lastDebugMs = 0;

void setup() {
  uint32_t nowUs = micros();
  initPwmInput(inputLX, PWM_PIN_LX, nowUs);
  initPwmInput(inputLY, PWM_PIN_LY, nowUs);
  initPwmInput(inputRX, PWM_PIN_RX, nowUs);
  initPwmInput(inputRY, PWM_PIN_RY, nowUs);
  initPwmInput(inputA, PWM_PIN_A, nowUs);
  initPwmInput(inputB, PWM_PIN_B, nowUs);
  initPwmInput(inputX, PWM_PIN_X, nowUs);
  initPwmInput(inputY, PWM_PIN_Y, nowUs);
  initPwmInput(inputLB, PWM_PIN_LB, nowUs);
  initPwmInput(inputRB, PWM_PIN_RB, nowUs);
  initPwmInput(inputBack, PWM_PIN_BACK, nowUs);
  initPwmInput(inputStart, PWM_PIN_START, nowUs);
  initPwmInput(inputLS, PWM_PIN_LS, nowUs);
  initPwmInput(inputRS, PWM_PIN_RS, nowUs);
  initPwmInput(inputDpadUp, PWM_PIN_DPAD_UP, nowUs);
  initPwmInput(inputDpadDown, PWM_PIN_DPAD_DOWN, nowUs);
  initPwmInput(inputDpadLeft, PWM_PIN_DPAD_LEFT, nowUs);
  initPwmInput(inputDpadRight, PWM_PIN_DPAD_RIGHT, nowUs);

#if DEBUG_SERIAL
  Serial.begin(115200);
#endif
}

void loop() {
  uint32_t nowUs = micros();
  updatePwmInput(inputLX, nowUs);
  updatePwmInput(inputLY, nowUs);
  updatePwmInput(inputRX, nowUs);
  updatePwmInput(inputRY, nowUs);
  updatePwmInput(inputA, nowUs);
  updatePwmInput(inputB, nowUs);
  updatePwmInput(inputX, nowUs);
  updatePwmInput(inputY, nowUs);
  updatePwmInput(inputLB, nowUs);
  updatePwmInput(inputRB, nowUs);
  updatePwmInput(inputBack, nowUs);
  updatePwmInput(inputStart, nowUs);
  updatePwmInput(inputLS, nowUs);
  updatePwmInput(inputRS, nowUs);
  updatePwmInput(inputDpadUp, nowUs);
  updatePwmInput(inputDpadDown, nowUs);
  updatePwmInput(inputDpadLeft, nowUs);
  updatePwmInput(inputDpadRight, nowUs);

  uint32_t nowMs = millis();
  if((uint32_t)(nowMs - lastReportMs) < REPORT_INTERVAL_MS) return;
  lastReportMs = nowMs;

  GamepadReport_t report{};
  report.buttons = 0;
  report.hat = HAT_CENTER;

  report.x = pwmToAxis(getPulseOrNeutral(inputLX, nowUs));
  report.y = pwmToAxis(getPulseOrNeutral(inputLY, nowUs));
  report.rx = pwmToAxis(getPulseOrNeutral(inputRX, nowUs));
  report.ry = pwmToAxis(getPulseOrNeutral(inputRY, nowUs));
  report.z = 0;
  report.rz = 0;

  if(readButton(inputA, nowUs, INVERT_A)) report.buttons |= (1u << 0);
  if(readButton(inputB, nowUs, INVERT_B)) report.buttons |= (1u << 1);
  if(readButton(inputX, nowUs, INVERT_X)) report.buttons |= (1u << 2);
  if(readButton(inputY, nowUs, INVERT_Y)) report.buttons |= (1u << 3);
  if(readButton(inputLB, nowUs, INVERT_LB)) report.buttons |= (1u << 4);
  if(readButton(inputRB, nowUs, INVERT_RB)) report.buttons |= (1u << 5);
  if(readButton(inputBack, nowUs, INVERT_BACK)) report.buttons |= (1u << 6);
  if(readButton(inputStart, nowUs, INVERT_START)) report.buttons |= (1u << 7);
  if(readButton(inputLS, nowUs, INVERT_LS)) report.buttons |= (1u << 8);
  if(readButton(inputRS, nowUs, INVERT_RS)) report.buttons |= (1u << 9);

  bool dpadUp = readButton(inputDpadUp, nowUs, INVERT_DPAD_UP);
  bool dpadDown = readButton(inputDpadDown, nowUs, INVERT_DPAD_DOWN);
  bool dpadLeft = readButton(inputDpadLeft, nowUs, INVERT_DPAD_LEFT);
  bool dpadRight = readButton(inputDpadRight, nowUs, INVERT_DPAD_RIGHT);
  report.hat = composeHat(dpadUp, dpadDown, dpadLeft, dpadRight);

  CustomGamepad.send(report);

#if DEBUG_SERIAL
  if((uint32_t)(nowMs - lastDebugMs) >= 100) {
    lastDebugMs = nowMs;
    Serial.print("BTN=");
    Serial.print(report.buttons, HEX);
    Serial.print(" HAT=");
    Serial.print(report.hat);
    Serial.print(" LX=");
    Serial.print(report.x);
    Serial.print(" LY=");
    Serial.println(report.y);
  }
#endif
}
