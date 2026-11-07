/*
 * wireless_saturno.cpp
 *
 * Created: 19/12/2025 11:09:00
 *  Author: fishw
 */ 

#include "wireless_saturno.h"
#include "RF24.h"

#if RF24_SPI_SPEED > 8000000
	#undef RF24_SPI_SPEED
	#define RF24_SPI_SPEED 8000000
#endif

RF24 radio(WIRELESS_CE, WIRELESS_nCSN, RF24_SPI_SPEED);

uint8_t addrTx[16];

#define MASTER 1
#define SLAVE 2

void loadTxAddr(void){
	volatile uint32_t val1, val2, val3, val4;
	volatile uint32_t *ptr1 = (volatile uint32_t *)0x0080A00C;
	volatile uint32_t *ptr = (volatile uint32_t *)0x0080A040;
	val1 = *ptr1;
	val2 = *ptr;
	ptr++;
	val3 = *ptr;
	ptr++;
	val4 = *ptr;
	
	addrTx[0]= val1;
	addrTx[1]= val1>>8;
	addrTx[2]= val1>>16;
	addrTx[3]= val1>>24;
	
	addrTx[4]= val2;
	addrTx[5]= val2>>8;
	addrTx[6]= val2>>16;
	addrTx[7]= val2>>24;
	
	addrTx[8]= val3;
	addrTx[9]= val3>>8;
	addrTx[10]= val3>>16;
	addrTx[11]= val3>>24;
	
	addrTx[12]= val4;
	addrTx[13]= val4>>8;
	addrTx[14]= val4>>16;
	addrTx[15]= val4>>24;
	
}

void loadRxAddr(char *rxAddr){
	char i=0;
	for(i=0;i<16;i++){
		addrTx[i]=rxAddr[i];
	}
}

void getRxAddr(char *rxAddr){
	char i=0;
	for(i=0;i<16;i++){
		rxAddr[i]=addrTx[i];
	}
}

void startWireless(char wirelessMode,char channel){
	byte addressTX[6] =  "peice"; //#saudades
	byte addressRX[6] =  "peic3"; //#saudades
	
	radio.begin();
	radio.setDataRate(RF24_1MBPS);
	radio.setPALevel(RF24_PA_HIGH);
	if(channel==0xFF) radio.setChannel(88); //Exceção de canal pro Módulo!
	else radio.setChannel(89+(channel*6)); //de 88 até 125 (8 possíveis opções e 125 é o valor max)
	radio.setRetries(1,5);
	if(wirelessMode==MASTER){
		radio.setAutoAck(true);
		}else{
		radio.setAutoAck(false);
	}
	radio.enableDynamicAck();
	radio.enableDynamicPayloads();
	if(wirelessMode==MASTER){
		radio.openReadingPipe(0,addressTX); //Abrindo pipes de recepção e escrita, primeiro abrir READING e DEPOIS WRITING!
		radio.openWritingPipe(addressRX);
	}
	if(wirelessMode==SLAVE){
		radio.openReadingPipe(0,addressRX); //Abrindo pipes de recepção e escrita, primeiro abrir READING e DEPOIS WRITING!
		radio.openWritingPipe(addressTX);
	}
	radio.startListening();
}

void closeWireless(void){
	radio.stopListening();
}

//Sync Protocolo:
// Slave fica aguardando
// Mestre Envia: Canal+0xF8+AddrTx
// Slave valida o canal e o 0xF8
// Slave armazena para si o AddrTx
// Slave envia: Canal+0xF9+AddrTx(do mestre)
// Mestre confirma Canal e 0xF9 e devolve Canal + 0xFA
// Slave confirma

