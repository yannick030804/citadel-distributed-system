#ifndef NETWORK_H
#define NETWORK_H

#include "util.h"
#include "config.h"
#include "server.h"
#include "frame.h"
#include "client.h"

typedef struct Frame{
    uint8_t type;
    char origin[20];
    char destination[20];
    uint16_t data_length;
    char data[275];
    uint16_t checksum;
}Frame;

typedef struct Data{
    Realm realm;
    Product* products;
    int num_products;
    int fd_socket;  // Socket del servidor
}Data;

void* network(void* args);

#endif