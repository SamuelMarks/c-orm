/**
 * @file c_orm_sql.c
 * @brief SQL DDL CREATE TABLE, data-type, and constraint AST parser.
 */

/* clang-format off */
#include "c_orm_sql_internal.h"
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Parses optional `(len)` or `(precision, scale)` parenthesized numeric
 * type arguments.
 * @param state Parser state.
 * @param allow_scale Non-zero to accept a second comma-separated integer.
 * @param out_length Pointer to receive first integer (`-1` if absent).
 * @param out_scale Pointer to receive second integer (`-1` if absent).
 * @return C_ORM_OK on success, or parse error code on malformed syntax.
 */
static c_orm_error_t sql_parse_type_params(struct SqlParserState *state,
                                           int allow_scale, int *out_length,
                                           int *out_scale) {
  c_orm_error_t rc;
  int match_lp = 0;
  int match_num = 0;
  int match_comma = 0;
  int match_rp = 0;
  const struct sql_token_t *num_tok = NULL;
  size_t i;
  int val;

  rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_LPAREN, NULL, &match_lp);
  if (rc != C_ORM_OK || !match_lp) {
    return rc;
  }

  rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_NUMBER, &num_tok,
                                   &match_num);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (match_num) {
    val = 0;
    for (i = 0; i < num_tok->length; ++i) {
      val = val * 10 + (num_tok->start[i] - '0');
    }
    *out_length = val;
  }

  if (allow_scale) {
    rc =
        c_orm_sql_parser_match_kind(state, SQL_TOKEN_COMMA, NULL, &match_comma);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (match_comma) {
      num_tok = NULL;
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_NUMBER, &num_tok,
                                       &match_num);
      if (rc != C_ORM_OK) {
        return rc;
      }
      if (!match_num) {
        return c_orm_sql_parser_set_error(state, "Expected scale after ','");
      }
      val = 0;
      for (i = 0; i < num_tok->length; ++i) {
        val = val * 10 + (num_tok->start[i] - '0');
      }
      *out_scale = val;
    }
  }

  rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_RPAREN, NULL, &match_rp);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!match_rp) {
    return c_orm_sql_parser_set_error(state, "Expected ) after length");
  }
  return C_ORM_OK;
}

/**
 * @brief Parses a SQL column data type and optional length/scale.
 * @param state Parser state.
 * @param out_type Pointer to receive parsed SQL data type.
 * @param out_length Pointer to receive length/precision (-1 if unspecified).
 * @param out_scale Pointer to receive scale (-1 if unspecified).
 * @return 0 on success, non-zero on error.
 */
