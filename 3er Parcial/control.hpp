#pragma once
#include <cmath>

namespace torque {
constexpr float kp = 150.0f, ki = 160.0f;
constexpr float maxCurrent = 0.20f, tripCurrent = 0.50f;
constexpr int maxPwm = 120, ramp = 12;
constexpr float dt = 0.04f;
inline float bound(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float estimate(float kt, float amps) { return kt * amps; }
inline float currentFromMv(float mv, float zero, float ratio = 0.60f) {
  return (mv-zero)/(185.0f*ratio);
}
inline bool validKt(float kt) { return std::isfinite(kt) && kt > 0 && kt <= 5; }
inline bool validZero(float mv) { return std::isfinite(mv) && mv >= 1100 && mv <= 1900; }
struct Controller {
  float integral=0, filtered=0;
  int pwm=0;
  bool fault=false, ready=false;
  void stop() { integral=0; pwm=0; }
  void reset() { stop(); filtered=0; ready=false; fault=false; }
  bool sense(float measured) {
    if (!std::isfinite(measured) || std::fabs(measured)>tripCurrent) {
      fault=true; stop(); return false;
    }
    float actual=std::fabs(measured);
    filtered=ready ? filtered+0.28f*(actual-filtered) : actual;
    ready=true;
    return !fault;
  }
  int slew(float output) {
    output=bound(output,0,maxPwm);
    pwm=static_cast<int>(bound(std::round(output),pwm-ramp,pwm+ramp));
    return pwm;
  }
  int tick(float target,float measured) {
    if (!sense(measured) || !std::isfinite(target) || target<=0 || target>maxCurrent) { stop(); return 0; }
    float error=target-filtered;
    float candidate=bound(integral+ki*error*dt,-maxPwm,maxPwm);
    float proposed=kp*error+candidate;
    if (!((proposed>maxPwm && error>0)||(proposed<0 && error<0))) integral=candidate;
    return slew(kp*error+integral);
  }
  int fixed(int duty,float measured) {
    if (!sense(measured) || duty<=0 || duty>maxPwm) { stop(); return 0; }
    integral=0; return slew(duty);
  }
};
inline float rampTarget(float end,float duration,float elapsed) {
  if (!std::isfinite(end)||!std::isfinite(duration)||duration<=0||!std::isfinite(elapsed)) return 0;
  return end*bound(elapsed/duration,0,1);
}
}
