/**
 * @file c_orm_sql_lexer.c
 * @brief SQL keyword matcher, tokenizer, AST cleanup, cursor primitives, and
 * projection parser.
 */

/* clang-format off */
#include "c_orm_sql_internal.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Compares an ASCII slice of known length against an uppercase literal
 * case-insensitively.
 * @param str Input string slice.
 * @param upper_lit Uppercase literal string of length `len`.
 * @param len Number of characters to compare.
 * @return 1 if equal ignoring ASCII case, 0 otherwise.
 */
int c_orm_sql_cmp_strncaseeq(const char *str, const char *upper_lit,
                             size_t len) {
  size_t k;
  for (k = 0; k < len; ++k) {
    if (toupper((unsigned char)str[k]) != (unsigned char)upper_lit[k]) {
      return 0;
    }
  }
  return 1;
}

/**
 * @brief Compares an identifier slice against the SQL keyword table.
 * @param str The string to check.
 * @param len The length of the string.
 * @return 1 if `str` matches a SQL keyword, else 0.
 */
static int sql_cmp_keyword(const char *str, size_t len) {
  static const char *keywords[] = {
      "CREATE",    "TABLE",      "SMALLINT",  "INT",        "INTEGER",
      "BIGINT",    "VARCHAR",    "TEXT",      "CHAR",       "CHARACTER",
      "GRAPHIC",   "VARGRAPHIC", "CLOB",      "DBCLOB",     "BINARY",
      "VARBINARY", "FLOAT",      "REAL",      "DOUBLE",     "DECIMAL",
      "DEC",       "NUMERIC",    "DECFLOAT",  "BOOLEAN",    "BOOL",
      "DATE",      "TIME",       "TIMESTAMP", "BLOB",       "BYTEA",
      "PRIMARY",   "KEY",        "FOREIGN",   "REFERENCES", "UNIQUE",
      "NOT",       "NULL",       "DEFAULT",   "SELECT",     "DISTINCT",
      "INSERT",    "INTO",       "VALUES",    "RETURNING",  "UPDATE",
      "SET",       "DELETE",     "FROM",      "WHERE",      "AS",
      NULL};
  int i;
  for (i = 0; keywords[i] != NULL; ++i) {
    if (strlen(keywords[i]) == len &&
        c_orm_sql_cmp_strncaseeq(str, keywords[i], len)) {
      return 1;
    }
  }
  return 0;
}

/**
 * @brief Push a token into the list.
 * @param list Token list container.
 * @param kind Token classification.
 * @param start Pointer to start of token in input.
 * @param length Length of token string.
 * @return 0 on success, non-zero on error.
 */
static c_orm_error_t push_token(struct sql_token_list_t *list,
                                enum SqlTokenKind kind, const char *start,
                                size_t length) {
  if (list->size >= list->capacity) {
    size_t new_cap = list->capacity == 0 ? 16 : list->capacity * 2;
    struct sql_token_t *new_tokens = NULL;
    c_orm_error_t rc =
        c_orm_system_realloc(list->tokens, new_cap * sizeof(struct sql_token_t),
                             (void **)&new_tokens);
    if (rc != C_ORM_OK) {
      return rc;
    }
    list->tokens = new_tokens;
    list->capacity = new_cap;
  }
  list->tokens[list->size].kind = kind;
  list->tokens[list->size].start = start;
  list->tokens[list->size].length = length;
  list->size++;
  return C_ORM_OK;
}

/**
 * @brief Tokenizes SQL source code into a token list.
 * @param source Azure SDK string span containing SQL text.
 * @param out_list Pointer to receive allocated token list.
 * @return 0 on success, non-zero on error.
 */
