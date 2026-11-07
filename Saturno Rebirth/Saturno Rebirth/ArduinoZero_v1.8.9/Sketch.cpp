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
#define RETURN_A1	IN2
#define RETURN_A2	IN3
#define RETURN_B1	IN4
#define RETURN_B2	IN5
#define RETURN_C1	IN6
#define RETURN_C2	IN7
#define RETURN_D1	IN8
#define RETURN_D2	IN9
#define SEND_A1		OUT0
#define SEND_A2		OUT1
#define SEND_B1		OUT2
#define SEND_B2		OUT3
#define SEND_C1		OUT4
#define SEND_C2		OUT5
#define SEND_D1		OUT6
#define SEND_D2		OUT7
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
uint8_t returnOutputForInversorPrepare(uint8_t variable);
uint8_t returnOutput(uint8_t variable);
uint8_t returnInput(uint8_t variable);
void setLED(int cor);
void getMatrixState();
void buildMatrixRows();
void envioDeMapa(void);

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

String codigoSerial;
uint32_t receivingDataTimeout=0;

void setup(){
	EEPROM.setStorage(&my_eeprom_storage);
	connectPin(PIN_LED_RED,OUTPUT,LOW);
	connectPin(PIN_LED_BLUE,OUTPUT,HIGH);

	// Configuração dos Pinos de Seleção de Chip (CS / AY3)
	pinMode(PIN_nAY3,   OUTPUT);
	pinMode(PIN_AY3,    OUTPUT);
	digitalWrite(PIN_nAY3, LOW);
	digitalWrite(PIN_AY3,  LOW);
	
	for(i=0; i<16; i++) {
		rxAddrBuffer[i]=EEPROM.read(WIRELESS_RX_ADDRESS_MEMORY_OFFSET+i);
	}
	loadRxAddr(rxAddrBuffer);
	
	wirelessChannel=EEPROM.read(WIRELESS_CHANNEL_MEMORY_OFFSET);
	startWireless(WIRELESS_SLAVE,wirelessChannel); //Slave e canal
	
	whichModuleAmI=EEPROM.read(WHICH_MODULE_AM_I_MEMORY_OFFSET);

	button0.begin();
	button1.begin();
	
	SerialUSB.begin(115200); //Original 115200
	
	
	
	resetAllConnections(); //Resetando conexões do MT8816
	setConnection(INPUT_L, OUTPUT_L, true); //Bypass.
	setConnection(INPUT_R, OUTPUT_R, true);
	
	/*while(1){ //Primeiro: Conecta input pro send, e depois os return pro output. Desconecta return do output e depois input do send. E BREAK BEFORE MAKE

	setConnection(INPUT_L, SEND_A1, true);
	setConnection(INPUT_L, SEND_A2, true);
	setConnection(RETURN_A1, OUTPUT_L, true);
	setConnection(RETURN_A2, OUTPUT_L, true);

	connectPin(PIN_LED_RED, OUTPUT, LOW); // LEDs indicando cadeia ativa
	connectPin(PIN_LED_BLUE, OUTPUT, HIGH);

	while(1);

	delay(3000);
		
		//while(1);
		//
		//
		//
		//setConnection(INPUT_L, SEND_A1, true);
		//setConnection(RETURN_A1, OUTPUT_L, true);
		//setConnection(INPUT_L, OUTPUT_L, false);
		//connectPin(PIN_LED_RED, OUTPUT, HIGH); // LEDs indicando cadeia ativa
		//connectPin(PIN_LED_BLUE, OUTPUT, LOW);
		//
	//
		//delay(3000);
		//
		//setConnection(INPUT_L, OUTPUT_L, true);
		//setConnection(RETURN_A1, OUTPUT_L, false);
		//setConnection(INPUT_L, SEND_A1, false);
		//connectPin(PIN_LED_RED, OUTPUT, LOW);  // LEDs indicando cadeia ativa
		//connectPin(PIN_LED_BLUE, OUTPUT, HIGH);
		//
		//delay(3000);
		
	}*/
}


bool matrixState[16][16]; // [output][input]
volatile uint16_t matrixRows[16];



uint8_t matrixTestStep = 0; // Testes de 0 até 23
bool matrixTestChanged = true; // Faz o primeiro teste ser carregado automaticamente

