#include "frame.h"
#include "client.h"
#include <ctype.h>
#include "config.h"

void FRAME_parseConnection(char** ip, int* port, char* origin);

static Trade* copy_trade_list(Trade* source, int count) {
    if (count == 0 || source == NULL) return NULL;
    
    Trade* copy = malloc(sizeof(Trade) * count);
    if (copy == NULL) return NULL;
    
    for (int i = 0; i < count; i++) {
        copy[i].name = strdup(source[i].name);
        copy[i].amount = source[i].amount;
        copy[i].weight = source[i].weight;
    }
    return copy;
}

static void clear_trade_list(Route* route) {
    if (route == NULL || route->tradeList == NULL) {
        return;
    }

    for (int i = 0; i < route->total_trade; i++) {
        free(route->tradeList[i].name);
        route->tradeList[i].name = NULL;
    }

    free(route->tradeList);
    route->tradeList = NULL;
    route->total_trade = 0;
}

static void reset_incoming_transfer(Data* data, int index) {
    if (data->realm.routes[index].incoming_fd > 2) {
        close(data->realm.routes[index].incoming_fd);
    }
    data->realm.routes[index].incoming_fd = -1;
    if (data->realm.routes[index].incoming_filename) {
        free(data->realm.routes[index].incoming_filename);
        data->realm.routes[index].incoming_filename = NULL;
    }

    data->realm.routes[index].incoming_file_size = 0;
    data->realm.routes[index].current_received = 0;
    memset(data->realm.routes[index].expected_md5, 0, sizeof(data->realm.routes[index].expected_md5));
}

int is_direct_connection(Frame frame, struct sockaddr_in client_addr){
    char *ip = NULL;
    int port = 0;

    if (!UTIL_parseOrigin(frame.origin, &ip, &port))
        return 0;

    char ip_str[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &(client_addr.sin_addr), ip_str, INET_ADDRSTRLEN);

    int direct = (strcmp(ip, ip_str) == 0);

    free(ip);
    return direct;
}

void send_response(Frame incoming, Frame *response, int client_fd, struct sockaddr_in client_addr){
    if (is_direct_connection(incoming, client_addr)) {
        write(client_fd, response, sizeof(Frame));
    } else {
        char *ip = NULL;
        int port = 0;
        if (UTIL_parseOrigin(incoming.origin, &ip, &port)) {
            send_Frame(ip, port, response);
            free(ip);
        }
    }
}

void send_NACK(Frame incoming, int client_fd, struct sockaddr_in client_addr, char* realm_name){
    print("\rSending NACK...\n");
    Frame frame;
    
    memset(&frame, 0, sizeof(frame));
    frame.type = 0x69;
    snprintf(frame.data, sizeof(frame.data), "%s", realm_name);
    frame.data_length = strlen(frame.data);
    frame.checksum = UTIL_calChecksum(&frame);


    send_response(incoming, &frame, client_fd, client_addr);
}

void FRAME_changeData(Realm* realm, char* name, char* ip, int port){
    for(int i = 0; i < realm->num_routes; i++){
        if(strcasecmp(realm->routes[i].name, name) == 0){
            free(realm->routes[i].ip);
            realm->routes[i].ip = strdup(ip);
            realm->routes[i].port = port;
            break;
        }
    }
}

void send_ACK31(Data* data, char* dest_ip, int dest_port){
    Frame ack_frame;
    memset(&ack_frame, 0, sizeof(ack_frame));
    ack_frame.type = 0x31;
    
    snprintf(ack_frame.data, sizeof(ack_frame.data), "OK&%s", data->realm.name);
    ack_frame.data_length = strlen(ack_frame.data);
    ack_frame.checksum = UTIL_calChecksum(&ack_frame);
    
    send_Frame_withLocalIP(data->realm.ip, dest_ip, dest_port, &ack_frame);
}

void showMessage(char* ip, int port, char* nameSend, char* nameReceived){
    char* cadena = NULL;
    asprintf(&cadena, "\r>>> Receieved hop: %s -> %s\nFound route: %s -> %s:%d\n$ ", nameReceived, nameSend, nameSend, ip, port);
    print(cadena);
    free(cadena);
}

void resend_frame(Frame frame, Data data, int aux){
    int found = -1;
    char* nameSend = NULL;
    char* nameReceived = NULL;
    for(int i = 0; i < data.realm.num_routes; i++){
        if(strcasecmp(frame.destination, data.realm.routes[i].name) == 0){
            if(data.realm.routes[i].ip[0] != '*'){
                found = i;
                break;
            }
        }
    }

    char* ip = NULL; 
    char* buffer = NULL;
    int port = 0, send = 0;

    if (aux) {
        buffer = strdup(frame.data);
        if (!buffer) return;
        
        char* token = strtok(buffer, "&");
        nameReceived = token;
    }
    
    if(found != -1){
        ip = data.realm.routes[found].ip;
        port = data.realm.routes[found].port;
        nameSend = data.realm.routes[found].name;
        send = 1;
    } else if(strcasecmp(data.realm.routes[0].name, "DEFAULT") == 0 && data.realm.routes[0].ip[0] != '*'){
        ip = data.realm.routes[0].ip;
        port = data.realm.routes[0].port;
        for(int j = 1; j < data.realm.num_routes; j++){
            if(strcasecmp(data.realm.routes[j].ip, data.realm.routes[0].ip) == 0){
                nameSend = data.realm.routes[j].name;
            }
        }
        send = 1;
    } else {
        char* message = NULL;
        asprintf(&message, "\rNo route found for frame destined to %s. Sending NACK.\n$ ", frame.destination);
        print(message);
        free(message);
        FRAME_parseConnection(&ip, &port, frame.origin);
        Frame frame_nack;
        memset(&frame_nack, 0, sizeof(frame_nack));
        frame_nack.type = 0x69;
        strcpy(frame_nack.data, frame.destination);
        frame_nack.data_length = strlen(frame_nack.data);

        send_Frame(ip, port, &frame_nack);
        if (ip) free(ip);
    }

    if(send){
        if (aux) {
            showMessage(ip, port, nameSend, nameReceived);
        }
        send_Frame(ip, port, &frame);
    }

    free(buffer);
}