c_orm_error_t sql_lex(az_span source, struct sql_token_list_t **out_list) {
  struct sql_token_list_t *list = NULL;
  const char *curr;
  const char *end;
  c_orm_error_t err;

  if (!source._internal.ptr || !out_list) {
    return C_ORM_ERROR_VALIDATION;
  }

  err = c_orm_system_calloc(1, sizeof(struct sql_token_list_t), (void **)&list);
  if (err != C_ORM_OK) {
    return err;
  }

  curr = (const char *)az_span_ptr(source);
  end = curr + az_span_size(source);

  while (curr < end) {
    if (isspace((unsigned char)*curr)) {
      const char *start = curr;
      while (curr < end && isspace((unsigned char)*curr)) {
        curr++;
      }
      err =
          push_token(list, SQL_TOKEN_WHITESPACE, start, (size_t)(curr - start));
      if (err)
        goto fail;
      continue;
    }

    if (*curr == '-' && (curr + 1) < end && curr[1] == '-') {
      const char *start = curr;
      curr += 2;
      while (curr < end && *curr != '\n') {
        curr++;
      }
      err =
          push_token(list, SQL_TOKEN_WHITESPACE, start, (size_t)(curr - start));
      if (err)
        goto fail;
      continue;
    }

    if (*curr == '/' && (curr + 1) < end && curr[1] == '*') {
      const char *start = curr;
      curr += 2;
      while (curr < end) {
        if (*curr == '*' && (curr + 1) < end && curr[1] == '/') {
          curr += 2;
          break;
        }
        curr++;
      }
      err =
          push_token(list, SQL_TOKEN_WHITESPACE, start, (size_t)(curr - start));
      if (err)
        goto fail;
      continue;
    }

    if (isalpha((unsigned char)*curr) || *curr == '_') {
      const char *start = curr;
      while (curr < end && (isalnum((unsigned char)*curr) || *curr == '_')) {
        curr++;
      }
      {
        size_t len = (size_t)(curr - start);
        enum SqlTokenKind kind = sql_cmp_keyword(start, len)
                                     ? SQL_TOKEN_KEYWORD
                                     : SQL_TOKEN_IDENTIFIER;
        err = push_token(list, kind, start, len);
        if (err)
          goto fail;
      }
      continue;
    }

    if (isdigit((unsigned char)*curr)) {
      const char *start = curr;
      while (curr < end && isdigit((unsigned char)*curr)) {
        curr++;
      }
      err = push_token(list, SQL_TOKEN_NUMBER, start, (size_t)(curr - start));
      if (err)
        goto fail;
      continue;
    }

    if (*curr == '"' || *curr == '`' || *curr == '[') {
      char close_ch = (*curr == '[') ? ']' : *curr;
      const char *start;
      size_t qlen;
      curr++;
      start = curr;
      while (curr < end) {
        if (*curr == close_ch) {
          if ((curr + 1) < end && curr[1] == close_ch) {
            curr += 2;
            continue;
          }
          break;
        }
        curr++;
      }
      qlen = (size_t)(curr - start);
      if (curr < end) {
        curr++;
      }
      err = push_token(list, SQL_TOKEN_IDENTIFIER, start, qlen);
      if (err)
        goto fail;
      continue;
    }

    if (*curr == '\'') {
      const char *start = curr;
      curr++;
      while (curr < end) {
        if (*curr == '\'') {
          if ((curr + 1) < end && curr[1] == '\'') {
            curr += 2;
            continue;
          }
          break;
        }
        curr++;
      }
      if (curr < end) {
        curr++; /* Skip closing quote */
      }
      err = push_token(list, SQL_TOKEN_STRING, start, (size_t)(curr - start));
      if (err)
        goto fail;
      continue;
    }

    switch (*curr) {
    case '(': {
      err = push_token(list, SQL_TOKEN_LPAREN, curr, 1);
      if (err != C_ORM_OK)
        goto fail;
      curr++;
      break;
    }
    case ')': {
      err = push_token(list, SQL_TOKEN_RPAREN, curr, 1);
      if (err != C_ORM_OK)
        goto fail;
      curr++;
      break;
    }
    case ',': {
      err = push_token(list, SQL_TOKEN_COMMA, curr, 1);
      if (err != C_ORM_OK)
        goto fail;
      curr++;
      break;
    }
    case ';': {
      err = push_token(list, SQL_TOKEN_SEMICOLON, curr, 1);
      if (err != C_ORM_OK)
        goto fail;
      curr++;
      break;
    }
    default: {
      err = push_token(list, SQL_TOKEN_UNKNOWN, curr, 1);
      if (err != C_ORM_OK)
        goto fail;
      curr++;
      break;
    }
    }
  }

  err = push_token(list, SQL_TOKEN_EOF, curr, 0);
  if (err != C_ORM_OK)
    goto fail;

  *out_list = list;
  return C_ORM_OK;

fail:
  sql_token_list_free(list);
  return err;
}

