/**
 * @file c_orm_oauth2_internal.h
 * @brief Internal SHA-256, PBKDF2, and ChaCha20 cryptographic helpers for
 * OAuth 2.0.
 */

#ifndef C_ORM_OAUTH2_INTERNAL_H
#define C_ORM_OAUTH2_INTERNAL_H

/* clang-format off */
#include "c_orm_oauth2.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Streaming SHA-256 state (NIST FIPS 180-4).
 */
typedef struct c_orm_sha256_ctx {
  /** @brief Intermediate hash words H0..H7. */
  uint32_t state[8];
  /** @brief Total message bytes processed. */
  uint64_t total_bytes;
  /** @brief Partial 64-byte block buffer. */
  unsigned char buf[64];
  /** @brief Bytes currently buffered in `buf`. */
  size_t buf_len;
} c_orm_sha256_ctx_t;

#define C_ORM_ROTR32(x, n)                                                     \
  (((uint32_t)(x) >> (n)) | ((uint32_t)(x) << (32 - (n))))
#define C_ORM_ROTL32(x, n)                                                     \
  (((uint32_t)(x) << (n)) | ((uint32_t)(x) >> (32 - (n))))

/**
 * @brief Derives a 64-char hex PBKDF2-HMAC-SHA256 digest on the stack.
 * @param password Plaintext password string.
 * @param salt Salt string (may be NULL).
 * @param out_hex 65-byte output buffer receiving lowercase hex digest.
 * @return C_ORM_OK on completion.
 */
NO_DISCARD c_orm_error_t c_orm_oauth2_pbkdf2_password_hex(const char *password,
                                                          const char *salt,
                                                          char out_hex[65]);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_OAUTH2_INTERNAL_H */