void alliance_request(Frame frame, Data *data, struct sockaddr_in client_addr, int client_fd){
    char* cadena = NULL;
    uint16_t checksum = UTIL_calChecksum(&frame);
    
    if(strcasecmp(frame.destination, data->realm.name) == 0){
        if(checksum == frame.checksum){
            char* aux = strdup(frame.data);
            if (!aux) return;
            char* name = strtok(aux, "&");
            char* filename = strtok(NULL, "&");
            char* size_str = strtok(NULL, "&");
            char* md5_str = strtok(NULL, "&");

            int file_size = size_str ? atoi(size_str) : 0;

            char* ip = NULL;
            int port = 0;
            FRAME_parseConnection(&ip, &port, frame.origin);

            asprintf(&cadena, "\r>>> Alliance request received from %s.\n$ ", name);
            print(cadena);
            free(cadena);

            for(int i = 0; i < data->realm.num_routes; i++){
                if(strcasecmp(name, data->realm.routes[i].name) == 0){
                    free(data->realm.routes[i].ip);
                    data->realm.routes[i].ip = strdup(ip);
                    data->realm.routes[i].port = port;
                    data->realm.routes[i].alliance = 4;

                    if (filename && file_size > 0) {
                        char* path = NULL;
                    
                        asprintf(&path, "%s/%s", data->realm.route, filename);
                        
                        if(data->realm.routes[i].incoming_fd > 2) {
                            close(data->realm.routes[i].incoming_fd);
                        }

                        data->realm.routes[i].incoming_fd = open(path, O_CREAT | O_WRONLY | O_TRUNC, 0644);
                        if(data->realm.routes[i].incoming_fd < 0){
                            char* error_msg = NULL;
                            asprintf(&error_msg, "\rError creating the sigil file: %s\n$ ", path);
                            print(error_msg);
                            free(error_msg);
                        } else {
                            if (data->realm.routes[i].incoming_filename) {
                                free(data->realm.routes[i].incoming_filename);
                            }
                            data->realm.routes[i].incoming_filename = strdup(filename);
                            data->realm.routes[i].incoming_file_size = file_size;
                            if (md5_str) {
                                strncpy(data->realm.routes[i].expected_md5, md5_str, sizeof(data->realm.routes[i].expected_md5) - 1);
                                data->realm.routes[i].expected_md5[sizeof(data->realm.routes[i].expected_md5) - 1] = '\0';
                            } else {
                                memset(data->realm.routes[i].expected_md5, 0, sizeof(data->realm.routes[i].expected_md5));
                            }
                            data->realm.routes[i].current_received = 0;
                        }
                        free(path);
                    }

                    send_ACK31(data, ip, port);
                    break;
                }
            }
            free(aux);
            free(ip);
        } else{
            send_NACK(frame, client_fd, client_addr, data->realm.name);
        }
    } else {
        if(checksum == frame.checksum){
            resend_frame(frame, *data, 1);
        } else{
            send_NACK(frame, client_fd, client_addr, data->realm.name);
        }
    }
}

void FRAME_parseConnection(char** ip, int* port, char* origin){
    char* aux = strdup(origin);
    if (!aux) return;
    char* ip_token = strtok(aux, ":");
    char* port_str = strtok(NULL, "\n");
    *port = port_str ? atoi(port_str) : 0;
    
    if (ip_token) {
        *ip = strdup(ip_token);
    } else {
        *ip = NULL;
    }
    
    free(aux);
}

void alliance_respond(Frame frame, Data *data){
    char* ip = NULL;
    int port = 0;
    int found = -1;

    char* buffer = strdup(frame.data);
    if (!buffer) return;
    
    char* status = strtok(buffer, "&");
    char* realm_name = strtok(NULL, "\n");
    (void)status; // status currently unused

    FRAME_parseConnection(&ip, &port, frame.origin);
    char* cadena = NULL;
    
    for(int i = 0; i < data->realm.num_routes; i++){
        if(strcasecmp(realm_name, data->realm.routes[i].name) == 0){
            
            if(data->realm.routes[i].alliance == 2){
                if(strcasecmp(status, "ACCEPT") == 0){
                    data->realm.routes[i].alliance = 1;
                    free(data->realm.routes[i].ip);
                    data->realm.routes[i].ip = strdup(ip);
                    data->realm.routes[i].port = port;
                    asprintf(&cadena, "\r>>> Alliance with %s established.\n$ ", data->realm.routes[i].name);
                    print(cadena);
                    free(cadena);
                } else {
                    data->realm.routes[i].alliance = 6;
                    asprintf(&cadena, "\r>>> Alliance with %s rejected.\n$ ", data->realm.routes[i].name);
                    print(cadena);
                    free(cadena);
                }
                found = i;
                break;
            }
        }
    }
    
    if (ip && port > 0 && found != -1) {

        for(int i = 0; i < data->realm.num_envoys; i++){
            if(data->realm.envoys[i].target_realm[0] != '\0' && strcasecmp(realm_name, data->realm.envoys[i].target_realm) == 0 && data->realm.envoys[i].type == ENVOY_PLEDGE_WAITING){
                EnvoyTask task;
                memset(&task, 0, sizeof(EnvoyTask));
                task.type = ENVOY_COMPLETE;
                strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                task.target_realm[sizeof(task.target_realm) - 1] = '\0';
                task.id = i + 1;
                write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                data->realm.envoys[i].type = ENVOY_COMPLETE;
                break;
            }
        }

        send_ACK31(data, ip, port);
    } else {
        Frame nack_frame;
        memset(&nack_frame, 0, sizeof(nack_frame));
        nack_frame.type = 0x69;
        snprintf(nack_frame.data, sizeof(nack_frame.data), "%s", data->realm.name);
        nack_frame.data_length = strlen(nack_frame.data);
        nack_frame.checksum = UTIL_calChecksum(&nack_frame);
        
        send_Frame_withLocalIP(data->realm.ip, ip, port, &nack_frame);
    }
    
    free(buffer);
    free(ip);
}

int FRAME_sendSigil(Realm realm, char* destination) {
    char* filepath = NULL;
    char* realm_name_lower = malloc(strlen(realm.name) + 1);
    
    if (!realm_name_lower) {
        print("Error allocating memory.\n");
        return 0;
    }
    
    strcpy(realm_name_lower, realm.name);
    for(int i = 0; realm_name_lower[i] != '\0'; i++){
        realm_name_lower[i] = tolower((unsigned char)realm_name_lower[i]);
    }
    
    asprintf(&filepath, "./data/%s/%s.png", realm_name_lower, realm_name_lower); 
    free(realm_name_lower);
    
    if (!filepath) {
        print("Error creating filepath.\n");
        return 0;
    }

    if (destination && filepath) {
        if(!UTIL_sendFileChunks(filepath, destination, realm, 0x02, NULL, 0)) {
            print("Error sending sigil.\n");
            free(filepath);
            return 0;
        }
    } else {
        print("No destination found for sigil.\n");
        free(filepath);
        return 0;
    }
    
    free(filepath);
    return 1;
}