c_orm_error_t sql_token_list_free(struct sql_token_list_t *list) {
  if (list) {
    if (list->tokens) {
      c_orm_system_free(list->tokens);
    }
    c_orm_system_free(list);
  }
  return C_ORM_OK;
}

/**
 * @brief Frees allocated members within a sql_constraint_t structure.
 * @param c Constraint structure to clean up.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_sql_constraint_free(struct sql_constraint_t *c) {
  if (c->reference_table)
    c_orm_system_free(c->reference_table);
  if (c->reference_column)
    c_orm_system_free(c->reference_column);
  if (c->default_value)
    c_orm_system_free(c->default_value);
  if (c->columns) {
    size_t k;
    for (k = 0; k < c->n_columns; ++k) {
      if (c->columns[k])
        c_orm_system_free(c->columns[k]);
    }
    c_orm_system_free(c->columns);
  }
  c->column_name = NULL;
  c->reference_table = NULL;
  c->reference_column = NULL;
  c->default_value = NULL;
  c->columns = NULL;
  c->n_columns = 0;
  return C_ORM_OK;
}

#undef sql_table_C_ORM_FREE
C_ORM_EXPORT c_orm_error_t sql_table_free(struct sql_table_t *table) {
  if (table) {
    size_t i;
    for (i = 0; i < table->n_columns; ++i) {
      struct sql_column_t *col = &table->columns[i];
      if (col->name)
        c_orm_system_free(col->name);
      if (col->constraints) {
        size_t j;
        for (j = 0; j < col->n_constraints; ++j) {
          c_orm_sql_constraint_free(&col->constraints[j]);
        }
        c_orm_system_free(col->constraints);
      }
    }
    if (table->columns)
      c_orm_system_free(table->columns);
    if (table->name)
      c_orm_system_free(table->name);

    for (i = 0; i < table->n_table_constraints; ++i) {
      c_orm_sql_constraint_free(&table->table_constraints[i]);
    }
    if (table->table_constraints)
      c_orm_system_free(table->table_constraints);
    table->name = NULL;
    table->columns = NULL;
    table->n_columns = 0;
    table->table_constraints = NULL;
    table->n_table_constraints = 0;
  }
  return C_ORM_OK;
}
static int g_parser_fail_countdown = -1;
C_ORM_EXPORT c_orm_error_t c_orm_parser_set_fail(int count) {
  g_parser_fail_countdown = count;
  return C_ORM_OK;
}

static struct sql_token_t g_sql_eof_token = {SQL_TOKEN_EOF, NULL, 0};

/**
 * @brief Peeks at the current non-whitespace token without advancing.
 * @param state Parser state.
 * @param _out_val Pointer to receive token pointer.
 * @return 0 on success, non-zero on error.
 */
c_orm_error_t c_orm_sql_parser_peek(struct SqlParserState *state,
                                    struct sql_token_t **_out_val) {
  size_t c;
  if (g_parser_fail_countdown == 0) {
    g_parser_fail_countdown--;
    return C_ORM_ERROR_UNKNOWN;
  }
  if (g_parser_fail_countdown > 0)
    g_parser_fail_countdown--;
  c = state->cursor;
  while (c < state->list->size &&
         state->list->tokens[c].kind == SQL_TOKEN_WHITESPACE) {
    c++;
  }
  if (c >= state->list->size) {
    *_out_val = &g_sql_eof_token;
    return C_ORM_OK;
  }
  *_out_val = &state->list->tokens[c];
  return C_ORM_OK;
}

/**
 * @brief Consumes the current non-whitespace token and advances cursor.
 * @param state Parser state.
 * @return 0 on success, non-zero on error.
 */
c_orm_error_t c_orm_sql_parser_consume(struct SqlParserState *state) {
  if (g_parser_fail_countdown == 0) {
    g_parser_fail_countdown--;
    return C_ORM_ERROR_UNKNOWN;
  }
  if (g_parser_fail_countdown > 0)
    g_parser_fail_countdown--;
  while (state->list->tokens[state->cursor].kind == SQL_TOKEN_WHITESPACE) {
    state->cursor++;
  }
  state->cursor++;
  return C_ORM_OK;
}

