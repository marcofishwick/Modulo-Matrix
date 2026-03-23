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

#define STEREO_ALWAYS 6
#define STEREO_SLOT6 5
#define STEREO_SLOT5 4
#define STEREO_SLOT4 3
#define STEREO_SLOT3 2
#define STEREO_SLOT2 1
#define STEREO_OFF 0


#define INPUT_L		IN0
#define INPUT_R		IN1
#define INPUT_A1	IN2
#define INPUT_A2	IN3
#define INPUT_B1	IN4
#define INPUT_B2	IN5
#define INPUT_C1	IN6
#define INPUT_C2	IN7
#define INPUT_D1	IN8
#define INPUT_D2	IN9
#define OUTPUT_A1	OUT0
#define OUTPUT_A2	OUT1
#define OUTPUT_B1	OUT2
#define OUTPUT_B2	OUT3
#define OUTPUT_C1	OUT4
#define OUTPUT_C2	OUT5
#define OUTPUT_D1	OUT6
#define OUTPUT_D2	OUT7
#define OUTPUT_L	OUT8
#define OUTPUT_R	OUT9


// Definições para facilitar a leitura no código
#define OFF      0
#define RED		 1
#define BLUE     2
#define PURPLE   3

void setConnection(uint8_t input, uint8_t output, bool state);
void resetAllConnections(void);
void processConnections(void);
uint8_t returnOutput(uint8_t variable);
uint8_t returnInput(uint8_t variable);
void setLED(int cor);

#define WIRELESS_CHANNEL_MEMORY_OFFSET 0
#define WHICH_MODULE_AM_I_MEMORY_OFFSET 1
#define FIRMWARE_UPDATE_MODE_MEMORY_OFFSET 2 
#define WIRELESS_RX_ADDRESS_MEMORY_OFFSET 3 //16Bytes
#define SLOT_ROUTE_MEMORY_OFFSET (WIRELESS_RX_ADDRESS_MEMORY_OFFSET+16) //16x[2][6][2] 
#define SLOT_PARALLEL_MEMORY_OFFSET (SLOT_ROUTE_MEMORY_OFFSET+384) //16x[2][6]
#define SLOT_STEREO_MEMORY_OFFSET (SLOT_PARALLEL_MEMORY_OFFSET+192)
#define LOOP_POLARITY_MEMORY_OFFSET (SLOT_STEREO_MEMORY_OFFSET+16)
#define LOOP_CARRYOVER_MEMORY_OFFSET (LOOP_POLARITY_MEMORY_OFFSET+1)

#define MEMORY_SIZE	(LOOP_CARRYOVER_MEMORY_OFFSET+1)  

Flash(my_eeprom_storage, MEMORY_SIZE);

char wirelessMidiBuffer[15];
char rxAddrBuffer[16]={0};
uint8_t syncCounter=0;
uint8_t tryingToSync=0;
uint32_t tryingToSyncTimer=0;
uint8_t ledFlipAux=0;
uint8_t wirelessChannel=0;
uint8_t whichModuleAmI=0;

uint8_t slotRoute[2][6][2]={0};
uint8_t slotParallel[2][6]={0}; //TipRing Slot
uint8_t slotStereo=0;
uint8_t loopCarryOver=0,loopPolarity=0;
uint8_t loopState[8]={0};
uint8_t routingPointer=0;
uint8_t rotaAtual=0;

#define WIRELESS_SLAVE 2
#define EXCLUSIVE_MODULE_SYNC_CHANNEL 0xFF


uint16_t i=0,j=0,k=0;

void setup(){
	EEPROM.setStorage(&my_eeprom_storage);
	connectPin(PIN_LED_RED,OUTPUT,HIGH);
	connectPin(PIN_LED_BLUE,OUTPUT,LOW);
	
	wirelessChannel=EEPROM.read(WIRELESS_CHANNEL_MEMORY_OFFSET);
	startWireless(WIRELESS_SLAVE,wirelessChannel); //Slave e canal
	
	whichModuleAmI=EEPROM.read(WHICH_MODULE_AM_I_MEMORY_OFFSET);

	button0.begin();
	button1.begin();
	
	getRxAddr(rxAddrBuffer);
	
	resetAllConnections(); //Resetando conexões do MT8816
}

