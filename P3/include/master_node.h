#ifndef MASTER_NODE_H
#define MASTER_NODE_H

// Nodo maestro: sondea el enlace y dirige los cambios de configuración
// para minimizar el tiempo de transmisión sin bajar de los umbrales de
// RSSI y SNR
void masterBegin();
void masterUpdate();

#endif