void loop(){
	
	if(SerialUSB.available()){
		codigoSerial=SerialUSB.readStringUntil('s');
	}
	if(codigoSerial=="atlanti"){ //Envio de Mapa
		envioDeMapa();
		codigoSerial="sent";
	}
	if(codigoSerial=="dado"){
		receivingDataTimeout=millis();
		i=0;
		while(i<MEMORY_SIZE){
			if(SerialUSB.available()){
				EEPROM.write(i,SerialUSB.read());
				i++;
				receivingDataTimeout=millis();
			}
			if(millis()-receivingDataTimeout > 100){
				EEPROM.commit();
				NVIC_SystemReset();
			}
		}
		EEPROM.commit();
		NVIC_SystemReset();
	}

	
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
					for(i=0;i<24;i++) slotRoute[i/12][(i%12)/2][i%2] = EEPROM.read(SLOT_ROUTE_MEMORY_OFFSET+i+rotaAtual*24); //Preenchendo o slotRoute.
					
					resetAllConnections(); //Resetando conexões, provável que você vá precisar tirar isso daqui. Por hora, afim de testes.
					processConnections();
				break;

				case 0xD1: // Recebi as configurações do modulo
					EEPROM.write(LOOP_POLARITY_MEMORY_OFFSET,wirelessMidiBuffer[1]);
					EEPROM.write(LOOP_CARRYOVER_MEMORY_OFFSET,wirelessMidiBuffer[2]);
					resetAllConnections(); //Resetando conexões, provável que você vá precisar tirar isso daqui. Por hora, afim de testes.
					processConnections();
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
				
				case 0xD9: //Heartbeat do Online
					wirelessMidiBuffer[0] = 0xD9;
					delay(5); //Precisa desse maldito delay.
					wirelessModuleSendData(wirelessMidiBuffer, WIRELESS_SLAVE, wirelessChannel, 1, whichModuleAmI);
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
				setLED(RED);
				delay(160);
				setLED(OFF);
				delay(160);
				setLED(RED);
				delay(160);
				setLED(OFF);
				delay(160);
				setLED(BLUE);
			}
			if(syncCounter==20){
				tryingToSync=2; //Falhou Sync
				tryingToSyncTimer=millis();
				setLED(BLUE);
			}
			if(tryingToSync==2){
				closeWireless();
				startWireless(WIRELESS_SLAVE,wirelessChannel); //Voltando o módulo wireless pro canal correto.
				tryingToSync=0;
			}
		}
	}
	
	/*	
	
	
	 // EasyButton precisa executar read() continuamente
	 // para atualizar o estado dos botões.

	button0.read();
	button1.read();


	//==================================================
	// BUTTON 1: AVANÇA
	//==================================================

	if(button1.wasPressed()){

		if(matrixTestStep < 36){

			matrixTestStep++;
			matrixTestChanged = true;
		}
	}


	//==================================================
	// BUTTON 0: VOLTA
	//==================================================

	else if(button0.wasPressed()){

		if(matrixTestStep > 0){

			matrixTestStep--;
			matrixTestChanged = true;
		}
	}


	//==================================================
	// ATUALIZA A MATRIZ SOMENTE QUANDO MUDA O TESTE
	//==================================================

	if(matrixTestChanged){

		matrixTestChanged = false;

		
		 //Desliga todas as conexões antes de ativar
		 //as conexões do teste selecionado.
		
		resetAllConnections();


		switch(matrixTestStep-1){

			case 0:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 1/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND A1 - RETURN A1 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT0 - IN2 no OUT8");

			setConnection(INPUT_L, SEND_A1, true);
			setConnection(RETURN_A1, OUTPUT_L, true);

			break;


			case 1:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 2/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND A2 - RETURN A2 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT1 - IN3 no OUT8");

			setConnection(INPUT_L, SEND_A2, true);
			setConnection(RETURN_A2, OUTPUT_L, true);

			break;


			case 2:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 3/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND B1 - RETURN B1 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT2 - IN4 no OUT8");

			setConnection(INPUT_L, SEND_B1, true);
			setConnection(RETURN_B1, OUTPUT_L, true);

			break;


			case 3:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 4/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND B2 - RETURN B2 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT3 - IN5 no OUT8");

			setConnection(INPUT_L, SEND_B2, true);
			setConnection(RETURN_B2, OUTPUT_L, true);

			break;


			case 4:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 5/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND C1 - RETURN C1 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT4 - IN6 no OUT8");

			setConnection(INPUT_L, SEND_C1, true);
			setConnection(RETURN_C1, OUTPUT_L, true);

			break;


			case 5:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 6/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND C2 - RETURN C2 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT5 - IN7 no OUT8");

			setConnection(INPUT_L, SEND_C2, true);
			setConnection(RETURN_C2, OUTPUT_L, true);

			break;


			case 6:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 7/36 - TESTANDO U30 e U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND D1 - RETURN D1 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT6 - IN8 no OUT8");

			setConnection(INPUT_L, SEND_D1, true);
			setConnection(RETURN_D1, OUTPUT_L, true);

			break;


			case 7:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 8/36 - TESTANDO U30 e U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND D2 - RETURN D2 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT7 - IN9 no OUT8");

			setConnection(INPUT_L, SEND_D2, true);
			setConnection(RETURN_D2, OUTPUT_L, true);

			break;


			case 8:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 9/36 - TESTANDO U30 e U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO TO INV0 - FROM INV0 NO OUTPUT L");
			SerialUSB.println("IN0 no TO_INV0 - FROM_INV0 no OUT8");

			setConnection(INPUT_L, TO_INV0, true);
			setConnection(FROM_INV0, OUTPUT_L, true);

			break;


			case 9:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 10/36 - TESTANDO U30 e U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO TO INV1 - FROM INV1 NO OUTPUT L");
			SerialUSB.println("IN0 no TO_INV1 - FROM_INV1 no OUT8");

			setConnection(INPUT_L, TO_INV1, true);
			setConnection(FROM_INV1, OUTPUT_L, true);

			break;


			case 10:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 11/36 - TESTANDO U30 e U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO TO INV2 - FROM INV2 NO OUTPUT L");
			SerialUSB.println("IN0 no TO_INV2 - FROM_INV2 no OUT8");

			setConnection(INPUT_L, TO_INV2, true);
			setConnection(FROM_INV2, OUTPUT_L, true);

			break;


			case 11:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 12/36 - TESTANDO U30 e U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO TO INV3 - FROM INV3 NO OUTPUT L");
			SerialUSB.println("IN0 no TO_INV3 - FROM_INV3 no OUT8");

			setConnection(INPUT_L, TO_INV3, true);
			setConnection(FROM_INV3, OUTPUT_L, true);

			break;


			//==================================================
			// TESTES DO U31 — INPUT L -> OUTPUT L
			//==================================================

			case 12:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 13/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT L NO SEND D1 - RETURN D1 NO SEND D2 - RETURN D2 NO OUTPUT L");
			SerialUSB.println("IN0 no OUT6 - IN8 no OUT7 - IN9 no OUT8");

			setConnection(INPUT_L, SEND_D1, true);
			setConnection(RETURN_D1, SEND_D2, true);
			setConnection(RETURN_D2, OUTPUT_L, true);

			break;


			case 13:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 14/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO SEND A1 - RETURN A1 NO OUTPUT L");
			SerialUSB.println("IN8 no OUT0 - IN2 no OUT8");

			setConnection(RETURN_D1, SEND_A1, true);
			setConnection(RETURN_A1, OUTPUT_L, true);

			break;


			case 14:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 15/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO SEND A2 - RETURN A2 NO OUTPUT L");
			SerialUSB.println("IN8 no OUT1 - IN3 no OUT8");

			setConnection(RETURN_D1, SEND_A2, true);
			setConnection(RETURN_A2, OUTPUT_L, true);

			break;


			case 15:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 16/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO SEND B1 - RETURN B1 NO OUTPUT L");
			SerialUSB.println("IN8 no OUT2 - IN4 no OUT8");

			setConnection(RETURN_D1, SEND_B1, true);
			setConnection(RETURN_B1, OUTPUT_L, true);

			break;


			case 16:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 17/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO SEND B2 - RETURN B2 NO OUTPUT L");
			SerialUSB.println("IN8 no OUT3 - IN5 no OUT8");

			setConnection(RETURN_D1, SEND_B2, true);
			setConnection(RETURN_B2, OUTPUT_L, true);

			break;


			case 17:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 18/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO SEND C1 - RETURN C1 NO OUTPUT L");
			SerialUSB.println("IN8 no OUT4 - IN6 no OUT8");

			setConnection(RETURN_D1, SEND_C1, true);
			setConnection(RETURN_C1, OUTPUT_L, true);

			break;


			case 18:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 19/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO SEND C2 - RETURN C2 NO OUTPUT L");
			SerialUSB.println("IN8 no OUT5 - IN7 no OUT8");

			setConnection(RETURN_D1, SEND_C2, true);
			setConnection(RETURN_C2, OUTPUT_L, true);

			break;


			case 19:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 20/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO TO INV0 - FROM INV0 NO OUTPUT L");
			SerialUSB.println("IN8 no TO_INV0 - FROM_INV0 no OUT8");

			setConnection(RETURN_D1, TO_INV0, true);
			setConnection(FROM_INV0, OUTPUT_L, true);

			break;


			case 20:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 21/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO TO INV1 - FROM INV1 NO OUTPUT L");
			SerialUSB.println("IN8 no TO_INV1 - FROM_INV1 no OUT8");

			setConnection(RETURN_D1, TO_INV1, true);
			setConnection(FROM_INV1, OUTPUT_L, true);

			break;


			case 21:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 22/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO TO INV2 - FROM INV2 NO OUTPUT L");
			SerialUSB.println("IN8 no TO_INV2 - FROM_INV2 no OUT8");

			setConnection(RETURN_D1, TO_INV2, true);
			setConnection(FROM_INV2, OUTPUT_L, true);

			break;


			case 22:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 23/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("RETURN D1 (IN8) NO TO INV3 - FROM INV3 NO OUTPUT L");
			SerialUSB.println("IN8 no TO_INV3 - FROM_INV3 no OUT8");

			setConnection(RETURN_D1, TO_INV3, true);
			setConnection(FROM_INV3, OUTPUT_L, true);

			break;


			//==================================================
			// INPUT R -> OUTPUT R
			//==================================================

			case 23:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 24/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND A1 - RETURN A1 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT0 - IN2 no OUT9");

			setConnection(INPUT_R, SEND_A1, true);
			setConnection(RETURN_A1, OUTPUT_R, true);

			break;


			case 24:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 25/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND A2 - RETURN A2 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT1 - IN3 no OUT9");

			setConnection(INPUT_R, SEND_A2, true);
			setConnection(RETURN_A2, OUTPUT_R, true);

			break;


			case 25:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 26/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND B1 - RETURN B1 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT2 - IN4 no OUT9");

			setConnection(INPUT_R, SEND_B1, true);
			setConnection(RETURN_B1, OUTPUT_R, true);

			break;


			case 26:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 27/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND B2 - RETURN B2 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT3 - IN5 no OUT9");

			setConnection(INPUT_R, SEND_B2, true);
			setConnection(RETURN_B2, OUTPUT_R, true);

			break;


			case 27:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 28/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND C1 - RETURN C1 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT4 - IN6 no OUT9");

			setConnection(INPUT_R, SEND_C1, true);
			setConnection(RETURN_C1, OUTPUT_R, true);

			break;


			case 28:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 29/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND C2 - RETURN C2 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT5 - IN7 no OUT9");

			setConnection(INPUT_R, SEND_C2, true);
			setConnection(RETURN_C2, OUTPUT_R, true);

			break;


			case 29:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 30/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND D1 - RETURN D1 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT6 - IN8 no OUT9");

			setConnection(INPUT_R, SEND_D1, true);
			setConnection(RETURN_D1, OUTPUT_R, true);

			break;


			case 30:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 31/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND D2 - RETURN D2 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT7 - IN9 no OUT9");

			setConnection(INPUT_R, SEND_D2, true);
			setConnection(RETURN_D2, OUTPUT_R, true);

			break;


			case 31:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 32/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO TO INV0 - FROM INV0 NO OUTPUT R");
			SerialUSB.println("IN1 no TO_INV0 - FROM_INV0 no OUT9");

			setConnection(INPUT_R, TO_INV0, true);
			setConnection(FROM_INV0, OUTPUT_R, true);

			break;


			case 32:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 33/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO TO INV1 - FROM INV1 NO OUTPUT R");
			SerialUSB.println("IN1 no TO_INV1 - FROM_INV1 no OUT9");

			setConnection(INPUT_R, TO_INV1, true);
			setConnection(FROM_INV1, OUTPUT_R, true);

			break;


			case 33:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 34/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO TO INV2 - FROM INV2 NO OUTPUT R");
			SerialUSB.println("IN1 no TO_INV2 - FROM_INV2 no OUT9");

			setConnection(INPUT_R, TO_INV2, true);
			setConnection(FROM_INV2, OUTPUT_R, true);

			break;


			case 34:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 35/36 - TESTANDO U30");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO TO INV3 - FROM INV3 NO OUTPUT R");
			SerialUSB.println("IN1 no TO_INV3 - FROM_INV3 no OUT9");

			setConnection(INPUT_R, TO_INV3, true);
			setConnection(FROM_INV3, OUTPUT_R, true);

			break;


			//==================================================
			// PRIMEIRO TESTE U31 — INPUT R -> OUTPUT R
			//==================================================

			case 35:

			SerialUSB.println();
			SerialUSB.println("========================================");
			SerialUSB.println("TESTE 36/36 - TESTANDO U31");
			SerialUSB.println("========================================");
			SerialUSB.println("INPUT R NO SEND D1 - RETURN D1 NO SEND D2 - RETURN D2 NO OUTPUT R");
			SerialUSB.println("IN1 no OUT6 - IN8 no OUT7 - IN9 no OUT9");

			setConnection(INPUT_R, SEND_D1, true);
			setConnection(RETURN_D1, SEND_D2, true);
			setConnection(RETURN_D2, OUTPUT_R, true);

			break;
		}
	}
	
	*/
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
 			digitalWrite(PIN_AY3,HIGH);	//CS U31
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
	getMatrixState(); //For debug.
}


