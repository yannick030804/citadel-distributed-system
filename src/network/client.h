#ifndef CLIENT_H
#define CLIENT_H

#include "network.h"

int CLIENT_sendFrameDefault(Realm realm, Frame *frame);
int send_Frame(char* ip, int port, Frame* frame);
int send_Frame_withLocalIP(char* local_ip, char* dest_ip, int dest_port, Frame* frame);
void CLIENT_sendNotification(Realm realm);

#endif