#include <Arduino.h>
#include <math.h>

// ==========================================
// PARAMETROS MECANICOS Y CONSTANTES
// ==========================================
const float PESO_KG = 0.019f;
const float BRAZO_M = 0.30f;
const float ACC_GRAV = 9.81f;
const float PAR_REFERENCIA_NM = PESO_KG * ACC_GRAV * BRAZO_M;

const float VALOR_KT_BASE = 0.22f;
float factorTorqueMotor = VALOR_KT_BASE;

// ==========================================
// CONFIGURACION DE SENALES Y PUENTES
// ==========================================
const uint8_t PIN_SHUNT_ADC = 34;
const uint8_t DIR_A_PIN = 25;
const uint8_t DIR_B_PIN = 26;
const uint8_t ENABLE_PWM_PIN = 27;

const uint8_t CANAL_SALIDA = 0;
const uint32_t FRECUENCIA_HZ = 20000;
const uint8_t BITS_RESOLUCION = 8;

// ==========================================
// ACONDICIONAMIENTO DE CORRIENTE (ACS712)
// ==========================================
const float GAIN_SENSOR = 0.185f;
const float VOLTAJE_REF = 3.3f;
const float CUENTAS_ADC = 4095.0f;

float ceroSensorV = 1.65f;
float ampSuavizada = 0.0f;
float parCalculadoNm = 0.0f;

// ==========================================
// REGULADOR PI DE CORRIENTE
// ==========================================
bool lazoHabilitado = false;
float parMetaNm = 0.0f;
float ampMetaA = 0.0f;

float gananciaP = 95.0f;
float gananciaI = 140.0f;
float acumuladorI = 0.0f;
const float TOPE_ACUMULADOR = 1.5f;

int pisoCicloUtil = 55;
int cicloUtilActivo = 0;

// ==========================================
// CADENCIA DE EJECUCION
// ==========================================
unsigned long marcaLazoMs = 0;
unsigned long marcaPlotMs = 0;
const unsigned long PASO_LAZO_MS = 10;
const unsigned long PASO_PLOT_MS = 50;

// ==========================================
// RUTINAS DE POTENCIA
// ==========================================
void escribirEtapaPotencia(int ordenPwm) {
  int magnitud = constrain(abs(ordenPwm), 0, 255);

  if (ordenPwm > 0) {
    digitalWrite(DIR_A_PIN, HIGH);
    digitalWrite(DIR_B_PIN, LOW);
    cicloUtilActivo = magnitud;
  } else if (ordenPwm < 0) {
    digitalWrite(DIR_A_PIN, LOW);
    digitalWrite(DIR_B_PIN, HIGH);
    cicloUtilActivo = -magnitud;
  } else {
    digitalWrite(DIR_A_PIN, LOW);
    digitalWrite(DIR_B_PIN, LOW);
    cicloUtilActivo = 0;
  }

  ledcWrite(CANAL_SALIDA, magnitud);
}

void corteInmediato() {
  lazoHabilitado = false;
  parMetaNm = 0.0f;
  ampMetaA = 0.0f;
  acumuladorI = 0.0f;
  digitalWrite(DIR_A_PIN, LOW);
  digitalWrite(DIR_B_PIN, LOW);
  ledcWrite(CANAL_SALIDA, 0);
  cicloUtilActivo = 0;
}

// ==========================================
// ADQUISICION Y FILTRADO
// ==========================================
float promediarTensionPin(int tomas, int esperaUs) {
  long total = 0;
  for (int idx = 0; idx < tomas; idx++) {
    total += analogRead(PIN_SHUNT_ADC);
    delayMicroseconds(esperaUs);
  }
  float media = (float)total / (float)tomas;
  return (media / CUENTAS_ADC) * VOLTAJE_REF;
}

void ajustarCeroReposo() {
  corteInmediato();
  delay(350);
  ceroSensorV = promediarTensionPin(500, 300);
  ampSuavizada = 0.0f;
  parCalculadoNm = 0.0f;
}