void FRAME_sendList(Realm realm, char* destination_realm, char* dest_ip, int dest_port) {
    char* filepath = NULL;
    char* realm_name_lower = malloc(strlen(realm.name) + 1);
    
    if (!realm_name_lower) {
        print("Error allocating memory.\n");
        return;
    }
    
    strcpy(realm_name_lower, realm.name);
    for(int i = 0; realm_name_lower[i] != '\0'; i++){
        realm_name_lower[i] = tolower((unsigned char)realm_name_lower[i]);
    }
    
    asprintf(&filepath, "./data/%s/%s_stock.db", realm_name_lower, realm_name_lower); 
    free(realm_name_lower);
    
    if (!filepath) {
        print("Error creating filepath.\n");
        return;
    }
    
    char* destination = NULL;
    if (destination_realm && destination_realm[0] != '\0') {
        destination = destination_realm;
    } else {
        for(int i = 0; i < realm.num_routes; i++){
            if(realm.routes[i].list == 2){ 
                destination = realm.routes[i].name;
                break;
            }
        }
    }

    if (destination != NULL) {
        UTIL_sendFileChunks(filepath, destination, realm, 0x13, dest_ip, dest_port);
    }
    
    free(filepath);
}

void FRAME_sendTrade(Realm realm, char* filename, char* destination, char* dest_ip, int dest_port) {

    char* path = NULL;
    asprintf(&path, "%s/%s", realm.route, filename);

    UTIL_sendFileChunks(path, destination, realm, 0x15, dest_ip, dest_port);
    free(path);
}

void FRAME_handleACK(Frame frame, Data* data) {
    char* buffer = strdup(frame.data);
    if (!buffer) return;
    int found = -1;
    
    char* status = strtok(buffer, "&");
    char* realm_name = strtok(NULL, "\n");  

    char* cadena = NULL;
    asprintf(&cadena, "\rACK (%s) received from %s\n$ ", status, realm_name);
    print(cadena);
    free(cadena);
    
    for (int i = 0; i < data->realm.num_envoys; i++) {
        if(data->realm.envoys[i].target_realm[0] != '\0' && strcasecmp(realm_name, data->realm.envoys[i].target_realm) == 0){
            if(data->realm.envoys[i].type == ENVOY_PLEDGE) {
                if(strcasecmp(status, "OK") == 0) {
                    for(int j = 0; j < data->realm.num_routes; j++){
                        if(strcasecmp(data->realm.routes[j].name, realm_name) == 0){
                            data->realm.routes[j].alliance = 2;
                            break;
                        }
                    }
                    EnvoyTask task;
                    memset(&task, 0, sizeof(EnvoyTask));
                    task.type = ENVOY_PLEDGE_SIGIL;
                    strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                    task.id = i + 1;
                    write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                    data->realm.envoys[i].type = ENVOY_PLEDGE_SIGIL;
                    print("\rReady to send sigil.\n$ ");
                    found = i;
                }
            } else if (data->realm.envoys[i].type == ENVOY_RESPOND_LIST) {
                if(strcasecmp(status, "OK") == 0) {
                    EnvoyTask task;
                    memset(&task, 0, sizeof(EnvoyTask));
                    task.type = ENVOY_SEND_LIST;
                    strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                    task.id = i + 1;

                    for (int j = 0; j < data->realm.num_routes; j++) {
                        if (strcasecmp(data->realm.routes[j].name, realm_name) == 0) {
                            strncpy(task.dest_ip, data->realm.routes[j].ip, sizeof(task.dest_ip) - 1);
                            task.dest_port = data->realm.routes[j].port;
                            break;
                        }
                    }

                    write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                    data->realm.envoys[i].type = ENVOY_SEND_LIST;
                    print("\rACK received for list request. Preparing to send product list.\n$ ");
                    found = i;
                }
            } else if (data->realm.envoys[i].type == ENVOY_TRADE) {
                if(strcasecmp(status, "OK") == 0) {
                    EnvoyTask task;
                    memset(&task, 0, sizeof(EnvoyTask));
                    task.type = ENVOY_SEND_ORDER;
                    strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                    task.id = i + 1;
                    strncpy(task.filename, data->realm.envoys[i].filename, sizeof(task.filename) - 1);
                    for (int j = 0; j < data->realm.num_routes; j++) {
                        if (strcasecmp(data->realm.routes[j].name, realm_name) == 0) {
                            strncpy(task.dest_ip, data->realm.routes[j].ip, sizeof(task.dest_ip) - 1);
                            task.dest_port = data->realm.routes[j].port;
                            break;
                        }
                    }
                    write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                    data->realm.envoys[i].type = ENVOY_SEND_ORDER;
                    print("\rACK received for trade request. Preparing to send trade list.\n$ ");
                    found = i;
                }
            }
        }
    }

    if(found == -1){
        for(int i = 0; i < data->realm.num_routes; i++){
            if(strcasecmp(data->realm.routes[i].name, realm_name) == 0){
                if(data->realm.routes[i].alliance == 5){
                    data->realm.routes[i].alliance = 1;
                } else if(data->realm.routes[i].alliance == 7){
                    data->realm.routes[i].alliance = 6;
                }
                break;
            }
        }
    }


    free(buffer);
}

