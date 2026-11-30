#include "ui.h"
#include "network.h"
#include "sysinfo.h"
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <pthread.h>
#include <stdarg.h>

// Colores RGBA
#define RGBA(r,g,b,a) (((r)<<24)|((g)<<16)|((b)<<8)|(a))
#define RGBA_R(c) ((c)>>24)
#define RGBA_G(c) (((c)>>16)&0xFF)
#define RGBA_B(c) (((c)>>8)&0xFF)
#define RGBA_A(c) ((c)&0xFF)

// Estado global para callbacks
static ui_context_t* g_ui = NULL;

// Dimensiones UI
#define STATUS_BAR_H 40
#define CHAT_AREA_Y 0
#define CHAT_AREA_H (UI_SCREEN_H - STATUS_BAR_H - 300) // 300 = teclado alto
#define KEYBOARD_Y (UI_SCREEN_H - 300)
#define KEYBOARD_H 300
#define MSG_PADDING 16
#define MSG_MAX_W (UI_SCREEN_W - 100)
#define BUBBLE_RADIUS 16

// Forward declarations
static void ui_render_background(ui_context_t* ui);
static void ui_render_status_bar(ui_context_t* ui);
static void ui_render_chat(ui_context_t* ui);
static void ui_render_keyboard(ui_context_t* ui);
static void ui_render_text_wrapped(void* renderer, void* font, const char* text,
                                    int x, int y, int max_w, uint32_t color);
static int ui_text_width(void* font, const char* text);
static void ui_draw_rounded_rect(void* renderer, int x, int y, int w, int h, int r, uint32_t color);
static void ui_draw_rect(void* renderer, int x, int y, int w, int h, uint32_t color);
static void ui_set_draw_color(void* renderer, uint32_t color);

// Configuración de red global (definida en network.c)
extern network_config_t g_net_config;

// Thread para peticiones de red
typedef struct {
    char message[UI_MAX_MSG_LEN];
    char response[UI_MAX_MSG_LEN];
    bool pending;
    bool done;
    int error;
} network_job_t;

static network_job_t g_net_job = {0};
static pthread_t g_net_thread;

static void* network_thread_func(void* arg) {
    network_job_t* job = (network_job_t*)arg;

    char* response_json = NULL;
    int ret = network_send_chat(&g_net_config, job->message, &response_json);
    if (ret == 0 && response_json) {
        const char* resp = json_extract_chat_response(response_json);
        if (resp) {
            strncpy(job->response, resp, UI_MAX_MSG_LEN - 1);
            job->response[UI_MAX_MSG_LEN - 1] = '\0';
        } else {
            job->error = -2; // JSON parse error
        }
    } else {
        job->error = ret;
    }
    job->done = true;
    job->pending = false;
    return NULL;
}

static void ui_on_keyboard_submit(const char* text) {
    if (!g_ui || !text || !*text) return;

    // Agregar mensaje del usuario
    ui_add_message(g_ui, text, true);

    // Iniciar petición de red en hilo separado
    if (!g_net_job.pending) {
        strncpy(g_net_job.message, text, UI_MAX_MSG_LEN - 1);
        g_net_job.message[UI_MAX_MSG_LEN - 1] = '\0';
        g_net_job.pending = true;
        g_net_job.done = false;
        g_net_job.error = 0;
        g_net_job.response[0] = '\0';
        pthread_create(&g_net_thread, NULL, network_thread_func, &g_net_job);
    }

    // Limpiar teclado
    keyboard_clear(&g_ui->keyboard);
}

static void ui_on_keyboard_cancel() {
    // Opcional: limpiar texto o cancelar
    if (g_ui) {
        keyboard_clear(&g_ui->keyboard);
    }
}

