#include "network.h"
#include <psp2/net/net.h>        // sceNet* - BSD sockets
#include <psp2/net/netctl.h>     // sceNetCtl* - network control
#include <psp2/kernel/modulemgr.h> // sceKernelLoadStartModule
#include <psp2/sysmodule.h>      // sceSysmoduleLoadModuleInternal
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>

#define NET_MODULE "libSceNet.sprx"
#define NETCTL_MODULE "libSceNetCtl.sprx"

static bool g_net_initialized = false;

int network_init() {
    if (g_net_initialized) return 0;

    // Cargar modulos de red
    int ret;

    // Metodo 1: sysmodule (preferido en firmware modernos)
    ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NET);
    if (ret < 0) {
        LOG_ERROR("sceSysmoduleLoadModuleInternal(NET) failed: 0x%08X", ret);
    }

    ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_NETCTL);
    if (ret < 0) {
        LOG_ERROR("sceSysmoduleLoadModuleInternal(NETCTL) failed: 0x%08X", ret);
    }

    // Metodo 2: fallback - carga directa de modulos
    // (Algunos payloads necesitan esto adicionalmente)
    SceUID mod_net = sceKernelLoadStartModule(NET_MODULE, 0, NULL, 0, 0, 0);
    if (mod_net < 0) {
        LOG_ERROR("sceKernelLoadStartModule(%s) failed: 0x%08X", NET_MODULE, mod_net);
    }

    SceUID mod_netctl = sceKernelLoadStartModule(NETCTL_MODULE, 0, NULL, 0, 0, 0);
    if (mod_netctl < 0) {
        LOG_ERROR("sceKernelLoadStartModule(%s) failed: 0x%08X", NETCTL_MODULE, mod_netctl);
    }

    // Inicializar NetCtl
    ret = sceNetCtlInit();
    if (ret < 0) {
        LOG_ERROR("sceNetCtlInit failed: 0x%08X", ret);
        return ret;
    }

    g_net_initialized = true;
    LOG("Network subsystem initialized");
    return 0;
}

void network_cleanup() {
    if (!g_net_initialized) return;

    sceNetCtlTerm();
    g_net_initialized = false;
    LOG("Network subsystem cleaned up");
}

int network_connect(network_client_t* client, const char* ip, int port, int timeout_ms) {
    if (!g_net_initialized) {
        int ret = network_init();
        if (ret < 0) return ret;
    }

    if (!client || !ip) return -1;

    // Crear socket TCP
    int sock = sceNetSocket("ps4-ai-chat", AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        LOG_ERROR("sceNetSocket failed: %d", sock);
        return sock;
    }

    // SO_NOSIGPIPE - necesario en PS4 para evitar SIGPIPE en sockets rotos
    int optval = 1;
    int ret = sceNetSetsockopt(sock, SOL_SOCKET, SO_NOSIGPIPE, &optval, sizeof(optval));
    if (ret < 0) {
        LOG_ERROR("sceNetSetsockopt(SO_NOSIGPIPE) failed: %d", ret);
    }

    // Configurar timeout de conexion (no bloqueante + select)
    // En PS4 usamos fcntl para non-blocking
    int flags = fcntl(sock, F_GETFL, 0);
    if (flags >= 0) {
        fcntl(sock, F_SETFL, flags | O_NONBLOCK);
    }

    struct sockaddr_in server = {0};
    server.sin_len = sizeof(server);
    server.sin_family = AF_INET;
    server.sin_port = sceNetHtons(port);
    server.sin_addr.s_addr = inet_addr(ip);
    // sin_zero se inicializa a 0 por el {0} arriba

    // Conectar (non-blocking)
    ret = sceNetConnect(sock, (struct sockaddr*)&server, sizeof(server));
    if (ret < 0 && ret != SCE_NET_ERROR_EINPROGRESS) {
        LOG_ERROR("sceNetConnect failed: %d", ret);
        sceNetClose(sock);
        return ret;
    }

    // Esperar a que la conexion complete con select()
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    fd_set wset;
    FD_ZERO(&wset);
    FD_SET(sock, &wset);

    ret = sceNetSelect(sock + 1, NULL, &wset, NULL, &tv);
    if (ret <= 0) {
        LOG_ERROR("Connection timeout or select error: %d", ret);
        sceNetClose(sock);
        return ret == 0 ? SCE_NET_ERROR_ETIMEDOUT : ret;
    }

    // Verificar si la conexion tuvo exito (getsockopt SO_ERROR)
    int error = 0;
    socklen_t errlen = sizeof(error);
    ret = sceNetGetsockopt(sock, SOL_SOCKET, SO_ERROR, &error, &errlen);
    if (ret < 0 || error != 0) {
        LOG_ERROR("Connection failed after select: getsockopt=%d, error=%d", ret, error);
        sceNetClose(sock);
        return error ? error : ret;
    }

    // Restaurar a bloqueante para operaciones simples
    if (flags >= 0) {
        fcntl(sock, F_SETFL, flags & ~O_NONBLOCK);
    }

    // Configurar timeout de recv/send
    struct timeval rtv;
    rtv.tv_sec = timeout_ms / 1000;
    rtv.tv_usec = (timeout_ms % 1000) * 1000;
    sceNetSetsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &rtv, sizeof(rtv));
    sceNetSetsockopt(sock, SOL_SOCKET, SO_SNDTIMEO, &rtv, sizeof(rtv));

    client->sock = sock;
    client->connected = true;

    LOG("Connected to %s:%d", ip, port);
    return 0;
}