void FRAME_sendListResponse(char* ip, int port, Realm realm, char* requester_name){
    Frame frame;
    memset(&frame, 0, sizeof(Frame));
    frame.type = 0x12;

    char* cadena = NULL;

    asprintf(&cadena, "%s:%d", realm.ip, realm.port);
    strcpy(frame.origin, cadena);
    free(cadena);

    strcpy(frame.destination, requester_name);

    char* aux = strdup(realm.name);
    if (!aux) {
        print("Error allocating memory.\n");
        return;
    }
    
    for (int i = 0; aux[i] != '\0'; i++) {
        aux[i] = tolower((unsigned char)aux[i]);
    }

    char* filename = NULL;
    asprintf(&filename, "%s_stock.db", aux);
    free(aux);

    char* path = NULL;
    asprintf(&path, "%s/%s", realm.route, filename);

    int file_size = UTIL_fileSize(path);

    if(file_size == -1){
        char* error_msg = NULL;
        asprintf(&error_msg, "\rError reading the stock file: %s\n$ ", path);
        print(error_msg);
        free(error_msg);
        free(path);
        free(filename);
        return;
    }

    char md5sum[33];
    memset(md5sum, 0, sizeof(md5sum));

    if(UTIL_md5sum(path, md5sum) == 0){
        print("\rError calculating MD5 sum.\n$ ");
        free(path);
        free(filename);
        return;
    }

    snprintf(frame.data, sizeof(frame.data), "%s&%d&%s", filename, file_size, md5sum);
    frame.data_length = strlen(frame.data);
    frame.checksum = UTIL_calChecksum(&frame);
    
    send_Frame_withLocalIP(realm.ip, ip, port, &frame);
    
    free(filename);
    free(path);
}

void FRAME_listRequest(Frame frame, Data* data){
    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);
    
    for(int i = 0; i < data->realm.num_routes; i++){
        if(strcasecmp(frame.data, data->realm.routes[i].name) == 0){
            if(data->realm.routes[i].alliance == 1){
                char* cadena = NULL;
                asprintf(&cadena, "\rYou received a list request from %s!\n$ ", frame.data);
                print(cadena);
                free(cadena);
                data->realm.routes[i].list = 2;

                EnvoyTask task;
                memset(&task, 0, sizeof(EnvoyTask));
                task.type = ENVOY_RESPOND_LIST;
                strncpy(task.target_realm, frame.data, sizeof(task.target_realm) - 1);
                task.target_realm[sizeof(task.target_realm) - 1] = '\0';
                strncpy(task.dest_ip, data->realm.routes[i].ip, sizeof(task.dest_ip) - 1);
                task.dest_ip[sizeof(task.dest_ip) - 1] = '\0';
                task.dest_port = data->realm.routes[i].port;
                
                if(ENVOY_assign_initial_task(&data->realm, task) == 0) {
                    print("\rAll envoys are busy. Cannot assign list response task.\n$ ");
                    Frame nack_frame;
                    memset(&nack_frame, 0, sizeof(nack_frame));
                    nack_frame.type = 0x69;
                    snprintf(nack_frame.data, sizeof(nack_frame.data), "%s", data->realm.name);
                    nack_frame.data_length = strlen(nack_frame.data);

                    data->realm.routes[i].list = 0;
                    send_Frame(data->realm.routes[i].ip, data->realm.routes[i].port, &nack_frame);
                }
            }
            break;
        }
    }
    free(ip);
}

void FRAME_listrespond(Frame frame, Data* data){
    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);

    int list_processed = 0;
    char* requester_realm = NULL;
    
    for(int i = 1; i < data->realm.num_routes; i++){
        if(strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port){
            char* aux = strdup(frame.data);
            if (!aux) break;
            char* filename = strtok(aux, "&");
            char* size_str = strtok(NULL, "&");
            char* md5_str = strtok(NULL, "&");

            if (filename && size_str && md5_str) {
                char* path = NULL;

                asprintf(&path, "%s/%s", data->realm.route, filename);

                if (data->realm.routes[i].incoming_fd > 2) {
                    close(data->realm.routes[i].incoming_fd);
                }

                data->realm.routes[i].incoming_fd = open(path, O_CREAT | O_WRONLY , 0644);
                if (data->realm.routes[i].incoming_fd >= 0) {
                    data->realm.routes[i].incoming_file_size = atoi(size_str);
                    strncpy(data->realm.routes[i].expected_md5, md5_str, sizeof(data->realm.routes[i].expected_md5) - 1);
                    data->realm.routes[i].expected_md5[sizeof(data->realm.routes[i].expected_md5) - 1] = '\0';
                    data->realm.routes[i].current_received = 0;
                    
                    if(data->realm.routes[i].incoming_filename) {
                        free(data->realm.routes[i].incoming_filename);
                    }
                    data->realm.routes[i].incoming_filename = strdup(path);
                    requester_realm = strdup(data->realm.routes[i].name);

                    char* cadena = NULL;
                    asprintf(&cadena, "\rThe Realm %s received your request for the products.\n$ ", data->realm.routes[i].name);
                    print(cadena);
                    free(cadena);
                    list_processed = 1;
                } else {
                    char* error = NULL;
                    asprintf(&error, "\rError opening file: %s\n$ ", path);
                    print(error);
                    free(error);
                }
                if(path) free(path);
            }
            if(aux) free(aux);
            break;
        }
    }
    
    if(list_processed && ip && port > 0){
        send_ACK31(data, ip, port);
    }

    if(requester_realm) {
        for(int i = 0; i < data->realm.num_envoys; i++) {
            if(data->realm.envoys[i].type == ENVOY_REQUEST_LIST && strcasecmp(data->realm.envoys[i].target_realm, requester_realm) == 0) {
                EnvoyTask task = {0};
                task.type = ENVOY_COMPLETE;
                strncpy(task.target_realm, requester_realm, sizeof(task.target_realm) - 1);
                task.target_realm[sizeof(task.target_realm) - 1] = '\0';
                task.id = i + 1;
                task.dest_port = port;
                strncpy(task.dest_ip, ip, sizeof(task.dest_ip) - 1);
                task.dest_ip[sizeof(task.dest_ip) - 1] = '\0';

                write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                data->realm.envoys[i].type = ENVOY_COMPLETE;
                break;
            }
        }
        free(requester_realm);
    }

    if(ip) {
        free(ip);
    }
}

void FRAME_Disconnection(Frame frame, Data* data){
    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);
    
    for(int i = 1; i < data->realm.num_routes; i++){
        if(strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port){
            char* cadena = NULL;
            asprintf(&cadena, "\rThe Realm %s disconnected so you are no allied with him anymore.\n$ ", data->realm.routes[i].name);
            print(cadena);
            free(cadena);
            data->realm.routes[i].alliance = 0;
            data->realm.routes[i].activo = 0;
            break;
        }
    }
    
    free(ip);
}

