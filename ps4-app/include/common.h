#ifndef COMMON_H
#define COMMON_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

// Tipos basicos
typedef int8_t i8;
typedef int16_t i16;
typedef int32_t i32;
typedef int64_t i64;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef float f32;
typedef double f64;

// Utilidades
#define ARRAY_LEN(arr) (sizeof(arr) / sizeof((arr)[0]))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define CLAMP(x, min, max) (MAX((min), MIN((x), (max))))

// Debug logging (usar debugnet o printf segun disponibilidad)
#ifdef DEBUG
#define LOG(fmt, ...) printf("[PS4-AI] " fmt "\n", ##__VA_ARGS__)
#else
#define LOG(fmt, ...)
#endif

#define LOG_ERROR(fmt, ...) printf("[PS4-AI ERROR] " fmt "\n", ##__VA_ARGS__)

#endif // COMMON_H