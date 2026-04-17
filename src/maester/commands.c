#include "commands.h"
#include "util.h"
#include "list.h"
#include "pledge.h"
#include "trade.h"
#include "envoy.h"
#include "config.h"

int execute_command(Command command, Realm* realm, Product** products, int* total_products, int* sigint_received){
    if(strcasecmp(command.name, "LIST") == 0){
        LIST_handler(command, realm, products, *total_products);
    } else if(strcasecmp(command.name, "PLEDGE") == 0){
        handle_pledge(command, realm, products, *total_products);
    } else if(strcasecmp(command.name, "START") == 0){
        handle_trade(command, realm, sigint_received);
    } else if(strcasecmp(command.name, "ENVOY") == 0){
        ENVOY_handle_envoy(command, realm);
    } else if(strcasecmp(command.name, "EXIT") == 0 && command.num_arguments == 0){
        return 1;
    } else{
        unknownCommand();
    }
    return 0;
}

// BUCLE PRINCIPAL
void start(Realm* realm, Product** products, int* total_products, int* sigint_received) {
    char buffer[256];
    int buf_pos = 0;
    int exit_flag = 0;
    char* cadena = NULL;
    
    fd_set read_fds;
    int max_fd;

    write(1, "$ ", 2);

    while (!exit_flag && !(*sigint_received)) {
        FD_ZERO(&read_fds);
        FD_SET(STDIN_FILENO, &read_fds); 
        max_fd = STDIN_FILENO;

        for (int i = 0; i < realm->num_envoys; i++) {
            if (realm->envoys[i].state == 1) {
                FD_SET(realm->envoys[i].fd_read, &read_fds);
                if (realm->envoys[i].fd_read > max_fd) {
                    max_fd = realm->envoys[i].fd_read;
                }
            }
        }

        int activity = select(max_fd + 1, &read_fds, NULL, NULL, NULL);

        if (activity < 0){
            break;
        } 
        if (*sigint_received){
            break;
        }

        for (int i = 0; i < realm->num_envoys; i++) {
            if (realm->envoys[i].state == 1 && FD_ISSET(realm->envoys[i].fd_read, &read_fds)) {
                int result;
                int n = read(realm->envoys[i].fd_read, &result, sizeof(int));
                
                if (n > 0) {
                    ENVOY_handle_result(result, realm, i);

                    realm->envoys[i].state = 0;
                    sprintf(realm->envoys[i].current_mission, "FREE");
                    realm->envoys[i].target_realm[0] = '\0';
                }
            }
        }

        if (FD_ISSET(STDIN_FILENO, &read_fds)) {
            char c;
            int n = read(STDIN_FILENO, &c, 1);
            if (n > 0) {
                if (c == '\n') { 
                    buffer[buf_pos] = '\0';
                    buf_pos = 0;

                    Command command = {NULL, NULL, 0};
                    if (tokenize(buffer, &command)) {
                        exit_flag = execute_command(command, realm, products, total_products, sigint_received);
                        freeCommands(command);
                    }
                    if (!exit_flag) write(1, "$ ", 2);
                } else {
                    if (buf_pos < 255) {
                        buffer[buf_pos++] = c;
                    }
                }
            }
        }
    }

    if(*sigint_received == 1){
        write(1, "\n", 1);
    }

    int len = asprintf(&cadena, "The Maester of %s signs off. The ravens rest.\n", realm->name);
    write(1, cadena, len);
    free(cadena);
}