void processConnections(){
	char tmbsAux=0;
	char tempLine01MustBeSummed=0;
	char tempLine23MustBeSummed=0;
	uint8_t tempLine[4]={0};
	char parallelIsOpen=0;
	char parallelTemp0ValidPath=0;
	char parallelTemp1ValidPath=0;
	char parallelTemp2ValidPath=0;
	char parallelTemp3ValidPath=0;
	char flagEspecial=0;
	char updateTempline0=0;
	char updateTempline1=0;
	char updateTempline2=0;
	char updateTempline3=0;
	
	
	// 0. PREPARING INVERSORS
	loopPolarity=EEPROM.read(LOOP_POLARITY_MEMORY_OFFSET);
	
	uint8_t inverterIndex = 0;
	for(uint8_t loop = 0; loop < 8; loop++){

		if(loopPolarity & (1U << loop)){

			if(inverterIndex >= 4){
				break;
			}

			setConnection(FROM_INV0 + inverterIndex, returnOutputForInversorPrepare(loop+1),true);
			inverterIndex++;
		}
	}

	
	// 1. INICIALIZAÇÃO
	tempLine[0] = 9; // Inicialização com INPUT_L (vide função return Input)
	tempLine[1] = 9;

	for (int i=0;i<6;i++) { 	// 2. MOTOR DE ROTEAMENTO (6 SLOTS)
		
		if(parallelIsOpen==0 && slotParallel[0][i]){ //Algoritmo de identificação de caminhos paralelos válidos
			parallelIsOpen=1;
			parallelTemp0ValidPath=0;
			parallelTemp1ValidPath=0;
		}
		
		if(slotParallel[0][i] && slotRoute[0][i][0] && loopState[slotRoute[0][i][0]-1]==1){ //tempLine0 ligado.
			parallelTemp0ValidPath=1;
		}
		
		if(slotParallel[0][i] && slotRoute[0][i][1] && loopState[slotRoute[0][i][1]-1]==1){ //tempLine1 ligado.
			parallelTemp1ValidPath=1;
		}
		if(parallelIsOpen && slotParallel[0][i]==0){
			if(parallelTemp1ValidPath && parallelTemp0ValidPath==0){
				tempLine[0]=tempLine[1];
			}
			if(parallelTemp0ValidPath && parallelTemp1ValidPath==0){
				tempLine[1]=tempLine[0];
			}
			if(parallelTemp0ValidPath && parallelTemp1ValidPath){
				tempLine01MustBeSummed=1;
			}
			parallelIsOpen=0;
			parallelTemp0ValidPath=0;
			parallelTemp1ValidPath=0;
		}
		
		if(slotStereo>0 && slotStereo<6 && i==6-slotStereo){ //Aqui é quando acontece a abertura estéreo.
			if(parallelIsOpen && parallelTemp0ValidPath==0 && parallelTemp1ValidPath==1){
				tempLine[2] = tempLine[1];
				tempLine[3] = tempLine[1];
			}
			if(parallelIsOpen && parallelTemp1ValidPath==0 && parallelTemp0ValidPath==1){
				tempLine[2] = tempLine[0];
				tempLine[3] = tempLine[0];
			}
			if(parallelIsOpen && parallelTemp0ValidPath && parallelTemp1ValidPath){ //Tem algum paralelo aberto.
				tempLine[2] = tempLine[0];
				tempLine[3] = tempLine[1];
				tempLine23MustBeSummed=1; //Vai somar o paralelo pra tirar pro lado R.
				tempLine01MustBeSummed=1;
				//Caso especial!!!
				//Acontece com abertura stereo após paralelo válido e com paralelo válido no próx local também.
				if(slotParallel[0][i] && slotRoute[0][i][1] && loopState[slotRoute[0][i][1]-1]){ //Se tiver um paralelo, após abertura, onde só tem 1 slot ligado, ai precisa corrigir.
					if(slotRoute[0][i][0]==0 || (slotRoute[0][i][0] && loopState[slotRoute[0][i][0]-1]==0)){
						flagEspecial=1;
						//tempLine[0]=tempLine[1];
					}
				}
				if(slotParallel[0][i] && slotRoute[0][i][0] && loopState[slotRoute[0][i][0]-1]){ //Se tiver um paralelo, após abertura, onde só tem 1 slot ligado, ai precisa corrigir.
					if(slotRoute[0][i][1]==0 || (slotRoute[0][i][1] && loopState[slotRoute[0][i][1]-1]==0)){
						flagEspecial=2;
						//tempLine[1]=tempLine[0];
					}
				}
			}
			if(parallelIsOpen && parallelTemp0ValidPath==0 && parallelTemp1ValidPath==0){
				tempLine[2] = tempLine[0];
				tempLine[3] = tempLine[1];
			}
			if(parallelIsOpen==0 && tempLine01MustBeSummed){
				tempLine[2] = tempLine[0];
				tempLine[3] = tempLine[1];
				tempLine23MustBeSummed=1; //Vai somar o sinal em paralelo la no lado R.
			}
			if(parallelIsOpen==0 && tempLine01MustBeSummed==0){
				tempLine[2] = tempLine[0];
				tempLine[3] = tempLine[1];
			}
		}
		if (slotRoute[0][i][1] && loopState[slotRoute[0][i][1]-1]) { //TempLine1, linha principal do lado L
			setConnection(returnInput(tempLine[1]), returnOutput(slotRoute[0][i][1]), true);
			updateTempline1=1;
			if(tempLine01MustBeSummed && slotParallel[0][i]==1){ //Ajuda a fechar corretamente um paralelo antes de outro paralelo, situação bem específica.
				setConnection(returnInput(tempLine[0]), returnOutput(slotRoute[0][i][1]), true);
			}
			if (slotParallel[0][i] == 0) { //Caso não seja paralelo, atualiza também o templine[0]. E caso seja paralelo, e não tem nada no slot, o templine vem herdade de trás mesmo.
				setConnection(returnInput(tempLine[0]), returnOutput(slotRoute[0][i][1]), true); //Isso ajuda a encerrar caso tenha um paralelo anterior. Caso não tenha, só repete a conexão mesmo.
				tempLine[0] = slotRoute[0][i][1];
			}
			tmbsAux=1; //Auxiliar de fechamento do tempLineMustBeSummed
		}
		//There is a valid parallel path? Varre daqui em diante enquanto houver paralelo e procura por algo ligado no path0, se achar é valido, faz nada. Se não achar temp0=temp1.

		if (slotParallel[0][i] && slotRoute[0][i][0] && loopState[slotRoute[0][i][0]-1]) {
			setConnection(returnInput(tempLine[0]), returnOutput(slotRoute[0][i][0]), true);
			updateTempline0=1;
			if(tempLine01MustBeSummed && slotParallel[0][i]==1){ //Ajuda a fechar corretamente um paralelo antes de outro paralelo, situação bem específica.
				setConnection(returnInput(tempLine[1]), returnOutput(slotRoute[0][i][0]), true);
			}
			tmbsAux=1; //Auxiliar de fechamento do tempLineMustBeSummed
		}
		if(updateTempline1){tempLine[1] = slotRoute[0][i][1];updateTempline1=0;}
		if(updateTempline0){tempLine[0] = slotRoute[0][i][0];updateTempline0=0;}
		if(tmbsAux==1){
			tmbsAux=0;
			tempLine01MustBeSummed=0;
		}
		if(flagEspecial){
			if(flagEspecial==1) tempLine[0]=tempLine[1];
			if(flagEspecial==2) tempLine[1]=tempLine[0];
			flagEspecial=0;
		}
	}

	// 3. FINALIZAÇÃO 
	setConnection(returnInput(tempLine[0]), OUTPUT_L, true);
	setConnection(returnInput(tempLine[1]), OUTPUT_L, true);
	
	
	
	// 1. INICIALIZAÇÃO ROTA 2
	if(slotStereo==0){
		tempLine[2] = tempLine[0]; 
		tempLine[3] = tempLine[1];
	}
	if(slotStereo==6){
		tempLine[2] = 10; // Inicialização com INPUT_R (vide função return Input)
		tempLine[3] = 10;
	}	
	
	for (int i=6-slotStereo;i<6;i++) { 	// 2. MOTOR DE ROTEAMENTO (6 SLOTS) 
		if(parallelIsOpen==0 && slotParallel[1][i]){ //Algoritmo de identificação de caminhos paralelos válidos
			parallelIsOpen=1;
			parallelTemp2ValidPath=0;
			parallelTemp3ValidPath=0;
		}
		
		if(slotParallel[1][i] && slotRoute[1][i][0] && loopState[slotRoute[1][i][0]-1]==1){ //tempLine0 ligado.
			parallelTemp2ValidPath=1;
		}
		
		if(slotParallel[1][i] && slotRoute[1][i][1] && loopState[slotRoute[1][i][1]-1]==1){ //tempLine1 ligado.
			parallelTemp1ValidPath=1;
		}
		if(parallelIsOpen && slotParallel[1][i]==0){
			if(parallelTemp3ValidPath && parallelTemp2ValidPath==0){
				tempLine[2]=tempLine[3];
			}
			if(parallelTemp2ValidPath && parallelTemp3ValidPath==0){
				tempLine[3]=tempLine[2];
			}
			if(parallelTemp2ValidPath && parallelTemp3ValidPath){
				tempLine23MustBeSummed=1;
			}
			parallelIsOpen=0;
			parallelTemp0ValidPath=0;
			parallelTemp1ValidPath=0;
		}
		
		if (slotRoute[1][i][1] && loopState[slotRoute[1][i][1]-1]) {
			setConnection(returnInput(tempLine[3]), returnOutput(slotRoute[1][i][1]), true);
			updateTempline3=1;
			if(tempLine23MustBeSummed && slotParallel[1][i]==1){ //Ajuda a fechar corretamente um paralelo antes de outro paralelo, situação bem específica.
				setConnection(returnInput(tempLine[2]), returnOutput(slotRoute[1][i][1]), true);
			}
			if (slotParallel[1][i] == 0) { //Caso não seja paralelo, atualiza também o templine[0]. E caso seja paralelo, e não tem nada no slot, o templine vem herdade de trás mesmo.
				setConnection(returnInput(tempLine[2]), returnOutput(slotRoute[1][i][1]), true); //Como não tem paralelo anterior, não tem necessidade de setar a conexão do tempLine[0]
				tempLine[2] = slotRoute[1][i][1];
			}
			tmbsAux=1; //Auxiliar de fechamento do tempLineMustBeSummed
		}

		if (slotParallel[1][i] && slotRoute[1][i][0] && loopState[slotRoute[1][i][0]-1]) {
			setConnection(returnInput(tempLine[2]), returnOutput(slotRoute[1][i][0]), true);
			updateTempline2=1;
			if(tempLine23MustBeSummed && slotParallel[1][i]==1){ //Ajuda a fechar corretamente um paralelo antes de outro paralelo, situação bem específica.
				setConnection(returnInput(tempLine[3]), returnOutput(slotRoute[1][i][0]), true);
			}
			tmbsAux=1; //Auxiliar de fechamento do tempLineMustBeSummed
		}
		if(updateTempline3){tempLine[3] = slotRoute[1][i][1];updateTempline3=0;}
		if(updateTempline2){tempLine[2] = slotRoute[1][i][0];updateTempline2=0;}
		if(tmbsAux==1){
			tmbsAux=0;
			tempLine23MustBeSummed=0;
		}
	}
	
	//OBS: Em relação a abertura stereo quando vindo de um paralelo: Caso não seja paralelo, automaticamente ele já tá juntando os sinais. Caso seja paralelo precisa setar a conexão.

	// 3. FINALIZAÇÃO ROTA 2
	setConnection(returnInput(tempLine[2]), OUTPUT_R, true);
	setConnection(returnInput(tempLine[3]), OUTPUT_R, true);
	
	getMatrixState(); //For debug.
	
}

