/*
 * wireless_saturno.h
 *
 * Created: 19/12/2025 11:09:36
 *  Author: fishw
 */ 


#ifndef WIRELESS_SATURNO_H_
#define WIRELESS_SATURNO_H_


void loadTxAddr(void);

void loadRxAddr(char *rxAddr);

void getRxAddr(char *rxAddr);

void startWireless(char wirelessMode,char channel);

void closeWireless(void);

void setWirelessPipesAndChannel(char wirelessMode,char channel);

char wirelessWaitingSync(char wirelessMode,char channel);

char getWirelessChannel(void);

char getWhichModuleAmI(void);

char moduleWaitingSync(void);

void wirelessSendData(char *wirelessBuffer,char wirelessMode,char channel,char howManyBytes);

void wirelessModuleSendData(char *wirelessBuffer,char wirelessMode,char channel,char howManyBytes,char whichModule);

bool wirelessReceiveData(char *wirelessBuffer,char wirelessMode,char channel);

bool wirelessModuleReceiveData(char *wirelessBuffer,char wirelessMode,char channel, char whichModule);

void ignoraWireless(void);

#endif /* WIRELESS_SATURNO_H_ */