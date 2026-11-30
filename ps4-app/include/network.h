#ifndef NETWORK_H
#define NETWORK_H

#include "common.h"
#include "json.h"

typedef struct {
    char server_ip[16];
    int server_port;
    int timeout_ms;
} network_config_t;

typedef struct {
    int sock;
    bool connected;
} network_client_t;

// Inicializa el subsistema de red (carga modulos)
int network_init();

// Limpia el subsistema de red
void network_cleanup();

// Crea cliente y conecta al servidor
int network_connect(network_client_t* client, const char* ip, int port, int timeout_ms);

// Envia peticion HTTP POST y recibe respuesta
// response_buf debe tener al menos response_buf_size bytes
// Devuelve longitud de respuesta o -1 en error
int network_http_post(network_client_t* client,
                      const char* path,
                      const char* json_body,
                      char* response_buf,
                      size_t response_buf_size);

// Cierra conexion
void network_disconnect(network_client_t* client);

// Helper de alto nivel para chat
// Devuelve 0 en exito, -1 en error. response_json sera puntero a buffer interno (no liberar)
int network_send_chat(const network_config_t* config,
                      const char* message,
                      char** response_json);

// Configuración global de red (definida en ui.c)
extern network_config_t g_net_config;

// Establece configuración del servidor
void network_set_config(const char* ip, int port);

#endif // NETWORK_H