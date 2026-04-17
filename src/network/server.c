#include "server.h"

int openListenConn(char *ip, int port) {
    struct sockaddr_in s_addr;
    int fd_socket = -1;

    fd_socket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);

    if (fd_socket < 0) {
        print(ERR_SOCKET);
        return ERR_CODE_SOCKET;
    }

    memset(&s_addr, 0, sizeof(s_addr));
    s_addr.sin_family = AF_INET;
    s_addr.sin_port = htons(port);

    // s_addr.sin_addr.s_addr = INADDR_ANY;
    
    if (inet_pton(AF_INET, ip, &s_addr.sin_addr) < 0) {
        print(ERR_CONV_IP);
        close(fd_socket);
        return ERR_CODE_SOCKET;
    }

    if (bind(fd_socket, (void *) &s_addr, sizeof(s_addr)) < 0) {
        print(ERR_BIND);
        close(fd_socket);
        return ERR_CODE_SOCKET;
    }

    listen(fd_socket, MAX_CONN);

    return fd_socket;
}


