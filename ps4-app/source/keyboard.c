#include "keyboard.h"
#include <string.h>
#include <psp2/ctrl.h> // SceCtrlData, botones

// Botones del DualShock 4
#define BTN_UP      SCE_CTRL_UP
#define BTN_DOWN    SCE_CTRL_DOWN
#define BTN_LEFT    SCE_CTRL_LEFT
#define BTN_RIGHT   SCE_CTRL_RIGHT
#define BTN_CROSS   SCE_CTRL_CROSS      // Seleccionar
#define BTN_CIRCLE  SCE_CTRL_CIRCLE     // Borrar / Cancelar
#define BTN_TRIANGLE SCE_CTRL_TRIANGLE  // Shift / Modo simbolos
#define BTN_SQUARE  SCE_CTRL_SQUARE     // Space
#define BTN_L1      SCE_CTRL_L1         // Caps lock
#define BTN_R1      SCE_CTRL_R1         // Enter/Submit
#define BTN_OPTIONS SCE_CTRL_OPTIONS    // Cancelar todo

// Layouts
const char* KB_LAYOUT_LOWER[KB_ROWS] = {
    "q w e r t y u i o p \xC2\xAC",  // \xC2\xAC = ¬ (backspace visual)
    "a s d f g h j k l \xC3\xB1",    // \xC3\xB1 = ñ
    "z x c v b n m , . ? !",
    "SHIFT  SPACE  SYM  ENTER  DEL  CLR"
};

const char* KB_LAYOUT_UPPER[KB_ROWS] = {
    "Q W E R T Y U I O P \xC2\xAC",
    "A S D F G H J K L \xC3\x91",    // \xC3\x91 = Ñ
    "Z X C V B N M , . ? !",
    "SHIFT  SPACE  SYM  ENTER  DEL  CLR"
};

const char* KB_LAYOUT_SYMBOLS[KB_ROWS] = {
    "1 2 3 4 5 6 7 8 9 0 @ #",
    "$ % ^ & * ( ) - _ = + [ ]",
    "{ } | \\ : ; \" ' < > / ~",
    "SHIFT  SPACE  ABC  ENTER  DEL  CLR"
};

// Mapeo de (row, col) -> caracter para cada layout
static const char KB_CHARS_LOWER[KB_ROWS][KB_COLS] = {
    {'q','w','e','r','t','y','u','i','o','p', '\b', 0},
    {'a','s','d','f','g','h','j','k','l','ñ', '\n', 0}, // \n = enter en fila 1 col 10? no, usar mapeo especial
    {'z','x','c','v','b','n','m',',','.','?','!', 0},
    {0, ' ', 0, '\n', '\b', 0} // fila 3: SHIFT, SPACE, SYM, ENTER, DEL, CLR
};

static const char KB_CHARS_UPPER[KB_ROWS][KB_COLS] = {
    {'Q','W','E','R','T','Y','U','I','O','P', '\b', 0},
    {'A','S','D','F','G','H','J','K','L','Ñ', '\n', 0},
    {'Z','X','C','V','B','N','M',',','.','?','!', 0},
    {0, ' ', 0, '\n', '\b', 0}
};

static const char KB_CHARS_SYMBOLS[KB_ROWS][KB_COLS] = {
    {'1','2','3','4','5','6','7','8','9','0','@','#'},
    {'$','%','^','&','*','(',' ','-','_','=','+','['}, // ajustar
    {'{','}','|','\\',':',';','\"',39,'<','>','/','~'}, // 39 = '
    {0, ' ', 0, '\n', '\b', 0}
};

typedef enum {
    KB_MODE_LOWER,
    KB_MODE_UPPER,
    KB_MODE_SYMBOLS
} kb_mode_t;

