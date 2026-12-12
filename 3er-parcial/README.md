# MicroRobótica — Proyecto del tercer parcial

**Equipo 9 | Control de torque de un motor de CD mediante corriente y PI**

## 1. Objetivo y alcance

Implementar una medición de corriente con ACS712-05B, estimar el torque mediante la relación `τ ≈ Kt · I`, y regular la corriente del motor de CD con un controlador PI que modifica el PWM aplicado al puente H L298N. Mostrar las variables y las referencias en Teleplot (VS Code).

**Estado real de la práctica:** firmware cargado y probado físicamente; calibración de cero del sensor comprobada; comandos, giros y apagado automático probados; PI y gráficas probados sin carga; se realizó una prueba de movimiento con una masa de 50 g en una palanca de 15 cm. **No se ha determinado experimentalmente una Kt válida ni demostrado que el controlador mantenga equilibrada la carga en una posición estática.** Las gráficas de torque utilizan una constante provisional, como se explica abajo.

> **Diferencia con la consigna:** se utilizó **Arduino Mega 2560**, no ESP32. La consigna original menciona ESP32. El firmware implementa el principio de control solicitado, pero no es la plataforma de hardware indicada.

## 2. Componentes y conexiones

| Elemento | Arduino Mega / conexión | Detalle |
|---|---|---|
| L298N ENA | D5 (PWM) | PWM; retirado el jumper de habilitación para permitir regulación |
| L298N IN1 | D8 | LOW durante el giro habilitado |
| L298N IN2 | D10 | HIGH durante el giro habilitado |
| ACS712-05B OUT | A1 | Lectura analógica 0–5 V |
| ACS712 VCC / GND | 5 V / GND | Alimentación y tierra común |
| Fuente del motor | 12 V / GND al L298N | No alimentar el pin 5 V del Mega con 12 V |
| Conexión de potencia | L298N OUT1 → ACS IP+ → ACS IP− → motor → L298N OUT2 | Sensor de corriente en serie; verificar polaridad en el módulo real |
| Comunicación | USB/CH340, COM7 observado | 9600 baudios, terminación de nueva línea |

El motor es un **motorreductor 12 V / 140 RPM**, identificado en su etiqueta como XS-451. El montaje incluye una carátula graduada y una flecha unida al eje de salida. El sentido **antihorario** fue verificado después de invertir IN1/IN2 en el firmware. El FC-51 y el encoder no forman parte del control de corriente de esta versión.

Código: [`TorquePI_Mega.ino`](TorquePI_Mega.ino).

## 3. Calibración del ACS712-05B

La sensibilidad nominal del modelo de **5 A** es **185 mV/A** y la salida en reposo está alrededor de la mitad de la alimentación. El Mega dispone de un ADC de 10 bits. Con Vref nominal de 5 V:

```text
offsetADC = promedio de 500 lecturas con el motor sin corriente
I_cruda = |ADC_promedio - offsetADC| * (5 / 1023) / 0.185  [A]
```

El firmware promedia **64 muestras por actualización** y aplica un filtro exponencial con **α = 0.28**, con control cada **40 ms**. La medición puede tener sesgo por el PWM, el L298N, el ruido y la referencia de 5 V; los torques resultantes son **estimaciones, no mediciones directas de par**.

### Lecturas registradas en las pruebas

| Parámetro | Lectura registrada |
|---|---:|
| Offset ADC, primera verificación del nuevo firmware | 511.53 |
| ADC en reposo, primera verificación | 511.16 |
| Corriente en reposo, primera verificación | 0.0082 A |
| Offset ADC, verificación posterior | 511.47 |
| ADC en reposo, verificación posterior | 511.97 |
| Corriente en reposo, verificación posterior | 0.0077 A |
| PWM y fallo en ambas verificaciones | 0 y 0 |
| **Última calibración, 11-dic-2026: offset** | **512.82 ADC** |
| **Última calibración: voltaje en cero** | **2.506 V** |
| **Última calibración: corriente residual sin motor energizado** | **0.0052 A** |
| Última calibración: modo, PWM y fallo | 0, 0 y 0 |

**Resultado:** el cero y la lectura de corriente en reposo fueron validados. La corriente residual/ruido y la deriva observada en otras gráficas deben tenerse en cuenta al evaluar corrientes pequeñas.