void loop(){
	button0.read();
	button1.read();
	
	if(tryingToSync==0){ //Estrutura principal de comunicação.
		if(wirelessModuleReceiveData(wirelessMidiBuffer,WIRELESS_SLAVE,wirelessChannel,whichModuleAmI)){
			switch (wirelessMidiBuffer[0]) {
				case 0xD0: // Recebi um preset chamando determinado roteamento e indicação de quais loops devo ligar.
					rotaAtual = wirelessMidiBuffer[1];
					for(i=0;i<8;i++){
						loopState[i] = bool(wirelessMidiBuffer[i+2]); 
					}
					
					
					slotStereo=EEPROM.read(SLOT_STEREO_MEMORY_OFFSET+rotaAtual); //Preenchendo o slotStereo.
					for(i=0;i<12;i++) slotParallel[i/6][i%6]=EEPROM.read(SLOT_PARALLEL_MEMORY_OFFSET+i+rotaAtual*12); //Preenchendo o slotParallel.
					for(i=0;i<24;i++) slotRoute[i/12][i/2][i%2] = EEPROM.read(SLOT_ROUTE_MEMORY_OFFSET+i+rotaAtual*24); //Preenchendo o slotRoute.
					
					resetAllConnections(); //Resetando conexões, provável que você vá precisar tirar isso daqui. Por hora, afim de testes.
					processConnections();
					
				
				break;

				case 0xD1: // Recebi as configurações do modulo
					EEPROM.write(LOOP_POLARITY_MEMORY_OFFSET,wirelessMidiBuffer[1]);
					EEPROM.write(LOOP_CARRYOVER_MEMORY_OFFSET,wirelessMidiBuffer[2]);
				break;

				case 0xD2: // Aqui eu recebo toda a matriz.
					routingPointer = wirelessMidiBuffer[1];
					EEPROM.write(SLOT_STEREO_MEMORY_OFFSET+routingPointer,wirelessMidiBuffer[2]);
					for (i=0;i<12;i++) {
						EEPROM.write(SLOT_PARALLEL_MEMORY_OFFSET+i+routingPointer*12,wirelessMidiBuffer[i+3]);
					}
				break;

				case 0xD3: // Aqui eu recebo toda a matriz.
					routingPointer = wirelessMidiBuffer[1];
					for (i=0;i<12;i++) {
						EEPROM.write(SLOT_ROUTE_MEMORY_OFFSET+i+routingPointer*24,wirelessMidiBuffer[i+2]);
					}
					//Aqui é um bom lugar pra verificar se houve atualização na rotaAtual e atualizar o som.
				break;

				case 0xD4: // Aqui eu recebo toda a matriz.
					routingPointer = wirelessMidiBuffer[1];
					for (i=0;i<12;i++) {
						EEPROM.write(SLOT_ROUTE_MEMORY_OFFSET+i+12+routingPointer*24,wirelessMidiBuffer[i+2]);
					}
				break;

				case 0xD5: // Aqui eu retorno toda a matriz.
					routingPointer = wirelessMidiBuffer[1];
					wirelessMidiBuffer[0]=0xD2;
					wirelessMidiBuffer[1]=routingPointer;
					wirelessMidiBuffer[2]=EEPROM.read(SLOT_STEREO_MEMORY_OFFSET+routingPointer);
					for (i=0;i<12;i++) {
						wirelessMidiBuffer[i+3]=EEPROM.read(SLOT_PARALLEL_MEMORY_OFFSET+i+routingPointer*12);
					}
					delay(5); //Precisa desse maldito delay.
					wirelessModuleSendData(wirelessMidiBuffer, WIRELESS_SLAVE, wirelessChannel, 15, whichModuleAmI);
					
					wirelessMidiBuffer[0]=0xD3;
					wirelessMidiBuffer[1]=routingPointer;
					for (i=0;i<12;i++) {
						wirelessMidiBuffer[i+2]=EEPROM.read(SLOT_ROUTE_MEMORY_OFFSET+i+routingPointer*24);
					}
					wirelessModuleSendData(wirelessMidiBuffer, WIRELESS_SLAVE, wirelessChannel, 14, whichModuleAmI);

					wirelessMidiBuffer[0] = 0xD4;
					wirelessMidiBuffer[1] = routingPointer;
					for (i=0;i<12;i++) {
						wirelessMidiBuffer[i+2]=EEPROM.read(SLOT_ROUTE_MEMORY_OFFSET+i+12+routingPointer*24);
					}
					wirelessModuleSendData(wirelessMidiBuffer, WIRELESS_SLAVE, wirelessChannel, 14, whichModuleAmI);
				break;

				case 0xD6: // Aqui eu retorno toda a config.
					wirelessMidiBuffer[0] = 0xD1; // Recebi as configurações do modulo
					wirelessMidiBuffer[1] = EEPROM.read(LOOP_POLARITY_MEMORY_OFFSET);
					wirelessMidiBuffer[2] = EEPROM.read(LOOP_CARRYOVER_MEMORY_OFFSET);
					delay(5); //Precisa desse maldito delay.
					wirelessModuleSendData(wirelessMidiBuffer, WIRELESS_SLAVE, wirelessChannel, 3, whichModuleAmI);
				break;

				case 0xD7: // Save
					EEPROM.commit();
				break;
				
				case 0xD8: //Erase Memory without Commit
					EEPROM.limpaRamDaEEPROM(); //Abort MIDI EEPROM.write() without Commit!
				break;
			}
		}
	}
	
	
	
	
	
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
				if(ledFlipAux) setLED(BLUE);
				else setLED(RED);
			}
			if(moduleWaitingSync()){
				wirelessChannel=getWirelessChannel(); //Pegando o canal wireless que devo trabalhar!
				whichModuleAmI=getWhichModuleAmI(); //Pegando que módulo eu sou (o 1 ou o 2)
				getRxAddr(rxAddrBuffer);
				EEPROM.write(WIRELESS_CHANNEL_MEMORY_OFFSET,wirelessChannel);
				EEPROM.write(WHICH_MODULE_AM_I_MEMORY_OFFSET,whichModuleAmI);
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
			}
			if(syncCounter==20){
				tryingToSync=2; //Falhou Sync
				tryingToSyncTimer=millis();
				setLED(RED);
			}
			if(tryingToSync==2){
				closeWireless();
				startWireless(WIRELESS_SLAVE,wirelessChannel); //Voltando o módulo wireless pro canal correto.
				tryingToSync=0;
			}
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

