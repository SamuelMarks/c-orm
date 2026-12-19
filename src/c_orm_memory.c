/**
 * @file c_orm_memory.c
 * @brief In-memory database cell/table lifecycle, snapshot cloning, and WHERE
 * expression evaluator.
 */

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_memory_internal.h"
#include "c_orm_log.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Frees a single `mem_cell_t` and its owned buffers.
 * @param cell Cell pointer to free.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_mem_mem_cell_free(mem_cell_t *cell) {
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc;
  if (!cell) {
    return C_ORM_OK;
  }
  frc = c_orm_system_free(cell->s);
  if (frc != C_ORM_OK)
    rc = frc;
  frc = c_orm_system_free(cell->blob);
  if (frc != C_ORM_OK && rc == C_ORM_OK)
    rc = frc;
  frc = c_orm_system_free(cell);
  if (frc != C_ORM_OK && rc == C_ORM_OK)
    rc = frc;
  return rc;
}

/**
 * @brief Deep-clones a `mem_cell_t` instance.
 * @param src Source cell pointer (may be NULL).
 * @param out_clone Output pointer receiving allocated copy.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mem_clone_mem_cell(const mem_cell_t *src,
                                                    mem_cell_t **out_clone) {
  mem_cell_t *dst = NULL;
  c_orm_error_t rc;
  *out_clone = NULL;
  if (!src) {
    return C_ORM_OK;
  }
  rc = c_orm_system_calloc(1, sizeof(mem_cell_t), (void **)&dst);
  if (rc != C_ORM_OK) {
    return rc;
  }
  dst->type = src->type;
  dst->i32 = src->i32;
  dst->i64 = src->i64;
  dst->d = src->d;
  dst->dec = src->dec;
  if ((src->type == MEM_VAL_STRING || src->type == MEM_VAL_DECIMAL) && src->s) {
    rc = C_ORM_STRDUP(src->s, &dst->s);
    if (rc != C_ORM_OK) {
      c_orm_system_free(dst);
      return rc;
    }
  } else if (src->type == MEM_VAL_BLOB && src->blob_size > 0) {
    rc = c_orm_system_malloc(src->blob_size, &dst->blob);
    if (rc != C_ORM_OK) {
      c_orm_system_free(dst);
      return rc;
    }
    memcpy(dst->blob, src->blob, src->blob_size);
    dst->blob_size = src->blob_size;
  }
  *out_clone = dst;
  return C_ORM_OK;
}

/**
 * @brief Frees an entire linked list of `mem_table_t` structures.
 * @param head First table in list.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_mem_mem_table_list_free(mem_table_t *head) {
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc;
  mem_table_t *t = head;
  while (t) {
    mem_table_t *nt = t->next;
    mem_row_t *r = t->head;
    while (r) {
      mem_row_t *nr = r->next;
      size_t col_i;
      for (col_i = 0; col_i < r->num_cols; col_i++) {
        frc = c_orm_mem_mem_cell_free((mem_cell_t *)r->columns[col_i]);
        if (frc != C_ORM_OK && rc == C_ORM_OK)
          rc = frc;
      }
      frc = c_orm_system_free(r->columns);
      if (frc != C_ORM_OK && rc == C_ORM_OK)
        rc = frc;
      frc = c_orm_system_free(r);
      if (frc != C_ORM_OK && rc == C_ORM_OK)
        rc = frc;
      r = nr;
    }
    frc = c_orm_system_free(t->name);
    if (frc != C_ORM_OK && rc == C_ORM_OK)
      rc = frc;
    frc = c_orm_system_free(t);
    if (frc != C_ORM_OK && rc == C_ORM_OK)
      rc = frc;
    t = nt;
  }
  return rc;
}

/**
 * @brief Deep-clones an entire linked list of `mem_table_t` structures for
 * transaction rollback snapshots.
 * @param src Head of table list to clone.
 * @param out_head Output pointer receiving cloned list head.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
c_orm_error_t c_orm_mem_clone_table_list(const mem_table_t *src,
                                         mem_table_t **out_head) {
  mem_table_t *head = NULL;
  mem_table_t **tail = &head;
  mem_table_t *nt = NULL;
  const mem_table_t *t;
  c_orm_error_t rc;

  *out_head = NULL;

  for (t = src; t != NULL; t = t->next) {
    mem_row_t **rtail;
    const mem_row_t *r;

    rc = c_orm_system_calloc(1, sizeof(mem_table_t), (void **)&nt);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = C_ORM_STRDUP(t->name, &nt->name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    memcpy(nt->col_names, t->col_names, sizeof(t->col_names));
    nt->num_col_names = t->num_col_names;

    rtail = &nt->head;
    for (r = t->head; r != NULL; r = r->next) {
      mem_row_t *nr = NULL;
      size_t ci;
      rc = c_orm_system_calloc(1, sizeof(mem_row_t), (void **)&nr);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      nr->num_cols = r->num_cols;
      if (r->num_cols > 0) {
        rc = c_orm_system_calloc(r->num_cols, sizeof(void *),
                                 (void **)&nr->columns);
        if (rc != C_ORM_OK) {
          c_orm_system_free(nr);
          goto cleanup;
        }
        for (ci = 0; ci < r->num_cols; ci++) {
          rc = c_orm_mem_clone_mem_cell((const mem_cell_t *)r->columns[ci],
                                        (mem_cell_t **)&nr->columns[ci]);
          if (rc != C_ORM_OK) {
            nr->num_cols = ci;
            *rtail = nr;
            goto cleanup;
          }
        }
      }
      *rtail = nr;
      rtail = &nr->next;
    }

    *tail = nt;
    tail = &nt->next;
    nt = NULL;
  }

  *out_head = head;
  return C_ORM_OK;

cleanup:
  c_orm_mem_mem_table_list_free(nt);
  c_orm_mem_mem_table_list_free(head);
  return rc;
}

/**
 * @brief Case-insensitive ASCII prefix match helper.
 * @param s Input string.
 * @param prefix Prefix to match.
 * @param n Length of prefix.
 * @return C_ORM_OK if `s` starts with `prefix`, C_ORM_ERROR_NOT_FOUND
 * otherwise.
 */
