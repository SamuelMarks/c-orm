/**
 * @file c_orm_copybook.c
 * @brief COBOL Copybook hierarchical AST parser, Level-88 condition parser,
 * byte-layout calculator, and DCLGEN binder.
 */

/* clang-format off */
#include "c_orm_copybook_internal.h"
#include "c_orm_fs.h"
#include "c_orm_log.h"
#include "c_orm_safe_crt.h"
#include "c_orm_sql.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Converts an ASCII lowercase letter to uppercase.
 * @param c Input byte.
 * @return Uppercase ASCII byte, or `c` unchanged.
 */
unsigned char c_orm_cpy_calc_to_upper(unsigned char c) {
  return (c >= 'a' && c <= 'z') ? (unsigned char)(c - ('a' - 'A')) : c;
}

/**
 * @brief Checks if `c` is an ASCII alphanumeric character.
 * @param c Input byte.
 * @return 1 if `'A'..'Z'`, `'a'..'z'`, or `'0'..'9'`, else 0.
 */
static int cpy_calc_is_alnum(unsigned char c) {
  unsigned char u = c_orm_cpy_calc_to_upper(c);
  return ((u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9')) ? 1 : 0;
}

/**
 * @brief Case-insensitive comparison treating `-` and `_` as equivalent.
 * @param a First identifier string.
 * @param b Second identifier string.
 * @return 1 when identifiers match, else 0.
 */
static int cpy_calc_ident_eq(const char *a, const char *b) {
  size_t i = 0;
  while (a[i] != '\0' && b[i] != '\0') {
    unsigned char ca = c_orm_cpy_calc_to_upper((unsigned char)a[i]);
    unsigned char cb = c_orm_cpy_calc_to_upper((unsigned char)b[i]);
    if (ca == '-') {
      ca = '_';
    }
    if (cb == '-') {
      cb = '_';
    }
    if (ca != cb) {
      return 0;
    }
    i++;
  }
  return (a[i] == '\0' && b[i] == '\0') ? 1 : 0;
}

/**
 * @brief Case-insensitive word-boundary prefix match at `pos` within `src`.
 * @param src Source buffer.
 * @param src_len Total length of `src`.
 * @param pos Starting offset in `src`.
 * @param kw Uppercase ASCII keyword to match.
 * @return 1 if matched at word boundary, else 0.
 */
int c_orm_cpy_calc_match_kw_at(const char *src, size_t src_len, size_t pos,
                               const char *kw) {
  size_t klen = strlen(kw);
  size_t i;
  if (pos + klen > src_len) {
    return 0;
  }
  for (i = 0; i < klen; ++i) {
    unsigned char c = c_orm_cpy_calc_to_upper((unsigned char)src[pos + i]);
    if (c != (unsigned char)kw[i]) {
      return 0;
    }
  }
  if (pos + klen < src_len) {
    unsigned char next = (unsigned char)src[pos + klen];
    if (cpy_calc_is_alnum(next) || next == '-' || next == '_') {
      return 0;
    }
  }
  return 1;
}

/**
 * @brief Appends a bounded byte slice to a `c_orm_string_builder_t`.
 * @param sb Target string builder.
 * @param data Pointer to characters to append.
 * @param len Number of bytes to append.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
c_orm_error_t c_orm_cpy_sb_append_n(c_orm_string_builder_t *sb,
                                    const char *data, size_t len) {
  char stack_buf[128];
  char *heap_buf = NULL;
  c_orm_error_t rc;
  if (len == 0) {
    return C_ORM_OK;
  }
  if (len < sizeof(stack_buf)) {
    memcpy(stack_buf, data, len);
    stack_buf[len] = '\0';
    return c_orm_string_builder_append(sb, stack_buf);
  }
  rc = c_orm_system_malloc(len + 1, (void **)&heap_buf);
  if (rc != C_ORM_OK) {
    return rc;
  }
  memcpy(heap_buf, data, len);
  heap_buf[len] = '\0';
  rc = c_orm_string_builder_append(sb, heap_buf);
  if (rc != C_ORM_OK) {
    c_orm_system_free(heap_buf);
    return rc;
  }
  c_orm_system_free(heap_buf);
  return C_ORM_OK;
}

/**
 * @brief Normalizes a COBOL identifier into lowercase C89 snake_case, escaping
 * C reserved words and leading digits.
 * @param cobol_name Source COBOL identifier.
 * @param out_c_name Output heap-allocated C identifier string.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_normalize_c_name(const char *cobol_name,
                                          char **out_c_name) {
  size_t len = strlen(cobol_name);
  char *buf = NULL;
  size_t i;
  size_t w = 0;
  c_orm_error_t rc;
  static const char *const c_keywords[] = {
      "auto",     "break",  "case",    "char",   "const",    "continue",
      "default",  "do",     "double",  "else",   "enum",     "extern",
      "float",    "for",    "goto",    "if",     "int",      "long",
      "register", "return", "short",   "signed", "sizeof",   "static",
      "struct",   "switch", "typedef", "union",  "unsigned", "void",
      "volatile", "while",  "bool",    "true",   "false",    NULL};

  rc = c_orm_system_malloc(len + 6, (void **)&buf);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (cobol_name[0] >= '0' && cobol_name[0] <= '9') {
    buf[w++] = 'f';
    buf[w++] = '_';
  }
  for (i = 0; i < len; ++i) {
    unsigned char c = (unsigned char)cobol_name[i];
    unsigned char u = c_orm_cpy_calc_to_upper(c);
    if (u >= 'A' && u <= 'Z') {
      buf[w++] = (char)(u + ('a' - 'A'));
    } else if (c >= '0' && c <= '9') {
      buf[w++] = (char)c;
    } else {
      buf[w++] = '_';
    }
  }
  buf[w] = '\0';
  for (i = 0; c_keywords[i] != NULL; ++i) {
    if (strcmp(buf, c_keywords[i]) == 0) {
      buf[w++] = '_';
      buf[w++] = 'v';
      buf[w] = '\0';
      break;
    }
  }
  *out_c_name = buf;
  return C_ORM_OK;
}

/**
 * @brief Normalizes a COBOL identifier into an uppercase SQL identifier (`-` to
 * `_`).
 * @param cobol_name Source COBOL identifier.
 * @param out_sql_name Output heap-allocated SQL identifier string.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_normalize_sql_name(const char *cobol_name,
                                            char **out_sql_name) {
  size_t len = strlen(cobol_name);
  char *buf = NULL;
  size_t i;
  c_orm_error_t rc;
  rc = c_orm_system_malloc(len + 1, (void **)&buf);
  if (rc != C_ORM_OK) {
    return rc;
  }
  for (i = 0; i < len; ++i) {
    unsigned char u = c_orm_cpy_calc_to_upper((unsigned char)cobol_name[i]);
    buf[i] = cpy_calc_is_alnum(u) ? (char)u : '_';
  }
  buf[len] = '\0';
  *out_sql_name = buf;
  return C_ORM_OK;
}

/**
 * @brief Generates a capitalized C89 struct tag name (e.g. `"Acct_rec"`).
 * @param cobol_name Source COBOL `01` record name.
 * @param out_struct_name Output heap-allocated C struct tag name.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_normalize_struct_name(const char *cobol_name,
                                               char **out_struct_name) {
  char *cname = NULL;
  c_orm_error_t rc;
  rc = cpy_normalize_c_name(cobol_name, &cname);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cname[0] = (char)c_orm_cpy_calc_to_upper((unsigned char)cname[0]);
  *out_struct_name = cname;
  return C_ORM_OK;
}

/**
 * @brief Recursively releases dynamic allocations inside a single
 * `c_orm_cobol_field_t` (without freeing the struct pointer itself).
 * @param field Field node whose owned allocations are freed.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t cpy_field_contents_free(c_orm_cobol_field_t *field) {
  size_t i;
  size_t j;
  c_orm_system_free(field->cobol_name);
  c_orm_system_free(field->c_name);
  c_orm_system_free(field->sql_name);
  c_orm_system_free(field->pic_raw);
  c_orm_system_free(field->default_value);
  c_orm_system_free(field->redefines_name);
  c_orm_system_free(field->renames_from);
  c_orm_system_free(field->renames_thru);
  c_orm_system_free(field->odo_field_name);
  if (field->children) {
    for (i = 0; i < field->num_children; ++i) {
      cpy_field_contents_free(&field->children[i]);
    }
    c_orm_system_free(field->children);
  }
  if (field->conditions) {
    for (i = 0; i < field->num_conditions; ++i) {
      c_orm_system_free(field->conditions[i].cobol_name);
      c_orm_system_free(field->conditions[i].c_name);
      for (j = 0; j < field->conditions[i].num_values; ++j) {
        c_orm_system_free(field->conditions[i].values[j].low_val);
        c_orm_system_free(field->conditions[i].values[j].high_val);
      }
      c_orm_system_free(field->conditions[i].values);
    }
    c_orm_system_free(field->conditions);
  }
  memset(field, 0, sizeof(*field));
  return C_ORM_OK;
}

/**
 * @brief Releases internal allocations of a `c_orm_cobol_record_t` without
 * freeing the outer pointer itself.
 * @param rec Record node to clean up.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t cpy_record_contents_free(c_orm_cobol_record_t *rec) {
  size_t i;
  c_orm_system_free(rec->record_name);
  c_orm_system_free(rec->c_struct_name);
  c_orm_system_free(rec->sql_table_name);
  c_orm_system_free(rec->sql_schema_name);
  if (rec->fields) {
    for (i = 0; i < rec->num_fields; ++i) {
      cpy_field_contents_free(&rec->fields[i]);
    }
    c_orm_system_free(rec->fields);
  }
  if (rec->standalone_fields) {
    for (i = 0; i < rec->num_standalone_fields; ++i) {
      cpy_field_contents_free(&rec->standalone_fields[i]);
    }
    c_orm_system_free(rec->standalone_fields);
  }
  if (rec->secondary_records) {
    for (i = 0; i < rec->num_secondary_records; ++i) {
      cpy_record_contents_free(&rec->secondary_records[i]);
    }
    c_orm_system_free(rec->secondary_records);
  }
  memset(rec, 0, sizeof(*rec));
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t
c_orm_copybook_record_free(c_orm_cobol_record_t *record) {
  if (!record) {
    return C_ORM_OK;
  }
  cpy_record_contents_free(record);
  return c_orm_system_free(record);
}
/**
 * @brief Parses an unsigned positive integer token (`1..65535`).
 * @param text Token text.
 * @param out_val Output parsed value.
 * @return C_ORM_OK on success, or C_ORM_ERROR_COPYBOOK_SYNTAX if not a valid
 * integer.
 */
static c_orm_error_t cpy_parse_uint_tok(const char *text, size_t *out_val) {
  size_t i = 0;
  size_t v = 0;
  while (text[i] != '\0') {
    if (text[i] < '0' || text[i] > '9') {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    v = v * 10 + (size_t)(text[i] - '0');
    if (v > 1000000UL) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    i++;
  }
  *out_val = v;
  return C_ORM_OK;
}

/**
 * @brief Checks whether a token string parses as a valid `c_orm_decimal_t`.
 * @param text Null-terminated token string.
 * @return 1 if valid decimal literal, 0 otherwise.
 */
static int cpy_calc_is_valid_decimal(const char *text) {
  c_orm_decimal_t tmp_dec;
  return (c_orm_decimal_from_str(text, &tmp_dec) == C_ORM_OK) ? 1 : 0;
}

/**
 * @brief Parses a single `VALUE` literal token into kind + canonical text.
 * @param tok Current token.
 * @param out_kind Output literal kind.
 * @param out_str Output newly allocated canonical string.
 * @return C_ORM_OK on success, C_ORM_ERROR_COPYBOOK_SYNTAX on invalid literal,
 * or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_parse_value_token(const cpy_token_t *tok,
                                           c_orm_cobol_value_kind_t *out_kind,
                                           char **out_str) {
  if (tok->kind == CPY_TOK_STRING) {
    *out_kind = C_ORM_COBOL_VALUE_STRING;
    return c_orm_strdup(tok->text, out_str);
  }
  if (tok->kind != CPY_TOK_WORD) {
    return C_ORM_ERROR_COPYBOOK_SYNTAX;
  }
  if (strcmp(tok->text, "ZERO") == 0 || strcmp(tok->text, "ZEROS") == 0 ||
      strcmp(tok->text, "ZEROES") == 0) {
    *out_kind = C_ORM_COBOL_VALUE_ZEROS;
    return c_orm_strdup("0", out_str);
  }
  if (strcmp(tok->text, "SPACE") == 0 || strcmp(tok->text, "SPACES") == 0) {
    *out_kind = C_ORM_COBOL_VALUE_SPACES;
    return c_orm_strdup(" ", out_str);
  }
  if (strcmp(tok->text, "LOW-VALUE") == 0 ||
      strcmp(tok->text, "LOW-VALUES") == 0) {
    *out_kind = C_ORM_COBOL_VALUE_LOW_VALUES;
    return c_orm_strdup("", out_str);
  }
  if (strcmp(tok->text, "HIGH-VALUE") == 0 ||
      strcmp(tok->text, "HIGH-VALUES") == 0) {
    *out_kind = C_ORM_COBOL_VALUE_HIGH_VALUES;
    return c_orm_strdup("\xFF", out_str);
  }
  if (!cpy_calc_is_valid_decimal(tok->text)) {
    return C_ORM_ERROR_COPYBOOK_SYNTAX;
  }
  *out_kind = C_ORM_COBOL_VALUE_NUMERIC;
  return c_orm_strdup(tok->text, out_str);
}

/**
 * @brief Checks if `vec->items[pos]` is any `CPY_TOK_WORD`.
 * @param vec Token stream.
 * @param pos Token index.
 * @return 1 if `pos < count` and kind is `CPY_TOK_WORD`, else 0.
 */
static int cpy_calc_tok_is_any_word(const cpy_tok_vec_t *vec, size_t pos) {
  return (pos < vec->count && vec->items[pos].kind == CPY_TOK_WORD) ? 1 : 0;
}

/**
 * @brief Checks if `vec->items[pos]` is a `CPY_TOK_WORD` equal to `kw`.
 * @param vec Token stream.
 * @param pos Token index.
 * @param kw Uppercase keyword to compare.
 * @return 1 on match, else 0.
 */
static int cpy_calc_tok_is_word(const cpy_tok_vec_t *vec, size_t pos,
                                const char *kw) {
  return (cpy_calc_tok_is_any_word(vec, pos) &&
          strcmp(vec->items[pos].text, kw) == 0)
             ? 1
             : 0;
}

/**
 * @brief Checks if `vec->items[pos]` is a `CPY_TOK_WORD` equal to `kw1` or
 * `kw2`.
 * @param vec Token stream.
 * @param pos Token index.
 * @param kw1 First uppercase keyword.
 * @param kw2 Second uppercase keyword.
 * @return 1 on match, else 0.
 */
static int cpy_calc_tok_is_word2(const cpy_tok_vec_t *vec, size_t pos,
                                 const char *kw1, const char *kw2) {
  return (cpy_calc_tok_is_word(vec, pos, kw1) ||
          cpy_calc_tok_is_word(vec, pos, kw2))
             ? 1
             : 0;
}

/**
 * @brief Appends a parsed level-`88` condition item onto `target_field`.
 * @param vec Token vector.
 * @param io_pos Input/output token cursor positioned right after `"88"`.
 * @param target_field Parent COBOL field receiving the condition.
 * @return C_ORM_OK on success, C_ORM_ERROR_COPYBOOK_SYNTAX on malformed `88`,
 * or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_parse_condition_88(const cpy_tok_vec_t *vec,
                                            size_t *io_pos,
                                            c_orm_cobol_field_t *target_field) {
  size_t pos = *io_pos;
  c_orm_cobol_condition_t cond;
  void *new_arr = NULL;
  c_orm_error_t rc;

  if (!target_field || !cpy_calc_tok_is_any_word(vec, pos)) {
    return C_ORM_ERROR_COPYBOOK_SYNTAX;
  }
  memset(&cond, 0, sizeof(cond));
  rc = c_orm_strdup(vec->items[pos].text, &cond.cobol_name);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = cpy_normalize_c_name(cond.cobol_name, &cond.c_name);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  pos++;

  if (cpy_calc_tok_is_word2(vec, pos, "VALUE", "VALUES")) {
    pos++;
    if (cpy_calc_tok_is_word2(vec, pos, "IS", "ARE")) {
      pos++;
    }
  } else {
    rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
    goto fail;
  }

  while (pos < vec->count && vec->items[pos].kind != CPY_TOK_DOT) {
    c_orm_cobol_value_kind_t lkind = C_ORM_COBOL_VALUE_NONE;
    char *lval = NULL;
    char *hval = NULL;
    int is_range = 0;
    void *new_vals = NULL;

    if (cpy_calc_tok_is_word(vec, pos, "ALL")) {
      pos++;
      if (pos >= vec->count) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto fail;
      }
    }
    rc = cpy_parse_value_token(&vec->items[pos], &lkind, &lval);
    if (rc != C_ORM_OK) {
      goto fail;
    }
    pos++;

    if (cpy_calc_tok_is_word2(vec, pos, "THRU", "THROUGH")) {
      c_orm_cobol_value_kind_t hkind = C_ORM_COBOL_VALUE_NONE;
      pos++;
      if (pos >= vec->count) {
        c_orm_system_free(lval);
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto fail;
      }
      rc = cpy_parse_value_token(&vec->items[pos], &hkind, &hval);
      if (rc != C_ORM_OK) {
        c_orm_system_free(lval);
        goto fail;
      }
      is_range = 1;
      pos++;
    }

    rc = c_orm_system_realloc(
        cond.values, (cond.num_values + 1) * sizeof(c_orm_cobol_value_range_t),
        &new_vals);
    if (rc != C_ORM_OK) {
      c_orm_system_free(lval);
      c_orm_system_free(hval);
      goto fail;
    }
    cond.values = (c_orm_cobol_value_range_t *)new_vals;
    cond.values[cond.num_values].is_range = is_range;
    cond.values[cond.num_values].is_numeric =
        (lkind == C_ORM_COBOL_VALUE_NUMERIC || lkind == C_ORM_COBOL_VALUE_ZEROS)
            ? 1
            : 0;
    cond.values[cond.num_values].low_val = lval;
    cond.values[cond.num_values].high_val = hval;
    cond.num_values++;
  }

  if (cond.num_values == 0 || pos >= vec->count) {
    rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
    goto fail;
  }
  pos++;

  rc = c_orm_system_realloc(target_field->conditions,
                            (target_field->num_conditions + 1) *
                                sizeof(c_orm_cobol_condition_t),
                            &new_arr);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  target_field->conditions = (c_orm_cobol_condition_t *)new_arr;
  target_field->conditions[target_field->num_conditions] = cond;
  target_field->num_conditions++;
  *io_pos = pos;
  return C_ORM_OK;

fail:
  c_orm_system_free(cond.cobol_name);
  c_orm_system_free(cond.c_name);
  if (cond.values) {
    size_t vi;
    for (vi = 0; vi < cond.num_values; ++vi) {
      c_orm_system_free(cond.values[vi].low_val);
      c_orm_system_free(cond.values[vi].high_val);
    }
    c_orm_system_free(cond.values);
  }
  return rc;
}

/**
 * @brief Checks if `word` is a COBOL clause keyword indicating an unnamed
 * implicit `FILLER` item.
 * @param word Uppercase token string.
 * @return 1 if `word` starts a clause, else 0.
 */
static int cpy_calc_is_clause_starter(const char *word) {
  static const char *const starters[] = {"PIC",       "PICTURE", "USAGE",
                                         "COMP",      "COMP-3",  "VALUE",
                                         "REDEFINES", "OCCURS",  NULL};
  size_t i;
  for (i = 0; starters[i] != NULL; ++i) {
    if (strcmp(word, starters[i]) == 0) {
      return 1;
    }
  }
  return 0;
}

/**
 * @brief Parses a single COBOL data description entry (`01..49`, `66`, or `77`)
 * up to and including its terminating `.` token.
 * @param vec Lexical token stream.
 * @param io_pos Input/output token index (positioned at level token on entry).
 * @param level Parsed numeric level (`1..49`, `66`, or `77`).
 * @param filler_seq Monotonic counter used to synthesize unique C names for
 * `FILLER` fields.
 * @param out_field Output populated `c_orm_cobol_field_t`.
 * @return C_ORM_OK on success, C_ORM_ERROR_COPYBOOK_SYNTAX on invalid syntax,
 * or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_parse_field_entry(const cpy_tok_vec_t *vec,
                                           size_t *io_pos, int level,
                                           size_t *filler_seq,
                                           c_orm_cobol_field_t *out_field) {
  size_t pos = *io_pos + 1;
  int has_explicit_usage = 0;
  int is_starter = 0;
  c_orm_error_t rc;

  memset(out_field, 0, sizeof(*out_field));
  out_field->level = level;
  out_field->usage = C_ORM_COBOL_USAGE_DISPLAY;

  if (pos >= vec->count) {
    return C_ORM_ERROR_COPYBOOK_SYNTAX;
  }

  /* Field name or implicit/explicit FILLER */
  if (vec->items[pos].kind == CPY_TOK_WORD) {
    is_starter = cpy_calc_is_clause_starter(vec->items[pos].text);
  }
  if (vec->items[pos].kind == CPY_TOK_WORD && !is_starter) {
    if (strcmp(vec->items[pos].text, "FILLER") == 0) {
      out_field->is_filler = 1;
    }
    rc = c_orm_strdup(vec->items[pos].text, &out_field->cobol_name);
    if (rc != C_ORM_OK) {
      return rc;
    }
    pos++;
  } else {
    if (level == 1 || level == 66 || level == 77) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    out_field->is_filler = 1;
    rc = c_orm_strdup("FILLER", &out_field->cobol_name);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  if (out_field->is_filler) {
    char fbuf[48];
    (*filler_seq)++;
    rc = C_ORM_SPRINTF(fbuf, sizeof(fbuf), "filler_" C_ORM_FMT_SIZE_T,
                       C_ORM_CAST_SIZE_T(*filler_seq));
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_strdup(fbuf, &out_field->c_name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = cpy_normalize_sql_name(fbuf, &out_field->sql_name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = cpy_normalize_c_name(out_field->cobol_name, &out_field->c_name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = cpy_normalize_sql_name(out_field->cobol_name, &out_field->sql_name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  /* Level 66 RENAMES <from> [THRU|THROUGH <thru>]. */
  if (level == 66) {
    if (!cpy_calc_tok_is_word(vec, pos, "RENAMES")) {
      rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
      goto cleanup;
    }
    pos++;
    if (!cpy_calc_tok_is_any_word(vec, pos)) {
      rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
      goto cleanup;
    }
    rc = c_orm_strdup(vec->items[pos].text, &out_field->renames_from);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    pos++;
    if (cpy_calc_tok_is_word2(vec, pos, "THRU", "THROUGH")) {
      pos++;
      if (!cpy_calc_tok_is_any_word(vec, pos)) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      rc = c_orm_strdup(vec->items[pos].text, &out_field->renames_thru);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      pos++;
    }
    if (pos >= vec->count || vec->items[pos].kind != CPY_TOK_DOT) {
      rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
      goto cleanup;
    }
    *io_pos = pos + 1;
    return C_ORM_OK;
  }

  /* Parse clauses until terminating CPY_TOK_DOT */
  while (pos < vec->count && vec->items[pos].kind != CPY_TOK_DOT) {
    const cpy_token_t *t = &vec->items[pos];
    if (t->kind != CPY_TOK_WORD) {
      rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
      goto cleanup;
    }

    if (strcmp(t->text, "IS") == 0) {
      pos++;
      continue;
    }
    if (strcmp(t->text, "REDEFINES") == 0) {
      pos++;
      if (!cpy_calc_tok_is_any_word(vec, pos) ||
          out_field->redefines_name != NULL) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      rc = c_orm_strdup(vec->items[pos].text, &out_field->redefines_name);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      pos++;
      continue;
    }
    if (strcmp(t->text, "PIC") == 0 || strcmp(t->text, "PICTURE") == 0) {
      pos++;
      if (vec->items[pos].kind != CPY_TOK_PIC_STR ||
          out_field->pic_raw != NULL) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      rc = c_orm_strdup(vec->items[pos].text, &out_field->pic_raw);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      rc = c_orm_cpy_analyze_pic(out_field->pic_raw, out_field);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      if (out_field->pic_category == C_ORM_COBOL_PIC_NATIONAL &&
          !has_explicit_usage) {
        out_field->usage = C_ORM_COBOL_USAGE_DISPLAY_1;
      }
      pos++;
      continue;
    }
    if (strcmp(t->text, "USAGE") == 0) {
      pos++;
      if (cpy_calc_tok_is_word(vec, pos, "IS")) {
        pos++;
      }
      continue;
    }
    if (strcmp(t->text, "DISPLAY") == 0) {
      out_field->usage = C_ORM_COBOL_USAGE_DISPLAY;
      has_explicit_usage = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "DISPLAY-1") == 0 || strcmp(t->text, "NATIONAL") == 0) {
      out_field->usage = C_ORM_COBOL_USAGE_DISPLAY_1;
      has_explicit_usage = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "COMP") == 0 || strcmp(t->text, "COMPUTATIONAL") == 0 ||
        strcmp(t->text, "COMP-4") == 0 ||
        strcmp(t->text, "COMPUTATIONAL-4") == 0 ||
        strcmp(t->text, "BINARY") == 0) {
      out_field->usage = C_ORM_COBOL_USAGE_COMP;
      has_explicit_usage = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "COMP-5") == 0 ||
        strcmp(t->text, "COMPUTATIONAL-5") == 0) {
      out_field->usage = C_ORM_COBOL_USAGE_COMP_5;
      has_explicit_usage = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "COMP-1") == 0 ||
        strcmp(t->text, "COMPUTATIONAL-1") == 0) {
      out_field->usage = C_ORM_COBOL_USAGE_COMP_1;
      has_explicit_usage = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "COMP-2") == 0 ||
        strcmp(t->text, "COMPUTATIONAL-2") == 0) {
      out_field->usage = C_ORM_COBOL_USAGE_COMP_2;
      has_explicit_usage = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "COMP-3") == 0 ||
        strcmp(t->text, "COMPUTATIONAL-3") == 0 ||
        strcmp(t->text, "PACKED-DECIMAL") == 0) {
      out_field->usage = C_ORM_COBOL_USAGE_COMP_3;
      has_explicit_usage = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "SIGN") == 0) {
      pos++;
      if (cpy_calc_tok_is_word(vec, pos, "IS")) {
        pos++;
      }
      if (!cpy_calc_tok_is_any_word(vec, pos)) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      if (strcmp(vec->items[pos].text, "LEADING") == 0) {
        out_field->sign_leading = 1;
        pos++;
      } else if (strcmp(vec->items[pos].text, "TRAILING") == 0) {
        out_field->sign_leading = 0;
        pos++;
      } else {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      if (cpy_calc_tok_is_word(vec, pos, "SEPARATE")) {
        out_field->sign_separate = 1;
        pos++;
        if (cpy_calc_tok_is_word(vec, pos, "CHARACTER")) {
          pos++;
        }
      }
      continue;
    }
    if (strcmp(t->text, "SYNC") == 0 || strcmp(t->text, "SYNCHRONIZED") == 0) {
      out_field->is_synchronized = 1;
      pos++;
      if (cpy_calc_tok_is_word2(vec, pos, "LEFT", "RIGHT")) {
        pos++;
      }
      continue;
    }
    if (strcmp(t->text, "JUST") == 0 || strcmp(t->text, "JUSTIFIED") == 0) {
      out_field->is_justified_right = 1;
      pos++;
      if (cpy_calc_tok_is_word(vec, pos, "RIGHT")) {
        pos++;
      }
      continue;
    }
    if (strcmp(t->text, "BLANK") == 0) {
      pos++;
      if (cpy_calc_tok_is_word(vec, pos, "WHEN")) {
        pos++;
      }
      if (!(cpy_calc_tok_is_word2(vec, pos, "ZERO", "ZEROS") ||
            cpy_calc_tok_is_word(vec, pos, "ZEROES"))) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      out_field->is_blank_when_zero = 1;
      pos++;
      continue;
    }
    if (strcmp(t->text, "VALUE") == 0 || strcmp(t->text, "VALUES") == 0) {
      pos++;
      if (cpy_calc_tok_is_word2(vec, pos, "IS", "ARE")) {
        pos++;
      }
      if (cpy_calc_tok_is_word(vec, pos, "ALL")) {
        pos++;
      }
      if (pos >= vec->count || out_field->default_value != NULL) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      rc = cpy_parse_value_token(&vec->items[pos], &out_field->value_kind,
                                 &out_field->default_value);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      pos++;
      continue;
    }
    if (strcmp(t->text, "OCCURS") == 0) {
      size_t first_n = 0;
      if (out_field->has_occurs) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      pos++;
      if (!cpy_calc_tok_is_any_word(vec, pos)) {
        rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
        goto cleanup;
      }
      rc = cpy_parse_uint_tok(vec->items[pos].text, &first_n);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      pos++;
      if (cpy_calc_tok_is_word(vec, pos, "TO")) {
        size_t max_n = 0;
        pos++;
        if (!cpy_calc_tok_is_any_word(vec, pos)) {
          rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
          goto cleanup;
        }
        rc = cpy_parse_uint_tok(vec->items[pos].text, &max_n);
        if (rc != C_ORM_OK) {
          goto cleanup;
        }
        if (max_n == 0 || first_n > max_n) {
          rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
          goto cleanup;
        }
        out_field->min_occurs = first_n;
        out_field->max_occurs = max_n;
        pos++;
      } else {
        if (first_n == 0) {
          rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
          goto cleanup;
        }
        out_field->min_occurs = first_n;
        out_field->max_occurs = first_n;
      }
      out_field->has_occurs = 1;
      if (cpy_calc_tok_is_word(vec, pos, "TIMES")) {
        pos++;
      }
      if (cpy_calc_tok_is_word(vec, pos, "DEPENDING")) {
        pos++;
        if (cpy_calc_tok_is_word(vec, pos, "ON")) {
          pos++;
        }
        if (!cpy_calc_tok_is_any_word(vec, pos)) {
          rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
          goto cleanup;
        }
        rc = c_orm_strdup(vec->items[pos].text, &out_field->odo_field_name);
        if (rc != C_ORM_OK) {
          goto cleanup;
        }
        pos++;
      }
      /* Skip optional ASCENDING/DESCENDING KEY and INDEXED BY subclauses */
      for (;;) {
        if (cpy_calc_tok_is_word(vec, pos, "INDEXED")) {
          pos++;
          if (cpy_calc_tok_is_word(vec, pos, "BY")) {
            pos++;
          }
          if (cpy_calc_tok_is_any_word(vec, pos)) {
            pos++;
          }
        } else if (cpy_calc_tok_is_word2(vec, pos, "ASCENDING", "DESCENDING")) {
          pos++;
          if (cpy_calc_tok_is_word(vec, pos, "KEY")) {
            pos++;
          }
          if (cpy_calc_tok_is_word(vec, pos, "IS")) {
            pos++;
          }
          if (cpy_calc_tok_is_any_word(vec, pos)) {
            pos++;
          }
        } else {
          break;
        }
      }
      continue;
    }

    rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
    goto cleanup;
  }

  if (pos >= vec->count) {
    rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
    goto cleanup;
  }
  *io_pos = pos + 1;
  return C_ORM_OK;

cleanup:
  cpy_field_contents_free(out_field);
  return rc;
}

/**
 * @brief Resolves a `cpy_group_frame_t` on the nesting stack into a live
 * children array pointer and child count pointer.
 * @param rec Current `01` record.
 * @param stack Group frame stack.
 * @param frame_idx Index in `stack`.
 * @param out_arr Output pointer to children array pointer.
 * @param out_cnt Output pointer to children count.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t cpy_resolve_frame_children(c_orm_cobol_record_t *rec,
                                                const cpy_group_frame_t *stack,
                                                size_t frame_idx,
                                                c_orm_cobol_field_t ***out_arr,
                                                size_t **out_cnt) {
  size_t path[50];
  size_t depth = 0;
  size_t cur = frame_idx;
  c_orm_cobol_field_t **arr = &rec->fields;
  size_t *cnt = &rec->num_fields;
  c_orm_cobol_field_t *self_node = NULL;
  size_t k;

  while (stack[cur].parent_frame != (size_t)-1) {
    path[depth++] = stack[cur].field_idx;
    cur = stack[cur].parent_frame;
  }
  for (k = depth; k > 0; --k) {
    self_node = &(*arr)[path[k - 1]];
    arr = &self_node->children;
    cnt = &self_node->num_children;
  }
  *out_arr = arr;
  *out_cnt = cnt;
  return C_ORM_OK;
}

/**
 * @brief Recursively validates elementary vs group `PIC` rules, propagates
 * group `USAGE`, and detects IBM Db2 `DCLGEN` `49`-level `VARCHAR`/`VARGRAPHIC`
 * group pairs.
 * @param fields Array of sibling fields.
 * @param count Number of sibling fields.
 * @param inherited_usage Group `USAGE` inherited from enclosing group.
 * @return C_ORM_OK on success, or C_ORM_ERROR_COPYBOOK_SYNTAX on invalid item.
 */
static c_orm_error_t cpy_finalize_tree(c_orm_cobol_field_t *fields,
                                       size_t count,
                                       c_orm_cobol_usage_t inherited_usage) {
  size_t i;
  c_orm_error_t rc;
  for (i = 0; i < count; ++i) {
    c_orm_cobol_field_t *f = &fields[i];
    if (f->level == 66) {
      continue;
    }
    if (f->usage == C_ORM_COBOL_USAGE_DISPLAY &&
        f->pic_category != C_ORM_COBOL_PIC_NATIONAL &&
        inherited_usage != C_ORM_COBOL_USAGE_DISPLAY) {
      f->usage = inherited_usage;
    }
    if (f->num_children > 0) {
      if (f->pic_raw != NULL) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      rc = cpy_finalize_tree(f->children, f->num_children, f->usage);
      if (rc != C_ORM_OK) {
        return rc;
      }
      /* Detect IBM Db2 DCLGEN 49-level VARCHAR / VARGRAPHIC pair */
      if (f->num_children == 2 && f->children[0].level == 49 &&
          f->children[1].level == 49 &&
          f->children[0].pic_category == C_ORM_COBOL_PIC_NUMERIC &&
          f->children[0].frac_digits == 0 && f->children[0].total_digits <= 4 &&
          (f->children[0].usage == C_ORM_COBOL_USAGE_COMP ||
           f->children[0].usage == C_ORM_COBOL_USAGE_COMP_5) &&
          (f->children[1].pic_category == C_ORM_COBOL_PIC_ALPHANUMERIC ||
           f->children[1].pic_category == C_ORM_COBOL_PIC_NATIONAL)) {
        f->is_dclgen_varchar = 1;
        f->is_dclgen_vargraphic =
            (f->children[1].pic_category == C_ORM_COBOL_PIC_NATIONAL) ? 1 : 0;
        f->dclgen_max_chars = f->children[1].display_length;
      }
    } else {
      if (f->pic_raw == NULL && f->usage != C_ORM_COBOL_USAGE_COMP_1 &&
          f->usage != C_ORM_COBOL_USAGE_COMP_2) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Searches a field array recursively for a matching COBOL, C, or SQL
 * identifier.
 * @param fields Field array to search.
 * @param count Number of elements in `fields`.
 * @param name Identifier to find.
 * @param out_found Output matched field pointer, or NULL.
 * @return 1 when a match is found, 0 otherwise.
 */
static int cpy_calc_find_field_rec(const c_orm_cobol_field_t *fields,
                                   size_t count, const char *name,
                                   const c_orm_cobol_field_t **out_found) {
  size_t i;
  for (i = 0; i < count; ++i) {
    if (cpy_calc_ident_eq(fields[i].cobol_name, name) ||
        cpy_calc_ident_eq(fields[i].c_name, name)) {
      *out_found = &fields[i];
      return 1;
    }
    if (fields[i].num_children > 0) {
      if (cpy_calc_find_field_rec(fields[i].children, fields[i].num_children,
                                  name, out_found)) {
        return 1;
      }
    }
  }
  return 0;
}

/**
 * @brief Searches a mutable field array recursively for a matching COBOL, C, or
 * SQL identifier without casting away `const`.
 * @param fields Mutable field array to search.
 * @param count Number of elements in `fields`.
 * @param name Identifier to find.
 * @param out_found Output matched mutable field pointer, or NULL.
 * @return 1 when a match is found, 0 otherwise.
 */
static int cpy_calc_find_field_mut_rec(c_orm_cobol_field_t *fields,
                                       size_t count, const char *name,
                                       c_orm_cobol_field_t **out_found) {
  size_t i;
  for (i = 0; i < count; ++i) {
    if (cpy_calc_ident_eq(fields[i].cobol_name, name) ||
        cpy_calc_ident_eq(fields[i].c_name, name)) {
      *out_found = &fields[i];
      return 1;
    }
    if (fields[i].num_children > 0) {
      if (cpy_calc_find_field_mut_rec(
              fields[i].children, fields[i].num_children, name, out_found)) {
        return 1;
      }
    }
  }
  return 0;
}

C_ORM_EXPORT c_orm_error_t
c_orm_copybook_find_field(const c_orm_cobol_record_t *rec, const char *name,
                          const c_orm_cobol_field_t **out_field) {
  const c_orm_cobol_field_t *found = NULL;
  int found_flag;
  if (!rec || !name || !out_field) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_field = NULL;
  found_flag =
      cpy_calc_find_field_rec(rec->fields, rec->num_fields, name, &found);
  if (!found_flag && rec->standalone_fields) {
    found_flag = cpy_calc_find_field_rec(
        rec->standalone_fields, rec->num_standalone_fields, name, &found);
  }
  if (!found_flag) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  *out_field = found;
  return C_ORM_OK;
}

/**
 * @brief Computes wire byte length of a single occurrence of an elementary
 * field.
 * @param f Elementary COBOL field.
 * @param out_bytes Output single-element wire size in bytes.
 * @return C_ORM_OK on success, or C_ORM_ERROR_COPYBOOK_SYNTAX if invalid.
 */
static c_orm_error_t cpy_elementary_byte_size(const c_orm_cobol_field_t *f,
                                              size_t *out_bytes) {
  switch (f->usage) {
  case C_ORM_COBOL_USAGE_COMP_1:
    *out_bytes = 4;
    return C_ORM_OK;
  case C_ORM_COBOL_USAGE_COMP_2:
    *out_bytes = 8;
    return C_ORM_OK;
  case C_ORM_COBOL_USAGE_COMP:
  case C_ORM_COBOL_USAGE_COMP_5:
    if (f->pic_category != C_ORM_COBOL_PIC_NUMERIC || f->total_digits > 18) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    return c_orm_cobol_comp_byte_len(f->total_digits, out_bytes);
  case C_ORM_COBOL_USAGE_COMP_3:
    if (f->pic_category != C_ORM_COBOL_PIC_NUMERIC) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    return c_orm_decimal_comp3_byte_len(f->total_digits, out_bytes);
  case C_ORM_COBOL_USAGE_DISPLAY_1:
    *out_bytes = f->display_length * 2;
    return C_ORM_OK;
  default:
    if (f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
      *out_bytes = (size_t)f->total_digits +
                   ((f->is_signed && f->sign_separate) ? 1U : 0U);
      return C_ORM_OK;
    }
    if (f->pic_category == C_ORM_COBOL_PIC_NATIONAL) {
      *out_bytes = f->display_length * 2;
      return C_ORM_OK;
    }
    *out_bytes = f->display_length;
    return C_ORM_OK;
  }
}

/**
 * @brief Computes recursive byte offsets, single-element byte widths, total
 * `OCCURS` byte widths, `REDEFINES` sibling targets, and `66 RENAMES` spans.
 * @param rec Enclosing `01` record (used for `ODO` and `RENAMES` lookup).
 * @param siblings Array of sibling fields at current group level.
 * @param count Number of fields in `siblings`.
 * @param base_offset Starting 0-based record offset of this group.
 * @param out_group_size Output total byte span of this sibling list.
 * @return C_ORM_OK on success, or C_ORM_ERROR_COPYBOOK_SYNTAX on unresolved
 * `REDEFINES`, `RENAMES`, or `OCCURS DEPENDING ON` target.
 */
static c_orm_error_t cpy_compute_layout(const c_orm_cobol_record_t *rec,
                                        c_orm_cobol_field_t *siblings,
                                        size_t count, size_t base_offset,
                                        size_t *out_group_size) {
  size_t cur_rel = 0;
  size_t i;
  c_orm_error_t rc;

  for (i = 0; i < count; ++i) {
    c_orm_cobol_field_t *f = &siblings[i];
    size_t start_offset = base_offset + cur_rel;

    if (f->odo_field_name) {
      const c_orm_cobol_field_t *odo_target = NULL;
      if (c_orm_copybook_find_field(rec, f->odo_field_name, &odo_target) !=
          C_ORM_OK) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      if (odo_target->pic_category != C_ORM_COBOL_PIC_NUMERIC) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
    }

    if (f->level == 66) {
      const c_orm_cobol_field_t *from_f = NULL;
      const c_orm_cobol_field_t *thru_f = NULL;
      if (c_orm_copybook_find_field(rec, f->renames_from, &from_f) !=
          C_ORM_OK) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      f->byte_offset = from_f->byte_offset;
      if (f->renames_thru) {
        if (c_orm_copybook_find_field(rec, f->renames_thru, &thru_f) !=
            C_ORM_OK) {
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        if (thru_f->byte_offset < from_f->byte_offset) {
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        f->element_byte_size = (thru_f->byte_offset + thru_f->total_byte_size) -
                               from_f->byte_offset;
      } else {
        f->element_byte_size = from_f->total_byte_size;
      }
      f->total_byte_size = f->element_byte_size;
      continue;
    }

    if (f->redefines_name) {
      size_t j;
      c_orm_cobol_field_t *target = NULL;
      for (j = 0; j < i; ++j) {
        if (strcmp(siblings[j].cobol_name, f->redefines_name) == 0 &&
            !siblings[j].is_filler) {
          target = &siblings[j];
          break;
        }
      }
      if (!target) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      f->redefines_target = target;
      start_offset = target->byte_offset;
    } else if (f->is_synchronized && f->num_children == 0) {
      size_t elem_sz = 0;
      size_t align = 1;
      rc = cpy_elementary_byte_size(f, &elem_sz);
      if (rc != C_ORM_OK) {
        return rc;
      }
      if (f->usage == C_ORM_COBOL_USAGE_COMP ||
          f->usage == C_ORM_COBOL_USAGE_COMP_5 ||
          f->usage == C_ORM_COBOL_USAGE_COMP_1 ||
          f->usage == C_ORM_COBOL_USAGE_COMP_2) {
        align = (elem_sz >= 4) ? 4 : 2;
      }
      if (align > 1 && (start_offset % align) != 0) {
        size_t pad = align - (start_offset % align);
        cur_rel += pad;
        start_offset += pad;
      }
    }

    f->byte_offset = start_offset;
    if (f->num_children > 0) {
      size_t grp_sz = 0;
      rc = cpy_compute_layout(rec, f->children, f->num_children, start_offset,
                              &grp_sz);
      if (rc != C_ORM_OK) {
        return rc;
      }
      f->element_byte_size = grp_sz;
    } else {
      rc = cpy_elementary_byte_size(f, &f->element_byte_size);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }

    f->total_byte_size =
        f->element_byte_size * (f->has_occurs ? f->max_occurs : 1U);
    if (f->redefines_target) {
      size_t redef_end = (f->byte_offset - base_offset) + f->total_byte_size;
      if (redef_end > cur_rel) {
        cur_rel = redef_end;
      }
    } else {
      cur_rel += f->total_byte_size;
    }
  }

  *out_group_size = cur_rel;
  return C_ORM_OK;
}

/**
 * @brief Applies column constraints (`NOT NULL`, `PRIMARY KEY`, `FOR BIT DATA`)
 * from an embedded `EXEC SQL DECLARE` table onto matching fields in `rec`.
 * @param rec Target COBOL record AST.
 * @param sql_tbl Parsed SQL `DECLARE ... TABLE` metadata.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t cpy_bind_sql_metadata(c_orm_cobol_record_t *rec,
                                           struct sql_table_t *sql_tbl) {
  size_t i;
  for (i = 0; i < sql_tbl->n_columns; ++i) {
    const struct sql_column_t *sc = &sql_tbl->columns[i];
    c_orm_cobol_field_t *target = NULL;
    size_t k;
    int is_nn = 0;
    int is_pk = 0;
    int found_mut;

    found_mut = cpy_calc_find_field_mut_rec(rec->fields, rec->num_fields,
                                            sc->name, &target);
    if (!found_mut) {
      /* Also match prefixed DCLGEN host fields such as ACCT-ID <-> ID */
      size_t fi;
      for (fi = 0; fi < rec->num_fields; ++fi) {
        size_t slen = strlen(sc->name);
        size_t flen = strlen(rec->fields[fi].sql_name);
        if (flen > slen && rec->fields[fi].sql_name[flen - slen - 1] == '_') {
          if (cpy_calc_ident_eq(rec->fields[fi].sql_name + (flen - slen),
                                sc->name)) {
            target = &rec->fields[fi];
            break;
          }
        }
      }
    }
    if (!target) {
      continue;
    }
    for (k = 0; k < sc->n_constraints; ++k) {
      if (sc->constraints[k].type == SQL_CONSTRAINT_NOT_NULL) {
        is_nn = 1;
      } else if (sc->constraints[k].type == SQL_CONSTRAINT_PRIMARY_KEY) {
        is_pk = 1;
        is_nn = 1;
      }
    }
    /* Check table-level PRIMARY KEY (col) */
    for (k = 0; k < sql_tbl->n_table_constraints; ++k) {
      if (sql_tbl->table_constraints[k].type == SQL_CONSTRAINT_PRIMARY_KEY) {
        size_t ci;
        for (ci = 0; ci < sql_tbl->table_constraints[k].n_columns; ++ci) {
          if (cpy_calc_ident_eq(sql_tbl->table_constraints[k].columns[ci],
                                sc->name)) {
            is_pk = 1;
            is_nn = 1;
          }
        }
      }
    }
    target->has_sql_decl = 1;
    target->sql_not_null = is_nn;
    target->sql_is_pk = is_pk;
    target->sql_for_bit_data = sc->is_for_bit_data;
  }
  sql_table_free(sql_tbl);
  c_orm_system_free(sql_tbl);
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_parse_string(
    const char *cpy_source, c_orm_cobol_format_t format,
    const c_orm_cobol_replace_pair_t *replacements, size_t num_replacements,
    c_orm_cobol_record_t **out_record) {
  char *norm = NULL;
  char *cobol_only = NULL;
  char *sql_schema = NULL;
  struct sql_table_t *sql_tbl = NULL;
  cpy_tok_vec_t tokens;
  c_orm_cobol_record_t *primary = NULL;
  c_orm_cobol_record_t *cur_rec = NULL;
  cpy_group_frame_t stack[52];
  size_t stack_len = 0;
  c_orm_cobol_field_t *last_field_for_88 = NULL;
  size_t pos = 0;
  size_t filler_seq = 0;
  c_orm_error_t rc;

  if (!cpy_source || !out_record) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_record = NULL;
  memset(&tokens, 0, sizeof(tokens));

  rc = c_orm_cpy_normalize_source(cpy_source, format, replacements,
                                  num_replacements, &norm);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_cpy_extract_exec_sql(norm, &cobol_only, &sql_schema, &sql_tbl);
  if (rc != C_ORM_OK) {
    c_orm_system_free(norm);
    return rc;
  }
  c_orm_system_free(norm);
  rc = c_orm_cpy_lex_source(cobol_only, &tokens);
  if (rc != C_ORM_OK) {
    c_orm_system_free(cobol_only);
    goto cleanup;
  }
  c_orm_system_free(cobol_only);
  if (tokens.count == 0) {
    rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
    goto cleanup;
  }

  while (pos < tokens.count) {
    size_t lvl_u = 0;
    int level;
    c_orm_cobol_field_t parsed_f;

    if (tokens.items[pos].kind == CPY_TOK_DOT) {
      pos++;
      continue;
    }
    if (tokens.items[pos].kind != CPY_TOK_WORD) {
      rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
      goto cleanup;
    }
    rc = cpy_parse_uint_tok(tokens.items[pos].text, &lvl_u);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    level = (int)lvl_u;

    if (level == 88) {
      pos++;
      rc = cpy_parse_condition_88(&tokens, &pos, last_field_for_88);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      continue;
    }

    if (!((level >= 1 && level <= 49) || level == 66 || level == 77)) {
      rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
      goto cleanup;
    }

    rc = cpy_parse_field_entry(&tokens, &pos, level, &filler_seq, &parsed_f);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }

    if (level == 77) {
      void *new_sf = NULL;
      if (!primary) {
        rc = c_orm_system_calloc(1, sizeof(c_orm_cobol_record_t),
                                 (void **)&primary);
        if (rc != C_ORM_OK) {
          cpy_field_contents_free(&parsed_f);
          goto cleanup;
        }
      }
      rc = c_orm_system_realloc(primary->standalone_fields,
                                (primary->num_standalone_fields + 1) *
                                    sizeof(c_orm_cobol_field_t),
                                &new_sf);
      if (rc != C_ORM_OK) {
        cpy_field_contents_free(&parsed_f);
        goto cleanup;
      }
      primary->standalone_fields = (c_orm_cobol_field_t *)new_sf;
      primary->standalone_fields[primary->num_standalone_fields] = parsed_f;
      last_field_for_88 =
          &primary->standalone_fields[primary->num_standalone_fields];
      primary->num_standalone_fields++;
      continue;
    }

    if (level == 1) {
      if (!primary || !primary->record_name) {
        if (!primary) {
          rc = c_orm_system_calloc(1, sizeof(c_orm_cobol_record_t),
                                   (void **)&primary);
          if (rc != C_ORM_OK) {
            cpy_field_contents_free(&parsed_f);
            goto cleanup;
          }
        }
        cur_rec = primary;
      } else {
        void *new_sec = NULL;
        rc = c_orm_system_realloc(primary->secondary_records,
                                  (primary->num_secondary_records + 1) *
                                      sizeof(c_orm_cobol_record_t),
                                  &new_sec);
        if (rc != C_ORM_OK) {
          cpy_field_contents_free(&parsed_f);
          goto cleanup;
        }
        primary->secondary_records = (c_orm_cobol_record_t *)new_sec;
        cur_rec = &primary->secondary_records[primary->num_secondary_records];
        memset(cur_rec, 0, sizeof(*cur_rec));
        primary->num_secondary_records++;
      }

      rc = c_orm_strdup(parsed_f.cobol_name, &cur_rec->record_name);
      if (rc != C_ORM_OK) {
        cpy_field_contents_free(&parsed_f);
        goto cleanup;
      }
      rc = cpy_normalize_struct_name(parsed_f.cobol_name,
                                     &cur_rec->c_struct_name);
      if (rc != C_ORM_OK) {
        cpy_field_contents_free(&parsed_f);
        goto cleanup;
      }
      if (cur_rec == primary && sql_tbl) {
        rc = cpy_normalize_sql_name(sql_tbl->name, &cur_rec->sql_table_name);
        if (rc != C_ORM_OK) {
          cpy_field_contents_free(&parsed_f);
          goto cleanup;
        }
      } else {
        rc = cpy_normalize_sql_name(parsed_f.cobol_name,
                                    &cur_rec->sql_table_name);
        if (rc != C_ORM_OK) {
          cpy_field_contents_free(&parsed_f);
          goto cleanup;
        }
      }

      /* If the 01 item itself is elementary (has PIC), store it as single
       * child; otherwise push 01 group root on stack */
      stack_len = 0;
      stack[0].level = 1;
      stack[0].field_idx = (size_t)-1;
      stack[0].parent_frame = (size_t)-1;
      stack_len = 1;

      if (parsed_f.pic_raw != NULL ||
          parsed_f.usage == C_ORM_COBOL_USAGE_COMP_1 ||
          parsed_f.usage == C_ORM_COBOL_USAGE_COMP_2) {
        rc = c_orm_system_malloc(sizeof(c_orm_cobol_field_t),
                                 (void **)&cur_rec->fields);
        if (rc != C_ORM_OK) {
          cpy_field_contents_free(&parsed_f);
          goto cleanup;
        }
        cur_rec->fields[0] = parsed_f;
        cur_rec->num_fields = 1;
        last_field_for_88 = &cur_rec->fields[0];
      } else {
        cpy_field_contents_free(&parsed_f);
        last_field_for_88 = NULL;
      }
      continue;
    }

    /* Levels 02..49 and 66 require an open 01 record */
    if (!cur_rec) {
      cpy_field_contents_free(&parsed_f);
      rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
      goto cleanup;
    }

    if (level == 66) {
      stack_len = 1;
    } else {
      while (stack_len > 1 && stack[stack_len - 1].level >= level) {
        stack_len--;
      }
    }

    {
      c_orm_cobol_field_t **arr_ptr = NULL;
      size_t *cnt_ptr = NULL;
      void *new_children = NULL;
      c_orm_error_t frame_rc;
      size_t inserted_idx;

      frame_rc = cpy_resolve_frame_children(cur_rec, stack, stack_len - 1,
                                            &arr_ptr, &cnt_ptr);
      rc = c_orm_system_realloc(*arr_ptr,
                                (*cnt_ptr + 1) * sizeof(c_orm_cobol_field_t),
                                &new_children);
      rc = (c_orm_error_t)((frame_rc != C_ORM_OK) * (int)frame_rc +
                           (frame_rc == C_ORM_OK) * (int)rc);
      if (rc != C_ORM_OK) {
        cpy_field_contents_free(&parsed_f);
        goto cleanup;
      }
      *arr_ptr = (c_orm_cobol_field_t *)new_children;
      inserted_idx = *cnt_ptr;
      (*arr_ptr)[inserted_idx] = parsed_f;
      (*cnt_ptr)++;
      last_field_for_88 = &(*arr_ptr)[inserted_idx];

      if (level != 66 && parsed_f.usage != C_ORM_COBOL_USAGE_COMP_1 &&
          parsed_f.usage != C_ORM_COBOL_USAGE_COMP_2) {
        stack[stack_len].level = level;
        stack[stack_len].field_idx = inserted_idx;
        stack[stack_len].parent_frame = stack_len - 1;
        stack_len++;
      }
    }
  }

  if (!primary) {
    rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
    goto cleanup;
  }

  /* Synthesize record names if copybook had only 77-level items */
  if (!primary->record_name) {
    rc = c_orm_strdup("STANDALONE-REC", &primary->record_name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_strdup("Standalone_rec", &primary->c_struct_name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_strdup("STANDALONE_REC", &primary->sql_table_name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  if (primary->num_fields == 0 && primary->num_standalone_fields == 0) {
    rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
    goto cleanup;
  }

  rc = cpy_finalize_tree(primary->fields, primary->num_fields,
                         C_ORM_COBOL_USAGE_DISPLAY);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  if (primary->num_standalone_fields > 0) {
    size_t dummy_sz = 0;
    rc = cpy_finalize_tree(primary->standalone_fields,
                           primary->num_standalone_fields,
                           C_ORM_COBOL_USAGE_DISPLAY);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = cpy_compute_layout(primary, primary->standalone_fields,
                            primary->num_standalone_fields, 0, &dummy_sz);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  rc = cpy_compute_layout(primary, primary->fields, primary->num_fields, 0,
                          &primary->total_byte_size);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  {
    size_t si;
    for (si = 0; si < primary->num_secondary_records; ++si) {
      c_orm_cobol_record_t *srec = &primary->secondary_records[si];
      rc = cpy_finalize_tree(srec->fields, srec->num_fields,
                             C_ORM_COBOL_USAGE_DISPLAY);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      rc = cpy_compute_layout(srec, srec->fields, srec->num_fields, 0,
                              &srec->total_byte_size);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
    }
  }

  c_orm_cpy_tok_vec_free(&tokens);
  *out_record = primary;
  if (sql_tbl) {
    primary->has_exec_sql_declare = 1;
    primary->sql_schema_name = sql_schema;
    return cpy_bind_sql_metadata(primary, sql_tbl);
  }
  c_orm_system_free(sql_schema);
  return C_ORM_OK;

cleanup:
  c_orm_cpy_tok_vec_free(&tokens);
  c_orm_system_free(sql_schema);
  if (sql_tbl) {
    sql_table_free(sql_tbl);
    c_orm_system_free(sql_tbl);
  }
  c_orm_copybook_record_free(primary);
  return rc;
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_parse_file(
    const char *file_path, c_orm_cobol_format_t format,
    const c_orm_cobol_replace_pair_t *replacements, size_t num_replacements,
    c_orm_cobol_record_t **out_record) {
  char *src_buf = NULL;
  c_orm_error_t rc;

  if (!file_path || !out_record) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_record = NULL;

  rc = c_orm_fs_read_file_text(file_path, &src_buf, NULL);
  if (rc != C_ORM_OK) {
    return (rc == C_ORM_ERROR_MEMORY) ? C_ORM_ERROR_MEMORY : C_ORM_ERROR_IO;
  }
  rc = c_orm_copybook_parse_string(src_buf, format, replacements,
                                   num_replacements, out_record);
  c_orm_system_free(src_buf);
  return rc;
}

int c_orm_cpy_calc_is_decimal(const c_orm_cobol_field_t *f) {
  return (f->frac_digits > 0 || f->total_digits > 18 ||
          f->usage == C_ORM_COBOL_USAGE_COMP_3)
             ? 1
             : 0;
}

int c_orm_cpy_calc_is_national(const c_orm_cobol_field_t *f) {
  return (f->pic_category == C_ORM_COBOL_PIC_NATIONAL ||
          f->usage == C_ORM_COBOL_USAGE_DISPLAY_1)
             ? 1
             : 0;
}