void FRAME_handleNACK(Frame frame, Data* data){
    char* realm_name = frame.data;
    char* cadena = NULL;

    for (int i = 0; i < data->realm.num_envoys; i++) {

        if(data->realm.envoys[i].type == ENVOY_PLEDGE && (strcasecmp(realm_name, data->realm.envoys[i].target_realm) == 0)) {
            asprintf(&cadena, "\rPledge failed to Realm %s!\n$ ", realm_name);
            print(cadena);
            free(cadena);
            for(int j = 0; j < data->realm.num_routes; j++) {
                if(strcasecmp(data->realm.routes[j].name, realm_name) == 0) {
                    data->realm.routes[j].alliance = 6;

                    EnvoyTask task;
                    memset(&task, 0, sizeof(EnvoyTask));
                    task.type = ENVOY_COMPLETE;
                    strncpy(task.target_realm, realm_name, sizeof(task.target_realm) - 1);
                    task.id = i + 1;
                    write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                    data->realm.envoys[i].type = ENVOY_COMPLETE;
                    return;
                }
            }
        }
        
        if ((data->realm.envoys[i].type == ENVOY_REQUEST_LIST) && (strcasecmp(realm_name, data->realm.envoys[i].target_realm) == 0)) {
            asprintf(&cadena, "\rThe Realm %s had no envoys to send the list! Request cancelled!\n$ ", realm_name);
            print(cadena);
            free(cadena);
            for(int j = 0; j < data->realm.num_routes; j++) {
                if(strcasecmp(data->realm.routes[j].name, realm_name) == 0) {
                    data->realm.routes[j].list = 0;

                    EnvoyTask task;
                    memset(&task, 0, sizeof(EnvoyTask));
                    task.type = ENVOY_COMPLETE;
                    strncpy(task.target_realm, realm_name, sizeof(task.target_realm) - 1);
                    task.id = i + 1;
                    write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                    data->realm.envoys[i].type = ENVOY_COMPLETE;
                    return;
                }
            }
        }
    }
    
    for (int i = 1; i < data->realm.num_routes; i++) {
        if (strcasecmp(realm_name, data->realm.routes[i].name) == 0) {
            if (data->realm.routes[i].alliance == 5 || data->realm.routes[i].alliance == 7) {
                data->realm.routes[i].alliance = 3;
                asprintf(&cadena, "\rPledge response rejected by %s.\n$ ", data->realm.routes[i].name);
                print(cadena);
                free(cadena);
                return;
            }
        }
    }
    print("\rAlliance failed.\n$ ");
}

int FRAME_checkMD5(Data* data, int index){
    char md5sum[33];
    memset(md5sum, 0, sizeof(md5sum));

    char* path = NULL;

    asprintf(&path, "%s/%s", data->realm.route, data->realm.routes[index].incoming_filename);

    if(UTIL_md5sum(path, md5sum) == 0){
        print("Error calculating MD5 sum.\n$ ");
        free(path);
        return 0;
    }

    if(strcasecmp(md5sum, data->realm.routes[index].expected_md5) == 0){
        print("\rMD5 sum verified. Alliance request successful!\n$ ");
    } else {
        print("\rMD5 sum mismatch. Alliance failed!\n$ ");
        free(path);
        return 0;
    }
    free(path);

    return 1;
}

void FRAME_sendMD5SUM(char* ip, int port, Data* data, char* dest_name, int check){
    Frame frame_md5;
    memset(&frame_md5, 0, sizeof(Frame));
    frame_md5.type = MD5SUM;

    char* origin_buf = NULL;
    asprintf(&origin_buf, "%s:%d", data->realm.ip, data->realm.port);
    if (origin_buf) {
        strncpy(frame_md5.origin, origin_buf, sizeof(frame_md5.origin) - 1);
        frame_md5.origin[sizeof(frame_md5.origin) - 1] = '\0';
        free(origin_buf);
    }

    strncpy(frame_md5.destination, dest_name, sizeof(frame_md5.destination) - 1);
    frame_md5.destination[sizeof(frame_md5.destination) - 1] = '\0';

    if (check == 0) {
        snprintf(frame_md5.data, sizeof(frame_md5.data), "CHECK_KO&%s", data->realm.name);
    } else {
        snprintf(frame_md5.data, sizeof(frame_md5.data), "CHECK_OK&%s", data->realm.name);
    }

    frame_md5.data_length = strlen(frame_md5.data);
    frame_md5.checksum = UTIL_calChecksum(&frame_md5);
    send_Frame(ip, port, &frame_md5);
}

void FRAME_receiveSigil(Frame frame, Data* data, struct sockaddr_in client_addr, int client_fd){
    uint16_t checksum = UTIL_calChecksum(&frame);

    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);
    
    if(strcasecmp(frame.destination, data->realm.name) == 0){
        if(checksum == frame.checksum){
            for (int i = 0; i < data->realm.num_routes; i++) {
                if (strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port && data->realm.routes[i].incoming_fd > 2) {
                    write(data->realm.routes[i].incoming_fd, frame.data, frame.data_length);
                    data->realm.routes[i].current_received += frame.data_length;

                    if (data->realm.routes[i].current_received >= data->realm.routes[i].incoming_file_size) {
                        close(data->realm.routes[i].incoming_fd);
                        data->realm.routes[i].incoming_fd = -1;
                        
                        print("\rFile received successfully. Verifying MD5...\n$ ");

                        char* aux = strdup(frame.origin);
                        char* ip_token = strtok(aux, ":");
                        char* port_str = strtok(NULL, "\n");
                        char* ip = ip_token ? strdup(ip_token) : NULL;
                        int port = port_str ? atoi(port_str) : 0;
                        free(aux);
                        
                        int check = FRAME_checkMD5(data, i);

                        if (!check){
                            data->realm.routes[i].alliance = 3;
                        }

                        if (ip) {
                            FRAME_sendMD5SUM(ip, port, data, data->realm.routes[i].name, check);
                            free(ip);
                        }
                        
                        reset_incoming_transfer(data, i);
                    }
                    break;
                }
            }
        } else{
            send_NACK(frame, client_fd, client_addr, data->realm.name);
        }
    } else {
        if(checksum == frame.checksum){
            resend_frame(frame, *data, 0);
        } else{
            send_NACK(frame, client_fd, client_addr, data->realm.name);
        }
    }
    free(ip);
}

