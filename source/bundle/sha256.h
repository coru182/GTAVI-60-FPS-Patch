/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stddef.h>
#include <stdint.h>

void sha256(const void *data, size_t len, uint8_t out[32]);
/* 1 when the digest equals the lowercase hex string. */
int sha256_hex_eq(const uint8_t d[32], const char *hex);