## 4. Constante de torque Kt: cálculo y limitaciones

La relación simplificada de la tarea es:

```text
τ_estimado = Kt · I_medida
I_objetivo = τ_objetivo / Kt
```

En un motorreductor, la relación entre corriente eléctrica y torque útil del **eje de salida** depende además de la reductora, eficiencia, fricción y corriente sin carga. Por eso no se debe confundir la Kt electromagnética del motor con una Kt efectiva del conjunto.

### Carga física utilizada

Se midió un adaptador HDMI–VGA de **50 g**, sujeto a una flecha cuyo punto de aplicación estaba a **15 cm del eje**.

```text
m = 50 g = 0.050 kg
r = 15 cm = 0.15 m
g = 9.81 m/s²
τ_gravitacional, brazo horizontal = m · g · r
τ = 0.050 · 9.81 · 0.15 = 0.073575 N·m ≈ 0.0736 N·m
```

El cálculo supone una fuerza vertical y una palanca horizontal (posición de **las 3 del reloj**), sin incluir la masa y el centro de gravedad de la propia flecha ni el material de sujeción. Cuando cambia el ángulo, el torque gravitacional cambia. En particular, si la masa está exactamente arriba del eje (posición de **las 12**), su torque gravitacional ideal es cero.

**Observación del ensayo:** con carga, se reportó que la flecha pasó de las **3 a las 12** en sentido antihorario; por tanto, el motor logró **levantar la masa aproximadamente 90°**. Esto demuestra movimiento bajo carga, **no equilibrio estático** ni mantenimiento de torque preciso.

### Comprobación mecánica adicional (11 de diciembre de 2026)

Con los 12 V del motor **apagados**, se colocó la misma masa de 50 g inicialmente a las **3 del reloj** en dos radios. Los resultados observados fueron:

| Radio | Torque gravitacional teórico a las 3 | Observación sin energía |
|---|---:|---|
| **0.05 m** | **0.024525 N·m** | La flecha permaneció a las 3 |
| **0.15 m** | **0.073575 N·m** | La flecha permaneció a las 3 |

La fricción, posible autobloqueo y resistencia mecánica del reductor permiten mantener la carga sin corriente eléctrica. **Por lo tanto, ninguna de estas observaciones permite calcular Kt = τ/I**, porque el torque de reacción no proviene necesariamente del motor energizado. **Tampoco se puede inferir Kt desde la corriente residual de 0.0052 A** del ACS712: esa lectura se midió con el motor apagado.

La ficha técnica exacta del conjunto motorreductor, con torque y corriente correspondientes al mismo punto de operación, tampoco se ha identificado de forma verificable. Se necesita una medición **independiente de fuerza o torque junto con corriente**, bajo condiciones bien definidas, para obtener Kt efectiva experimental. En un ensayo dinámico también hay que considerar fricción, pérdidas de la reductora, aceleración y velocidad; conectar solo el encoder no determina Kt.

**Registro de datos sin completar valores faltantes:** [`mediciones_reales.csv`](mediciones_reales.csv).

### Cálculo documental adicional basado en una ficha comparable

Se recuperó la identificación compartida previamente del motor (12 V, 140 RPM y «4.3 KG») y se localizó una ficha de **GM25-370 12 V, 140 RPM** con torque nominal de **4.3 kgf·cm** y corriente nominal de hasta **0.8 A**. Esa coincidencia **no prueba que el modelo de nuestro equipo sea idéntico**.

Tomando los valores publicados como punto nominal *aproximado*, un cálculo de referencia es **(4.3 × 0.0980665)/0.8 ≈ 0.527 N·m/A**. Este número **no es Kt experimental** y no reemplaza el valor **0.3334 N·m/A** que se utilizó realmente al tomar las capturas de Teleplot. Su principal aporte es documentar una **estimación por ficha técnica de motor similar** y sus límites, alternativa contemplada por la actividad.

**Ver desarrollo, tabla de especificaciones y fuentes:** [`referencia_Kt_motor_similar.md`](referencia_Kt_motor_similar.md).

### Kt utilizado provisionalmente para visualizar torque

En Teleplot se introdujo **`K0.3334`**, una **constante orientativa atribuida a especificaciones de un motorreductor parecido**, *sin verificación documental suficiente para identificarlo como el XS-451 exacto*.

