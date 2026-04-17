#ifndef LIST_H
#define LIST_H

#include "commands.h"
#include "frame.h"
#include "network.h"

void LIST_handler(Command command, Realm* realm, Product** products, int total_products);
void LIST_listProductsRealm(char* name, Realm realm, char* ip, int port);

#endif