void refrescarMagnitudes() {
  float vOut = promediarTensionPin(16, 80);
  float ampDirecta = (vOut - ceroSensorV) / GAIN_SENSOR;

  if (fabs(ampDirecta) < 0.008f) {
    ampDirecta = 0.0f;
  }

  const float pesoFiltro = 0.25f;
  ampSuavizada = (pesoFiltro * ampDirecta) + ((1.0f - pesoFiltro) * ampSuavizada);
  parCalculadoNm = factorTorqueMotor * ampSuavizada;
}

// ==========================================
// IDENTIFICACION DE KT CON CARGA COLGADA
// ==========================================
void rutinaAutoKtCarga() {
  float ktPartida = (factorTorqueMotor > 0.01f) ? factorTorqueMotor : VALOR_KT_BASE;
  parMetaNm = PAR_REFERENCIA_NM;
  ampMetaA = parMetaNm / ktPartida;
  acumuladorI = 0.0f;
  lazoHabilitado = true;

  unsigned long tArranque = millis();
  unsigned long tIterAnterior = tArranque;
  float sumaAmp = 0.0f;
  int nMuestras = 0;

  while (millis() - tArranque < 2500) {
    unsigned long tAhora = millis();
    if (tAhora - tIterAnterior >= PASO_LAZO_MS) {
      float deltaSeg = (tAhora - tIterAnterior) / 1000.0f;
      tIterAnterior = tAhora;

      refrescarMagnitudes();
      float diffAmp = ampMetaA - fabs(ampSuavizada);
      acumuladorI = constrain(acumuladorI + diffAmp * deltaSeg, -TOPE_ACUMULADOR, TOPE_ACUMULADOR);

      int pwmPrueba = (int)round(gananciaP * diffAmp + gananciaI * acumuladorI);
      if (pwmPrueba < pisoCicloUtil) {
        pwmPrueba = pisoCicloUtil;
      }
      pwmPrueba = constrain(pwmPrueba, 0, 255);
      escribirEtapaPotencia(pwmPrueba);

      if (tAhora - marcaPlotMs >= PASO_PLOT_MS) {
        marcaPlotMs = tAhora;
        Serial.print(">Corriente_Medida_A:");
        Serial.println(ampSuavizada, 4);
        Serial.print(">Torque_Estimado_Nm:");
        Serial.println(parCalculadoNm, 5);
        Serial.print(">Torque_Objetivo_Nm:");
        Serial.println(parMetaNm, 5);
        Serial.print(">PWM_Aplicado:");
        Serial.println(cicloUtilActivo);
        Serial.print(">Kt_Calculado:");
        Serial.println(factorTorqueMotor, 4);
      }

      if (millis() - tArranque > 700) {
        sumaAmp += fabs(ampSuavizada);
        nMuestras++;
      }
    }
    yield();
  }

  float ampMediaCarga = (nMuestras > 0) ? (sumaAmp / (float)nMuestras) : 0.0f;
  if (ampMediaCarga >= 0.008f) {
    float ktObtenido = PAR_REFERENCIA_NM / ampMediaCarga;
    if (ktObtenido >= 0.005f && ktObtenido <= 5.0f) {
      factorTorqueMotor = ktObtenido;
    }
  }

  marcaLazoMs = millis();
  corteInmediato();
}

