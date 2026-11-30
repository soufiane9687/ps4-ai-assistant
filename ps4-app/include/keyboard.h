#ifndef KEYBOARD_H
#define KEYBOARD_H

#include "common.h"

#define KB_MAX_TEXT_LEN 512
#define KB_ROWS 4
#define KB_COLS 12

typedef struct {
    char text[KB_MAX_TEXT_LEN];
    int cursor_pos;

    // Layout del teclado virtual
    int selected_row;
    int selected_col;
    bool shift;
    bool caps_lock;

    // Estado de botones (para detectar edge triggers)
    uint32_t prev_buttons;
    uint64_t last_repeat_time;
    int repeat_delay;
    int repeat_rate;

    // Callbacks
    void (*on_submit)(const char* text);
    void (*on_cancel)();
} keyboard_t;

// Inicializa el teclado
void keyboard_init(keyboard_t* kb, void (*on_submit)(const char*), void (*on_cancel)());

// Actualiza estado (llamar cada frame)
void keyboard_update(keyboard_t* kb, uint32_t buttons_pressed, uint32_t buttons_held, int64_t current_time_ms);

// Renderiza el teclado (SDL2)
void keyboard_render(keyboard_t* kb, void* renderer, int x, int y, int key_w, int key_h);

// Obtiene el texto actual
const char* keyboard_get_text(const keyboard_t* kb);

// Limpia el texto
void keyboard_clear(keyboard_t* kb);

// Layout de teclas
extern const char* KB_LAYOUT_LOWER[KB_ROWS];
extern const char* KB_LAYOUT_UPPER[KB_ROWS];
extern const char* KB_LAYOUT_SYMBOLS[KB_ROWS];

#endif // KEYBOARD_H