static c_orm_error_t sql_parse_data_type_ex(struct SqlParserState *state,
                                            enum SqlDataType *out_type,
                                            int *out_length, int *out_scale) {
  c_orm_error_t rc;
  int match1 = 0, match2 = 0, match3 = 0;
  struct sql_token_t *_ast_sql_parser_peek_3 = NULL;
  const struct sql_token_t *tok;

  rc = c_orm_sql_parser_peek(state, &_ast_sql_parser_peek_3);
  if (rc != C_ORM_OK)
    return rc;
  tok = _ast_sql_parser_peek_3;
  if (tok->kind != SQL_TOKEN_KEYWORD && tok->kind != SQL_TOKEN_IDENTIFIER) {
    return c_orm_sql_parser_set_error(state, "Expected data type");
  }

  *out_length = -1;
  *out_scale = -1;

  rc = c_orm_sql_parser_match_word(state, "SMALLINT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_SMALLINT;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_word(state, "INT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (!match1) {
    rc = c_orm_sql_parser_match_word(state, "INTEGER", &match2);
    if (rc != C_ORM_OK)
      return rc;
  }
  if (match1 || match2) {
    *out_type = SQL_TYPE_INT;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_word(state, "BIGINT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_BIGINT;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_word(state, "VARCHAR", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_VARCHAR;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "TEXT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_TEXT;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "CHAR", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (!match1) {
    rc = c_orm_sql_parser_match_word(state, "CHARACTER", &match2);
    if (rc != C_ORM_OK)
      return rc;
  }
  if (match1 || match2) {
    int match_var = 0;
    rc = c_orm_sql_parser_match_word(state, "VARYING", &match_var);
    if (rc != C_ORM_OK)
      return rc;
    *out_type = match_var ? SQL_TYPE_VARCHAR : SQL_TYPE_CHAR;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "GRAPHIC", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_GRAPHIC;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "VARGRAPHIC", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_VARGRAPHIC;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "CLOB", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_CLOB;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "DBCLOB", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_DBCLOB;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "BINARY", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_BINARY;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "VARBINARY", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_VARBINARY;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "DECIMAL", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (!match1) {
    rc = c_orm_sql_parser_match_word(state, "DEC", &match2);
    if (rc != C_ORM_OK)
      return rc;
  }
  if (match1 || match2) {
    *out_type = SQL_TYPE_DECIMAL;
    return sql_parse_type_params(state, 1, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "NUMERIC", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_NUMERIC;
    return sql_parse_type_params(state, 1, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "DECFLOAT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_DECFLOAT;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "FLOAT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (!match1) {
    rc = c_orm_sql_parser_match_word(state, "REAL", &match2);
    if (rc != C_ORM_OK)
      return rc;
  }
  if (match1 || match2) {
    *out_type = SQL_TYPE_FLOAT;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "DOUBLE", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    int match_prec = 0;
    rc = c_orm_sql_parser_match_word(state, "PRECISION", &match_prec);
    if (rc != C_ORM_OK)
      return rc;
    *out_type = SQL_TYPE_DOUBLE;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_word(state, "BOOLEAN", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (!match1) {
    rc = c_orm_sql_parser_match_word(state, "BOOL", &match2);
    if (rc != C_ORM_OK)
      return rc;
  }
  if (match1 || match2) {
    *out_type = SQL_TYPE_BOOLEAN;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_word(state, "DATE", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_DATE;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_word(state, "TIME", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_TIME;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_word(state, "TIMESTAMP", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    *out_type = SQL_TYPE_TIMESTAMP;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  rc = c_orm_sql_parser_match_word(state, "BLOB", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (!match1) {
    rc = c_orm_sql_parser_match_word(state, "BYTEA", &match3);
    if (rc != C_ORM_OK)
      return rc;
  }
  if (match1 || match3) {
    *out_type = SQL_TYPE_BLOB;
    return sql_parse_type_params(state, 0, out_length, out_scale);
  }

  return c_orm_sql_parser_set_error(state, "Unknown data type");
}

/**
 * @brief Parses an inline SQL column constraint.
 * @param state Parser state.
 * @param out_constraint Pointer to receive parsed constraint.
 * @return 0 on success, non-zero on error.
 */
static c_orm_error_t
sql_parse_column_constraint(struct SqlParserState *state,
                            struct sql_constraint_t *out_constraint) {
  c_orm_error_t rc;
  int match1 = 0, match2 = 0, match3 = 0, match4 = 0;

  out_constraint->type = SQL_CONSTRAINT_NONE;
  out_constraint->reference_table = NULL;
  out_constraint->reference_column = NULL;
  out_constraint->default_value = NULL;
  out_constraint->columns = NULL;
  out_constraint->n_columns = 0;

  rc = c_orm_sql_parser_match_keyword(state, "PRIMARY", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    rc = c_orm_sql_parser_match_keyword(state, "KEY", &match2);
    if (rc != C_ORM_OK)
      return rc;
    if (!match2) {
      return c_orm_sql_parser_set_error(state,
                                        "Expected 'KEY' after 'PRIMARY'");
    }
    out_constraint->type = SQL_CONSTRAINT_PRIMARY_KEY;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_keyword(state, "NOT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    rc = c_orm_sql_parser_match_keyword(state, "NULL", &match2);
    if (rc != C_ORM_OK)
      return rc;
    if (!match2) {
      return c_orm_sql_parser_set_error(state, "Expected 'NULL' after 'NOT'");
    }
    out_constraint->type = SQL_CONSTRAINT_NOT_NULL;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_keyword(state, "UNIQUE", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    out_constraint->type = SQL_CONSTRAINT_UNIQUE;
    return C_ORM_OK;
  }

  rc = c_orm_sql_parser_match_keyword(state, "DEFAULT", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    const struct sql_token_t *val_tok = NULL;

    rc =
        c_orm_sql_parser_match_kind(state, SQL_TOKEN_STRING, &val_tok, &match1);
    if (rc != C_ORM_OK)
      return rc;
    if (!match1) {
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_NUMBER, &val_tok,
                                       &match2);
      if (rc != C_ORM_OK)
        return rc;
    }
    if (!match1 && !match2) {
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_IDENTIFIER, &val_tok,
                                       &match3);
      if (rc != C_ORM_OK)
        return rc;
    }
    if (!match1 && !match2 && !match3) {
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_KEYWORD, &val_tok,
                                       &match4);
      if (rc != C_ORM_OK)
        return rc;
    }

    if (match1 || match2 || match3 || match4) {
      char *val = NULL;
      rc = c_orm_system_malloc(val_tok->length + 1, (void **)&val);
      if (rc != C_ORM_OK) {
        return rc;
      }
      memcpy(val, val_tok->start, val_tok->length);
      val[val_tok->length] = '\0';
      out_constraint->type = SQL_CONSTRAINT_DEFAULT;
      out_constraint->default_value = val;
      return C_ORM_OK;
    }
    return c_orm_sql_parser_set_error(state, "Expected value after 'DEFAULT'");
  }

  rc = c_orm_sql_parser_match_keyword(state, "REFERENCES", &match1);
  if (rc != C_ORM_OK)
    return rc;
  if (match1) {
    const struct sql_token_t *ref_table_tok = NULL;
    rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_IDENTIFIER,
                                     &ref_table_tok, &match2);
    if (rc != C_ORM_OK)
      return rc;
    if (!match2) {
      return c_orm_sql_parser_set_error(
          state, "Expected table name after 'REFERENCES'");
    }
    {
      char *tname = NULL;
      rc = c_orm_system_malloc(ref_table_tok->length + 1, (void **)&tname);
      if (rc != C_ORM_OK) {
        return rc;
      }
      memcpy(tname, ref_table_tok->start, ref_table_tok->length);
      tname[ref_table_tok->length] = '\0';
      out_constraint->reference_table = tname;
    }

    rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_LPAREN, NULL, &match3);
    if (rc != C_ORM_OK)
      goto fail_col_constraint;
    if (match3) {
      const struct sql_token_t *ref_col_tok = NULL;
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_IDENTIFIER,
                                       &ref_col_tok, &match4);
      if (rc != C_ORM_OK)
        goto fail_col_constraint;
      if (!match4) {
        c_orm_sql_constraint_free(out_constraint);
        return c_orm_sql_parser_set_error(
            state, "Expected column name in REFERENCES()");
      }
      {
        char *cname = NULL;
        rc = c_orm_system_malloc(ref_col_tok->length + 1, (void **)&cname);
        if (rc != C_ORM_OK) {
          goto fail_col_constraint;
        }
        memcpy(cname, ref_col_tok->start, ref_col_tok->length);
        cname[ref_col_tok->length] = '\0';
        out_constraint->reference_column = cname;
      }
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_RPAREN, NULL, &match4);
      if (rc != C_ORM_OK)
        goto fail_col_constraint;
      if (!match4) {
        c_orm_sql_constraint_free(out_constraint);
        return c_orm_sql_parser_set_error(
            state, "Expected ')' after reference column");
      }
    }
    out_constraint->type = SQL_CONSTRAINT_FOREIGN_KEY;
    return C_ORM_OK;
  }

  return C_ORM_ERROR_NOT_FOUND; /* Not a constraint */

fail_col_constraint:
  c_orm_sql_constraint_free(out_constraint);
  return rc;
}

/**
 * @brief Parses a table-level SQL constraint.
 * @param state Parser state.
 * @param out_constraint Pointer to receive parsed constraint.
 * @return 0 on success, non-zero on error.
 */
static c_orm_error_t
sql_parse_table_constraint(struct SqlParserState *state,
                           struct sql_constraint_t *out_constraint) {
  c_orm_error_t rc;
  int match1 = 0, match2 = 0;

  out_constraint->type = SQL_CONSTRAINT_NONE;
  out_constraint->reference_table = NULL;
  out_constraint->reference_column = NULL;
  out_constraint->default_value = NULL;
  out_constraint->columns = NULL;
  out_constraint->n_columns = 0;

  rc = c_orm_sql_parser_match_keyword(state, "PRIMARY", &match1);
  if (rc != C_ORM_OK) {
    goto fail_tbl_constraint;
  }
  if (match1) {
    rc = c_orm_sql_parser_match_keyword(state, "KEY", &match2);
    if (rc != C_ORM_OK) {
      goto fail_tbl_constraint;
    }
    if (!match2) {
      c_orm_sql_constraint_free(out_constraint);
      return c_orm_sql_parser_set_error(state,
                                        "Expected 'KEY' after 'PRIMARY'");
    }
    out_constraint->type = SQL_CONSTRAINT_PRIMARY_KEY;
  } else {
    rc = c_orm_sql_parser_match_keyword(state, "UNIQUE", &match1);
    if (rc != C_ORM_OK) {
      goto fail_tbl_constraint;
    }
    if (match1) {
      out_constraint->type = SQL_CONSTRAINT_UNIQUE;
    } else {
      rc = c_orm_sql_parser_match_keyword(state, "FOREIGN", &match1);
      if (rc != C_ORM_OK) {
        goto fail_tbl_constraint;
      }
      rc = c_orm_sql_parser_match_keyword(state, "KEY", &match2);
      if (rc != C_ORM_OK) {
        goto fail_tbl_constraint;
      }
      if (!match2) {
        c_orm_sql_constraint_free(out_constraint);
        return c_orm_sql_parser_set_error(state,
                                          "Expected 'KEY' after 'FOREIGN'");
      }
      out_constraint->type = SQL_CONSTRAINT_FOREIGN_KEY;
    }
  }

  rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_LPAREN, NULL, &match1);
  if (rc != C_ORM_OK) {
    goto fail_tbl_constraint;
  }
  if (!match1) {
    c_orm_sql_constraint_free(out_constraint);
    return c_orm_sql_parser_set_error(state,
                                      "Expected '(' after constraint type");
  }

  /* Parse columns */
  while (1) {
    const struct sql_token_t *col_tok = NULL;
    rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_IDENTIFIER, &col_tok,
                                     &match1);
    if (rc != C_ORM_OK) {
      goto fail_tbl_constraint;
    }
    if (!match1) {
      c_orm_sql_constraint_free(out_constraint);
      return c_orm_sql_parser_set_error(state,
                                        "Expected column name in constraint");
    }

    {
      char **new_cols = NULL;
      rc = c_orm_system_realloc(
          out_constraint->columns,
          (out_constraint->n_columns + 1) * sizeof(char *), (void **)&new_cols);
      if (rc != C_ORM_OK) {
        goto fail_tbl_constraint;
      }
      out_constraint->columns = new_cols;

      {
        char *cname = NULL;
        rc = c_orm_system_malloc(col_tok->length + 1, (void **)&cname);
        if (rc != C_ORM_OK) {
          goto fail_tbl_constraint;
        }
        memcpy(cname, col_tok->start, col_tok->length);
        cname[col_tok->length] = '\0';
        out_constraint->columns[out_constraint->n_columns++] = cname;
      }
    }

    rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_COMMA, NULL, &match1);
    if (rc != C_ORM_OK) {
      goto fail_tbl_constraint;
    }
    if (match1) {
      continue;
    } else {
      break;
    }
  }
  out_constraint->column_name = out_constraint->columns[0];

  rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_RPAREN, NULL, &match1);
  if (rc != C_ORM_OK) {
    goto fail_tbl_constraint;
  }
  if (!match1) {
    c_orm_sql_constraint_free(out_constraint);
    return c_orm_sql_parser_set_error(state,
                                      "Expected ')' after constraint columns");
  }

  if (out_constraint->type == SQL_CONSTRAINT_FOREIGN_KEY) {
    rc = c_orm_sql_parser_match_keyword(state, "REFERENCES", &match1);
    if (rc != C_ORM_OK) {
      goto fail_tbl_constraint;
    }
    if (!match1) {
      c_orm_sql_constraint_free(out_constraint);
      return c_orm_sql_parser_set_error(
          state, "Expected 'REFERENCES' after FOREIGN KEY (...)");
    }
    {
      const struct sql_token_t *ref_table_tok = NULL;
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_IDENTIFIER,
                                       &ref_table_tok, &match1);
      if (rc != C_ORM_OK) {
        goto fail_tbl_constraint;
      }
      if (!match1) {
        c_orm_sql_constraint_free(out_constraint);
        return c_orm_sql_parser_set_error(
            state, "Expected table name after 'REFERENCES'");
      }
      {
        char *tname = NULL;
        rc = c_orm_system_malloc(ref_table_tok->length + 1, (void **)&tname);
        if (rc != C_ORM_OK) {
          goto fail_tbl_constraint;
        }
        memcpy(tname, ref_table_tok->start, ref_table_tok->length);
        tname[ref_table_tok->length] = '\0';
        out_constraint->reference_table = tname;
      }
    }

    rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_LPAREN, NULL, &match1);
    if (rc != C_ORM_OK) {
      goto fail_tbl_constraint;
    }
    if (match1) {
      const struct sql_token_t *ref_col_tok = NULL;
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_IDENTIFIER,
                                       &ref_col_tok, &match1);
      if (rc != C_ORM_OK) {
        goto fail_tbl_constraint;
      }
      if (!match1) {
        c_orm_sql_constraint_free(out_constraint);
        return c_orm_sql_parser_set_error(
            state, "Expected column name in REFERENCES()");
      }
      {
        char *cname = NULL;
        rc = c_orm_system_malloc(ref_col_tok->length + 1, (void **)&cname);
        if (rc != C_ORM_OK) {
          goto fail_tbl_constraint;
        }
        memcpy(cname, ref_col_tok->start, ref_col_tok->length);
        cname[ref_col_tok->length] = '\0';
        out_constraint->reference_column = cname;
      }
      rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_RPAREN, NULL, &match1);
      if (rc != C_ORM_OK) {
        goto fail_tbl_constraint;
      }
      if (!match1) {
        c_orm_sql_constraint_free(out_constraint);
        return c_orm_sql_parser_set_error(
            state, "Expected ')' after reference column");
      }
    }
  }

  return C_ORM_OK;

fail_tbl_constraint:
  c_orm_sql_constraint_free(out_constraint);
  return rc;
}

/**
 * @brief Consumes a parenthesized `CHECK (...)` predicate expression with
 * balanced parentheses.
 * @param state Parser state positioned immediately after the `CHECK` token.
 * @return C_ORM_OK on success, or parse error code if parentheses are missing
 * or unbalanced.
 */
static c_orm_error_t sql_skip_check_clause(struct SqlParserState *state) {
  c_orm_error_t rc;
  int match_lp = 0;
  int depth = 1;

  rc = c_orm_sql_parser_match_kind(state, SQL_TOKEN_LPAREN, NULL, &match_lp);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!match_lp) {
    return c_orm_sql_parser_set_error(state, "Expected '(' after CHECK");
  }
  while (depth > 0) {
    struct sql_token_t *pt = NULL;
    rc = c_orm_sql_parser_peek(state, &pt);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (pt->kind == SQL_TOKEN_EOF) {
      return c_orm_sql_parser_set_error(state,
                                        "Unclosed '(' in CHECK constraint");
    }
    if (pt->kind == SQL_TOKEN_LPAREN) {
      depth++;
    } else if (pt->kind == SQL_TOKEN_RPAREN) {
      depth--;
    }
    rc = c_orm_sql_parser_consume(state);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Internal infallible helper freeing a partially constructed column and
 * table.
 * @param col Partially constructed column.
 * @param table Allocated table AST to tear down.
 * @return C_ORM_OK.
 */
static c_orm_error_t sql_column_partial_free(struct sql_column_t *col,
                                             struct sql_table_t *table) {
  size_t ci;
  for (ci = 0; ci < col->n_constraints; ++ci) {
    c_orm_sql_constraint_free(&col->constraints[ci]);
  }
  c_orm_system_free(col->constraints);
  c_orm_system_free(col->name);
  sql_table_free(table);
  c_orm_system_free(table);
  return C_ORM_OK;
}

c_orm_error_t sql_parse_table(const struct sql_token_list_t *list,
                              struct sql_table_t **out_table,
                              struct sql_parse_error_t *out_error) {
  struct sql_token_t *_ast_sql_parser_peek_4;
  struct sql_token_t *_ast_sql_parser_peek_5;
  struct SqlParserState state;
  struct sql_table_t *table = NULL;
  struct sql_column_t col;
  const struct sql_token_t *name_tok = NULL;
  c_orm_error_t rc;
  int match1 = 0;

  if (!list || !out_table)
    return C_ORM_ERROR_VALIDATION;
  *out_table = NULL;
  memset(&col, 0, sizeof(col));

  state.list = list;
  state.cursor = 0;
  state.out_error = out_error;

  if (out_error) {
    out_error->message = NULL;
    out_error->token = NULL;
  }

  rc = c_orm_sql_parser_match_keyword(&state, "CREATE", &match1);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!match1) {
    return c_orm_sql_parser_set_error(&state, "Expected 'CREATE'");
  }
  rc = c_orm_sql_parser_match_keyword(&state, "TABLE", &match1);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!match1) {
    return c_orm_sql_parser_set_error(&state, "Expected 'TABLE'");
  }
  rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_IDENTIFIER, &name_tok,
                                   &match1);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!match1) {
    return c_orm_sql_parser_set_error(&state, "Expected table name");
  }
  {
    struct sql_token_t *dot_peek = NULL;
    rc = c_orm_sql_parser_peek(&state, &dot_peek);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (dot_peek->kind == SQL_TOKEN_UNKNOWN && dot_peek->start[0] == '.') {
      const struct sql_token_t *sub_name_tok = NULL;
      int match_sub = 0;
      rc = c_orm_sql_parser_consume(&state);
      if (rc != C_ORM_OK) {
        return rc;
      }
      rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_IDENTIFIER,
                                       &sub_name_tok, &match_sub);
      if (rc != C_ORM_OK) {
        return rc;
      }
      if (!match_sub) {
        return c_orm_sql_parser_set_error(&state,
                                          "Expected table name after '.'");
      }
      name_tok = sub_name_tok;
    }
  }

  table = NULL;
  rc = c_orm_system_calloc(1, sizeof(struct sql_table_t), (void **)&table);
  if (rc != C_ORM_OK) {
    return rc;
  }

  rc = c_orm_system_malloc(name_tok->length + 1, (void **)&table->name);
  if (rc != C_ORM_OK) {
    goto parse_table_err;
  }
  memcpy(table->name, name_tok->start, name_tok->length);
  table->name[name_tok->length] = '\0';

  rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_LPAREN, NULL, &match1);
  if (rc != C_ORM_OK) {
    goto parse_table_err;
  }
  if (!match1) {
    rc = c_orm_sql_parser_set_error(&state, "Expected '('");
    goto parse_table_err;
  }

  /* Parse columns and table constraints */
  while (1) {
    const struct sql_token_t *col_name_tok = NULL;
    const struct sql_token_t *peek;

    rc = c_orm_sql_parser_peek(&state, &_ast_sql_parser_peek_4);
    if (rc != C_ORM_OK) {
      goto parse_table_err;
    }
    peek = _ast_sql_parser_peek_4;

    if (peek->kind == SQL_TOKEN_RPAREN) {
      break; /* End of table definition */
    }

    /* Optional table-level `CONSTRAINT <name>` prefix or `CHECK (...)` */
    {
      int m_cns = 0;
      int m_chk = 0;
      rc = c_orm_sql_parser_match_word(&state, "CONSTRAINT", &m_cns);
      if (rc != C_ORM_OK) {
        goto parse_table_err;
      }
      if (m_cns) {
        struct sql_token_t *cn_tok = NULL;
        rc = c_orm_sql_parser_peek(&state, &cn_tok);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (cn_tok->kind != SQL_TOKEN_IDENTIFIER &&
            cn_tok->kind != SQL_TOKEN_KEYWORD) {
          rc = c_orm_sql_parser_set_error(&state, "Expected constraint name");
          goto parse_table_err;
        }
        rc = c_orm_sql_parser_consume(&state);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
      }
      rc = c_orm_sql_parser_match_word(&state, "CHECK", &m_chk);
      if (rc != C_ORM_OK) {
        goto parse_table_err;
      }
      if (m_chk) {
        rc = sql_skip_check_clause(&state);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        rc =
            c_orm_sql_parser_match_kind(&state, SQL_TOKEN_COMMA, NULL, &match1);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (match1) {
          continue;
        }
        break;
      }
      if (m_cns) {
        rc = c_orm_sql_parser_peek(&state, &_ast_sql_parser_peek_4);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        peek = _ast_sql_parser_peek_4;
      }
    }

    /* Is it a table-level constraint? (e.g., PRIMARY KEY (id), FOREIGN KEY ...)
     */
    {
      int is_tbl_kw = 0;
      if (peek->kind == SQL_TOKEN_KEYWORD) {
        if (peek->length == 7) {
          is_tbl_kw = c_orm_sql_cmp_strncaseeq(peek->start, "PRIMARY", 7) ||
                      c_orm_sql_cmp_strncaseeq(peek->start, "FOREIGN", 7);
        } else if (peek->length == 6) {
          is_tbl_kw = c_orm_sql_cmp_strncaseeq(peek->start, "UNIQUE", 6);
        }
      }
      if (is_tbl_kw) {
        struct sql_constraint_t tc;
        struct sql_constraint_t *new_tc = NULL;
        rc = sql_parse_table_constraint(&state, &tc);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }

        rc = c_orm_system_realloc(table->table_constraints,
                                  (table->n_table_constraints + 1) *
                                      sizeof(struct sql_constraint_t),
                                  (void **)&new_tc);
        if (rc != C_ORM_OK) {
          c_orm_sql_constraint_free(&tc);
          goto parse_table_err;
        }
        table->table_constraints = new_tc;
        table->table_constraints[table->n_table_constraints++] = tc;

        rc =
            c_orm_sql_parser_match_kind(&state, SQL_TOKEN_COMMA, NULL, &match1);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (match1) {
          continue;
        } else {
          break;
        }
      }
    }

    /* Must be a column definition */
    rc = c_orm_sql_parser_match_kind(&state,
                                     peek->kind == SQL_TOKEN_KEYWORD
                                         ? SQL_TOKEN_KEYWORD
                                         : SQL_TOKEN_IDENTIFIER,
                                     &col_name_tok, &match1);
    if (rc != C_ORM_OK) {
      goto parse_table_err;
    }
    if (!match1) {
      rc = c_orm_sql_parser_set_error(&state, "Expected column name");
      goto parse_table_err;
    }

    {
      size_t constraint_capacity = 2;
      memset(&col, 0, sizeof(col));
      col.length = -1;
      col.scale = -1;

      rc = c_orm_system_malloc(col_name_tok->length + 1, (void **)&col.name);
      if (rc != C_ORM_OK) {
        goto parse_table_err;
      }
      memcpy(col.name, col_name_tok->start, col_name_tok->length);
      col.name[col_name_tok->length] = '\0';

      rc = sql_parse_data_type_ex(&state, &col.type, &col.length, &col.scale);
      if (rc != C_ORM_OK) {
        goto parse_table_err;
      }

      rc = c_orm_system_malloc(constraint_capacity *
                                   sizeof(struct sql_constraint_t),
                               (void **)&col.constraints);
      if (rc != C_ORM_OK) {
        goto parse_table_err;
      }
      col.n_constraints = 0;

      /* Parse inline constraints and Db2 column clauses */
      while (1) {
        struct sql_constraint_t constraint;
        int mod_match = 0;
        rc = c_orm_sql_parser_peek(&state, &_ast_sql_parser_peek_5);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        peek = _ast_sql_parser_peek_5;

        if (peek->kind == SQL_TOKEN_COMMA || peek->kind == SQL_TOKEN_RPAREN ||
            peek->kind == SQL_TOKEN_EOF) {
          break;
        }

        /* Optional inline `CONSTRAINT <name>` prefix and `CHECK (...)` */
        rc = c_orm_sql_parser_match_word(&state, "CONSTRAINT", &mod_match);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (mod_match) {
          struct sql_token_t *cn_tok = NULL;
          rc = c_orm_sql_parser_peek(&state, &cn_tok);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (cn_tok->kind != SQL_TOKEN_IDENTIFIER &&
              cn_tok->kind != SQL_TOKEN_KEYWORD) {
            rc = c_orm_sql_parser_set_error(&state, "Expected constraint name");
            goto parse_table_err;
          }
          rc = c_orm_sql_parser_consume(&state);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          continue;
        }

        rc = c_orm_sql_parser_match_word(&state, "CHECK", &mod_match);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (mod_match) {
          rc = sql_skip_check_clause(&state);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          continue;
        }

        /* Db2 GENERATED ALWAYS / BY DEFAULT AS IDENTITY (...) */
        rc = c_orm_sql_parser_match_word(&state, "GENERATED", &mod_match);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (mod_match) {
          int m_alw = 0, m_by = 0, m_def = 0, m_as = 0, m_id = 0, m_lp = 0;
          rc = c_orm_sql_parser_match_word(&state, "ALWAYS", &m_alw);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (!m_alw) {
            rc = c_orm_sql_parser_match_word(&state, "BY", &m_by);
            if (rc != C_ORM_OK) {
              goto parse_table_err;
            }
            if (m_by) {
              rc = c_orm_sql_parser_match_word(&state, "DEFAULT", &m_def);
              if (rc != C_ORM_OK) {
                goto parse_table_err;
              }
            }
          }
          rc = c_orm_sql_parser_match_word(&state, "AS", &m_as);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          rc = c_orm_sql_parser_match_word(&state, "IDENTITY", &m_id);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (!m_id || (!m_alw && !m_def) || !m_as) {
            rc = c_orm_sql_parser_set_error(&state,
                                            "Malformed GENERATED clause");
            goto parse_table_err;
          }
          col.is_identity = 1;
          rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_LPAREN, NULL,
                                           &m_lp);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (m_lp) {
            int depth = 1;
            while (depth > 0) {
              struct sql_token_t *pt = NULL;
              rc = c_orm_sql_parser_peek(&state, &pt);
              if (rc != C_ORM_OK) {
                goto parse_table_err;
              }
              if (pt->kind == SQL_TOKEN_EOF) {
                break;
              }
              if (pt->kind == SQL_TOKEN_LPAREN) {
                depth++;
              } else if (pt->kind == SQL_TOKEN_RPAREN) {
                depth--;
              }
              rc = c_orm_sql_parser_consume(&state);
              if (rc != C_ORM_OK) {
                goto parse_table_err;
              }
            }
          }
          continue;
        }

        /* Db2 FOR BIT DATA / FOR SBCS DATA / FOR MIXED DATA */
        rc = c_orm_sql_parser_match_word(&state, "FOR", &mod_match);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (mod_match) {
          int m_bit = 0, m_sbcs = 0, m_mix = 0, m_data = 0;
          rc = c_orm_sql_parser_match_word(&state, "BIT", &m_bit);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (!m_bit) {
            rc = c_orm_sql_parser_match_word(&state, "SBCS", &m_sbcs);
            if (rc != C_ORM_OK) {
              goto parse_table_err;
            }
          }
          if (!m_bit && !m_sbcs) {
            rc = c_orm_sql_parser_match_word(&state, "MIXED", &m_mix);
            if (rc != C_ORM_OK) {
              goto parse_table_err;
            }
          }
          rc = c_orm_sql_parser_match_word(&state, "DATA", &m_data);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if ((!m_bit && !m_sbcs && !m_mix) || !m_data) {
            rc = c_orm_sql_parser_set_error(&state,
                                            "Expected BIT/SBCS/MIXED DATA");
            goto parse_table_err;
          }
          if (m_bit) {
            col.is_for_bit_data = 1;
            col.ccsid = 65535U;
            if (col.type == SQL_TYPE_CHAR) {
              col.type = SQL_TYPE_BINARY;
            } else if (col.type == SQL_TYPE_VARCHAR) {
              col.type = SQL_TYPE_VARBINARY;
            }
          } else {
            col.is_for_bit_data = 0;
          }
          continue;
        }

        /* Db2 CCSID EBCDIC / UNICODE / ASCII / <number> */
        rc = c_orm_sql_parser_match_word(&state, "CCSID", &mod_match);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (mod_match) {
          int m_eb = 0, m_un = 0, m_as = 0, m_num = 0;
          const struct sql_token_t *ntok = NULL;
          rc = c_orm_sql_parser_match_word(&state, "EBCDIC", &m_eb);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (m_eb) {
            col.ccsid = 37U;
            continue;
          }
          rc = c_orm_sql_parser_match_word(&state, "UNICODE", &m_un);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (m_un) {
            col.ccsid = 1208U;
            continue;
          }
          rc = c_orm_sql_parser_match_word(&state, "ASCII", &m_as);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (m_as) {
            col.ccsid = 367U;
            continue;
          }
          rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_NUMBER, &ntok,
                                           &m_num);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (m_num) {
            size_t ni;
            unsigned int cv = 0;
            for (ni = 0; ni < ntok->length; ++ni) {
              cv = cv * 10U + (unsigned int)(ntok->start[ni] - '0');
            }
            col.ccsid = (unsigned short)cv;
            continue;
          }
          rc =
              c_orm_sql_parser_set_error(&state, "Invalid CCSID specification");
          goto parse_table_err;
        }

        /* Db2 WITH DEFAULT [<expr>] */
        rc = c_orm_sql_parser_match_word(&state, "WITH", &mod_match);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        if (mod_match) {
          int m_def = 0;
          int m_cur = 0;
          const char *def_lit = "DEFAULT";
          size_t def_len = 7;
          char *dval = NULL;

          rc = c_orm_sql_parser_match_word(&state, "DEFAULT", &m_def);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (!m_def) {
            rc = c_orm_sql_parser_set_error(&state,
                                            "Expected DEFAULT after WITH");
            goto parse_table_err;
          }
          rc = c_orm_sql_parser_match_word(&state, "CURRENT", &m_cur);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          if (m_cur) {
            int m_ts = 0, m_dt = 0, m_tm = 0;
            rc = c_orm_sql_parser_match_word(&state, "TIMESTAMP", &m_ts);
            if (rc != C_ORM_OK) {
              goto parse_table_err;
            }
            if (!m_ts) {
              rc = c_orm_sql_parser_match_word(&state, "DATE", &m_dt);
              if (rc != C_ORM_OK) {
                goto parse_table_err;
              }
            }
            if (!m_ts && !m_dt) {
              rc = c_orm_sql_parser_match_word(&state, "TIME", &m_tm);
              if (rc != C_ORM_OK) {
                goto parse_table_err;
              }
            }
            if (m_ts) {
              def_lit = "CURRENT TIMESTAMP";
              def_len = 17;
            } else if (m_dt) {
              def_lit = "CURRENT DATE";
              def_len = 12;
            } else if (m_tm) {
              def_lit = "CURRENT TIME";
              def_len = 12;
            } else {
              def_lit = "CURRENT";
              def_len = 7;
            }
          } else {
            struct sql_token_t *dtok = NULL;
            rc = c_orm_sql_parser_peek(&state, &dtok);
            if (rc != C_ORM_OK) {
              goto parse_table_err;
            }
            if (dtok->kind == SQL_TOKEN_NUMBER ||
                dtok->kind == SQL_TOKEN_STRING) {
              def_lit = dtok->start;
              def_len = dtok->length;
              rc = c_orm_sql_parser_consume(&state);
              if (rc != C_ORM_OK) {
                goto parse_table_err;
              }
            } else if (dtok->kind == SQL_TOKEN_KEYWORD && dtok->length == 4 &&
                       c_orm_sql_cmp_strncaseeq(dtok->start, "NULL", 4)) {
              def_lit = "NULL";
              def_len = 4;
              rc = c_orm_sql_parser_consume(&state);
              if (rc != C_ORM_OK) {
                goto parse_table_err;
              }
            }
          }

          memset(&constraint, 0, sizeof(constraint));
          constraint.type = SQL_CONSTRAINT_DEFAULT;
          rc = c_orm_system_malloc(def_len + 1, (void **)&dval);
          if (rc != C_ORM_OK) {
            goto parse_table_err;
          }
          memcpy(dval, def_lit, def_len);
          dval[def_len] = '\0';
          constraint.default_value = dval;

          if (col.n_constraints >= constraint_capacity) {
            struct sql_constraint_t *new_constraints = NULL;
            constraint_capacity *= 2;
            rc = c_orm_system_realloc(col.constraints,
                                      constraint_capacity *
                                          sizeof(struct sql_constraint_t),
                                      (void **)&new_constraints);
            if (rc != C_ORM_OK) {
              c_orm_sql_constraint_free(&constraint);
              goto parse_table_err;
            }
            col.constraints = new_constraints;
          }
          col.constraints[col.n_constraints++] = constraint;
          continue;
        }

        rc = sql_parse_column_constraint(&state, &constraint);
        if (rc != C_ORM_OK) {
          if (rc == C_ORM_ERROR_NOT_FOUND) {
            break;
          }
          goto parse_table_err;
        }
        if (col.n_constraints >= constraint_capacity) {
          struct sql_constraint_t *new_constraints = NULL;
          constraint_capacity *= 2;
          rc = c_orm_system_realloc(col.constraints,
                                    constraint_capacity *
                                        sizeof(struct sql_constraint_t),
                                    (void **)&new_constraints);
          if (rc != C_ORM_OK) {
            c_orm_sql_constraint_free(&constraint);
            goto parse_table_err;
          }
          col.constraints = new_constraints;
        }
        col.constraints[col.n_constraints++] = constraint;
      }

      /* Add column to table */
      {
        size_t new_cap = table->n_columns + 1;
        struct sql_column_t *new_cols = NULL;
        rc = c_orm_system_realloc(table->columns,
                                  new_cap * sizeof(struct sql_column_t),
                                  (void **)&new_cols);
        if (rc != C_ORM_OK) {
          goto parse_table_err;
        }
        table->columns = new_cols;
        table->columns[table->n_columns++] = col;
        memset(&col, 0, sizeof(col));
      }
    }

    rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_COMMA, NULL, &match1);
    if (rc != C_ORM_OK) {
      goto parse_table_err;
    }
    if (match1) {
      continue;
    } else {
      break;
    }
  }

  rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_RPAREN, NULL, &match1);
  if (rc != C_ORM_OK) {
    goto parse_table_err;
  }
  if (!match1) {
    rc = c_orm_sql_parser_set_error(&state,
                                    "Expected ')' at end of table definition");
    goto parse_table_err;
  }

  rc = c_orm_sql_parser_match_kind(&state, SQL_TOKEN_SEMICOLON, NULL, &match1);
  if (rc != C_ORM_OK) {
    goto parse_table_err;
  }
  /* Optional semicolon */

  *out_table = table;
  return C_ORM_OK;