/**
 * @brief Checks if current token matches keyword and consumes it if true.
 * @param state Parser state.
 * @param kw Keyword string to match against.
 * @param out_match Pointer to receive 1 if matched, 0 otherwise.
 * @return 0 on success, non-zero on error.
 */
c_orm_error_t c_orm_sql_parser_match_keyword(struct SqlParserState *state,
                                             const char *kw, int *out_match) {
  c_orm_error_t rc;
  struct sql_token_t *_ast_sql_parser_peek_0 = NULL;
  const struct sql_token_t *tok;
  rc = c_orm_sql_parser_peek(state, &_ast_sql_parser_peek_0);
  if (rc != C_ORM_OK)
    return rc;
  tok = _ast_sql_parser_peek_0;
  if (tok->kind == SQL_TOKEN_KEYWORD) {
    if (tok->length == strlen(kw) &&
        c_orm_sql_cmp_strncaseeq(tok->start, kw, tok->length)) {
      rc = c_orm_sql_parser_consume(state);
      if (rc != C_ORM_OK)
        return rc;
      *out_match = 1;
      return C_ORM_OK;
    }
  }
  *out_match = 0;
  return C_ORM_OK;
}

/**
 * @brief Checks if current token matches kind and consumes it if true.
 * @param state Parser state.
 * @param kind Token kind to match against.
 * @param out_tok Optional pointer to receive matched token.
 * @param out_match Pointer to receive 1 if matched, 0 otherwise.
 * @return 0 on success, non-zero on error.
 */
c_orm_error_t c_orm_sql_parser_match_kind(struct SqlParserState *state,
                                          enum SqlTokenKind kind,
                                          const struct sql_token_t **out_tok,
                                          int *out_match) {
  c_orm_error_t rc;
  struct sql_token_t *_ast_sql_parser_peek_1 = NULL;
  const struct sql_token_t *tok;
  rc = c_orm_sql_parser_peek(state, &_ast_sql_parser_peek_1);
  if (rc != C_ORM_OK)
    return rc;
  tok = _ast_sql_parser_peek_1;
  if (tok->kind == kind) {
    if (out_tok) {
      *out_tok = tok;
    }
    rc = c_orm_sql_parser_consume(state);
    if (rc != C_ORM_OK)
      return rc;
    *out_match = 1;
    return C_ORM_OK;
  }
  *out_match = 0;
  return C_ORM_OK;
}

/**
 * @brief Records a parser error message and captures current token.
 * @param state Parser state.
 * @param msg Error message string.
 * @return Error code.
 */
c_orm_error_t c_orm_sql_parser_set_error(struct SqlParserState *state,
                                         const char *msg) {
  c_orm_error_t rc;
  struct sql_token_t *_ast_sql_parser_peek_2 = NULL;
  if (state->out_error) {
    state->out_error->message = msg;
    rc = c_orm_sql_parser_peek(state, &_ast_sql_parser_peek_2);
    if (rc != C_ORM_OK)
      return rc;
    state->out_error->token = _ast_sql_parser_peek_2;
  }
  return C_ORM_ERROR_SQL;
}

/**
 * @brief Checks if current token matches a word (keyword or identifier,
 * case-insensitively) and consumes it if matched.
 * @param state Parser state.
 * @param word Target word string.
 * @param out_match Pointer to receive 1 if matched, 0 otherwise.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_sql_parser_match_word(struct SqlParserState *state,
                                          const char *word, int *out_match) {
  c_orm_error_t rc;
  struct sql_token_t *peek_tok = NULL;
  size_t wlen;
  size_t i;

  rc = c_orm_sql_parser_peek(state, &peek_tok);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (peek_tok->kind == SQL_TOKEN_KEYWORD ||
      peek_tok->kind == SQL_TOKEN_IDENTIFIER) {
    wlen = strlen(word);
    if (peek_tok->length == wlen) {
      int eq = 1;
      for (i = 0; i < wlen; ++i) {
        if (toupper((unsigned char)peek_tok->start[i]) !=
            toupper((unsigned char)word[i])) {
          eq = 0;
          break;
        }
      }
      if (eq) {
        rc = c_orm_sql_parser_consume(state);
        if (rc != C_ORM_OK) {
          return rc;
        }
        *out_match = 1;
        return C_ORM_OK;
      }
    }
  }
  *out_match = 0;
  return C_ORM_OK;
}
/**
 * @brief Advances index past any whitespace or comment tokens in `list`.
 * @param list Token list.
 * @param idx Starting token index.
 * @return Index of next non-trivia token (or `list->size`).
 */
