#ifndef SYSINFO_H
#define SYSINFO_H

#include "common.h"

typedef struct {
    int cpu_temp_celsius;      // Temperatura CPU en Celsius (-1 si no disponible)
    uint64_t total_space;      // Espacio total en bytes
    uint64_t free_space;       // Espacio libre en bytes
    bool available;            // Si se pudo leer la info
} sysinfo_t;

// Inicializa el subsistema para leer info del sistema
int sysinfo_init();

// Obtiene info actual (temperatura, disco)
int sysinfo_get(sysinfo_t* info);

// Limpieza
void sysinfo_cleanup();

// Formatea temperatura para UI
void sysinfo_format_temp(char* buf, size_t size, int temp_c);

// Formatea espacio para UI (ej: "123 GB / 500 GB")
void sysinfo_format_space(char* buf, size_t size, uint64_t free, uint64_t total);

#endif // SYSINFO_H