// ==========================================
// CONTROLADOR EN LAZO CERRADO
// ==========================================
void pasoReguladorPI(float dtSeg) {
  if (!lazoHabilitado) {
    escribirEtapaPotencia(0);
    ampMetaA = 0.0f;
    return;
  }

  float ktEnUso = (factorTorqueMotor > 0.005f) ? factorTorqueMotor : VALOR_KT_BASE;
  ampMetaA = parMetaNm / ktEnUso;

  float sentido = (parMetaNm >= 0.0f) ? 1.0f : -1.0f;
  float ampRefAbs = fabs(ampMetaA);
  float ampRealAbs = fabs(ampSuavizada);

  float errorActual = ampRefAbs - ampRealAbs;
  acumuladorI += errorActual * dtSeg;
  acumuladorI = constrain(acumuladorI, -TOPE_ACUMULADOR, TOPE_ACUMULADOR);

  float accionTotal = (gananciaP * errorActual) + (gananciaI * acumuladorI);

  int pwmFinal = 0;
  if (ampRefAbs > 0.002f) {
    pwmFinal = (int)round(accionTotal);
    if (pwmFinal > 0 && pwmFinal < pisoCicloUtil) {
      pwmFinal = pisoCicloUtil;
    }
    pwmFinal = constrain(pwmFinal, 0, 255) * (int)sentido;
  } else {
    pwmFinal = 0;
    acumuladorI = 0.0f;
  }

  escribirEtapaPotencia(pwmFinal);
}

// ==========================================
// ENVIO DE SERIES A TELEPLOT
// ==========================================
void publicarCanalesPlot() {
  unsigned long tAhora = millis();
  if (tAhora - marcaPlotMs >= PASO_PLOT_MS) {
    marcaPlotMs = tAhora;

    float metaVisible = lazoHabilitado ? parMetaNm : 0.0f;

    Serial.print(">Corriente_Medida_A:");
    Serial.println(ampSuavizada, 4);

    Serial.print(">Torque_Estimado_Nm:");
    Serial.println(parCalculadoNm, 5);

    Serial.print(">Torque_Objetivo_Nm:");
    Serial.println(metaVisible, 5);

    Serial.print(">PWM_Aplicado:");
    Serial.println(cicloUtilActivo);

    Serial.print(">Kt_Calculado:");
    Serial.println(factorTorqueMotor, 4);
  }
}

// ==========================================
// LECTURA DE INSTRUCCIONES SERIALES
// ==========================================
void atenderOrdenesSerie() {
  if (Serial.available() > 0) {
    String linea = Serial.readStringUntil('\n');
    linea.trim();
    linea.toUpperCase();

    if (linea == "HALT") {
      corteInmediato();
    } else if (linea == "WIPE") {
      corteInmediato();
      factorTorqueMotor = VALOR_KT_BASE;
      ajustarCeroReposo();
      marcaLazoMs = millis();
      marcaPlotMs = millis();
    } else if (linea == "ZERO_I") {
      ajustarCeroReposo();
    } else if (linea == "AUTO_KT") {
      rutinaAutoKtCarga();
    } else if (linea.startsWith("SET_PAR:")) {
      parMetaNm = linea.substring(8).toFloat();
      acumuladorI = 0.0f;
      lazoHabilitado = true;
    } else if (linea.startsWith("SET_AMP:")) {
      ampMetaA = linea.substring(8).toFloat();
      parMetaNm = ampMetaA * factorTorqueMotor;
      acumuladorI = 0.0f;
      lazoHabilitado = true;
    } else if (linea.startsWith("SET_KT:")) {
      float ktIngresado = linea.substring(7).toFloat();
      if (ktIngresado > 0.0001f) {
        factorTorqueMotor = ktIngresado;
      }
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_SHUNT_ADC, INPUT);
  pinMode(DIR_A_PIN, OUTPUT);
  pinMode(DIR_B_PIN, OUTPUT);
  pinMode(ENABLE_PWM_PIN, OUTPUT);

  ledcSetup(CANAL_SALIDA, FRECUENCIA_HZ, BITS_RESOLUCION);
  ledcAttachPin(ENABLE_PWM_PIN, CANAL_SALIDA);

  ajustarCeroReposo();
  marcaLazoMs = millis();
  marcaPlotMs = millis();
}

void loop() {
  atenderOrdenesSerie();

  unsigned long tAhora = millis();
  if (tAhora - marcaLazoMs >= PASO_LAZO_MS) {
    float dtSeg = (tAhora - marcaLazoMs) / 1000.0f;
    marcaLazoMs = tAhora;

    refrescarMagnitudes();
    pasoReguladorPI(dtSeg);
  }

  publicarCanalesPlot();
}