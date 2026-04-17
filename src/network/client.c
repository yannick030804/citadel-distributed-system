#include "client.h"


static int serializeFrame(Frame* frame, char* buffer, int buffer_size) {
    int offset = 0;
    
    int required_size = sizeof(frame->type) + sizeof(frame->origin) + sizeof(frame->destination) + sizeof(frame->data_length) + frame->data_length + sizeof(frame->checksum);
    
    if (required_size > buffer_size) {
        return -1;
    }
    
    memcpy(buffer + offset, &frame->type, sizeof(frame->type));
    offset += sizeof(frame->type);
    
    memcpy(buffer + offset, frame->origin, sizeof(frame->origin));
    offset += sizeof(frame->origin);
    
    memcpy(buffer + offset, frame->destination, sizeof(frame->destination));
    offset += sizeof(frame->destination);
    
    memcpy(buffer + offset, &frame->data_length, sizeof(frame->data_length));
    offset += sizeof(frame->data_length);
    
    memcpy(buffer + offset, frame->data, frame->data_length);
    offset += frame->data_length;
    
    memcpy(buffer + offset, &frame->checksum, sizeof(frame->checksum));
    offset += sizeof(frame->checksum);
    
    return offset;
}

int openClientConn(char *ip, int port) {
    struct sockaddr_in s_addr;
    int fd_socket = -1;

    fd_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd_socket < 0) {
        print(ERR_SOCKET);
        return -1;
    }

    memset(&s_addr, 0, sizeof(s_addr));
    s_addr.sin_family = AF_INET;
    s_addr.sin_port = htons(port);
    if (inet_pton(AF_INET, ip, &s_addr.sin_addr) < 0) {
        print("\nERROR: no s'ha pogut convertir la IP\n");
        close(fd_socket);
        return -1;
    }

    if (connect(fd_socket, (struct sockaddr *)&s_addr, sizeof(s_addr)) < 0) {
        print(ERR_CONNECT);
        close(fd_socket);
        return -1;
    }

    return fd_socket;
}

int send_Frame(char* ip, int port, Frame* frame){
    int fd_socket = -1;

    fd_socket = openClientConn(ip, port);
    if (fd_socket < 0) {
        return 1;
    }

    char buffer[512];
    int size = serializeFrame(frame, buffer, sizeof(buffer));
    if (size > 0) {
        write(fd_socket, buffer, size);
    }

    close(fd_socket);
    return 0;
}

int send_Frame_withLocalIP(char* local_ip, char* dest_ip, int dest_port, Frame* frame){
    struct sockaddr_in local_addr, dest_addr;
    int fd_socket = -1;

    fd_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd_socket < 0) {
        print(ERR_SOCKET);
        return 1;
    }

    memset(&local_addr, 0, sizeof(local_addr));
    local_addr.sin_family = AF_INET;
    local_addr.sin_addr.s_addr = INADDR_ANY;
    local_addr.sin_port = 0;
    
    if (inet_pton(AF_INET, local_ip, &local_addr.sin_addr) < 0) {
        print("\nERROR: no s'ha pogut convertir la IP local\n");
        close(fd_socket);
        return 1;
    }

    if (bind(fd_socket, (struct sockaddr *)&local_addr, sizeof(local_addr)) < 0) {
        print("\nERROR: no s'ha pogut fer bind a la IP local\n");
        close(fd_socket);
        return 1;
    }

    memset(&dest_addr, 0, sizeof(dest_addr));
    dest_addr.sin_family = AF_INET;
    dest_addr.sin_port = htons(dest_port);
    if (inet_pton(AF_INET, dest_ip, &dest_addr.sin_addr) < 0) {
        print("\nERROR: no s'ha pogut convertir la IP de destí\n");
        close(fd_socket);
        return 1;
    }

    if (connect(fd_socket, (struct sockaddr *)&dest_addr, sizeof(dest_addr)) < 0) {
        print(ERR_CONNECT);
        close(fd_socket);
        return 1;
    }

    //en vez de mandar un frame, este se convierte a string y se manda
    char buffer[512];
    int size = serializeFrame(frame, buffer, sizeof(buffer));
    if (size > 0) {
        write(fd_socket, buffer, size);
    }

    close(fd_socket);
    return 0;
}

int CLIENT_sendFrameDefault(Realm realm, Frame *frame) {
    char *ip = NULL;
    int port = 0;
    int found = 0;

    for(int i = 0; i < realm.num_routes; i++){
        if(strcasecmp(frame->destination, realm.routes[i].name) == 0){
            if(realm.routes[i].ip[0] != '*'){
                found = i;
            }
            break;
        }
    }

    if(found != 0){
        ip = realm.routes[found].ip;
        port = realm.routes[found].port;
    } else {
        ip = realm.routes[0].ip;
        port = realm.routes[0].port;
    }

    if (send_Frame(ip, port, frame)) {
        return 0;
    }
    return 1;
}

void CLIENT_sendDisconnection(Realm realm, int index){
    Frame frame;
    memset(&frame, 0, sizeof(Frame));

    frame.type = 0x27;
    char* origin = NULL;
    asprintf(&origin, "%s:%d", realm.ip, realm.port);
    strcpy(frame.origin, origin);
    free(origin);

    strcpy(frame.destination, realm.routes[index].name);
    strcpy(frame.data, "DISCONNECT");
    frame.data_length = strlen(frame.data);
    send_Frame(realm.routes[index].ip, realm.routes[index].port, &frame);
}

void CLIENT_sendNotification(Realm realm){
    for(int i = 0; i < realm.num_routes; i++){
        if(realm.routes[i].alliance == 1){
            CLIENT_sendDisconnection(realm, i);
        }
    }
}