#include <Arduino.h>
#include <math.h>
#include <stdlib.h>

// MICROROBOTICA / EQUIPO 9 / TERCER PARCIAL
// Arduino Mega 2560 + L298N + ACS712-05B
// Control PI de corriente, estimacion de torque y Teleplot.
// ATENCION: Kt se mide; no se inventa.

const byte ENA = 5;             // PWM L298N, sin jumper ENA
const byte IN1 = 8;
const byte IN2 = 10;
const byte SENSOR = A1;         // ACS712 OUT
const float VREF = 5.0f;       // Referencia nominal del ADC (5 V)
const float SENS_V_A = 0.185f; // ACS712 de 5 A, 185 mV/A
const float A_POR_ADC = VREF / (1023.0f * SENS_V_A);

// Limites provisionales para pruebas con eje libre.
// NO equivalen a proteccion fisica contra corto o bloqueo.
const int PWM_MAXIMO = 120;
const int RAMPA_PWM_POR_CICLO = 12;
const float LIMITE_CORRIENTE_A = 0.50f; // disparo por medicion
const float OBJETIVO_MIN_A = 0.04f;
const float OBJETIVO_MAX_A = 0.20f;
const unsigned long PERIODO_CONTROL_MS = 40;
const unsigned long PERIODO_GRAFICAS_MS = 250;
const unsigned long DURACION_PI_MS = 500; // 0.5 s: valor cargado en Mega para prueba controlada
const unsigned long DURACION_PRUEBA_MS = 1000;

// Parametros iniciales: deben sintonizarse con mediciones reales.
const float KP = 150.0f;    // PWM/A
const float KI = 80.0f;     // PWM/(A*s)
const float PWM_BASE = 75.0f;

float offsetADC = 512.0f;
float adcActual = 512.0f;
float corrienteCrudaA = 0.0f;
float corrienteMedidaA = 0.0f;
float corrienteObjetivoA = 0.0f;
float Kt = 0.0f;                  // N*m/A, SIN VALOR HASTA MEDIR
float integralPWM = 0.0f;
int pwmActual = 0;
bool sensorValido = false;
bool falla = false;
bool grafica = false;
bool filtroListo = false;

enum Modo { DETENIDO, PRUEBA_PWM, PI_CORRIENTE };
Modo modo = DETENIDO;
unsigned long inicioModoMs = 0;
unsigned long ultimoControlMs = 0;
unsigned long ultimaGraficaMs = 0;
char comando[32];
byte indice = 0;

// Registro en memoria. Nunca se escribe por Serial durante los 500 ms.
const byte MAX_MUESTRAS_PI = 24;
struct MuestraPI {
  uint16_t tiempoMs;
  float medidaA;
  float objetivoA;
  byte pwm;
};
MuestraPI muestrasPI[MAX_MUESTRAS_PI];
byte totalMuestrasPI = 0;
bool registroPendiente = false;
bool ensayoConCarga50g = false; // A0 libre, A1 carga: etiqueta manual

void aplicarPWM(int pwm) {
  pwm = constrain(pwm, 0, PWM_MAXIMO);
  if (pwm == 0) {
    analogWrite(ENA, 0); // deshabilita puente: motor libre, NO freno activo
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, LOW);
  } else {
    // Giro antihorario visto desde la caratula del montaje:
    // se opone al torque gravitacional con el brazo hacia las 3.
    digitalWrite(IN1, LOW);
    digitalWrite(IN2, HIGH);
    analogWrite(ENA, pwm);
  }
  pwmActual = pwm;
}

void detener() {
  bool eraPI = (modo == PI_CORRIENTE);
  aplicarPWM(0);
  modo = DETENIDO;
  integralPWM = 0;
  if (eraPI && totalMuestrasPI > 0) registroPendiente = true;
}

// Se llama tras el ajuste del PWM o antes de detener; no transmite nada.
void guardarMuestraPI() {
  if (modo != PI_CORRIENTE || totalMuestrasPI >= MAX_MUESTRAS_PI) return;
  MuestraPI &m = muestrasPI[totalMuestrasPI++];
  unsigned long t = millis() - inicioModoMs;
  m.tiempoMs = (uint16_t)min(t, 65535UL);
  m.medidaA = corrienteMedidaA;
  m.objetivoA = corrienteObjetivoA;
  m.pwm = (byte)pwmActual;
}

