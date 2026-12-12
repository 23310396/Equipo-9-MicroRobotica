# Control de torque por corriente — Equipo 9

## Estado de esta revisión

Adaptación de nuestro controlador Arduino Mega a ESP32. El núcleo PI se compiló y se probó en una simulación de escritorio; **el firmware ESP32 no se ha compilado con el SDK ni probado en hardware**. La entrega anterior permanece en main. El objetivo es conservar medición, control, calibración y Teleplot con una implementación mantenible, no atribuir a esta revisión pruebas físicas que no se hicieron.

### Procedencia

- [Controlador y resultados originales del Equipo 9 (Arduino Mega)](https://github.com/23310396/Equipo-9-MicroRobotica/tree/f78f1eadc644d6eae2aaef0e8090bccac3f5a786/3er-parcial).
- Víctor Alfaro / [Equipo 5](https://github.com/victorfalfaro442/Equipo5_Practicas_2do_Parcial): apoyo en la versión ESP32 anterior. Las imágenes existentes corresponden a esa etapa, no a esta adaptación.

## Montaje previsto

ESP32 + puente L298N + ACS712-05B. Fuente del motor de 12 V, tierra común, ENA sin jumper. El sensor requiere 5 V regulados. GPIO34 no tolera 5 V: usar divisor (10 kΩ entre OUT y GPIO34, 15 kΩ de GPIO34 a tierra), relación 0.60, y verificar tensión antes de conectar. Comprobar sentido de corriente y giro. No frenar manualmente el eje ni usar sin protección física.

| Señal | Conexión |
|---|---|
| Corriente | GPIO34, mediante divisor |
| IN1 / IN2 | GPIO25 / GPIO26 |
| ENA | GPIO27, 20 kHz, 8 bits |
| Motor | OUT1 / OUT2 |

## Cálculo y regulación

El offset se mide con el motor desenergizado. La corriente se obtiene a partir de la diferencia de tensión respecto al offset y la sensibilidad del sensor, corregida por el divisor. Se filtra con coeficiente 0.28. El PI actualiza cada 40 ms, con Kp=150 y Ki=160 (ajuste de simulación, no experimental), anti-windup, límite PWM 120, rampa de 12 cuentas por ciclo y paro por corriente superior a 0.50 A. La consigna máxima es 0.20 A y la sesión se detiene a 30 s. Estos límites de software no sustituyen protecciones eléctricas.

Torque estimado = Kt × corriente. Para determinar Kt experimentalmente se necesita una referencia de torque independiente y corriente medida bajo condiciones válidas. Por ejemplo, 50 g a 15 cm genera 0.073575 N·m con el brazo horizontal, pero no demuestra que ese torque provenga del motor energizado. Kt no se establece automáticamente; usar SET_KT con un valor de origen identificado.

## Operación y Teleplot

Puerto serial 115200 baudios; enviar cada instrucción con salto de línea.

| Comando | Acción |
|---|---|
| ZERO_I | Parar y calibrar offset con motor desenergizado |
| WIPE | Borrar Kt y calibrar cero |
| SET_KT:x | Registrar constante conocida o provisional, N·m/A |
| SET_AMP:x | Control de corriente, A |
| SET_PAR:x | Control de torque, N·m; requiere Kt |
| AUTO_KT | Instrucciones para caracterización independiente, sin accionar motor |
| HALT | Parar inmediatamente |

Canales: Corriente_Medida_A, Corriente_Objetivo_A, PWM_Aplicado, Kt_Calculado (valor configurado) y, con Kt definida, Torque_Estimado_Nm y Torque_Objetivo_Nm. El torque es una estimación, no una medición directa.

## Validación simulada reproducible

Desde esta carpeta, con un compilador C++11:

```sh
g++ -std=c++11 -Wall -Wextra -Werror tests/test_control.cpp -o test_control
./test_control
```

Se ejecutó el mismo núcleo de control con una planta hipotética de primer orden (ganancia 0.0025 A/PWM, constante de tiempo 0.15 s), sin identificar el motor real. Para ilustrar el cálculo se usó Kt provisional de 0.3334 N·m/A.

| Tiempo simulado | Referencia | Corriente simulada | Torque estimado | PWM |
|---|---:|---:|---:|---:|
| 15 s | 0.080 A | 0.07997 A | 0.02666 N·m | 32 |
| 30 s | 0.120 A | 0.12000 A | 0.04001 N·m | 48 |

Resultado: seguimiento dentro de 5 mA en ambos puntos, límites de PWM, paro, bloqueo por sobrecorriente y rechazo de objetivo fuera del rango: **PASS**. Estos resultados no validan las conexiones, los tiempos reales, la compilación para ESP32 ni el comportamiento bajo carga física.

## Capturas de la versión anterior

Las seis imágenes se conservan como registro de la etapa anterior. No son resultados de la simulación ni evidencia de validación física de esta revisión.

![Captura anterior 1](./img/1.jpeg)
![Captura anterior 2](./img/2.jpeg)
![Captura anterior 3](./img/3.jpeg)
![Captura anterior 4](./img/4.jpeg)
![Captura anterior 5](./img/5.jpeg)
![Captura anterior 6](./img/6.jpeg)