**Kt de 0.3334 N·m/A es PROVISIONAL y NO constituye una calibración experimental del motor del equipo.** No se registraron una corriente de equilibrio estático y una referencia de vacío en condiciones comparables, ni una ficha técnica exacta que confirme torque y corriente de bloqueo. No reportar este valor como medido.

| Dato necesario para Kt experimental | Estado |
|---|---|
| Masa aplicada y radio | 0.050 kg y 0.15 m |
| Torque gravitacional a las 3 | 0.0736 N·m, calculado |
| Corriente base comparable | No medida de forma válida para el ajuste incremental |
| Corriente de equilibrio con la masa horizontal | No registrada |
| Equilibrio estático sin apoyo externo | No demostrado |
| **Kt efectiva experimental** | **Pendiente** |

Un posible método de calibración es registrar varios pares **(torque conocido, corriente en equilibrio)**, con una referencia sin carga comparable, y ajustar una recta o usar la aproximación incremental:

```text
Kt_efectiva ≈ Δτ / ΔI
```

No sustituir una corriente obtenida **durante aceleración/movimiento** por una corriente de equilibrio. Tampoco usar el tope mecánico como soporte de la carga en la medición: éste aportaría un torque desconocido.

## 5. Controlador PI implementado

A intervalos de 40 ms:

```text
error = I_objetivo − I_medida_filtrada
integral += Ki · error · dt
PWM = saturar(PWM_base + Kp · error + integral, 0, 120)
```

Parámetros usados: **Kp = 150 PWM/A**, **Ki = 80 PWM/(A·s)** y **PWM_base = 75**. Hay límites de integración (anti-windup), rampa de 12 unidades PWM por ciclo, referencia admitida de 0.04 a 0.20 A, duración inicial de PI de **8 s** en las capturas históricas; la versión actual del sketch publicada para la prueba breve usa **500 ms** y apagado automático. Reducir el tiempo no garantiza por sí mismo un movimiento seguro de la flecha. Existe un disparo de software con lectura de corriente superior a 0.50 A o ADC anómalo, **pero no protege frente a todos los picos de arranque, cortocircuitos ni bloqueos**. No sustituye un fusible o limitación física de corriente.

**Distinción importante:** el PI regula *corriente*, no el ángulo del eje. La corriente está relacionada con torque, pero el controlador no garantiza posición fija ni equilibrio de una balanza; eso necesitaría retroalimentación angular y otra estrategia de control.

### Resultados observados

| Ensayo | Referencia | Comportamiento observado |
|---|---|---|
| Prueba inicial a 80 mA, eje libre | 0.080 A | Corriente típicamente ~0.065–0.075 A, PWM ~75–83; el motor se detuvo tras 8 s |
| Prueba a 120 mA, eje libre | 0.120 A | Corriente alrededor de ~0.089 A en la captura; PWM creciente; no se alcanzó la referencia |
| Pruebas posteriores a 80 mA | 0.080 A | Corriente en algunas capturas ~0.045–0.055 A; mayor error y variación del cero |
| Prueba con adaptador de 50 g | 0.080 A en las gráficas disponibles | Se observó movimiento desde las 3 hasta las 12; **no se demostró equilibrio estático** |
| Gráficas de torque con Kt provisional | 0.02667 N·m, equivalente a 0.080 A | Torque estimado por debajo del objetivo; aproximado y dependiente de Kt provisional |

Estos valores son aproximaciones visuales de las capturas, no promedios calculados desde un archivo CSV. La presencia de una respuesta del PWM **no significa automáticamente regulación estable o compensación precisa**. Tampoco está verificado que cada captura posterior corresponda al mismo montaje de carga: no atribuirles un ensayo de carga específico sin evidencia adicional.

## 6. Teleplot y comandos del firmware

Arduino Mega a **9600 baudios**; conectar CH340 en Teleplot, terminación **nueva línea (`\n`)**. Desconectar Teleplot antes de cargar un sketch desde Arduino IDE.

