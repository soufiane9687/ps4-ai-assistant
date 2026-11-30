#include "sysinfo.h"
#include <psp2/kernel/processmgr.h> // sceKernelGetCpuTemperature
#include <psp2/sysmodule.h>         // sceSysmoduleLoadModuleInternal
#include <sys/statvfs.h>
#include <unistd.h>

static bool g_sysinfo_initialized = false;

int sysinfo_init() {
    if (g_sysinfo_initialized) return 0;

    // Cargar modulo para sceKernelGetCpuTemperature (libSceSysmodule o libkernel)
    // En la mayoria de firmwares esta en libkernel que ya esta cargado
    // Pero por si acaso:
    int ret = sceSysmoduleLoadModuleInternal(SCE_SYSMODULE_INTERNAL_SYSTEM_SERVICE);
    if (ret < 0) {
        LOG("sceSysmoduleLoadModuleInternal(SYSTEM_SERVICE): 0x%08X (non-fatal)", ret);
    }

    g_sysinfo_initialized = true;
    LOG("Sysinfo initialized");
    return 0;
}

int sysinfo_get(sysinfo_t* info) {
    if (!info) return -1;

    // Defaults
    info->cpu_temp_celsius = -1;
    info->total_space = 0;
    info->free_space = 0;
    info->available = false;

    // 1. Leer temperatura CPU
    // sceKernelGetCpuTemperature devuelve 0 en exito, escribe temp en u64*
    // Funcion declarada en psp2/kernel/processmgr.h
    extern int sceKernelGetCpuTemperature(uint64_t* result);
    uint64_t temp_raw = 0;
    int ret = sceKernelGetCpuTemperature(&temp_raw);
    if (ret == 0) {
        info->cpu_temp_celsius = (int)temp_raw;
    } else {
        LOG("sceKernelGetCpuTemperature failed: 0x%08X", ret);
    }

    // 2. Leer espacio en disco (/data es la particion principal de usuario)
    struct statvfs fs;
    if (statvfs("/data", &fs) == 0) {
        info->total_space = (uint64_t)fs.f_blocks * (uint64_t)fs.f_frsize;
        info->free_space = (uint64_t)fs.f_bavail * (uint64_t)fs.f_frsize;
    } else {
        // Fallback: probar /user
        if (statvfs("/user", &fs) == 0) {
            info->total_space = (uint64_t)fs.f_blocks * (uint64_t)fs.f_frsize;
            info->free_space = (uint64_t)fs.f_bavail * (uint64_t)fs.f_frsize;
        } else {
            LOG("statvfs failed for /data and /user");
        }
    }

    info->available = true;
    LOG("Sysinfo: temp=%d C, free=%llu, total=%llu",
        info->cpu_temp_celsius, info->free_space, info->total_space);

    return 0;
}

void sysinfo_cleanup() {
    g_sysinfo_initialized = false;
}

void sysinfo_format_temp(char* buf, size_t size, int temp_c) {
    if (temp_c < 0) {
        snprintf(buf, size, "Temp: -- C");
    } else {
        snprintf(buf, size, "Temp: %d C", temp_c);
    }
}

void sysinfo_format_space(char* buf, size_t size, uint64_t free, uint64_t total) {
    const char* units[] = {"B", "KB", "MB", "GB", "TB"};
    double free_d = (double)free;
    double total_d = (double)total;
    int unit = 0;

    while (free_d >= 1024 && unit < 4) {
        free_d /= 1024;
        total_d /= 1024;
        unit++;
    }

    snprintf(buf, size, "Disk: %.1f %s / %.1f %s", free_d, units[unit], total_d, units[unit]);
}