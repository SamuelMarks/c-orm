/**
 * @file c_orm_odbc.c
 * @brief Generic ODBC 3.52 URI connection-string builder, SQLSTATE mapper, and
 * diagnostic harvester.
 */

/* clang-format off */
#include "c_orm_odbc_internal.h"
#include "c_orm_ebcdic.h"
#include "c_orm_log.h"
#include "c_orm_safe_crt.h"
#include "c_orm_string_builder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Converts an ASCII hex digit into its `0..15` value.
 * @param ch Input character.
 * @param out_val Output nybble (`0..15`).
 * @return C_ORM_OK on valid hex character, or C_ORM_ERROR_VALIDATION.
 */
static c_orm_error_t hex_digit_val(char ch, unsigned char *out_val) {
  if (ch >= '0' && ch <= '9') {
    *out_val = (unsigned char)(ch - '0');
    return C_ORM_OK;
  }
  if (ch >= 'a' && ch <= 'f') {
    *out_val = (unsigned char)(10 + (ch - 'a'));
    return C_ORM_OK;
  }
  if (ch >= 'A' && ch <= 'F') {
    *out_val = (unsigned char)(10 + (ch - 'A'));
    return C_ORM_OK;
  }
  return C_ORM_ERROR_VALIDATION;
}

/**
 * @brief Case-insensitive ASCII prefix comparison.
 * @param str Input string.
 * @param pfx ASCII prefix.
 * @param n Number of characters to compare.
 * @return 1 if equal, 0 otherwise.
 */
int c_orm_odbc_odbc_cmp_istarts_with(const char *str, const char *pfx,
                                     size_t n) {
  size_t i;
  for (i = 0; i < n; i++) {
    char a = str[i];
    char b = pfx[i];
    if (a == '\0') {
      return 0;
    }
    if (a >= 'A' && a <= 'Z') {
      a = (char)(a + ('a' - 'A'));
    }
    if (b >= 'A' && b <= 'Z') {
      b = (char)(b + ('a' - 'A'));
    }
    if (a != b) {
      return 0;
    }
  }
  return 1;
}

/**
 * @brief Case-insensitive exact ASCII string equality check.
 * @param a First string.
 * @param b Second string.
 * @return 1 if equal, 0 otherwise.
 */
static int odbc_cmp_ieq(const char *a, const char *b) {
  size_t la = strlen(a);
  size_t lb = strlen(b);
  if (la != lb) {
    return 0;
  }
  return c_orm_odbc_odbc_cmp_istarts_with(a, b, la);
}

/**
 * @brief Base-10 integer parse predicate wrapping `c_orm_strtoint64`.
 * @param s Input string.
 * @param endp Output pointer to first unconsumed character.
 * @param out_val Output 64-bit integer.
 * @return 1 if at least one base-10 digit was parsed, 0 otherwise.
 */
int c_orm_odbc_odbc_calc_parse_int64(const char *s, const char **endp,
                                     int64_t *out_val) {
  return (c_orm_strtoint64(s, endp, 10, out_val) == C_ORM_OK) ? 1 : 0;
}

/**
 * @brief Decimal/scientific string to truncated int64 parse predicate.
 * @param s Input string containing `.`, `e`, or `E`.
 * @param out_val Output 64-bit integer.
 * @return 1 if valid and within int64 range, 0 otherwise.
 */
int c_orm_odbc_odbc_calc_parse_decimal_int64(const char *s, int64_t *out_val) {
  c_orm_decimal_t dtmp;
  c_orm_int64_t dec_parsed = 0;
  return (c_orm_decimal_from_str(s, &dtmp) == C_ORM_OK &&
          c_orm_decimal_to_int64(&dtmp, C_ORM_ROUND_TRUNCATE, &dec_parsed) ==
              C_ORM_OK)
             ? (*out_val = (int64_t)dec_parsed, 1)
             : 0;
}

