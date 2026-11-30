#include "json.h"
#include <ctype.h>

// Forward declarations
static json_value_t* parse_value(json_parser_t* p);
static json_value_t* parse_object(json_parser_t* p);
static json_value_t* parse_array(json_parser_t* p);
static json_value_t* parse_string(json_parser_t* p);
static json_value_t* parse_number(json_parser_t* p);
static json_value_t* parse_literal(json_parser_t* p, const char* lit, json_type_t type, void* val);
static void skip_whitespace(json_parser_t* p);
static char peek(json_parser_t* p);
static char next(json_parser_t* p);
static bool expect(json_parser_t* p, char c);

// Alloc helpers
static json_value_t* alloc_value(json_type_t type) {
    json_value_t* v = calloc(1, sizeof(json_value_t));
    v->type = type;
    return v;
}

static void ensure_array_capacity(json_value_t* arr, size_t needed) {
    if (arr->array.capacity >= needed) return;
    size_t new_cap = arr->capacity ? arr->capacity * 2 : 4;
    while (new_cap < needed) new_cap *= 2;
    arr->array.items = realloc(arr->array.items, new_cap * sizeof(json_value_t*));
    arr->array.capacity = new_cap;
}

static void ensure_object_capacity(json_value_t* obj, size_t needed) {
    if (obj->object.capacity >= needed) return;
    size_t new_cap = obj->capacity ? obj->capacity * 2 : 4;
    while (new_cap < needed) new_cap *= 2;
    obj->object.keys = realloc(obj->object.keys, new_cap * sizeof(char*));
    obj->object.values = realloc(obj->object.values, new_cap * sizeof(json_value_t*));
    obj->object.capacity = new_cap;
}

// Parser implementation
static void skip_whitespace(json_parser_t* p) {
    while (p->pos < p->len && isspace((unsigned char)p->data[p->pos])) {
        p->pos++;
    }
}

static char peek(json_parser_t* p) {
    if (p->pos >= p->len) return '\0';
    return p->data[p->pos];
}

static char next(json_parser_t* p) {
    if (p->pos >= p->len) return '\0';
    return p->data[p->pos++];
}

static bool expect(json_parser_t* p, char c) {
    skip_whitespace(p);
    if (peek(p) == c) {
        next(p);
        return true;
    }
    return false;
}

static json_value_t* parse_value(json_parser_t* p) {
    skip_whitespace(p);
    char c = peek(p);

    switch (c) {
        case '{': return parse_object(p);
        case '[': return parse_array(p);
        case '"': return parse_string(p);
        case 't': return parse_literal(p, "true", JSON_BOOL, &(bool){true});
        case 'f': return parse_literal(p, "false", JSON_BOOL, &(bool){false});
        case 'n': return parse_literal(p, "null", JSON_NULL, NULL);
        default:
            if (c == '-' || isdigit((unsigned char)c)) {
                return parse_number(p);
            }
            return NULL;
    }
}

static json_value_t* parse_object(json_parser_t* p) {
    next(p); // skip '{'
    json_value_t* obj = alloc_value(JSON_OBJECT);

    skip_whitespace(p);
    if (peek(p) == '}') {
        next(p);
        return obj;
    }

    while (p->pos < p->len) {
        skip_whitespace(p);
        if (peek(p) != '"') {
            json_free(obj);
            return NULL;
        }

        json_value_t* key_val = parse_string(p);
        if (!key_val) {
            json_free(obj);
            return NULL;
        }
        const char* key = key_val->string.data;

        skip_whitespace(p);
        if (!expect(p, ':')) {
            json_free(obj);
            json_free(key_val);
            return NULL;
        }

        json_value_t* val = parse_value(p);
        if (!val) {
            json_free(obj);
            json_free(key_val);
            return NULL;
        }

        ensure_object_capacity(obj, obj->object.count + 1);
        obj->object.keys[obj->object.count] = (char*)key;
        obj->object.values[obj->object.count] = val;
        obj->object.count++;

        skip_whitespace(p);
        if (peek(p) == '}') {
            next(p);
            break;
        }
        if (!expect(p, ',')) {
            json_free(obj);
            return NULL;
        }
    }

    // key_val fue creado con alloc_value, necesitamos liberar solo el struct, no el string
    // El string ya se movio a obj->object.keys
    return obj;
}