char wirelessWaitingSync(char wirelessMode,char channel){
	char wirelessCommVector[32]={0};
	char counter=0, i=0;
	uint32_t timeoutTimer=0;
	uint8_t numBytes=0;
	
	if(wirelessMode==MASTER){ //Master
		wirelessCommVector[0]=channel;
		wirelessCommVector[1]=0xF8;
		for(i=0;i<16;i++){
			wirelessCommVector[i+2]=addrTx[i];
		}
		radio.stopListening();
		radio.write(wirelessCommVector,18);
		delayMicroseconds(500);
		radio.startListening();
		timeoutTimer=millis();
		while(millis()-timeoutTimer<40){
			if(radio.available()){
				timeoutTimer=0; //Zera condição do while.
				numBytes = radio.getDynamicPayloadSize();
				radio.read(wirelessCommVector,numBytes);
				if(wirelessCommVector[0]==channel && wirelessCommVector[1]==0xF9){ 	//se recebi resposta de sync do slave
					counter=0;
					for(i=0;i<16;i++){
						if(addrTx[i]==wirelessCommVector[i+2]){
							counter++;
						}
					}
					if(counter==16){ //deu Match!
						delay(10); //Esperando Slave ficar de boas pra ouvir!
						wirelessCommVector[0]=channel;
						wirelessCommVector[1]=0xFA;
						radio.stopListening();
						radio.write(wirelessCommVector,2);
						delayMicroseconds(500);
						radio.startListening();
						return 1; //Sucesso no Sync!
					}
				}
			}
		}
	}
	
	if(wirelessMode==SLAVE){
		if(radio.available()){
			radio.setAutoAck(true); //Slave
			uint8_t numBytes = radio.getDynamicPayloadSize();
			radio.read(wirelessCommVector,numBytes);
			if(wirelessCommVector[0]==channel && wirelessCommVector[1]==0xF8){
				for(i=0;i<16;i++){
					addrTx[i]=wirelessCommVector[i+2];
				}
				wirelessCommVector[0]=channel;
				wirelessCommVector[1]=0xF9;
				delay(10); //Esperando Master terminar envio dado que não irá receber ACK dos Slaves. (Afetado pelo SetRetries e MBPS)
				radio.stopListening();
				radio.write(wirelessCommVector,18);
				delayMicroseconds(500);
				radio.startListening();
				timeoutTimer=millis();
				while(millis()-timeoutTimer<40){
					if(radio.available()){
						timeoutTimer=0;
						numBytes = radio.getDynamicPayloadSize();
						radio.read(wirelessCommVector,numBytes);
						if(wirelessCommVector[0]==channel && wirelessCommVector[1]==0xFA){	//se recebi confirmação de sync master
							radio.setAutoAck(false); //Slave
							return 1; //Success!
						}
					}
				}
			}
			radio.setAutoAck(false); //Slave
		}
	}
	return 0;
}

char moduleTempWirelessChannel=0;
char whichModuleSouEu=0;

char getWirelessChannel(void){
	return moduleTempWirelessChannel;
}

char getWhichModuleAmI(void){
	return whichModuleSouEu;
}

//A ideia é ir para outro canal, e fazer o sync!
char moduleWaitingSync(void){
	char wirelessCommVector[32]={0};
	char counter=0, i=0;
	uint32_t timeoutTimer=0;
	uint8_t numBytes=0;
	
	if(radio.available()){
		radio.setAutoAck(true); //Slave
		uint8_t numBytes = radio.getDynamicPayloadSize();
		radio.read(wirelessCommVector,numBytes);
		if(wirelessCommVector[1]==0xF8){
			moduleTempWirelessChannel=wirelessCommVector[0];
			for(i=0;i<16;i++){
				addrTx[i]=wirelessCommVector[i+2];
			}
			whichModuleSouEu=wirelessCommVector[18];
			wirelessCommVector[0]=moduleTempWirelessChannel;
			wirelessCommVector[1]=0xF9;
			delay(10); //Esperando Master terminar envio dado que não irá receber ACK dos Slaves. (Afetado pelo SetRetries e MBPS)
			radio.stopListening();
			radio.write(wirelessCommVector,18);
			delayMicroseconds(500);
			radio.startListening();
			timeoutTimer=millis();
			while(millis()-timeoutTimer<40){
				if(radio.available()){
					timeoutTimer=0;
					numBytes = radio.getDynamicPayloadSize();
					radio.read(wirelessCommVector,numBytes);
					if(wirelessCommVector[0]==moduleTempWirelessChannel && wirelessCommVector[1]==0xFA){	//se recebi confirmação de sync master
						radio.setAutoAck(false); //Slave
						return 1; //Success!
					}
				}
			}
		}
		radio.setAutoAck(false); //Slave
	}
	return 0;
}