void FRAME_receiveList(Frame frame, Data* data, struct sockaddr_in client_addr, int client_fd){
    uint16_t checksum = UTIL_calChecksum(&frame);

    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);
    
    if(checksum == frame.checksum){

        for(int i = 0; i < data->realm.num_routes; i++){
            if(strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port){
                if(data->realm.routes[i].incoming_fd > 2){
                    write(data->realm.routes[i].incoming_fd, frame.data, frame.data_length);
                    data->realm.routes[i].current_received += frame.data_length;
                    
                    if (data->realm.routes[i].current_received >= data->realm.routes[i].incoming_file_size) {
                        int check;
                        char* ip = NULL;
                        int port = 0;
                        int index = -1;
                        close(data->realm.routes[i].incoming_fd);
                        data->realm.routes[i].incoming_fd = -1;
                        
                        char md5sum[33];
                        memset(md5sum, 0, sizeof(md5sum));

                        if(UTIL_md5sum(data->realm.routes[i].incoming_filename, md5sum)){
                            if(strcasecmp(md5sum, data->realm.routes[i].expected_md5) == 0){
                                FRAME_parseConnection(&ip, &port, frame.origin);
                                
                                for(int i = 1; i < data->realm.num_routes; i++){
                                    if(strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port){
                                        if(data->realm.routes[i].products != NULL){
                                            free_inventory(&data->realm.routes[i].products);
                                        }
                                        data->realm.routes[i].products = NULL;
                                        data->realm.routes[i].total_products = 0;
                                        
                                        read_inventory(data->realm.routes[i].incoming_filename, &data->realm.routes[i].total_products, &data->realm.routes[i].products);
                                        data->realm.routes[i].list = 1;
                                        index = i;

                                        char* cadena = NULL;
                                        asprintf(&cadena, "\rListing products from %s:\n", data->realm.routes[i].name);
                                        print(cadena);
                                        free(cadena);
                                        for(int k = 0; k < data->realm.routes[i].total_products; k++) {
                                            asprintf(&cadena, "%d. %s (%d units)\n", k + 1, data->realm.routes[i].products[k].name, data->realm.routes[i].products[k].amount);
                                            print(cadena);
                                            free(cadena);
                                        }

                                        print("$ ");

                                        break;
                                    }
                                }
                                check = 1;
                            } else {
                                print("\rMD5 sum mismatch for product list. Transfer failed.\n$ ");
                                check = 0;
                            }

                            if(index >= 0) {
                                FRAME_sendMD5SUM(ip, port, data, data->realm.routes[index].name, check);
                                data->realm.routes[index].list = 0;
                                free(ip);
                            } else if (ip) {
                                free(ip);
                            }
                        } else {
                            print("\rError calculating MD5 sum for product list.\n$ ");
                            if (ip) {
                                free(ip);
                            }
                        }

                        reset_incoming_transfer(data, i);
                    }
                }
            }
        }
        
    } else{
        send_NACK(frame, client_fd, client_addr, data->realm.name);
    }
    free(ip);
}

void FRAME_handleMD5SUM(Frame frame, Data* data){
    char* buffer = strdup(frame.data);
    if (!buffer) return;
    
    char* status = strtok(buffer, "&");
    char* realm_name = strtok(NULL, "\n");
    
    if (!realm_name) {
        free(buffer);
        return;
    }

    char* cadena = NULL;
    asprintf(&cadena, "\rMD5SUM received from %s\n$ ", realm_name);
    print(cadena);
    free(cadena);
    
    for (int i = 0; i < data->realm.num_envoys; i++) {
        if(data->realm.envoys[i].target_realm[0] != '\0' && strcasecmp(realm_name, data->realm.envoys[i].target_realm) == 0){
            if(data->realm.envoys[i].type == ENVOY_PLEDGE_SIGIL) {
                if (strcasecmp(status, "CHECK_OK") == 0) {
                    EnvoyTask task;
                    memset(&task, 0, sizeof(EnvoyTask));
                    task.type = ENVOY_PLEDGE_WAITING;
                    strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                    task.id = i + 1;
                    write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                    data->realm.envoys[i].type = ENVOY_PLEDGE_WAITING;
                } else {
                    EnvoyTask task;
                    memset(&task, 0, sizeof(EnvoyTask));
                    task.type = ENVOY_COMPLETE;
                    strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                    task.id = i + 1;
                    write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                    data->realm.envoys[i].type = ENVOY_COMPLETE;
                    print("\rRealm reported MD5 failure for your file. Alliance failed.\n$ ");

                    for(int j = 0; j < data->realm.num_routes; j++){
                        if(strcasecmp(data->realm.routes[j].name, realm_name) == 0){
                            data->realm.routes[j].alliance = 3;
                            break;
                        }
                    }
                }
            } else if (data->realm.envoys[i].type == ENVOY_SEND_LIST) {
                for(int j = 0; j < data->realm.num_routes; j++){
                    if(strcasecmp(data->realm.routes[j].name, realm_name) == 0){
                        if (strcasecmp(status, "CHECK_OK") != 0) {
                            char* cadena = NULL;
                            asprintf(&cadena, "\rThe realm %s reported MD5 failure for your file. Sending list failed.\n$ ", data->realm.routes[j].name);
                            print(cadena);
                            free(cadena);
                        }
                        EnvoyTask task;
                        memset(&task, 0, sizeof(EnvoyTask));
                        task.type = ENVOY_COMPLETE;
                        strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                        task.id = i + 1;
                        write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                        data->realm.envoys[i].type = ENVOY_COMPLETE;
                    }
                }
            } else if (data->realm.envoys[i].type == ENVOY_SEND_ORDER) {
                for(int j = 0; j < data->realm.num_routes; j++){
                    if(strcasecmp(data->realm.routes[j].name, realm_name) == 0){
                        if (strcasecmp(status, "CHECK_OK") != 0) {
                            char* cadena = NULL;
                            asprintf(&cadena, "\rThe realm %s reported MD5 failure for your file. Requesting items failed.\n$ ", data->realm.routes[j].name);
                            print(cadena);
                            free(cadena);
                        }
                        EnvoyTask task;
                        memset(&task, 0, sizeof(EnvoyTask));
                        task.type = ENVOY_COMPLETE;
                        strncpy(task.target_realm, data->realm.envoys[i].target_realm, sizeof(task.target_realm) - 1);
                        task.id = i + 1;
                        write(data->realm.envoys[i].fd_write, &task, sizeof(EnvoyTask));
                        data->realm.envoys[i].type = ENVOY_COMPLETE;
                    }
                }
            }
        }
    }
    
    free(buffer);
}

