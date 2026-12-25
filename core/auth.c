/* SPDX-License-Identifier: Apache-2.0 */
#include "auth.h"
#include <string.h>
#include "mbedtls/version.h"
#if MBEDTLS_VERSION_NUMBER >= 0x04000000
#include "psa/crypto.h"
#else
#include "mbedtls/md.h"
#endif
#ifdef ESP_PLATFORM
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#endif

#if MBEDTLS_VERSION_NUMBER >= 0x04000000
bool tg_hmac_sha256(const unsigned char *key, size_t key_len, const unsigned char *data, size_t data_len, unsigned char out[32]) {
    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_HMAC);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attr, PSA_ALG_HMAC(PSA_ALG_SHA_256));
    psa_key_id_t kid = 0;
    size_t len = 0;
    psa_status_t st = psa_import_key(&attr, key, key_len, &kid);
    if (st == PSA_SUCCESS) st = psa_mac_compute(kid, PSA_ALG_HMAC(PSA_ALG_SHA_256), data, data_len, out, 32, &len);
    if (kid) psa_destroy_key(kid);
    return st == PSA_SUCCESS && len == 32;
}
/* PBKDF2 block 1, SHA-256, 32-byte key. Matches Python pbkdf2_hmac, 200000 iterations. */
bool tg_password_hash(const char *password, const unsigned char *salt, unsigned char *out) {
    unsigned char seed[20], u[32] = {0}, next[32] = {0};
    memcpy(seed, salt, 16); seed[16] = seed[17] = seed[18] = 0; seed[19] = 1;
    psa_key_attributes_t attr = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attr, PSA_KEY_TYPE_HMAC);
    psa_set_key_usage_flags(&attr, PSA_KEY_USAGE_SIGN_MESSAGE);
    psa_set_key_algorithm(&attr, PSA_ALG_HMAC(PSA_ALG_SHA_256));
    psa_key_id_t kid = 0;
    size_t len = 0;
    psa_status_t st = psa_import_key(&attr, (const unsigned char *)password, strlen(password), &kid);
    if (st == PSA_SUCCESS) st = psa_mac_compute(kid, PSA_ALG_HMAC(PSA_ALG_SHA_256), seed, sizeof(seed), u, sizeof(u), &len);
    memcpy(out, u, 32);
    for (unsigned i = 1; st == PSA_SUCCESS && i < 200000; i++) {
        st = psa_mac_compute(kid, PSA_ALG_HMAC(PSA_ALG_SHA_256), u, sizeof(u), next, sizeof(next), &len);
        memcpy(u, next, 32);
        for (int j = 0; j < 32; j++) out[j] ^= u[j];
#ifdef ESP_PLATFORM
        if (!(i % 512)) vTaskDelay(1);
#endif
    }
    memset(u, 0, sizeof(u)); memset(next, 0, sizeof(next));
    if (kid) psa_destroy_key(kid);
    return st == PSA_SUCCESS && len == 32;
}
#else
bool tg_hmac_sha256(const unsigned char *key, size_t key_len, const unsigned char *data, size_t data_len, unsigned char out[32]) {
    return mbedtls_md_hmac(mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), key, key_len, data, data_len, out) == 0;
}
/* PBKDF2 block 1, SHA-256, 32-byte key. Matches Python pbkdf2_hmac, 200000 iterations. */
bool tg_password_hash(const char *password, const unsigned char *salt, unsigned char *out) {
    unsigned char seed[20], u[32] = {0}; memcpy(seed, salt, 16); seed[16] = seed[17] = seed[18] = 0; seed[19] = 1;
    mbedtls_md_context_t context; mbedtls_md_init(&context);
    int rc = mbedtls_md_setup(&context, mbedtls_md_info_from_type(MBEDTLS_MD_SHA256), 1);
    if (!rc) rc = mbedtls_md_hmac_starts(&context, (const unsigned char *)password, strlen(password));
    if (!rc) rc = mbedtls_md_hmac_update(&context, seed, sizeof(seed));
    if (!rc) rc = mbedtls_md_hmac_finish(&context, u);
    memcpy(out, u, 32);
    for (unsigned i = 1; !rc && i < 200000; i++) {
        rc = mbedtls_md_hmac_reset(&context);
        if (!rc) rc = mbedtls_md_hmac_update(&context, u, sizeof(u));
        if (!rc) rc = mbedtls_md_hmac_finish(&context, u);
        for (int j = 0; j < 32; j++) out[j] ^= u[j];
#ifdef ESP_PLATFORM
        if (!(i % 512)) vTaskDelay(1);
#endif
    }
    memset(u, 0, sizeof(u)); mbedtls_md_free(&context); return rc == 0;
}
#endif