static size_t sql_calc_skip_trivia_idx(const struct sql_token_list_t *list,
                                       size_t idx) {
  while (idx < list->size && list->tokens[idx].kind == SQL_TOKEN_WHITESPACE) {
    idx++;
  }
  return idx;
}

/**
 * @brief Parses projection items starting after SELECT or RETURNING keyword.
 * @param list Token list.
 * @param start_idx Token index immediately after SELECT or RETURNING.
 * @param proj Initialized projection output structure.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on allocation failure.
 */
static c_orm_error_t
sql_parse_projection_items(const struct sql_token_list_t *list,
                           size_t start_idx, cdd_c_query_projection_t *proj) {
  size_t idx = start_idx;
  c_orm_error_t rc;
  while (idx < list->size) {
    const struct sql_token_t *tok;
    cdd_c_query_projection_field_t field;
    char orig_buf[128];
    char alias_buf[128];
    size_t copy_len;
    size_t next_idx = 0;

    idx = sql_calc_skip_trivia_idx(list, idx);
    if (idx >= list->size) {
      break;
    }
    tok = &list->tokens[idx];

    if (tok->kind == SQL_TOKEN_EOF || tok->kind == SQL_TOKEN_SEMICOLON) {
      break;
    }
    if (tok->kind == SQL_TOKEN_KEYWORD && tok->length == 4 &&
        c_orm_sql_cmp_strncaseeq(tok->start, "FROM", 4)) {
      break;
    }
    if (tok->kind == SQL_TOKEN_COMMA) {
      idx++;
      continue;
    }
    if (tok->kind == SQL_TOKEN_KEYWORD && tok->length == 8 &&
        c_orm_sql_cmp_strncaseeq(tok->start, "DISTINCT", 8)) {
      idx++;
      continue;
    }

    memset(&field, 0, sizeof(field));
    field.type = SQL_TYPE_UNKNOWN;
    copy_len =
        tok->length < sizeof(orig_buf) - 1 ? tok->length : sizeof(orig_buf) - 1;
    memcpy(orig_buf, tok->start, copy_len);
    orig_buf[copy_len] = '\0';
    idx++;

    idx = sql_calc_skip_trivia_idx(list, idx);

    /* Handle table.col qualification */
    if (idx < list->size && list->tokens[idx].length == 1 &&
        list->tokens[idx].start[0] == '.') {
      next_idx = sql_calc_skip_trivia_idx(list, idx + 1);
      if (next_idx < list->size &&
          list->tokens[next_idx].kind != SQL_TOKEN_EOF) {
        const struct sql_token_t *col_tok = &list->tokens[next_idx];
        copy_len = col_tok->length < sizeof(orig_buf) - 1
                       ? col_tok->length
                       : sizeof(orig_buf) - 1;
        memcpy(orig_buf, col_tok->start, copy_len);
        orig_buf[copy_len] = '\0';
        idx = next_idx + 1;
      }
    }

    idx = sql_calc_skip_trivia_idx(list, idx);

    /* Handle aggregate / function call FUNC(...) */
    if (idx < list->size && list->tokens[idx].kind == SQL_TOKEN_LPAREN) {
      int depth = 1;
      field.is_aggregate = 1;
      idx++;
      while (idx < list->size && depth > 0) {
        if (list->tokens[idx].kind == SQL_TOKEN_LPAREN)
          depth++;
        else if (list->tokens[idx].kind == SQL_TOKEN_RPAREN)
          depth--;
        idx++;
      }
    }

    memcpy(alias_buf, orig_buf, strlen(orig_buf) + 1);

    idx = sql_calc_skip_trivia_idx(list, idx);

    /* Optional AS <alias> */
    if (idx < list->size && list->tokens[idx].length == 2 &&
        c_orm_sql_cmp_strncaseeq(list->tokens[idx].start, "AS", 2)) {
      next_idx = sql_calc_skip_trivia_idx(list, idx + 1);
      if (next_idx < list->size &&
          list->tokens[next_idx].kind != SQL_TOKEN_EOF) {
        const struct sql_token_t *al_tok = &list->tokens[next_idx];
        copy_len = al_tok->length < sizeof(alias_buf) - 1
                       ? al_tok->length
                       : sizeof(alias_buf) - 1;
        memcpy(alias_buf, al_tok->start, copy_len);
        alias_buf[copy_len] = '\0';
        idx = next_idx + 1;
      }
    }

    field.original_name = orig_buf;
    field.name = alias_buf;
    rc = cdd_c_query_projection_add_field(proj, &field);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  return C_ORM_OK;
}

c_orm_error_t sql_parse_select(const struct sql_token_list_t *list,
                               struct CddCQueryProjection **out_proj,
                               struct sql_parse_error_t *out_error) {
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t init_rc;
  size_t i;

  if (out_error) {
    out_error->message = NULL;
    out_error->token = NULL;
  }
  if (!out_proj) {
    return C_ORM_OK;
  }

  *out_proj = NULL;
  rc = c_orm_system_calloc(1, sizeof(struct CddCQueryProjection),
                           (void **)out_proj);
  if (rc != C_ORM_OK) {
    return rc;
  }
  init_rc = cdd_c_query_projection_init((cdd_c_query_projection_t *)*out_proj);

  if (list && list->tokens) {
    for (i = 0; i < list->size; ++i) {
      if (list->tokens[i].kind == SQL_TOKEN_KEYWORD &&
          list->tokens[i].length == 6 &&
          c_orm_sql_cmp_strncaseeq(list->tokens[i].start, "SELECT", 6)) {
        rc = sql_parse_projection_items(list, i + 1,
                                        (cdd_c_query_projection_t *)*out_proj);
        if (rc != C_ORM_OK) {
          goto select_proj_err;
        }
        break;
      }
    }
  }

  return (c_orm_error_t)((init_rc != C_ORM_OK) * (int)init_rc +
                         (init_rc == C_ORM_OK) * (int)rc);

select_proj_err:
  cdd_c_query_projection_free((cdd_c_query_projection_t *)*out_proj);
  c_orm_system_free(*out_proj);
  *out_proj = NULL;
  return rc;
}

c_orm_error_t sql_parse_returning(const struct sql_token_list_t *list,
                                  struct CddCQueryProjection **out_proj,
                                  struct sql_parse_error_t *out_error) {
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t init_rc;
  size_t i;

  if (out_error) {
    out_error->message = NULL;
    out_error->token = NULL;
  }
  if (!out_proj) {
    return C_ORM_OK;
  }

  *out_proj = NULL;
  rc = c_orm_system_calloc(1, sizeof(struct CddCQueryProjection),
                           (void **)out_proj);
  if (rc != C_ORM_OK) {
    return rc;
  }
  init_rc = cdd_c_query_projection_init((cdd_c_query_projection_t *)*out_proj);

  if (list && list->tokens) {
    for (i = 0; i < list->size; ++i) {
      if (list->tokens[i].kind == SQL_TOKEN_KEYWORD &&
          list->tokens[i].length == 9 &&
          c_orm_sql_cmp_strncaseeq(list->tokens[i].start, "RETURNING", 9)) {
        rc = sql_parse_projection_items(list, i + 1,
                                        (cdd_c_query_projection_t *)*out_proj);
        if (rc != C_ORM_OK) {
          goto returning_proj_err;
        }
        break;
      }
    }
  }

  return (c_orm_error_t)((init_rc != C_ORM_OK) * (int)init_rc +
                         (init_rc == C_ORM_OK) * (int)rc);

returning_proj_err:
  cdd_c_query_projection_free((cdd_c_query_projection_t *)*out_proj);
  c_orm_system_free(*out_proj);
  *out_proj = NULL;
  return rc;
}
