#include "ui.h"
#include "network.h"
#include "sysinfo.h"
#include <psp2/kernel/processmgr.h>
#include <psp2/ctrl.h>
#include <stdio.h>
#include <stdlib.h>

// Configuracion por defecto - IP DE TU PC EN LA RED LAN
#define DEFAULT_SERVER_IP "192.168.1.103"
#define DEFAULT_SERVER_PORT 8080

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    // Configurar IP del servidor backend
    network_set_config(DEFAULT_SERVER_IP, DEFAULT_SERVER_PORT);

    // Inicializar UI
    ui_context_t ui;
    int ret = ui_init(&ui, DEFAULT_SERVER_IP, DEFAULT_SERVER_PORT);
    if (ret < 0) {
        // Si falla la UI, intentar mostrar error basico
        printf("Failed to initialize UI: %d\n", ret);
        sceKernelExitProcess(1);
        return 1;
    }

    // Bucle principal
    ui_run(&ui);

    // Limpieza
    ui_cleanup(&ui);

    sceKernelExitProcess(0);
    return 0;
}