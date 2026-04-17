#include "envoy.h"
#include "util.h"
#include "network.h"
#include "list.h"
#include "pledge.h"
#include "trade.h"
#include "config.h"
#include <sys/wait.h>
#include <signal.h>

void ENVOY_status(Realm* realm) {
    for (int i = 0; i < realm->num_envoys; i++) {
        char* msg;
        char* status_str = (realm->envoys[i].state == 0) ? "FREE" : realm->envoys[i].current_mission;
        
        asprintf(&msg, "Envoy %d: %s\n", i+1, status_str);
        write(1, msg, strlen(msg));
        free(msg);
    }
}

int ENVOY_assign_initial_task(Realm* realm, EnvoyTask task) {
    int envoy_idx = -1;
    for (int i = 0; i < realm->num_envoys; i++) {
        if (realm->envoys[i].state == 0) {
            envoy_idx = i;
            break;
        }
    }

    if (envoy_idx == -1) {
        char* msg = "\rAll envoys are occupied. Your command must wait.\n";
        print(msg);
        return 0; 
    }

    realm->envoys[envoy_idx].state = 1;
    strncpy(realm->envoys[envoy_idx].target_realm, task.target_realm, 63);
    realm->envoys[envoy_idx].target_realm[63] = '\0';

    strncpy(realm->envoys[envoy_idx].filename, task.filename, 127);
    realm->envoys[envoy_idx].filename[127] = '\0';

    
    if (task.type == ENVOY_PLEDGE) {
        snprintf(realm->envoys[envoy_idx].current_mission, 128, "PLEDGE to %s", task.target_realm);
        realm->envoys[envoy_idx].type = ENVOY_PLEDGE;
    } else if (task.type == ENVOY_REQUEST_LIST) {
        snprintf(realm->envoys[envoy_idx].current_mission, 128, "LIST REQUEST to %s", task.target_realm);
        realm->envoys[envoy_idx].type = ENVOY_REQUEST_LIST;
    } else if (task.type == ENVOY_RESPOND_LIST) {
        snprintf(realm->envoys[envoy_idx].current_mission, 128, "SEND LIST to %s", task.target_realm);
        realm->envoys[envoy_idx].type = ENVOY_RESPOND_LIST;
    } else if (task.type == ENVOY_TRADE) {
        snprintf(realm->envoys[envoy_idx].current_mission, 128, "TRADE SEND to %s", task.target_realm);
        realm->envoys[envoy_idx].type = ENVOY_TRADE;
    } else {
        snprintf(realm->envoys[envoy_idx].current_mission, 128, "On Mission");
    }

    task.id = envoy_idx + 1;
    write(realm->envoys[envoy_idx].fd_write, &task, sizeof(EnvoyTask));
    
    return 1;
}

void ENVOY_handle_result(int result, Realm* realm, int envoy_index) {
    if(realm->envoys[envoy_index].type == ENVOY_PLEDGE_WAITING) {
        if(!result) {
            for (int i = 0; i < realm->num_routes; i++) {
                if (strcasecmp(realm->envoys[envoy_index].target_realm, realm->routes[i].name) == 0) {
                    realm->routes[i].alliance = 3; 
                    char* cadena = NULL;
                    asprintf(&cadena, "\rAlliance with %s failed.\n$ ", realm->envoys[envoy_index].target_realm);
                    print(cadena);
                    free(cadena);
                    break;
                }
            }
        }
    } 
}

int ENVOY_wait_timeout(int fd) {
    fd_set read_fds;
    struct timeval tv;

    FD_ZERO(&read_fds);
    FD_SET(fd, &read_fds);

    tv.tv_sec = 120;
    tv.tv_usec = 0;

    int ret = select(fd + 1, &read_fds, NULL, NULL, &tv);

    if (ret == -1) {
        print("Error while waiting for response.\n");
        return 0;
    } else if (ret == 0) {
        print("\rAlliance failed due to timeout\n$ ");
        return 0;
    } else {
        print("\rAlliance response received on time.\n$ ");
        return 1;
    }
}

