#include <Arduino.h>
#include "config.h"
#include <HID.h>

typedef struct __attribute__((packed)) {
  uint16_t buttons;
  uint8_t  hat;
  int16_t  x;
  int16_t  y;
  int16_t  rx;
  int16_t  ry;
  int16_t  z;
  int16_t  rz;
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
  void send(const GamepadReport_t& r) {
    HID().SendReport(REPORT_ID_GAMEPAD, &r, sizeof(r));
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

static inline uint16_t clampU16(uint16_t v, uint16_t lo, uint16_t hi){
  if(v<lo) return lo;
  if(v>hi) return hi;
  return v;
}

static inline int16_t applyDeadband(int16_t v){
  if(abs(v) < DEADBAND_VALUE) return 0;
  return v;
}

static int16_t pwmToAxis(uint16_t us){
  us = clampU16(us, SERVO_MIN_US, SERVO_MAX_US);
  long v = map((long)us, SERVO_MIN_US, SERVO_MAX_US, -32767L, 32767L);
  if(INVERT_AXIS) v = -v;
  return applyDeadband((int16_t)v);
}

static void initPwmInput(PwmInputState& input, uint8_t pin, uint32_t nowUs){
  input.pin = pin;
  input.lastLevel = digitalRead(pin);
  input.riseUs = nowUs;
  input.pulseUs = SERVO_NEUTRAL_US;
  input.lastValidUs = 0;
}

static void updatePwmInput(PwmInputState& input, uint32_t nowUs){
  bool level = digitalRead(input.pin);

  if(!input.lastLevel && level){
    input.riseUs = nowUs;
  } else if(input.lastLevel && !level){
    uint32_t pulseWidthUs = nowUs - input.riseUs;
    if(pulseWidthUs >= SERVO_VALID_MIN_US && pulseWidthUs <= SERVO_VALID_MAX_US){
      input.pulseUs = (uint16_t)pulseWidthUs;
      input.lastValidUs = nowUs;
    }
  }

  input.lastLevel = level;
}

static uint16_t getPulseOrNeutral(const PwmInputState& input, uint32_t nowUs){
  if(input.lastValidUs == 0 || (nowUs - input.lastValidUs) > SIGNAL_LOSS_TIMEOUT_US){
    return SERVO_NEUTRAL_US;
  }
  return input.pulseUs;
}

static PwmInputState inputLX{};
static PwmInputState inputLY{};
static PwmInputState inputRY{};
static uint32_t lastReportMs = 0;
static uint32_t lastDebugMs = 0;

void setup(){
  Serial.begin(115200);
  pinMode(PWM_PIN_LX,INPUT_PULLUP);
  pinMode(PWM_PIN_LY,INPUT_PULLUP);
  pinMode(PWM_PIN_RY,INPUT_PULLUP);

  uint32_t nowUs = micros();
  initPwmInput(inputLX, PWM_PIN_LX, nowUs);
  initPwmInput(inputLY, PWM_PIN_LY, nowUs);
  initPwmInput(inputRY, PWM_PIN_RY, nowUs);
}

void loop(){
  uint32_t nowUs = micros();
  updatePwmInput(inputLX, nowUs);
  updatePwmInput(inputLY, nowUs);
  updatePwmInput(inputRY, nowUs);

  uint32_t nowMs = millis();
  if((uint32_t)(nowMs - lastReportMs) < REPORT_INTERVAL_MS){
    return;
  }
  lastReportMs = nowMs;

  uint16_t us8  = getPulseOrNeutral(inputLX, nowUs);
  uint16_t us9  = getPulseOrNeutral(inputLY, nowUs);
  uint16_t us10 = getPulseOrNeutral(inputRY, nowUs);

  int16_t axX = pwmToAxis(us8);
  int16_t axY = pwmToAxis(us9);
  int16_t axR = pwmToAxis(us10);

  GamepadReport_t r{};
  r.buttons=0;
  r.hat=8;

  r.x=axX;
  r.y=axY;

  r.ry=axR;
  r.z=axR;
  r.rx=MIRROR_PIN10_TO_RX ? axR : 0;
  r.rz=0;

  // --- Virtual Buttons ---
  const int16_t threshold = (int16_t)(32767L * VIRTUAL_BUTTON_THRESHOLD_PERCENT / 100L);

  if(axX < -threshold) r.buttons |= (1u << 0);
  if(axX >  threshold) r.buttons |= (1u << 1);
  if(axY < -threshold) r.buttons |= (1u << 2);
  if(axY >  threshold) r.buttons |= (1u << 3);

  CustomGamepad.send(r);

#if DEBUG_SERIAL
  if((uint32_t)(nowMs - lastDebugMs) >= 100){
    lastDebugMs = nowMs;
    Serial.print("BTN=");
    Serial.println(r.buttons, HEX);
  }
#endif
}