void processConnections(){
	uint8_t tempLine1=9; //É 9 devido a função de returnInput e returnOutput.
	uint8_t tempLine2=9;
	uint8_t tempLine3=9;
	uint8_t tempLine4=9;
	
	//Slot 1
	if(slotRoute[0][0][0]){ //Linha 1
		setConnection(INPUT_L,returnOutput(slotRoute[0][0][0]),true);
		tempLine1=slotRoute[0][0][0];
	}
	if(slotRoute[0][0][1]){ //Linha 2
		setConnection(INPUT_L,returnOutput(slotRoute[0][0][1]),true);
		tempLine2=slotRoute[0][0][1];
	}
	if(slotStereo==STEREO_ALWAYS){
		tempLine3=10; //É a única maneira de conectar o INPUT_R em algo, e pode ser o caso de não ter nada no SlotRoute, ai passo o INPUT_R pro temp.
		tempLine4=10;
		if(slotRoute[1][0][0]){  //Linha 3
			setConnection(INPUT_R,returnOutput(slotRoute[1][0][0]),true);
			tempLine3=slotRoute[1][0][0];
		}
		if(slotRoute[1][0][1]){ //Linha 4
			setConnection(INPUT_R,returnOutput(slotRoute[1][0][1]),true);
			tempLine4=slotRoute[1][0][1];
		}
	}
	
	//Slot2
	if(slotRoute[0][1][0]){ //Linha 1
		if(slotParallel[0][0]){ //Se o anterior for paralelo
			setConnection(returnInput(tempLine1),returnOutput(slotRoute[0][1][0]),true);
		}else{
			setConnection(returnInput(tempLine2),returnOutput(slotRoute[0][1][0]),true);
		}
		tempLine1=slotRoute[0][1][0];
	}
	
	if(slotRoute[0][1][1]){ //Linha 2
		if(slotParallel[0][1]){ //Se o slot 2 for paralelo.
			setConnection(returnInput(tempLine2),returnOutput(slotRoute[0][1][1]),true);
		}else{ //Slot2 não é paralelo
			if(slotParallel[0][0]){ ////Se o slot anterior for paralelo.
				setConnection(returnInput(tempLine2),returnOutput(slotRoute[0][1][1]),true);
				setConnection(returnInput(tempLine1),returnOutput(slotRoute[0][1][1]),true);
			}else{
				setConnection(returnInput(tempLine2),returnOutput(slotRoute[0][1][1]),true);
			}
		}
		tempLine2=slotRoute[0][1][1];
	}
	
	if(slotStereo=STEREO_ALWAYS){ //Aqui é tipo a mesma coisa, porque já foi aberto anteriormente sacou?
		if(slotRoute[1][1][0]){ //Linha 3
			if(slotParallel[1][0]){ //Se o anterior for paralelo
				setConnection(returnInput(tempLine3),returnOutput(slotRoute[1][1][0]),true);
			}else{
				setConnection(returnInput(tempLine4),returnOutput(slotRoute[1][1][0]),true);
			}
			tempLine3=slotRoute[1][1][0];
		}
		
		if(slotRoute[1][1][1]){ //Linha 4
			if(slotParallel[1][1]){ //Se o slot 2 for paralelo.
				setConnection(returnInput(tempLine2),returnOutput(slotRoute[1][1][1]),true);
				}else{ //Slot2 não é paralelo
				if(slotParallel[1][0]){ ////Se o slot anterior for paralelo.
					setConnection(returnInput(tempLine4),returnOutput(slotRoute[1][1][1]),true);
					setConnection(returnInput(tempLine3),returnOutput(slotRoute[1][1][1]),true);
					}else{
					setConnection(returnInput(tempLine4),returnOutput(slotRoute[1][1][1]),true);
				}
			}
			tempLine4=slotRoute[1][1][1];
		}
	}
	
	if(slotStereo=STEREO_SLOT2){ //E aqui é porque está abrindo agora.
		if(slotParallel[0][0]){
			if(slotParallel[1][1]){
				setConnection(returnInput(tempLine4),returnOutput(slotRoute[1][1][1]),true);
				setConnection(returnInput(tempLine4),returnOutput(slotRoute[1][1][1]),true);
			}
		}
	}
	
}

uint8_t returnOutput(uint8_t variable){
	switch(variable){
		case 1: return OUTPUT_A1;
		case 2: return OUTPUT_A2;
		case 3: return OUTPUT_B1;
		case 4: return OUTPUT_B2;
		case 5: return OUTPUT_C1;
		case 6: return OUTPUT_C2;
		case 7: return OUTPUT_D1;
		case 8: return OUTPUT_D2;
	}
}

uint8_t returnInput(uint8_t variable){
	switch(variable){
		case 1: return INPUT_A1;
		case 2: return INPUT_A2;
		case 3: return INPUT_B1;
		case 4: return INPUT_B2;
		case 5: return INPUT_C1;
		case 6: return INPUT_C2;
		case 7: return INPUT_D1;
		case 8: return INPUT_D2;
		case 9: return INPUT_L;
		case 10: return INPUT_R;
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