void ENVOY_run_envoy(int pipe_in, int pipe_out, Realm* realm) {
    signal(SIGINT, SIG_IGN);
    EnvoyTask task;
    
    while(1) {
        int n = read(pipe_in, &task, sizeof(EnvoyTask));

        if (n <= 0){
            break;
        }

        int success = 1;

        switch(task.type) {
            case ENVOY_PLEDGE: // TASK_PLEDGE
                success = PLEDGE_sendAllianceRequest(*realm, task.target_realm, task.filename, task.id);
                break;
            case ENVOY_PLEDGE_SIGIL: // TASK_SEND_SIGIL
                success = FRAME_sendSigil(*realm, task.target_realm);
                break;
            case ENVOY_PLEDGE_WAITING: // TASK_PLEDGE_WAITING
                success = ENVOY_wait_timeout(pipe_in);
                if (success) {
                    EnvoyTask aux;
                    read(pipe_in, &aux, sizeof(EnvoyTask));

                    if(aux.type == ENVOY_EXIT){
                        write(pipe_out, &success, sizeof(int));
                        close(pipe_in);
                        close(pipe_out);
                        free_realm(*realm);
                        exit(0);
                    }
                }
                write(pipe_out, &success, sizeof(int));
                break;
            case ENVOY_REQUEST_LIST: // TASK_REQUEST_LIST
                LIST_listProductsRealm(task.target_realm, *realm, task.dest_ip, task.dest_port);
                break;
            case ENVOY_RESPOND_LIST:
                FRAME_sendListResponse(task.dest_ip, task.dest_port, *realm, task.target_realm);
                break;
            case ENVOY_SEND_LIST: // TASK_SEND_LIST
                FRAME_sendList(*realm, task.target_realm, task.dest_ip, task.dest_port);
                break;
            case ENVOY_TRADE: // TASK_SEND_ORDER
                //TRADE_sendRequest(*realm, realm->routes[index].name, trade_file, filename, index);
                TRADE_sendRequest(*realm, task.target_realm, task.filename, task.dest_ip, task.dest_port);
                break;
            case ENVOY_SEND_ORDER:
                FRAME_sendTrade(*realm, task.filename, task.target_realm, task.dest_ip, task.dest_port);
                break;
            case ENVOY_COMPLETE: // TASK_COMPLETE
                write(pipe_out, &success, sizeof(int));
                break;
            case ENVOY_EXIT:
                write(pipe_out, &success, sizeof(int));
                close(pipe_in);
                close(pipe_out);
                free_realm(*realm);
                exit(0);
                break;
            default:
                success = 0;
                write(pipe_out, &success, sizeof(int));
                break;
        }

        if(!success && (task.type != ENVOY_COMPLETE)){
            write(pipe_out, &success, sizeof(int));
        }

    }
    
    free_realm(*realm);
    exit(0);
}

void ENVOY_setup_envoys(Realm* realm) {
    for (int i = 0; i < realm->num_envoys; i++) {
        int fd_parent_to_child[2];
        int fd_child_to_parent[2];

        pipe(fd_parent_to_child);
        pipe(fd_child_to_parent);

        pid_t pid = fork();

        if (pid == 0) {
            close(fd_parent_to_child[1]); 
            close(fd_child_to_parent[0]); 
            
            // Close pipe fds from previously created envoys
            for (int j = 0; j < i; j++) {
                if (realm->envoys[j].fd_write >= 0) {
                    close(realm->envoys[j].fd_write);
                }
                if (realm->envoys[j].fd_read >= 0) {
                    close(realm->envoys[j].fd_read);
                }
            }
            
            ENVOY_run_envoy(fd_parent_to_child[0], fd_child_to_parent[1], realm);
            
            exit(0);
        } else {
            close(fd_parent_to_child[0]);
            close(fd_child_to_parent[1]); 

            realm->envoys[i].pid = pid;
            realm->envoys[i].fd_write = fd_parent_to_child[1];
            realm->envoys[i].fd_read = fd_child_to_parent[0];
            realm->envoys[i].state = 0; 
        }
    }
}

void ENVOY_shutdown_envoys(Realm* realm) {
    if (realm->envoys == NULL || realm->num_envoys == 0) {
        return;
    }

    for (int i = 0; i < realm->num_envoys; i++) {
        if (realm->envoys[i].pid > 0 && realm->envoys[i].fd_write >= 0) {
            EnvoyTask exit_task;
            memset(&exit_task, 0, sizeof(EnvoyTask));
            exit_task.type = ENVOY_EXIT;
            exit_task.id = i + 1;

            write(realm->envoys[i].fd_write, &exit_task, sizeof(EnvoyTask));
        }
    }

    for (int i = 0; i < realm->num_envoys; i++) {
        if (realm->envoys[i].pid > 0) {
            int result;
            read(realm->envoys[i].fd_read, &result, sizeof(int));
            
            waitpid(realm->envoys[i].pid, NULL, 0);
        }

        if (realm->envoys[i].fd_write >= 0) {
            close(realm->envoys[i].fd_write);
            realm->envoys[i].fd_write = -1;
        }
        if (realm->envoys[i].fd_read >= 0) {
            close(realm->envoys[i].fd_read);
            realm->envoys[i].fd_read = -1;
        }
    }
}

void ENVOY_handle_envoy(Command command, Realm* realm) {
    
    if(command.num_arguments == 0){
        missingArguments(command.name);
    } else if(strcasecmp(command.arguments[0], "STATUS") == 0 && command.num_arguments == 1){
        ENVOY_status(realm);
    } else {
        unknownCommand();
    }
}