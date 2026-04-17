#include "list.h"
#include "util.h"
#include "client.h"

void LIST_realms(Realm realm){
    for(int i = 0; i < realm.num_routes; i++){
        if(strcasecmp(realm.routes[i].name, "DEFAULT") != 0){
            char* cadena = NULL;
            int len = asprintf(&cadena, "- %s\n", realm.routes[i].name);
            write(1, cadena, len);
            free(cadena);
        }
    }
}

void LIST_products(Product **products, int total_products) {
    write(1, "--- Trade Ledger ---\n", 21);

    char* cadena = NULL;
    int len = 0;

    len = asprintf(&cadena, "%-30.30s | %12s | %14s\n", "Item", "Value (Gold)", "Weight (Stone)");
    write(1, cadena, len);
    free(cadena);

    write(1, "--------------------------------------------------------------------\n", 69);

    for (int i = 0; i < total_products; i++) {
        len = asprintf(&cadena, "%-30.30s | %12d | %14.2f\n", (*products)[i].name, (*products)[i].amount, (*products)[i].weight);
        write(1, cadena, len); 
        free(cadena);
    }

    write(1, "--------------------------------------------------------------------\n", 69);
    len = asprintf(&cadena, "Total Entries: %d\n", total_products);
    write(1, cadena, len);
    free(cadena);
}

void LIST_listProductsRealm(char* name, Realm realm, char* ip, int port){    
    char* cadena = NULL;
    Frame frame;
    memset(&frame, 0, sizeof(Frame));
    frame.type = 0x11;
    
    asprintf(&cadena, "%s:%d", realm.ip, realm.port);
    strcpy(frame.origin, cadena);
    free(cadena);

    strcpy(frame.destination, name);
    strcpy(frame.data, realm.name);
    frame.data_length = strlen(frame.data);
    frame.checksum = UTIL_calChecksum(&frame);
    
    send_Frame(ip, port, &frame);
}

void LIST_products_realm(Command command, Realm* realm){
    int exist = check_realm(command.arguments[1], *realm);

    if(exist == 0) {
        print("Unknown realm.\n");
    } else {
        if(realm->routes[exist].alliance == 1) {
            realm->routes[exist].list = 2;

            EnvoyTask task = {0};
            task.type = ENVOY_REQUEST_LIST;
            strncpy(task.target_realm, command.arguments[1], sizeof(task.target_realm) - 1);
            task.target_realm[sizeof(task.target_realm) - 1] = '\0';
            strncpy(task.dest_ip, realm->routes[exist].ip, sizeof(task.dest_ip) - 1);
            task.dest_ip[sizeof(task.dest_ip) - 1] = '\0';
            task.dest_port = realm->routes[exist].port;

            ENVOY_assign_initial_task(realm, task);
        } else {
            print("\rYou are not allied with this realm!\n");
        }
    }
}

void LIST_handler(Command command, Realm* realm, Product** products, int total_products){
    
    if(command.num_arguments == 0){
        missingArguments(command.name);
    } else if(strcasecmp(command.arguments[0], "REALMS") == 0 && command.num_arguments == 1) {
        LIST_realms(*realm);
    } else if(strcasecmp(command.arguments[0], "PRODUCTS") == 0 && command.num_arguments == 1) {
        LIST_products(products, total_products);
    } else if(strcasecmp(command.arguments[0], "PRODUCTS") == 0 && command.num_arguments == 2) {
        LIST_products_realm(command, realm);
    } else {
        unknownCommand();
    }
}