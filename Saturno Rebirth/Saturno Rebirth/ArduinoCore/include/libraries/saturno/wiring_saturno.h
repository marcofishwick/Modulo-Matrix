/*
 * wiring_saturno.h
 *
 * Created: 29/05/2025 10:06:29
 *  Author: fishw
 */ 


#ifndef WIRING_SATURNO_H_
#define WIRING_SATURNO_H_

#include <stdint.h>

#define INPUT_HIGH_Z  (0x4)

void disconnectPin( uint32_t ulPin);
void connectPin( uint32_t ulPin,  uint32_t ulMode, uint32_t ulVal);


#endif /* WIRING_SATURNO_H_ */