#include "../control.hpp"
#include <cassert>
#include <cstdio>
int main() {
  torque::Controller c;
  float current = 0, ref = 0.08f;
  // Hypothetical first-order plant, not a fitted model of the real motor.
  const float gain = 0.0025f, tau = 0.15f;
  for (int n=0;n<750;++n) {
    if(n==375) ref=0.12f;
    int p=c.tick(ref,current);
    assert(p>=0 && p<=torque::maxPwm);
    current += torque::dt/tau*(gain*p-current);
    if(n==374 || n==749) {
      std::printf("t=%.2f s ref=%.3f A measured=%.5f A torque=%.5f Nm PWM=%d\n",(n+1)*torque::dt,ref,current,torque::estimate(0.3334f,current),p);
      assert(std::fabs(ref-current)<0.005f);
    }
  }
  assert(c.tick(0,current)==0);
  assert(c.tick(0.1f,0.51f)==0 && c.fault);
  assert(c.tick(0.1f,0.0f)==0);
  c.reset();
  assert(c.tick(0.21f,0.0f)==0);
  puts("PASS: tracking, PWM bounds, stop, overcurrent latch, invalid target");
}