void calibrarCero() {
  detener();
  Serial.println(F("Calibrando con 12 V del motor APAGADOS..."));
  delay(300);
  float suma = 0;
  for (int i = 0; i < 500; ++i) {
    suma += analogRead(SENSOR);
    delay(2);
  }
  offsetADC = suma / 500.0f;
  sensorValido = (offsetADC >= 400.0f && offsetADC <= 625.0f);
  corrienteCrudaA = 0;
  corrienteMedidaA = 0;
  filtroListo = false;
  Serial.print(F("Offset_ADC: "));
  Serial.println(offsetADC, 2);
  Serial.print(F("Voltaje_cero_V: "));
  Serial.println(offsetADC * VREF / 1023.0f, 3);
  if (!sensorValido) {
    falla = true;
    Serial.println(F("FALLA: verificar ACS712, OUT/A1 y GND; reiniciar tras corregir"));
  } else {
    Serial.println(F("Calibracion inicial correcta"));
  }
}

void medirCorriente() {
  unsigned long suma = 0;
  for (byte i = 0; i < 64; ++i) suma += analogRead(SENSOR);
  adcActual = suma / 64.0f;
  // Solo se usa un sentido de giro: magnitud de la corriente de motor.
  // No es corriente RMS; el PWM introduce ondulaciones y posibles sesgos.
  corrienteCrudaA = fabsf((adcActual - offsetADC) * A_POR_ADC);
  if (!filtroListo) {
    corrienteMedidaA = corrienteCrudaA;
    filtroListo = true;
  } else {
    corrienteMedidaA += 0.28f * (corrienteCrudaA - corrienteMedidaA);
  }
}

void enviarGraficas() {
  Serial.print(F(">Corriente_Medida_A:"));
  Serial.println(corrienteMedidaA, 4);
  Serial.print(F(">Corriente_Objetivo_A:"));
  Serial.println(modo == PI_CORRIENTE ? corrienteObjetivoA : 0.0f, 4);
  Serial.print(F(">PWM:"));
  Serial.println(pwmActual);
  // No mostramos torque falso sin Kt medido.
  if (Kt > 0.0f) {
    Serial.print(F(">Torque_Estimado_Nm:"));
    Serial.println(Kt * corrienteMedidaA, 5);
    Serial.print(F(">Torque_Objetivo_Nm:"));
    Serial.println(modo == PI_CORRIENTE ? Kt * corrienteObjetivoA : 0.0f, 5);
  }
}

// La exportacion ocurre despues de apagar el motor.
void volcarRegistroPI() {
  if (!registroPendiente || modo != DETENIDO) return;
  registroPendiente = false;
  const __FlashStringHelper *etiqueta = ensayoConCarga50g
      ? F("CARGA_50G") : F("SIN_CARGA");
  Serial.println(F("\n=== REGISTRO PI (MOTOR DETENIDO) ==="));
  Serial.print(F("Ensayo: ")); Serial.println(etiqueta);
  Serial.println(F("CSV:ensayo,t_ms,I_medida_A,I_objetivo_A,PWM"));
  float sumaI = 0.0f, sumaErrorAbs = 0.0f;
  for (byte n = 0; n < totalMuestrasPI; ++n) {
    const MuestraPI &m = muestrasPI[n];
    sumaI += m.medidaA;
    sumaErrorAbs += fabsf(m.objetivoA - m.medidaA);
    Serial.print(F("CSV:"));
    Serial.print(etiqueta); Serial.print(',');
    Serial.print(m.tiempoMs); Serial.print(',');
    Serial.print(m.medidaA, 4); Serial.print(',');
    Serial.print(m.objetivoA, 4); Serial.print(',');
    Serial.println((int)m.pwm);
    // Graficas diferidas: el tiempo exacto esta en CSV, no en Teleplot.
    if (ensayoConCarga50g) {
      Serial.print(F(">PI_Carga50g_I_A:")); Serial.println(m.medidaA, 4);
      Serial.print(F(">PI_Carga50g_PWM:")); Serial.println((int)m.pwm);
    } else {
      Serial.print(F(">PI_Libre_I_A:")); Serial.println(m.medidaA, 4);
      Serial.print(F(">PI_Libre_PWM:")); Serial.println((int)m.pwm);
    }
    Serial.print(F(">PI_I_Objetivo_A:")); Serial.println(m.objetivoA, 4);
  }
  if (totalMuestrasPI > 0) {
    Serial.print(F("RESUMEN: N=")); Serial.print(totalMuestrasPI);
    Serial.print(F(" I_media_A=")); Serial.print(sumaI / totalMuestrasPI, 4);
    Serial.print(F(" error_abs_medio_A="));
    Serial.println(sumaErrorAbs / totalMuestrasPI, 4);
  }
  Serial.println(F("FIN_REGISTRO_PI"));
}

