# MicroRobótica — Proyecto del tercer parcial

**Equipo 9 — Control de torque de motor CD por corriente**

## Objetivo

Medir la corriente del motor con el ACS712-05B, calcular un estimado de torque \(\tau=K_t I\) y regular la corriente mediante un controlador PI que modifica el PWM aplicado al puente H L298N. Teleplot muestra objetivo y medición en tiempo real.

> **Estado:** Firmware de desarrollo compilado con comprobación de sintaxis C++ (no prueba física de la nueva versión). La calibración inicial del ACS712 y cuatro pulsos de motor con Teleplot fueron probados en el montaje anterior. **Constante Kt, controlador PI con carga y video/capturas finales pendientes de pruebas físicas.** No registrar la rúbrica como completada hasta medir y validar.

> **Placa empleada:** Arduino Mega 2560. El enunciado de la clase menciona ESP32; se documenta expresamente la diferencia. La lógica de control PI es equivalente, pero el hardware **no** es ESP32.

## Conexiones reales del montaje

| Elemento | Mega 2560 | Observaciones |
|---|---|---|
| L298N ENA | D5 (PWM) | Quitar puente jumper ENA para controlar PWM |
| L298N IN1 | D8 | Giro en un solo sentido |
| L298N IN2 | D10 | Giro en un solo sentido |
| ACS712-05B OUT | A1 | 0–5 V, referencia nominal 5 V |
| ACS712 VCC | 5V | Alimentación del sensor desde Mega |
| ACS712 GND | GND | Tierra de medición |
| L298N GND | GND común | Fuente 12 V y Mega comparten referencia |
| Fuente motor | +12 V / GND del L298N | **Nunca** conectar 12 V al pin 5V del Mega |
| Circuito de potencia | L298N OUT1 → ACS IP+ → ACS IP− → motor → L298N OUT2 | Sensor en serie con el motor; confirmar marcas IP+/IP− de la placa |

Sensor FC-51 y encoder no se necesitan para esta entrega de **control de torque**. Se conservan sin incorporarse al nuevo firmware.

## Sensor ACS712-05B — calibración

Según la hoja de datos, la variante de 5 A tiene sensibilidad nominal de **185 mV/A**; salida en cero cercana a **Vcc/2** (aprox. 2.5 V a 5 V). El ADC de 10 bits del Mega usa 1023 cuentas por escala completa:

```text
ADC_0 = promedio de 500 muestras sin corriente en el motor
I_medida = |ADC_promedio - ADC_0| * (5.0 / 1023) / 0.185   [A]
```

Las lecturas se filtran mediante un promedio de 64 muestras y un filtro exponencial (alfa=0.28) cada 40 ms. Los valores ADC del sensor bajo PWM pueden verse influidos por el esquema de recirculación del L298N, el aliasing de las muestras y el ruido; por ello el cálculo de torque es **aproximado** y debe contrastarse con una medición de carga.

**Evidencia de calibración inicial ya obtenida en el montaje anterior:** offset ADC **514.68** (aprox. **2.516 V**) y lectura en reposo **0.0098 A**. En otras pruebas el offset varió ligeramente. Registrar el offset del día de la demostración, no asumir que el valor se conserva entre arranques.

## Determinar Kt (N·m/A) — falta completar experimentalmente

No se debe confundir el dato de etiqueta **4.3 KG** con una constante de torque; faltan unidades completas y corriente correspondiente. No hay una Kt verificada para este motorreductor XS-451 de 12 V / 140 RPM.

Opciones válidas:

1. **Ficha técnica exacta**: si informa torque de bloqueo \(\tau_{stall}\) en N·m y corriente de bloqueo \(I_{stall}\) en A, calcular \(K_t\approx\tau_{stall}/I_{stall}\). Para eje de salida de motorreductor esta es una constante **efectiva** condicionada por la transmisión y pérdidas; no realizar un bloqueo deliberado del motor para medir I_stall.
2. **Ensayo con carga conocida**: fijar el motor a un soporte rígido, acoplar una palanca o polea segura al eje de salida, aplicar una masa pequeña conocida con radio perpendicular medido y registrar corriente con carga y una referencia sin carga comparable. \(\tau=m\cdot9.81\cdot r\) con masa en **kg**, radio en **m**. Aproximación incremental: \(K_{t,efectiva}\approx\tau/(I_{carga}-I_{base})\). Repetir con cargas pequeñas, sin sobrepasar límites de corriente ni retener manualmente la flecha. Medir el valor real y escribirlo en la sección siguiente.

| Medición | Valor real |
|---|---|
| Masa m [kg] | PENDIENTE |
| Radio r [m] | PENDIENTE |
| Corriente sin carga I_base [A] | PENDIENTE |
| Corriente con carga I_carga [A] | PENDIENTE |
| Torque aplicado [N·m] | PENDIENTE |
| Kt efectiva [N·m/A] | **PENDIENTE — no inventar** |