static json_value_t* parse_array(json_parser_t* p) {
    next(p); // skip '['
    json_value_t* arr = alloc_value(JSON_ARRAY);

    skip_whitespace(p);
    if (peek(p) == ']') {
        next(p);
        return arr;
    }

    while (p->pos < p->len) {
        json_value_t* val = parse_value(p);
        if (!val) {
            json_free(arr);
            return NULL;
        }

        ensure_array_capacity(arr, arr->array.count + 1);
        arr->array.items[arr->array.count++] = val;

        skip_whitespace(p);
        if (peek(p) == ']') {
            next(p);
            break;
        }
        if (!expect(p, ',')) {
            json_free(arr);
            return NULL;
        }
    }

    return arr;
}

static json_value_t* parse_string(json_parser_t* p) {
    next(p); // skip opening quote
    size_t start = p->pos;

    while (p->pos < p->len) {
        char c = next(p);
        if (c == '"') break;
        if (c == '\\') {
            next(p); // skip escaped char
        }
    }

    size_t len = p->pos - start - 1; // -1 para excluir la comilla final
    json_value_t* str = alloc_value(JSON_STRING);
    str->string.data = malloc(len + 1);
    memcpy(str->string.data, p->data + start, len);
    str->string.data[len] = '\0';
    str->string.len = len;
    return str;
}

static json_value_t* parse_number(json_parser_t* p) {
    size_t start = p->pos;
    bool has_dot = false;

    if (peek(p) == '-') next(p);
    while (p->pos < p->len) {
        char c = peek(p);
        if (isdigit((unsigned char)c)) {
            next(p);
        } else if (c == '.' && !has_dot) {
            has_dot = true;
            next(p);
        } else if (c == 'e' || c == 'E') {
            next(p);
            if (peek(p) == '+' || peek(p) == '-') next(p);
        } else {
            break;
        }
    }

    char* end;
    double num = strtod(p->data + start, &end);
    json_value_t* val = alloc_value(JSON_NUMBER);
    val->number = num;
    return val;
}

static json_value_t* parse_literal(json_parser_t* p, const char* lit, json_type_t type, void* val) {
    size_t len = strlen(lit);
    if (p->pos + len > p->len) return NULL;
    if (strncmp(p->data + p->pos, lit, len) != 0) return NULL;

    p->pos += len;
    json_value_t* v = alloc_value(type);
    if (type == JSON_BOOL) v->boolean = *(bool*)val;
    return v;
}

// Public API
json_value_t* json_parse(const char* data, size_t len) {
    json_parser_t p = { .data = data, .len = len, .pos = 0 };
    json_value_t* result = parse_value(&p);
    skip_whitespace(&p);
    if (p.pos != p.len) {
        json_free(result);
        return NULL;
    }
    return result;
}

json_value_t* json_parse_str(const char* str) {
    return json_parse(str, strlen(str));
}

void json_free(json_value_t* value) {
    if (!value) return;

    switch (value->type) {
        case JSON_STRING:
            free(value->string.data);
            break;
        case JSON_ARRAY:
            for (size_t i = 0; i < value->array.count; i++) {
                json_free(value->array.items[i]);
            }
            free(value->array.items);
            break;
        case JSON_OBJECT:
            for (size_t i = 0; i < value->object.count; i++) {
                free(value->object.keys[i]);
                json_free(value->object.values[i]);
            }
            free(value->object.keys);
            free(value->object.values);
            break;
        default:
            break;
    }
    free(value);
}

// Accessors
json_value_t* json_object_get(json_value_t* obj, const char* key) {
    if (!obj || obj->type != JSON_OBJECT || !key) return NULL;
    for (size_t i = 0; i < obj->object.count; i++) {
        if (strcmp(obj->object.keys[i], key) == 0) {
            return obj->object.values[i];
        }
    }
    return NULL;
}

json_value_t* json_array_get(json_value_t* arr, size_t index) {
    if (!arr || arr->type != JSON_ARRAY || index >= arr->array.count) return NULL;
    return arr->array.items[index];
}

const char* json_string_value(json_value_t* val) {
    if (!val || val->type != JSON_STRING) return NULL;
    return val->string.data;
}

double json_number_value(json_value_t* val) {
    if (!val || val->type != JSON_NUMBER) return 0;
    return val->number;
}

bool json_bool_value(json_value_t* val) {
    if (!val || val->type != JSON_BOOL) return false;
    return val->boolean;
}

size_t json_array_len(json_value_t* arr) {
    if (!arr || arr->type != JSON_ARRAY) return 0;
    return arr->array.count;
}

