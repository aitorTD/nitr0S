#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
typedef void *esp_http_client_handle_t;
typedef enum { HTTP_METHOD_GET=0, HTTP_METHOD_POST=1 } esp_http_client_method_t;
typedef enum { HTTP_EVENT_ERROR=0, HTTP_EVENT_ON_CONNECTED, HTTP_EVENT_HEADERS_SENT,
               HTTP_EVENT_ON_HEADER, HTTP_EVENT_ON_DATA, HTTP_EVENT_ON_FINISH,
               HTTP_EVENT_DISCONNECTED } esp_http_client_event_id_t;
typedef struct {
    esp_http_client_event_id_t event_id;
    esp_http_client_handle_t client;
    void *data;
    int data_len;
    void *user_data;
    char *header_key;
    char *header_value;
} esp_http_client_event_t;
typedef struct { const char *url; int method, timeout_ms; int buffer_size; bool save_client_session; int disable_auto_redirect;
                 const char *cert_pem;
                 esp_err_t (*event_handler)(esp_http_client_event_t *evt);
                 esp_err_t (*crt_bundle_attach)(void *conf); } esp_http_client_config_t;
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t*);
esp_err_t esp_http_client_set_url(esp_http_client_handle_t, const char*);
esp_err_t esp_http_client_set_method(esp_http_client_handle_t, esp_http_client_method_t);
esp_err_t esp_http_client_delete_header(esp_http_client_handle_t, const char*);
bool esp_http_client_is_persistent_connection(esp_http_client_handle_t);
int esp_http_client_get_socket(esp_http_client_handle_t);
esp_err_t esp_http_client_cleanup(esp_http_client_handle_t);
esp_err_t esp_http_client_set_header(esp_http_client_handle_t, const char*, const char*);
esp_err_t esp_http_client_set_post_field(esp_http_client_handle_t, const char*, int);
esp_err_t esp_http_client_open(esp_http_client_handle_t, int);
int esp_http_client_write(esp_http_client_handle_t, const char*, int);
int64_t esp_http_client_fetch_headers(esp_http_client_handle_t);
int esp_http_client_get_status_code(esp_http_client_handle_t);
int esp_http_client_read_response(esp_http_client_handle_t, char*, int);
esp_err_t esp_http_client_close(esp_http_client_handle_t);
esp_err_t esp_http_client_get_header(esp_http_client_handle_t, const char*, char**);
bool esp_http_client_is_complete_data_received(esp_http_client_handle_t c);
int64_t esp_http_client_get_content_length(esp_http_client_handle_t c);
