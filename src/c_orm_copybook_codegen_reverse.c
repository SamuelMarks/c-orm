/**
 * @file c_orm_copybook_codegen_reverse.c
 * @brief COBOL Copybook SQL DDL emitter and reverse C-metadata / SQL-DDL to
 * COBOL/DCLGEN generators.
 */

/* clang-format off */
#include "c_orm_copybook_codegen_internal.h"
#include "c_orm_log.h"
#include "c_orm_safe_crt.h"
#include "c_orm_sql.h"
#include "c_orm_string_builder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Formats a SQL numeric or single-quote-escaped string literal into
 * `out_buf`.
 * @param val Raw literal text.
 * @param is_numeric Non-zero for unquoted numeric literal, zero for `'...'`.
 * @param out_buf Destination stack buffer.
 * @param cap Capacity of `out_buf`.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t cpy_format_sql_literal(const char *val, int is_numeric,
                                            char *out_buf, size_t cap) {
  size_t i;
  size_t w = 0;
  if (is_numeric) {
    return C_ORM_STRCPY(out_buf, cap, val);
  }
  out_buf[w++] = '\'';
  for (i = 0; val[i] != '\0' && w + 3 < cap; ++i) {
    if (val[i] == '\'') {
      out_buf[w++] = '\'';
      out_buf[w++] = '\'';
    } else {
      out_buf[w++] = val[i];
    }
  }
  out_buf[w++] = '\'';
  out_buf[w] = '\0';
  return C_ORM_OK;
}