void mostrarMenu() {
  Serial.println(F("\n==== MICROBOTICA: TORQUE / CORRIENTE ===="));
  Serial.println(F("M   menu    E estado    C calibrar cero (motor sin energia)"));
  Serial.println(F("B   prueba PWM 120 por 1 s (eje libre)"));
  Serial.println(F("K0.05  asignar Kt REAL en N*m/A (ejemplo de sintaxis)"));
  Serial.println(F("I0.08  corriente objetivo 0.08 A (prueba sin Kt)"));
  Serial.println(F("T0.01  torque objetivo 0.01 N*m (requiere Kt)"));
  Serial.println(F("A0  etiquetar SIN carga   A1 con carga 50 g"));
  Serial.println(F("P   iniciar PI por hasta 0.5 s    0 detener"));
  Serial.println(F("R   repetir exportacion del ultimo ensayo"));
  Serial.println(F("Al terminar P exporta CSV + Teleplot automaticamente"));
  Serial.println(F("G   graficas Teleplot ON         S graficas OFF"));
  Serial.println(F("9600 baudios; enviar comando con nueva linea"));
  Serial.println(F("NO frenar eje con la mano. Proteccion fisica indispensable."));
  Serial.println(F("============================================="));
}

void estado() {
  Serial.print(F("ADC=")); Serial.print(adcActual, 2);
  Serial.print(F(" offset=")); Serial.print(offsetADC, 2);
  Serial.print(F(" I_A=")); Serial.print(corrienteMedidaA, 4);
  Serial.print(F(" Iobj_A=")); Serial.print(corrienteObjetivoA, 4);
  Serial.print(F(" Kt=")); Serial.print(Kt, 6);
  Serial.print(F(" PWM=")); Serial.print(pwmActual);
  Serial.print(F(" Modo=")); Serial.print((int)modo);
  Serial.print(F(" Fallo=")); Serial.println(falla ? 1 : 0);
}

void comandoRecibido(const char* s) {
  char c = s[0];
  if (c == '0' && s[1] == '\0') {
    detener(); Serial.println(F("Motor detenido")); return;
  }
  if (c == 'M' || c == 'm') {
    grafica = false; mostrarMenu(); return;
  }
  if (c == 'S' || c == 's') {
    grafica = false; Serial.println(F("Graficas pausadas")); mostrarMenu(); return;
  }
  if (c == 'G' || c == 'g') {
    grafica = true; ultimaGraficaMs = millis();
    Serial.println(F("Graficas activadas")); return;
  }
  if (c == 'E' || c == 'e') { estado(); return; }
  if (c == 'R' || c == 'r') {
    if (modo != DETENIDO) { Serial.println(F("Detener antes de R")); return; }
    if (!totalMuestrasPI) { Serial.println(F("Sin registro PI")); return; }
    registroPendiente = true;
    return;
  }
  if (c == 'A' || c == 'a') {
    if (modo != DETENIDO || (s[1] != '0' && s[1] != '1') || s[2] != 0) {
      Serial.println(F("Usar A0 (libre) o A1 (50 g), con motor detenido")); return;
    }
    ensayoConCarga50g = (s[1] == '1');
    Serial.println(ensayoConCarga50g ? F("Ensayo: CARGA_50G")
                                     : F("Ensayo: SIN_CARGA"));
    return;
  }
  if (falla || !sensorValido) {
    Serial.println(F("BLOQUEADO. Desenergizar y revisar el sensor/proteccion."));
    return;
  }
  if (c == 'C' || c == 'c') {
    if (modo != DETENIDO) { Serial.println(F("Detener con 0 antes de C")); return; }
    calibrarCero(); return;
  }
  if (c == 'K' || c == 'k') {
    if (modo != DETENIDO) { Serial.println(F("Detener antes de cambiar Kt")); return; }
    float v = atof(s + 1);
    if (!isfinite(v) || v <= 0 || v > 10.0f) { Serial.println(F("Kt invalido")); return; }
    Kt = v;
    Serial.print(F("Kt registrado N*m/A: ")); Serial.println(Kt, 6);
    return;
  }
  if (c == 'I' || c == 'i') {
    if (modo != DETENIDO) { Serial.println(F("Detener antes de ajustar I")); return; }
    float v = atof(s + 1);
    if (!isfinite(v) || v < OBJETIVO_MIN_A || v > OBJETIVO_MAX_A) {
      Serial.println(F("I fuera de rango 0.04 a 0.20 A")); return;
    }
    corrienteObjetivoA = v;
    Serial.print(F("I objetivo A: ")); Serial.println(corrienteObjetivoA, 4);
    return;
  }
  if (c == 'T' || c == 't') {
    if (modo != DETENIDO) { Serial.println(F("Detener antes de ajustar torque")); return; }
    if (Kt <= 0.0f) { Serial.println(F("Primero medir y configurar Kt")); return; }
    float tau = atof(s + 1);
    float i = tau / Kt;
    if (!isfinite(i) || i < OBJETIVO_MIN_A || i > OBJETIVO_MAX_A) {
      Serial.println(F("Torque fuera del rango seguro de corriente de prueba")); return;
    }
    corrienteObjetivoA = i;
    Serial.print(F("Torque objetivo N*m: ")); Serial.println(tau, 5);
    Serial.print(F("I objetivo A: ")); Serial.println(i, 4);
    return;
  }
  if (c == 'B' || c == 'b') {
    if (modo != DETENIDO) { Serial.println(F("Ya esta en movimiento")); return; }
    inicioModoMs = millis();
    modo = PRUEBA_PWM;
    aplicarPWM(PWM_MAXIMO);
    Serial.println(F("Prueba PWM iniciada; termina en 1 s"));
    return;
  }
  if (c == 'P' || c == 'p') {
    if (modo != DETENIDO || corrienteObjetivoA < OBJETIVO_MIN_A) {
      Serial.println(F("Detener y definir I o T antes de P")); return;
    }
    integralPWM = 0;
    totalMuestrasPI = 0;
    registroPendiente = false;
    modo = PI_CORRIENTE;
    inicioModoMs = millis();
    aplicarPWM(0);
    Serial.println(F("PI iniciado (maximo 0.5 segundos)"));
    return;
  }
  Serial.println(F("Comando no reconocido. Enviar M"));
}

