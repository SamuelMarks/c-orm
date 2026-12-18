/**
 * @file c_orm_oauth2_crypto.c
 * @brief SHA-256, HMAC-SHA256, PBKDF2, ChaCha20-HMAC AEAD, and secure token
 * file persistence.
 */

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_fs.h"
#include "c_orm_oauth2_internal.h"
#include "c_orm_uuid.h"
#include "c_orm_log.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

#if defined(_MSC_VER)
/**
 * @brief Win32 DPAPI binary data blob layout without including windows.h.
 * @var cbData Size of pbData buffer in bytes.
 * @var pbData Pointer to raw byte buffer.
 */
typedef struct _CRYPTOAPI_BLOB {
  /** @brief Count of bytes in pbData. */
  unsigned long cbData;
  /** @brief Pointer to the block of data bytes. */
  unsigned char *pbData;
} DATA_BLOB;

/**
 * @brief Loads the specified Win32 dynamic-link library into the process.
 * @param lpLibFileName Null-terminated library file name.
 * @return Module handle on success, or NULL on failure.
 */
__declspec(dllimport) void *__stdcall LoadLibraryA(const char *lpLibFileName);

/** @brief Generic Win32 procedure pointer type returned by GetProcAddress. */
typedef int(__stdcall *FARPROC_t)(void);

/**
 * @brief Retrieves the address of an exported function from a Win32 DLL.
 * @param hModule Handle to the loaded DLL module.
 * @param lpProcName Null-terminated exported symbol name.
 * @return Function pointer on success, or NULL on failure.
 */
__declspec(dllimport)
FARPROC_t __stdcall GetProcAddress(void *hModule, const char *lpProcName);

/**
 * @brief Frees a loaded Win32 dynamic-link library module.
 * @param hLibModule Handle to the loaded library module.
 * @return Non-zero on success, or 0 on failure.
 */
__declspec(dllimport) int __stdcall FreeLibrary(void *hLibModule);

/** @brief Function pointer signature for Win32 CryptProtectData. */
typedef int(__stdcall *CryptProtectData_t)(DATA_BLOB *, const wchar_t *,
                                           DATA_BLOB *, void *, void *,
                                           unsigned long, DATA_BLOB *);
/** @brief Function pointer signature for Win32 CryptUnprotectData. */
typedef int(__stdcall *CryptUnprotectData_t)(DATA_BLOB *, const wchar_t **,
                                             DATA_BLOB *, void *, void *,
                                             unsigned long, DATA_BLOB *);

/**
 * @brief Frees a local memory object allocated by Win32 DPAPI routines.
 * @param hMem Handle to the local memory object.
 * @return NULL on success, or hMem on failure.
 */
__declspec(dllimport) void *__stdcall LocalFree(void *hMem);