c_orm_error_t c_orm_mem_istarts_with(const char *s, const char *prefix,
                                     size_t n) {
  size_t i;
  for (i = 0; i < n; ++i) {
    if (!s[i] ||
        tolower((unsigned char)s[i]) != tolower((unsigned char)prefix[i])) {
      return C_ORM_ERROR_NOT_FOUND;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Finds a standalone SQL keyword outside single-quoted string literals.
 * @param sql Input SQL string.
 * @param kw Uppercase ASCII keyword to search for.
 * @param out_pos Output pointer receiving the start of the keyword, or NULL.
 * @return 1 if found, or 0 otherwise.
 */
int c_orm_mem_mem_calc_find_sql_keyword(const char *sql, const char *kw,
                                        const char **out_pos) {
  const char *p = sql;
  size_t kw_len = strlen(kw);
  int in_quote = 0;

  *out_pos = NULL;
  while (*p) {
    if (*p == ((char)0x27)) {
      in_quote = !in_quote;
      p++;
      continue;
    }
    if (!in_quote && MEM_ISTARTS(p, kw, kw_len)) {
      int left_ok = (p == sql) || isspace((unsigned char)p[-1]) || p[-1] == ')';
      int right_ok = (p[kw_len] == '\0') || isspace((unsigned char)p[kw_len]) ||
                     p[kw_len] == '(' || p[kw_len] == ';';
      if (left_ok && right_ok) {
        *out_pos = p;
        return 1;
      }
    }
    p++;
  }
  return 0;
}

/**
 * @brief Reads a single SQL identifier (optionally quoted or `table.col`
 * qualified, keeping the column base name).
 * @param p Cursor positioned at identifier start.
 * @param out Destination buffer.
 * @param out_sz Destination buffer capacity.
 * @param out_next Output cursor following identifier.
 * @return 1 if a non-empty identifier was read, 0 otherwise.
 */
int c_orm_mem_mem_calc_parse_sql_ident(const char *p, char *out, size_t out_sz,
                                       const char **out_next) {
  size_t idx = 0;
  char quote = 0;
  MEM_SKIP_WS(p);
  if (*p == '"' || *p == '`') {
    quote = *p++;
  }
  while (*p) {
    if (quote) {
      if (*p == quote) {
        p++;
        break;
      }
    } else if (isspace((unsigned char)*p) || strchr(",()=!<> ;", *p) != NULL) {
      break;
    }
    if (*p == '.' && !quote) {
      /* Strip table alias prefix `t.col` -> `col` */
      idx = 0;
      p++;
      continue;
    }
    if (idx + 1 < out_sz) {
      out[idx++] = *p;
    }
    p++;
  }
  out[idx] = '\0';
  *out_next = p;
  return (idx > 0) ? 1 : 0;
}

/**
 * @brief Parses an optional-sign base-10 integer prefix from `s`.
 * @param s Input character cursor.
 * @param out_end Output pointer receiving the first unconsumed character.
 * @param out_val Output signed 64-bit integer value.
 * @return 1 if at least one digit was parsed without overflow, or 0 otherwise.
 */
int c_orm_mem_mem_calc_parse_int64(const char *s, const char **out_end,
                                   int64_t *out_val) {
  const char *p = s;
  uint64_t acc = 0;
  uint64_t lim;
  int neg = 0;
  int any = 0;

  if (*p == '-' || *p == '+') {
    neg = (*p == '-');
    p++;
  }
  lim = neg ? (((uint64_t)1 << 63)) : (((uint64_t)1 << 63) - 1U);
  while (isdigit((unsigned char)*p)) {
    uint64_t d = (uint64_t)(unsigned char)(*p - '0');
    any = 1;
    if (acc > (lim - d) / 10U) {
      *out_end = p;
      return 0;
    }
    acc = acc * 10U + d;
    p++;
  }
  *out_end = p;
  if (!any) {
    return 0;
  }
  if (neg && acc > 0U) {
    *out_val = -(int64_t)(acc - 1U) - 1;
  } else {
    *out_val = (int64_t)acc;
  }
  return 1;
}

/**
 * @brief Parses a scalar RHS value (`?`, `$N`, `'str'`, `NULL`, integer, or
 * float) and increments `*io_param_seq` when consuming `?`.
 * @param p Cursor positioned at value start.
 * @param io_param_seq Running 1-based positional `?` counter.
 * @param out_is_param Output flag set to 1 for bound parameter.
 * @param out_param_idx Output 1-based parameter index.
 * @param out_lit_type Output inline literal type.
 * @param out_i64 Output integer literal.
 * @param out_d Output float literal.
 * @param out_s Output string literal buffer (128 bytes).
 * @param out_next Output cursor after value token.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_mem_parse_rhs_value(const char *p, size_t *io_param_seq,
                                        int *out_is_param,
                                        size_t *out_param_idx,
                                        mem_val_type_t *out_lit_type,
                                        int64_t *out_i64, double *out_d,
                                        char *out_s, const char **out_next) {
  c_orm_error_t rc;
  MEM_SKIP_WS(p);
  *out_is_param = 0;
  *out_param_idx = 0;
  *out_lit_type = MEM_VAL_NULL;
  *out_i64 = 0;
  *out_d = 0.0;
  out_s[0] = '\0';

  if (*p == '?') {
    (*io_param_seq)++;
    *out_is_param = 1;
    *out_param_idx = *io_param_seq;
    *out_next = p + 1;
    return C_ORM_OK;
  }
  if (*p == '$' && isdigit((unsigned char)p[1])) {
    size_t idx = 0;
    p++;
    while (isdigit((unsigned char)*p)) {
      idx = idx * 10 + (size_t)(*p - '0');
      p++;
    }
    if (idx > *io_param_seq) {
      *io_param_seq = idx;
    }
    *out_is_param = 1;
    *out_param_idx = idx;
    *out_next = p;
    return C_ORM_OK;
  }
  if (*p == ((char)0x27)) {
    size_t si = 0;
    p++;
    while (*p) {
      if (*p == ((char)0x27) && p[1] == ((char)0x27)) {
        if (si + 1 < 128)
          out_s[si++] = ((char)0x27);
        p += 2;
        continue;
      }
      if (*p == ((char)0x27)) {
        p++;
        break;
      }
      if (si + 1 < 128)
        out_s[si++] = *p;
      p++;
    }
    out_s[si] = '\0';
    *out_lit_type = MEM_VAL_STRING;
    *out_next = p;
    return C_ORM_OK;
  }
  {
    char tok[64];
    size_t ti = 0;
    while (*p && !isspace((unsigned char)*p) && strchr(",);", *p) == NULL) {
      if (ti + 1 < sizeof(tok)) {
        tok[ti++] = *p;
      }
      p++;
    }
    tok[ti] = '\0';
    *out_next = p;
    if (MEM_ISTARTS(tok, "NULL", 4) && tok[4] == '\0') {
      *out_lit_type = MEM_VAL_NULL;
    } else if (strchr(tok, '.') != NULL) {
      *out_lit_type = MEM_VAL_DOUBLE;
      *out_d = strtod(tok, NULL);
    } else {
      int64_t iv = 0;
      const char *ep = tok;
      int iok = (ti > 0) ? c_orm_mem_mem_calc_parse_int64(tok, &ep, &iv) : 0;
      if (iok && *ep == '\0') {
        *out_lit_type = MEM_VAL_INT64;
        *out_i64 = iv;
      } else {
        *out_lit_type = MEM_VAL_STRING;
        rc = C_ORM_STRCPY(out_s, 128, tok);
        if (rc != C_ORM_OK) {
          return rc;
        }
      }
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Parses conjunctive `WHERE col op val [AND ...]` clauses until
 * `ORDER BY`, `LIMIT`, `OFFSET`, `;`, or end-of-string.
 * @param where_start Pointer right after `WHERE`.
 * @param io_param_seq Running 1-based `?` parameter sequence counter.
 * @param q Target query structure to populate.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_mem_parse_where_clause(const char *where_start,
                                           size_t *io_param_seq,
                                           c_orm_memory_query_t *q) {
  const char *p = where_start;
  c_orm_error_t rc;
  while (*p && q->num_conds < MEM_MAX_CONDS) {
    mem_cond_t *c;
    MEM_SKIP_WS(p);
    if (!*p || *p == ';' || MEM_ISTARTS(p, "ORDER", 5) ||
        MEM_ISTARTS(p, "LIMIT", 5) || MEM_ISTARTS(p, "OFFSET", 6)) {
      break;
    }
    if (MEM_ISTARTS(p, "AND", 3) && isspace((unsigned char)p[3])) {
      p += 3;
      MEM_SKIP_WS(p);
    }
    c = &q->conds[q->num_conds];
    memset(c, 0, sizeof(*c));
    if (!c_orm_mem_mem_calc_parse_sql_ident(p, c->col_name, sizeof(c->col_name),
                                            &p)) {
      break;
    }
    MEM_SKIP_WS(p);
    if (MEM_ISTARTS(p, "IS", 2) && isspace((unsigned char)p[2])) {
      p += 2;
      MEM_SKIP_WS(p);
      if (MEM_ISTARTS(p, "NOT", 3) && isspace((unsigned char)p[3])) {
        p += 3;
        MEM_SKIP_WS(p);
        if (MEM_ISTARTS(p, "NULL", 4)) {
          p += 4;
        }
        c->op = MEM_OP_IS_NOT_NULL;
      } else {
        if (MEM_ISTARTS(p, "NULL", 4)) {
          p += 4;
        }
        c->op = MEM_OP_IS_NULL;
      }
      q->num_conds++;
      continue;
    }
    if (p[0] == '!' && p[1] == '=') {
      c->op = MEM_OP_NEQ;
      p += 2;
    } else if (p[0] == '<' && p[1] == '>') {
      c->op = MEM_OP_NEQ;
      p += 2;
    } else if (p[0] == '<' && p[1] == '=') {
      c->op = MEM_OP_LTE;
      p += 2;
    } else if (p[0] == '>' && p[1] == '=') {
      c->op = MEM_OP_GTE;
      p += 2;
    } else if (p[0] == '<') {
      c->op = MEM_OP_LT;
      p += 1;
    } else if (p[0] == '>') {
      c->op = MEM_OP_GT;
      p += 1;
    } else if (p[0] == '=') {
      c->op = MEM_OP_EQ;
      p += 1;
    } else {
      break;
    }
    rc = c_orm_mem_parse_rhs_value(p, io_param_seq, &c->is_param, &c->param_idx,
                                   &c->lit_type, &c->lit_i64, &c->lit_d,
                                   c->lit_s, &p);
    if (rc != C_ORM_OK)
      return rc;
    q->num_conds++;
  }
  return C_ORM_OK;
}

/**
 * @brief Resolves a column name to its 0-based index on `t`, falling back to
 * index 0 for `"id"` when column names were not declared via DDL/INSERT.
 * @param t Table structure.
 * @param col_name Column name to look up.
 * @param out_idx Output 0-based index.
 * @return 1 if resolved, 0 otherwise.
 */
int c_orm_mem_mem_calc_resolve_col_index(const mem_table_t *t,
                                         const char *col_name,
                                         size_t *out_idx) {
  size_t i;
  for (i = 0; i < t->num_col_names; ++i) {
    if (strcmp(t->col_names[i], col_name) == 0) {
      *out_idx = i;
      return 1;
    }
  }
  if (strcmp(col_name, "id") == 0) {
    *out_idx = 0;
    return 1;
  }
  return 0;
}

/**
 * @brief Populates `out_dec` from an unsigned 64-bit magnitude, sign, and
 * scale.
 * @param mag Unsigned base-10 magnitude.
 * @param sign 1 for negative, 0 for non-negative.
 * @param scale Fractional digit count.
 * @param out_dec Output decimal structure.
 * @return Always 1.
 */
static int mem_calc_u64_to_decimal(uint64_t mag, unsigned char sign,
                                   unsigned char scale,
                                   c_orm_decimal_t *out_dec) {
  unsigned char p = 0;
  memset(out_dec, 0, sizeof(*out_dec));
  out_dec->scale = scale;
  while (mag > 0U) {
    out_dec->digits[p++] = (unsigned char)(mag % 10U);
    mag /= 10U;
  }
  out_dec->sign = (p > 0U) ? sign : 0U;
  out_dec->precision = (p <= scale) ? (unsigned char)(scale + 1U) : p;
  return 1;
}

/**
 * @brief Converts a cell to `c_orm_decimal_t` for numeric ordering.
 * @param cell Cell to convert.
 * @param out_dec Output decimal.
 * @return 1 if convertible, or 0 otherwise.
 */
static int mem_calc_cell_to_decimal(const mem_cell_t *cell,
                                    c_orm_decimal_t *out_dec) {
  if (cell->type == MEM_VAL_DECIMAL) {
    *out_dec = cell->dec;
    return 1;
  }
  if (cell->type == MEM_VAL_INT32 || cell->type == MEM_VAL_INT64) {
    int64_t v = (cell->type == MEM_VAL_INT32) ? (int64_t)cell->i32 : cell->i64;
    unsigned char neg = (v < 0) ? 1U : 0U;
    uint64_t mag = neg ? ((uint64_t)(-(v + 1)) + 1U) : (uint64_t)v;
    return mem_calc_u64_to_decimal(mag, neg, 0U, out_dec);
  }
  if (cell->type == MEM_VAL_STRING && cell->s) {
    const char *p = cell->s;
    unsigned char neg = 0U;
    unsigned char scale = 0U;
    int seen_dot = 0;
    int seen_digit = 0;
    uint64_t mag = 0U;
    if (*p == '-') {
      neg = 1U;
      p++;
    }
    while (*p) {
      if (*p == '.' && !seen_dot) {
        seen_dot = 1;
      } else if (isdigit((unsigned char)*p)) {
        seen_digit = 1;
        mag = mag * 10U + (uint64_t)(unsigned char)(*p - '0');
        if (seen_dot) {
          scale++;
        }
      } else {
        return 0;
      }
      p++;
    }
    if (!seen_digit) {
      return 0;
    }
    return mem_calc_u64_to_decimal(mag, neg, scale, out_dec);
  }
  return 0;
}

/**
 * @brief Compares two normalized `c_orm_decimal_t` values (`< 0`, `0`, `> 0`).
 * @param a Left decimal.
 * @param b Right decimal.
 * @return `-1`, `0`, or `1`.
 */
static int mem_cmp_decimals(const c_orm_decimal_t *a,
                            const c_orm_decimal_t *b) {
  int pos;
  if (a->sign != b->sign) {
    return a->sign ? -1 : 1;
  }
  for (pos = C_ORM_DECIMAL_MAX_DIGITS - 1; pos >= -C_ORM_DECIMAL_MAX_DIGITS;
       --pos) {
    int ia = pos + (int)a->scale;
    int ib = pos + (int)b->scale;
    unsigned char da =
        (ia >= 0 && ia < C_ORM_DECIMAL_MAX_DIGITS) ? a->digits[ia] : 0U;
    unsigned char db =
        (ib >= 0 && ib < C_ORM_DECIMAL_MAX_DIGITS) ? b->digits[ib] : 0U;
    if (da != db) {
      int mag_ord = (da < db) ? -1 : 1;
      return a->sign ? -mag_ord : mag_ord;
    }
  }
  return 0;
}

/**
 * @brief Orders two `mem_cell_t` values (`< 0`, `0`, `> 0`), treating NULL
 * as ordering first.
 * @param a Left cell (may be NULL).
 * @param b Right cell (may be NULL).
 * @param out_ord Output ordering sign (`< 0`, `0`, `> 0`).
 * @return 1 if comparable, or 0 otherwise.
 */
C_ORM_EXPORT int c_orm_mem_mem_cmp_cells(const mem_cell_t *a,
                                         const mem_cell_t *b, int *out_ord) {
  int a_null = (!a || a->type == MEM_VAL_NULL);
  int b_null = (!b || b->type == MEM_VAL_NULL);

  *out_ord = 0;
  if (a_null && b_null) {
    *out_ord = 0;
    return 1;
  }
  if (a_null) {
    *out_ord = -1;
    return 1;
  }
  if (b_null) {
    *out_ord = 1;
    return 1;
  }

  if (a->type == MEM_VAL_DECIMAL || b->type == MEM_VAL_DECIMAL) {
    c_orm_decimal_t da;
    c_orm_decimal_t db_dec;
    if (mem_calc_cell_to_decimal(a, &da) &&
        mem_calc_cell_to_decimal(b, &db_dec)) {
      *out_ord = mem_cmp_decimals(&da, &db_dec);
      return 1;
    }
    return 0;
  }
  if ((a->type == MEM_VAL_INT32 || a->type == MEM_VAL_INT64) &&
      (b->type == MEM_VAL_INT32 || b->type == MEM_VAL_INT64)) {
    int64_t av = (a->type == MEM_VAL_INT32) ? (int64_t)a->i32 : a->i64;
    int64_t bv = (b->type == MEM_VAL_INT32) ? (int64_t)b->i32 : b->i64;
    *out_ord = (av < bv) ? -1 : (av > bv ? 1 : 0);
    return 1;
  }
  if ((a->type == MEM_VAL_DOUBLE || a->type == MEM_VAL_INT32 ||
       a->type == MEM_VAL_INT64) &&
      (b->type == MEM_VAL_DOUBLE || b->type == MEM_VAL_INT32 ||
       b->type == MEM_VAL_INT64)) {
    double av = (a->type == MEM_VAL_DOUBLE)
                    ? a->d
                    : (double)((a->type == MEM_VAL_INT32) ? a->i32 : a->i64);
    double bv = (b->type == MEM_VAL_DOUBLE)
                    ? b->d
                    : (double)((b->type == MEM_VAL_INT32) ? b->i32 : b->i64);
    *out_ord = (av < bv) ? -1 : (av > bv ? 1 : 0);
    return 1;
  }
  if (a->type == MEM_VAL_STRING && b->type == MEM_VAL_STRING) {
    const char *as = a->s ? a->s : "";
    const char *bs = b->s ? b->s : "";
    int ord = strcmp(as, bs);
    *out_ord = (ord < 0) ? -1 : (ord > 0 ? 1 : 0);
    return 1;
  }
  return 0;
}

/**
 * @brief Evaluates all conjunctive WHERE conditions in `q` against `row`.
 * @param q Prepared query with bound parameters.
 * @param t Table containing `row`.
 * @param row Candidate row.
 * @return 1 if `row` matches, or 0 otherwise.
 */
int c_orm_mem_mem_calc_eval_where_row(const c_orm_memory_query_t *q,
                                      const mem_table_t *t,
                                      const mem_row_t *row) {
  size_t ci;

  for (ci = 0; ci < q->num_conds; ++ci) {
    const mem_cond_t *c = &q->conds[ci];
    size_t col_idx = 0;
    const mem_cell_t *lhs = NULL;
    mem_cell_t rhs_lit;
    const mem_cell_t *rhs = NULL;
    int lhs_null;
    int ord = 0;
    int ok = 1;

    if (!c_orm_mem_mem_calc_resolve_col_index(t, c->col_name, &col_idx)) {
      return 0;
    }
    if (col_idx < row->num_cols) {
      lhs = (const mem_cell_t *)row->columns[col_idx];
    }
    lhs_null = (!lhs || lhs->type == MEM_VAL_NULL);

    if (c->op == MEM_OP_IS_NULL) {
      if (!lhs_null) {
        return 0;
      }
      continue;
    }
    if (c->op == MEM_OP_IS_NOT_NULL) {
      if (lhs_null) {
        return 0;
      }
      continue;
    }

    if (c->is_param) {
      if (c->param_idx >= 1 && c->param_idx <= MEM_MAX_PARAMS) {
        rhs = (const mem_cell_t *)q->bound_params[c->param_idx - 1];
      }
    } else {
      memset(&rhs_lit, 0, sizeof(rhs_lit));
      rhs_lit.type = c->lit_type;
      rhs_lit.i64 = c->lit_i64;
      rhs_lit.i32 = (int32_t)c->lit_i64;
      rhs_lit.d = c->lit_d;
      rhs_lit.s = (char *)(size_t)c->lit_s;
      rhs = &rhs_lit;
    }

    if (lhs_null || !rhs || rhs->type == MEM_VAL_NULL) {
      return 0;
    }

    if (!c_orm_mem_mem_cmp_cells(lhs, rhs, &ord)) {
      return 0;
    }
    if (c->op == MEM_OP_EQ) {
      ok = (ord == 0);
    } else if (c->op == MEM_OP_NEQ) {
      ok = (ord != 0);
    } else if (c->op == MEM_OP_LT) {
      ok = (ord < 0);
    } else if (c->op == MEM_OP_GT) {
      ok = (ord > 0);
    } else if (c->op == MEM_OP_LTE) {
      ok = (ord <= 0);
    } else {
      ok = (ord >= 0);
    }
    if (!ok) {
      return 0;
    }
  }
  return 1;
}

/**
 * @brief Helper to retrieve a cell from the current row.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_cell Output pointer receiving the cell.
 * @return C_ORM_OK if found, or C_ORM_ERROR_NOT_FOUND otherwise.
 */
c_orm_error_t c_orm_mem_mem_get_row_cell(c_orm_query_t *query, int index,
                                         mem_cell_t **out_cell) {
  c_orm_memory_query_t *q = (c_orm_memory_query_t *)query;
  if (!q || !q->current_row || index < 0 ||
      (size_t)index >= q->current_row->num_cols ||
      !q->current_row->columns[index]) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  *out_cell = (mem_cell_t *)q->current_row->columns[index];
  return C_ORM_OK;
}

/**
 * @brief Disconnects and frees an in-memory database instance.
 * @param db Database handle to close.
 * @return 0 on success.
 */
c_orm_error_t c_orm_mem_mem_disconnect(c_orm_db_t *db) {
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc;
  c_orm_error_t cache_rc = C_ORM_OK;
  c_orm_memory_db_t *ctx;
  LOG_DEBUG("mem_disconnect: entry");

  if (!db) {
    return C_ORM_OK;
  }
  ctx = (c_orm_memory_db_t *)db->driver_data;
  if (ctx) {
    rc = c_orm_mem_mem_table_list_free(ctx->tables);
    ctx->tables = NULL;
    frc = c_orm_mem_mem_table_list_free(ctx->tx_snapshot);
    ctx->tx_snapshot = NULL;
    if (frc != C_ORM_OK && rc == C_ORM_OK)
      rc = frc;
  }
  cache_rc = c_orm_disable_statement_caching(db);
  if (cache_rc != C_ORM_OK && rc == C_ORM_OK)
    rc = cache_rc;
  if (ctx) {
    frc = c_orm_system_free(ctx);
    if (frc != C_ORM_OK && rc == C_ORM_OK)
      rc = frc;
  }
  frc = c_orm_system_free(db);
  if (frc != C_ORM_OK && rc == C_ORM_OK)
    rc = frc;

  LOG_DEBUG("mem_disconnect: exit");
  return rc;
}
