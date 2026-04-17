#include "util.h"
#include "network.h"
#include <errno.h>

char* read_until(int fd, char delimiter){
    char* buffer = NULL;
    char aux = delimiter + 1;
    int i = 0, num_bytes = 0;

    while(aux != delimiter){

        num_bytes = read(fd, &aux, 1);

        if(num_bytes <= 0){
            if(buffer == NULL){
                return NULL;
            }
            break;
        }

        if(i == 0){
            buffer = malloc(sizeof(char) * 2);
        }else{
            buffer = realloc(buffer, sizeof(char) * (i + 2));
        }

        buffer[i] = aux;
        i++;
    }

    buffer[i - 1] = '\0';

    return buffer;
}

//Funcion para escribir el mensaje de commando incorrecto
void unknownCommand(){
    write(1, "Unknown command\n", strlen("Unknown command\n"));
}

//Funcion para escibir el mensaje command ok
void commandOk(){
    write(1, "Command OK\n", strlen("Command OK\n"));
}

//Funcion write missing arguments
void missingArguments(char* command_name){
    if(strcasecmp(command_name, "TRADE") == 0){
        char* cadena = NULL;
        int len = asprintf(&cadena, "Missing arguments can't start a trade. Please review the syntax.\n");
        write(1, cadena, len);
        free(cadena);
    } else {
        char* cadena = NULL;
        int len = asprintf(&cadena, "Did you mean to send a %s? Please review syntax.\n", command_name);
        write(1, cadena, len);
        free(cadena);
    }
}

//Funcion para devolver el commando que se ha introducido
int tokenize(char *cadena, Command *command) {
    command->name = NULL;
    command->arguments = NULL;
    command->num_arguments = 0;
    
    if (cadena == NULL){
        return 0;
    } 

    while (*cadena == ' ' || *cadena == '\t' || *cadena == '\n') {
        cadena++;
    }

    if (*cadena == '\0') {
        return 0;
    }

    char *token = strtok(cadena, " \t\n");

    if (token == NULL){
        return 0;
    }

    command->name = strdup(token);

    token = strtok(NULL, " \t\n");
    while (token != NULL) {
        command->arguments = realloc(command->arguments,sizeof(char*) * (command->num_arguments + 1));
        command->arguments[command->num_arguments] = strdup(token);
        command->num_arguments++;

        token = strtok(NULL, " \t\n");
    }

    return 1;
}

//Funcion para verificar que se haya pasado correctamente el realm
int check_realm(char* name, Realm realm){
    int exist = 0;
    for(int i = 0; i < realm.num_routes; i++){
        if(strcasecmp(name, realm.routes[i].name) == 0){
            exist = i;
            break;
        }
    }

    return exist;
}

//Funcion para hacer free de los comandos
void freeCommands(Command command){
    if(command.name != NULL){
        free(command.name);
    }
    if(command.arguments != NULL){
        for(int i = 0; i < command.num_arguments; i++){
            if(command.arguments[i] != NULL){
                free(command.arguments[i]);
            }
        }
        free(command.arguments);
    }
}

uint16_t UTIL_calChecksum(Frame *frame){
    uint32_t sum = 0;
    uint8_t *ptr = (uint8_t *)frame;
    size_t size = sizeof(*frame) - sizeof(frame->checksum);
    for(size_t i = 0; i < size; i++){
        sum = sum + ptr[i];
    }

    return (uint16_t)(sum % 65536);
}

int UTIL_parseOrigin(char* origin, char** ip, int* port){    
    if(origin == NULL || ip == NULL || port == NULL){
        return 0;
    }

    char* buffer = strdup(origin);
    if(!buffer){
        return 0;
    }

    char* token = strtok(buffer, ":");
    if(token == NULL){
        free(buffer);
        return 0;
    }

    *ip = malloc(sizeof(char) * (strlen(token) + 1));
    if(*ip == NULL){
        free(buffer);
        return 0;
    }
    strcpy(*ip, token);

    token = strtok(NULL, ":");
    if(token == NULL){
        free(*ip);
        *ip = NULL;
        free(buffer);
        return 0;
    }
    *port = atoi(token);

    free(buffer);
    return 1;
}