static const char* get_layout(kb_mode_t mode, int row) {
    switch (mode) {
        case KB_MODE_LOWER: return KB_LAYOUT_LOWER[row];
        case KB_MODE_UPPER: return KB_LAYOUT_UPPER[row];
        case KB_MODE_SYMBOLS: return KB_LAYOUT_SYMBOLS[row];
    }
    return KB_LAYOUT_LOWER[row];
}

static char get_key_char(kb_mode_t mode, int row, int col, bool shift) {
    // Manejo especial para teclas de accion (fila 3)
    if (row == 3) {
        switch (col) {
            case 0: return 0; // SHIFT
            case 1: return ' '; // SPACE
            case 2: return 0; // SYM/ABC
            case 3: return '\n'; // ENTER
            case 4: return '\b'; // DEL
            case 5: return 0; // CLR
        }
    }

    // Fila 1, col 10 = backspace en layout lower/upper
    // Fila 1, col 11 = enter? No, enter esta en fila 3

    switch (mode) {
        case KB_MODE_LOWER:
            return KB_CHARS_LOWER[row][col];
        case KB_MODE_UPPER:
            return KB_CHARS_UPPER[row][col];
        case KB_MODE_SYMBOLS:
            return KB_CHARS_SYMBOLS[row][col];
    }
    return 0;
}

void keyboard_init(keyboard_t* kb, void (*on_submit)(const char*), void (*on_cancel)()) {
    memset(kb, 0, sizeof(keyboard_t));
    kb->on_submit = on_submit;
    kb->on_cancel = on_cancel;
    kb->selected_row = 0;
    kb->selected_col = 0;
    kb->shift = false;
    kb->caps_lock = false;
    kb->prev_buttons = 0;
    kb->repeat_delay = 300;   // ms antes de repetir
    kb->repeat_rate = 50;     // ms entre repeticiones
    kb->last_repeat_time = 0;
}

void keyboard_clear(keyboard_t* kb) {
    kb->text[0] = '\0';
    kb->cursor_pos = 0;
}

const char* keyboard_get_text(const keyboard_t* kb) {
    return kb->text;
}

static void kb_insert_char(keyboard_t* kb, char c) {
    if (c == '\b') { // Backspace
        if (kb->cursor_pos > 0) {
            memmove(&kb->text[kb->cursor_pos - 1], &kb->text[kb->cursor_pos],
                    strlen(&kb->text[kb->cursor_pos]) + 1);
            kb->cursor_pos--;
        }
    } else if (c == '\n') { // Enter/Submit
        if (kb->on_submit) kb->on_submit(kb->text);
    } else if (c >= 32 && c < 127) { // Printable
        if (strlen(kb->text) < KB_MAX_TEXT_LEN - 1) {
            memmove(&kb->text[kb->cursor_pos + 1], &kb->text[kb->cursor_pos],
                    strlen(&kb->text[kb->cursor_pos]) + 1);
            kb->text[kb->cursor_pos] = c;
            kb->cursor_pos++;
        }
    }
    // Shift, Symbols, Clear se manejan aparte
}

static void kb_handle_action(keyboard_t* kb, int row, int col) {
    if (row != 3) return;

    switch (col) {
        case 0: // SHIFT
            kb->shift = !kb->shift;
            break;
        case 2: // SYM/ABC - toggle symbol mode
            // Se maneja en update via modo
            break;
        case 5: // CLR
            keyboard_clear(kb);
            break;
    }
}

