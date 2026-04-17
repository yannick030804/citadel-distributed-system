#ifndef ENVOY_H
#define ENVOY_H

#include "commands.h"
#include <unistd.h>
#include <string.h>

#define print(x) write(2, x, strlen(x))

typedef struct Realm Realm;

typedef enum {
    ENVOY_FREE,

    ENVOY_PLEDGE,  
    ENVOY_PLEDGE_SIGIL,   
    ENVOY_PLEDGE_WAITING,

    ENVOY_REQUEST_LIST,
    ENVOY_RESPOND_LIST,
    ENVOY_SEND_LIST,

    ENVOY_TRADE,
    ENVOY_SEND_ORDER,

    ENVOY_COMPLETE,
    ENVOY_EXIT
} EnvoyState;

typedef struct {
    EnvoyState type;   
    char target_realm[64]; // Nom del regne destí (array de tamaño fijo)
    char filename[128];    // Nom del fitxer (per a PLEDGE) (array de tamaño fijo)
    char dest_ip[16];    // IP de destí (per a TRADE) (array de tamaño fijo)
    int dest_port;       // Port de destí (per a TRADE)
    int id; // Identificador de l'envoy
} EnvoyTask;

typedef struct {
    EnvoyState type;  
    pid_t pid;
    int fd_write; // Pipe per enviar ordres (Pare -> Fill)
    int fd_read;  // Pipe per rebre confirmació (Fill -> Pare)
    int state; // 0 = lliure, 1 = ocupat
    char* target_realm; // Per fer el "ENVOY STATUS"
    char* filename; // Per fer el "ENVOY STATUS"
    char* current_mission; // Per fer el "ENVOY STATUS"
} Envoy;

void ENVOY_handle_envoy(Command command, Realm* realm);
void ENVOY_setup_envoys(Realm* realm);
void ENVOY_shutdown_envoys(Realm* realm);
int ENVOY_assign_initial_task(Realm* realm, EnvoyTask task);
void ENVOY_handle_result(int result, Realm* realm, int envoy_index);

#endif