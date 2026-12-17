# Autores

[Ubay Antonio Batista Santana](https://github.com/UbayBatista)     
[Ángel Sergio Reyes Guedes](https://github.com/asergiorg)

# Trabajo realizado

El ejemplo anterior puede servir de base para plantear un esquema que permita optimizar, entiéndase minimizar, los tiempos de transmisión entre dos nodos de una red privada LoRa. La idea es ir ajustando progresivamente los parámetros de configuración de las radios con el objetivo de reducir el tiempo de transmisión, pero garantizando que el SNR y RSSI de los paquetes recibidos se mantiene por encima de ciertos umbrales.

Nótese que será necesario definir un pequeño protocolo de comunicación entre los nodos para poder coordinar los ajustes en la configuración de las radios. Uno de los nodos, el nodo maestro, deberá llevar la iniciativa a la hora de activar cambios en la configuración. Estos cambios deberán notificarse al otro nodo, o nodo esclavo, antes de cambiar efectivamente la configuración de cualquiera de las radios, para que los nodos puedan seguir comunicando por radio.
# Solución

El proyecto genera dos programas a partir del mismo código: el del **nodo maestro** y el del **nodo esclavo**. Ambos arrancan con una configuración segura y robusta (`SAFE_CONFIG`). El maestro va proponiendo configuraciones cada vez más rápidas y se queda con la más rápida que mantiene el RSSI y el SNR por encima de los umbrales **en los dos sentidos** del enlace.

## Estructura

```
include/             Cabeceras
  settings.h           Direcciones, umbrales, tiempos y configuración segura
  lora_config.h        Configuración de radio: validación, empaquetado y tiempo en el aire
  radio.h              Envío y recepción de paquetes con la librería LoRa
  protocol.h           Formato de los mensajes del protocolo
  duty_cycle.h         Intervalo entre envíos (duty cycle del 1 %)
  pmic.h               Inicialización del gestor de alimentación BQ24195L
  master_node.h        Lógica del nodo maestro
  optimizer.h          Elección de la siguiente configuración e historial (maestro)
  slave_node.h         Lógica del nodo esclavo
src/                 Implementaciones (.cpp) de las cabeceras anteriores
  main.cpp             Punto de entrada común a los dos nodos
```

`main.cpp` es el mismo para los dos nodos. El papel del nodo se elige al compilar con el entorno de PlatformIO, que define la macro `NODE_MASTER` o `NODE_SLAVE`. Según la macro, `setup()` y `loop()` llaman a `masterBegin()`/`masterUpdate()` o a `slaveBegin()`/`slaveUpdate()`:

```bash
pio run -e master -t upload   # placa maestra
pio run -e slave  -t upload   # placa esclava
```

## Formato de los paquetes

Todos los paquetes miden 6 bytes (48 bits) y no llevan una cabecera aparte. Los campos van seguidos, del bit más significativo del byte 0 al menos significativo del byte 5:

| Bits | Campo | Codificación |
| :--- | :--- | :--- |
| 8 | Id de la pareja | `PAIR_ID`, el mismo en maestro y esclavo |
| 3 | Tipo de mensaje | Ver tabla siguiente |
| 8 | Id del mensaje | Contador del maestro, de 0 a 255 y vuelta a empezar |
| 4 | Ancho de banda | Índice en la tabla de anchos de banda (0 - 9) |
| 3 | SF | `SF - 6` |
| 2 | CR | `CR - 5` |
| 5 | Potencia | `TxPower - 2` |
| 7 | RSSI del último paquete recibido del otro nodo | `-RSSI` (de 0 a -127 dBm, resolución 1 dB) |
| 8 | SNR del último paquete recibido del otro nodo | `4 · SNR` con signo (resolución 0,25 dB) |

El paquete se ha reducido de 10 a 6 bytes:

- **Sin direcciones**: el tipo de mensaje ya indica el sentido (el maestro envía `PROBE` y `CONFIG_REQ`; el esclavo, el resto). Los paquetes de otras redes los descarta la propia radio gracias a una sync word propia (`LORA_SYNC_WORD`). Además, se rechazan los paquetes de otra longitud, de tipo desconocido o con una configuración fuera de rango.
- **Id de pareja de 8 bits**: cada nodo descarta los paquetes cuyo Id no coincide con su `PAIR_ID`. Así, otro nodo que use la misma sync word no puede sondear al esclavo ni cambiarle la configuración con un `CONFIG_REQ`, y tampoco puede hacerse pasar por el esclavo ante el maestro. Cada pareja debe compilarse con un `PAIR_ID` distinto.
- **Sin byte de longitud**: LoRa ya la transmite en su cabecera explícita. Con SF 6 se usa cabecera implícita (obligatoria en el SX1276) y ambos nodos asumen la longitud fija de 6 bytes.
- **Id de 8 bits**: solo sirve para emparejar cada petición con su respuesta, y nunca hay más de una pendiente.
- **RSSI de 7 bits**: la librería da el RSSI en dBm enteros, así que la resolución de 0,5 dB anterior no aportaba nada.

| Tipo | Código | Sentido | Configuración que lleva |
| :--- | :--- | :--- | :--- |
| `PROBE` | `0x01` | maestro → esclavo | La actual |
| `REPORT` | `0x02` | esclavo → maestro | La actual |
| `CONFIG_REQ` | `0x03` | maestro → esclavo | La propuesta |
| `CONFIG_ACK` | `0x04` | esclavo → maestro | La aceptada |
| `CONFIG_NACK` | `0x05` | esclavo → maestro | La rechazada (fuera de rango) |

Cada respuesta del esclavo lleva el mismo Id que el mensaje al que responde. Así el maestro descarta las respuestas que llegan tarde.

## Funcionamiento

1. **Sondeo**: el maestro envía un `PROBE` y el esclavo responde con un `REPORT` que indica con qué RSSI y SNR recibió el sondeo. El maestro mide a su vez el `REPORT`, así que conoce la calidad del enlace en los dos sentidos.
2. **Propuesta**: si la calidad supera los umbrales, el maestro estudia las configuraciones que están a un paso de la actual (ancho de banda mayor, SF menor o CR menor). De ellas elige la de menor tiempo en el aire que no se haya descartado antes.
3. **Cambio coordinado**: el maestro envía `CONFIG_REQ` con la configuración actual. El esclavo responde `CONFIG_ACK` y cambia su radio cuando termina de transmitirlo. El maestro cambia la suya al recibir el `ACK`.
4. **Verificación**: el siguiente `PROBE` se envía ya con la configuración nueva. Si la calidad es buena en `VALIDATION_PROBES` sondeos seguidos (3 por defecto), se vuelve al paso 2. Si no lo es, la configuración se descarta y se pide volver a la anterior, que se guarda en un historial.
5. **Convergencia**: cuando ninguna configuración vecina es más rápida, el maestro sigue sondeando periódicamente. Si el enlace empeora (por ejemplo, porque se alejan los nodos), retrocede a configuraciones más lentas.

### Tolerancia a fallos

- **No llega la respuesta**: el maestro espera la respuesta como máximo el tiempo de ida y vuelta más un margen. Después reenvía el mensaje cuando el duty cycle lo permite.
- **La configuración nueva no funciona**: si el esclavo no responde tras `MAX_ATTEMPTS` sondeos, el maestro vuelve a la configuración anterior y descarta la nueva. Si el esclavo no oye al maestro con la configuración nueva en un tiempo calculado a partir de esos mismos intentos, también vuelve a la anterior.
- **Enlace perdido**: si se pierde la comunicación con una configuración que ya funcionaba (`LINK_LOST_ATTEMPTS` fallos seguidos en el maestro, o un tiempo equivalente sin noticias en el esclavo), los dos nodos vuelven a `SAFE_CONFIG` y la optimización empieza de cero.

### Duty cycle

El tiempo entre dos envíos es como mínimo 100 veces el tiempo en el aire del paquete, lo que respeta el duty cycle del 1 %. Se usa el mayor entre el tiempo en el aire teórico (fórmula del manual del SX1276) y el medido, y nunca menos de `MIN_TX_INTERVAL_MS`. Con la configuración segura (BW 62,5 kHz, SF 10), un paquete dura unos 577 ms, así que los primeros pasos tardan casi un minuto cada uno. A medida que la configuración se acelera, los pasos son mucho más rápidos.

### Parámetros ajustables

Todos están en [`include/settings.h`](include/settings.h) y deben coincidir en los dos nodos: palabra de sincronización (distinta para cada equipo), umbrales `RSSI_THRESHOLD_DBM` y `SNR_THRESHOLD_DB`, configuración segura e intentos y márgenes de tiempo.

## Cambios respecto al ejemplo de partida

- El Id del mensaje se desplazaba 7 bits en lugar de 8, y al recibirlo el orden de las dos lecturas no estaba garantizado. Ahora se leen por separado.
- El filtro de direcciones `(recipient & localAddress) == localAddress` aceptaba mensajes dirigidos a otras direcciones. Finalmente se ha eliminado la cabecera de direcciones y longitud: la sync word separa las redes y el tipo de mensaje indica el sentido (ver [Formato de los paquetes](#formato-de-los-paquetes)).
- El callback de recepción se ejecuta dentro de una interrupción: ahora solo copia el paquete, y el procesado y la escritura por el puerto serie se hacen en `loop()`.
- El SNR se codifica con su resolución real (0,25 dB) y el ancho de banda se muestra en kHz.
- Se activa el CRC para que la radio descarte los paquetes corruptos.
- El nodo no se queda bloqueado esperando al monitor serie, para que pueda funcionar con batería.
