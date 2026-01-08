#include <stdint.h>

#include "Arduino.h"
#include "EasyButton.h"
#include "MT8816.h"
#include "FlashAsEEPROM_SAMD.h"
#include "wiring_saturno.h"

uint32_t blinkTimer;
uint8_t oldPreset, preset;

EasyButton button0(PIN_B0);
EasyButton button1(PIN_B1);
void decrementPreset(void);
void incrementPreset(void);

MT8816 matrix0(PIN_RESET, PIN_STROBE, PIN_DATA, PIN_AY0, PIN_AY1, PIN_AY2, PIN_AX0, PIN_AX1, PIN_AX2, PIN_AX3);
MT8816 matrix1(PIN_RESET, PIN_STROBE, PIN_DATA, PIN_AY0, PIN_AY1, PIN_AY2, PIN_AX0, PIN_AX1, PIN_AX2, PIN_AX3);

//INS (Y)
enum{
	IN4=0,
	IN5,
	IN6,
	IN7,
	IN3,
	IN2,
	IN1,
	IN0,
	IN8,			//a partir desta linha a função setConnection já consegue deduzir qual dos dois chips e operar o endereço correspondente
	IN9,
	FROM_INV0=12,
	FROM_INV1,
	FROM_INV2,
	FROM_INV3
};

//OUTS (X)
enum{
	OUT7=0,
	OUT6,
	OUT5,
	OUT4,
	OUT3,
	OUT2,
	TO_INV3,
	TO_INV2,
	TO_INV1,
	TO_INV0,
	OUT1=12,
	OUT0,
	OUT9,
	OUT8
};


#define INPUT_L			IN0
#define INPUT_R			IN1
#define RETURN_A_L		IN2
#define RETURN_A_R		IN3
#define RETURN_B_L		IN4
#define RETURN_B_R		IN5
#define RETURN_C_L		IN6
#define RETURN_C_R		IN7
#define RETURN_D_L		IN8
#define RETURN_D_R		IN9
#define SEND_A_L		OUT0
#define SEND_A_R		OUT1
#define SEND_B_L		OUT2
#define SEND_B_R		OUT3
#define SEND_C_L		OUT4
#define SEND_C_R		OUT5
#define SEND_D_L		OUT6
#define SEND_D_R		OUT7
#define OUTPUT_L		OUT8
#define OUTPUT_R		OUT9


void setConnection(uint8_t input, uint8_t output, bool state);
void resetAllConnections(void);

#define SWITCH_MEMORY_OFFSET	0
#define MEMORY_SIZE				(SWITCH_MEMORY_OFFSET+32)  //	2x16 pontos X conectados com 8 pontos Y (cada byte da memória se refere a um ponto X)

Flash(my_eeprom_storage, MEMORY_SIZE);

void setup()
{
	connectPin(PIN_LED_RED,OUTPUT,HIGH);
	connectPin(PIN_LED_BLUE,OUTPUT,LOW);

	button0.begin();
	button1.begin();
	button0.onPressed(decrementPreset);
	button1.onPressed(incrementPreset);
	

	//EEPROM.setStorage(&my_eeprom_storage);
	
	oldPreset=127;
}

void loop()
{	
	button0.read();
	button1.read();
	
	if(preset!=oldPreset){
		switch(preset){
			case 0:
			digitalWrite(PIN_LED_RED,HIGH);
			digitalWrite(PIN_LED_BLUE,LOW);
			resetAllConnections();
			setConnection(INPUT_L,SEND_A_L,CONNECTED);
			setConnection(RETURN_A_L,SEND_C_L,CONNECTED);
			setConnection(RETURN_C_L,OUTPUT_L,CONNECTED);
			break;
			case 1:
			digitalWrite(PIN_LED_RED,LOW);
			digitalWrite(PIN_LED_BLUE,HIGH);
			resetAllConnections();
			setConnection(INPUT_L,SEND_C_L,CONNECTED);
			setConnection(RETURN_C_L,SEND_A_L,CONNECTED);
			setConnection(RETURN_A_L,OUTPUT_L,CONNECTED);
			break;
			case 2:
			digitalWrite(PIN_LED_RED,HIGH);
			digitalWrite(PIN_LED_BLUE,HIGH);
			resetAllConnections();
 			setConnection(INPUT_L,SEND_A_L,CONNECTED);
 			setConnection(INPUT_L,SEND_C_L,CONNECTED);
 			setConnection(RETURN_A_L,OUTPUT_L,CONNECTED);
			setConnection(RETURN_C_L,OUTPUT_L,CONNECTED);
			break;
			default:
			digitalWrite(PIN_LED_RED,LOW);
			digitalWrite(PIN_LED_BLUE,LOW);
			resetAllConnections();
			break;
		}
		oldPreset=preset;
	}
	
	//if(millis()-blinkTimer>1000){
		//digitalWrite(PIN_LED_BLUE,!digitalRead(PIN_LED_BLUE));
		//digitalWrite(PIN_LED_RED,!digitalRead(PIN_LED_RED));
		//blinkTimer=millis();
	//}
}

void decrementPreset(){
	preset=(preset+2)%3;	//3 presets: vermelho, azul, roxo
}

void incrementPreset(){
	preset=(preset+1)%3;	//3 presets: vermelho, azul, roxo
}
	
void setConnection(uint8_t input, uint8_t output, bool state){
	
	uint8_t selectedChip=input/8;
	
	switch(selectedChip){
		case 0:
 			digitalWrite(PIN_nAY3,HIGH);	//CS U30
 			digitalWrite(PIN_AY3,LOW);		//NOT CS U31
			matrix0.setState(output, input%8, state);
			break;
		case 1:
 			digitalWrite(PIN_nAY3,LOW);	//NOT CS U30
 			digitalWrite(PIN_AY3,HIGH);		//CS U31
			matrix1.setState(output, input%8, state);
			break;
	}
}

void resetAllConnections(){	//necessário reset manual porque fixamos GND no pino RESET
	
	uint8_t i, j, selectedChip;
	
	for(i=0;i<16;i++){
		selectedChip=i/8;
		switch(selectedChip){
			case 0:
				for(j=0;j<16;j++){
					//if(matrix0.getState(j, i%8)){		//idealmente resetar apenas as que estão setadas, mas quando reprogramado o SAMD21 não guardou os valores do array "states", então ele acorda achando que ta tudo desconectado, o que não é verdade
 						digitalWrite(PIN_nAY3,HIGH);	//CS U30
 						digitalWrite(PIN_AY3,LOW);		//NOT CS U31
						matrix0.setState(j, i%8, DISCONNECTED);
					//}
				}
				break;
			case 1:
				for(j=0;j<16;j++){
					//if(matrix1.getState(j, i%8)){			//idealmente resetar apenas as que estão setadas, mas quando reprogramado o SAMD21 não guardou os valores do array "states", então ele acorda achando que ta tudo desconectado, o que não é verdade
						digitalWrite(PIN_nAY3,LOW);	//NOT CS U30
						digitalWrite(PIN_AY3,HIGH);		//CS U31
						matrix1.setState(j, i%8, DISCONNECTED);
					//}
				}
				break;
		}
	}
	
}