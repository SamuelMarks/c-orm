/**
 * @file c_orm_api_update_ext.c
 * @brief Optimistic concurrency updates, partial dirty-column updates,
 * composite-key mutations, save, and delete APIs.
 */

/* clang-format off */
#include "c_orm_api_internal.h"
#include "c_orm_log.h"
#include "c_orm_ast.h"
#include "c_orm_query_builder.h"
#include "c_orm_uuid.h"
#include "c_orm_sql.h"
#include "hydrate_router.h"
#include "c_cdd/json_dom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
/* clang-format on */

/**
 * @brief Update a record by a composite primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param num_keys Number of primary key components.
 * @param key_values Array of CddCVariant structures representing the key
 * values.
 * @param in_struct Pointer to the struct containing the updated data.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_update_by_composite_key(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, size_t num_keys,
    const struct CddCVariant *key_values, const void *in_struct) {
  c_orm_error_t rc;
  c_orm_query_t *query = NULL;
  int bind_idx = 1;
  size_t i;
  int has_row;

  LOG_DEBUG("c_orm_update_by_composite_key: entry");
  if (!db || !meta || !in_struct || (num_keys > 0 && !key_values)) {
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_update_by_composite_key: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_update_by_composite_key: exit");
    return rc;
  }

  if (!meta->query_update) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_update_by_composite_key: exit");
    return rc;
  }

  rc = c_orm_prepare_cached(db, meta->query_update, &query);
  if (rc != C_ORM_OK)
    return rc;

  for (i = 0; i < meta->num_columns; i++) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    if (col->type == C_ORM_TYPE_INT32) {
      int32_t val;
      memcpy(&val, (const char *)in_struct + col->offset, sizeof(val));
      rc = db->vtable->bind_int32(query, bind_idx++, val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (col->type == C_ORM_TYPE_BOOL) {
      int32_t val = *(const uint8_t *)((const char *)in_struct + col->offset);
      rc = db->vtable->bind_int32(query, bind_idx++, val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (col->type == C_ORM_TYPE_INT64) {
      int64_t val;
      memcpy(&val, (const char *)in_struct + col->offset, sizeof(val));
      rc = db->vtable->bind_int64(query, bind_idx++, val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (col->type == C_ORM_TYPE_DOUBLE ||
               col->type == C_ORM_TYPE_FLOAT) {
      double val;
      if (col->type == C_ORM_TYPE_FLOAT) {
        float temp;
        memcpy(&temp, (const char *)in_struct + col->offset, sizeof(temp));
        val = (double)temp;
      } else {
        memcpy(&val, (const char *)in_struct + col->offset, sizeof(val));
      }
      rc = db->vtable->bind_double(query, bind_idx++, val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (col->type == C_ORM_TYPE_DECIMAL ||
               col->type == C_ORM_TYPE_DECFLOAT) {
      const c_orm_decimal_t *dptr =
          (const c_orm_decimal_t *)((const char *)in_struct + col->offset);
      if (db->vtable->bind_decimal) {
        rc = db->vtable->bind_decimal(query, bind_idx++, dptr);
        if (rc != C_ORM_OK) {
          goto comp_upd_err;
        }
      } else {
        char dbuf[64];
        rc = c_orm_decimal_to_str(dptr, dbuf, sizeof(dbuf), NULL);
        if (rc != C_ORM_OK) {
          goto comp_upd_err;
        }
        rc = db->vtable->bind_string(query, bind_idx++, dbuf);
        if (rc != C_ORM_OK) {
          goto comp_upd_err;
        }
      }
    } else if (col->type == C_ORM_TYPE_STRING ||
               col->type == C_ORM_TYPE_TIMESTAMP) {
      char *val;
      memcpy(&val, (const char *)in_struct + col->offset, sizeof(val));
      if (!val) {
        rc = db->vtable->bind_null(query, bind_idx++);
        if (rc != C_ORM_OK) {
          goto comp_upd_err;
        }
      } else {
        rc = db->vtable->bind_string(query, bind_idx++, val);
        if (rc != C_ORM_OK) {
          goto comp_upd_err;
        }
      }
    } else {
      rc = C_ORM_ERROR_NOT_IMPLEMENTED;
      goto comp_upd_err;
    }
  }

  for (i = 0; i < num_keys; i++) {
    const struct CddCVariant *var = &key_values[i];
    if (var->type == CDD_C_VARIANT_TYPE_INT) {
      rc = db->vtable->bind_int64(query, bind_idx++, var->value.i_val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_FLOAT) {
      rc = db->vtable->bind_double(query, bind_idx++, var->value.f_val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_STRING) {
      rc = db->vtable->bind_string(query, bind_idx++, var->value.s_val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_DECIMAL &&
               db->vtable->bind_decimal) {
      rc = db->vtable->bind_decimal(query, bind_idx++, &var->value.d_val);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_BLOB) {
      rc = db->vtable->bind_blob(query, bind_idx++,
                                 (const void *)var->value.b_val.data,
                                 (size_t)var->value.b_val.size);
      if (rc != C_ORM_OK) {
        goto comp_upd_err;
      }
    } else {
      rc = C_ORM_ERROR_NOT_IMPLEMENTED;
      goto comp_upd_err;
    }
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto comp_upd_err;
  }

  LOG_DEBUG("c_orm_update_by_composite_key: exit");
  return c_orm_finalize_cached(db, query);

comp_upd_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  return rc;
}
}

/**
 * @brief Delete a record by a composite primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param num_keys Number of primary key components.
 * @param key_values Array of CddCVariant structures representing the key
 * values.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_by_composite_key(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, size_t num_keys,
    const struct CddCVariant *key_values) {
  c_orm_error_t rc;

  c_orm_query_t *query;
  int has_row;
  size_t i;

  LOG_DEBUG("c_orm_delete_by_composite_key: entry");
  if (!db || !meta || !key_values) {
    LOG_DEBUG("c_orm_delete_by_composite_key: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_delete_by_composite_key: exit");
    return rc;
  }

  if (!meta->query_delete_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_delete_by_composite_key: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_delete_by_composite_key: exit");
    return rc;
  }

  rc = c_orm_prepare_cached(db, meta->query_delete_by_pk, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_delete_by_composite_key: exit");
    return rc;
  }

  for (i = 0; i < num_keys; ++i) {
    const struct CddCVariant *var = &key_values[i];
    if (var->type == CDD_C_VARIANT_TYPE_INT) {
      rc = db->vtable->bind_int64(query, (int)(i + 1), var->value.i_val);
      if (rc != C_ORM_OK) {
        goto comp_del_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_STRING) {
      rc = db->vtable->bind_string(query, (int)(i + 1), var->value.s_val);
      if (rc != C_ORM_OK) {
        goto comp_del_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_DECIMAL &&
               db->vtable->bind_decimal) {
      rc = db->vtable->bind_decimal(query, (int)(i + 1), &var->value.d_val);
      if (rc != C_ORM_OK) {
        goto comp_del_err;
      }
    } else {
      rc = C_ORM_ERROR_NOT_IMPLEMENTED;
      goto comp_del_err;
    }
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto comp_del_err;
  }
  LOG_DEBUG("c_orm_delete_by_composite_key: exit");
  return c_orm_finalize_cached(db, query);

comp_del_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  LOG_DEBUG("c_orm_delete_by_composite_key: exit");
  return rc;
}
}
/**
 * @brief Binds a scalar primary-key value (`INT32`, `STRING`, or `INT64`) to a
 * parameter slot.
 *
 * @param db Database connection.
 * @param query Prepared statement handle.
 * @param bind_idx 1-based parameter index.
 * @param pk_col Primary-key column metadata.
 * @param field_ptr Pointer to the PK field inside the struct.
 * @return C_ORM_OK on success, C_ORM_ERROR_NOT_IMPLEMENTED on unsupported PK
 * type, or driver bind error.
 */
