#ifndef JSON_H
#define JSON_H

#include "common.h"

typedef enum {
    JSON_NULL,
    JSON_BOOL,
    JSON_NUMBER,
    JSON_STRING,
    JSON_ARRAY,
    JSON_OBJECT
} json_type_t;

typedef struct json_value json_value_t;

struct json_value {
    json_type_t type;
    union {
        bool boolean;
        double number;
        struct {
            char* data;
            size_t len;
        } string;
        struct {
            json_value_t** items;
            size_t count;
            size_t capacity;
        } array;
        struct {
            char** keys;
            json_value_t** values;
            size_t count;
            size_t capacity;
        } object;
    };
};

typedef struct {
    const char* data;
    size_t len;
    size_t pos;
} json_parser_t;

// Parsing
json_value_t* json_parse(const char* data, size_t len);
json_value_t* json_parse_str(const char* str);
void json_free(json_value_t* value);

// Acceso a valores
json_value_t* json_object_get(json_value_t* obj, const char* key);
json_value_t* json_array_get(json_value_t* arr, size_t index);
const char* json_string_value(json_value_t* val);
double json_number_value(json_value_t* val);
bool json_bool_value(json_value_t* val);
size_t json_array_len(json_value_t* arr);
size_t json_object_len(json_value_t* obj);
const char* json_object_key(json_value_t* obj, size_t index);

// Serializacion (para requests)
char* json_stringify(json_value_t* value);
char* json_create_object(const char** keys, json_value_t** values, size_t count);
json_value_t* json_create_string(const char* str);
json_value_t* json_create_number(double num);
json_value_t* json_create_bool(bool b);
json_value_t* json_create_null();
json_value_t* json_create_array();
json_value_t* json_create_object_empty();
void json_array_push(json_value_t* arr, json_value_t* item);
void json_object_set(json_value_t* obj, const char* key, json_value_t* value);

// Helpers para request/response del chat
char* json_create_chat_request(const char* message);
const char* json_extract_chat_response(const char* response_json);

#endif // JSON_H