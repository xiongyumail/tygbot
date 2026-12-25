#pragma once
#include <stdbool.h>
#include <stddef.h>
bool tg_hmac_sha256(const unsigned char *key, size_t key_len, const unsigned char *data, size_t data_len, unsigned char out[32]);
bool tg_password_hash(const char *password, const unsigned char *salt, unsigned char *out);