int UTIL_fileSize(const char *path) {
    int fd = open(path, O_RDONLY);

    if (fd < 0) {
        return -1;
    }

    off_t size = lseek(fd, 0, SEEK_END);
    if (size == (off_t)-1) {
        close(fd);
        return -1;
    }

    close(fd);
    return (int)size;
}

int UTIL_md5sum(const char *path, char *output) {
    int fd[2];
    
    if (pipe(fd) == -1) {
        return 0;
    }

    pid_t pid = fork();
    if (pid < 0) {
        return 0;
    }

    if (pid == 0) {
        
        close(fd[0]);
        dup2(fd[1], 1);
        close(fd[1]);

        char *args[] = {"md5sum", (char*)path, NULL};
        execvp("md5sum", args);

        close(1);

        exit(1);
    }

    close(fd[1]);
    char buffer[256];
    int len = read(fd[0], buffer, sizeof(buffer) - 1);
    close(fd[0]);

    if (len <= 0) {
        return 0;
    }

    buffer[len] = '\0'; 
    waitpid(pid, NULL, 0); 

    strncpy(output, buffer, 32);
    output[32] = '\0';

    return 1;
}

int UTIL_findRoute(char* destination, Realm* realm, char** ip_dest, int* port_dest){
   int found = 0;

    for (int i = 0; i < realm->num_routes; i++) {
        if (strcasecmp(realm->routes[i].name, destination) == 0) {
            if (strcmp(realm->routes[i].ip, "*.*.*.*") != 0) {
                *ip_dest = realm->routes[i].ip;
                *port_dest = realm->routes[i].port;
                found = 1;
            }
            break;
        }
    }

    if (!found) {
        for (int i = 0; i < realm->num_routes; i++) {
            if (strcasecmp(realm->routes[i].name, "DEFAULT") == 0) {
                *ip_dest = realm->routes[i].ip;
                *port_dest = realm->routes[i].port;
                found = 1;
                break;
            }
        }
    }

    return found;
}

int UTIL_sendFileChunks(char* filepath, char* destination, Realm realm, uint8_t type, char* ip, int port) {
    int fd = open(filepath, O_RDONLY);
    if (fd < 0) {
        char* error_msg = NULL;
        asprintf(&error_msg, "Error opening file: %s\n", filepath);
        write(1, error_msg, strlen(error_msg));
        free(error_msg);
        return 0;
    }

    char* ip_dest = NULL;
    int port_dest = 0;

    if (type == 0x02) {
        if (!UTIL_findRoute(destination, &realm, &ip_dest, &port_dest)) {
            write(1, "Error: No route found for destination.\n", 39);
            close(fd);
            return 0;
        }
    } else {
        ip_dest = ip;
        port_dest = port;
    }

    Frame frame;
    memset(&frame, 0, sizeof(Frame));
    frame.type = type;

    char* cadena = NULL;

    asprintf(&cadena, "%s:%d", realm.ip, realm.port);
    strcpy(frame.origin, cadena);
    free(cadena);
    strcpy(frame.destination, destination);

    char buffer[275]; // 320 Total - 45 Header = 275 Data Payload
    ssize_t bytes_read;

    // Send in 275-byte chunks
    while ((bytes_read = read(fd, buffer, 275)) > 0) {
        memset(frame.data, 0, sizeof(frame.data));
        memcpy(frame.data, buffer, bytes_read);
        
        frame.data_length = (uint16_t)bytes_read;
        frame.checksum = UTIL_calChecksum(&frame);

        send_Frame_withLocalIP(realm.ip, ip_dest, port_dest, &frame);
        
        usleep(1000);
    }

    close(fd);
    return 1;
}