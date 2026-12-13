# Equipo 9 — Control de torque de un motor DC

## Montaje y adquisición

El sistema utiliza ESP32, L298N, ACS712-05B y motor DC de 12 V. Alimentar el sensor con 5 V regulados y mantener una tierra común. Retirar el jumper ENA antes de conectar el PWM. Verificar las conexiones y disponer de protección eléctrica independiente antes de energizar.

| Elemento | Terminal | Conexión |
|---|---|---|
| ACS712 | VCC / GND | 5 V regulados / GND |
| ACS712 | OUT | GPIO34 con divisor de tensión |
| L298N | IN1 / IN2 | GPIO25 / GPIO26 |
| L298N | ENA | GPIO27, PWM de 20 kHz y 8 bits |
| L298N | Alimentación del motor | 12 V / GND |
| Motor | Bornes | OUT1 / OUT2 del L298N |

El divisor de tensión utiliza 10 kΩ entre OUT y GPIO34 y 15 kΩ entre GPIO34 y GND. Su relación es 0.60. Verificar que el voltaje aplicado al ADC no supere su límite.

## Calibración y cálculo de torque

El offset se obtiene promediando 512 lecturas de tensión con la potencia del motor desconectada. El ACS712 tiene sensibilidad nominal de 185 mV/A. La corriente se calcula mediante:

`I = (Vadc − Vcero) / (185 × 0.60)`

Las tensiones se expresan en mV. La magnitud de corriente se suaviza mediante un filtro exponencial con coeficiente 0.28.

Para caracterizar Kt con una carga conocida se emplea la relación `T = m × g × r` con el brazo horizontal. La constante se obtiene dividiendo el torque independiente entre la corriente correspondiente, considerando la fricción y las pérdidas del motorreductor. Introducir el valor obtenido con SET_KT. No se asigna una constante medida sin disponer de dicha medición.

La consigna de corriente se obtiene como `I_obj = T_obj / Kt`. El torque electromagnético estimado se calcula como `T = Kt × I`; no es una medición directa de fuerza.

## Modos de control

El PI emplea Kp = 150, Ki = 160 y un periodo nominal de 40 ms. La salida combina la acción proporcional y la integral del error de corriente. El integrador incorpora anti-windup; el PWM se limita a 120 cuentas y su variación a 12 cuentas por ciclo. La consigna máxima es 0.20 A, la protección lógica de sobrecorriente actúa por encima de 0.50 A y cada sesión termina a los 30 s.

El modo de rampa incrementa gradualmente la consigna de torque hasta alcanzar el valor solicitado. El modo PWM fijo trabaja en lazo abierto y permite contrastar la respuesta del motor con el control PI. Las protecciones permanecen activas en ambos modos.

## Operación

Puerto serial: 115200 baudios. Enviar cada comando con terminación de línea.

| Comando | Función |
|---|---|
| ZERO_I | Detener y calibrar el cero con potencia del motor desconectada |
| SET_KT:x | Configurar Kt en N·m/A |
| SET_AMP:x | Control PI de corriente en A |
| SET_PAR:x | Control PI de torque en N·m |
| RAMP:Nm:s | Rampa de torque hasta el valor indicado durante el tiempo especificado |
| PWM:x | Aplicar un PWM fijo de hasta 120 cuentas |
| SAVE | Guardar Kt y offset en memoria NVS |
| WIPE | Borrar parámetros y recalibrar |
| HALT | Parar el motor |
| AUTO_KT | Mostrar instrucciones de caracterización |

Al iniciar se recupera Kt guardada y se informa el último offset almacenado. El cero se calibra nuevamente para compensar la deriva del sensor. La duración de una rampa puede ser de 0.04 a 25 s; su valor final debe respetar el límite de corriente.

## Teleplot

Se transmiten corriente medida, corriente objetivo, PWM aplicado y Kt configurada. Cuando Kt es válida, se transmiten también torque objetivo y torque estimado. En modo PWM fijo no hay consigna activa de corriente.

## Verificación del controlador

El núcleo de control está separado en `control.hpp`. Las pruebas unitarias de C++ verifican conversión de corriente, validación de Kt y offset, cálculo de torque, rampas, saturación, límite de variación del PWM, modo fijo, paro, enclavamiento de sobrecorriente y rechazo de entradas inválidas.

```sh
g++ -std=c++11 -Wall -Wextra -Werror tests/test_control.cpp -o test_control
./test_control
```

Resultado de ejecución: PASS. Las pruebas verifican el núcleo en escritorio; la compilación con el SDK de ESP32, el almacenamiento NVS en el dispositivo y el funcionamiento físico de esta revisión no se han verificado.

## Capturas de Teleplot

Las seis capturas corresponden a la versión anterior del firmware, en cuya elaboración colaboró el Equipo 5. Se conservan como evidencia de esa etapa y no constituyen mediciones del código actualizado.

![Captura 1](./img/1.jpeg)
![Captura 2](./img/2.jpeg)
![Captura 3](./img/3.jpeg)
![Captura 4](./img/4.jpeg)
![Captura 5](./img/5.jpeg)
![Captura 6](./img/6.jpeg)