| Comando | Función |
|---|---|
| `M` | Menú; pausa gráficas |
| `C` | Calibración de cero, **sin corriente en el motor** |
| `E` | Estado: ADC, offset, corriente, referencia, Kt, PWM, modo y fallo |
| `B` | Giro PWM 120 durante 1 s, con eje libre |
| `I0.08` | Configurar objetivo de 0.080 A |
| `K0.3334` | **Valor provisional usado en las gráficas**, no Kt experimental |
| `T0.02667` | Torque objetivo nominal de 0.02667 N·m, con el Kt provisional introducido |
| `P` | Ejecutar PI por hasta **500 ms** en el sketch actual; las capturas originales corresponden a corridas anteriores de 8 s |
| `G` / `S` | Activar / detener gráficas |
| `0` | Parar motor por software |

Series enviadas:

```text
>Corriente_Medida_A:...
>Corriente_Objetivo_A:...
>PWM:...
>Torque_Estimado_Nm:...    (si Kt > 0)
>Torque_Objetivo_Nm:...    (si Kt > 0)
```

Con Kt provisional de **0.3334 N·m/A**, una consigna de 80 mA equivale a:

```text
τ_objetivo = 0.3334 · 0.0800 = 0.026672 N·m
```

Incluso con el motor detenido, la fórmula actual `Kt * |I_medida|` puede graficar torque residual por el ruido/offset del sensor: **no interpretarlo como torque mecánico medido con el eje detenido**.

## 6.1. Registro diferido de ensayos cortos (versión de firmware actual)

Para comparar dos pruebas de **500 ms** sin saturar Serial durante el control, el firmware registra en RAM cada actualización PI (aproximadamente una muestra cada **40 ms**) y envía los datos **después de apagar el puente H**. La salida es un bloque `CSV:` legible en la consola de Teleplot, más tres series de Teleplot, y un resumen con corriente media/error absoluto medio. El tiempo en `t_ms` refleja la medición real; el eje temporal que dibuja Teleplot representa **la reproducción diferida**, no el tiempo original del motor.

Comandos nuevos: `A0` etiqueta la prueba como **SIN_CARGA**, `A1` como **CARGA_50G** (son etiquetas manuales, no detección automática), `P` inicia PI hasta 500 ms y exporta al terminar, y `R` vuelve a enviar el último registro, sin activar el motor. No es obligatorio `G` para recibir los datos de esta prueba: la exportación es automática.

**Procedimiento de comparación** (cargar primero esta versión en el Arduino Mega, 9600 baudios, COM7):
1. Con los **12 V apagados**, calibrar `C` y verificar `E`. La calibración observada previamente fue offset 512.82 ADC, reposo 0.0052 A, fallo 0.
2. Con el **eje libre, sin masa**, y el montaje asegurado, seleccionar `A0`, `I0.08`, después `P`. Copiar el bloque `CSV:` y `RESUMEN:` de la consola.
3. Apagar los **12 V** antes de manipular la carga. Para la prueba comparativa, instalar únicamente la masa de **50 g a 5 cm**, con un recorrido mecánicamente contenido y libre de personas/objetos; **no accionar el motor si la flecha puede golpear, enrollar cables o alcanzar un tope rígido bajo potencia**. Seleccionar `A1`, `I0.08`, `P` y guardar el segundo bloque.
4. Comparar corriente media, error absoluto medio y PWM de ambas pruebas. **No marcar compensación validada solamente por ver PWM distinto**: la corriente debe seguir la consigna y las condiciones mecánicas deben ser comparables. En 500 ms solo hay ~12–13 muestras, por lo que **este ensayo es exploratorio y no demuestra estabilidad de largo plazo**.

Formato de una fila: `CSV:ensayo,t_ms,I_medida_A,I_objetivo_A,PWM`. El firmware conserva solo el último ensayo en RAM y **todavía no hay resultados reales del nuevo sistema de registro** hasta cargarlo y ejecutar las pruebas. Las gráficas anteriores permanecen válidas como evidencia histórica de versiones previas, no deben confundirse con resultados del registro nuevo.

### Registro experimental PI sin carga: 80 mA (11-dic-2026)

La primera ejecución real del **nuevo registrador en RAM** se realizó sin carga. Comandos recibidos: `A0`, `I0.08`, `P`. El registro reportó 14 muestras, desde **13 ms** hasta **533 ms**. La duración real registrada supera ligeramente los 500 ms configurados por la cadencia del control; **no se han medido las condiciones temporales mediante instrumentación externa**.

**Archivo íntegro:** [`registro_PI_sin_carga_80mA.csv`](registro_PI_sin_carga_80mA.csv).

