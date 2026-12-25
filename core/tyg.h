#pragma once
#include "core.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "esp_http_server.h"

#define TG_HTTP_PORT 80 /* Served by ESPHome's shared web server. */
#define TG_MAX_BODY 1024

extern tg_config tg_cfg;
extern tg_talk_auth tg_talk;
/* Commit the firmware was built from (tygbot.cpp); empty when unknown. */
extern const char tg_build_commit[];
bool tg_talk_save(void);
extern SemaphoreHandle_t tg_state_lock;
extern SemaphoreHandle_t tg_action_lock;
extern bool tg_http_auth_required;
bool tg_hmac_sha256(const unsigned char *key, size_t key_len, const unsigned char *data, size_t data_len, unsigned char out[32]);
bool tg_password_hash(const char *password, const unsigned char *salt, unsigned char *out);
bool tg_storage_save(void);
bool tg_call_linked_open_get(void);
bool tg_call_linked_open_set(bool enabled);
bool tg_time_ready(void);
void tg_timestamp(char *out, size_t capacity, bool compact);
void tg_login_note(int state, bool relogin);
void tg_event(const char *kind, const cJSON *value);
cJSON *tg_snapshot(void);
void tg_set_busy(bool busy);
/* Door state for the HA entities, read under one lock without building JSON. */
typedef struct {
    bool busy, has_door, has_check;
    /* Increments when an open attempt starts, even if it finishes between HA samples. */
    uint32_t busy_sequence;
    int login; /* -1 unknown, 0 logged out, 1 logged in */
    char door_detail[TG_DETAIL], door_at[24], check_detail[TG_DETAIL];
    char open_password[64];
} tg_door_status;
void tg_door_status_get(tg_door_status *out);
void tg_door_note(bool ok, const char *detail, double seconds, double reply_wait, const char *source);
void tg_pass_note(const tg_open_pass *pass);
void tg_pass_clear(void);
void tg_target_note(const tg_room *room, const tg_door *door, bool door_selected, bool caller_unique);
void tg_target_state_get(tg_target_state *out);

void tg_protocol_init(void);
/* Releases the idle door WSS while holding tg_action_lock so talkback TLS has heap room. */
void tg_door_yield_tls(void);
/* 服务发现只发布地址副本；对讲任务独占认证和 HTTP。地址变化只提前重试，不作废已有配置。 */
void tg_talk_endpoint(const char *url, int port);
/* 拉取 SIP 配置；失败时 *retry_s 给出建议的重试间隔（秒）。 */
bool tg_talk_fetch(tg_sip_config *out, char *detail, int *retry_s);
/* 重新登录或手动刷新：作废缓存并在 SIP 任务重新拉取，不占用门禁 worker。 */
void tg_talk_request(void);
/* SIP 配置的 NVS 缓存（tygbot.cpp 实现）。 */
bool tg_sip_cache_load(tg_sip_cache *out);
bool tg_sip_cache_save(const tg_sip_cache *cache);
void tg_sip_cache_clear(void);
/* SIP client (sip.c): registration and incoming-call notification, on its own task/socket. */
void tg_sip_init(void);
void tg_sip_state(tg_call_state *out);
/* True only while this exact INVITE generation and caller are still ringing. */
bool tg_sip_call_matches(uint32_t generation, const char *caller);
/* Asynchronously decline this exact ringing INVITE. A stale generation is ignored. */
bool tg_sip_decline(uint32_t generation);
/* 服务发现等前置条件变化时提前重试拉取，不作废配置。 */
void tg_sip_kick(void);
bool tg_refresh(bool force, char *detail);
/* Periodic door check; *network tells whether it used the network beyond the kept connection. */
bool tg_door_check(char *detail, bool *network);
void tg_door_diagnostics(cJSON *v);
bool tg_open(bool dry, char *detail, double *reply_wait);
/* Automatic opening is allowed only when the INVITE user equals the selected door code. */
bool tg_open_call(const char *caller, uint32_t generation, char *detail, double *reply_wait);
/* Fetch a short-lived offline keypad password for the selected door. */
bool tg_open_password(tg_open_pass *out, char *detail);
bool tg_login_send(const char *phone, char **captcha, char *detail);
bool tg_login_captcha(const char *code, bool *sent, char **captcha, char *detail);
bool tg_login_sms(const char *code, bool *linked, char *detail);
cJSON *tg_households(char *detail, bool *cached);
cJSON *tg_doors(const char *organization, const char *household, char *detail, bool *cached);
cJSON *tg_target_config(void);
bool tg_target_set(const char *organization, const char *household, const char *door_code,
                   const char *door_number, char *detail);
bool tg_web_start(void);
typedef enum { TG_ROUTE_NONE, TG_ROUTE_API, TG_ROUTE_SETUP, TG_ROUTE_DENY } tg_route;
/* Called on the shared server task for every request. */
tg_route tg_web_route(httpd_req_t *req);
esp_err_t tg_web_setup_page(httpd_req_t *req);
esp_err_t tg_web_deny(httpd_req_t *req);
/* Hands a request to the TYGBot web task. body is NUL-terminated or NULL. */
bool tg_web_submit(httpd_req_t *req, const char *body);
void tg_web_set_captive_portal(bool active, const char *ap_ip);
/* Queued on the same worker as HTTP; never performs networking on the caller. */
bool tg_submit_open(bool dry);
bool tg_submit_password(void);
/* SIP task submits one immutable automatic-open candidate when an INVITE begins. */
bool tg_submit_call_open(uint32_t generation, const char *caller);
/* Reuses the settings worker so HA and the web page have identical semantics. */
bool tg_submit_call_linked_open(bool enabled);
