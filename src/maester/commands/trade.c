#define _GNU_SOURCE
#include "trade.h"
#include "commands.h"
#include "config.h"
#include "frame.h"
#include "client.h"
#include <limits.h>
#include <ctype.h>
#include "util.h"
#include <string.h>

void to_lower_str(char *s) {
    if (!s) return;
    for (int i = 0; s[i] != '\0'; i++) {
        s[i] = tolower((unsigned char)s[i]);
    }
}

char* getName(char* aux){
    char* name = malloc(strlen(aux) + 1);
    strcpy(name, aux);
    to_lower_str(name);
    return name;
}

int argument_is_number(char* argument){
    int value = 0;

    if (!argument || argument[0] == '\0'){
        return -1;
    } 

    for(int i = 0; i < (int) strlen(argument); i++){
        char c = argument[i];
        if(c < '0' || c > '9'){
            return -1;
        }
        value = value * 10 + (c - '0');
    }
    return value;
}

Trade parse_products(Command command, Product* products, int total_products){
    Trade trade;
    trade.name = NULL;
    trade.amount = 0;
    trade.weight = 0.0;
    for(int i = 0; i < command.num_arguments; i++){
        int num = argument_is_number(command.arguments[i]);
        if(num == -1){
            if(trade.name == NULL){
                asprintf(&trade.name, "%s", command.arguments[i]);
            } else {
                char *tmp = NULL;
                asprintf(&tmp, "%s %s", trade.name, command.arguments[i]);
                free(trade.name);
                trade.name = tmp;
            }
        } else {
            trade.amount = num;
            break;
        }
    }

    if (trade.name != NULL) {
        for(int i = 0; i < total_products; i++){
            if(strcasecmp(trade.name, products[i].name) == 0){
                free(trade.name);
                trade.name = strdup(products[i].name);
                trade.weight = products[i].weight;
                return trade;
            }
        }
        free(trade.name);
        trade.name = NULL;
    }
    return trade;
}

void unexistentProduct(){
    write(1, "This product does not exist.\n", strlen("This product does not exist.\n"));
}

