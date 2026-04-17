#define _GNU_SOURCE
#include "network.h"
#include "envoy.h"
#include <signal.h>
#include <unistd.h>

Data data;
pthread_t thread_socket;

void handle_sigint(){    
    data.realm.shut_down = 1;
    
    close(0);
    
    if(data.fd_socket >= 0){
        close(data.fd_socket);
        data.fd_socket = -1;
    }
}

int main(int argc, char** argv) {

    if(argc != 3){
        write(1, "Maester <config.dat> <stock.db>\n", strlen("Maester <config.dat> <stock.db>\n"));
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);

    data.realm.shut_down = 0;
    data.fd_socket = -1;

    char* cadena = NULL;
    int len = 0;
    
    int valid = read_realm(argv[1], &data.realm);

    if(!valid){
        return 1;
    }

    data.num_products = 0;
    valid = read_inventory(argv[2], &data.num_products, &data.products);

    if(!valid){
        free_realm(data.realm);
        return 1;
    }

    len = asprintf(&cadena, "Master of %s initialized. The board is set.\n", data.realm.name);
    write(1, cadena, len);
    free(cadena);

    signal(SIGINT, handle_sigint);

    pthread_create(&thread_socket, NULL, network, &data);

    start(&data.realm, &data.products, &data.num_products, &data.realm.shut_down);

    pthread_kill(thread_socket, SIGINT);

    pthread_join(thread_socket, NULL);

    CLIENT_sendNotification(data.realm);

    ENVOY_shutdown_envoys(&data.realm);
    
    free_realm(data.realm);
    free_inventory(&data.products);

    return 0;
}