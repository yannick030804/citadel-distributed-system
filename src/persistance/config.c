#include "config.h"
#include "util.h"

//Crear el directorio
void crearDirectory(const char *path) {
    pid_t p = fork();

    if (p < 0) {
        print("Error creating the fork\n");
        return;
    }
    if (p == 0) {
        char *arr[] = {"mkdir", "-p", (char*)path, NULL};
        execvp("mkdir", arr);
        
        print("Something went wrong...\n");
        
        exit(1);
    }
    waitpid(p, NULL, 0);
}

char* checkPath(char* filename){
    char* path = NULL;
    int count = 0;
    for(size_t i = 0; i < strlen(filename); i++){
        if(filename[i] != '&'){
            if(count == 0) {
                path = malloc(sizeof(char) * (strlen(filename) + 1));
            } else {
                path = realloc(path, sizeof(char) * (count + 2));
            }
            path[count] = filename[i];
            count++;
        }
    }
    
    path[count] = '\0';
    return path;
}

//Leer todas las rutas de un reino
Realm read_routes (int fd, Realm realm) {
    int i = 0;

    while(1) {
        char* name = NULL;
        name = read_until(fd, ' ');
        if(name == NULL){
            free(name);
            return realm;
        }

        size_t ln = strlen(name);
        if (ln > 0 && name[ln - 1] == '\r') name[ln - 1] = '\0';

        char* ip = NULL;
        ip = read_until(fd, ' ');
        size_t li = strlen(ip);
        if (li > 0 && ip[li - 1] == '\r') ip[li - 1] = '\0';

        char* port;
        port = read_until(fd, '\n');
        size_t lp = strlen(port);
        if (lp > 0 && port[lp - 1] == '\r') port[lp - 1] = '\0';

        if (i == 0) {
            realm.routes = malloc(sizeof(Route) * 1);
        } else {
            realm.routes = realloc(realm.routes, sizeof(Route) * (i + 1));
        }

        realm.routes[i].name = malloc(sizeof(char) * ((strlen(name)) + 1));
        strcpy(realm.routes[i].name, name);
        free(name);

        realm.routes[i].ip = malloc(sizeof(char) * ((strlen(ip)) + 1));
        strcpy(realm.routes[i].ip, ip);

        realm.routes[i].port = atoi(port);
        free(port);

        realm.routes[i].alliance = 0;
        realm.routes[i].activo = 0;
        realm.routes[i].list = 0;
        realm.routes[i].products = NULL;
        realm.routes[i].total_products = 0;
        realm.routes[i].trade = NULL;
        realm.routes[i].trade_status = 0;
        realm.routes[i].tradeList = NULL;
        realm.routes[i].total_trade = 0;
        realm.routes[i].incoming_fd = -1;
        realm.routes[i].incoming_file_size = 0;
        realm.routes[i].current_received = 0;
        realm.routes[i].incoming_filename = NULL;
        realm.routes[i].expected_md5[0] = '\0';

        if(ip[0] == '*' && ip[2] == '*'){
            realm.routes[i].connected = 0;
        } else {
            realm.routes[i].connected = 1;
        }
        free(ip);

        realm.num_routes++;
        i++;
    }

    return realm;
}

int read_inventory(char* filename, int* totalProducts, Product** products){
    char* path = checkPath(filename);
    char* cadena = NULL;
    int len = 0;
    *totalProducts = 0;
    *products = NULL;
    int fd = open(path, O_RDONLY);

    if(fd < 0){
        len = asprintf(&cadena, "Could not open stock file: %s\n", path);
        write(1, cadena, len);
        free(cadena);
        free(path);

        write(1, "Input files could not be processed (see messages above)\n", strlen("Input files could not be processed (see messages above)\n"));
        return 0;
    }

    while(1){
        if(*totalProducts == 0){
            *products = malloc(sizeof(Product));
        }else{
            Product* tmp = realloc(*products, sizeof(Product) * (*totalProducts + 1));
            if(tmp == NULL) {
                close(fd);
                free_inventory(products);
                return 0;
            }
            *products = tmp;
        }

        int aux = read(fd, &(*products)[*totalProducts], sizeof(Product));
        
        if(aux == 0){
            break;  
        }

        (*totalProducts)++;
    }

    close(fd);
    free(path);
    return 1;
}

void free_inventory(Product** products){
    if(products && *products) {
        free(*products);
        *products = NULL;
    }
}