c_orm_error_t c_orm_api_bind_pk_scalar(c_orm_db_t *db, c_orm_query_t *query,
                                       int bind_idx,
                                       const c_orm_column_meta_t *pk_col,
                                       const void *field_ptr) {
  if (pk_col->type == C_ORM_TYPE_INT32) {
    return db->vtable->bind_int32(query, bind_idx, *(const int32_t *)field_ptr);
  }
  if (pk_col->type == C_ORM_TYPE_STRING) {
    return db->vtable->bind_string(query, bind_idx,
                                   *(const char *const *)field_ptr);
  }
  if (pk_col->type == C_ORM_TYPE_INT64) {
    return db->vtable->bind_int64(query, bind_idx, *(const int64_t *)field_ptr);
  }
  return C_ORM_ERROR_NOT_IMPLEMENTED;
}

/**
 * @brief Binds the primary key and expected previous version for optimistic
 * locking queries.
 *
 * @param db Database connection.
 * @param query Prepared statement handle.
 * @param pk_col Primary key column metadata.
 * @param in_struct Input record structure pointer.
 * @param start_idx 1-based parameter index for the primary key.
 * @param is_ver_i64 Non-zero when version column is 64-bit integer.
 * @param expected_ver Expected prior version value (`new_version - 1`).
 * @return C_ORM_OK on success, or driver bind error code.
 */