void FRAME_tradeRequest(Frame frame, Data* data){
    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);
        
    for(int i = 1; i < data->realm.num_routes; i++){
        if(strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port){
            if(data->realm.routes[i].alliance == 1){
                char* cadena = NULL;
                asprintf(&cadena, "\rYou received a trade request from %s!\n$ ", data->realm.routes[i].name);
                print(cadena);
                free(cadena);
                data->realm.routes[i].trade_status = 1;

                char* aux = strdup(frame.data);
                if (!aux) break;
                char* filename = strtok(aux, "&");
                char* size_str = strtok(NULL, "&");
                char* md5_str = strtok(NULL, "&");

                if (filename && size_str && md5_str) {
                    char* path = NULL;

                    asprintf(&path, "%s/%s", data->realm.route, filename);

                    if (data->realm.routes[i].incoming_fd > 2) {
                        close(data->realm.routes[i].incoming_fd);
                    }

                    data->realm.routes[i].incoming_fd = open(path, O_WRONLY | O_CREAT, 0644);
                    if (data->realm.routes[i].incoming_fd >= 0) {

                        data->realm.routes[i].incoming_file_size = atoi(size_str);
                        strncpy(data->realm.routes[i].expected_md5, md5_str, sizeof(data->realm.routes[i].expected_md5) - 1);
                        data->realm.routes[i].expected_md5[sizeof(data->realm.routes[i].expected_md5) - 1] = '\0';
                        data->realm.routes[i].current_received = 0;

                        if(data->realm.routes[i].incoming_filename) {
                            free(data->realm.routes[i].incoming_filename);
                        }
                        data->realm.routes[i].incoming_filename = strdup(path);
                    } else {
                        char* error = NULL;
                        asprintf(&error, "\rError opening file: %s\n$ ", path);
                        print(error);
                        free(error);
                    }
                    free(path);
                }
                free(aux);
                send_ACK31(data, ip, port);
            }
            break;
        }
    }
    free(ip);
}

void FRAME_sendRespondTrade(Data* data, int ok, char* reason, int route_index){
    Frame frame;
    memset(&frame, 0, sizeof(Frame));
    frame.type = RESPOND_COMMAND;
    
    char* origin_buf = NULL;
    asprintf(&origin_buf, "%s:%d", data->realm.ip, data->realm.port);
    if (origin_buf) {
        strncpy(frame.origin, origin_buf, sizeof(frame.origin) - 1);
        frame.origin[sizeof(frame.origin) - 1] = '\0';
        free(origin_buf);
    }

    strncpy(frame.destination, data->realm.routes[route_index].name, sizeof(frame.destination) - 1);
    frame.destination[sizeof(frame.destination) - 1] = '\0';

    if (ok) {
        snprintf(frame.data, sizeof(frame.data), "OK&NO_ERROR");
    } else {
        snprintf(frame.data, sizeof(frame.data), "REJECT&%s", reason);
        if (reason) free(reason);
    }

    frame.data_length = strlen(frame.data);
    frame.checksum = UTIL_calChecksum(&frame);

    send_Frame(data->realm.routes[route_index].ip, data->realm.routes[route_index].port, &frame);
}

void FRAME_respondTrade(Data* data, int route_index, Trade* trade, int total_products){ 

    char* reason = NULL;
    int ok = 1;

    for(int i = 0; i < total_products; i++) {
        int found = 0;
        for(int j = 0; j < data->num_products; j++) {
            if (strcasecmp(data->products[j].name, trade[i].name) == 0) {
                found = 1;
                if(data->products[j].amount < trade[i].amount) {
                    asprintf(&reason, "OUT_OF_STOCK");
                    ok = 0;
                    break;
                }
                break;
            }
        }
        if(found == 0) {
            asprintf(&reason, "UNKNOWN_PRODUCT");
            ok = 0;
            break;
        }
        if(ok == 0) break;
    }

    // If validation passed, subtract products from inventory
    if(ok == 1) {
        for(int i = 0; i < total_products; i++) {
            for(int j = 0; j < data->num_products; j++) {
                if (strcasecmp(data->products[j].name, trade[i].name) == 0) {
                    data->products[j].amount = data->products[j].amount - trade[i].amount;
                    break;
                }
            }
        }
    }

    // Store trade list for later use if accepted (make deep copy)
    if(ok == 1) {
        data->realm.routes[route_index].tradeList = copy_trade_list(trade, total_products);
        data->realm.routes[route_index].total_trade = total_products;
    }

    FRAME_sendRespondTrade(data, ok, reason, route_index);
}

void FRAME_showProducts(char* filename, Data* data, int index) {
    int trade_fd = open(filename, O_RDONLY);
    if (trade_fd >= 0) {
        print("Trade products received:\n");
        
        char* first_line = read_until(trade_fd, '\n');
        if (first_line) free(first_line);
        
        char* line = NULL;
        int product_count = 1;
        Trade* trade = NULL;
        while ((line = read_until(trade_fd, '\n')) != NULL) {
            char* product_name = strtok(line, ";");
            char* quantity_str = strtok(NULL, ";");

            if(trade == NULL) {
                trade = malloc(sizeof(Trade));
            } else {
                Trade* tmp = realloc(trade, sizeof(Trade) * (product_count));
                if(tmp == NULL) {
                    free(line);
                    break;
                }
                trade = tmp;
            }
            
            if (product_name && quantity_str) {
                trade[product_count - 1].name = strdup(product_name);
                trade[product_count - 1].amount = atoi(quantity_str);
                trade[product_count - 1].weight = 0.0;
                char* cadena = NULL;
                asprintf(&cadena, "  %d. %s x %s units\n", product_count, product_name, quantity_str);
                print(cadena);
                free(cadena);
                product_count++;
            }
            free(line);
        }
        close(trade_fd);
        FRAME_respondTrade(data, index, trade, product_count - 1);
        
        if(trade != NULL) {
            for(int i = 0; i < product_count - 1; i++) {
                if(trade[i].name != NULL) {
                    free(trade[i].name);
                }
            }
            free(trade);
        }
    }

    print("$ ");
}