#define C_ORM_CRYPTPROTECT_UI_FORBIDDEN 0x1
#endif
/**
 * @brief Compresses a single 64-byte block into the SHA-256 state.
 * @param ctx SHA-256 context.
 * @param block 64-byte input block.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t oauth2_sha256_compress(c_orm_sha256_ctx_t *ctx,
                                            const unsigned char block[64]) {
  static const uint32_t k[64] = {
      0x428a2f98UL, 0x71374491UL, 0xb5c0fbcfUL, 0xe9b5dba5UL, 0x3956c25bUL,
      0x59f111f1UL, 0x923f82a4UL, 0xab1c5ed5UL, 0xd807aa98UL, 0x12835b01UL,
      0x243185beUL, 0x550c7dc3UL, 0x72be5d74UL, 0x80deb1feUL, 0x9bdc06a7UL,
      0xc19bf174UL, 0xe49b69c1UL, 0xefbe4786UL, 0x0fc19dc6UL, 0x240ca1ccUL,
      0x2de92c6fUL, 0x4a7484aaUL, 0x5cb0a9dcUL, 0x76f988daUL, 0x983e5152UL,
      0xa831c66dUL, 0xb00327c8UL, 0xbf597fc7UL, 0xc6e00bf3UL, 0xd5a79147UL,
      0x06ca6351UL, 0x14292967UL, 0x27b70a85UL, 0x2e1b2138UL, 0x4d2c6dfcUL,
      0x53380d13UL, 0x650a7354UL, 0x766a0abbUL, 0x81c2c92eUL, 0x92722c85UL,
      0xa2bfe8a1UL, 0xa81a664bUL, 0xc24b8b70UL, 0xc76c51a3UL, 0xd192e819UL,
      0xd6990624UL, 0xf40e3585UL, 0x106aa070UL, 0x19a4c116UL, 0x1e376c08UL,
      0x2748774cUL, 0x34b0bcb5UL, 0x391c0cb3UL, 0x4ed8aa4aUL, 0x5b9cca4fUL,
      0x682e6ff3UL, 0x748f82eeUL, 0x78a5636fUL, 0x84c87814UL, 0x8cc70208UL,
      0x90befffaUL, 0xa4506cebUL, 0xbef9a3f7UL, 0xc67178f2UL};
  uint32_t w[64];
  uint32_t a, b, c, d, e, f, g, h;
  size_t i;

  for (i = 0; i < 16; ++i) {
    w[i] = ((uint32_t)block[i * 4] << 24) | ((uint32_t)block[i * 4 + 1] << 16) |
           ((uint32_t)block[i * 4 + 2] << 8) | (uint32_t)block[i * 4 + 3];
  }
  for (i = 16; i < 64; ++i) {
    uint32_t s0 = C_ORM_ROTR32(w[i - 15], 7) ^ C_ORM_ROTR32(w[i - 15], 18) ^
                  (w[i - 15] >> 3);
    uint32_t s1 = C_ORM_ROTR32(w[i - 2], 17) ^ C_ORM_ROTR32(w[i - 2], 19) ^
                  (w[i - 2] >> 10);
    w[i] = w[i - 16] + s0 + w[i - 7] + s1;
  }

  a = ctx->state[0];
  b = ctx->state[1];
  c = ctx->state[2];
  d = ctx->state[3];
  e = ctx->state[4];
  f = ctx->state[5];
  g = ctx->state[6];
  h = ctx->state[7];

  for (i = 0; i < 64; ++i) {
    uint32_t s1 =
        C_ORM_ROTR32(e, 6) ^ C_ORM_ROTR32(e, 11) ^ C_ORM_ROTR32(e, 25);
    uint32_t ch = (e & f) ^ ((~e) & g);
    uint32_t temp1 = h + s1 + ch + k[i] + w[i];
    uint32_t s0 =
        C_ORM_ROTR32(a, 2) ^ C_ORM_ROTR32(a, 13) ^ C_ORM_ROTR32(a, 22);
    uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
    uint32_t temp2 = s0 + maj;

    h = g;
    g = f;
    f = e;
    e = d + temp1;
    d = c;
    c = b;
    b = a;
    a = temp1 + temp2;
  }

  ctx->state[0] += a;
  ctx->state[1] += b;
  ctx->state[2] += c;
  ctx->state[3] += d;
  ctx->state[4] += e;
  ctx->state[5] += f;
  ctx->state[6] += g;
  ctx->state[7] += h;
  return C_ORM_OK;
}

/**
 * @brief Initializes a SHA-256 context.
 * @param ctx Context to initialize.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t oauth2_sha256_init(c_orm_sha256_ctx_t *ctx) {
  ctx->state[0] = 0x6a09e667UL;
  ctx->state[1] = 0xbb67ae85UL;
  ctx->state[2] = 0x3c6ef372UL;
  ctx->state[3] = 0xa54ff53aUL;
  ctx->state[4] = 0x510e527fUL;
  ctx->state[5] = 0x9b05688cUL;
  ctx->state[6] = 0x1f83d9abUL;
  ctx->state[7] = 0x5be0cd19UL;
  ctx->total_bytes = 0;
  ctx->buf_len = 0;
  return C_ORM_OK;
}

/**
 * @brief Feeds input bytes into a SHA-256 context.
 * @param ctx SHA-256 context.
 * @param data Input byte pointer.
 * @param len Number of input bytes.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t oauth2_sha256_update(c_orm_sha256_ctx_t *ctx,
                                          const unsigned char *data,
                                          size_t len) {
  size_t idx = 0;
  c_orm_error_t rc = C_ORM_OK;
  if (len == 0) {
    return C_ORM_OK;
  }
  ctx->total_bytes += (uint64_t)len;
  if (ctx->buf_len > 0) {
    size_t take = 64 - ctx->buf_len;
    if (take > len) {
      take = len;
    }
    memcpy(ctx->buf + ctx->buf_len, data, take);
    ctx->buf_len += take;
    idx += take;
    if (ctx->buf_len == 64) {
      rc = oauth2_sha256_compress(ctx, ctx->buf);
      ctx->buf_len = 0;
    }
  }
  while (idx + 64 <= len) {
    rc = oauth2_sha256_compress(ctx, data + idx);
    idx += 64;
  }
  if (idx < len) {
    ctx->buf_len = len - idx;
    memcpy(ctx->buf, data + idx, ctx->buf_len);
  }
  return rc;
}

/**
 * @brief Finalizes a SHA-256 digest.
 * @param ctx SHA-256 context.
 * @param out_digest 32-byte output digest buffer.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t oauth2_sha256_final(c_orm_sha256_ctx_t *ctx,
                                         unsigned char out_digest[32]) {
  uint64_t bit_len = ctx->total_bytes * 8;
  size_t i;
  c_orm_error_t rc;

  ctx->buf[ctx->buf_len++] = 0x80U;
  if (ctx->buf_len > 56) {
    while (ctx->buf_len < 64) {
      ctx->buf[ctx->buf_len++] = 0;
    }
    rc = oauth2_sha256_compress(ctx, ctx->buf);
    ctx->buf_len = 0;
  }
  while (ctx->buf_len < 56) {
    ctx->buf[ctx->buf_len++] = 0;
  }
  for (i = 0; i < 8; ++i) {
    ctx->buf[56 + i] = (unsigned char)((bit_len >> ((7 - i) * 8)) & 0xFFU);
  }
  rc = oauth2_sha256_compress(ctx, ctx->buf);
  for (i = 0; i < 8; ++i) {
    out_digest[i * 4] = (unsigned char)((ctx->state[i] >> 24) & 0xFFU);
    out_digest[i * 4 + 1] = (unsigned char)((ctx->state[i] >> 16) & 0xFFU);
    out_digest[i * 4 + 2] = (unsigned char)((ctx->state[i] >> 8) & 0xFFU);
    out_digest[i * 4 + 3] = (unsigned char)(ctx->state[i] & 0xFFU);
  }
  memset(ctx, 0, sizeof(*ctx));
  return rc;
}

/**
 * @brief Computes RFC 2104 HMAC-SHA256 over two concatenated buffers.
 * @param key Secret key bytes.
 * @param key_len Secret key length.
 * @param msg1 First message segment.
 * @param msg1_len First message segment length.
 * @param msg2 Optional second message segment.
 * @param msg2_len Second message segment length.
 * @param out_mac 32-byte MAC output buffer.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t
oauth2_hmac_sha256_2(const unsigned char *key, size_t key_len,
                     const unsigned char *msg1, size_t msg1_len,
                     const unsigned char *msg2, size_t msg2_len,
                     unsigned char out_mac[32]) {
  unsigned char k_pad[64];
  unsigned char ipad[64];
  unsigned char opad[64];
  unsigned char inner[32];
  c_orm_sha256_ctx_t ctx;
  size_t i;
  c_orm_error_t rc;

  memset(k_pad, 0, sizeof(k_pad));
  if (key_len > 64) {
    rc = oauth2_sha256_init(&ctx);
    rc = oauth2_sha256_update(&ctx, key, key_len);
    rc = oauth2_sha256_final(&ctx, k_pad);
  } else if (key_len > 0) {
    memcpy(k_pad, key, key_len);
  }

  for (i = 0; i < 64; ++i) {
    ipad[i] = (unsigned char)(k_pad[i] ^ 0x36U);
    opad[i] = (unsigned char)(k_pad[i] ^ 0x5cU);
  }

  rc = oauth2_sha256_init(&ctx);
  rc = oauth2_sha256_update(&ctx, ipad, 64);
  rc = oauth2_sha256_update(&ctx, msg1, msg1_len);
  if (msg2_len > 0) {
    rc = oauth2_sha256_update(&ctx, msg2, msg2_len);
  }
  rc = oauth2_sha256_final(&ctx, inner);

  rc = oauth2_sha256_init(&ctx);
  rc = oauth2_sha256_update(&ctx, opad, 64);
  rc = oauth2_sha256_update(&ctx, inner, 32);
  rc = oauth2_sha256_final(&ctx, out_mac);

  memset(k_pad, 0, sizeof(k_pad));
  memset(inner, 0, sizeof(inner));
  return rc;
}

/**
 * @brief Computes PBKDF2-HMAC-SHA256 (RFC 2898) into a 32-byte derived key.
 * @param password Password bytes.
 * @param password_len Password byte length.
 * @param salt Salt bytes.
 * @param salt_len Salt byte length.
 * @param iterations Iteration count.
 * @param out_dk 32-byte derived key output.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t
oauth2_pbkdf2_hmac_sha256(const unsigned char *password, size_t password_len,
                          const unsigned char *salt, size_t salt_len,
                          unsigned int iterations, unsigned char out_dk[32]) {
  unsigned char be_idx[4] = {0, 0, 0, 1};
  unsigned char u[32];
  unsigned char u_next[32];
  unsigned int iter;
  size_t k;
  c_orm_error_t rc;

  rc = oauth2_hmac_sha256_2(password, password_len, salt, salt_len, be_idx, 4,
                            u);
  memcpy(out_dk, u, 32);

  for (iter = 1; iter < iterations; ++iter) {
    rc = oauth2_hmac_sha256_2(password, password_len, u, 32, NULL, 0, u_next);
    memcpy(u, u_next, 32);
    for (k = 0; k < 32; ++k) {
      out_dk[k] ^= u[k];
    }
  }
  memset(u, 0, sizeof(u));
  memset(u_next, 0, sizeof(u_next));
  return rc;
}

/**
 * @brief Derives a 64-char hex PBKDF2-HMAC-SHA256 digest on the stack.
 * @param password Plaintext password string.
 * @param salt Salt string (may be NULL).
 * @param out_hex 65-byte output buffer receiving lowercase hex digest.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t c_orm_oauth2_pbkdf2_password_hex(const char *password,
                                               const char *salt,
                                               char out_hex[65]) {
  static const char hex_chars[] = "0123456789abcdef";
  unsigned char dk[32];
  const char *s = salt ? salt : "";
  size_t i;
  c_orm_error_t rc;

  rc = oauth2_pbkdf2_hmac_sha256((const unsigned char *)password,
                                 strlen(password), (const unsigned char *)s,
                                 strlen(s), 10000U, dk);
  for (i = 0; i < 32; ++i) {
    out_hex[i * 2] = hex_chars[(dk[i] >> 4) & 0x0FU];
    out_hex[i * 2 + 1] = hex_chars[dk[i] & 0x0FU];
  }
  out_hex[64] = '\0';
  memset(dk, 0, sizeof(dk));
  return rc;
}

C_ORM_EXPORT c_orm_error_t c_orm_user_hash_password(const char *password,
                                                    const char *salt,
                                                    char **out_hash) {
  char hex[65];
  char *buf = NULL;
  c_orm_error_t prc;
  c_orm_error_t rc;

  if (!password || !out_hash) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_hash = NULL;
  prc = c_orm_oauth2_pbkdf2_password_hex(password, salt, hex);
  rc = c_orm_system_malloc(65, (void **)&buf);
  rc = (c_orm_error_t)((prc != C_ORM_OK) * (int)prc +
                       (prc == C_ORM_OK) * (int)rc);
  if (rc != C_ORM_OK) {
    return rc;
  }
  memcpy(buf, hex, 65);
  *out_hash = buf;
  return C_ORM_OK;
}

#define C_ORM_CHACHA_QR(a, b, c, d)                                            \
  do {                                                                         \
    (a) += (b);                                                                \
    (d) ^= (a);                                                                \
    (d) = C_ORM_ROTL32((d), 16);                                               \
    (c) += (d);                                                                \
    (b) ^= (c);                                                                \
    (b) = C_ORM_ROTL32((b), 12);                                               \
    (a) += (b);                                                                \
    (d) ^= (a);                                                                \
    (d) = C_ORM_ROTL32((d), 8);                                                \
    (c) += (d);                                                                \
    (b) ^= (c);                                                                \
    (b) = C_ORM_ROTL32((b), 7);                                                \
  } while (0)

/**
 * @brief Loads a little-endian 32-bit unsigned integer from 4 bytes.
 * @param p 4-byte input buffer.
 * @return Loaded 32-bit unsigned integer.
 */