static int find_product_index(Product* products, int total_products, const char* name) {
    if (!products || !name) {
        return -1;
    }

    for (int i = 0; i < total_products; i++) {
        if (strcasecmp(products[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

void add_products(Command command, Product* products, Trade** trade, int* total_trade, int total_products){
    Trade trade2 = parse_products(command, products, total_products);

    if(trade2.name != NULL){
        if(trade2.amount > 0){
            int product_index = find_product_index(products, total_products, trade2.name);
            if (product_index >= 0) {
                int available = products[product_index].amount;
                int current_requested = 0;

                for (int i = 0; i < (*total_trade); i++) {
                    if (strcasecmp(trade2.name, (*trade)[i].name) == 0) {
                        current_requested = (*trade)[i].amount;
                        break;
                    }
                }

                if (trade2.amount + current_requested > available) {
                    write(1, "Requested quantity exceeds available stock.\n", strlen("Requested quantity exceeds available stock.\n"));
                    free(trade2.name);
                    return;
                }
            }
            for(int i = 0; i < (*total_trade); i++){
                if(strcasecmp(trade2.name, (*trade)[i].name) == 0){
                    (*trade)[i].amount += trade2.amount;
                    free(trade2.name);
                    return;
                }
            }
            Trade *tmp = NULL;
            if((*total_trade) == 0){
                tmp = malloc(sizeof(Trade));
            } else {
                tmp = realloc(*trade, sizeof(Trade) * ((*total_trade) + 1));
            }
            if (tmp == NULL) {
                write(1, "Error allocating memory for trade.\n", strlen("Error allocating memory for trade.\n"));
                free(trade2.name);
                return;
            }
            *trade = tmp;
            (*trade)[(*total_trade)] = trade2;
            (*total_trade)++;
        } else {
            write(1, "Product could not be added.\n", strlen("Product could not be added.\n"));
            free(trade2.name);
        }
    } else {
        unexistentProduct();
    }   
}

void remove_product(Command command, Product* products, Trade** trade, int* total_trade, int total_products){
    Trade trade2 = parse_products(command, products, total_products);

    if(trade2.name != NULL){
        int found = -1;
        for(int i = 0; i < (*total_trade); i++){
            if(strcasecmp(trade2.name, (*trade)[i].name) == 0){
                found = i;
                break;
            }
        }
        if(found != -1){
            (*trade)[found].amount -= trade2.amount;

            if((*trade)[found].amount <= 0){
                free((*trade)[found].name);
                for(int i = found; i < (*total_trade) - 1; i++){
                    (*trade)[i] = (*trade)[i + 1];
                }
                if((*total_trade) - 1 == 0){
                    free(*trade);
                    *trade = NULL;
                } else {
                    *trade = realloc(*trade, sizeof(Trade) * ((*total_trade) - 1));
                }
                (*total_trade)--;
            }
        } else {
            if((*total_trade) == 0){
                write(1, "There are no products to remove\n", strlen("There are no products to remove\n"));
            } else {
                write(1, "This products is not in trade\n", strlen("This products is not in trade\n"));
            }
        }
        free(trade2.name);
    } else {
        unexistentProduct();
    }
}

void now_string(char *buf, size_t bufsize) {
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    
    strftime(buf, bufsize, "%Y-%m-%d_%H:%M:%S", tm);
}

static Trade* copy_trade_list(Trade* source, int count) {
    if (count == 0 || source == NULL) return NULL;
    
    Trade* copy = malloc(sizeof(Trade) * count);
    if (copy == NULL) return NULL;
    
    for (int i = 0; i < count; i++) {
        copy[i].name = strdup(source[i].name);
        copy[i].amount = source[i].amount;
        copy[i].weight = source[i].weight;
    }
    return copy;
}

int TRADE_sendRequest(Realm realm, char* destination, char* trade_name, char* ip, int port){
    Frame *frame = malloc(sizeof(Frame));
    if (frame == NULL) {
        print("Error allocating memory for frame.\n");
        return 0;
    }
    
    char* filename = NULL;
    asprintf(&filename, "%s/%s", realm.route, trade_name);
    memset(frame, 0, sizeof(Frame));

    frame->type = REQUEST_COMMAND;

    snprintf(frame->origin, sizeof(frame->origin), "%s:%d", realm.ip, realm.port);

    strncpy(frame->destination, destination, sizeof(frame->destination) - 1);
    frame->destination[sizeof(frame->destination) - 1] = '\0';

    int file_size = UTIL_fileSize(filename);

    if(file_size == -1){
        print("Error reading the emblem file.\n");
        free(filename);
        free(frame);
        return -1;
    }

    char md5sum[33];

    if(UTIL_md5sum(filename, md5sum) == 0){
        print("Error calculating MD5 sum.\n");
        free(filename);
        free(frame);
        return -1;
    }
    
    snprintf(frame->data, sizeof(frame->data), "%s&%d&%s", trade_name, file_size, md5sum);
    
    frame->data_length = strlen(frame->data);
    frame->checksum = UTIL_calChecksum(frame);
    send_Frame(ip, port, frame);
    free(filename);
    free(frame);
    return 1;
}

void send_products(char* aux, Realm* realm, Trade **trade, int* total_trade, int index){
    int fd = 0;
    char* filename = NULL;

    char* name = getName(aux);
    char* name2 = getName(realm->name);
    
    char s[64];
    now_string(s, sizeof(s));
    char* trade_file = NULL;
    asprintf(&trade_file, "%s_trade_%s.txt", name, s);
    asprintf(&filename, "%s/%s", realm->route, trade_file);
    free(name);
    free(name2);
    fd = open(filename, O_WRONLY | O_CREAT, 0644);

    if(fd < 0){
        write(1, "Error creating trade file.\n", strlen("Error creating trade file.\n"));
        free(filename);
        free(trade_file);
        return;
    }
    
    write(fd, realm->name, strlen(realm->name));
    write(fd, "\n", 1);
    for(int i = 0; i < *total_trade; i++){
        char* cadena = NULL;
    
        int len = asprintf(&cadena, "%s;%d\n", (*trade)[i].name, (*trade)[i].amount);
        write(fd, cadena, len);
        free(cadena);
    }
    
    close(fd);

    realm->routes[index].trade_status = 1;
    if(realm->routes[index].trade != NULL){
        free(realm->routes[index].trade);
    }
    realm->routes[index].trade = strdup(filename);
    
    if(realm->routes[index].tradeList != NULL){
        for(int i = 0; i < realm->routes[index].total_trade; i++){
            free(realm->routes[index].tradeList[i].name);
        }
        free(realm->routes[index].tradeList);
    }
    realm->routes[index].tradeList = copy_trade_list(*trade, *total_trade);
    realm->routes[index].total_trade = *total_trade;

    EnvoyTask task = {0};
    task.type = ENVOY_TRADE;
    strncpy(task.target_realm, realm->routes[index].name, sizeof(task.target_realm) - 1);
    task.target_realm[sizeof(task.target_realm) - 1] = '\0';
    strncpy(task.filename, trade_file, sizeof(task.filename) - 1);
    task.filename[sizeof(task.filename) - 1] = '\0';
    strncpy(task.dest_ip, realm->routes[index].ip, sizeof(task.dest_ip) - 1);
    task.dest_ip[sizeof(task.dest_ip) - 1] = '\0';
    task.dest_port = realm->routes[index].port;

    ENVOY_assign_initial_task(realm, task);

    free(filename);
    free(trade_file);
}

int execute_trade(Command command, Realm* realm, Product* products, int total_products, Trade** trade, int* total_trade, char* name, int hasList, int index){
    if(strcasecmp(command.name, "ADD") == 0){
        if (hasList == 1) {
            add_products(command, products, trade, total_trade, total_products);
        }
    } else if(strcasecmp(command.name, "REMOVE") == 0){
        if (hasList == 1) {
            remove_product(command, products, trade, total_trade, total_products);
        }
    } else if(strcasecmp(command.name, "SEND") == 0 && command.num_arguments == 0){
        if(command.num_arguments == 0){
            if (hasList == 1) {
                send_products(name, realm, trade, total_trade, index);
                return 1;
            }
        }
    } else if(strcasecmp(command.name, "CANCEL") == 0 && command.num_arguments == 0){
        return 1;
    } else {
        unknownCommand();
    }
    return 0;
}

void showProducts(Product* products, int total_products){
    char* cadena = NULL;
    int len = 0;
    write(1, "Available products: ", strlen("Available products: "));

    for(int i = 0; i < total_products; i++){
        len = asprintf(&cadena, "%s", products[i].name);
        write(1, cadena, len);
        free(cadena);
        if(i != total_products - 1){
            write(1, ", ", 2);
        } else {
            write(1, ".\n", 2);
        }
    }
}

int get_realm_products(Product** products, int* total_products, Realm realm, int index){
    char* cadena = NULL;
    int len = 0;

    // Default outputs to safe values
    *products = NULL;
    *total_products = 0;

    len = asprintf(&cadena, "Entering trade mode with %s.\n", realm.routes[index].name);
    write(1, cadena, len);
    free(cadena);

    if(realm.routes[index].total_products == 0) {
        print("No products available. Use LIST PRODUCTS first.\n");
        return 0;
    }

    *total_products = realm.routes[index].total_products;
    *products = malloc(sizeof(Product) * (*total_products));
    for(int i = 0; i < *total_products; i++){
        (*products)[i] = realm.routes[index].products[i];
    }

    showProducts(*products, *total_products);
    return 1;
}

void start_trade(Command command, Realm* realm, int* sigint_received){
    int exit_flag = 0, index = -1;
    char* cadena = NULL;
    Product* products = NULL; // ensure safe cleanup if list not available
    int total_products = 0;

    char* name = command.arguments[1];

    for(int i = 0; i < realm->num_routes; i++){
        if(strcasecmp(name, realm->routes[i].name) == 0){
            if(realm->routes[i].alliance != 1){
                print("You can only trade with allied realms.\n");
                return;
            } else {
                index = i;
            }
        }
    }

    if (index == -1) {
        print("Unknown realm.\n");
        return;
    }

    int hasList = get_realm_products(&products, &total_products, *realm, index);

    Trade* trade = NULL;
    int total_trade = 0;

    do {
        write(1, "(trade) > ", strlen("(trade) > "));
        
        cadena = read_until(0, '\n');

        if(*sigint_received == 1){
            free(cadena);
            break;
        }

        Command command;
        
        if(!tokenize(cadena, &command)){
            free(cadena);
            continue;
        }

        exit_flag = execute_trade(command, realm, products, total_products, &trade, &total_trade, name, hasList, index);

        freeCommands(command);
        free(cadena);

    }while(!exit_flag);

    if (trade != NULL) {
        for (int i = 0; i < total_trade; i++) {
            free(trade[i].name);
        }
        free(trade);
        trade = NULL;
        total_trade = 0;
    }

    if (products != NULL) {
        free_inventory(&products);
        products = NULL;
        total_products = 0;
    }
}

void handle_trade(Command command, Realm* realm, int* sigint_received){
    
    if(command.num_arguments == 0){
        unknownCommand();
    } else if(command.num_arguments == 1){ 
        missingArguments(command.arguments[0]);
    } else if(strcasecmp(command.arguments[0], "TRADE") == 0){
        if(command.num_arguments == 2){
            if(check_realm(command.arguments[1], *realm) != 0){
                start_trade(command, realm, sigint_received);
            }else{
                print("Unknown realm.\n");
            }
        } else if(command.num_arguments == 1){
            missingArguments(command.name);
        } else{
            unknownCommand();
        }
    } else{
        unknownCommand();
    }
}