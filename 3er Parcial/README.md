# Regulación de Torque en Motor DC mediante Realimentación de Corriente

Implementación en **ESP32** para estimar el par mecánico de un motor de corriente directa a partir de su corriente eléctrica (`par = Kt * corriente`), regulada mediante un controlador **PI** sobre un puente H **L298N** y un sensor **ACS712-05B**, con monitoreo en **Teleplot**.

---

## Diagrama de Conexiones

Mantener una referencia común de tierra (**GND**) entre la fuente de potencia, el puente H, el sensor de corriente y el ESP32. Verificar que las entradas de sensado del puente H (`CSA` y `CSB`) estén conectadas a tierra y que el canal PWM del ESP32 controle la habilitación del motor.

| Dispositivo | Terminal | Conexión | Notas |
| :--- | :--- | :--- | :--- |
| **ACS712-05B** | `VCC` | `5V` regulados | Alimentación del sensor (185 mV/A) |
| **ACS712-05B** | `GND` | `GND` común | Tierra compartida |
| **ACS712-05B** | `OUT` | `GPIO 34` | Entrada analógica del ESP32 |
| **L298N** | `IN1` | `GPIO 25` | Control de sentido A |
| **L298N** | `IN2` | `GPIO 26` | Control de sentido B |
| **L298N** | `ENA` | `GPIO 27` | Señal PWM a 20 kHz (8 bits) |
| **L298N** | `12V` | Fuente `12V DC` (+) | Alimentación de carga |
| **L298N** | `GND` | Fuente `12V DC` (-) / `GND` | Tierra común |
| **Motor DC** | Bornes | `OUT1` / `OUT2` | Salida de potencia del puente H |

---

## Determinación de la Constante de Torque (Kt)

El par electromagnético es proporcional a la corriente que circula por el devanado:

`par = Kt * corriente`

### Cálculo con carga de prueba
Se utiliza un brazo de `0.30 m` (`30 cm`) con una masa de `0.019 kg` (`19 g`) y gravedad de `9.81 m/s^2`. El par de referencia en posición horizontal es:

`par_referencia = 0.019 kg * 9.81 m/s^2 * 0.30 m = 0.05592 N*m`

Completa con tus mediciones reales obtenidas durante la práctica:
* **Tensión de reposo calibrada (`ZERO_I` / `WIPE`):** `[0.0000] V`
* **Corriente media registrada con la carga:** `[0.000] A`
* **Constante `Kt` obtenida:** `Kt = 0.05592 / [0.000] = [0.0000] N*m/A`

---

## Funcionamiento del Control y Canales de Teleplot

* **Acondicionamiento de señal:** Al arrancar o al ejecutar `ZERO_I` / `WIPE`, se promedia la lectura en reposo para compensar el offset. En operación continua, la corriente se convierte desde tensión, se aplica una banda mínima contra ruido en reposo y se suaviza con un filtro exponencial.
* **Estimación en línea:** En cada ciclo se calcula `par_estimado = Kt * corriente_filtrada`.
* **Lazo PI de corriente:** A partir de la orden `SET_PAR:<valor>`, el controlador calcula `corriente_objetivo = par_objetivo / Kt`, evalúa el error de corriente cada `10 ms`, acumula el término integral con límite anti-windup, aplica un umbral mínimo de arranque para superar fricción y envía la magnitud PWM al puente H. Cuando se frena o carga el eje manualmente, el regulador modifica el PWM para sostener el par demandado.

Canales enviados a Teleplot (`115200` baudios):
* `>Corriente_Medida_A:`
* `>Torque_Estimado_Nm:`
* `>Torque_Objetivo_Nm:`
* `>PWM_Aplicado:`
* `>Kt_Calculado:`

---

## Capturas de Gráficas mostrando como se igualan en el tiempo (Teleplot)

Coloca tus imágenes dentro de `./img/` y reemplaza los nombres de archivo si usaste otros:

![I1](./img/1.jpeg)
![I2](./img/2.jpeg)
![I3](./img/3.jpeg)
![I4](./img/4.jpeg)
![I5](./img/5.jpeg)
![I6](./img/6.jpeg)
