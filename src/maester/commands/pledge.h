#ifndef PLEDGE_H
#define PLEDGE_H

#include "commands.h"
#include "network.h"
#include "frame.h"
#include "client.h"
#include "envoy.h"
#include "util.h"

void handle_pledge(Command command, Realm *realm, Product** products, int total_products);
int PLEDGE_sendAllianceRequest(Realm realm, char* destination, char* file_name, int id);

#endif