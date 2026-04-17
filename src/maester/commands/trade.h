#ifndef TRADE_H
#define TRADE_H

typedef struct {
    char* name;
    int amount;
    float weight;
} Trade;

typedef struct Realm Realm;

int TRADE_sendRequest(Realm realm, char* destination, char* trade_name, char* ip, int port);

#endif