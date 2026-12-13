#include <Arduino.h>
#include <esp_arduino_version.h>
#include <Preferences.h>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include "control.hpp"

namespace {
constexpr int ADC_PIN=34, IN_A=25, IN_B=26, EN=27, CHANNEL=0;
constexpr unsigned long sampleMs=40, plotMs=250, timeoutMs=30000;
constexpr float divider=0.60f;
enum class Mode { Idle, PI, Ramp, Fixed };
Mode mode=Mode::Idle;
torque::Controller controller;
Preferences memory;
float zeroMv=0, target=0, kt=0, rampEnd=0, rampSeconds=0;
bool adcOk=false,pwmOk=false,storageOk=false;
int direction=1,fixedDuty=0;
unsigned long sampleAt=0,plotAt=0,startAt=0;
char line[64]; unsigned int length=0; bool overflow=false;
void duty(int value) {
  if (!pwmOk) return;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(EN,value);
#else
  ledcWrite(CHANNEL,value);
#endif
}
void stop() {
  duty(0); digitalWrite(IN_A,LOW); digitalWrite(IN_B,LOW);
  controller.stop(); target=0; mode=Mode::Idle;
}
float sampleMv() {
  unsigned long total=0;
  for (int n=0;n<32;++n) total+=analogReadMilliVolts(ADC_PIN);
  return total/32.0f;
}
void calibrate() {
  stop(); delay(350);
  float total=0;
  for (int n=0;n<16;++n) { total+=sampleMv(); delay(2); }
  zeroMv=total/16; adcOk=torque::validZero(zeroMv);
  controller.reset();
  Serial.printf("Cero ADC: %.2f mV; %s\n",zeroMv,adcOk?"OK":"REVISAR SENSOR");
}
bool number(const char* s,float& v) {
  char* end=nullptr; v=strtof(s,&end);
  return end!=s && *end==0 && std::isfinite(v);
}
void begin(Mode next,float signedValue,float duration=0) {
  stop();
  if(!pwmOk||!adcOk||controller.fault||!std::isfinite(signedValue)) { Serial.println("Orden rechazada"); return; }
  float limit=next==Mode::Fixed?torque::maxPwm:torque::maxCurrent;
  if(std::fabs(signedValue)>limit||signedValue==0) { Serial.println("Consigna fuera de rango o cero"); return; }
  direction=signedValue<0?-1:1;
  if(next==Mode::Fixed) fixedDuty=static_cast<int>(std::round(std::fabs(signedValue)));
  else if(next==Mode::Ramp) { rampEnd=std::fabs(signedValue); rampSeconds=duration; }
  else target=std::fabs(signedValue);
  mode=next; startAt=millis();
  digitalWrite(IN_A,direction>0?HIGH:LOW); digitalWrite(IN_B,direction>0?LOW:HIGH);
}
void command(char* s) {
  float v=0;
  if(!strcmp(s,"HALT")||!strcmp(s,"0")) { stop(); return; }
  if(!strcmp(s,"ZERO_I")) { calibrate(); return; }
  if(!strcmp(s,"WIPE")) { stop(); kt=0; if(storageOk) memory.clear(); calibrate(); return; }
  if(!strcmp(s,"SAVE")) {
    stop();
    if(!storageOk||!adcOk||!torque::validKt(kt)) { Serial.println("Faltan parametros validos"); return; }
    bool ok=memory.putFloat("kt",kt)==sizeof(float) && memory.putFloat("zero",zeroMv)==sizeof(float);
    Serial.println(ok?"Parametros guardados":"Error de memoria"); return;
  }
  if(!strcmp(s,"AUTO_KT")) { stop(); Serial.println("Medir torque y corriente independientes; configurar Kt con SET_KT"); return; }
  if(!strncmp(s,"SET_KT:",7)&&number(s+7,v)&&torque::validKt(v)) { stop(); kt=v; return; }
  if(!strncmp(s,"SET_AMP:",8)&&number(s+8,v)) { begin(Mode::PI,v); return; }
  if(!strncmp(s,"SET_PAR:",8)&&number(s+8,v)&&torque::validKt(kt)) { begin(Mode::PI,v/kt); return; }
  if(!strncmp(s,"PWM:",4)&&number(s+4,v)) { begin(Mode::Fixed,v); return; }
  if(!strncmp(s,"RAMP:",5)&&torque::validKt(kt)) {
    char* sep=strchr(s+5,':'); float seconds=0;
    if(sep) { *sep=0; if(number(s+5,v)&&number(sep+1,seconds)&&seconds>=0.04f&&seconds<=25) { begin(Mode::Ramp,v/kt,seconds); return; } }
  }
  Serial.println("HALT | ZERO_I | WIPE | SAVE | SET_KT:x | SET_AMP:x | SET_PAR:x | PWM:x | RAMP:Nm:s");
}
void serialInput() {
  for(int n=0;n<64&&Serial.available();++n) {
    char ch=static_cast<char>(Serial.read());
    if(ch=='\n'||ch=='\r') { if(length&&!overflow) { line[length]=0; command(line); } length=0; overflow=false; }
    else if(length<sizeof(line)-1&&!overflow) line[length++]=static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    else overflow=true;
  }
}
void control(unsigned long now) {
  float mv=sampleMv();
  if(!adcOk||mv<100||mv>3000||!std::isfinite(mv)) { controller.fault=true; stop(); return; }
  if(mode!=Mode::Idle && now-startAt>=timeoutMs) stop();
  float amps=torque::currentFromMv(mv,zeroMv,divider);
  if(mode==Mode::Ramp) target=torque::rampTarget(rampEnd,rampSeconds,(now-startAt)*0.001f);
  int p=mode==Mode::Fixed?controller.fixed(fixedDuty,amps):controller.tick(target,amps);
  if(controller.fault) { stop(); return; }
  duty(p);
}
void publish() {
  float signedI=controller.filtered*direction;
  Serial.printf(">Corriente_Medida_A:%.4f\n",signedI);
  Serial.printf(">Corriente_Objetivo_A:%.4f\n",target*direction);
  Serial.printf(">PWM_Aplicado:%d\n",controller.pwm*direction);
  Serial.printf(">Kt_Calculado:%.5f\n",kt);
  if(torque::validKt(kt)) {
    Serial.printf(">Torque_Estimado_Nm:%.5f\n",torque::estimate(kt,signedI));
    Serial.printf(">Torque_Objetivo_Nm:%.5f\n",torque::estimate(kt,target*direction));
  }
}
}
void setup() {
  pinMode(IN_A,OUTPUT); pinMode(IN_B,OUTPUT); pinMode(EN,OUTPUT);
  digitalWrite(IN_A,LOW); digitalWrite(IN_B,LOW); digitalWrite(EN,LOW);
  Serial.begin(115200); analogReadResolution(12); analogSetPinAttenuation(ADC_PIN,ADC_11db);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  pwmOk=ledcAttach(EN,20000,8);
#else
  pwmOk=ledcSetup(CHANNEL,20000,8)>0;
  if(pwmOk) ledcAttachPin(EN,CHANNEL);
#endif
  storageOk=memory.begin("torque9",false);
  if(storageOk) {
    float savedKt=memory.getFloat("kt",0), savedZero=memory.getFloat("zero",0);
    if(torque::validKt(savedKt)) kt=savedKt;
    if(torque::validZero(savedZero)) Serial.printf("Offset anterior: %.2f mV\n",savedZero);
  }
  // Recalibrar cero en cada arranque para compensar deriva del sensor.
  calibrate(); sampleAt=plotAt=millis();
}
void loop() {
  serialInput(); unsigned long now=millis();
  if(now-sampleAt>=sampleMs) { sampleAt=now; control(now); }
  if(now-plotAt>=plotMs) { plotAt=now; publish(); }
}
