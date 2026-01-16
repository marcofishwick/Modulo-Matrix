#include <stdint.h>

#include "Arduino.h"
#include "EasyButton.h"
#include <FlashAsEEPROM.h>
#include "MT8816.h"
#include "wiring_saturno.h"
#include "wireless_saturno.h"

uint32_t blinkTimer;
uint8_t oldPreset, preset;

EasyButton button0(PIN_B0);
EasyButton button1(PIN_B1);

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


// Definições para facilitar a leitura no código
#define OFF      0
#define RED		 1
#define BLUE     2
#define PURPLE   3

void setConnection(uint8_t input, uint8_t output, bool state);
void resetAllConnections(void);
void setLED(int cor);

#define WIRELESS_CHANNEL_MEMORY_OFFSET 0
#define FIRMWARE_UPDATE_MODE_MEMORY_OFFSET 1 
#define WIRELESS_RX_ADDRESS_MEMORY_OFFSET 2 //16Bytes
#define MEMORY_SIZE	(WIRELESS_RX_ADDRESS_MEMORY_OFFSET+16)  

Flash(my_eeprom_storage, MEMORY_SIZE);

char rxAddrBuffer[16]={0};
uint8_t syncCounter=0;
uint8_t tryingToSync=0;
uint32_t tryingToSyncTimer=0;
uint8_t ledFlipAux=0;
uint8_t wirelessChannel=0;

#define WIRELESS_SLAVE 2
#define EXCLUSIVE_MODULE_SYNC_CHANNEL 0xFF


uint16_t i=0,j=0,k=0;

void setup(){
	EEPROM.setStorage(&my_eeprom_storage);
	connectPin(PIN_LED_RED,OUTPUT,HIGH);
	connectPin(PIN_LED_BLUE,OUTPUT,LOW);
	
	wirelessChannel=EEPROM.read(WIRELESS_CHANNEL_MEMORY_OFFSET);
	startWireless(WIRELESS_SLAVE,wirelessChannel); //Slave e canal

	button0.begin();
	button1.begin();
}

void loop(){
	button0.read();
	button1.read();
	
	if(tryingToSync==0 && (button0.pressedFor(1000) || button1.pressedFor(1000)) ){
		tryingToSync=1;
		ledFlipAux=0;
		closeWireless();
		startWireless(WIRELESS_SLAVE,EXCLUSIVE_MODULE_SYNC_CHANNEL);
	}
	if(tryingToSync){ //Estou tentando Syncar.
		if(tryingToSync==1){
			if(millis()-tryingToSyncTimer>500){
				tryingToSyncTimer=millis();
				syncCounter++;
				ledFlipAux^=1;
				if(ledFlipAux){
					setLED(BLUE);
				}else{
					setLED(RED);
				}
			}
			if(moduleWaitingSync()){
				wirelessChannel=getWirelessChannel();
				EEPROM.write(WIRELESS_CHANNEL_MEMORY_OFFSET,wirelessChannel);
				getRxAddr(rxAddrBuffer);
				for(i=0;i<16;i++){
					EEPROM.write(WIRELESS_RX_ADDRESS_MEMORY_OFFSET+i,rxAddrBuffer[i]);
				}
				EEPROM.commit();
				tryingToSync=2; //Syncou
				tryingToSyncTimer=millis();
				setLED(OFF);
				delay(160);
				setLED(PURPLE);
				delay(160);
				setLED(OFF);
				delay(160);
				setLED(PURPLE);
				delay(160);
				setLED(OFF);
				delay(160);
				setLED(PURPLE);
				tryingToSync=0;
			}
			if(syncCounter==20){
				tryingToSync=2; //Falhou Sync
				tryingToSyncTimer=millis();
				
				setLED(RED);
			}
		}
		if(tryingToSync==2){
			/*setLED(OFF);
			delay(200);
			setLED(BLUE);
			delay(100);
			setLED(RED);
			delay(100);
			setLED(BLUE);
			delay(100);
			setLED(RED);
			delay(100);
			setLED(PURPLE);*/
			tryingToSync=0;
		}
	}
	
		
	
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




void setLED(int cor) {
  switch (cor) {
    case PURPLE:    // Caso 3
      digitalWrite(PIN_LED_RED, HIGH);
      digitalWrite(PIN_LED_BLUE, HIGH);
      break;

    case RED: // Caso 1
      digitalWrite(PIN_LED_RED, HIGH);
      digitalWrite(PIN_LED_BLUE, LOW);
      break;

    case BLUE:     // Caso 2
      digitalWrite(PIN_LED_RED, LOW);
      digitalWrite(PIN_LED_BLUE, HIGH);
      break;

    case OFF:      // Caso 0
    default:       // Se receber qualquer outro valor, desliga
      digitalWrite(PIN_LED_RED, LOW);
      digitalWrite(PIN_LED_BLUE, LOW);
      break;
  }
}