| Indicador | Medición |
|---|---:|
| Consigna | 0.0800 A |
| Corriente media de las 14 muestras (incluye rampa) | 0.0604 A |
| Error absoluto medio de las 14 muestras | 0.0296 A |
| Corriente máxima observada (374 ms) | 0.0950 A |
| Corriente al último muestreo (533 ms) | 0.0853 A |
| Error del último muestreo | +0.0053 A (+6.6 % de la referencia) |
| Promedio de las 7 muestras desde 294 ms | 0.0899 A (12.4 % por arriba del objetivo) |
| PWM observado | 12 a 77; luego ~74–75 |

**Interpretación:** la medición creció por la rampa de PWM y alcanzó/sobrepasó 80 mA aproximadamente a los 294 ms. Posteriormente se observó una sobrecorriente pequeña que empezó a reducirse. El promedio total refleja el arranque, no un régimen estacionario. **No se ha demostrado estabilidad permanente ni compensación ante carga en esta versión hasta registrar el ensayo comparable con 50 g.** El CSV no es prueba experimental de Kt.

### Comparación experimental: PI sin carga frente a 50 g

Se realizó una segunda prueba con el **mismo objetivo de 0.0800 A** y el controlador PI sin modificar, etiquetada manualmente como `CARGA_50G`. Durante esta prueba la masa de 50 g estaba a **5 cm del eje**, con un torque gravitacional máximo teórico de **0.0245 N·m** si la palanca está horizontal. Como el ángulo puede variar y la reductora tiene fricción estática apreciable, esa cantidad **no equivale a un torque aplicado constante durante todo el registro**.

Los datos originales son:
- [`registro_PI_sin_carga_80mA.csv`](registro_PI_sin_carga_80mA.csv) — 14 muestras.
- [`registro_PI_carga_50g_80mA.csv`](registro_PI_carga_50g_80mA.csv) — 14 muestras.

| Indicador | Sin carga | Carga 50 g a 5 cm |
|---|---:|---:|
| Corriente solicitada | 0.0800 A | 0.0800 A |
| Número de muestras | 14 | 14 |
| Tiempo del último muestreo | 533 ms | 536 ms |
| Corriente media de toda la prueba | 0.0604 A | 0.0497 A |
| Error absoluto medio de toda la prueba | 0.0296 A | 0.0303 A |
| Corriente máxima registrada | 0.0950 A | 0.0776 A |
| Corriente en la muestra final | 0.0853 A | 0.0776 A |
| Error porcentual de muestra final | +6.6 % | −3.0 % |
| Corriente media de las últimas 7 muestras | 0.0899 A | 0.0726 A |
| Error absoluto medio de las últimas 7 muestras | 0.0099 A | 0.0074 A |
| PWM medio de las últimas 7 muestras | 74.6 | 77.6 |

**Interpretación experimental:** con carga la corriente tardó más en aproximarse al objetivo y el PI sostuvo un PWM final mayor (aproximadamente 77 frente a 75 sin carga), consistente con un intento de compensación. El último punto con carga quedó a **2.4 mA** de la referencia. Sin embargo, el **error absoluto medio de la corrida completa fue ligeramente peor** con carga: 0.0303 A frente a 0.0296 A, y el promedio tardío de la corrida cargada se mantuvo **por debajo de la consigna** (0.0726 A). Por ello se documenta **respuesta del controlador ante cambio de carga** y seguimiento parcial, **no una regulación estable demostrada ni un torque efectivo medido**.

La estimación `Kt = 0.3334 N·m/A` de las gráficas históricas sigue siendo provisional; esta comparación no la determina. La diferencia de unos 3 ms en el último muestreo es consecuencia de la cadencia discreta de 40 ms. Ambos ensayos duraron poco más de 500 ms y no son una prueba de estabilidad permanente.

## 7. Evidencias incluidas en el repositorio

