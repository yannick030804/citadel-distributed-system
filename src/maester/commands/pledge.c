#include "pledge.h"
#include "util.h"

void PLEDGE_respond_alliance(Realm* realm, int index, int status){
    
    char* ip = NULL;
    int port = 0;
    Frame frame;
    memset(&frame, 0, sizeof(frame));
    frame.type = 0x03;

    snprintf(frame.origin, sizeof(frame.origin), "%s:%d", realm->ip, realm->port);
    
    strncpy(frame.destination, realm->routes[index].name, sizeof(frame.destination) - 1);
    frame.destination[sizeof(frame.destination) - 1] = '\0';

    ip = strdup(realm->routes[index].ip);
    port = realm->routes[index].port;

    if(status){
        char* aux = NULL;
        asprintf(&aux, "%s&%s", "ACCEPT", realm->name);
        strcpy(frame.data, aux);
        free(aux);
        char* cadena = NULL;
        asprintf(&cadena, "Response sent to %s. Waiting for confirmation.\n$ ", realm->routes[index].name);
        print(cadena);
        free(cadena);
        realm->routes[index].alliance = 5;
    } else {
        char* aux = NULL;
        asprintf(&aux, "%s&%s", "REJECT", realm->name);
        strcpy(frame.data, aux);
        free(aux);
        char* cadena = NULL;
        asprintf(&cadena, "Rejection sent to %s. Waiting for confirmation.\n$ ", realm->routes[index].name);
        print(cadena);
        free(cadena);
        realm->routes[index].alliance = 7;
    }
    
    frame.data_length = strlen(frame.data);
    frame.checksum = UTIL_calChecksum(&frame);
    
    send_Frame(ip, port, &frame);
    
    free(ip);        
}

void pledge_respond(Command command, Realm* realm){
    int exist = check_realm(command.arguments[1], *realm);

    if(exist == 0) {
        print("Unknown realm.\n");
    } else {
        if(realm->routes[exist].alliance != 4){
            print("No pending alliance request from this realm.\n");
        } else {
            if(strcasecmp(command.arguments[2], "ACCEPT") == 0){
                PLEDGE_respond_alliance(realm, exist, 1);
            } else if (strcasecmp(command.arguments[2], "REJECT") == 0) {
                PLEDGE_respond_alliance(realm, exist, 0);
            } else {
                unknownCommand();
            }
        }
    }
}

int PLEDGE_findRoute(Realm realm, const char* destination) {
    int found = -2;

    for(int i = 0; i < realm.num_routes; i++){
        if(strcasecmp(destination, realm.routes[i].name) == 0 && realm.routes[i].alliance == 0){
            found = i;
            break;
        } else if (strcasecmp(destination, realm.routes[i].name) == 0 && realm.routes[i].alliance == 1){
            print("The Realm is already an Ally.\n");
            found = -1;
            break;
        } else if(strcasecmp(destination, realm.routes[i].name) == 0 && realm.routes[i].alliance == 2){
            print("Already sent a request of alliance.\n");
            found = -1;
            break;
        } else if(strcasecmp(destination, realm.routes[i].name) == 0 && realm.routes[i].alliance == 3){
            found = i;
            break;
        } else if(strcasecmp(destination, realm.routes[i].name) == 0 && realm.routes[i].alliance == 4){
            print("You have a pending alliance request from this realm.\n");
            found = -1;
            break;
        } else if (strcasecmp(destination, realm.routes[i].name) == 0 && realm.routes[i].alliance == 6){
            found = i;
            break;
        }
    }

    if(found == -2){
        print("Unknown realm.\n");
        return -1;
    }

    return found;
}

