#pragma once
#include <cmath>

namespace torque {
constexpr float kp = 150.0f, ki = 160.0f;
constexpr float maxCurrent = 0.20f, tripCurrent = 0.50f;
constexpr int maxPwm = 120, ramp = 12;
constexpr float dt = 0.04f;
inline float bound(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float estimate(float kt, float amps) { return kt * amps; }
struct Controller {
  float integral = 0, filtered = 0;
  int pwm = 0;
  bool fault = false, ready = false;
  void stop() { integral = 0; pwm = 0; }
  void reset() { stop(); filtered = 0; ready = false; fault = false; }
  int tick(float target, float measured) {
    if (!std::isfinite(measured) || std::fabs(measured) > tripCurrent) { fault = true; stop(); return 0; }
    float actual = std::fabs(measured);
    filtered = ready ? filtered + 0.28f * (actual - filtered) : actual;
    ready = true;
    if (fault || !std::isfinite(target) || target <= 0 || target > maxCurrent) { stop(); return 0; }
    float error = target - filtered;
    float candidate = bound(integral + ki * error * dt, -maxPwm, maxPwm);
    float proposed = kp * error + candidate;
    if (!((proposed > maxPwm && error > 0) || (proposed < 0 && error < 0))) integral = candidate;
    float output = bound(kp * error + integral, 0, maxPwm);
    pwm = static_cast<int>(bound(std::round(output), pwm - ramp, pwm + ramp));
    return pwm;
  }
};
}
