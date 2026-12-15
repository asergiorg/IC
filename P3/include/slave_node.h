#ifndef SLAVE_NODE_H
#define SLAVE_NODE_H

// Nodo esclavo: responde a los sondeos del maestro y aplica los cambios de
// configuración que este le pide. Si deja de oírlo, vuelve a una
// configuración conocida por su cuenta
void slaveBegin();
void slaveUpdate();

#endif
