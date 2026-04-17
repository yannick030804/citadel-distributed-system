#include "network.h"
#include <errno.h>

static int deserializeFrame(char* buffer, size_t buffer_size, Frame* frame) {
    if (buffer == NULL || frame == NULL) {
        return 0;
    }
    
    memset(frame, 0, sizeof(Frame));
    size_t offset = 0;
    
    size_t min_size = sizeof(frame->type) + sizeof(frame->origin) + sizeof(frame->destination) + sizeof(frame->data_length) + sizeof(frame->checksum);
    
    if (buffer_size < min_size) {
        return 0;
    }
    
    memcpy(&frame->type, buffer + offset, sizeof(frame->type));
    offset += sizeof(frame->type);
    
    memcpy(frame->origin, buffer + offset, sizeof(frame->origin));
    offset += sizeof(frame->origin);
    
    memcpy(frame->destination, buffer + offset, sizeof(frame->destination));
    offset += sizeof(frame->destination);
    
    memcpy(&frame->data_length, buffer + offset, sizeof(frame->data_length));
    offset += sizeof(frame->data_length);
    
    if (frame->data_length > sizeof(frame->data)) {
        return 0;
    }
    
    if (offset + frame->data_length + sizeof(frame->checksum) > buffer_size) {
        return 0;
    }
    
    memcpy(frame->data, buffer + offset, frame->data_length);
    offset += frame->data_length;
    
    memcpy(&frame->checksum, buffer + offset, sizeof(frame->checksum));
    offset += sizeof(frame->checksum);
    
    return 1;
}

void* network(void* args){
    Data* data = (Data*) args;
    int fd_client = -1;

    data->fd_socket = openListenConn(data->realm.ip, data->realm.port);
    if (data->fd_socket == ERR_CODE_SOCKET) {
        data->fd_socket = -1;
        return NULL;
    }

    struct sockaddr_in client_addr;
    socklen_t client_len = sizeof(client_addr);

    while(1){
        client_len = sizeof(client_addr);
        fd_client = accept(data->fd_socket, (struct sockaddr *)&client_addr, &client_len);
        
        if(fd_client < 0){
            break;
        }
        
        if(fd_client > 0){
            Frame frame;
            memset(&frame, 0, sizeof(Frame));

            //en vez de recibir un frame, se recibe un string y aqui se convierte a frame
            char buffer[512];
            memset(buffer, 0, sizeof(buffer));
            
            ssize_t total_read = 0;
            // Leer datos hasta llenar el buffer o hasta que no haya más datos
            while (total_read < (ssize_t)sizeof(buffer)) {
                ssize_t bytes = read(fd_client, buffer + total_read, sizeof(buffer) - total_read);
                if (bytes < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    break;
                }
                if (bytes == 0) {
                    break;
                }
                total_read += bytes;
            }
            
            if (total_read > 0) {
                if (deserializeFrame(buffer, total_read, &frame)) {
                    handle_frame(frame, data, client_addr, fd_client);
                }
            }
            close(fd_client);
        }
    }

    if(data->fd_socket >= 0){
        close(data->fd_socket);
        data->fd_socket = -1;
    }
    return NULL;
}