static uint32_t oauth2_calc_load_le32(const unsigned char p[4]) {
  return ((uint32_t)p[0]) | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

/**
 * @brief Encrypts or decrypts bytes in-place/out-of-place with RFC 8439
 * ChaCha20 (20 rounds, counter starting at 1).
 * @param key 32-byte key.
 * @param nonce 12-byte nonce.
 * @param in_buf Input bytes.
 * @param out_buf Output bytes.
 * @param len Byte length.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t oauth2_chacha20_xor(const unsigned char key[32],
                                         const unsigned char nonce[12],
                                         const unsigned char *in_buf,
                                         unsigned char *out_buf, size_t len) {
  uint32_t counter = 1U;
  size_t offset = 0;

  while (offset < len) {
    uint32_t st[16];
    uint32_t wk[16];
    unsigned char ks[64];
    size_t block_len = (len - offset > 64) ? 64 : (len - offset);
    size_t i;

    st[0] = 0x61707865UL;
    st[1] = 0x3320646eUL;
    st[2] = 0x79622d32UL;
    st[3] = 0x6b206574UL;
    for (i = 0; i < 8; ++i) {
      st[4 + i] = oauth2_calc_load_le32(key + i * 4);
    }
    st[12] = counter++;
    st[13] = oauth2_calc_load_le32(nonce);
    st[14] = oauth2_calc_load_le32(nonce + 4);
    st[15] = oauth2_calc_load_le32(nonce + 8);

    for (i = 0; i < 16; ++i) {
      wk[i] = st[i];
    }
    for (i = 0; i < 10; ++i) {
      C_ORM_CHACHA_QR(wk[0], wk[4], wk[8], wk[12]);
      C_ORM_CHACHA_QR(wk[1], wk[5], wk[9], wk[13]);
      C_ORM_CHACHA_QR(wk[2], wk[6], wk[10], wk[14]);
      C_ORM_CHACHA_QR(wk[3], wk[7], wk[11], wk[15]);
      C_ORM_CHACHA_QR(wk[0], wk[5], wk[10], wk[15]);
      C_ORM_CHACHA_QR(wk[1], wk[6], wk[11], wk[12]);
      C_ORM_CHACHA_QR(wk[2], wk[7], wk[8], wk[13]);
      C_ORM_CHACHA_QR(wk[3], wk[4], wk[9], wk[14]);
    }
    for (i = 0; i < 16; ++i) {
      uint32_t v = wk[i] + st[i];
      ks[i * 4] = (unsigned char)(v & 0xFFU);
      ks[i * 4 + 1] = (unsigned char)((v >> 8) & 0xFFU);
      ks[i * 4 + 2] = (unsigned char)((v >> 16) & 0xFFU);
      ks[i * 4 + 3] = (unsigned char)((v >> 24) & 0xFFU);
    }
    for (i = 0; i < block_len; ++i) {
      out_buf[offset + i] = (unsigned char)(in_buf[offset + i] ^ ks[i]);
    }
    memset(wk, 0, sizeof(wk));
    memset(ks, 0, sizeof(ks));
    offset += block_len;
  }
  return C_ORM_OK;
}

static unsigned char g_oauth2_master_key[32];
static int g_oauth2_master_key_ready = 0;

C_ORM_EXPORT c_orm_error_t
c_orm_oauth2_set_encryption_key(const unsigned char *key, size_t key_len) {
  if (!key && key_len == 0) {
    memset(g_oauth2_master_key, 0, sizeof(g_oauth2_master_key));
    g_oauth2_master_key_ready = 0;
    return C_ORM_OK;
  }
  if (!key || key_len != 32) {
    return C_ORM_ERROR_VALIDATION;
  }
  memcpy(g_oauth2_master_key, key, 32);
  g_oauth2_master_key_ready = 1;
  return C_ORM_OK;
}

/**
 * @brief Ensures the 256-bit OAuth2 master key is initialized from explicit
 * configuration, `C_ORM_OAUTH2_SECRET`, or OS CSPRNG.
 * @param out_enc_key 32-byte derived encryption subkey.
 * @param out_mac_key 32-byte derived MAC subkey.
 * @return C_ORM_OK on success, or C_ORM_ERROR_CRYPTO on CSPRNG failure.
 */
static c_orm_error_t c_orm_oauth2_get_subkeys(unsigned char out_enc_key[32],
                                              unsigned char out_mac_key[32]) {
  static const unsigned char enc_label[] = "c-orm-oauth2-aead-enc-v1";
  static const unsigned char mac_label[] = "c-orm-oauth2-aead-mac-v1";
  c_orm_error_t rc;

  if (!g_oauth2_master_key_ready) {
    char env_secret[256];
    env_secret[0] = '\0';
    rc = C_ORM_GETENV(env_secret, sizeof(env_secret), "C_ORM_OAUTH2_SECRET");
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (env_secret[0] != '\0') {
      static const unsigned char kdf_salt[] = "c-orm-oauth2-master-salt";
      rc = oauth2_pbkdf2_hmac_sha256(
          (const unsigned char *)env_secret, strlen(env_secret), kdf_salt,
          sizeof(kdf_salt) - 1, 10000U, g_oauth2_master_key);
      memset(env_secret, 0, sizeof(env_secret));
    } else {
      rc = c_orm_random_bytes(g_oauth2_master_key, 32);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    g_oauth2_master_key_ready = 1;
  }

  rc = oauth2_hmac_sha256_2(g_oauth2_master_key, 32, enc_label,
                            sizeof(enc_label) - 1, NULL, 0, out_enc_key);
  rc = oauth2_hmac_sha256_2(g_oauth2_master_key, 32, mac_label,
                            sizeof(mac_label) - 1, NULL, 0, out_mac_key);
  return rc;
}

/**
 * @brief Converts a hex character to its 4-bit value.
 * @param c Hex character (`0-9`, `a-f`, `A-F`).
 * @param out Output nibble value.
 * @return C_ORM_OK on valid hex digit, or C_ORM_ERROR_CRYPTO otherwise.
 */
static c_orm_error_t hex_to_byte(char c, unsigned char *out) {
  if (c >= '0' && c <= '9') {
    *out = (unsigned char)(c - '0');
    return C_ORM_OK;
  }
  if (c >= 'a' && c <= 'f') {
    *out = (unsigned char)(c - 'a' + 10);
    return C_ORM_OK;
  }
  if (c >= 'A' && c <= 'F') {
    *out = (unsigned char)(c - 'A' + 10);
    return C_ORM_OK;
  }
  *out = 0;
  return C_ORM_ERROR_CRYPTO;
}

/**
 * @brief Encrypts a plain text token using Windows DPAPI on MSVC or
 * ChaCha20-HMAC-SHA256 Encrypt-then-MAC AEAD with a random 96-bit OS CSPRNG
 * nonce.
 * @param plain_token The plain text token.
 * @param out_encrypted_token Pointer to store the hex-encoded encrypted token.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_encrypt_token(
    const char *plain_token, char **out_encrypted_token) {
  LOG_DEBUG("c_orm_oauth2_encrypt_token: entered");

  if (!plain_token || !out_encrypted_token) {
    LOG_DEBUG("c_orm_oauth2_encrypt_token: validation error");
    return C_ORM_ERROR_VALIDATION;
  }
  *out_encrypted_token = NULL;

#if defined(_MSC_VER)
  {
    DATA_BLOB in_blob;
    DATA_BLOB out_blob;
    size_t i;
    char *hex_str = NULL;
    void *hCrypt32 = NULL;
    c_orm_error_t rc = C_ORM_ERROR_CRYPTO;

    memset(&out_blob, 0, sizeof(out_blob));
    in_blob.pbData = (unsigned char *)plain_token;
    in_blob.cbData = (unsigned long)strlen(plain_token);

    hCrypt32 = LoadLibraryA("crypt32.dll");
    if (hCrypt32) {
      CryptProtectData_t pCryptProtectData =
          (CryptProtectData_t)GetProcAddress(hCrypt32, "CryptProtectData");
      if (pCryptProtectData &&
          pCryptProtectData(&in_blob, L"c_orm_token", NULL, NULL, NULL,
                            C_ORM_CRYPTPROTECT_UI_FORBIDDEN, &out_blob)) {
        static const char hex_chars[] = "0123456789abcdef";
        rc = c_orm_system_malloc((out_blob.cbData * 2) + 1, (void **)&hex_str);
        if (rc != C_ORM_OK) {
          goto encrypt_msc_cleanup;
        }
        for (i = 0; i < out_blob.cbData; ++i) {
          hex_str[i * 2] = hex_chars[(out_blob.pbData[i] >> 4) & 0x0FU];
          hex_str[i * 2 + 1] = hex_chars[out_blob.pbData[i] & 0x0FU];
        }
        hex_str[out_blob.cbData * 2] = '\0';
        *out_encrypted_token = hex_str;
        rc = C_ORM_OK;
      }
    }

  encrypt_msc_cleanup:
    if (out_blob.pbData) {
      LocalFree(out_blob.pbData);
    }
    if (hCrypt32) {
      FreeLibrary(hCrypt32);
    }
    return rc;
  }
#else
  {
    static const char hex_chars[] = "0123456789abcdef";
    size_t pt_len = strlen(plain_token);
    size_t wire_len = 12 + pt_len + 32;
    unsigned char enc_key[32];
    unsigned char mac_key[32];
    unsigned char nonce[12];
    unsigned char tag[32];
    unsigned char *wire = NULL;
    char *hex_str = NULL;
    size_t i;
    c_orm_error_t rc;

    memset(enc_key, 0, sizeof(enc_key));
    memset(mac_key, 0, sizeof(mac_key));

    rc = c_orm_oauth2_get_subkeys(enc_key, mac_key);
    if (rc != C_ORM_OK) {
      goto encrypt_cleanup;
    }
    rc = c_orm_random_bytes(nonce, sizeof(nonce));
    if (rc != C_ORM_OK) {
      goto encrypt_cleanup;
    }

    rc = c_orm_system_malloc(wire_len, (void **)&wire);
    if (rc != C_ORM_OK) {
      goto encrypt_cleanup;
    }

    memcpy(wire, nonce, 12);
    rc = oauth2_chacha20_xor(enc_key, nonce, (const unsigned char *)plain_token,
                             wire + 12, pt_len);
    rc = oauth2_hmac_sha256_2(mac_key, 32, wire, 12 + pt_len, NULL, 0, tag);
    memcpy(wire + 12 + pt_len, tag, 32);

    rc = c_orm_system_malloc((wire_len * 2) + 1, (void **)&hex_str);
    if (rc != C_ORM_OK) {
      goto encrypt_cleanup;
    }
    for (i = 0; i < wire_len; ++i) {
      hex_str[i * 2] = hex_chars[(wire[i] >> 4) & 0x0FU];
      hex_str[i * 2 + 1] = hex_chars[wire[i] & 0x0FU];
    }
    hex_str[wire_len * 2] = '\0';
    *out_encrypted_token = hex_str;
    rc = C_ORM_OK;

  encrypt_cleanup:
    memset(enc_key, 0, sizeof(enc_key));
    memset(mac_key, 0, sizeof(mac_key));
    memset(tag, 0, sizeof(tag));
    c_orm_system_free(wire);
    return rc;
  }
#endif
}

/**
 * @brief Decrypts and authenticates an encrypted token string.
 * @param encrypted_token Hex-encoded authenticated ciphertext.
 * @param out_plain_token Pointer to store the decrypted plaintext token.
 * @return C_ORM_OK on success, C_ORM_ERROR_VALIDATION on NULL,
 * C_ORM_ERROR_MEMORY on OOM, or C_ORM_ERROR_CRYPTO on malformed hex or
 * authentication tag failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_decrypt_token(
    const char *encrypted_token, char **out_plain_token) {
  size_t hex_len;
  size_t bin_len;
  unsigned char *bin_data = NULL;
  size_t i;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_oauth2_decrypt_token: entered");

  if (!encrypted_token || !out_plain_token) {
    LOG_DEBUG("c_orm_oauth2_decrypt_token: validation error");
    return C_ORM_ERROR_VALIDATION;
  }
  *out_plain_token = NULL;

  hex_len = strlen(encrypted_token);
  if (hex_len == 0 || (hex_len % 2) != 0) {
    return C_ORM_ERROR_CRYPTO;
  }
  bin_len = hex_len / 2;

#if !defined(_MSC_VER)
  if (bin_len < 44) {
    return C_ORM_ERROR_CRYPTO;
  }
#endif

  rc = c_orm_system_malloc(bin_len, (void **)&bin_data);
  if (rc != C_ORM_OK) {
    return rc;
  }

  for (i = 0; i < bin_len; ++i) {
    unsigned char b1 = 0, b2 = 0;
    rc = hex_to_byte(encrypted_token[i * 2], &b1);
    if (rc != C_ORM_OK) {
      goto decrypt_bin_cleanup;
    }
    rc = hex_to_byte(encrypted_token[i * 2 + 1], &b2);
    if (rc != C_ORM_OK) {
      goto decrypt_bin_cleanup;
    }
    bin_data[i] = (unsigned char)((b1 << 4) | b2);
  }

#if defined(_MSC_VER)
  {
    DATA_BLOB in_blob;
    DATA_BLOB out_blob;
    void *hCrypt32 = NULL;

    memset(&out_blob, 0, sizeof(out_blob));
    in_blob.pbData = bin_data;
    in_blob.cbData = (unsigned long)bin_len;
    rc = C_ORM_ERROR_CRYPTO;

    hCrypt32 = LoadLibraryA("crypt32.dll");
    if (hCrypt32) {
      CryptUnprotectData_t pCryptUnprotectData =
          (CryptUnprotectData_t)GetProcAddress(hCrypt32, "CryptUnprotectData");
      if (pCryptUnprotectData &&
          pCryptUnprotectData(&in_blob, NULL, NULL, NULL, NULL,
                              C_ORM_CRYPTPROTECT_UI_FORBIDDEN, &out_blob)) {
        char *plain = NULL;
        rc = c_orm_system_malloc(out_blob.cbData + 1, (void **)&plain);
        if (rc == C_ORM_OK) {
          memcpy(plain, out_blob.pbData, out_blob.cbData);
          plain[out_blob.cbData] = '\0';
          *out_plain_token = plain;
        }
      }
    }
    if (out_blob.pbData) {
      memset(out_blob.pbData, 0, out_blob.cbData);
      LocalFree(out_blob.pbData);
    }
    if (hCrypt32) {
      FreeLibrary(hCrypt32);
    }
  }
#else
  {
    size_t ct_len = bin_len - 44;
    unsigned char enc_key[32];
    unsigned char mac_key[32];
    unsigned char expected_tag[32];
    unsigned char diff = 0;
    char *plain = NULL;

    memset(enc_key, 0, sizeof(enc_key));
    memset(mac_key, 0, sizeof(mac_key));
    memset(expected_tag, 0, sizeof(expected_tag));

    rc = c_orm_oauth2_get_subkeys(enc_key, mac_key);
    if (rc != C_ORM_OK) {
      goto decrypt_keys_cleanup;
    }

    rc = oauth2_hmac_sha256_2(mac_key, 32, bin_data, 12 + ct_len, NULL, 0,
                              expected_tag);
    for (i = 0; i < 32; ++i) {
      diff |= (unsigned char)(bin_data[12 + ct_len + i] ^ expected_tag[i]);
    }
    if (diff != 0) {
      rc = C_ORM_ERROR_CRYPTO;
      goto decrypt_keys_cleanup;
    }

    rc = c_orm_system_malloc(ct_len + 1, (void **)&plain);
    if (rc != C_ORM_OK) {
      goto decrypt_keys_cleanup;
    }

    rc = oauth2_chacha20_xor(enc_key, bin_data, bin_data + 12,
                             (unsigned char *)plain, ct_len);
    plain[ct_len] = '\0';
    *out_plain_token = plain;

  decrypt_keys_cleanup:
    memset(enc_key, 0, sizeof(enc_key));
    memset(mac_key, 0, sizeof(mac_key));
    memset(expected_tag, 0, sizeof(expected_tag));
  }
#endif

decrypt_bin_cleanup:
  c_orm_system_free(bin_data);
  return rc;
}

/**
 * @brief Removes a partial or unpermissioned OAuth2 token file during cleanup.
 * @param file_path Path to the token file to unlink.
 * @return C_ORM_OK on removal or missing file, or IO error code.
 */
static c_orm_error_t oauth2_file_rm_cleanup_free(const char *file_path) {
  return c_orm_fs_remove(file_path, NULL);
}

C_ORM_EXPORT c_orm_error_t c_orm_store_token_secure_at(
    const c_orm_oauth2_token_t *token, const char *file_path) {
  char *encrypted_access = NULL;
  char *encrypted_refresh = NULL;
  FILE *f = NULL;
  int file_created = 0;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_store_token_secure_at: entered");

  if (!token || !file_path || file_path[0] == '\0') {
    LOG_DEBUG("c_orm_store_token_secure_at: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  rc = c_orm_oauth2_encrypt_token(
      token->access_token ? token->access_token : "", &encrypted_access);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  rc = c_orm_oauth2_encrypt_token(
      token->refresh_token ? token->refresh_token : "", &encrypted_refresh);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  rc = C_ORM_FOPEN(&f, file_path, "w");
  if (rc != C_ORM_OK) {
    rc = C_ORM_ERROR_IO;
    goto cleanup;
  }
  file_created = 1;
  fprintf(f, "%s\n%s\n", encrypted_access, encrypted_refresh);
  {
    int f_err = ferror(f);
    c_orm_error_t c_rc = c_orm_fclose(f);
    int io_err = (f_err != 0) + (c_rc != C_ORM_OK);
    f = NULL;
    if (io_err != 0) {
      rc = C_ORM_ERROR_IO;
      goto cleanup;
    }
  }
  rc = c_orm_fs_set_owner_only_permissions(file_path);

cleanup:
  if (((rc != C_ORM_OK) * file_created) != 0) {
    oauth2_file_rm_cleanup_free(file_path);
  }
  c_orm_system_free(encrypted_access);
  c_orm_system_free(encrypted_refresh);
  return rc;
}

/**
 * @brief Stores an OAuth2 token securely on disk using `C_ORM_TOKEN_FILE` or
 * `"c_orm_token.dat"`.
 * @param token The token to store.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_store_token_secure(const c_orm_oauth2_token_t *token) {
  char path_buf[512];
  c_orm_error_t rc;
  if (!token) {
    return C_ORM_ERROR_VALIDATION;
  }
  path_buf[0] = '\0';
  rc = C_ORM_GETENV(path_buf, sizeof(path_buf), "C_ORM_TOKEN_FILE");
  if (rc != C_ORM_OK) {
    return rc;
  }
  return c_orm_store_token_secure_at(
      token, path_buf[0] != '\0' ? path_buf : "c_orm_token.dat");
}
