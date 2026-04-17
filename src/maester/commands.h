#ifndef COMMANDS_H
#define COMMANDS_H
#define _GNU_SOURCE

#include <signal.h>

typedef struct Realm Realm;
typedef struct Product Product;

typedef struct {
    char* name;
    char** arguments;
    int num_arguments;
} Command;

void start(Realm* realm, Product** products, int* total_products, int* sigint_received);
void handle_trade(Command command, Realm* realm, int* sigint_received);

#endif