int ui_init(ui_context_t* ui) {
    if (!ui) return -1;
    memset(ui, 0, sizeof(ui_context_t));
    g_ui = ui;

    // Colores por defecto (tema oscuro)
    ui->color_bg = RGBA(0x1E, 0x1E, 0x2E, 0xFF);
    ui->color_user_msg = RGBA(0x3A, 0x7C, 0xBD, 0xFF);  // Azul
    ui->color_ai_msg = RGBA(0x2D, 0x2D, 0x44, 0xFF);    // Gris oscuro
    ui->color_text = RGBA(0xE0, 0xE0, 0xE0, 0xFF);
    ui->color_key_bg = RGBA(0x2D, 0x2D, 0x44, 0xFF);
    ui->color_key_sel = RGBA(0x4A, 0x9E, 0xD9, 0xFF);
    ui->color_key_text = RGBA(0xFF, 0xFF, 0xFF, 0xFF);
    ui->color_status_bar = RGBA(0x16, 0x16, 0x22, 0xFF);

    ui->font_size = 24;
    ui->running = true;
    ui->state = UI_STATE_CHAT;

    // Inicializar SDL2
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) < 0) {
        LOG_ERROR("SDL_Init failed: %s", SDL_GetError());
        return -1;
    }

    // Crear ventana (fullscreen en PS4)
    ui->window = SDL_CreateWindow(
        "PS4 AI Assistant",
        SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
        UI_SCREEN_W, UI_SCREEN_H,
        SDL_WINDOW_FULLSCREEN | SDL_WINDOW_SHOWN
    );
    if (!ui->window) {
        LOG_ERROR("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return -1;
    }

    // Renderer con aceleracion hardware
    ui->renderer = SDL_CreateRenderer(ui->window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ui->renderer) {
        LOG_ERROR("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(ui->window);
        SDL_Quit();
        return -1;
    }

    // Inicializar SDL2_ttf
    if (TTF_Init() < 0) {
        LOG_ERROR("TTF_Init failed: %s", TTF_GetError());
        // No es fatal, podemos renderizar sin TTF (usar texto basico)
    }

    // Cargar fuente (buscar en assets/)
    const char* font_paths[] = {
        "/app/assets/Roboto-Regular.ttf",
        "/app0/assets/Roboto-Regular.ttf",
        "./assets/Roboto-Regular.ttf",
        "assets/Roboto-Regular.ttf",
        NULL
    };
    for (int i = 0; font_paths[i]; i++) {
        ui->font = TTF_OpenFont(font_paths[i], ui->font_size);
        if (ui->font) {
            LOG("Loaded font: %s", font_paths[i]);
            break;
        }
    }
    if (!ui->font) {
        LOG("No TTF font found, using fallback rendering");
    }

    // Inicializar teclado
    keyboard_init(&ui->keyboard, ui_on_keyboard_submit, ui_on_keyboard_cancel);

    // Inicializar sysinfo
    sysinfo_init();
    sysinfo_get(&ui->sysinfo);
    sysinfo_format_temp(ui->temp_str, sizeof(ui->temp_str), ui->sysinfo.cpu_temp_celsius);
    sysinfo_format_space(ui->disk_str, sizeof(ui->disk_str), ui->sysinfo.free_space, ui->sysinfo.total_space);
    ui->sysinfo_update_timer = 0;

    // Inicializar red
    network_init();

    // Configurar IP del servidor (se pasa por parámetro o usa default)
    // g_net_config ya tiene defaults, se puede sobrescribir desde main

    LOG("UI initialized");
    return 0;
}

void ui_cleanup(ui_context_t* ui) {
    if (!ui) return;

    ui->running = false;

    // Esperar hilo de red
    if (g_net_job.pending) {
        pthread_join(g_net_thread, NULL);
    }

    // Cleanup
    if (ui->font) TTF_CloseFont(ui->font);
    TTF_Quit();
    if (ui->renderer) SDL_DestroyRenderer(ui->renderer);
    if (ui->window) SDL_DestroyWindow(ui->window);
    SDL_Quit();

    network_cleanup();
    sysinfo_cleanup();

    LOG("UI cleaned up");
}

void ui_run(ui_context_t* ui) {
    if (!ui) return;

    SceCtrlData pad;
    int64_t last_time = sceKernelGetProcessTimeLow(); // microsegundos

    // Mensaje de bienvenida
    ui_add_message(ui, "Hola! Soy tu asistente IA en PS4. Escribe algo con el teclado virtual (D-pad + X).", false);
    ui_add_message(ui, "R1 = Enviar  |  Circulo = Borrar  |  Triangulo = Simbolos  |  L1 = Mayus  |  Square = Espacio", false);

    while (ui->running) {
        int64_t current_time = sceKernelGetProcessTimeLow();
        int64_t dt_us = current_time - last_time;
        int64_t current_time_ms = current_time / 1000;
        last_time = current_time;

        // Leer mando
        sceCtrlPeekBufferPositive(0, &pad, 1);
        uint32_t buttons_pressed = pad.buttons & ~ui->keyboard.prev_buttons;
        uint32_t buttons_held = pad.buttons;

        // Manejar input
        ui_handle_input(ui, buttons_pressed, buttons_held, current_time_ms);

        // Verificar si termino la peticion de red
        if (g_net_job.done && g_net_job.pending == false) {
            if (g_net_job.error == 0 && g_net_job.response[0]) {
                ui_add_message(ui, g_net_job.response, false);
            } else {
                char err_msg[128];
                snprintf(err_msg, sizeof(err_msg), "Error de conexion (codigo: %d)", g_net_job.error);
                ui_add_message(ui, err_msg, false);
            }
            g_net_job.pending = false;
            g_net_job.done = false;
        }

        // Actualizar sysinfo periodicamente (cada 5 segundos)
        ui->sysinfo_update_timer += dt_us;
        if (ui->sysinfo_update_timer >= 5000000) { // 5 segundos en microsegundos
            sysinfo_get(&ui->sysinfo);
            sysinfo_format_temp(ui->temp_str, sizeof(ui->temp_str), ui->sysinfo.cpu_temp_celsius);
            sysinfo_format_space(ui->disk_str, sizeof(ui->disk_str), ui->sysinfo.free_space, ui->sysinfo.total_space);
            ui->sysinfo_update_timer = 0;
        }

        // Render
        ui_render(ui);

        // Present
        SDL_RenderPresent(ui->renderer);

        // Cap a ~60 FPS (16.6ms)
        int64_t frame_time = (sceKernelGetProcessTimeLow() - current_time) / 1000;
        if (frame_time < 16) {
            sceKernelUsleep((16 - frame_time) * 1000);
        }
    }
}

void ui_handle_input(ui_context_t* ui, uint32_t buttons_pressed, uint32_t buttons_held, int64_t current_time_ms) {
    if (!ui) return;

    // Pasar input al teclado
    keyboard_update(&ui->keyboard, buttons_pressed, buttons_held, current_time_ms);

    // Scroll chat con L2/R2
    if (buttons_pressed & SCE_CTRL_L2) {
        ui->scroll_offset = MAX(0, ui->scroll_offset - 1);
    }
    if (buttons_pressed & SCE_CTRL_R2) {
        ui->scroll_offset = MIN(ui->message_count - 1, ui->scroll_offset + 1);
    }

    // Salir con PS button (no manejable facilmente) o Options largo
    // TODO: detectar PS button hold
}

void ui_add_message(ui_context_t* ui, const char* text, bool is_user) {
    if (!ui || !text) return;

    // Desplazar mensajes si estamos al limite
    if (ui->message_count >= UI_MAX_MESSAGES) {
        // Eliminar el mas antiguo
        for (int i = 1; i < UI_MAX_MESSAGES; i++) {
            ui->messages[i-1] = ui->messages[i];
        }
        ui->message_count--;
    }

    chat_message_t* msg = &ui->messages[ui->message_count++];
    strncpy(msg->text, text, UI_MAX_MSG_LEN - 1);
    msg->text[UI_MAX_MSG_LEN - 1] = '\0';
    msg->is_user = is_user;
    msg->color = is_user ? ui->color_user_msg : ui->color_ai_msg;

    // Auto-scroll al final
    ui->scroll_offset = ui->message_count - 1;
}

void ui_render(ui_context_t* ui) {
    if (!ui || !ui->renderer) return;

    // Fondo
    ui_render_background(ui);

    // Barra de estado
    ui_render_status_bar(ui);

    // Area de chat
    ui_render_chat(ui);

    // Teclado
    ui_render_keyboard(ui);
}

static void ui_render_background(ui_context_t* ui) {
    ui_set_draw_color(ui->renderer, ui->color_bg);
    SDL_Rect rect = {0, 0, UI_SCREEN_W, UI_SCREEN_H};
    SDL_RenderFillRect(ui->renderer, &rect);
}

static void ui_render_status_bar(ui_context_t* ui) {
    int y = 0;
    int h = STATUS_BAR_H;

    // Fondo barra
    ui_set_draw_color(ui->renderer, ui->color_status_bar);
    SDL_Rect bar = {0, y, UI_SCREEN_W, h};
    SDL_RenderFillRect(ui->renderer, &bar);

    // Texto: Titulo + temp + disco
    if (ui->font) {
        char title[128];
        snprintf(title, sizeof(title), "PS4 AI Assistant  |  %s  |  %s", ui->temp_str, ui->disk_str);

        SDL_Color color = {RGBA_R(ui->color_text), RGBA_G(ui->color_text), RGBA_B(ui->color_text), RGBA_A(ui->color_text)};
        SDL_Surface* surf = TTF_RenderText_Blended(ui->font, title, color);
        if (surf) {
            SDL_Texture* tex = SDL_CreateTextureFromSurface(ui->renderer, surf);
            if (tex) {
                SDL_Rect dst = {20, (h - surf->h) / 2, surf->w, surf->h};
                SDL_RenderCopy(ui->renderer, tex, NULL, &dst);
                SDL_DestroyTexture(tex);
            }
            SDL_FreeSurface(surf);
        }
    }

    // Indicador de carga
    if (g_net_job.pending) {
        ui_set_draw_color(ui->renderer, RGBA(0x4A, 0x9E, 0xD9, 0xFF));
        int dots = (sceKernelGetProcessTimeLow() / 300000) % 4;
        for (int i = 0; i <= dots; i++) {
            SDL_Rect dot = {UI_SCREEN_W - 40 + i * 10, (h - 8) / 2, 8, 8};
            SDL_RenderFillRect(ui->renderer, &dot);
        }
    }
}

static void ui_render_chat(ui_context_t* ui) {
    int y = STATUS_BAR_H + 20;
    int start_idx = MAX(0, ui->message_count - 20); // Mostrar ultimos 20

    for (int i = start_idx; i < ui->message_count; i++) {
        chat_message_t* msg = &ui->messages[i];
        bool is_user = msg->is_user;

        // Calcular ancho del texto
        int text_w = 0, text_h = 0;
        if (ui->font) {
            TTF_SizeText(ui->font, msg->text, &text_w, &text_h);
        } else {
            text_w = strlen(msg->text) * 12;
            text_h = ui->font_size;
        }

        int bubble_w = MIN(text_w + 32, MSG_MAX_W);
        int bubble_h = text_h + 24;
        int bubble_x = is_user ? (UI_SCREEN_W - bubble_w - 20) : 20;

        // Burbuja
        ui_set_draw_color(ui->renderer, msg->color);
        ui_draw_rounded_rect(ui->renderer, bubble_x, y, bubble_w, bubble_h, BUBBLE_RADIUS, msg->color);

        // Texto
        if (ui->font) {
            SDL_Color color = {RGBA_R(ui->color_text), RGBA_G(ui->color_text), RGBA_B(ui->color_text), RGBA_A(ui->color_text)};
            SDL_Surface* surf = TTF_RenderText_Blended_Wrapped(ui->font, msg->text, color, bubble_w - 32);
            if (surf) {
                SDL_Texture* tex = SDL_CreateTextureFromSurface(ui->renderer, surf);
                if (tex) {
                    SDL_Rect dst = {bubble_x + 16, y + 12, surf->w, surf->h};
                    SDL_RenderCopy(ui->renderer, tex, NULL, &dst);
                    SDL_DestroyTexture(tex);
                }
                SDL_FreeSurface(surf);
            }
        }

        y += bubble_h + 12;

        // Evitar desbordamiento
        if (y > KEYBOARD_Y - 20) break;
    }
}

static void ui_render_keyboard(ui_context_t* ui) {
    int kb_x = 50;
    int kb_y = KEYBOARD_Y;
    int kb_w = UI_SCREEN_W - 100;
    int kb_h = KEYBOARD_H - 20;

    // Fondo teclado
    ui_set_draw_color(ui->renderer, ui->color_key_bg);
    SDL_Rect kb_bg = {kb_x, kb_y, kb_w, kb_h};
    SDL_RenderFillRect(ui->renderer, &kb_bg);

    // Buffer de texto actual (entrada)
    const char* input_text = keyboard_get_text(&ui->keyboard);
    if (input_text && *input_text) {
        if (ui->font) {
            SDL_Color color = {RGBA_R(ui->color_text), RGBA_G(ui->color_text), RGBA_B(ui->color_text), RGBA_A(ui->color_text)};
            SDL_Surface* surf = TTF_RenderText_Blended(ui->font, input_text, color);
            if (surf) {
                SDL_Texture* tex = SDL_CreateTextureFromSurface(ui->renderer, surf);
                if (tex) {
                    SDL_Rect dst = {kb_x + 16, kb_y + 16, surf->w, surf->h};
                    SDL_RenderCopy(ui->renderer, tex, NULL, &dst);
                    SDL_DestroyTexture(tex);
                }
                SDL_FreeSurface(surf);
            }
        }
    }

    // Renderizar grid de teclas
    int rows = KB_ROWS;
    int key_w = kb_w / KB_COLS;
    int key_h = (kb_h - 60) / rows; // 60 = espacio para buffer de texto

    kb_mode_t mode = ui->keyboard.caps_lock ? KB_MODE_UPPER : (ui->keyboard.shift ? KB_MODE_UPPER : KB_MODE_LOWER);
    static bool symbol_mode = false;
    // Determinar modo actual basado en shift/caps/symbol_mode
    if (symbol_mode) mode = KB_MODE_SYMBOLS;

    for (int row = 0; row < rows; row++) {
        const char* layout = get_layout(mode, row);
        // Contar teclas en esta fila
        int key_count = 0;
        for (int i = 0; layout[i]; i++) if (layout[i] == ' ') key_count++;
        key_count = MAX(key_count, 1);

        int row_y = kb_y + 50 + row * key_h;
        int start_x = kb_x + (kb_w - key_count * key_w) / 2;
        int col = 0;

        for (int i = 0; layout[i]; i++) {
            if (layout[i] == ' ') {
                // Renderizar tecla
                int key_x = start_x + col * key_w;
                bool selected = (row == ui->keyboard.selected_row && col == ui->keyboard.selected_col);

                // Fondo tecla
                ui_set_draw_color(ui->renderer, selected ? ui->color_key_sel : ui->color_key_bg);
                SDL_Rect key_rect = {key_x + 2, row_y + 2, key_w - 4, key_h - 4};
                SDL_RenderFillRect(ui->renderer, &key_rect);

                // Borde
                ui_set_draw_color(ui->renderer, selected ? RGBA(0xFF,0xFF,0xFF,0xFF) : RGBA(0x55,0x55,0x77,0xFF));
                SDL_Rect key_border = {key_x + 2, row_y + 2, key_w - 4, key_h - 4};
                SDL_RenderDrawRect(ui->renderer, &key_border);

                // Texto de la tecla (solo el caracter correspondiente)
                char key_label[8] = {0};
                char c = get_key_char(mode, row, col, ui->keyboard.shift);
                if (c == 0) {
                    // Tecla de accion - usar etiqueta
                    if (row == 3) {
                        switch (col) {
                            case 0: strcpy(key_label, "SHIFT"); break;
                            case 1: strcpy(key_label, "SPACE"); break;
                            case 2: strcpy(key_label, symbol_mode ? "ABC" : "SYM"); break;
                            case 3: strcpy(key_label, "ENTER"); break;
                            case 4: strcpy(key_label, "DEL"); break;
                            case 5: strcpy(key_label, "CLR"); break;
                        }
                    }
                } else if (c == '\b') {
                    strcpy(key_label, "<=");
                } else if (c == '\n') {
                    strcpy(key_label, "OK");
                } else if (c == ' ') {
                    strcpy(key_label, "_");
                } else {
                    key_label[0] = c;
                }

                if (ui->font && key_label[0]) {
                    SDL_Color color = {RGBA_R(ui->color_key_text), RGBA_G(ui->color_key_text), RGBA_B(ui->color_key_text), RGBA_A(ui->color_key_text)};
                    SDL_Surface* surf = TTF_RenderText_Blended(ui->font, key_label, color);
                    if (surf) {
                        SDL_Texture* tex = SDL_CreateTextureFromSurface(ui->renderer, surf);
                        if (tex) {
                            int tx = key_x + (key_w - surf->w) / 2;
                            int ty = row_y + (key_h - surf->h) / 2;
                            SDL_Rect dst = {tx, ty, surf->w, surf->h};
                            SDL_RenderCopy(ui->renderer, tex, NULL, &dst);
                            SDL_DestroyTexture(tex);
                        }
                        SDL_FreeSurface(surf);
                    }
                }

                col++;
            }
        }
    }

    // Ayuda en pantalla
    if (ui->font) {
        const char* help = "D-pad: Navegar  |  X: Seleccionar  |  Circulo: Borrar  |  Triangulo: Simbolos  |  L1: Mayus  |  R1: Enviar  |  Square: Espacio  |  Options: Cancelar";
        SDL_Color color = {128, 128, 128, 255};
        SDL_Surface* surf = TTF_RenderText_Blended(ui->font, help, color);
        if (surf) {
            SDL_Texture* tex = SDL_CreateTextureFromSurface(ui->renderer, surf);
            if (tex) {
                SDL_Rect dst = {kb_x + 16, kb_y + kb_h - surf->h - 8, surf->w, surf->h};
                SDL_RenderCopy(ui->renderer, tex, NULL, &dst);
                SDL_DestroyTexture(tex);
            }
            SDL_FreeSurface(surf);
        }
    }
}

// Helpers de renderizado
static void ui_set_draw_color(void* renderer, uint32_t color) {
    SDL_SetRenderDrawColor(renderer,
        RGBA_R(color), RGBA_G(color), RGBA_B(color), RGBA_A(color));
}

static void ui_draw_rect(void* renderer, int x, int y, int w, int h, uint32_t color) {
    ui_set_draw_color(renderer, color);
    SDL_Rect rect = {x, y, w, h};
    SDL_RenderFillRect(renderer, &rect);
}

static void ui_draw_rounded_rect(void* renderer, int x, int y, int w, int h, int r, uint32_t color) {
    ui_set_draw_color(renderer, color);
    // SDL2 no tiene rounded rect nativo, aproximar con rects
    SDL_Rect center = {x + r, y + r, w - 2*r, h - 2*r};
    SDL_Rect top = {x + r, y, w - 2*r, r};
    SDL_Rect bottom = {x + r, y + h - r, w - 2*r, r};
    SDL_Rect left = {x, y + r, r, h - 2*r};
    SDL_Rect right = {x + w - r, y + r, r, h - 2*r};
    SDL_Rect tl = {x, y, r, r};
    SDL_Rect tr = {x + w - r, y, r, r};
    SDL_Rect bl = {x, y + h - r, r, r};
    SDL_Rect br = {x + w - r, y + h - r, r, r};

    SDL_RenderFillRect(renderer, &center);
    SDL_RenderFillRect(renderer, &top);
    SDL_RenderFillRect(renderer, &bottom);
    SDL_RenderFillRect(renderer, &left);
    SDL_RenderFillRect(renderer, &right);
    SDL_RenderFillRect(renderer, &tl);
    SDL_RenderFillRect(renderer, &tr);
    SDL_RenderFillRect(renderer, &bl);
    SDL_RenderFillRect(renderer, &br);
}