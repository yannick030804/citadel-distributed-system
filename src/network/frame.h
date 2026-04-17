#ifndef FRAME_H
#define FRAME_H

#include "util.h"
#include <arpa/inet.h>
#include <netinet/in.h>

typedef struct Frame Frame;
typedef struct Data Data;

enum FrameType{
    PETITION_ALLIANCE = 0x01,
    SEND_SIGIL = 0x02,
    RESPOND_ALLIANCE = 0x03,
    REQUEST_LIST = 0x11,
    RESPOND_LIST = 0x12,
    SEND_LIST = 0x13,
    REQUEST_COMMAND = 0x14,
    SEND_COMMAND = 0x15,
    RESPOND_COMMAND = 0x16,
    UNKNOWN_REALM = 0x21,
    NO_AUTHORIZATION = 0x25,
    PING = 0x26,
    DISCONNECT_MAESTER = 0x27,
    ACK = 0x31,
    MD5SUM = 0x32,
    NACK = 0x69
};

void handle_frame(Frame frame, Data *data, struct sockaddr_in client_addr, int client_fd);
int FRAME_sendSigil(Realm realm, char* destination);
void FRAME_sendList(Realm realm, char* destination_realm, char* dest_ip, int dest_port);
void FRAME_sendListResponse(char* ip, int port, Realm realm, char* requester_name);
void FRAME_sendTrade(Realm realm, char* filename, char* destination, char* dest_ip, int dest_port);

#endif