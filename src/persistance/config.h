#ifndef CONFIG_H
#define CONFIG_H

#define _GNU_SOURCE
#include <stdlib.h> // Per atoi
#include <string.h> // Per strlen
#include <unistd.h> // Per read i write
#include <fcntl.h>  // Per open, close
#include <stdio.h>
#include <signal.h>
#include <pthread.h> // For mutex

#include "trade.h"
#include "envoy.h"
#define print(x) write(2, x, strlen(x))

typedef struct Product {
    char name[100];
    int amount;
    float weight;
} Product;

typedef struct Route {
    char* name;
    char* ip;
    int port;
    int alliance; //0 = no, 1 = si, 2 = pending, 3 = failed, 4 = on_pending, 5 = aceptado, esperando confirmación, 6 = rechazado, 7 rechazado esperando confirmación --> per saber el estado de la alianza
    int activo; // 0 = no, 1 = si --> para saber si el maester está activo
    int list; //0 = no, 1 = si, 2 = pending, 3 = failed --> per saber si ha enviat la llista de productes
    int connected;  // 0 = no, 1 = si --> para saber si es un maester que está directamente conectado a través de rutas
    Product* products;
    int total_products;
    char* trade;
    int trade_status; //0 = no, 1 = si
    Trade* tradeList;
    int total_trade;
    char* incoming_filename; // Nom del fitxer que estem rebent
    int incoming_fd;         // File descriptor del fitxer obert
    int incoming_file_size;  // Mida total esperada
    int current_received;    // Bytes rebuts fins ara
    char expected_md5[33];   // MD5 que ens ha dit el header
} Route;

typedef struct Realm {
    char* name;
    char* route;
    int num_envoys;
    char* ip;
    int port;
    Route* routes;
    int num_routes;
    pthread_mutex_t pledge_mutex;   // Mutex para proteger las variables de pledge
    int shut_down;
    // Estat de la transferència actual
    Envoy *envoys;
} Realm;

int read_inventory(char* filename, int* totalProducts, Product** products);
void free_inventory(Product** products);
int read_realm(char* filename, Realm* realm);
void free_realm(Realm realm);

#endif