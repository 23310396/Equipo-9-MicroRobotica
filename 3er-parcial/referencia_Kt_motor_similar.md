# Estimación documental de Kt — motorreductor comparable, no identificación exacta

**Propósito:** aprovechar la alternativa de la consigna que permite estimar una constante de torque con ficha técnica, **sin atribuir al motor del equipo datos que no están confirmados**.

## 1. Identificación disponible del equipo

- Inscripciones leídas previamente en fotos del motor del equipo: **12 V, 140 RPM**, «**4.3 KG**» y un identificador referido como «**XS-451**».
- No hay confirmación documental de que «XS-451» sea el código de fabricante ni de que su relación de reducción y bobinado coincidan con un **GM25-370**.
- La notación «4.3 KG» de la etiqueta **no especifica claramente una unidad de torque**, pero sí coincide numéricamente con los **4.3 kg·cm nominales** de una variante comparable.

## 2. Referencia externa verificable: GM25-370 12 V, 140 RPM, 45:1

La ficha comercial de UNIT Electronics especifica, para la versión **GM25-370 de 12 V y 140 RPM**:

| Característica de la referencia | Valor publicado |
|---|---:|
| Tensión | 12 V |
| Velocidad sin carga | 140 RPM |
| Reducción | 45:1 |
| Velocidad nominal bajo carga | 70 RPM |
| Torque nominal | 4.3 kgf·cm, aprox. 0.42 N·m |
| Corriente nominal | hasta 0.8 A |
| Corriente sin carga | hasta 0.070 A |
| Torque de bloqueo | 8.5 kgf·cm |
| Corriente de bloqueo | hasta 2 A |

**Fuente consultada:** [UNIT Electronics — GM25-370 12 V 140 RPM](https://uelectronics.com/producto/gm-25-370-motor-con-encoder-12v-dc-140rpm-330rpm/). Estos datos son para un **modelo de referencia comparable**, no para el motor físico del equipo.

## 3. Estimación de Kt nominal a partir de esa referencia

Se convierte torque nominal:

```text
tau_nominal_ref = 4.3 kgf·cm × 0.0980665 N·m/(kgf·cm)
                = 0.421686 N·m
```

Si se **adopta 0.8 A como aproximación al punto nominal**, aun cuando la ficha lo especifica como un límite de corriente y no como una lectura exacta:

```text
Kt_ref_nominal = 0.421686 N·m / 0.8 A ≈ 0.527 N·m/A
```

**Kt_ref_nominal ≈ 0.53 N·m/A es únicamente una estimación por ficha de motor similar.** Una aproximación de torque útil incremental en el eje requeriría además descontar la corriente sin carga y considerar fricción/eficiencia, de modo que el valor de 0.527 **no es una constante intrínseca verificada**. No se cuenta con datos suficientes para calcular incertidumbre ni identificar el bobinado exacto.

Como comparación, dividir los valores referenciales de *bloqueo* daría:

```text
Kt_ref_bloqueo ≈ (8.5 × 0.0980665 N·m)/(2 A)
               ≈ 0.417 N·m/A
```

Este segundo cociente también supone que una corriente **máxima publicada** es el valor de un punto de operación exacto; **no debe presentarse como medición ni justificación para bloquear físicamente el eje**.

Los distintos puntos nominal/bloqueo arrojan valores diferentes porque no constituyen un conjunto de datos experimental de la misma condición, y la reductora introduce pérdidas.

## 4. Relación con las gráficas del equipo

Las gráficas ya registradas en Teleplot se realizaron con **Kt = 0.3334 N·m/A**, un valor **provisional previo** derivado de otro supuesto de motor comparable. No se alterarán retrospectivamente las imágenes ni se reemplazará su etiqueta por 0.53.

Una referencia de 80 mA produciría **solo como cálculo ilustrativo**:

```text
Kt_ref = 0.527 N·m/A
I_obj = 0.080 A
tau_ref_teorica = 0.527 × 0.080 ≈ 0.0422 N·m
```

La carga experimental de 50 g a 15 cm genera aprox. **0.0736 N·m** de torque gravitacional *a las 3*, y 50 g a 5 cm, **0.0245 N·m**. El motorreductor sostiene ambos casos **sin energía**, lo cual demuestra que la fricción interna es importante. Dividir esos torques entre la lectura de corriente con los 12 V apagados **no constituye una calibración de Kt**.

## 5. Estado de validación y uso correcto en la entrega

- **Cumplido:** cálculo documental, con unidades y fuente, basado en una variante comparable.
- **No verificado:** correspondencia exacta de esa ficha con el motor del equipo.
- **No medido:** Kt experimental del eje real y su incertidumbre.
- **No demostrado:** regulación estable de torque efectivo ante carga.
- **Sí comprobado:** adquisición de corriente mediante ACS712, implementación de PI, variación del PWM, gráficas, movimiento de masa conocida y límites documentados.

**Nota para el profesor:** el cálculo documental proporciona una referencia técnica de magnitud, pero la constante específica del conjunto motriz queda pendiente de instrumentación con medición de torque y corriente simultáneos.