void keyboard_update(keyboard_t* kb, uint32_t buttons_pressed, uint32_t buttons_held, int64_t current_time_ms) {
    if (!kb) return;

    kb_mode_t mode = kb->caps_lock ? KB_MODE_UPPER : (kb->shift ? KB_MODE_UPPER : KB_MODE_LOWER);
    // Si estamos en modo simbolos, sobrescribir
    static bool symbol_mode = false;

    // Detectar presiones nuevas (edge trigger)
    uint32_t new_presses = buttons_pressed & ~kb->prev_buttons;

    // Navegacion con D-pad
    if (new_presses & BTN_UP) {
        kb->selected_row = (kb->selected_row - 1 + KB_ROWS) % KB_ROWS;
        // Ajustar columna si la fila nueva tiene menos columnas
        const char* layout = get_layout(mode, kb->selected_row);
        int max_col = 0;
        for (int i = 0; layout[i]; i++) if (layout[i] == ' ') max_col++;
        max_col = (max_col > 0) ? max_col : KB_COLS - 1;
        if (kb->selected_col >= max_col) kb->selected_col = max_col;
    }
    if (new_presses & BTN_DOWN) {
        kb->selected_row = (kb->selected_row + 1) % KB_ROWS;
        const char* layout = get_layout(mode, kb->selected_row);
        int max_col = 0;
        for (int i = 0; layout[i]; i++) if (layout[i] == ' ') max_col++;
        max_col = (max_col > 0) ? max_col : KB_COLS - 1;
        if (kb->selected_col >= max_col) kb->selected_col = max_col;
    }
    if (new_presses & BTN_LEFT) {
        const char* layout = get_layout(mode, kb->selected_row);
        int max_col = 0;
        for (int i = 0; layout[i]; i++) if (layout[i] == ' ') max_col++;
        max_col = (max_col > 0) ? max_col : KB_COLS - 1;
        kb->selected_col = (kb->selected_col - 1 + max_col) % max_col;
    }
    if (new_presses & BTN_RIGHT) {
        const char* layout = get_layout(mode, kb->selected_row);
        int max_col = 0;
        for (int i = 0; layout[i]; i++) if (layout[i] == ' ') max_col++;
        max_col = (max_col > 0) ? max_col : KB_COLS - 1;
        kb->selected_col = (kb->selected_col + 1) % max_col;
    }

    // Botones de accion (cross = seleccionar tecla)
    if (new_presses & BTN_CROSS) {
        char c = get_key_char(mode, kb->selected_row, kb->selected_col, kb->shift);
        if (c) {
            kb_insert_char(kb, c);
            // Auto-lowercase shift despues de una tecla
            if (kb->shift && !kb->caps_lock) kb->shift = false;
        } else {
            kb_handle_action(kb, kb->selected_row, kb->selected_col);
        }
    }

    // Circle = backspace
    if (new_presses & BTN_CIRCLE) {
        kb_insert_char(kb, '\b');
    }

    // Triangle = toggle symbol mode
    if (new_presses & BTN_TRIANGLE) {
        symbol_mode = !symbol_mode;
    }

    // Square = space
    if (new_presses & BTN_SQUARE) {
        kb_insert_char(kb, ' ');
    }

    // L1 = caps lock toggle
    if (new_presses & BTN_L1) {
        kb->caps_lock = !kb->caps_lock;
        kb->shift = kb->caps_lock;
    }

    // R1 = Enter/Submit
    if (new_presses & BTN_R1) {
        kb_insert_char(kb, '\n');
    }

    // Options = Cancel
    if (new_presses & BTN_OPTIONS) {
        if (kb->on_cancel) kb->on_cancel();
    }

    // Repeticion al mantener (para backspace, espacio, etc)
    if (buttons_held & (BTN_CIRCLE | BTN_SQUARE)) {
        if (current_time_ms - kb->last_repeat_time > (kb->last_repeat_time == 0 ? kb->repeat_delay : kb->repeat_rate)) {
            if (buttons_held & BTN_CIRCLE) kb_insert_char(kb, '\b');
            if (buttons_held & BTN_SQUARE) kb_insert_char(kb, ' ');
            kb->last_repeat_time = current_time_ms;
        }
    } else {
        kb->last_repeat_time = 0;
    }

    kb->prev_buttons = buttons_pressed;
}

// Renderizado basico (se completara en ui.c con SDL2)
void keyboard_render(keyboard_t* kb, void* renderer, int x, int y, int key_w, int key_h) {
    // Implementado en ui.c usando SDL2
    // Esta funcion existe para mantener la API limpia
}