int PLEDGE_sendAllianceRequest(Realm realm, char* destination, char* file_name, int id){
    char* cadena = NULL;

    Frame *frame = malloc(sizeof(Frame));
    if (frame == NULL) {
        print("\rError allocating memory for frame.\n$ ");
        return 0;
    }
    memset(frame, 0, sizeof(Frame));

    frame->type = PETITION_ALLIANCE;

    snprintf(frame->origin, sizeof(frame->origin), "%s:%d", realm.ip, realm.port);

    strncpy(frame->destination, destination, sizeof(frame->destination) - 1);
    frame->destination[sizeof(frame->destination) - 1] = '\0';

    char* realm_name_lower = malloc(strlen(realm.name) + 1);
    strcpy(realm_name_lower, realm.name);
    for(int i = 0; realm_name_lower[i] != '\0'; i++){
        realm_name_lower[i] = tolower((unsigned char)realm_name_lower[i]);
    }
    
    asprintf(&cadena, "./data/%s/%s", realm_name_lower, file_name);
    free(realm_name_lower);

    int file_size = UTIL_fileSize(cadena);

    if(file_size == -1){
        print("\rError reading the emblem file.\n$ ");
        free(cadena);
        free(frame);
        return 0;
    }

    char md5sum[33];

    if(UTIL_md5sum(cadena, md5sum) == 0){
        print("\rError calculating MD5 sum.\n$ ");
        free(cadena);
        free(frame);
        return 0;
    }
    
    free(cadena);

    snprintf(frame->data, sizeof(frame->data), "%s&%s&%d&%s", realm.name, file_name, file_size, md5sum);
    
    frame->data_length = strlen(frame->data);
    frame->checksum = UTIL_calChecksum(frame);


    if (CLIENT_sendFrameDefault(realm, frame)) {
        char* cadena = NULL;
        asprintf(&cadena, "\rPledge sent to %s. Envoy %d is on its way.\n$ ", frame->destination, id);
        print(cadena);
        free(cadena);
    } else {
        print("\rError sending pledge frame.\n$ ");
        free(frame);
        return 0;
    }

    free(frame);

    return 1;
}

void pledge_realm(Command command, Realm* realm){
    
    int found = PLEDGE_findRoute(*realm, command.arguments[0]);

    if(found != -1){ 
        EnvoyTask task = {0};
        task.type = ENVOY_PLEDGE;
        strncpy(task.target_realm, command.arguments[0], sizeof(task.target_realm) - 1);
        task.target_realm[sizeof(task.target_realm) - 1] = '\0';
        strncpy(task.filename, command.arguments[1], sizeof(task.filename) - 1);
        task.filename[sizeof(task.filename) - 1] = '\0';

        ENVOY_assign_initial_task(realm, task);
    }
}

void showStatus(Realm realm){
    int count = 0;

    for(int i = 1; i < realm.num_routes; i++){
        char* cadena = NULL;
        switch(realm.routes[i].alliance){
            case 1:
                asprintf(&cadena, "- %s: ALLIED\n", realm.routes[i].name);
                break;
            case 2:
                asprintf(&cadena, "- %s: PENDING\n", realm.routes[i].name);
                break;
            case 3:
                asprintf(&cadena, "- %s: FAILED\n", realm.routes[i].name);
                break;
            case 4:
                asprintf(&cadena, "- %s: ON_PENDING\n", realm.routes[i].name);
                break;
            case 6:
                asprintf(&cadena, "- %s: REJECTED\n", realm.routes[i].name);
                break;
        }
        if(cadena != NULL){
            print(cadena);
            free(cadena);
            count++;
        }
    }
    if(count == 0){
        print("You have no pledges awaiting or accepted.\n");
    }
}

void handle_pledge(Command command, Realm* realm, Product** products, int total_products){
    (void)products;
    (void)total_products;

    if(command.num_arguments == 0){
        missingArguments(command.name);
    } else if(strcasecmp(command.arguments[0], "RESPOND") == 0) {
        if(command.num_arguments < 3){
            missingArguments(command.name);
        } else if(command.num_arguments == 3){
            pledge_respond(command, realm);
        } else{
            unknownCommand();
        }
    } else if(strcasecmp(command.arguments[0], "STATUS") == 0 && command.num_arguments == 1) {
        showStatus(*realm);
    } else if(command.num_arguments == 2) {
        pledge_realm(command, realm);
    } else {
        unknownCommand();
    }

}