size_t json_object_len(json_value_t* obj) {
    if (!obj || obj->type != JSON_OBJECT) return 0;
    return obj->object.count;
}

const char* json_object_key(json_value_t* obj, size_t index) {
    if (!obj || obj->type != JSON_OBJECT || index >= obj->object.count) return NULL;
    return obj->object.keys[index];
}

// Stringify (simplified)
static void stringify_value(json_value_t* v, char** out, size_t* out_len, size_t* out_cap) {
    auto append = [out, out_len, out_cap](const char* s, size_t len) {
        while (*out_len + len >= *out_cap) {
            *out_cap = *out_cap ? *out_cap * 2 : 256;
            *out = realloc(*out, *out_cap);
        }
        memcpy(*out + *out_len, s, len);
        *out_len += len;
        (*out)[*out_len] = '\0';
    };

    auto append_str = [&](const char* s) { append(s, strlen(s)); };
    auto append_fmt = [&](const char* fmt, ...) {
        va_list args;
        va_start(args, fmt);
        char buf[256];
        int len = vsnprintf(buf, sizeof(buf), fmt, args);
        va_end(args);
        if (len > 0) append(buf, len);
    };

    switch (v->type) {
        case JSON_NULL:
            append_str("null");
            break;
        case JSON_BOOL:
            append_str(v->boolean ? "true" : "false");
            break;
        case JSON_NUMBER:
            append_fmt("%.10g", v->number);
            break;
        case JSON_STRING:
            append_fmt("\"%s\"", v->string.data);
            break;
        case JSON_ARRAY:
            append_str("[");
            for (size_t i = 0; i < v->array.count; i++) {
                if (i > 0) append_str(",");
                stringify_value(v->array.items[i], out, out_len, out_cap);
            }
            append_str("]");
            break;
        case JSON_OBJECT:
            append_str("{");
            for (size_t i = 0; i < v->object.count; i++) {
                if (i > 0) append_str(",");
                append_fmt("\"%s\":", v->object.keys[i]);
                stringify_value(v->object.values[i], out, out_len, out_cap);
            }
            append_str("}");
            break;
    }
}

char* json_stringify(json_value_t* value) {
    char* out = NULL;
    size_t out_len = 0, out_cap = 0;
    stringify_value(value, &out, &out_len, &out_cap);
    return out;
}

// Constructors
json_value_t* json_create_string(const char* str) {
    json_value_t* v = alloc_value(JSON_STRING);
    v->string.len = strlen(str);
    v->string.data = malloc(v->string.len + 1);
    strcpy(v->string.data, str);
    return v;
}

json_value_t* json_create_number(double num) {
    json_value_t* v = alloc_value(JSON_NUMBER);
    v->number = num;
    return v;
}

json_value_t* json_create_bool(bool b) {
    json_value_t* v = alloc_value(JSON_BOOL);
    v->boolean = b;
    return v;
}

json_value_t* json_create_null() {
    return alloc_value(JSON_NULL);
}

json_value_t* json_create_array() {
    return alloc_value(JSON_ARRAY);
}

json_value_t* json_create_object_empty() {
    return alloc_value(JSON_OBJECT);
}

void json_array_push(json_value_t* arr, json_value_t* item) {
    if (!arr || arr->type != JSON_ARRAY || !item) return;
    ensure_array_capacity(arr, arr->array.count + 1);
    arr->array.items[arr->array.count++] = item;
}

void json_object_set(json_value_t* obj, const char* key, json_value_t* value) {
    if (!obj || obj->type != JSON_OBJECT || !key || !value) return;
    // Check if key exists
    for (size_t i = 0; i < obj->object.count; i++) {
        if (strcmp(obj->object.keys[i], key) == 0) {
            json_free(obj->object.values[i]);
            obj->object.values[i] = value;
            return;
        }
    }
    // New key
    ensure_object_capacity(obj, obj->object.count + 1);
    obj->object.keys[obj->object.count] = strdup(key);
    obj->object.values[obj->object.count] = value;
    obj->object.count++;
}

// Helpers for chat protocol
char* json_create_chat_request(const char* message) {
    json_value_t* root = json_create_object_empty();
    json_object_set(root, "message", json_create_string(message));
    char* result = json_stringify(root);
    json_free(root);
    return result;
}

const char* json_extract_chat_response(const char* response_json) {
    json_value_t* root = json_parse_str(response_json);
    if (!root) return NULL;

    json_value_t* resp = json_object_get(root, "response");
    const char* result = json_string_value(resp);

    json_free(root);
    return result;
}