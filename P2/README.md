# Autores

[Ubay Antonio Batista Santana](https://github.com/UbayBatista)<br>
[Ángel Sergio Reyes Guedes](https://github.com/asergiorg)

# Ejercicio propuesto

El proyecto consiste en implementar un sistema de comunicación serie entre dos microcontroladores con roles diferenciados para gestionar de forma remota dos sensores de ultrasonidos SRF02.

Por un lado, el **dispositivo revisor** actúa como interfaz con el usuario a través de la línea de comandos. Se encarga de interpretar las órdenes recibidas, enviar las peticiones correspondientes al segundo microcontrolador y mostrar por pantalla el resultado de cada operación:

- `help`: despliega la guía de uso del sistema junto con el listado de comandos disponibles y su sintaxis.
- `us <srf02> {one-shot | on <period_ms> | off}`: controla el modo de disparo del sensor indicado (`<srf02>`). Permite realizar una única lectura puntual (`one-shot`), activar el muestreo continuo según un intervalo en milisegundos (`on <period_ms>`) o detener las mediciones periódicas activas (`off`).
- `us <srf02> unit {us | inc | cm | ms}`: cambia la unidad en la que el sensor especificado (`<srf02>`) expresa sus mediciones (microsegundos, pulgadas, centímetros o milisegundos).
- `us <srf02> delay <ms>`: configura el tiempo de guarda mínimo (en milisegundos) que debe transcurrir entre dos disparos consecutivos del sensor `<srf02>`.
- `us <srf02> status`: consulta y devuelve los parámetros actuales del sensor `<srf02>`, incluyendo su dirección I2C, el retardo mínimo entre disparos, la unidad de medida configurada y si el modo periódico está activo.
- `us`: lista los sensores de ultrasonidos que se encuentran conectados y disponibles en el nodo sensor.

Todas las peticiones generan siempre una respuesta por parte del sistema, ya sea una confirmación de ejecución, los datos solicitados o un código descriptivo en caso de error.

Por otro lado, el **controlador de sensores** recibe las tramas del revisor, interactúa directamente con los SRF02 por el bus I2C para aplicar los cambios o tomar lecturas, y devuelve tanto los datos obtenidos como las posibles incidencias detectadas.

## Formato de los Mensajes

### 1. Mensaje del Revisor (32 bits)
Estructura de la trama enviada desde el Revisor hacia los Sensores:

| Rango de bits | Tamaño | Campo | Descripción |
| :--- | :--- | :--- | :--- |
| **0 - 7** | 8 bits | Byte de operación | Código de la operación a realizar (`help`, `us`). |
| **8 - 15** | 8 bits | Identificador sensor | ID del sensor destino. |
| **16 - 19** | 4 bits | 1er parámetro | Comando específico a ejecutar. |
| **20 - 23** | 4 bits | 2º parámetro | Unidad de medida (aplica cuando corresponde). |
| **24 - 31** | 8 bits | Valor especificado | Valor numérico en milisegundos. |

#### Códigos del mensaje del Revisor:
* **Byte de operación (bits 0-7):**
  * `help`: `00`
  * `us`: `01`
* **1er parámetro (bits 16-19):**
  * `one-shot`: `1000`
  * `on`: `0001`
  * `off`: `1110`
  * `unit`: `0111`
  * `delay`: `0100`
  * `status`: `1101`
* **2º parámetro - Unidades (bits 20-23):**
  * `Us`: `XX00`
  * `Inc`: `XX01`
  * `Cm`: `XX10`
  * `Ms`: `XX11`

---

### 2. Mensaje de Respuesta de Sensores (32 bits)
Estructura de la respuesta estándar enviada por el controlador de Sensores:

| Rango de bits | Tamaño | Campo | Descripción |
| :--- | :--- | :--- | :--- |
| **0 - 7** | 8 bits | Byte de operación | Operación a la que se responde. |
| **8 - 15** | 8 bits | Identificador del sensor | ID del sensor que responde. |
| **16 - 19** | 4 bits | 1er parámetro | Parámetro asociado a la respuesta. |
| **20** | 1 bit | `E` (Flag de error) | `0` si la operación ha ido bien, `1` si ha ido mal. |
| **21 - 23** | 3 bits | 2º parámetro | Segundo parámetro de respuesta. |
| **24 - 31** | 8 bits | Identificador del error | Código descriptivo en caso de fallo (`E = 1`). |

---

## Entramado para Transferencia Continua de Datos

Para el envío de múltiples bloques de datos (como en `status`, lecturas periódicas, `one-shot` o listado de sensores), se unifica la transmisión mediante una cabecera de inicio, los bloques de carga útil (payload) y una cabecera de cierre.

### 1. Inicio de Trama (16 bits)
Tamaño diferenciado para ser fácilmente identificable en el bus:

| Rango de bits | Tamaño | Campo | Valor / Descripción |
| :--- | :--- | :--- | :--- |
| **0 - 3** | 4 bits | Inicio de trama | `1111` |
| **4 - 7** | 4 bits | Tipo de trama | Identifica el tipo de datos a transmitir (ver tabla abajo). |
| **8 - 15** | 8 bits | Bloques de datos a enviar | Número entero (`int`) de bloques que componen la transmisión. |

**Códigos de Tipo de Trama (bits 4-7):**
* `sensors`: `XX00`
* `one-shot`: `XX01`
* `periodic`: `XX10`
* `status`: `XX11`

---

### 2. Payloads (Bloques de Datos)

#### A. Formato para `status` (40 bits)
| Rango de bits | Tamaño | Campo | Descripción |
| :--- | :--- | :--- | :--- |
| **0 - 7** | 8 bits | Identificador del sensor | ID del sensor. |
| **8 - 15** | 8 bits | Dirección I2C | Dirección física en el bus I2C. |
| **16 - 23** | 8 bits | Retardo mínimo | Tiempo mínimo de retardo configurado. |
| **24 - 28** | 5 bits | `X` | Bits sin uso. |
| **29** | 1 bit | `F` (Flag de periodicidad) | `0` si está desactivado, `1` si lo está. |
| **30 - 31** | 2 bits | Unid. | Unidad de medida configurada (`00`: us, `01`: inc, `10`: cm, `11`: ms). |
| **32 - 39** | 8 bits | Tiempo mediciones periódicas | Intervalo configurado para lecturas periódicas. |

#### B. Formato para Mediciones (24 bits)
| Rango de bits | Tamaño | Campo | Descripción |
| :--- | :--- | :--- | :--- |
| **0 - 5** | 6 bits | Identificador del sensor | ID del sensor que realiza la medición. |
| **6 - 7** | 2 bits | Unid. | Unidad de la medida (`00`: us, `01`: inc, `10`: cm, `11`: ms). |
| **8 - 23** | 16 bits | Distancia medida | Valor numérico de la lectura. |

#### C. Respuesta al comando `us` (24 bits)
| Rango de bits | Tamaño | Campo | Descripción |
| :--- | :--- | :--- | :--- |
| **0 - 7** | 8 bits | Identificador del sensor | ID del sensor disponible. |
| **8 - 15** | 8 bits | Dirección I2C | Dirección I2C del sensor. |
| **16 - 23** | 8 bits | Bits de relleno | Padding para completar los 3 bytes. |

---

### 3. Final de Trama (16 bits)
Marca el cierre de la transmisión y permite verificar la integridad del número de bloques enviados:

| Rango de bits | Tamaño | Campo | Valor / Descripción |
| :--- | :--- | :--- | :--- |
| **0 - 3** | 4 bits | Final de trama | `0000` |
| **4 - 7** | 4 bits | Tipo de trama | Identifica el tipo de datos transmitidos. |
| **8 - 15** | 8 bits | Bloques de datos enviados | Número entero (`int`) de bloques transmitidos. |

**Códigos de Tipo de Trama (bits 4-7):**
* `sensors`: `XX00`
* `one-shot`: `XX01`
* `periodic`: `XX10`
* `status`: `XX11`

---

## Apartado opcional bus CAN

En este caso, optamos por implementar la comunicación mediante el bus CAN, adaptando el entramado definido al campo de datos de dicho protocolo para realizar la transmisión. Para ello, se utilizaron las funciones de la librería: [arduino-CAN](https://github.com/sandeepmistry/arduino-CAN)