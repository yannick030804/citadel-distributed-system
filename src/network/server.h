#ifndef SERVER_H
#define SERVER_H

#include "util.h"
#include <netinet/in.h>

#define ERR_CODE_SOCKET -1
#define ERR_ARGS "\rERROR: The number of arguments is not 2.\n$ "
#define ERR_SOCKET "\rERROR: could not create the socket\n$ "
#define ERR_CONV_IP "\rERROR: could not convert the IP\n$ "
#define ERR_BIND "\rERROR: could not bind to the port\n$ "
#define ERR_ACCEPT "\rERROR accepting the connection\n$ "
#define ERR_CONNECT "\rERROR: could not connect to the server\n$ "
#define MAX_CONN 5

int openListenConn(char *ip, int port);

#endif