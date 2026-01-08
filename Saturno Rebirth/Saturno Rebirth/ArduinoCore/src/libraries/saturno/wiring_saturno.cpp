/*
 * wiring_saturno.cpp
 *
 * Created: 29/05/2025 10:06:52
 *  Author: fishw
 */ 

#include "wiring_saturno.h"
#include "wiring_digital.h"
#include "variant.h"

void disconnectPin( uint32_t ulPin)
{
	// Handle the case the pin isn't usable as PIO
	if ( g_APinDescription[ulPin].ulPinType == PIO_NOT_A_PIN )
	{
		return ;
	}

	// Set pin mode according to chapter '22.6.3 I/O Pin Configuration'

	// Set pin to input high-Z mode
	PORT->Group[g_APinDescription[ulPin].ulPort].PINCFG[g_APinDescription[ulPin].ulPin].reg=(uint8_t)(PORT_PINCFG_INEN|PORT_PINCFG_PULLEN) ;
	PORT->Group[g_APinDescription[ulPin].ulPort].DIRCLR.reg = (uint32_t)(1<<g_APinDescription[ulPin].ulPin) ;
}

void connectPin( uint32_t ulPin,  uint32_t ulMode, uint32_t ulVal)
{
	pinMode(ulPin,ulMode);
	digitalWrite(ulPin,ulVal);
}