static c_orm_error_t bind_optimistic_where(c_orm_db_t *db, c_orm_query_t *query,
                                           const c_orm_column_meta_t *pk_col,
                                           const void *in_struct, int start_idx,
                                           int is_ver_i64,
                                           int64_t expected_ver) {
  c_orm_error_t rc;
  const void *pk_ptr = (const char *)in_struct + pk_col->offset;

  rc = c_orm_api_bind_pk_scalar(db, query, start_idx, pk_col, pk_ptr);
  if (rc != C_ORM_OK) {
    return rc;
  }

  if (is_ver_i64) {
    return db->vtable->bind_int64(query, start_idx + 1, expected_ver);
  }
  return db->vtable->bind_int32(query, start_idx + 1, (int32_t)expected_ver);
}

/**
 * @brief Formats the optimistic lock pre-check SELECT query for the active
 * database dialect (`$1`/`$2` on PostgreSQL, quoted identifiers on Db2/ODBC).
 * @param db Database connection handle.
 * @param table_name Target table name.
 * @param pk_name Primary key column name.
 * @param ver_name Version column name.
 * @param buf Output SQL buffer.
 * @param buf_cap Output SQL buffer capacity.
 * @return C_ORM_OK on success, or Safe CRT error code.
 */
static c_orm_error_t c_orm_format_optimistic_check(const c_orm_db_t *db,
                                                   const char *table_name,
                                                   const char *pk_name,
                                                   const char *ver_name,
                                                   char *buf, size_t buf_cap) {
  if (db->driver_name && (strcmp(db->driver_name, "db2") == 0 ||
                          strcmp(db->driver_name, "odbc") == 0)) {
    return C_ORM_SPRINTF(buf, buf_cap,
                         "SELECT * FROM \"%s\" WHERE \"%s\" = ? AND \"%s\" = ?",
                         table_name, pk_name, ver_name);
  }
  if (db->driver_name && strcmp(db->driver_name, "postgres") == 0) {
    return C_ORM_SPRINTF(buf, buf_cap,
                         "SELECT * FROM %s WHERE %s = $1 AND %s = $2",
                         table_name, pk_name, ver_name);
  }
  return C_ORM_SPRINTF(buf, buf_cap, "SELECT * FROM %s WHERE %s = ? AND %s = ?",
                       table_name, pk_name, ver_name);
}

/**
 * @brief Formats the optimistic UPDATE statement with dialect-appropriate
 * quoting and WHERE placeholders.
 * @param db Database connection handle.
 * @param table_name Target table name.
 * @param set_buf Formatted SET clause string.
 * @param pk_name Primary key column name.
 * @param ver_name Version column name.
 * @param next_ph Next 1-based parameter index for PostgreSQL `$N`.
 * @param upd_sql Output buffer receiving full UPDATE SQL.
 * @param upd_cap Output buffer capacity.
 * @return C_ORM_OK on success, or Safe CRT error code.
 */
static c_orm_error_t
c_orm_format_optimistic_update(const c_orm_db_t *db, const char *table_name,
                               const char *set_buf, const char *pk_name,
                               const char *ver_name, size_t next_ph,
                               char *upd_sql, size_t upd_cap) {
  if (db->driver_name && (strcmp(db->driver_name, "db2") == 0 ||
                          strcmp(db->driver_name, "odbc") == 0)) {
    return C_ORM_SPRINTF(upd_sql, upd_cap,
                         "UPDATE \"%s\" SET %s WHERE \"%s\" = ? AND \"%s\" = ?",
                         table_name, set_buf, pk_name, ver_name);
  }
  if (db->driver_name && strcmp(db->driver_name, "postgres") == 0) {
    char ph1[24];
    char ph2[24];
    char rev[24];
    size_t rlen = 0U;
    size_t pos = 0U;
    size_t v = next_ph;

    ph1[pos++] = '$';
    do {
      rev[rlen++] = (char)('0' + (v % 10U));
      v /= 10U;
    } while (v > 0U);
    while (rlen > 0U) {
      ph1[pos++] = rev[--rlen];
    }
    ph1[pos] = '\0';

    pos = 0U;
    rlen = 0U;
    v = next_ph + 1U;
    ph2[pos++] = '$';
    do {
      rev[rlen++] = (char)('0' + (v % 10U));
      v /= 10U;
    } while (v > 0U);
    while (rlen > 0U) {
      ph2[pos++] = rev[--rlen];
    }
    ph2[pos] = '\0';

    return C_ORM_SPRINTF(upd_sql, upd_cap,
                         "UPDATE %s SET %s WHERE %s = %s AND %s = %s",
                         table_name, set_buf, pk_name, ph1, ver_name, ph2);
  }
  return C_ORM_SPRINTF(upd_sql, upd_cap,
                       "UPDATE %s SET %s WHERE %s = ? AND %s = ?", table_name,
                       set_buf, pk_name, ver_name);
}

/**
 * @brief Update an existing record in the database utilizing optimistic locking
 * via version column.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param version_column_name Name of the column tracking the version.
 * @param in_struct Pointer to the struct containing the updated data (and PK).
 * @return C_ORM_OK on success, C_ORM_ERROR_NOT_FOUND on version mismatch.
 */