C_ORM_EXPORT c_orm_error_t
c_orm_odbc_percent_decode(const char *src, size_t src_len, int plus_as_space,
                          char *out_buf, size_t buf_size, size_t *out_len) {
  size_t i = 0;
  size_t w = 0;

  if (!src || !out_buf) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (buf_size == 0) {
    return C_ORM_ERROR_OVERFLOW;
  }

  while (i < src_len) {
    char ch = src[i];
    if (ch == '\0') {
      return C_ORM_ERROR_VALIDATION;
    }
    if (ch == '%') {
      unsigned char hi = 0;
      unsigned char lo = 0;
      unsigned char decoded;
      c_orm_error_t rc;
      if (i + 2 >= src_len) {
        return C_ORM_ERROR_VALIDATION;
      }
      rc = hex_digit_val(src[i + 1], &hi);
      if (rc != C_ORM_OK) {
        return rc;
      }
      rc = hex_digit_val(src[i + 2], &lo);
      if (rc != C_ORM_OK) {
        return rc;
      }
      decoded = (unsigned char)((hi << 4) | lo);
      if (decoded == 0) {
        return C_ORM_ERROR_VALIDATION;
      }
      if (w + 1 >= buf_size) {
        return C_ORM_ERROR_OVERFLOW;
      }
      out_buf[w++] = (char)decoded;
      i += 3;
    } else if (ch == '+' && plus_as_space) {
      if (w + 1 >= buf_size) {
        return C_ORM_ERROR_OVERFLOW;
      }
      out_buf[w++] = ' ';
      i++;
    } else {
      if (w + 1 >= buf_size) {
        return C_ORM_ERROR_OVERFLOW;
      }
      out_buf[w++] = ch;
      i++;
    }
  }

  out_buf[w] = '\0';
  if (out_len) {
    *out_len = w;
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_escape_conn_value(const char *value,
                                                        char *out_buf,
                                                        size_t buf_size,
                                                        size_t *out_len) {
  size_t i;
  size_t len;
  int needs_braces = 0;
  size_t w = 0;

  if (!value || !out_buf) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (buf_size == 0) {
    return C_ORM_ERROR_OVERFLOW;
  }

  len = strlen(value);
  for (i = 0; i < len; i++) {
    unsigned char uch = (unsigned char)value[i];
    if (uch < 0x20U && uch != 0x09U) {
      return C_ORM_ERROR_VALIDATION;
    }
    if (uch == ';' || uch == '{' || uch == '}' || uch == '=' || uch == ' ' ||
        uch == 0x09U || uch == '"' || uch == '\x27') {
      needs_braces = 1;
    }
  }

  if (!needs_braces) {
    if (len + 1 > buf_size) {
      return C_ORM_ERROR_OVERFLOW;
    }
    memcpy(out_buf, value, len + 1);
    if (out_len) {
      *out_len = len;
    }
    return C_ORM_OK;
  }

  if (w + 1 >= buf_size) {
    return C_ORM_ERROR_OVERFLOW;
  }
  out_buf[w++] = '{';
  for (i = 0; i < len; i++) {
    char ch = value[i];
    if (ch == '}') {
      if (w + 2 >= buf_size) {
        return C_ORM_ERROR_OVERFLOW;
      }
      out_buf[w++] = '}';
      out_buf[w++] = '}';
    } else {
      if (w + 1 >= buf_size) {
        return C_ORM_ERROR_OVERFLOW;
      }
      out_buf[w++] = ch;
    }
  }
  if (w + 1 >= buf_size) {
    return C_ORM_ERROR_OVERFLOW;
  }
  out_buf[w++] = '}';
  out_buf[w] = '\0';
  if (out_len) {
    *out_len = w;
  }
  return C_ORM_OK;
}

/**
 * @brief Validates an ODBC connection attribute key (`[A-Za-z0-9_.-]+`).
 * @param key Null-terminated key string.
 * @return C_ORM_OK if valid, or C_ORM_ERROR_VALIDATION.
 */
static c_orm_error_t validate_conn_key(const char *key) {
  size_t i;
  for (i = 0; key[i] != '\0'; i++) {
    char ch = key[i];
    if (!((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') ||
          (ch >= '0' && ch <= '9') || ch == '_' || ch == '-' || ch == '.')) {
      return C_ORM_ERROR_VALIDATION;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Appends `KEY=<escaped_val>;` to an ODBC connection-string buffer.
 * @param dst Destination connection string buffer.
 * @param dst_cap Capacity of `dst` in bytes.
 * @param io_pos Input/output write offset in `dst`.
 * @param key Validated attribute key.
 * @param raw_val Unescaped attribute value.
 * @param force_braces Non-zero to always brace-wrap (e.g. `DRIVER={...}`).
 * @return C_ORM_OK on success, C_ORM_ERROR_VALIDATION, or C_ORM_ERROR_OVERFLOW.
 */
static c_orm_error_t append_conn_kv(char *dst, size_t dst_cap, size_t *io_pos,
                                    const char *key, const char *raw_val,
                                    int force_braces) {
  char escaped[512];
  size_t klen;
  size_t vlen = 0;
  c_orm_error_t rc;

  rc = validate_conn_key(key);
  if (rc != C_ORM_OK) {
    return rc;
  }

  if (force_braces && raw_val[0] != '{') {
    size_t i;
    size_t rlen = strlen(raw_val);
    size_t w = 0;
    escaped[w++] = '{';
    for (i = 0; i < rlen; i++) {
      unsigned char uch = (unsigned char)raw_val[i];
      if (uch < 0x20U && uch != 0x09U) {
        return C_ORM_ERROR_VALIDATION;
      }
      if (raw_val[i] == '}') {
        if (w + 2 >= sizeof(escaped)) {
          return C_ORM_ERROR_OVERFLOW;
        }
        escaped[w++] = '}';
        escaped[w++] = '}';
      } else {
        if (w + 1 >= sizeof(escaped)) {
          return C_ORM_ERROR_OVERFLOW;
        }
        escaped[w++] = raw_val[i];
      }
    }
    if (w + 1 >= sizeof(escaped)) {
      return C_ORM_ERROR_OVERFLOW;
    }
    escaped[w++] = '}';
    escaped[w] = '\0';
    vlen = w;
  } else {
    rc = c_orm_odbc_escape_conn_value(raw_val, escaped, sizeof(escaped), &vlen);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  klen = strlen(key);
  if (*io_pos + klen + 1 + vlen + 2 > dst_cap) {
    return C_ORM_ERROR_OVERFLOW;
  }
  memcpy(dst + *io_pos, key, klen);
  *io_pos += klen;
  dst[(*io_pos)++] = '=';
  memcpy(dst + *io_pos, escaped, vlen);
  *io_pos += vlen;
  dst[(*io_pos)++] = ';';
  dst[*io_pos] = '\0';
  return C_ORM_OK;
}

/**
 * @brief Parses boolean query string value (`1`/`true`/`yes`/`on` vs
 * `0`/`false`/`no`/`off`).
 * @param val Null-terminated string value.
 * @param out_bool Output set to 1 or 0.
 * @return C_ORM_OK on valid boolean, or C_ORM_ERROR_VALIDATION.
 */
static c_orm_error_t parse_bool_flag(const char *val, int *out_bool) {
  static const char *const trues[4] = {"1", "true", "yes", "on"};
  static const char *const falses[4] = {"0", "false", "no", "off"};
  size_t i;
  for (i = 0; i < 4U; ++i) {
    if (odbc_cmp_ieq(val, trues[i])) {
      *out_bool = 1;
      return C_ORM_OK;
    }
    if (odbc_cmp_ieq(val, falses[i])) {
      *out_bool = 0;
      return C_ORM_OK;
    }
  }
  return C_ORM_ERROR_VALIDATION;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_build_conn_string(const char *url,
                                                        char *out_conn_str,
                                                        size_t buf_size,
                                                        int *out_login_timeout,
                                                        int *out_autocommit) {
  const char *body;
  int has_scheme = 0;
  int is_dsn_raw = 0;
  int is_drv_raw = 0;
  size_t pos = 0;
  int login_timeout = 0;
  int autocommit = 1;
  c_orm_error_t rc;

  if (!url || !out_conn_str) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (buf_size < 2 || url[0] == '\0') {
    return buf_size < 2 ? C_ORM_ERROR_OVERFLOW : C_ORM_ERROR_VALIDATION;
  }

  out_conn_str[0] = '\0';
  if (out_login_timeout) {
    *out_login_timeout = 0;
  }
  if (out_autocommit) {
    *out_autocommit = 1;
  }

  has_scheme = c_orm_odbc_odbc_cmp_istarts_with(url, "odbc://", 7);
  body = has_scheme ? (url + 7) : url;
  if (body[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }

  is_dsn_raw = c_orm_odbc_odbc_cmp_istarts_with(body, "DSN=", 4);
  is_drv_raw = c_orm_odbc_odbc_cmp_istarts_with(body, "DRIVER=", 7);
  if (is_dsn_raw || is_drv_raw || (!has_scheme && strchr(body, '=') != NULL)) {
    size_t blen = strlen(body);
    size_t i;
    for (i = 0; i < blen; i++) {
      unsigned char uch = (unsigned char)body[i];
      if (uch < 0x20U && uch != 0x09U) {
        return C_ORM_ERROR_VALIDATION;
      }
    }
    if (blen + 1 > buf_size) {
      return C_ORM_ERROR_OVERFLOW;
    }
    memcpy(out_conn_str, body, blen + 1);
    return C_ORM_OK;
  }

  if (!has_scheme) {
    return C_ORM_ERROR_VALIDATION;
  }

  /* Parse RFC-style odbc://[user[:pass]@]host[:port][/db][?query] */
  {
    const char *qmark = strchr(body, '?');
    size_t auth_path_len = qmark ? (size_t)(qmark - body) : strlen(body);
    const char *slash = NULL;
    const char *at = NULL;
    const char *host_start;
    size_t host_port_len;
    size_t i;
    char user_dec[256];
    char pass_dec[256];
    char host_dec[256];
    char port_dec[32];
    char db_dec[256];
    char extra_kv[1024];
    size_t extra_pos = 0;
    int has_user = 0;
    int has_pass = 0;
    int has_port = 0;
    int has_db = 0;

    user_dec[0] = '\0';
    pass_dec[0] = '\0';
    host_dec[0] = '\0';
    port_dec[0] = '\0';
    db_dec[0] = '\0';
    extra_kv[0] = '\0';

    for (i = 0; i < auth_path_len; i++) {
      if (body[i] == '/') {
        slash = body + i;
        break;
      }
    }
    {
      size_t authority_len = slash ? (size_t)(slash - body) : auth_path_len;
      for (i = 0; i < authority_len; i++) {
        if (body[i] == '@') {
          at = body + i;
        }
      }
      if (at) {
        size_t cred_len = (size_t)(at - body);
        const char *colon = NULL;
        for (i = 0; i < cred_len; i++) {
          if (body[i] == ':') {
            colon = body + i;
            break;
          }
        }
        if (colon) {
          rc = c_orm_odbc_percent_decode(body, (size_t)(colon - body), 0,
                                         user_dec, sizeof(user_dec), NULL);
          if (rc != C_ORM_OK) {
            return rc;
          }
          rc = c_orm_odbc_percent_decode(colon + 1, (size_t)(at - (colon + 1)),
                                         0, pass_dec, sizeof(pass_dec), NULL);
          if (rc != C_ORM_OK) {
            return rc;
          }
          has_user = 1;
          has_pass = 1;
        } else {
          rc = c_orm_odbc_percent_decode(body, cred_len, 0, user_dec,
                                         sizeof(user_dec), NULL);
          if (rc != C_ORM_OK) {
            return rc;
          }
          has_user = 1;
        }
        host_start = at + 1;
        host_port_len = authority_len - (size_t)((at + 1) - body);
      } else {
        host_start = body;
        host_port_len = authority_len;
      }
    }

    /* Extract host and optional :port (handling IPv6 [::1]:port) */
    if (host_port_len > 0) {
      const char *port_colon = NULL;
      if (host_start[0] == '[') {
        const char *rb = NULL;
        for (i = 1; i < host_port_len; i++) {
          if (host_start[i] == ']') {
            rb = host_start + i;
            break;
          }
        }
        if (!rb) {
          return C_ORM_ERROR_VALIDATION;
        }
        rc = c_orm_odbc_percent_decode(host_start + 1,
                                       (size_t)(rb - (host_start + 1)), 0,
                                       host_dec, sizeof(host_dec), NULL);
        if (rc != C_ORM_OK) {
          return rc;
        }
        if ((size_t)((rb + 1) - host_start) < host_port_len) {
          if (rb[1] != ':') {
            return C_ORM_ERROR_VALIDATION;
          }
          port_colon = rb + 1;
        }
      } else {
        for (i = 0; i < host_port_len; i++) {
          if (host_start[i] == ':') {
            port_colon = host_start + i;
            break;
          }
        }
        if (port_colon) {
          rc = c_orm_odbc_percent_decode(host_start,
                                         (size_t)(port_colon - host_start), 0,
                                         host_dec, sizeof(host_dec), NULL);
          if (rc != C_ORM_OK) {
            return rc;
          }
        } else {
          rc = c_orm_odbc_percent_decode(host_start, host_port_len, 0, host_dec,
                                         sizeof(host_dec), NULL);
          if (rc != C_ORM_OK) {
            return rc;
          }
        }
      }

      if (port_colon) {
        size_t plen = host_port_len - (size_t)((port_colon + 1) - host_start);
        int64_t pnum = 0;
        const char *endp = NULL;
        if (plen == 0) {
          return C_ORM_ERROR_VALIDATION;
        }
        rc = c_orm_odbc_percent_decode(port_colon + 1, plen, 0, port_dec,
                                       sizeof(port_dec), NULL);
        if (rc != C_ORM_OK) {
          return rc;
        }
        if (!c_orm_odbc_odbc_calc_parse_int64(port_dec, &endp, &pnum) ||
            *endp != '\0' || pnum < 1 || pnum > 65535) {
          return C_ORM_ERROR_VALIDATION;
        }
        has_port = 1;
      }
    }

    if (slash && (size_t)((slash + 1) - body) < auth_path_len) {
      size_t dlen = auth_path_len - (size_t)((slash + 1) - body);
      rc = c_orm_odbc_percent_decode(slash + 1, dlen, 0, db_dec, sizeof(db_dec),
                                     NULL);
      if (rc != C_ORM_OK) {
        return rc;
      }
      has_db = 1;
    }

    /* Parse query string parameters (?driver=...&timeout=...&autocommit=...) */
    if (qmark && qmark[1] != '\0') {
      const char *cur = qmark + 1;
      while (*cur != '\0') {
        const char *amp = strchr(cur, '&');
        size_t pair_len = amp ? (size_t)(amp - cur) : strlen(cur);
        const char *eq_ptr = NULL;
        char qkey[128];
        char qval[512];

        for (i = 0; i < pair_len; i++) {
          if (cur[i] == '=') {
            eq_ptr = cur + i;
            break;
          }
        }
        if (!eq_ptr || eq_ptr == cur) {
          return C_ORM_ERROR_VALIDATION;
        }
        rc = c_orm_odbc_percent_decode(cur, (size_t)(eq_ptr - cur), 1, qkey,
                                       sizeof(qkey), NULL);
        if (rc != C_ORM_OK) {
          return rc;
        }
        rc = c_orm_odbc_percent_decode(eq_ptr + 1,
                                       pair_len - (size_t)((eq_ptr + 1) - cur),
                                       1, qval, sizeof(qval), NULL);
        if (rc != C_ORM_OK) {
          return rc;
        }

        if (odbc_cmp_ieq(qkey, "driver")) {
          rc = append_conn_kv(out_conn_str, buf_size, &pos, "DRIVER", qval, 1);
          if (rc != C_ORM_OK) {
            return rc;
          }
        } else if (odbc_cmp_ieq(qkey, "dsn")) {
          rc = append_conn_kv(out_conn_str, buf_size, &pos, "DSN", qval, 0);
          if (rc != C_ORM_OK) {
            return rc;
          }
        } else if (odbc_cmp_ieq(qkey, "timeout") ||
                   odbc_cmp_ieq(qkey, "login_timeout")) {
          int64_t tval = 0;
          const char *endp = NULL;
          if (!c_orm_odbc_odbc_calc_parse_int64(qval, &endp, &tval) ||
              *endp != '\0' || tval < 0 || tval > 86400) {
            return C_ORM_ERROR_VALIDATION;
          }
          login_timeout = (int)tval;
        } else if (odbc_cmp_ieq(qkey, "autocommit")) {
          rc = parse_bool_flag(qval, &autocommit);
          if (rc != C_ORM_OK) {
            return rc;
          }
        } else {
          rc = append_conn_kv(extra_kv, sizeof(extra_kv), &extra_pos, qkey,
                              qval, 0);
          if (rc != C_ORM_OK) {
            return rc;
          }
        }

        if (!amp) {
          break;
        }
        cur = amp + 1;
      }
    }

    if (host_dec[0] != '\0') {
      rc = append_conn_kv(out_conn_str, buf_size, &pos, "SERVER", host_dec, 0);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    if (has_port) {
      rc = append_conn_kv(out_conn_str, buf_size, &pos, "PORT", port_dec, 0);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    if (has_db) {
      rc = append_conn_kv(out_conn_str, buf_size, &pos, "DATABASE", db_dec, 0);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    if (has_user && user_dec[0] != '\0') {
      rc = append_conn_kv(out_conn_str, buf_size, &pos, "UID", user_dec, 0);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    if (has_pass) {
      rc = append_conn_kv(out_conn_str, buf_size, &pos, "PWD", pass_dec, 0);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    if (extra_pos > 0) {
      if (pos + extra_pos + 1 > buf_size) {
        return C_ORM_ERROR_OVERFLOW;
      }
      memcpy(out_conn_str + pos, extra_kv, extra_pos + 1);
      pos += extra_pos;
    }

    if (pos == 0) {
      return C_ORM_ERROR_VALIDATION;
    }
  }

  if (out_login_timeout) {
    *out_login_timeout = login_timeout;
  }
  if (out_autocommit) {
    *out_autocommit = autocommit;
  }
  return C_ORM_OK;
}

/**
 * @brief Maps a 5-char SQLSTATE (and optional Db2 SQLCODE) to a specific
 * `c_orm_error_t` enum variant.
 * @param sqlstate 5-character ANSI SQLSTATE.
 * @param native_err Vendor native error code.
 * @param is_db2 Non-zero if connection is an IBM Db2 session.
 * @param fallback_err Default error code when SQLSTATE is generic.
 * @return Mapped `c_orm_error_t`.
 */
static c_orm_error_t map_sqlstate_to_error(const char *sqlstate,
                                           c_orm_sqlinteger_t native_err,
                                           int is_db2,
                                           c_orm_error_t fallback_err) {
  if (strncmp(sqlstate, "23", 2) == 0) {
    return C_ORM_ERROR_CONSTRAINT;
  }
  if (strcmp(sqlstate, "40001") == 0) {
    return C_ORM_ERROR_DEADLOCK;
  }
  if (strcmp(sqlstate, "HYT00") == 0 || strcmp(sqlstate, "HYT01") == 0 ||
      strcmp(sqlstate, "57033") == 0) {
    return C_ORM_ERROR_TIMEOUT;
  }
  if (strncmp(sqlstate, "08", 2) == 0) {
    return C_ORM_ERROR_CONNECTION;
  }
  if (strcmp(sqlstate, "01004") == 0 || strcmp(sqlstate, "22001") == 0) {
    return C_ORM_ERROR_TRUNCATION;
  }
  if (strcmp(sqlstate, "22003") == 0 || strcmp(sqlstate, "22012") == 0) {
    return C_ORM_ERROR_DECIMAL_OVERFLOW;
  }
  if (strncmp(sqlstate, "42", 2) == 0) {
    return C_ORM_ERROR_SQL;
  }

  if (is_db2) {
    if (native_err == -803 || native_err == -530 || native_err == -532 ||
        native_err == -545) {
      return C_ORM_ERROR_CONSTRAINT;
    }
    if (native_err == -911) {
      return C_ORM_ERROR_DEADLOCK;
    }
    if (native_err == -913) {
      return C_ORM_ERROR_TIMEOUT;
    }
    if (native_err == -302 || native_err == -433) {
      return C_ORM_ERROR_TRUNCATION;
    }
    if (native_err == -802) {
      return C_ORM_ERROR_DECIMAL_OVERFLOW;
    }
    if (native_err == 100) {
      return C_ORM_ERROR_NOT_FOUND;
    }
  }

  return fallback_err;
}

/**
 * @brief Extracts and validates the `c_orm_odbc_conn_t` pointer from `db`.
 * @param db Database connection handle.
 * @param out_conn Output connection state pointer.
 * @return C_ORM_OK on success, C_ORM_ERROR_NULL_POINTER, or
 * C_ORM_ERROR_VALIDATION.
 */
c_orm_error_t c_orm_odbc_extract_odbc_conn(c_orm_db_t *db,
                                           c_orm_odbc_conn_t **out_conn) {
  c_orm_odbc_conn_t *conn;
  if (!db) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  conn = (c_orm_odbc_conn_t *)db->driver_data;
  if (!conn || conn->magic != C_ORM_ODBC_CONN_MAGIC) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_conn = conn;
  return C_ORM_OK;
}

/**
 * @brief Releases ODBC connection/environment handles and `db` wrapper memory.
 * @param db Database connection handle.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_odbc_odbc_conn_and_db_free(c_orm_db_t *db) {
  c_orm_odbc_conn_t *conn = (c_orm_odbc_conn_t *)db->driver_data;
  if (conn && conn->magic == C_ORM_ODBC_CONN_MAGIC) {
    if (conn->hdbc) {
      if (conn->connected) {
        if (conn->in_tx || !conn->base_autocommit) {
          conn->api->SQLEndTran(C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                C_ORM_SQL_ROLLBACK);
        }
        conn->api->SQLDisconnect(conn->hdbc);
      }
      conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_DBC, conn->hdbc);
      conn->hdbc = C_ORM_SQL_NULL_HANDLE;
    }
    if (conn->henv) {
      conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_ENV, conn->henv);
      conn->henv = C_ORM_SQL_NULL_HANDLE;
    }
    conn->magic = 0;
    c_orm_system_free(conn);
  }
  c_orm_system_free(db);
  return C_ORM_OK;
}

/**
 * @brief Internal diagnostic harvester with optional post-harvest handle
 * cleanup.
 * @param db Database connection handle.
 * @param handle_type ODBC handle type (`ENV`, `DBC`, or `STMT`).
 * @param handle ODBC handle to inspect.
 * @param context Diagnostic context label.
 * @param fallback_err Fallback error code when no SQLSTATE maps.
 * @param cleanup_mode 0 = none, 1 = free STMT `handle`, 2 = disconnect `db`,
 * 3 = drop unconnected `hdbc` and disconnect `db`.
 * @return Mapped `c_orm_error_t`.
 */
static c_orm_error_t
odbc_harvest_diag_impl(c_orm_db_t *db, c_orm_sqlsmallint_t handle_type,
                       c_orm_sqlhandle_t handle, const char *context,
                       c_orm_error_t fallback_err, int cleanup_mode) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlsmallint_t rec_num = 1;
  int has_rec1 = 0;
  int is_db2 = 0;
  size_t trace_pos = 0;
  c_orm_error_t rc;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    if (fallback_err != C_ORM_OK) {
      return fallback_err;
    }
    return rc;
  }

  is_db2 = (strcmp(db->driver_name, "db2") == 0) ? 1 : 0;
  conn->last_error[0] = '\0';
  conn->last_trace[0] = '\0';
  rc = C_ORM_STRCPY(conn->last_sqlstate, sizeof(conn->last_sqlstate), "00000");
  if (rc != C_ORM_OK) {
    goto diag_cleanup_err;
  }
  conn->last_native_error = 0;

  if (context) {
    rc = C_ORM_SPRINTF(conn->last_trace, sizeof(conn->last_trace), "[%s] ",
                       context);
    if (rc != C_ORM_OK) {
      goto diag_cleanup_err;
    }
    trace_pos = strlen(conn->last_trace);
  }

  if (!handle) {
    rc = C_ORM_SPRINTF(conn->last_error, sizeof(conn->last_error),
                       "[%s] invalid NULL ODBC handle",
                       context ? context : "odbc");
    if (rc == C_ORM_OK) {
      rc = fallback_err;
    }
    goto diag_cleanup_err;
  }

  while (rec_num <= 8) {
    char state_utf8[8];
    char msg_utf8[384];
    c_orm_sqlinteger_t native_err = 0;
    c_orm_sqlsmallint_t text_len = 0;
    c_orm_sqlreturn_t sret = C_ORM_SQL_NO_DATA;

    state_utf8[0] = '\0';
    msg_utf8[0] = '\0';

    if (conn->prefer_wide && conn->api->SQLGetDiagRecW) {
      c_orm_sqlwchar_t wstate[8];
      c_orm_sqlwchar_t wmsg[256];
      memset(wstate, 0, sizeof(wstate));
      memset(wmsg, 0, sizeof(wmsg));
      sret = conn->api->SQLGetDiagRecW(handle_type, handle, rec_num, wstate,
                                       &native_err, wmsg, 256, &text_len);
      if (C_ORM_SQL_SUCCEEDED(sret)) {
        size_t wlen = text_len > 0 ? (size_t)text_len : 0;
        if (wlen == 0) {
          while (wmsg[wlen] != 0) {
            wlen++;
          }
        }
        rc = c_orm_utf16_to_utf8(wstate, 5, 0, state_utf8, sizeof(state_utf8),
                                 NULL);
        if (rc != C_ORM_OK) {
          goto diag_cleanup_err;
        }
        rc = c_orm_utf16_to_utf8(wmsg, wlen, 0, msg_utf8, sizeof(msg_utf8),
                                 NULL);
        if (rc != C_ORM_OK) {
          goto diag_cleanup_err;
        }
      }
    } else if (conn->api->SQLGetDiagRec) {
      c_orm_sqlchar_t astate[8];
      c_orm_sqlchar_t amsg[384];
      memset(astate, 0, sizeof(astate));
      memset(amsg, 0, sizeof(amsg));
      sret = conn->api->SQLGetDiagRec(
          handle_type, handle, rec_num, astate, &native_err, amsg,
          (c_orm_sqlsmallint_t)sizeof(amsg), &text_len);
      if (C_ORM_SQL_SUCCEEDED(sret)) {
        rc = C_ORM_STRNCPY(state_utf8, sizeof(state_utf8), (const char *)astate,
                           5);
        if (rc != C_ORM_OK) {
          goto diag_cleanup_err;
        }
        rc = C_ORM_STRCPY(msg_utf8, sizeof(msg_utf8), (const char *)amsg);
        if (rc != C_ORM_OK) {
          goto diag_cleanup_err;
        }
      }
    }

    if (!C_ORM_SQL_SUCCEEDED(sret)) {
      break;
    }

    if (rec_num == 1) {
      has_rec1 = 1;
      if (strlen(state_utf8) == 5) {
        rc = C_ORM_STRCPY(conn->last_sqlstate, sizeof(conn->last_sqlstate),
                          state_utf8);
        if (rc != C_ORM_OK) {
          goto diag_cleanup_err;
        }
      }
      conn->last_native_error = native_err;
      rc = C_ORM_SPRINTF(conn->last_error, sizeof(conn->last_error),
                         "[SQLSTATE=%s][Native=%ld] %s", conn->last_sqlstate,
                         (long)native_err, msg_utf8);
      if (rc != C_ORM_OK) {
        goto diag_cleanup_err;
      }
    }

    {
      char frame[448];
      size_t flen;
      rc = C_ORM_SPRINTF(frame, sizeof(frame), "%s[SQLSTATE=%s][Native=%ld] %s",
                         rec_num > 1 ? " | " : "", state_utf8, (long)native_err,
                         msg_utf8);
      if (rc != C_ORM_OK) {
        goto diag_cleanup_err;
      }
      flen = strlen(frame);
      if (trace_pos + flen + 1 < sizeof(conn->last_trace)) {
        memcpy(conn->last_trace + trace_pos, frame, flen + 1);
        trace_pos += flen;
      }
    }
    rec_num++;
  }

  if (conn->last_error[0] == '\0') {
    rc = C_ORM_SPRINTF(conn->last_error, sizeof(conn->last_error),
                       "[%s] ODBC diagnostic failure",
                       context ? context : "odbc");
    if (rc != C_ORM_OK) {
      goto diag_cleanup_err;
    }
    rc = C_ORM_STRCPY(conn->last_trace, sizeof(conn->last_trace),
                      conn->last_error);
    if (rc != C_ORM_OK) {
      goto diag_cleanup_err;
    }
  }

  {
    char saved_state[6];
    c_orm_sqlinteger_t saved_native = conn->last_native_error;
    memcpy(saved_state, conn->last_sqlstate, sizeof(saved_state));
    if (has_rec1) {
      rc = map_sqlstate_to_error(saved_state, saved_native, is_db2,
                                 fallback_err);
    } else {
      rc = fallback_err;
    }
  }

diag_cleanup_err:
  if (cleanup_mode == 1) {
    if (handle) {
      conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_STMT, handle);
    }
  } else if (cleanup_mode >= 2) {
    c_orm_odbc_odbc_conn_and_db_free(db);
  }
  return rc;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_harvest_diag(
    c_orm_db_t *db, c_orm_sqlsmallint_t handle_type, c_orm_sqlhandle_t handle,
    const char *context, c_orm_error_t fallback_err) {
  return odbc_harvest_diag_impl(db, handle_type, handle, context, fallback_err,
                                0);
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_harvest_diag_free_stmt(
    c_orm_db_t *db, c_orm_sqlhandle_t hstmt, const char *context,
    c_orm_error_t fallback_err) {
  return odbc_harvest_diag_impl(db, C_ORM_SQL_HANDLE_STMT, hstmt, context,
                                fallback_err, 1);
}

C_ORM_EXPORT c_orm_error_t
c_orm_odbc_get_handles(c_orm_db_t *db, const c_orm_odbc_api_t **out_api,
                       c_orm_sqlhenv_t *out_henv, c_orm_sqlhdbc_t *out_hdbc) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_error_t rc;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (out_api) {
    *out_api = conn->api;
  }
  if (out_henv) {
    *out_henv = conn->henv;
  }
  if (out_hdbc) {
    *out_hdbc = conn->hdbc;
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_get_sqlstate(c_orm_db_t *db,
                                                   char out_sqlstate[6]) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_error_t rc;

  if (!out_sqlstate) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  return C_ORM_STRCPY(out_sqlstate, 6, conn->last_sqlstate);
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_get_native_error(
    c_orm_db_t *db, c_orm_sqlinteger_t *out_native_error) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_error_t rc;

  if (!out_native_error) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_native_error = conn->last_native_error;
  return C_ORM_OK;
}

/**
 * @brief Releases all dynamic buffers inside a prepared statement's parameter
 * array.
 * @param stmt Statement instance.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t c_orm_odbc_odbc_stmt_params_free(c_orm_odbc_stmt_t *stmt) {
  size_t i;
  for (i = 0; i < stmt->param_cap; i++) {
    if (stmt->params[i]) {
      if (stmt->params[i]->heap_buf) {
        c_orm_system_free(stmt->params[i]->heap_buf);
        stmt->params[i]->heap_buf = NULL;
      }
      stmt->params[i]->ind = 0;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Resets per-row fetched cell state across all result columns.
 * @param stmt Statement instance.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t c_orm_odbc_odbc_row_cells_free(c_orm_odbc_stmt_t *stmt) {
  int i;
  stmt->has_active_row = 0;
  for (i = 0; i < stmt->num_cols; i++) {
    stmt->cols[i].fetched_kind = ODBC_CELL_UNFETCHED;
    stmt->cols[i].has_dec = 0;
    stmt->cols[i].used_heap = 0;
    stmt->cols[i].byte_len = 0;
    stmt->cols[i].inline_buf[0] = '\0';
  }
  return C_ORM_OK;
}

/**
 * @brief Ensures `stmt->params` can hold 1-based parameter `index`.
 * @param stmt Statement instance.
 * @param index 1-based parameter number.
 * @param out_slot Output pointer to the cleared parameter slot.
 * @return C_ORM_OK on success, C_ORM_ERROR_BIND on invalid index, or
 * C_ORM_ERROR_MEMORY on OOM.
 */
c_orm_error_t c_orm_odbc_ensure_param_slot(c_orm_odbc_stmt_t *stmt, int index,
                                           c_orm_odbc_param_slot_t **out_slot) {
  size_t idx0;
  c_orm_error_t rc;
  if (index < 1 || index > 32767) {
    return C_ORM_ERROR_BIND;
  }
  idx0 = (size_t)(index - 1);
  if (idx0 >= stmt->param_cap) {
    size_t new_cap = stmt->param_cap == 0 ? 8 : stmt->param_cap;
    c_orm_odbc_param_slot_t **grown = NULL;
    while (new_cap <= idx0) {
      new_cap *= 2;
    }
    rc = c_orm_system_realloc((void *)stmt->params,
                              new_cap * sizeof(c_orm_odbc_param_slot_t *),
                              (void **)&grown);
    if (rc != C_ORM_OK) {
      return rc;
    }
    memset(grown + stmt->param_cap, 0,
           (new_cap - stmt->param_cap) * sizeof(c_orm_odbc_param_slot_t *));
    stmt->params = grown;
    stmt->param_cap = new_cap;
  }
  if (!stmt->params[idx0]) {
    rc = c_orm_system_calloc(1, sizeof(c_orm_odbc_param_slot_t),
                             (void **)&stmt->params[idx0]);
    if (rc != C_ORM_OK) {
      return rc;
    }
  } else {
    if (stmt->params[idx0]->heap_buf) {
      c_orm_system_free(stmt->params[idx0]->heap_buf);
    }
    memset(stmt->params[idx0], 0, sizeof(c_orm_odbc_param_slot_t));
  }
  *out_slot = stmt->params[idx0];
  return C_ORM_OK;
}

/**
 * @brief Harvests diagnostics from a statement handle and immediately frees it.
 * @param db Database connection handle.
 * @param hstmt Statement handle to inspect and release.
 * @param context Diagnostic context string.
 * @param fallback_err Fallback error code when no SQLSTATE maps.
 * @return Mapped error code.
 */
c_orm_error_t
c_orm_odbc_odbc_harvest_and_free_stmt(c_orm_db_t *db, c_orm_sqlhandle_t hstmt,
                                      const char *context,
                                      c_orm_error_t fallback_err) {
  return odbc_harvest_diag_impl(db, C_ORM_SQL_HANDLE_STMT, hstmt, context,
                                fallback_err, 1);
}

/**
 * @brief Harvests connection/env diagnostics and tears down a failed connect.
 * @param db Database connection handle.
 * @param handle_type ODBC handle type (`ENV` or `DBC`).
 * @param handle ODBC handle to inspect.
 * @param drop_unconnected_dbc Non-zero to free `conn->hdbc` without
 * `SQLDisconnect`.
 * @param context Diagnostic context string.
 * @param fallback_err Fallback error code.
 * @return Mapped error code.
 */
c_orm_error_t c_orm_odbc_odbc_harvest_and_disconnect(
    c_orm_db_t *db, c_orm_sqlsmallint_t handle_type, c_orm_sqlhandle_t handle,
    int drop_unconnected_dbc, const char *context, c_orm_error_t fallback_err) {
  (void)drop_unconnected_dbc;
  return odbc_harvest_diag_impl(db, handle_type, handle, context, fallback_err,
                                2);
}

/**
 * @brief Disconnects an ODBC/Db2 database handle and releases ENV/DBC handles.
 * @param db Database connection handle.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_odbc_odbc_disconnect(c_orm_db_t *db) {
  c_orm_error_t cache_rc;

  if (!db) {
    return C_ORM_OK;
  }

  cache_rc = c_orm_disable_statement_caching(db);
  if (cache_rc != C_ORM_OK) {
    c_orm_odbc_odbc_conn_and_db_free(db);
    return cache_rc;
  }

  return c_orm_odbc_odbc_conn_and_db_free(db);
}
