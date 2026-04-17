#ifndef UTIL_H
#define UTIL_H

#define _GNU_SOURCE

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <ctype.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/wait.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>

// Project includes
#include "commands.h"
#include "config.h"

#define print(x) write(2, x, strlen(x))


typedef struct Data Data;
typedef struct Frame Frame;

char* read_until(int fd, char delimiter);
void missingArguments(char* command_name);
void commandOk();
void unknownCommand();
int tokenize(char* cadena, Command* command);
int check_realm(char* name, Realm realm);
void freeCommands(Command command);
uint16_t UTIL_calChecksum(Frame *frame);
int UTIL_parseOrigin(char* origin, char** ip, int* port);
int UTIL_fileSize(const char *path);
int UTIL_md5sum(const char *path, char *output);
int UTIL_sendFileChunks(char* filepath, char* destination, Realm realm, uint8_t type, char* ip, int port);

#endif