uint8_t returnOutputForInversorPrepare(uint8_t variable){
	switch(variable){
		case 1: return SEND_A1;
		case 2: return SEND_A2;
		case 3: return SEND_B1;
		case 4: return SEND_B2;
		case 5: return SEND_C1;
		case 6: return SEND_C2;
		case 7: return SEND_D1;
		case 8: return SEND_D2;
	}
}

uint8_t returnOutput(uint8_t variable)
{
	if(variable < 1 || variable > 8){
		return 255;
	}

	uint8_t loop = variable - 1;

	if(loopPolarity & (1U << loop)){

		uint8_t inverterIndex = 0;

		for(uint8_t i = 0; i < loop; i++){
			if(loopPolarity & (1U << i)){
				inverterIndex++;
			}
		}

		const uint8_t toInv[4] = {
			TO_INV0,
			TO_INV1,
			TO_INV2,
			TO_INV3
		};

		if(inverterIndex < 4){
			return toInv[inverterIndex];
		}

		return 255;
	}

	switch(variable){
		case 1: return SEND_A1;
		case 2: return SEND_A2;
		case 3: return SEND_B1;
		case 4: return SEND_B2;
		case 5: return SEND_C1;
		case 6: return SEND_C2;
		case 7: return SEND_D1;
		case 8: return SEND_D2;
	}

	return 255;
}