La fórmula solicitada por el profesor es \(\tau_{estimada}=K_t\cdot I_{medida}\). Es un cálculo simplificado; el torque útil en el eje de salida no es idéntico al electromagnético cuando hay fricción, reductora, velocidad o corriente de vacío.

## Control de corriente PI

El operador configura un torque objetivo \(\tau_{ref}\) y el programa calcula \(I_{ref}=\tau_{ref}/K_t\). Cada **40 ms**:

```text
error = I_ref - I_medida_filtrada
integral += Ki * error * dt   (con límites y anti-windup)
PWM = limitar(PWM_base + Kp * error + integral, 0, 120)
```

Se usa `Kp=150` PWM/A, `Ki=80` PWM/(A·s), `PWM_base=75`: **valores iniciales**, no sintonización validada. Tiene rampa de 12 unidades PWM por ciclo, parada automática a los 8 s, corriente objetivo limitada entre 0.04 y 0.20 A, disparo de software si la lectura supera 0.50 A o el ADC es anómalo. El control trabaja en **un solo sentido**.

**Precisión conceptual:** mantener corriente ≈ mantener un torque solicitado, no una posición fija. Si la carga supera el torque objetivo, el eje puede desacelerarse o detenerse. Para sostener un ángulo contra perturbaciones se requiere otro lazo con el encoder, que no forma parte de esta entrega.

**Protección:** la lectura del ACS712 y el paro por software no protegen contra picos, cortos ni bloqueo del motor. Usar fuente con limitación de corriente/fusible apropiado, soporte fijo y corte físico accesible. **No detener el eje con la mano.** Ajustar parámetros solamente con el motor sin carga primero.

## Menú serial y Teleplot

Firmware: [`TorquePI_Mega.ino`](TorquePI_Mega.ino). Arduino Mega 2560, puerto CH340 (usualmente COM7) a **9600 baud**, terminación **nueva línea (`\\n`)**.

| Comando | Función |
|---|---|
| `M` | Mostrar menú (detiene solo la transmisión de gráficas) |
| `C` | Calibrar cero; **motor sin corriente** |
| `E` | Mostrar medición y estado |
| `B` | Prueba PWM 120 durante 1 s, con eje libre |
| `I0.08` | Corriente objetivo de 0.08 A (para validar PI antes de Kt) |
| `K...` | Introducir **Kt REAL** obtenida con datos (N·m/A) |
| `T...` | Torque objetivo en N·m (requiere Kt) |
| `P` | Iniciar PI durante máximo 8 s |
| `G` | Activar transmisión para Teleplot |
| `S` | Pausar transmisión y recuperar menú |
| `0` | Detener motor inmediatamente por software |

Ejemplo de secuencia de pruebas: con fuente de 12 V desconectada, cargar firmware, calibrar `C`, revisar `E`. Conectar Teleplot (liberar COM7 del Monitor Serie), enviar `G`, y ensayar `B` con motor sujeto y eje libre. Si pasa, introducir `I0.08` y `P`, verificando el seguimiento de corriente. Finalmente, **solo después de medir Kt**, introducir `K<valor real>`, `T<torque solicitado>`, `P`, guardar gráfica objetivo/estimado. No sustituir valores medidos por ejemplos.

La telemetría aparece en Teleplot con las series:

```text
>Corriente_Medida_A:0.0000
>Corriente_Objetivo_A:0.0000
>PWM:0
>Torque_Estimado_Nm:...     (solo con Kt definida)
>Torque_Objetivo_Nm:...     (solo con Kt definida)
```

En Teleplot: abrir Sources, conectar CH340 COM7 a 9600, buscar `text to send`, seleccionar `\\n`, enviar `G`, `I...`, `P`. Para subir nuevos sketches, **desconectar COM7 de Teleplot**. Establecer DATA WINDOW 1 min y guardar capturas reales.

## Evidencias y entrega (pendiente completar)

- [ ] Captura del offset/lectura cero con fecha.
- [x] Pruebas previas: gráfica de 4 pulsos de PWM y corriente en Teleplot (captura existente en conversación, pendiente subir archivo).
- [ ] Tabla de datos **reales** y Kt calculada.
- [ ] Captura de `Corriente_Objetivo_A` frente a `Corriente_Medida_A` bajo PI.
- [ ] Captura de `Torque_Objetivo_Nm` frente a `Torque_Estimado_Nm` con Kt real.
- [ ] Video de demostración del controlador con carga mecánica segura; agregar URL aquí: **PENDIENTE**.
- [ ] Cada integrante del equipo debe dar clic en **Entregar**.

Referencias:
- Allegro MicroSystems: [ACS712](https://www.allegromicro.com/en/products/sense/current-sensor-ics/integrated-current-sensors/acs712)
- [Teleplot para VS Code](https://marketplace.visualstudio.com/items?itemName=alexnesnes.teleplot)