int read_realm (char* filename, Realm* realm) {
    
    char* path = checkPath(filename);
    char* cadena = NULL;
    int len = 0;
    int fd = open(path, O_RDONLY);

    if(fd < 0){
        len = asprintf(&cadena, "Could not open config file: %s", path);
        write(1, cadena, len);
        free(cadena);
        free(path);

        write(1, "Input files could not be processed (see messages above)\n", strlen("Input files could not be processed (see messages above)\n"));
        return 0;
    }

    realm->num_routes = 0;
    realm->routes = NULL;

    char* name = NULL;
    name = read_until(fd, '\n');
    size_t ln = strlen(name);
    if (ln > 0 && name[ln - 1] == '\r') name[ln - 1] = '\0';
    realm->name = malloc(sizeof(char) * ((strlen(name)) + 1));
    strcpy(realm->name, name);
    free(name);

    char* route = NULL;
    route = read_until(fd, '\n');
    size_t lr = strlen(route);
    if (lr > 0 && route[lr - 1] == '\r') route[lr - 1] = '\0';
    realm->route = malloc(sizeof(char) * ((strlen(route) + 1)));
    strcpy(realm->route, route);
    free(route);

    char* envoy = NULL;
    envoy = read_until(fd, '\n');
    realm->num_envoys = atoi(envoy);
    free(envoy);

    if (realm->num_envoys > 0) {
        realm->envoys = malloc(sizeof(Envoy) * realm->num_envoys);
        for (int i = 0; i < realm->num_envoys; i++) {
            realm->envoys[i].type = ENVOY_FREE;
            realm->envoys[i].pid = -1;
            realm->envoys[i].fd_write = -1;
            realm->envoys[i].fd_read = -1;
            realm->envoys[i].state = 0;
            realm->envoys[i].target_realm = malloc(64);
            realm->envoys[i].target_realm[0] = '\0';
            realm->envoys[i].filename = malloc(128);
            realm->envoys[i].filename[0] = '\0';
            realm->envoys[i].current_mission = malloc(128);
            strcpy(realm->envoys[i].current_mission, "FREE");
        }
    } else {
        realm->envoys = NULL;
    }

    char* ip = NULL;
    ip = read_until(fd, '\n');
    size_t li = strlen(ip);
    if (li > 0 && ip[li - 1] == '\r') ip[li - 1] = '\0';
    realm->ip = malloc(sizeof(char) * ((strlen(ip)) + 1));
    strcpy(realm->ip, ip);
    free(ip);
    
    char* port = NULL;
    port = read_until(fd, '\n');
    realm->port = atoi(port);
    free(port);

    char* aux = NULL;
    aux = read_until(fd, '\n');
    free(aux);

    *realm = read_routes(fd, *realm);

    close(fd);
    free(path);

    ENVOY_setup_envoys(realm);

    crearDirectory(realm->route);

    return 1;
}

void free_realm (Realm realm) {
    free(realm.name);
    free(realm.route);
    free(realm.ip);
    for(int i = 0; i < realm.num_routes; i++){
        free(realm.routes[i].name);
        free(realm.routes[i].ip);
        if(realm.routes[i].products != NULL){
            free_inventory(&realm.routes[i].products);
        }
        if(realm.routes[i].trade != NULL){
            free(realm.routes[i].trade);
        }
        if(realm.routes[i].tradeList != NULL){
            for(int j = 0; j < realm.routes[i].total_trade; j++){
                free(realm.routes[i].tradeList[j].name);
            }
            free(realm.routes[i].tradeList);
        }
    }

    for (int i = 0; i < realm.num_routes; i++) {
        if(realm.routes[i].incoming_fd > 2){
            close(realm.routes[i].incoming_fd);
        }
        if(realm.routes[i].incoming_filename != NULL){
            free(realm.routes[i].incoming_filename);
        }
    }
    
    if(realm.envoys != NULL){
        for(int i = 0; i < realm.num_envoys; i++){
            if(realm.envoys[i].target_realm != NULL){
                free(realm.envoys[i].target_realm);
            }
            if(realm.envoys[i].filename != NULL){
                free(realm.envoys[i].filename);
            }
            if(realm.envoys[i].current_mission != NULL){
                free(realm.envoys[i].current_mission);
            }
        }
        free(realm.envoys);
    }
    free(realm.routes);
}