| Evidencia | Archivo | Interpretación |
|---|---|---|
| Prueba PI 80 mA con menor error | [PI_Corriente_80mA.png](PI_Corriente_80mA.png) | Corriente objetivo, medida y PWM; prueba sin carga |
| Corriente y PWM, ejecución posterior | [Corriente_PI_Objetivo_vs_Medida.png](Corriente_PI_Objetivo_vs_Medida.png) | Seguimiento incompleto a 80 mA |
| Torque objetivo frente a estimado | [Torque_PI_Objetivo_vs_Estimado.png](Torque_PI_Objetivo_vs_Estimado.png) | Curvas calculadas con **Kt provisional** |
| Prueba a las 22:45: corriente | [Prueba_2245_Corriente_80mA.png](Prueba_2245_Corriente_80mA.png) | Otra ejecución registrada; sin identificación física inequívoca de carga |
| Prueba a las 22:45: torque | [Prueba_2245_Torque_Provisional.png](Prueba_2245_Torque_Provisional.png) | Torque calculado con **Kt provisional** |

Se registró además una prueba con el adaptador de 50 g que produjo un desplazamiento angular observado de las 3 a las 12, con gráfica de corriente compartida durante el experimento, pero **no hay todavía un CSV de calibración de Kt, ni una imagen de ese ensayo identificada inequívocamente en el repositorio**.

### Estado de entrega

- [x] Firmware de PI subido y probado en Arduino Mega.
- [x] Calibración de cero y conversiones del ACS712 documentadas.
- [x] Capturas de corriente objetivo/medida y PWM.
- [x] Capturas de torque objetivo/estimado **con Kt provisional**.
- [x] Ensayo cualitativo de movimiento con una carga conocida de 50 g a 15 cm.
- [x] Última calibración ACS712: offset 512.82 ADC, cero 2.506 V, residual 0.0052 A y fallo 0.
- [x] Pruebas estáticas adicionales con motor apagado: 50 g a 5 cm y a 15 cm; el reductor sostuvo la carga sin corriente.
- [x] Registro trazable de las mediciones disponibles: [`mediciones_reales.csv`](mediciones_reales.csv).
- [x] Primer ensayo del registrador PI (sin carga, 80 mA): 14 muestras, [CSV real](registro_PI_sin_carga_80mA.csv).
- [x] Segunda prueba con 50 g a 5 cm y misma consigna de 80 mA: 14 muestras, [CSV real](registro_PI_carga_50g_80mA.csv), con comparación cuantitativa y límites declarados.
- [x] Estimación de Kt documentada con ficha **de motor comparable**, con reservas sobre identificación exacta: [cálculo y fuente](referencia_Kt_motor_similar.md).
- [ ] Calibración experimental válida de Kt o ficha **del motor exacto** que respalde su estimación.
- [ ] Demostración de regulación de torque bajo carga con referencia alcanzada.
- [x] Videos de demostración enlazados en Google Drive (comprobar permisos de acceso para el profesor).
- [ ] Cada integrante debe pulsar **Entregar** en la plataforma.


### Videos de demostración (11 de diciembre de 2026)

- [**Video 1 — Montaje físico y Teleplot (56 s)**](https://drive.google.com/file/d/1ybfX9lEGJogKg4Vxjr9AmnDd3H7FciRV/view): muestra el montaje y posteriormente las gráficas en el monitor.
- [**Video 2 — Control PI y gráficas en Teleplot (22 s)**](https://drive.google.com/file/d/1oohxhT4SFAo-wkq3OKMSom3d1f7C0kSP/view): muestra los comandos y gráficas de corriente en pantalla.

Ambos archivos se adjuntaron y almacenaron en Google Drive para esta entrega. **IMPORTANTE:** verificar que el profesor pueda abrir los enlaces; la conexión utilizada no permitió confirmar ni establecer acceso público mediante enlace. Los clips registran el funcionamiento del montaje y Teleplot, pero no demuestran por sí solos una calibración experimental de Kt ni el equilibrio estático de la masa de 50 g.

## 8. Referencias

- [Ficha técnica ACS712 — Allegro](https://www.allegromicro.com/-/media/files/datasheets/acs712-datasheet.pdf)
- [Teleplot — Visual Studio Code Marketplace](https://marketplace.visualstudio.com/items?itemName=alexnesnes.teleplot)

---

**Nota sobre la validez del reporte:** esta documentación diferencia las mediciones experimentales, los cálculos teóricos y los valores provisionales. El proyecto cuenta con funcionamiento y evidencias parciales, pero no se presenta como completamente validado en los apartados de Kt experimental y compensación estática. **No hay evidencia para sustituir las mediciones faltantes por Kt = 0.3334 N·m/A**, que solo fue referencia para Teleplot.