static int send_all(int sock, const void* buf, size_t len) {
    const char* ptr = (const char*)buf;
    size_t remaining = len;

    while (remaining > 0) {
        int sent = sceNetSend(sock, ptr, remaining, 0);
        if (sent < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                // Esperar un poco y reintentar
                sceKernelUsleep(1000);
                continue;
            }
            return sent;
        }
        ptr += sent;
        remaining -= sent;
    }
    return len;
}

static int recv_all(int sock, char* buf, size_t max_len, int timeout_ms) {
    size_t total = 0;
    struct timeval tv;
    tv.tv_sec = timeout_ms / 1000;
    tv.tv_usec = (timeout_ms % 1000) * 1000;

    while (total < max_len - 1) {
        fd_set rset;
        FD_ZERO(&rset);
        FD_SET(sock, &rset);

        int ret = sceNetSelect(sock + 1, &rset, NULL, NULL, &tv);
        if (ret <= 0) {
            if (ret == 0) {
                if (total > 0) break; // Timeout pero tenemos datos
                return SCE_NET_ERROR_ETIMEDOUT;
            }
            return ret;
        }

        int received = sceNetRecv(sock, buf + total, max_len - 1 - total, 0);
        if (received < 0) {
            if (errno == EINTR) continue;
            if (errno == EAGAIN || errno == EWOULDBLOCK) continue;
            return received;
        }
        if (received == 0) {
            // Conexion cerrada por el servidor
            break;
        }
        total += received;
    }

    buf[total] = '\0';
    return total;
}

int network_http_post(network_client_t* client,
                      const char* path,
                      const char* json_body,
                      char* response_buf,
                      size_t response_buf_size) {
    if (!client || !client->connected || !path || !json_body || !response_buf) {
        return -1;
    }

    // Construir request HTTP
    char request[2048];
    int body_len = strlen(json_body);
    int req_len = snprintf(request, sizeof(request),
        "POST %s HTTP/1.1\r\n"
        "Host: %s\r\n"
        "Content-Type: application/json\r\n"
        "Content-Length: %d\r\n"
        "Connection: close\r\n"
        "\r\n"
        "%s",
        path, "server", body_len, json_body);

    if (req_len >= (int)sizeof(request)) {
        LOG_ERROR("Request too large");
        return -1;
    }

    // Enviar request
    int ret = send_all(client->sock, request, req_len);
    if (ret < 0) {
        LOG_ERROR("send_all failed: %d", ret);
        return ret;
    }

    // Recibir respuesta HTTP completa
    ret = recv_all(client->sock, response_buf, response_buf_size, 30000);
    if (ret < 0) {
        LOG_ERROR("recv_all failed: %d", ret);
        return ret;
    }

    LOG("HTTP response received (%d bytes)", ret);
    return ret;
}

void network_disconnect(network_client_t* client) {
    if (!client || !client->connected) return;

    sceNetClose(client->sock);
    client->sock = -1;
    client->connected = false;
    LOG("Disconnected");
}

int network_send_chat(const network_config_t* config,
                      const char* message,
                      char** response_json) {
    if (!config || !message || !response_json) return -1;

    network_client_t client = {0};
    int ret = network_connect(&client, config->server_ip, config->server_port, config->timeout_ms);
    if (ret < 0) {
        return ret;
    }

    // Crear JSON request
    char* json_req = json_create_chat_request(message);
    if (!json_req) {
        network_disconnect(&client);
        return -1;
    }

    // Buffer para respuesta (HTTP headers + body)
    char response_buf[8192];
    ret = network_http_post(&client, "/chat", json_req, response_buf, sizeof(response_buf));
    free(json_req);

    network_disconnect(&client);

    if (ret < 0) return ret;

    // Extraer solo el body JSON de la respuesta HTTP
    // Buscar \r\n\r\n (fin de headers)
    char* body = strstr(response_buf, "\r\n\r\n");
    if (!body) {
        LOG_ERROR("Invalid HTTP response (no body separator)");
        return -1;
    }
    body += 4; // saltar \r\n\r\n

    // Asignar puntero al body (dentro del buffer local - copiar si necesario)
    *response_json = body;
    return 0;
}

// Configuración global (definida en ui.c, declarada extern en network.h)
network_config_t g_net_config = {
    .server_ip = "192.168.1.100",
    .server_port = 8080,
    .timeout_ms = 30000
};

void network_set_config(const char* ip, int port) {
    if (ip) {
        strncpy(g_net_config.server_ip, ip, sizeof(g_net_config.server_ip) - 1);
        g_net_config.server_ip[sizeof(g_net_config.server_ip) - 1] = '\0';
    }
    if (port > 0) {
        g_net_config.server_port = port;
    }
    LOG("Network config updated: %s:%d", g_net_config.server_ip, g_net_config.server_port);
}