/**
 * @brief Appends an inline `CHECK (...)` SQL constraint synthesized from all
 * level-`88` condition items attached to `f`.
 * @param sb Target string builder.
 * @param f COBOL field with `num_conditions > 0`.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t cpy_append_88_check_sql(c_orm_string_builder_t *sb,
                                             const c_orm_cobol_field_t *f) {
  size_t ci;
  int first_term = 1;
  char lo_lit[96];
  char hi_lit[96];
  char expr[256];
  c_orm_error_t rc;

  for (ci = 0; ci < f->num_conditions; ++ci) {
    const c_orm_cobol_condition_t *cnd = &f->conditions[ci];
    size_t vi;
    for (vi = 0; vi < cnd->num_values; ++vi) {
      const c_orm_cobol_value_range_t *vr = &cnd->values[vi];
      const char *sep = first_term ? " CHECK (" : " OR ";
      first_term = 0;
      rc = cpy_format_sql_literal(vr->low_val, vr->is_numeric, lo_lit,
                                  sizeof(lo_lit));
      if (rc != C_ORM_OK) {
        return rc;
      }
      if (vr->is_range) {
        rc = cpy_format_sql_literal(vr->high_val, vr->is_numeric, hi_lit,
                                    sizeof(hi_lit));
        if (rc != C_ORM_OK) {
          return rc;
        }
        rc = C_ORM_SPRINTF(expr, sizeof(expr), "%s(%s >= %s AND %s <= %s)", sep,
                           f->sql_name, lo_lit, f->sql_name, hi_lit);
        if (rc != C_ORM_OK) {
          return rc;
        }
      } else {
        rc = C_ORM_SPRINTF(expr, sizeof(expr), "%s%s = %s", sep, f->sql_name,
                           lo_lit);
        if (rc != C_ORM_OK) {
          return rc;
        }
      }
      rc = c_orm_string_builder_append(sb, expr);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
  }
  return c_orm_string_builder_append(sb, ")");
}

C_ORM_EXPORT c_orm_error_t
c_orm_copybook_emit_sql_ddl(const c_orm_cobol_record_t *rec,
                            c_to_sql_dialect_t dialect, char **out_sql) {
  cpy_flat_vec_t cols;
  c_orm_string_builder_t *sb = NULL;
  const char *s_view = NULL;
  char hdr_buf[192];
  size_t i;
  size_t emitted = 0;
  c_orm_error_t rc;

  if (!rec || !out_sql) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_sql = NULL;
  memset(&cols, 0, sizeof(cols));

  rc = c_orm_cpy_collect_flat_cols(rec->fields, rec->num_fields, "", &cols);
  if (rc != C_ORM_OK) {
    c_orm_system_free(cols.items);
    return rc;
  }
  rc = c_orm_string_builder_init(&sb);
  if (rc != C_ORM_OK) {
    c_orm_system_free(cols.items);
    return rc;
  }

  if (rec->sql_schema_name && (dialect == C_TO_SQL_DIALECT_DB2 ||
                               dialect == C_TO_SQL_DIALECT_POSTGRESQL)) {
    rc = C_ORM_SPRINTF(hdr_buf, sizeof(hdr_buf), "CREATE TABLE %s.%s (\n",
                       rec->sql_schema_name, rec->sql_table_name);
    if (rc != C_ORM_OK) {
      goto fail;
    }
  } else {
    rc = C_ORM_SPRINTF(hdr_buf, sizeof(hdr_buf), "CREATE TABLE %s (\n",
                       rec->sql_table_name);
    if (rc != C_ORM_OK) {
      goto fail;
    }
  }
  rc = c_orm_string_builder_append(sb, hdr_buf);
  if (rc != C_ORM_OK) {
    goto fail;
  }

  for (i = 0; i < cols.count; ++i) {
    const c_orm_cobol_field_t *f = cols.items[i].field;
    char tbuf[96];
    char col_line[256];
    int is_nat = 0;
    int is_dec = 0;

    if (cols.items[i].is_odo_array) {
      continue;
    }

    is_nat = CPY_IS_NATIONAL_FIELD(f);
    is_dec = CPY_IS_DECIMAL_FIELD(f);
    if (f->is_dclgen_varchar) {
      if (f->is_dclgen_vargraphic && dialect == C_TO_SQL_DIALECT_DB2) {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf),
                           "VARGRAPHIC(" C_ORM_FMT_SIZE_T ")",
                           C_ORM_CAST_SIZE_T(f->dclgen_max_chars));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf), "VARCHAR(" C_ORM_FMT_SIZE_T ")",
                           C_ORM_CAST_SIZE_T(f->dclgen_max_chars));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
    } else if (f->sql_for_bit_data) {
      if (dialect == C_TO_SQL_DIALECT_DB2) {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf),
                           "CHAR(" C_ORM_FMT_SIZE_T ") FOR BIT DATA",
                           C_ORM_CAST_SIZE_T(f->element_byte_size));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else if (dialect == C_TO_SQL_DIALECT_POSTGRESQL ||
                 dialect == C_TO_SQL_DIALECT_SQLITE) {
        rc = C_ORM_STRCPY(tbuf, sizeof(tbuf),
                          dialect == C_TO_SQL_DIALECT_POSTGRESQL ? "BYTEA"
                                                                 : "BLOB");
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf), "BINARY(" C_ORM_FMT_SIZE_T ")",
                           C_ORM_CAST_SIZE_T(f->element_byte_size));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
    } else if (is_nat) {
      if (dialect == C_TO_SQL_DIALECT_DB2) {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf), "GRAPHIC(" C_ORM_FMT_SIZE_T ")",
                           C_ORM_CAST_SIZE_T(f->display_length));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf), "VARCHAR(" C_ORM_FMT_SIZE_T ")",
                           C_ORM_CAST_SIZE_T(f->display_length * 4));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
    } else if (f->usage == C_ORM_COBOL_USAGE_COMP_1) {
      rc = C_ORM_STRCPY(tbuf, sizeof(tbuf), "REAL");
      if (rc != C_ORM_OK) {
        goto fail;
      }
    } else if (f->usage == C_ORM_COBOL_USAGE_COMP_2) {
      rc = C_ORM_STRCPY(tbuf, sizeof(tbuf),
                        dialect == C_TO_SQL_DIALECT_DB2 ? "DOUBLE"
                                                        : "DOUBLE PRECISION");
      if (rc != C_ORM_OK) {
        goto fail;
      }
    } else if (f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
      if (is_dec) {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf), "DECIMAL(%u, %u)",
                           (unsigned int)f->total_digits,
                           (unsigned int)f->frac_digits);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else if (f->total_digits <= 4) {
        rc = C_ORM_STRCPY(tbuf, sizeof(tbuf),
                          dialect == C_TO_SQL_DIALECT_SQLITE ? "INTEGER"
                                                             : "SMALLINT");
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else if (f->total_digits <= 9) {
        rc = C_ORM_STRCPY(tbuf, sizeof(tbuf), "INTEGER");
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_STRCPY(tbuf, sizeof(tbuf), "BIGINT");
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
    } else {
      if (f->element_byte_size > 254 && dialect == C_TO_SQL_DIALECT_DB2) {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf), "VARCHAR(" C_ORM_FMT_SIZE_T ")",
                           C_ORM_CAST_SIZE_T(f->element_byte_size));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_SPRINTF(tbuf, sizeof(tbuf), "CHAR(" C_ORM_FMT_SIZE_T ")",
                           C_ORM_CAST_SIZE_T(f->element_byte_size));
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
    }

    rc = C_ORM_SPRINTF(col_line, sizeof(col_line), "%s  %s %s%s%s",
                       (emitted > 0) ? ",\n" : "", f->sql_name, tbuf,
                       (!f->has_sql_decl || f->sql_not_null) ? " NOT NULL" : "",
                       f->sql_is_pk ? " PRIMARY KEY" : "");
    if (rc != C_ORM_OK) {
      goto fail;
    }
    emitted++;
    rc = c_orm_string_builder_append(sb, col_line);
    if (rc != C_ORM_OK) {
      goto fail;
    }
    if (f->num_conditions > 0) {
      rc = cpy_append_88_check_sql(sb, f);
      if (rc != C_ORM_OK) {
        goto fail;
      }
    }
  }

  rc = c_orm_string_builder_append(sb, "\n);\n");
  if (rc != C_ORM_OK) {
    goto fail;
  }
  rc = c_orm_string_builder_get(sb, &s_view);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  rc = c_orm_strdup(s_view, out_sql);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  c_orm_string_builder_free(sb);
  c_orm_system_free(cols.items);
  return C_ORM_OK;

fail:
  c_orm_string_builder_free(sb);
  c_orm_system_free(cols.items);
  return rc;
}

/**
 * @brief Appends a formatted COBOL line in either 80-column fixed format (with
 * 6-digit sequence numbers in cols 1-6) or free format.
 * @param sb Target string builder.
 * @param format `FIXED` or `FREE` (`AUTO` defaults to `FIXED`).
 * @param seq_io Monotonic sequence counter (`000100`, `000200`, ...).
 * @param indicator Col 7 indicator (`' '` or `'*'`).
 * @param body Line body (cols 8-72 in fixed format).
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_emit_cobol_line(c_orm_string_builder_t *sb,
                                         c_orm_cobol_format_t format,
                                         size_t *seq_io, char indicator,
                                         const char *body) {
  char line_buf[128];
  unsigned int seq_num;
  c_orm_error_t rc;
  (*seq_io) += 100;
  if (format == C_ORM_COBOL_FORMAT_FREE) {
    rc = C_ORM_SPRINTF(line_buf, sizeof(line_buf), "%s%s\n",
                       (indicator == '*') ? "*> " : "", body);
    if (rc != C_ORM_OK) {
      return rc;
    }
  } else {
    seq_num = (unsigned int)(*seq_io % 1000000U);
    rc = C_ORM_SPRINTF(line_buf, sizeof(line_buf), "%06u%c%-65.65s\n", seq_num,
                       indicator, body);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  return c_orm_string_builder_append(sb, line_buf);
}

/**
 * @brief Emits an IBM Db2 `DCLGEN` `49`-level `LEN`/`TEXT` group for a
 * variable-length `VARCHAR` or `VARGRAPHIC` column.
 * @param sb Target string builder.
 * @param format Output COBOL format (`FIXED` or `FREE`).
 * @param seq_io Sequence number state.
 * @param cname Uppercase COBOL column name.
 * @param is_graphic Non-zero for `PIC G(n) USAGE DISPLAY-1`, zero for `PIC
 * X(n)`.
 * @param max_len Maximum character/graphic capacity.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t cpy_emit_dclgen_49_group(c_orm_string_builder_t *sb,
                                              c_orm_cobol_format_t format,
                                              size_t *seq_io, const char *cname,
                                              int is_graphic,
                                              unsigned int max_len) {
  char line[128];
  c_orm_error_t rc;
  rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s.", cname);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = cpy_emit_cobol_line(sb, format, seq_io, ' ', line);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = C_ORM_SPRINTF(line, sizeof(line),
                     "        49 %s-LEN PIC S9(4) USAGE COMP.", cname);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = cpy_emit_cobol_line(sb, format, seq_io, ' ', line);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc =
      C_ORM_SPRINTF(line, sizeof(line),
                    is_graphic ? "        49 %s-TEXT PIC G(%u) USAGE DISPLAY-1."
                               : "        49 %s-TEXT PIC X(%u).",
                    cname, max_len);
  if (rc != C_ORM_OK) {
    return rc;
  }
  return cpy_emit_cobol_line(sb, format, seq_io, ' ', line);
}

#define CPY_ASCII_UPPER(c)                                                     \
  (((c) >= 'a' && (c) <= 'z') ? (unsigned char)((c) - ('a' - 'A')) : (c))

/**
 * @brief Converts an identifier to COBOL uppercase hyphenated style (`_` ->
 * `-`).
 * @param src Source identifier.
 * @param dst Destination buffer.
 * @param dst_cap Capacity of `dst`.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t cpy_to_cobol_ident(const char *src, char *dst,
                                        size_t dst_cap) {
  size_t i = 0;
  while (src[i] != '\0' && i + 1 < dst_cap) {
    unsigned char c = CPY_ASCII_UPPER((unsigned char)src[i]);
    if (c == '_') {
      c = '-';
    }
    dst[i] = (char)c;
    i++;
  }
  dst[i] = '\0';
  return C_ORM_OK;
}

/**
 * @brief Converts an identifier to SQL uppercase underscore style (`-` -> `_`).
 * @param src Source identifier.
 * @param dst Destination buffer.
 * @param dst_cap Capacity of `dst`.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t cpy_to_sql_upper(const char *src, char *dst,
                                      size_t dst_cap) {
  size_t i = 0;
  while (src[i] != '\0' && i + 1 < dst_cap) {
    unsigned char c = CPY_ASCII_UPPER((unsigned char)src[i]);
    if (c == '-') {
      c = '_';
    }
    dst[i] = (char)c;
    i++;
  }
  dst[i] = '\0';
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_meta_to_copybook_emit(
    const c_orm_table_meta_t *meta, c_orm_cobol_format_t format,
    int emit_dclgen, char **out_cpy) {
  c_orm_string_builder_t *sb = NULL;
  const char *s_view = NULL;
  size_t seq = 0;
  char tbl_sql[64];
  char tbl_cob[64];
  char line[128];
  size_t i;
  c_orm_error_t rc;
  c_orm_error_t id_rc;

  if (!meta || !meta->name || !out_cpy) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_cpy = NULL;
  id_rc = cpy_to_sql_upper(meta->name, tbl_sql, sizeof(tbl_sql));
  rc = cpy_to_cobol_ident(meta->name, tbl_cob, sizeof(tbl_cob));
  id_rc = (c_orm_error_t)((id_rc != C_ORM_OK) * (int)id_rc +
                          (id_rc == C_ORM_OK) * (int)rc);

  rc = c_orm_string_builder_init(&sb);
  rc = (c_orm_error_t)((id_rc != C_ORM_OK) * (int)id_rc +
                       (id_rc == C_ORM_OK) * (int)rc);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  if (format == C_ORM_COBOL_FORMAT_FREE) {
    rc = c_orm_string_builder_append(sb, ">>SOURCE FORMAT FREE\n");
    if (rc != C_ORM_OK) {
      goto fail;
    }
  }

  rc = C_ORM_SPRINTF(line, sizeof(line), " DCLGEN TABLE(%s) GENERATED BY C-ORM",
                     tbl_sql);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  rc = cpy_emit_cobol_line(sb, format, &seq, '*', line);
  if (rc != C_ORM_OK) {
    goto fail;
  }

  if (emit_dclgen) {
    rc = C_ORM_SPRINTF(line, sizeof(line), "     EXEC SQL DECLARE %s TABLE",
                       tbl_sql);
    if (rc != C_ORM_OK) {
      goto fail;
    }
    rc = cpy_emit_cobol_line(sb, format, &seq, ' ', line);
    if (rc != C_ORM_OK) {
      goto fail;
    }
    rc = cpy_emit_cobol_line(sb, format, &seq, ' ', "     (");
    if (rc != C_ORM_OK) {
      goto fail;
    }
    for (i = 0; i < meta->num_columns; ++i) {
      const c_orm_column_meta_t *col = &meta->columns[i];
      char csql[48];
      char sql_t[48];
      const char *comma = (i + 1 < meta->num_columns) ? "," : "";
      id_rc = cpy_to_sql_upper(col->name, csql, sizeof(csql));
      id_rc = (c_orm_error_t)((id_rc != C_ORM_OK) * (int)id_rc);

      switch (col->type) {
      case C_ORM_TYPE_INT32:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "INTEGER");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_INT64:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "BIGINT");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_BOOL:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "SMALLINT");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_FLOAT:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "REAL");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_DOUBLE:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "DOUBLE");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_DECIMAL:
      case C_ORM_TYPE_DECFLOAT:
        rc = C_ORM_SPRINTF(sql_t, sizeof(sql_t), "DECIMAL(%u, %u)",
                           col->precision > 0 ? (unsigned int)col->precision
                                              : 15U,
                           (unsigned int)col->scale);
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_CHAR_FIXED:
        rc = C_ORM_SPRINTF(
            sql_t, sizeof(sql_t), "CHAR(" C_ORM_FMT_SIZE_T ")",
            C_ORM_CAST_SIZE_T(col->fixed_length > 0 ? col->fixed_length : 32U));
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_BINARY_FIXED:
        rc = C_ORM_SPRINTF(
            sql_t, sizeof(sql_t), "CHAR(" C_ORM_FMT_SIZE_T ") FOR BIT DATA",
            C_ORM_CAST_SIZE_T(col->fixed_length > 0 ? col->fixed_length : 16U));
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_GRAPHIC:
        rc = C_ORM_SPRINTF(sql_t, sizeof(sql_t), "GRAPHIC(%u)",
                           col->precision > 0 ? (unsigned int)col->precision
                                              : 32U);
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_VARGRAPHIC:
        rc = C_ORM_SPRINTF(sql_t, sizeof(sql_t), "VARGRAPHIC(%u)",
                           col->precision > 0 ? (unsigned int)col->precision
                                              : 128U);
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_DATE:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "DATE");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_TIME:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "TIME");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      case C_ORM_TYPE_TIMESTAMP:
        rc = C_ORM_STRCPY(sql_t, sizeof(sql_t), "TIMESTAMP");
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      default:
        rc = C_ORM_SPRINTF(sql_t, sizeof(sql_t), "VARCHAR(%u)",
                           col->precision > 0 ? (unsigned int)col->precision
                                              : 128U);
        if (rc != C_ORM_OK) {
          goto fail;
        }
        break;
      }
      rc = C_ORM_SPRINTF(line, sizeof(line), "       %s %s%s%s%s", csql, sql_t,
                         col->is_nullable ? "" : " NOT NULL",
                         col->is_pk ? " PRIMARY KEY" : "", comma);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      rc = cpy_emit_cobol_line(sb, format, &seq, ' ', line);
      if (rc != C_ORM_OK) {
        goto fail;
      }
    }
    rc = cpy_emit_cobol_line(sb, format, &seq, ' ', "     ) END-EXEC.");
    if (rc != C_ORM_OK) {
      goto fail;
    }
  }

  if (emit_dclgen) {
    rc = C_ORM_SPRINTF(line, sizeof(line), " 01  DCL%s.", tbl_cob);
    if (rc != C_ORM_OK) {
      goto fail;
    }
  } else {
    rc = C_ORM_SPRINTF(line, sizeof(line), " 01  %s.", tbl_cob);
    if (rc != C_ORM_OK) {
      goto fail;
    }
  }
  rc = cpy_emit_cobol_line(sb, format, &seq, ' ', line);
  if (rc != C_ORM_OK) {
    goto fail;
  }

  for (i = 0; i < meta->num_columns; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    char cname[48];
    int emitted_group = 0;
    id_rc = cpy_to_cobol_ident(col->name, cname, sizeof(cname));

    switch (col->type) {
    case C_ORM_TYPE_INT32:
      rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s PIC S9(9) USAGE COMP.",
                         cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_INT64:
      rc = C_ORM_SPRINTF(line, sizeof(line),
                         "     10 %s PIC S9(18) USAGE COMP.", cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_BOOL:
      rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s PIC S9(4) USAGE COMP.",
                         cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_FLOAT:
      rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s USAGE COMP-1.", cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_DOUBLE:
      rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s USAGE COMP-2.", cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_DECIMAL:
    case C_ORM_TYPE_DECFLOAT: {
      unsigned int p = col->precision > 0 ? (unsigned int)col->precision : 15U;
      unsigned int s = (unsigned int)col->scale;
      unsigned int ip = (p > s) ? (p - s) : 0U;
      if (s == 0) {
        rc = C_ORM_SPRINTF(line, sizeof(line),
                           "     10 %s PIC S9(%u) USAGE COMP-3.", cname, p);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else if (ip == 0) {
        rc = C_ORM_SPRINTF(line, sizeof(line),
                           "     10 %s PIC SV9(%u) USAGE COMP-3.", cname, s);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_SPRINTF(line, sizeof(line),
                           "     10 %s PIC S9(%u)V9(%u) USAGE COMP-3.", cname,
                           ip, s);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
      break;
    }
    case C_ORM_TYPE_CHAR_FIXED:
    case C_ORM_TYPE_BINARY_FIXED: {
      size_t fl = col->fixed_length > 0 ? col->fixed_length : 32U;
      rc = C_ORM_SPRINTF(line, sizeof(line),
                         "     10 %s PIC X(" C_ORM_FMT_SIZE_T ").", cname,
                         C_ORM_CAST_SIZE_T(fl));
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    }
    case C_ORM_TYPE_GRAPHIC: {
      unsigned int gl = col->precision > 0 ? (unsigned int)col->precision : 32U;
      rc = C_ORM_SPRINTF(line, sizeof(line),
                         "     10 %s PIC G(%u) USAGE DISPLAY-1.", cname, gl);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    }
    case C_ORM_TYPE_DATE:
      rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s PIC X(10).", cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_TIME:
      rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s PIC X(8).", cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_TIMESTAMP:
      rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s PIC X(26).", cname);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      break;
    case C_ORM_TYPE_VARGRAPHIC: {
      unsigned int vgl =
          col->precision > 0 ? (unsigned int)col->precision : 128U;
      if (emit_dclgen) {
        emitted_group = 1;
        rc = cpy_emit_dclgen_49_group(sb, format, &seq, cname, 1, vgl);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_SPRINTF(line, sizeof(line),
                           "     10 %s PIC G(%u) USAGE DISPLAY-1.", cname, vgl);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
      break;
    }
    default: {
      unsigned int vl =
          col->precision > 0 ? (unsigned int)col->precision : 128U;
      if (emit_dclgen) {
        emitted_group = 1;
        rc = cpy_emit_dclgen_49_group(sb, format, &seq, cname, 0, vl);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      } else {
        rc = C_ORM_SPRINTF(line, sizeof(line), "     10 %s PIC X(%u).", cname,
                           vl);
        if (rc != C_ORM_OK) {
          goto fail;
        }
      }
      break;
    }
    }
    if (!emitted_group) {
      rc = cpy_emit_cobol_line(sb, format, &seq, ' ', line);
      rc = (c_orm_error_t)((id_rc != C_ORM_OK) * (int)id_rc +
                           (id_rc == C_ORM_OK) * (int)rc);
      if (rc != C_ORM_OK) {
        goto fail;
      }
    }
  }

  if (emit_dclgen && meta->num_columns > 0) {
    rc = C_ORM_SPRINTF(line, sizeof(line), " 01  IND-%s.", tbl_cob);
    if (rc != C_ORM_OK) {
      goto fail;
    }
    rc = cpy_emit_cobol_line(sb, format, &seq, ' ', line);
    if (rc != C_ORM_OK) {
      goto fail;
    }
    for (i = 0; i < meta->num_columns; ++i) {
      char cname[48];
      id_rc = cpy_to_cobol_ident(meta->columns[i].name, cname, sizeof(cname));
      rc = C_ORM_SPRINTF(line, sizeof(line),
                         "     10 IND-%s PIC S9(4) USAGE COMP.", cname);
      rc = (c_orm_error_t)((id_rc != C_ORM_OK) * (int)id_rc +
                           (id_rc == C_ORM_OK) * (int)rc);
      if (rc != C_ORM_OK) {
        goto fail;
      }
      rc = cpy_emit_cobol_line(sb, format, &seq, ' ', line);
      if (rc != C_ORM_OK) {
        goto fail;
      }
    }
  }

  rc = c_orm_string_builder_get(sb, &s_view);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  rc = c_orm_strdup(s_view, out_cpy);
  if (rc != C_ORM_OK) {
    goto fail;
  }
  c_orm_string_builder_free(sb);
  return C_ORM_OK;

fail:
  c_orm_string_builder_free(sb);
  return rc;
}

C_ORM_EXPORT c_orm_error_t
c_orm_sql_to_copybook_emit(const char *sql_ddl, c_orm_cobol_format_t format,
                           int emit_dclgen, char **out_cpy) {
  struct sql_table_t *tables = NULL;
  size_t n_tables = 0;
  c_orm_string_builder_t *all_sb = NULL;
  const char *all_view = NULL;
  size_t ti;
  c_orm_error_t rc;

  if (!sql_ddl || !out_cpy) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_cpy = NULL;

  rc = parse_sql_ddl(sql_ddl, &tables, &n_tables);
  if (rc != C_ORM_OK || n_tables == 0) {
    c_orm_system_free(tables);
    return (rc != C_ORM_OK) ? rc : C_ORM_ERROR_SQL;
  }

  rc = c_orm_string_builder_init(&all_sb);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  for (ti = 0; ti < n_tables; ++ti) {
    const struct sql_table_t *tbl = &tables[ti];
    c_orm_column_meta_t *cols = NULL;
    c_orm_table_meta_t meta;
    char *one_cpy = NULL;
    size_t ci;

    rc = c_orm_system_calloc(tbl->n_columns, sizeof(c_orm_column_meta_t),
                             (void **)&cols);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    for (ci = 0; ci < tbl->n_columns; ++ci) {
      const struct sql_column_t *sc = &tbl->columns[ci];
      size_t k;
      int is_nn = 0;
      int is_pk = 0;
      for (k = 0; k < sc->n_constraints; ++k) {
        if (sc->constraints[k].type == SQL_CONSTRAINT_NOT_NULL) {
          is_nn = 1;
        } else if (sc->constraints[k].type == SQL_CONSTRAINT_PRIMARY_KEY) {
          is_pk = 1;
          is_nn = 1;
        }
      }
      cols[ci].name = sc->name;
      cols[ci].is_pk = is_pk ? true : false;
      cols[ci].is_nullable = is_nn ? false : true;
      switch (sc->type) {
      case SQL_TYPE_SMALLINT:
        cols[ci].type = C_ORM_TYPE_BOOL;
        break;
      case SQL_TYPE_INT:
        cols[ci].type = C_ORM_TYPE_INT32;
        break;
      case SQL_TYPE_BIGINT:
        cols[ci].type = C_ORM_TYPE_INT64;
        break;
      case SQL_TYPE_FLOAT:
        cols[ci].type = C_ORM_TYPE_FLOAT;
        break;
      case SQL_TYPE_DOUBLE:
        cols[ci].type = C_ORM_TYPE_DOUBLE;
        break;
      case SQL_TYPE_DECIMAL:
      case SQL_TYPE_NUMERIC:
      case SQL_TYPE_DECFLOAT:
        cols[ci].type = C_ORM_TYPE_DECIMAL;
        cols[ci].precision = (unsigned char)(sc->length > 0 ? sc->length : 15);
        cols[ci].scale = (unsigned char)(sc->scale >= 0 ? sc->scale : 0);
        break;
      case SQL_TYPE_CHAR:
        cols[ci].type = sc->is_for_bit_data ? C_ORM_TYPE_BINARY_FIXED
                                            : C_ORM_TYPE_CHAR_FIXED;
        cols[ci].fixed_length = (size_t)(sc->length > 0 ? sc->length : 1);
        break;
      case SQL_TYPE_BINARY:
        cols[ci].type = C_ORM_TYPE_BINARY_FIXED;
        cols[ci].fixed_length = (size_t)(sc->length > 0 ? sc->length : 16);
        break;
      case SQL_TYPE_GRAPHIC:
        cols[ci].type = C_ORM_TYPE_GRAPHIC;
        cols[ci].precision = (unsigned char)(sc->length > 0 ? sc->length : 32);
        break;
      case SQL_TYPE_VARGRAPHIC:
      case SQL_TYPE_DBCLOB:
        cols[ci].type = C_ORM_TYPE_VARGRAPHIC;
        cols[ci].precision =
            (unsigned char)(sc->length > 0 && sc->length <= 255 ? sc->length
                                                                : 128);
        break;
      case SQL_TYPE_DATE:
        cols[ci].type = C_ORM_TYPE_DATE;
        break;
      case SQL_TYPE_TIME:
        cols[ci].type = C_ORM_TYPE_TIME;
        break;
      case SQL_TYPE_TIMESTAMP:
        cols[ci].type = C_ORM_TYPE_TIMESTAMP;
        break;
      default:
        cols[ci].type = C_ORM_TYPE_STRING;
        cols[ci].precision =
            (unsigned char)(sc->length > 0 && sc->length <= 255 ? sc->length
                                                                : 128);
        break;
      }
    }

    memset(&meta, 0, sizeof(meta));
    meta.name = tbl->name;
    meta.columns = cols;
    meta.num_columns = tbl->n_columns;

    rc = c_orm_meta_to_copybook_emit(&meta, format, emit_dclgen, &one_cpy);
    if (rc != C_ORM_OK) {
      c_orm_system_free(cols);
      goto cleanup;
    }
    c_orm_system_free(cols);
    rc = c_orm_string_builder_append(all_sb, one_cpy);
    if (rc != C_ORM_OK) {
      c_orm_system_free(one_cpy);
      goto cleanup;
    }
    c_orm_system_free(one_cpy);
  }

  rc = c_orm_string_builder_get(all_sb, &all_view);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_strdup(all_view, out_cpy);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

cleanup:
  c_orm_string_builder_free(all_sb);
  for (ti = 0; ti < n_tables; ++ti) {
    sql_table_free(&tables[ti]);
  }
  c_orm_system_free(tables);
  return rc;
}