parse_table_err:
  sql_column_partial_free(&col, table);
  return rc;
}

c_orm_error_t parse_sql_ddl(const char *sql_data,
                            struct sql_table_t **out_tables,
                            size_t *out_n_tables) {
  struct sql_token_list_t *list = NULL;
  struct sql_table_t *table = NULL;
  struct sql_parse_error_t err;
  size_t capacity = 8;
  size_t t;
  az_span span;
  c_orm_error_t rc;

  if (!sql_data || !out_tables || !out_n_tables)
    return C_ORM_ERROR_VALIDATION;

  *out_tables = NULL;
  *out_n_tables = 0;

  span = az_span_create_from_str(sql_data);
  rc = sql_lex(span, &list);
  if (rc != C_ORM_OK)
    return rc;

  rc = c_orm_system_calloc(capacity, sizeof(struct sql_table_t),
                           (void **)out_tables);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  {
    struct sql_token_list_t sublist;
    size_t i;
    size_t start_idx = 0;
    int in_table = 0;

    for (i = 0; i < list->size; ++i) {
      if (list->tokens[i].kind == SQL_TOKEN_KEYWORD &&
          list->tokens[i].length == 6 &&
          c_orm_sql_cmp_strncaseeq(list->tokens[i].start, "CREATE", 6)) {
        start_idx = i;
        in_table = 1;
      }

      if (in_table && list->tokens[i].kind == SQL_TOKEN_SEMICOLON) {
        /* Parse this slice */
        sublist.tokens = &list->tokens[start_idx];
        sublist.size = i - start_idx + 1;
        sublist.capacity = sublist.size;

        table = NULL;
        rc = sql_parse_table(&sublist, &table, &err);
        if (rc != C_ORM_OK) {
          if (rc == C_ORM_ERROR_MEMORY) {
            goto cleanup;
          }
        } else {
          if (*out_n_tables >= capacity) {
            size_t new_cap = capacity * 2;
            struct sql_table_t *grown = NULL;
            c_orm_error_t grow_rc = c_orm_system_realloc(
                *out_tables, new_cap * sizeof(struct sql_table_t),
                (void **)&grown);
            if (grow_rc != C_ORM_OK) {
              sql_table_free(table);
              c_orm_system_free(table);
              table = NULL;
              rc = grow_rc;
              goto cleanup;
            }
            memset(grown + capacity, 0,
                   (new_cap - capacity) * sizeof(struct sql_table_t));
            *out_tables = grown;
            capacity = new_cap;
          }
          memcpy(&(*out_tables)[*out_n_tables], table,
                 sizeof(struct sql_table_t));
          c_orm_system_free(table);
          table = NULL;
          (*out_n_tables)++;
        }
        in_table = 0;
      }
    }
  }

  return sql_token_list_free(list);

cleanup:
  for (t = 0; t < *out_n_tables; ++t) {
    sql_table_free(&(*out_tables)[t]);
  }
  c_orm_system_free(*out_tables);
  *out_tables = NULL;
  *out_n_tables = 0;
  sql_token_list_free(list);
  return rc;
}