uint8_t returnInput(uint8_t variable){
	switch(variable){
		case 1: return RETURN_A1;
		case 2: return RETURN_A2;
		case 3: return RETURN_B1;
		case 4: return RETURN_B2;
		case 5: return RETURN_C1;
		case 6: return RETURN_C2;
		case 7: return RETURN_D1;
		case 8: return RETURN_D2;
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

void getMatrixState() {

	for (uint8_t output = 0; output < 16; output++) {

		for (uint8_t input = 0; input < 16; input++) {

			if (input < 8) {
				matrixState[output][input] = matrix0.getState(output, input);
			} else {
				matrixState[output][input] = matrix1.getState(output, input - 8);
			}
		}
	}
	buildMatrixRows();
}

void buildMatrixRows(){
	for (uint8_t output = 0; output < 16; output++) {
		uint16_t row = 0;

		for (uint8_t input = 0; input < 16; input++) {
			if (matrixState[output][input]) {
				row |= ((uint16_t)1 << input);
			}
		}

		matrixRows[output] = row;
	}
}

void envioDeMapa(void){
	SerialUSB.print(MEMORY_SIZE);
	SerialUSB.print("soulwyxSize");
	delay(10);
	
	for(i=0;i<MEMORY_SIZE;i++){
		SerialUSB.write(EEPROM.read(i));
		delayMicroseconds(133);
	}
	SerialUSB.print("soulwyxDOOM");
}