void FRAME_receiveTrade(Frame frame, Data* data, struct sockaddr_in client_addr, int client_fd){
    uint16_t checksum = UTIL_calChecksum(&frame);

    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);
    
    if(checksum == frame.checksum){
        for(int i = 0; i < data->realm.num_routes; i++){
            if(strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port){
                if(data->realm.routes[i].incoming_fd > 2){
                    write(data->realm.routes[i].incoming_fd, frame.data, frame.data_length);
                    data->realm.routes[i].current_received += frame.data_length;
                    if (data->realm.routes[i].current_received >= data->realm.routes[i].incoming_file_size) {
                        int check;
                        char* ip2 = NULL;
                        int port2 = 0;
                        int index = -1;
                        close(data->realm.routes[i].incoming_fd);
                        data->realm.routes[i].incoming_fd = -1;
                        
                        char md5sum[33];
                        memset(md5sum, 0, sizeof(md5sum));

                        if(UTIL_md5sum(data->realm.routes[i].incoming_filename, md5sum)){
                            if(strcasecmp(md5sum, data->realm.routes[i].expected_md5) == 0){
                                FRAME_parseConnection(&ip2, &port2, frame.origin);
                                
                                for(int i = 1; i < data->realm.num_routes; i++){
                                    if(strcasecmp(ip2, data->realm.routes[i].ip) == 0 && port2 == data->realm.routes[i].port){
                                        index = i;
                                        
                                        data->realm.routes[i].trade_status = 0;

                                        char* cadena = NULL;
                                        asprintf(&cadena, "\rTrade products from %s received successfully.\n", data->realm.routes[i].name);
                                        print(cadena);
                                        free(cadena);

                                        FRAME_showProducts(data->realm.routes[i].incoming_filename, data, index);

                                        
                                        break;
                                    }
                                }
                                check = 1;
                            } else {
                                print("\rMD5 sum mismatch for trade products. Transfer failed.\n$ ");
                                check = 0;
                            }

                            if (index >= 0) {
                                FRAME_sendMD5SUM(ip2, port2, data, data->realm.routes[index].name, check);
                                free(ip2);
                            } else if (ip2) {
                                free(ip2);
                            }

                            reset_incoming_transfer(data, i);
                        } else {
                            print("\rError calculating MD5 sum for trade products.\n$ ");
                            if (ip2) {
                                free(ip2);
                            }
                            reset_incoming_transfer(data, i);
                        }
                    }
                }
                break;
            }
        }
    } else{
        send_NACK(frame, client_fd, client_addr, data->realm.name);
    }
    free(ip);
}

void FRAME_addNewProducts(Data* data, int index) {
    if(data->realm.routes[index].tradeList == NULL || data->realm.routes[index].total_trade == 0) {
        return;
    }

    for(int i = 0; i < data->realm.routes[index].total_trade; i++) {
        int found = 0;
        
        for(int j = 0; j < data->num_products; j++) {
            if(strcasecmp(data->products[j].name, data->realm.routes[index].tradeList[i].name) == 0) {
                data->products[j].amount += data->realm.routes[index].tradeList[i].amount;
                found = 1;
                break;
            }
        }

        if(found == 0) {
            Product* tmp = realloc(data->products, sizeof(Product) * (data->num_products + 1));
            if(tmp != NULL) {
                data->products = tmp;
                strncpy(data->products[data->num_products].name, data->realm.routes[index].tradeList[i].name, sizeof(data->products[data->num_products].name) - 1);
                data->products[data->num_products].name[sizeof(data->products[data->num_products].name) - 1] = '\0';
                data->products[data->num_products].amount = data->realm.routes[index].tradeList[i].amount;
                data->products[data->num_products].weight = data->realm.routes[index].tradeList[i].weight;
                data->num_products++;
            }
        }
    }
    
    clear_trade_list(&data->realm.routes[index]);
}

void FRAME_handleTradeResponse(Frame frame, Data* data){
    char* ip = NULL;
    int port = 0;

    FRAME_parseConnection(&ip, &port, frame.origin);
    
    for(int i = 1; i < data->realm.num_routes; i++){
        if(strcasecmp(ip, data->realm.routes[i].ip) == 0 && port == data->realm.routes[i].port){
            char* cadena = NULL;
            asprintf(&cadena, "\rThe Realm %s responded to your trade request\n", data->realm.routes[i].name);
            print(cadena);
            free(cadena);
            
            char* aux = strdup(frame.data);
            char* token = strtok(aux, "&");
            if(strcasecmp(token, "OK") == 0) {
                asprintf(&cadena, "\rThe Realm %s has accepted your trade and gave you the products\n", data->realm.routes[i].name);
                FRAME_addNewProducts(data, i);
            } else {
                asprintf(&cadena, "\rThe Realm %s has rejected your trade! Reason: %s\n", data->realm.routes[i].name, aux);
                clear_trade_list(&data->realm.routes[i]);
            }

            print(cadena);
            free(cadena);
            free(aux);
            break;
        }
    }
    
    free(ip);
}

void handle_frame(Frame frame, Data *data, struct sockaddr_in client_addr, int client_fd){
    switch(frame.type){
        case PETITION_ALLIANCE:
            alliance_request(frame, data, client_addr, client_fd);
            break;
        case SEND_SIGIL:
            FRAME_receiveSigil(frame, data, client_addr, client_fd);
            break;
        case RESPOND_ALLIANCE:
            alliance_respond(frame, data);
            break;
        case REQUEST_LIST:
            FRAME_listRequest(frame, data);
            break;
        case RESPOND_LIST:
            FRAME_listrespond(frame, data);
            break;
        case SEND_LIST:
            FRAME_receiveList(frame, data, client_addr, client_fd);
            break;
        case REQUEST_COMMAND:
            FRAME_tradeRequest(frame, data);
            break;
        case SEND_COMMAND:
            FRAME_receiveTrade(frame, data, client_addr, client_fd);
            break;
        case RESPOND_COMMAND:
            FRAME_handleTradeResponse(frame, data);
            break;
        case UNKNOWN_REALM:
            
            break;
        case NO_AUTHORIZATION:

            break;
        case PING:

            break;
        case DISCONNECT_MAESTER:
            FRAME_Disconnection(frame, data);
            break;
        case ACK:
            FRAME_handleACK(frame, data);
            break;
        case MD5SUM:
            FRAME_handleMD5SUM(frame, data);
            break;
        case NACK:
            FRAME_handleNACK(frame, data);
            break;
        default:
            write(1, "\rUnknown message type\n$ ", 22);   
    }
}