void recibirComandos() {
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (indice) {
        comando[indice] = '\0';
        comandoRecibido(comando);
        indice = 0;
      }
    } else if (indice < sizeof(comando) - 1) {
      comando[indice++] = c;
    }
  }
}

void controlMotor(float dt) {
  medirCorriente();
  if (modo == DETENIDO) return;

  if (adcActual < 350.0f || adcActual > 675.0f ||
      corrienteCrudaA > LIMITE_CORRIENTE_A) {
    guardarMuestraPI();
    detener();
    falla = true;
    Serial.println(F("FALLO: corriente/sensor fuera de limites. CORTAR 12V."));
    return;
  }

  if (millis() - inicioModoMs >=
      (modo == PI_CORRIENTE ? DURACION_PI_MS : DURACION_PRUEBA_MS)) {
    guardarMuestraPI();
    detener();
    Serial.println(F("Prueba terminada, motor detenido"));
    return;
  }
  if (modo == PRUEBA_PWM) return;

  float error = corrienteObjetivoA - corrienteMedidaA;
  float candidata = constrain(integralPWM + KI * error * dt, -55.0f, 45.0f);
  float anticipada = PWM_BASE + KP * error + candidata;
  // Anti-windup: no acumular si empeora una saturacion.
  if (!((anticipada > PWM_MAXIMO && error > 0) ||
        (anticipada < 0 && error < 0))) {
    integralPWM = candidata;
  }
  float salida = constrain(PWM_BASE + KP * error + integralPWM,
                          0.0f, (float)PWM_MAXIMO);
  int proximo = (int)(salida + 0.5f);
  proximo = constrain(proximo, pwmActual - RAMPA_PWM_POR_CICLO,
                     pwmActual + RAMPA_PWM_POR_CICLO);
  aplicarPWM(proximo);
  guardarMuestraPI();
}

void setup() {
  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(SENSOR, INPUT);
  detener();
  Serial.begin(9600);
  delay(800);
  calibrarCero();
  mostrarMenu();
  ultimoControlMs = millis();
  ultimaGraficaMs = millis();
}

void loop() {
  recibirComandos();
  unsigned long ahora = millis();
  if (ahora - ultimoControlMs >= PERIODO_CONTROL_MS) {
    float dt = (ahora - ultimoControlMs) * 0.001f;
    ultimoControlMs = ahora;
    controlMotor(constrain(dt, 0.001f, 0.2f));
  }
  if (registroPendiente && modo == DETENIDO) {
    volcarRegistroPI();
    ultimaGraficaMs = millis();
  }
  if (grafica && modo != PI_CORRIENTE &&
      millis() - ultimaGraficaMs >= PERIODO_GRAFICAS_MS) {
    ultimaGraficaMs = millis();
    enviarGraficas();
  }
}