C_ORM_EXPORT c_orm_error_t c_orm_update_optimistic(
    c_orm_db_t *db, const c_orm_table_meta_t *meta,
    const char *version_column_name, const void *in_struct) {
  c_orm_error_t rc;
  c_orm_error_t fin_rc;
  const c_orm_column_meta_t *pk_col = NULL;
  const c_orm_column_meta_t *ver_col = NULL;
  const void *ver_ptr;
  int64_t expected_ver = 0;
  int is_ver_i64 = 0;
  c_orm_query_t *query = NULL;
  char *check_sql = NULL;
  char *set_buf = NULL;
  char *upd_sql = NULL;
  size_t check_cap;
  size_t set_cap = 0;
  size_t set_pos = 0;
  size_t upd_cap;
  size_t i;
  int has_row = 0;
  int bind_idx = 1;

  LOG_DEBUG("c_orm_update_optimistic: entry");
  if (!db || !meta || !version_column_name || !in_struct) {
    return C_ORM_ERROR_VALIDATION;
  }
  if (meta->is_view) {
    return C_ORM_ERROR_READ_ONLY;
  }
  if (!meta->name || !meta->columns || meta->num_columns == 0) {
    return C_ORM_ERROR_VALIDATION;
  }

  for (i = 0; i < meta->num_columns; ++i) {
    if (!pk_col && meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
    }
    if (strcmp(meta->columns[i].name, version_column_name) == 0) {
      ver_col = &meta->columns[i];
    }
  }

  if (!pk_col || !ver_col || ver_col->is_pk) {
    return C_ORM_ERROR_VALIDATION;
  }

  if (pk_col->type == C_ORM_TYPE_STRING) {
    const void *pk_ptr = (const char *)in_struct + pk_col->offset;
    if (*(const char *const *)pk_ptr == NULL) {
      return C_ORM_ERROR_VALIDATION;
    }
  } else if (pk_col->type != C_ORM_TYPE_INT32 &&
             pk_col->type != C_ORM_TYPE_INT64) {
    return C_ORM_ERROR_VALIDATION;
  }

  ver_ptr = (const char *)in_struct + ver_col->offset;
  if (ver_col->type == C_ORM_TYPE_INT32) {
    if (ver_col->is_nullable) {
      const int32_t *vp32 = *(const int32_t *const *)ver_ptr;
      if (!vp32) {
        return C_ORM_ERROR_VALIDATION;
      }
      expected_ver = (int64_t)(*vp32) - 1;
    } else {
      expected_ver = (int64_t)(*(const int32_t *)ver_ptr) - 1;
    }
  } else if (ver_col->type == C_ORM_TYPE_INT64) {
    is_ver_i64 = 1;
    if (ver_col->is_nullable) {
      const int64_t *vp64 = *(const int64_t *const *)ver_ptr;
      if (!vp64) {
        return C_ORM_ERROR_VALIDATION;
      }
      expected_ver = (*vp64) - 1;
    } else {
      expected_ver = (*(const int64_t *)ver_ptr) - 1;
    }
  } else {
    return C_ORM_ERROR_VALIDATION;
  }

  if (meta->hooks[C_ORM_HOOK_BEFORE_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  if (meta->hooks[C_ORM_HOOK_BEFORE_UPDATE]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_UPDATE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  check_cap =
      strlen(meta->name) + strlen(pk_col->name) + strlen(ver_col->name) + 64;
  rc = c_orm_system_malloc(check_cap, (void **)&check_sql);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_format_optimistic_check(db, meta->name, pk_col->name,
                                     ver_col->name, check_sql, check_cap);
  if (rc != C_ORM_OK) {
    goto opt_cleanup;
  }

  rc = c_orm_prepare_cached(db, check_sql, &query);
  c_orm_system_free(check_sql);
  check_sql = NULL;
  if (rc != C_ORM_OK) {
    query = NULL;
    return rc;
  }

  rc = bind_optimistic_where(db, query, pk_col, in_struct, 1, is_ver_i64,
                             expected_ver);
  if (rc != C_ORM_OK) {
    goto opt_cleanup_query;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto opt_cleanup_query;
  }

  rc = c_orm_finalize_cached(db, query);
  query = NULL;
  if (rc != C_ORM_OK) {
    return rc;
  }

  if (!has_row) {
    return C_ORM_ERROR_NOT_FOUND;
  }

  for (i = 0; i < meta->num_columns; ++i) {
    if (!meta->columns[i].is_pk) {
      set_cap += strlen(meta->columns[i].name) + 32;
    }
  }

  rc = c_orm_system_malloc(set_cap + 1, (void **)&set_buf);
  if (rc != C_ORM_OK) {
    return rc;
  }

  {
    size_t next_ph = 1U;
    int is_pg =
        (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0;
    int quote_id = (db->driver_name && (strcmp(db->driver_name, "db2") == 0 ||
                                        strcmp(db->driver_name, "odbc") == 0))
                       ? 1
                       : 0;

    for (i = 0; i < meta->num_columns; ++i) {
      if (!meta->columns[i].is_pk) {
        size_t col_len = strlen(meta->columns[i].name);
        if (set_pos > 0U) {
          memcpy(set_buf + set_pos, ", ", 2);
          set_pos += 2U;
        }
        if (quote_id) {
          set_buf[set_pos++] = '"';
        }
        memcpy(set_buf + set_pos, meta->columns[i].name, col_len);
        set_pos += col_len;
        if (quote_id) {
          set_buf[set_pos++] = '"';
        }
        if (is_pg) {
          char rev[24];
          size_t rlen = 0U;
          size_t v = next_ph++;
          memcpy(set_buf + set_pos, " = $", 4);
          set_pos += 4U;
          do {
            rev[rlen++] = (char)('0' + (v % 10U));
            v /= 10U;
          } while (v > 0U);
          while (rlen > 0U) {
            set_buf[set_pos++] = rev[--rlen];
          }
        } else {
          memcpy(set_buf + set_pos, " = ?", 4);
          set_pos += 4U;
          next_ph++;
        }
      }
    }
    set_buf[set_pos] = '\0';

    upd_cap = strlen(meta->name) + set_pos + strlen(pk_col->name) +
              strlen(ver_col->name) + 80;
    rc = c_orm_system_malloc(upd_cap, (void **)&upd_sql);
    if (rc != C_ORM_OK) {
      goto opt_cleanup;
    }

    rc = c_orm_format_optimistic_update(db, meta->name, set_buf, pk_col->name,
                                        ver_col->name, next_ph, upd_sql,
                                        upd_cap);
    if (rc != C_ORM_OK) {
      goto opt_cleanup;
    }
  }
  c_orm_system_free(set_buf);
  set_buf = NULL;

  rc = c_orm_prepare_cached(db, upd_sql, &query);
  c_orm_system_free(upd_sql);
  upd_sql = NULL;
  if (rc != C_ORM_OK) {
    query = NULL;
    return rc;
  }

  rc = c_orm_api_bind_row(db, query, meta, in_struct, 1, &bind_idx);
  if (rc != C_ORM_OK) {
    goto opt_cleanup_query;
  }

  rc = bind_optimistic_where(db, query, pk_col, in_struct, bind_idx, is_ver_i64,
                             expected_ver);
  if (rc != C_ORM_OK) {
    goto opt_cleanup_query;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto opt_cleanup_query;
  }

  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    return rc;
  }

  if (meta->hooks[C_ORM_HOOK_AFTER_UPDATE]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_UPDATE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  if (meta->hooks[C_ORM_HOOK_AFTER_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  LOG_DEBUG("c_orm_update_optimistic: exit");
  return C_ORM_OK;

opt_cleanup_query:
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
opt_cleanup:
  c_orm_system_free(check_sql);
  c_orm_system_free(set_buf);
  c_orm_system_free(upd_sql);
  return rc;
}

/**
 * @brief Save a record to the database via insert or update depending on PK.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Pointer to record structure.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_save(c_orm_db_t *db,
                                      const c_orm_table_meta_t *meta,
                                      const void *in_struct) {
  c_orm_error_t rc;
  size_t i;
  int is_pk_set = 0;

  LOG_DEBUG("c_orm_save: entry");
  if (!db || !meta || !in_struct) {
    LOG_DEBUG("c_orm_save: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_save: exit");
    return rc;
  }

  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_save: exit");
    return rc;
  }

  /* Step 98: Upsert based on PK presence. Check if PK is zero/null */
  for (i = 0; i < meta->num_columns; ++i) {
    if (meta->columns[i].is_pk) {
      const void *field_ptr = (const char *)in_struct + meta->columns[i].offset;
      if (meta->columns[i].type == C_ORM_TYPE_INT32) {
        int32_t val = *(const int32_t *)field_ptr;
        if (val != 0)
          is_pk_set = 1;
      } else if (meta->columns[i].type == C_ORM_TYPE_STRING) {
        const char *val = *(const char *const *)field_ptr;
        if (val && val[0] != '\0')
          is_pk_set = 1;
      } else {
        is_pk_set = 1; /* Fallback: assume it is set if not int/string */
      }
      break;
    }
  }

  LOG_DEBUG("c_orm_save: exit");
  if (is_pk_set) {
    return c_orm_update(db, meta, in_struct);
  }
  return c_orm_insert(db, meta, in_struct);
}

/**
 * @brief Executes a single-parameter cascade `DELETE`/`UPDATE` statement if the
 * table exists.
 *
 * @param db Database connection.
 * @param sql Parameterized cascade SQL statement.
 * @param pk_col Primary-key column metadata.
 * @param field_ptr Pointer to the parent PK field value.
 * @return C_ORM_OK on success (or non-OOM missing child table), or error code
 * on failure.
 */
static c_orm_error_t exec_cascade_sql(c_orm_db_t *db, const char *sql,
                                      const c_orm_column_meta_t *pk_col,
                                      const void *field_ptr) {
  c_orm_query_t *casc_query = NULL;
  int has_row = 0;
  c_orm_error_t rc = c_orm_prepare_cached(db, sql, &casc_query);
  if (rc != C_ORM_OK) {
    if (rc == C_ORM_ERROR_MEMORY) {
      return rc;
    }
    return C_ORM_OK;
  }
  if (pk_col->type == C_ORM_TYPE_INT32 || pk_col->type == C_ORM_TYPE_STRING ||
      pk_col->type == C_ORM_TYPE_INT64) {
    c_orm_error_t casc_rc =
        c_orm_api_bind_pk_scalar(db, casc_query, 1, pk_col, field_ptr);
    if (casc_rc != C_ORM_OK) {
      rc = c_orm_finalize_cached(db, casc_query);
      if (rc != C_ORM_OK) {
        return rc;
      }
      return casc_rc;
    }
  }
  {
    c_orm_error_t casc_rc = db->vtable->step(casc_query, &has_row);
    if (casc_rc != C_ORM_OK) {
      rc = c_orm_finalize_cached(db, casc_query);
      if (rc != C_ORM_OK) {
        return rc;
      }
      return casc_rc;
    }
  }
  return c_orm_finalize_cached(db, casc_query);
}
/**
 * @brief Delete a record from the database using a struct instance.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Pointer to the struct containing data to delete.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete(c_orm_db_t *db,
                                        const c_orm_table_meta_t *meta,
                                        const void *in_struct) {
  c_orm_error_t rc;

  c_orm_query_t *query;
  int has_row;
  int bind_idx = 1;
  size_t i;
  int is_pk_found = 0;

  LOG_DEBUG("c_orm_delete: entry");
  if (!db || !meta || !in_struct) {
    LOG_DEBUG("c_orm_delete: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_delete: exit");
    return rc;
  }
  if (!meta->query_delete_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_delete: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_delete: exit");
    return rc;
  }

  db->active_hook_meta = meta;
  if (meta->hooks[C_ORM_HOOK_BEFORE_DELETE]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_DELETE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_delete: exit");
      return rc;
    }
    if (meta->hooks[C_ORM_HOOK_BEFORE_DELETE] ==
        c_orm_soft_delete_before_hook) {
      if (meta->hooks[C_ORM_HOOK_AFTER_DELETE]) {
        return meta->hooks[C_ORM_HOOK_AFTER_DELETE]((void *)(size_t)in_struct,
                                                    db);
      }
      return C_ORM_OK;
    }
  }

  /* Handle cascade delete before deleting the parent to avoid FK constraints */
  for (i = 0; i < meta->num_relations; ++i) {
    const c_orm_relation_meta_t *rel = &meta->relations[i];
    if (!rel->target_meta)
      continue;
    if (rel->type == C_ORM_RELATION_ONE_TO_ONE ||
        rel->type == C_ORM_RELATION_ONE_TO_MANY ||
        rel->type == C_ORM_RELATION_BELONGS_TO) {
      if (rel->on_delete == C_ORM_CASCADE_DELETE ||
          rel->on_delete == C_ORM_CASCADE_SET_NULL) {
        char sql[512];
        const c_orm_column_meta_t *pk_col = NULL;
        size_t j;
        for (j = 0; j < meta->num_columns; ++j) {
          if (strcmp(meta->columns[j].name, rel->local_key) == 0) {
            pk_col = &meta->columns[j];
            break;
          }
        }
        if (pk_col) {
          const void *field_ptr = (const char *)in_struct + pk_col->offset;
          if (rel->on_delete == C_ORM_CASCADE_DELETE) {
            rc = C_ORM_SPRINTF(sql, sizeof(sql), "DELETE FROM %s WHERE %s = ?",
                               rel->target_meta->name, rel->foreign_key);
            if (rc != C_ORM_OK)
              return rc;
          } else {
            rc = C_ORM_SPRINTF(
                sql, sizeof(sql), "UPDATE %s SET %s = NULL WHERE %s = ?",
                rel->target_meta->name, rel->foreign_key, rel->foreign_key);
            if (rc != C_ORM_OK)
              return rc;
          }
          rc = exec_cascade_sql(db, sql, pk_col, field_ptr);
          if (rc != C_ORM_OK)
            return rc;
        }
      }
    } else if (rel->type == C_ORM_RELATION_MANY_TO_MANY) {
      char sql[512];
      const c_orm_column_meta_t *pk_col = NULL;
      size_t j;
      for (j = 0; j < meta->num_columns; ++j) {
        if (strcmp(meta->columns[j].name, rel->local_key) == 0) {
          pk_col = &meta->columns[j];
          break;
        }
      }
      if (pk_col) {
        const void *field_ptr = (const char *)in_struct + pk_col->offset;
        if (rel->on_delete == C_ORM_CASCADE_DELETE) {
          rc = C_ORM_SPRINTF(
              sql, sizeof(sql),
              "DELETE FROM %s WHERE %s IN (SELECT %s FROM %s WHERE %s = ?)",
              rel->target_meta->name, rel->foreign_key, rel->join_foreign_key,
              rel->join_table, rel->join_local_key);
          if (rc != C_ORM_OK)
            return rc;
          rc = exec_cascade_sql(db, sql, pk_col, field_ptr);
          if (rc != C_ORM_OK)
            return rc;
        }
        rc = C_ORM_SPRINTF(sql, sizeof(sql), "DELETE FROM %s WHERE %s = ?",
                           rel->join_table, rel->join_local_key);
        if (rc != C_ORM_OK)
          return rc;
        rc = exec_cascade_sql(db, sql, pk_col, field_ptr);
        if (rc != C_ORM_OK)
          return rc;
      }
    }
  }

  rc = c_orm_prepare_cached(db, meta->query_delete_by_pk, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_delete: exit");
    return rc;
  }

  /* Find PK to bind to WHERE clause */
  for (i = 0; i < meta->num_columns; ++i) {
    if (meta->columns[i].is_pk) {
      const void *field_ptr = (const char *)in_struct + meta->columns[i].offset;
      rc = c_orm_api_bind_pk_scalar(db, query, bind_idx, &meta->columns[i],
                                    field_ptr);
      if (rc != C_ORM_OK) {
        c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
        if (fin_rc != C_ORM_OK)
          return fin_rc;
        LOG_DEBUG("c_orm_delete: exit");
        return rc;
      }
      is_pk_found++;
      bind_idx++;
    }
  }

  if (!is_pk_found) {
    rc = c_orm_finalize_cached(db, query);
    if (rc != C_ORM_OK)
      return rc;
    LOG_DEBUG("c_orm_delete: exit");
    return C_ORM_ERROR_UNKNOWN;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK)
    return rc;

  if (meta->hooks[C_ORM_HOOK_AFTER_DELETE]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_DELETE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_delete: exit");
      return rc;
    }
  }
  {
    LOG_DEBUG("c_orm_delete: exit");
    return rc;
  }
}

/**
 * @brief Delete a record from the database by its primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key value to delete.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_by_id_int32(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, int32_t id_val) {
  c_orm_error_t rc;

  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_delete_by_id_int32: entry");
  if (!db || !meta) {
    LOG_DEBUG("c_orm_delete_by_id_int32: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_delete_by_id_int32: exit");
    return rc;
  }
  if (!meta->query_delete_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_delete_by_id_int32: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_delete_by_id_int32: exit");
    return rc;
  }

  /* Step 106: c_orm_delete_by_id_int32 lacks the struct pointer to trigger
     BEFORE_DELETE/AFTER_DELETE hooks safely. Users must rely on cascading
     constraints or manual fetches to trigger struct-level hooks prior to
     delete. */

  rc = c_orm_prepare_cached(db, meta->query_delete_by_pk, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_delete_by_id_int32: exit");
    return rc;
  }

  rc = db->vtable->bind_int32(query, 1, id_val);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_delete_by_id_int32: exit");
    return rc;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  LOG_DEBUG("c_orm_delete_by_id_int32: exit");
  return c_orm_finalize_cached(db, query);
}
/**
 * @brief Delete a record from the database by its string primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key string to delete.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_by_id_string(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, const char *id_val) {
  c_orm_error_t rc;
  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_delete_by_id_string: entry");
  if (!db || !meta || !id_val) {
    LOG_DEBUG("c_orm_delete_by_id_string: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_delete_by_id_string: exit");
    return rc;
  }
  if (!meta->query_delete_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_delete_by_id_string: exit");
    return rc;
  }

  rc = c_orm_prepare_cached(db, meta->query_delete_by_pk, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_delete_by_id_string: exit");
    return rc;
  }

  rc = db->vtable->bind_string(query, 1, id_val);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_delete_by_id_string: exit");
    return rc;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  LOG_DEBUG("c_orm_delete_by_id_string: exit");
  return c_orm_finalize_cached(db, query);
}
/**
 * @brief Partially update an object in the database.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param obj Object containing updated values and ID.
 * @param fields Array of column names to update.
 * @param num_fields Number of columns in fields array.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_update_partial(c_orm_db_t *db,
                                                const c_orm_table_meta_t *meta,
                                                const void *obj,
                                                const char **fields,
                                                size_t num_fields) {
  c_orm_error_t rc;
  c_orm_query_t *query;
  int has_row;
  size_t i, j;
  int bind_idx = 1;
  int is_pg;
  const c_orm_column_meta_t *pk_col = NULL;
  c_orm_string_builder_t *sb;

  LOG_DEBUG("c_orm_update_partial: entry");
  if (!db || !meta || !obj || !fields || num_fields == 0) {
    return C_ORM_ERROR_MEMORY;
  }
  is_pg = (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0;
  if ((rc = c_orm_string_builder_init(&sb)) != C_ORM_OK)
    return rc;
  rc = c_orm_string_builder_append(sb, "UPDATE ");
  if (rc != C_ORM_OK) {
    goto partial_sb_err;
  }
  rc = c_orm_string_builder_append(sb, meta->name);
  if (rc != C_ORM_OK) {
    goto partial_sb_err;
  }
  rc = c_orm_string_builder_append(sb, " SET ");
  if (rc != C_ORM_OK) {
    goto partial_sb_err;
  }

  for (i = 0; i < num_fields; i++) {
    if (i > 0) {
      rc = c_orm_string_builder_append(sb, ", ");
      if (rc != C_ORM_OK) {
        goto partial_sb_err;
      }
    }
    rc = c_orm_string_builder_append(sb, fields[i]);
    if (rc != C_ORM_OK) {
      goto partial_sb_err;
    }
    rc = c_orm_string_builder_append(sb, " = ");
    if (rc != C_ORM_OK) {
      goto partial_sb_err;
    }
    rc = c_orm_append_placeholder(sb, is_pg, i + 1);
    if (rc != C_ORM_OK) {
      goto partial_sb_err;
    }
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
      break;
    }
  }

  if (!pk_col) {
    rc = C_ORM_ERROR_UNKNOWN;
    goto partial_sb_err;
  }

  rc = c_orm_string_builder_append(sb, " WHERE ");
  if (rc != C_ORM_OK) {
    goto partial_sb_err;
  }
  rc = c_orm_string_builder_append(sb, pk_col->name);
  if (rc != C_ORM_OK) {
    goto partial_sb_err;
  }
  rc = c_orm_string_builder_append(sb, " = ");
  if (rc != C_ORM_OK) {
    goto partial_sb_err;
  }
  rc = c_orm_append_placeholder(sb, is_pg, num_fields + 1);
  if (rc != C_ORM_OK) {
    goto partial_sb_err;
  }

  {
    const char *sql_str;
    if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
      goto partial_sb_err;
    }
    rc = c_orm_prepare_cached(db, sql_str, &query);
    if (rc != C_ORM_OK) {
      goto partial_sb_err;
    }
  }
  c_orm_string_builder_free(sb);

  /* Bind SET fields across all c_orm_type_t types */
  for (i = 0; i < num_fields; i++) {
    for (j = 0; j < meta->num_columns; j++) {
      if (strcmp(meta->columns[j].name, fields[i]) == 0) {
        rc = c_orm_api_bind_single_col(db, query, &meta->columns[j], obj,
                                       &bind_idx);
        if (rc != C_ORM_OK) {
          goto partial_q_err;
        }
        break;
      }
    }
  }

  /* Bind PK (INT32, INT64, or STRING) */
  if (pk_col->type == C_ORM_TYPE_INT32 || pk_col->type == C_ORM_TYPE_INT64 ||
      pk_col->type == C_ORM_TYPE_STRING) {
    rc = c_orm_api_bind_single_col(db, query, pk_col, obj, &bind_idx);
    if (rc != C_ORM_OK) {
      goto partial_q_err;
    }
  } else {
    rc = C_ORM_ERROR_UNKNOWN;
    goto partial_q_err;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto partial_q_err;
  }
  LOG_DEBUG("c_orm_update_partial: exit");
  return c_orm_finalize_cached(db, query);

partial_q_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  return rc;
}

partial_sb_err:
  c_orm_string_builder_free(sb);
  return rc;
}

/**
 * @brief Delete all objects from a table.
 * @param db Database handle.
 * @param meta Table metadata.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_all(c_orm_db_t *db,
                                            const c_orm_table_meta_t *meta) {
  c_orm_error_t rc;

  char sql[256];
  LOG_DEBUG("c_orm_delete_all: entry");
  if (!db || !meta) {
    LOG_DEBUG("c_orm_delete_all: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_delete_all: exit");
    return rc;
  }
  rc = C_ORM_SPRINTF(sql, sizeof(sql), "DELETE FROM %s", meta->name);
  if (rc != C_ORM_OK)
    return rc;
  {
    rc = c_orm_execute_raw(db, sql);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_delete_all: exit");
    return rc;
  }
}
