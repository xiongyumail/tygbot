#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "cJSON.h"

#define TG_MAX_JSON 16384
#define TG_MAX_DOORS 16
#define TG_DETAIL 192
#define TG_EVENT_SIZE 384
#define TG_EVENT_COUNT 8 /* SSE push queue, not a history; a reconnect also gets a snapshot. */
#define TG_LOGGED_OUT "账号未登录"

typedef struct {
    char code[128], number[16], name[96], id[64], group[96];
} tg_door;
typedef struct {
    char token[256], mobile[12], household[128], organization[128], area[96];
} tg_room;
typedef struct {
    /* Wi-Fi is owned by ESPHome. Keep these bytes reserved so persisted sessions stay readable. */
    unsigned char reserved[98];
    char host[64];
    char organization[128], household[128], door_code[128], door_number[16];
    unsigned char salt[16], password_hash[32], cookie_key[32];
    bool password_set;
    char user_token[256], device_id[37];
} tg_config;

/* Talkback (door-station call) account; persisted under its own NVS key. */
typedef struct {
    char account[12], password_md5[33];
} tg_talk_auth;
typedef struct {
    char account[64], password[64], domain[64], proxy[64];
    int port;
} tg_sip_config;
/* SIP config cached in NVS, bound to the account that fetched it; avoids a TLS fetch on every boot. */
typedef struct {
    char owner[12];
    tg_sip_config sip;
} tg_sip_cache;
/* Door-station call status shown in HA and the web page. */
typedef struct {
    bool registered, ringing;
    char caller[64], detail[TG_DETAIL], ended_by[16];
    /* Monotonic per boot and retained after the call ends, so a fast call is still observable. */
    uint32_t sequence;
    uint32_t generation;
    uint32_t stack_min_free;
    uint32_t register_timeouts;
    int expires; /* last granted registration period, s */
} tg_call_state;
/* Selected authorization context. Identifiers stay internal; labels are used by the UI and HA. */
typedef struct {
    bool door_selected, caller_unique;
    /* door_name holds "group · name" whole (95 + 5 + 95 bytes): a cut could split a UTF-8 character. */
    char household_name[96], door_name[200], door_code[128];
} tg_target_state;
/* Offline door password fetched from the cloud; kept in RAM only. */
typedef struct {
    char password[24], start_time[24], end_time[24], at[24], door[96];
    int64_t ts, expires_at;
} tg_open_pass;

const char *tg_string(const cJSON *value, const char *key);
cJSON *tg_parse_json(const char *text);
bool tg_is_code(const cJSON *value, const char *key, const char *code);
bool tg_copy(char *dest, size_t capacity, const char *value);
/* Copy clean UTF-8 text truncated on a code-point boundary. */
bool tg_utf8_copy(char *dest, size_t capacity, const char *value);
/* Convert a raw caller identifier to the selected door label, or "未知门禁". */
bool tg_call_source(const tg_target_state *target, const char *caller, char *source, size_t capacity);
bool tg_on_captive_interface(bool active, const char *local_ip, const char *ap_ip);
bool tg_url_allowed(const char *url, bool image, bool ws);
bool tg_phone_valid(const char *value);
bool tg_code_valid(const char *value, bool allow_empty);
bool tg_uums_ok(const cJSON *value, const char *code);
bool tg_cps_ok(const cJSON *value);
bool tg_open_ok(const cJSON *value);
void tg_open_detail(const cJSON *value, char *detail, size_t capacity);
bool tg_parse_open_password(const cJSON *value, tg_open_pass *out, char *detail, size_t capacity);
void tg_open_pass_display(const char *password, char *out, size_t capacity);
bool tg_parse_shanghai_time(const char *text, int64_t *out);
bool tg_open_pass_expired(const tg_open_pass *pass, int64_t now);
bool tg_select_room(const cJSON *value, const tg_config *config, tg_room *room, char *detail);
bool tg_parse_doors(const cJSON *value, tg_door *doors, size_t *count, char *detail);
bool tg_select_door(const tg_config *config, const tg_door *doors, size_t count, size_t *index);
/* Caller identifiers are safe for automation only for one household and one matching door code. */
bool tg_caller_target_unique(size_t household_count, const tg_door *doors, size_t count, size_t selected);
/* The door WSS stays open; a households query re-verifies login (and renews the door token) this often. */
#define TG_LOGIN_CHECK_US (6LL * 3600 * 1000000)
/* PINGs go out every 15 s; no frame for this long means the connection is not trusted for an open. */
#define TG_WS_FRESH_US 25000000LL
/* Free heap a background TLS handshake needs, so it never starves Wi-Fi, BLE or the API. */
#define TG_TLS_HEAP_MIN 49152
#define TG_TLS_BLOCK_MIN 24576
typedef enum { TG_DOOR_KEEP, TG_DOOR_RECONNECT, TG_DOOR_VERIFY } tg_door_step;
tg_door_step tg_door_next_step(bool target, bool live, int64_t since_verified_us);

void tg_md5_hex(const char *text, char out[33]);
/* Login replies carry the account password Base64-encoded; only its MD5 is kept. */
bool tg_talk_password(const char *encoded, char out[33]);
/* Text of the first <tag>…</tag>, with the five XML entities decoded. */
bool tg_xml_text(const char *xml, const char *tag, char *out, size_t capacity);
bool tg_talk_config(const char *xml, int default_port, tg_sip_config *out, char *detail);

/* Minimal SIP message helpers (RFC 3261), enough for REGISTER and ringing. */
int tg_sip_status(const char *message);
bool tg_sip_method(const char *message, char *out, size_t capacity);
bool tg_sip_header(const char *message, const char *name, char *out, size_t capacity);
/* Every `name` header as "name: value\r\n" lines, e.g. all Via headers for a response. */
bool tg_sip_headers(const char *message, const char *name, char *out, size_t capacity);
bool tg_sip_param(const char *value, const char *name, char *out, size_t capacity);
bool tg_sip_user(const char *value, char *out, size_t capacity);
/* Registration lifetime granted in a 200 OK: the `contact` binding's ;expires=, else the shortest
 * listed binding, then Expires; else `fallback`. */
int tg_sip_expires(const char *message, const char *contact, int fallback);
void tg_sip_digest(const char *user, const char *realm, const char *password, const char *method, const char *uri,
                   const char *nonce, const char *qop, const char *nc, const char *cnonce, char out[33]);
