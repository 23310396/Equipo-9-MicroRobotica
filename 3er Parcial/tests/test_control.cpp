#include "../control.hpp"
#include <cassert>
#include <cstdio>
#include <limits>
int main() {
  torque::Controller c;
  assert(std::fabs(torque::currentFromMv(1511.1f,1500)-0.1f)<0.00001f);
  assert(torque::validZero(1500)&&!torque::validZero(900));
  assert(torque::validKt(0.3334f)&&!torque::validKt(0));
  assert(std::fabs(torque::estimate(0.3334f,0.1f)-0.03334f)<0.000001f);
  assert(std::fabs(torque::rampTarget(0.12f,4,2)-0.06f)<0.000001f);
  assert(torque::rampTarget(0.12f,4,5)==0.12f);
  int old=0;
  for(int n=0;n<500;++n) { int p=c.tick(0.2f,0); assert(p>=0&&p<=120&&std::abs(p-old)<=12); old=p; }
  assert(c.pwm==120 && c.integral<=120);
  assert(c.tick(0,0)==0);
  assert(c.fixed(60,0)==12);
  assert(c.fixed(60,0.51f)==0&&c.fault);
  assert(c.tick(0.1f,0)==0);
  c.reset(); assert(c.tick(0.21f,0)==0);
  assert(c.tick(0.1f,std::numeric_limits<float>::quiet_NaN())==0&&c.fault);
  puts("PASS: conversion, calibration range, Kt, ramp, saturation, slew, stop, fixed mode, fault latch, invalid input");
}