//Send Protocolo:
//Mestre Envia: 0xE0+Canal + AddrTx + 15Bytes Midi.
void wirelessSendData(char *wirelessBuffer,char wirelessMode,char channel,char howManyBytes){
	char wirelessCommVector[32]={0};
	char i=0;
	
	if(wirelessMode>0){
		wirelessCommVector[0]=channel + 0xE0;
		for(i=0;i<16;i++){
			wirelessCommVector[i+1]=addrTx[i];
		}
		for(i=0;i<howManyBytes;i++){
			wirelessCommVector[i+17]=wirelessBuffer[i];
		}

		radio.stopListening();
		if(wirelessMode>0){
			if(wirelessMode==SLAVE) radio.setAutoAck(true); //Slave
			radio.write(wirelessCommVector,17+howManyBytes);
			if(wirelessMode==SLAVE) radio.setAutoAck(false); //Slave
		}
		radio.startListening();
	}
}

//Send Protocolo:
//Mestre Envia: 0xA0+canal + AddrTx -> Módulo 1
//Mestre Envia: 0xB0+canal + AddrTx -> Módulo 2
void wirelessModuleSendData(char *wirelessBuffer,char wirelessMode,char channel,char howManyBytes,char whichModule){
	char wirelessCommVector[32]={0};
	char i=0;
	
	if(wirelessMode>0){
		if(whichModule==0) wirelessCommVector[0]=channel + 0xA0;
		if(whichModule==1) wirelessCommVector[0]=channel + 0xB0;
		for(i=0;i<16;i++){
			wirelessCommVector[i+1]=addrTx[i];
		}
		for(i=0;i<howManyBytes;i++){
			wirelessCommVector[i+17]=wirelessBuffer[i];
		}
		radio.stopListening();
		
		if(wirelessMode>0){
			if(wirelessMode==SLAVE) radio.setAutoAck(true); //Slave
			radio.write(wirelessCommVector,17+howManyBytes);
			if(wirelessMode==SLAVE) radio.setAutoAck(false); //Slave
		}
		radio.startListening();
	}
}

bool wirelessReceiveData(char *wirelessBuffer,char wirelessMode,char channel){
	char wirelessCommVector[32]={0};
	char counter=0,i=0;
	
	if(wirelessMode>0){
		if(radio.available()){
			uint8_t numBytes = radio.getDynamicPayloadSize();
			radio.read(wirelessCommVector,numBytes);
			if(wirelessCommVector[0]==(channel+0xE0)){ //Primeira Vez.
				for(i=0;i<16;i++){
					if(addrTx[i]==wirelessCommVector[i+1]){
						counter++;
						if(counter==16){ //DeuMatch.
							for(i=0;i<15;i++){
								wirelessBuffer[i]=wirelessCommVector[i+17];
							}
							return 1; //Código de mensagem no padrão MIDI.
						}
					}
				}
			}
		}
	}
	return 0;
}


bool wirelessModuleReceiveData(char *wirelessBuffer,char wirelessMode,char channel, char whichModule){
	char wirelessCommVector[32]={0};
	char counter=0,i=0;
	
	if(wirelessMode>0){
		if(radio.available()){
			uint8_t numBytes = radio.getDynamicPayloadSize();
			radio.read(wirelessCommVector,numBytes);
			if(	(wirelessCommVector[0]==(channel+0xA0) && whichModule==0) || (wirelessCommVector[0]==(channel+0xB0) && whichModule==1)	){ //Primeira Vez.
				for(i=0;i<16;i++){
					if(addrTx[i]==wirelessCommVector[i+1]){
						counter++;
						if(counter==16){ //DeuMatch.
							for(i=0;i<15;i++){
								wirelessBuffer[i]=wirelessCommVector[i+17];
							}
							return 1; //Código de mensagem no padrão MIDI.
						}
					}
				}
			}
		}
	}
	return 0;
}

void ignoraWireless(void){
	char wirelessCommVector[32]={0};
	if(radio.available()){
		radio.read(wirelessCommVector,32);
	}
}
