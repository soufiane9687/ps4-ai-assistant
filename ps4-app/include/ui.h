#ifndef UI_H
#define UI_H

#include "common.h"
#include "keyboard.h"
#include "sysinfo.h"

#define UI_MAX_MESSAGES 50
#define UI_MAX_MSG_LEN 1024
#define UI_SCREEN_W 1920
#define UI_SCREEN_H 1080

typedef enum {
    UI_STATE_CHAT,
    UI_STATE_SETTINGS,
    UI_STATE_ERROR
} ui_state_t;

typedef struct {
    char text[UI_MAX_MSG_LEN];
    bool is_user;      // true = usuario, false = IA
    uint32_t color;    // RGBA
} chat_message_t;

typedef struct {
    // Ventana/Renderer SDL2
    void* window;
    void* renderer;
    void* font;        // TTF_Font* (SDL2_ttf)
    int font_size;

    // Estado
    ui_state_t state;
    chat_message_t messages[UI_MAX_MESSAGES];
    int message_count;
    int scroll_offset;

    // Teclado virtual
    keyboard_t keyboard;

    // Sysinfo
    sysinfo_t sysinfo;
    char temp_str[64];
    char disk_str[64];
    int sysinfo_update_timer;

    // Colores (RGBA)
    uint32_t color_bg;
    uint32_t color_user_msg;
    uint32_t color_ai_msg;
    uint32_t color_text;
    uint32_t color_key_bg;
    uint32_t color_key_sel;
    uint32_t color_key_text;
    uint32_t color_status_bar;

    // Input
    bool running;
    int64_t last_frame_time;
} ui_context_t;

// Inicializa UI (SDL2, fuentes, etc)
int ui_init(ui_context_t* ui);

// Bucle principal
void ui_run(ui_context_t* ui);

// Limpieza
void ui_cleanup(ui_context_t* ui);

// Agrega mensaje al chat
void ui_add_message(ui_context_t* ui, const char* text, bool is_user);

// Callback cuando se envia mensaje del teclado
void ui_on_keyboard_submit(const char* text);
void ui_on_keyboard_cancel();

// Renderizado
void ui_render(ui_context_t* ui);

// Manejo de input (mando)
void ui_handle_input(ui_context_t* ui, uint32_t buttons_pressed, uint32_t buttons_held, int64_t current_time_ms);

#endif // UI_H