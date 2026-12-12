#include <Arduino.h>
#include <esp_arduino_version.h>
#include <cstdlib>
#include <cstring>
#include <cctype>
#include "control.hpp"

// Adaptacion del controlador propio del Equipo 9 para ESP32.
// Validacion del nucleo en PC; montaje ESP32 pendiente de validacion fisica.
namespace {
constexpr int ADC_PIN=34, IN_A=25, IN_B=26, EN=27, CHANNEL=0;
constexpr float divider=0.60f, sensorMvPerA=185.0f;
constexpr unsigned long sampleMs=40, plotMs=250, timeoutMs=30000;
torque::Controller controller;
float zeroMv=0, target=0, kt=0;
bool adcOk=false, pwmOk=false;
int direction=1;
unsigned long sampleAt=0, plotAt=0, startAt=0;
char line[64];
unsigned int length=0;
bool overflow=false;

void duty(int value) {
  if (!pwmOk) return;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(EN,value);
#else
  ledcWrite(CHANNEL,value);
#endif
}
void stop() {
  duty(0);
  digitalWrite(IN_A,LOW); digitalWrite(IN_B,LOW);
  controller.stop(); target=0;
}
float sampleMv() {
  unsigned long total=0;
  for (int n=0;n<32;++n) total+=analogReadMilliVolts(ADC_PIN);
  return total/32.0f;
}
void calibrate() {
  stop();
  delay(350);
  float total=0;
  for (int n=0;n<16;++n) { total+=sampleMv(); delay(2); }
  zeroMv=total/16;
  adcOk=zeroMv>=1100 && zeroMv<=1900;
  controller.reset();
  Serial.printf("Cero ADC: %.2f mV; %s\n",zeroMv,adcOk?"OK":"REVISAR SENSOR");
}
bool number(const char* s,float& v) {
  char* end=nullptr;
  v=strtof(s,&end);
  return end!=s && *end==0 && std::isfinite(v);
}
void beginCurrent(float signedA) {
  stop();
  if (!pwmOk || !adcOk || controller.fault || std::fabs(signedA)>torque::maxCurrent) {
    Serial.println("Orden rechazada: sensor, fallo o corriente fuera de rango"); return;
  }
  if (signedA==0) return;
  direction=signedA<0?-1:1;
  target=std::fabs(signedA);
  startAt=millis();
  digitalWrite(IN_A,direction>0?HIGH:LOW);
  digitalWrite(IN_B,direction>0?LOW:HIGH);
}
void command(const char* s) {
  float v=0;
  if (!strcmp(s,"HALT") || !strcmp(s,"0")) { stop(); return; }
  if (!strcmp(s,"ZERO_I") || !strcmp(s,"WIPE")) {
    if (!strcmp(s,"WIPE")) kt=0;
    calibrate(); return;
  }
  if (!strcmp(s,"AUTO_KT")) {
    stop();
    Serial.println("Medir torque y corriente en equilibrio independiente; introducir Kt con SET_KT. No se infiere Kt de la corriente ordenada.");
    return;
  }
  if (!strncmp(s,"SET_KT:",7) && number(s+7,v) && v>0 && v<=5) {
    stop(); kt=v; Serial.println("Kt configurada por operador; verificar origen"); return;
  }
  if (!strncmp(s,"SET_AMP:",8) && number(s+8,v)) { beginCurrent(v); return; }
  if (!strncmp(s,"SET_PAR:",8) && number(s+8,v) && kt>0) { beginCurrent(v/kt); return; }
  Serial.println("HALT | ZERO_I | WIPE | SET_KT:x | SET_AMP:x | SET_PAR:x");
}
void serialInput() {
  // Limitar trabajo por iteracion; no bloquear esperando el fin de linea.
  for(int n=0;n<64 && Serial.available();++n) {
    char ch=static_cast<char>(Serial.read());
    if(ch=='\n'||ch=='\r') {
      if(length && !overflow) { line[length]=0; command(line); }
      length=0; overflow=false;
    } else if(length<sizeof(line)-1 && !overflow) {
      line[length++]=static_cast<char>(toupper(static_cast<unsigned char>(ch)));
    } else overflow=true;
  }
}
void control(unsigned long now) {
  const float mv=sampleMv();
  if (!adcOk || mv<100 || mv>3000 || !std::isfinite(mv)) {
    controller.fault=true; stop(); return;
  }
  if(target>0 && now-startAt>=timeoutMs) stop();
  int p=controller.tick(target,(mv-zeroMv)/(divider*sensorMvPerA));
  if(controller.fault) { stop(); return; }
  duty(p);
}
void publish() {
  float signedI=controller.filtered*direction;
  Serial.printf(">Corriente_Medida_A:%.4f\n",signedI);
  Serial.printf(">Corriente_Objetivo_A:%.4f\n",target*direction);
  Serial.printf(">PWM_Aplicado:%d\n",controller.pwm*direction);
  Serial.printf(">Kt_Calculado:%.5f\n",kt);
  if(kt>0) {
    Serial.printf(">Torque_Estimado_Nm:%.5f\n",torque::estimate(kt,signedI));
    Serial.printf(">Torque_Objetivo_Nm:%.5f\n",torque::estimate(kt,target*direction));
  }
}
}
void setup() {
  pinMode(IN_A,OUTPUT); pinMode(IN_B,OUTPUT); pinMode(EN,OUTPUT);
  digitalWrite(IN_A,LOW); digitalWrite(IN_B,LOW); digitalWrite(EN,LOW);
  Serial.begin(115200);
  analogReadResolution(12);
  analogSetPinAttenuation(ADC_PIN,ADC_11db);
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  pwmOk=ledcAttach(EN,20000,8);
#else
  pwmOk=ledcSetup(CHANNEL,20000,8)>0;
  if(pwmOk) ledcAttachPin(EN,CHANNEL);
#endif
  calibrate(); sampleAt=plotAt=millis();
}
void loop() {
  serialInput();
  unsigned long now=millis();
  if(now-sampleAt>=sampleMs) { sampleAt=now; control(now); }
  if(now-plotAt>=plotMs) { plotAt=now; publish(); }
}
