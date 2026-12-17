/**
 * @file c_orm_api_batch.c
 * @brief Chunked multi-row batch insert, upsert, batch update, and batch delete
 * operations.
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
 * @brief Rolls back an active transaction while preserving a primary error.
 *
 * @param db Database connection.
 * @param primary_rc Primary error code to preserve if non-OK.
 * @return primary_rc if non-OK, otherwise the rollback error code.
 */
/**
 * @brief Rolls back the active transaction while preserving the primary error.
 * @param db Database connection handle.
 * @param primary_rc Primary error code that triggered the rollback.
 * @return The original `primary_rc` error code if non-OK, else rollback status.
 */
static c_orm_error_t rollback_preserve_error(c_orm_db_t *db,
                                             c_orm_error_t primary_rc) {
  c_orm_error_t rb_rc = c_orm_transaction_rollback(db);
  return (c_orm_error_t)((primary_rc != C_ORM_OK) * (int)primary_rc +
                         (primary_rc == C_ORM_OK) * (int)rb_rc);
}

/**
 * @brief Appends a table identifier quoted for Db2/ODBC or unquoted otherwise.
 * @param sb Target string builder.
 * @param db Database connection handle.
 * @param name Table name (optionally schema-qualified).
 * @return C_ORM_OK on success, or builder error code.
 */
c_orm_error_t c_orm_append_dialect_table(c_orm_string_builder_t *sb,
                                         const c_orm_db_t *db,
                                         const char *name) {
  if (db->driver_name && (strcmp(db->driver_name, "db2") == 0 ||
                          strcmp(db->driver_name, "odbc") == 0)) {
    return c_orm_quote_qualified_identifier(sb, name, '"');
  }
  return c_orm_string_builder_append(sb, name);
}

/**
 * @brief Appends a column identifier quoted for Db2/ODBC or unquoted otherwise.
 * @param sb Target string builder.
 * @param db Database connection handle.
 * @param name Column name.
 * @return C_ORM_OK on success, or builder error code.
 */
c_orm_error_t c_orm_append_dialect_col(c_orm_string_builder_t *sb,
                                       const c_orm_db_t *db, const char *name) {
  if (db->driver_name && (strcmp(db->driver_name, "db2") == 0 ||
                          strcmp(db->driver_name, "odbc") == 0)) {
    return c_orm_quote_identifier(sb, name, '"');
  }
  return c_orm_string_builder_append(sb, name);
}

/**
 * @brief Appends a single ` WHEN <ph> THEN <ph>` fragment for batch CASE
 * updates using `$N` on PostgreSQL or `?` elsewhere.
 * @param sb Target string builder.
 * @param db Database connection handle.
 * @param io_ph_idx In/out 1-based placeholder counter (incremented by 2).
 * @return C_ORM_OK on success, or builder error code.
 */
static c_orm_error_t c_orm_append_dialect_when_then(c_orm_string_builder_t *sb,
                                                    const c_orm_db_t *db,
                                                    size_t *io_ph_idx) {
  char buf[64];
  char rev[24];
  size_t pos = 0;
  size_t rlen;
  size_t v;

  if (!db->driver_name || strcmp(db->driver_name, "postgres") != 0) {
    (*io_ph_idx) += 2U;
    return c_orm_string_builder_append(sb, " WHEN ? THEN ?");
  }

  memcpy(buf, " WHEN $", 7);
  pos = 7U;
  v = (*io_ph_idx)++;
  rlen = 0U;
  do {
    rev[rlen++] = (char)('0' + (v % 10U));
    v /= 10U;
  } while (v > 0U);
  while (rlen > 0U) {
    buf[pos++] = rev[--rlen];
  }

  memcpy(buf + pos, " THEN $", 7);
  pos += 7U;
  v = (*io_ph_idx)++;
  rlen = 0U;
  do {
    rev[rlen++] = (char)('0' + (v % 10U));
    v /= 10U;
  } while (v > 0U);
  while (rlen > 0U) {
    buf[pos++] = rev[--rlen];
  }
  buf[pos] = '\0';
  return c_orm_string_builder_append(sb, buf);
}

/**
 * @brief Insert an array of records into the database in bulk with advanced
 * options.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_array Pointer to an array of structs containing data to insert.
 * @param num_items The total number of structs in the array.
 * @param chunk_size The number of structs to process per SQL query. 0 to
 * auto-calculate.
 * @param conflict_policy Conflict resolution policy (e.g. UPSERT).
 * @param progress_cb Callback for progress reporting. Can be NULL.
 * @param progress_ctx Context passed to progress callback.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_insert_batch_ext(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, const void *in_array,
    size_t num_items, size_t chunk_size, c_orm_on_conflict_t conflict_policy,
    c_orm_batch_progress_cb progress_cb, void *progress_ctx) {
  c_orm_error_t rc;
  c_orm_error_t fin_rc;

  size_t i, j, k;
  size_t actual_chunk;

  LOG_DEBUG("c_orm_insert_batch_ext: entry");
  if (!db || !meta || !in_array) {
    LOG_DEBUG("c_orm_insert_batch_ext: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_insert_batch_ext: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_insert_batch_ext: exit");
    return rc;
  }
  if (num_items == 0) {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_insert_batch_ext: exit");
    return rc;
  }

  if (chunk_size == 0) {
    chunk_size = 30000 / (meta->num_columns > 0 ? meta->num_columns : 1);
    if (chunk_size > 1000)
      chunk_size = 1000;
  }

  rc = c_orm_transaction_begin(db);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_insert_batch_ext: exit");
    return rc;
  }

  for (i = 0; i < num_items; i += actual_chunk) {
    c_orm_query_t *query;
    c_orm_string_builder_t *sb;
    const char *sql_str;
    int has_row;
    int bind_idx = 1;

    actual_chunk = chunk_size;
    if (i + actual_chunk > num_items) {
      actual_chunk = num_items - i;
    }

    rc = c_orm_string_builder_init(&sb);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_insert_batch_ext: OOM");
      LOG_DEBUG("c_orm_insert_batch_ext: exit");
      return rollback_preserve_error(db, rc);
    }

    if (conflict_policy != C_ORM_ON_CONFLICT_FAIL && db->driver_name &&
        (strcmp(db->driver_name, "db2") == 0 ||
         strcmp(db->driver_name, "odbc") == 0)) {
      size_t pk_count = 0;
      size_t non_pk_count = 0;
      size_t p_idx = 0;

      for (j = 0; j < meta->num_columns; j++) {
        if (meta->columns[j].is_pk) {
          pk_count++;
        } else {
          non_pk_count++;
        }
      }
      if (pk_count == 0) {
        rc = C_ORM_ERROR_VALIDATION;
        goto insert_batch_sb_err;
      }

      if ((rc = c_orm_string_builder_append(sb, "MERGE INTO ")) != C_ORM_OK ||
          (rc = c_orm_quote_qualified_identifier(sb, meta->name, '"')) !=
              C_ORM_OK ||
          (rc = c_orm_string_builder_append(sb, " AS t USING (VALUES ")) !=
              C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      for (j = 0; j < actual_chunk; j++) {
        if (j > 0 && (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
        if ((rc = c_orm_string_builder_append(sb, "(")) != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
        for (k = 0; k < meta->num_columns; k++) {
          if (k > 0 &&
              (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
            goto insert_batch_sb_err;
          }
          if ((rc = c_orm_string_builder_append(sb, "?")) != C_ORM_OK) {
            goto insert_batch_sb_err;
          }
        }
        if ((rc = c_orm_string_builder_append(sb, ")")) != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
      }
      if ((rc = c_orm_string_builder_append(sb, ") AS s (")) != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      for (j = 0; j < meta->num_columns; j++) {
        if (j > 0 && (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
        if ((rc = c_orm_quote_identifier(sb, meta->columns[j].name, '"')) !=
            C_ORM_OK) {
          goto insert_batch_sb_err;
        }
      }
      if ((rc = c_orm_string_builder_append(sb, ") ON (")) != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      p_idx = 0;
      for (j = 0; j < meta->num_columns; j++) {
        if (meta->columns[j].is_pk) {
          if (p_idx > 0 &&
              (rc = c_orm_string_builder_append(sb, " AND ")) != C_ORM_OK) {
            goto insert_batch_sb_err;
          }
          if ((rc = c_orm_string_builder_append(sb, "t.")) != C_ORM_OK ||
              (rc = c_orm_quote_identifier(sb, meta->columns[j].name, '"')) !=
                  C_ORM_OK ||
              (rc = c_orm_string_builder_append(sb, " = s.")) != C_ORM_OK ||
              (rc = c_orm_quote_identifier(sb, meta->columns[j].name, '"')) !=
                  C_ORM_OK) {
            goto insert_batch_sb_err;
          }
          p_idx++;
        }
      }
      if ((rc = c_orm_string_builder_append(sb, ")")) != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      if (conflict_policy == C_ORM_ON_CONFLICT_DO_UPDATE && non_pk_count > 0) {
        if ((rc = c_orm_string_builder_append(
                 sb, " WHEN MATCHED THEN UPDATE SET ")) != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
        p_idx = 0;
        for (j = 0; j < meta->num_columns; j++) {
          if (!meta->columns[j].is_pk) {
            if (p_idx > 0 &&
                (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
              goto insert_batch_sb_err;
            }
            if ((rc = c_orm_string_builder_append(sb, "t.")) != C_ORM_OK ||
                (rc = c_orm_quote_identifier(sb, meta->columns[j].name, '"')) !=
                    C_ORM_OK ||
                (rc = c_orm_string_builder_append(sb, " = s.")) != C_ORM_OK ||
                (rc = c_orm_quote_identifier(sb, meta->columns[j].name, '"')) !=
                    C_ORM_OK) {
              goto insert_batch_sb_err;
            }
            p_idx++;
          }
        }
      }
      if ((rc = c_orm_string_builder_append(
               sb, " WHEN NOT MATCHED THEN INSERT (")) != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      for (j = 0; j < meta->num_columns; j++) {
        if (j > 0 && (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
        if ((rc = c_orm_quote_identifier(sb, meta->columns[j].name, '"')) !=
            C_ORM_OK) {
          goto insert_batch_sb_err;
        }
      }
      if ((rc = c_orm_string_builder_append(sb, ") VALUES (")) != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      for (j = 0; j < meta->num_columns; j++) {
        if (j > 0 && (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
        if ((rc = c_orm_string_builder_append(sb, "s.")) != C_ORM_OK ||
            (rc = c_orm_quote_identifier(sb, meta->columns[j].name, '"')) !=
                C_ORM_OK) {
          goto insert_batch_sb_err;
        }
      }
      if ((rc = c_orm_string_builder_append(sb, ")")) != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
    } else {
      int is_mysql = (db->driver_name && strcmp(db->driver_name, "mysql") == 0);
      int is_pg = (db->driver_name && strcmp(db->driver_name, "postgres") == 0);
      size_t ph_idx = 1;

      rc = c_orm_string_builder_append(
          sb, (is_mysql && conflict_policy == C_ORM_ON_CONFLICT_DO_NOTHING)
                  ? "INSERT IGNORE INTO "
                  : "INSERT INTO ");
      if (rc != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      rc = c_orm_append_dialect_table(sb, db, meta->name);
      if (rc != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      rc = c_orm_string_builder_append(sb, " (");
      if (rc != C_ORM_OK) {
        goto insert_batch_sb_err;
      }
      for (j = 0; j < meta->num_columns; j++) {
        if (j > 0) {
          rc = c_orm_string_builder_append(sb, ", ");
          if (rc != C_ORM_OK) {
            goto insert_batch_sb_err;
          }
        }
        rc = c_orm_append_dialect_col(sb, db, meta->columns[j].name);
        if (rc != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
      }
      rc = c_orm_string_builder_append(sb, ") VALUES ");
      if (rc != C_ORM_OK) {
        goto insert_batch_sb_err;
      }

      for (j = 0; j < actual_chunk; j++) {
        if (j > 0) {
          rc = c_orm_string_builder_append(sb, ", ");
          if (rc != C_ORM_OK) {
            goto insert_batch_sb_err;
          }
        }
        rc = c_orm_string_builder_append(sb, "(");
        if (rc != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
        for (k = 0; k < meta->num_columns; k++) {
          if (k > 0) {
            rc = c_orm_string_builder_append(sb, ", ");
            if (rc != C_ORM_OK) {
              goto insert_batch_sb_err;
            }
          }
          rc = c_orm_append_placeholder(sb, is_pg, ph_idx++);
          if (rc != C_ORM_OK) {
            goto insert_batch_sb_err;
          }
        }
        rc = c_orm_string_builder_append(sb, ")");
        if (rc != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
      }

      if (conflict_policy == C_ORM_ON_CONFLICT_DO_NOTHING && !is_mysql) {
        rc = c_orm_string_builder_append(sb, " ON CONFLICT DO NOTHING");
        if (rc != C_ORM_OK) {
          goto insert_batch_sb_err;
        }
      } else if (conflict_policy == C_ORM_ON_CONFLICT_DO_UPDATE) {
        size_t p_idx = 0;
        size_t non_pk = 0;
        if (is_mysql) {
          if ((rc = c_orm_string_builder_append(
                   sb, " ON DUPLICATE KEY UPDATE ")) != C_ORM_OK) {
            goto insert_batch_sb_err;
          }
          for (j = 0; j < meta->num_columns; j++) {
            if (!meta->columns[j].is_pk) {
              if (p_idx > 0 &&
                  (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
                goto insert_batch_sb_err;
              }
              if ((rc = c_orm_string_builder_append(
                       sb, meta->columns[j].name)) != C_ORM_OK ||
                  (rc = c_orm_string_builder_append(sb, " = VALUES(")) !=
                      C_ORM_OK ||
                  (rc = c_orm_string_builder_append(
                       sb, meta->columns[j].name)) != C_ORM_OK ||
                  (rc = c_orm_string_builder_append(sb, ")")) != C_ORM_OK) {
                goto insert_batch_sb_err;
              }
              p_idx++;
            }
          }
        } else {
          if ((rc = c_orm_string_builder_append(sb, " ON CONFLICT (")) !=
              C_ORM_OK) {
            goto insert_batch_sb_err;
          }
          for (j = 0; j < meta->num_columns; j++) {
            if (meta->columns[j].is_pk) {
              if (p_idx > 0 &&
                  (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
                goto insert_batch_sb_err;
              }
              if ((rc = c_orm_string_builder_append(
                       sb, meta->columns[j].name)) != C_ORM_OK) {
                goto insert_batch_sb_err;
              }
              p_idx++;
            } else {
              non_pk++;
            }
          }
          if (non_pk == 0) {
            rc = c_orm_string_builder_append(sb, ") DO NOTHING");
            if (rc != C_ORM_OK) {
              goto insert_batch_sb_err;
            }
          } else {
            if ((rc = c_orm_string_builder_append(sb, ") DO UPDATE SET ")) !=
                C_ORM_OK) {
              goto insert_batch_sb_err;
            }
            p_idx = 0;
            for (j = 0; j < meta->num_columns; j++) {
              if (!meta->columns[j].is_pk) {
                if (p_idx > 0 &&
                    (rc = c_orm_string_builder_append(sb, ", ")) != C_ORM_OK) {
                  goto insert_batch_sb_err;
                }
                if ((rc = c_orm_string_builder_append(
                         sb, meta->columns[j].name)) != C_ORM_OK ||
                    (rc = c_orm_string_builder_append(sb, " = EXCLUDED.")) !=
                        C_ORM_OK ||
                    (rc = c_orm_string_builder_append(
                         sb, meta->columns[j].name)) != C_ORM_OK) {
                  goto insert_batch_sb_err;
                }
                p_idx++;
              }
            }
          }
        }
      }
    }

    if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
      goto insert_batch_sb_err;
    }

    rc = db->vtable->prepare(db, sql_str, &query);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_insert_batch_ext: exit");
      goto insert_batch_sb_err;
    }
    c_orm_string_builder_free(sb);

    for (j = 0; j < actual_chunk; j++) {
      const void *current_struct =
          (const char *)in_array + ((i + j) * meta->struct_size);

      db->active_hook_meta = meta;
      if (meta->hooks[C_ORM_HOOK_BEFORE_SAVE]) {
        rc = meta->hooks[C_ORM_HOOK_BEFORE_SAVE]((void *)(size_t)current_struct,
                                                 db);
        if (rc != C_ORM_OK) {
          goto insert_batch_err;
        }
      }
      if (meta->hooks[C_ORM_HOOK_BEFORE_INSERT]) {
        rc = meta->hooks[C_ORM_HOOK_BEFORE_INSERT](
            (void *)(size_t)current_struct, db);
        if (rc != C_ORM_OK) {
          goto insert_batch_err;
        }
      }

      rc = c_orm_api_bind_row(db, query, meta, current_struct, 0, &bind_idx);
      if (rc != C_ORM_OK) {
        goto insert_batch_err;
      }
    }

    rc = db->vtable->step(query, &has_row);
    if (rc != C_ORM_OK) {
      goto insert_batch_err;
    }
    fin_rc = db->vtable->finalize(query);
    if (fin_rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_insert_batch_ext: exit");
      return rollback_preserve_error(db, fin_rc);
    }

    for (j = 0; j < actual_chunk; j++) {
      const void *current_struct =
          (const char *)in_array + ((i + j) * meta->struct_size);
      if (meta->hooks[C_ORM_HOOK_AFTER_INSERT]) {
        rc = meta->hooks[C_ORM_HOOK_AFTER_INSERT](
            (void *)(size_t)current_struct, db);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_insert_batch_ext: exit");
          return rollback_preserve_error(db, rc);
        }
      }
      if (meta->hooks[C_ORM_HOOK_AFTER_SAVE]) {
        rc = meta->hooks[C_ORM_HOOK_AFTER_SAVE]((void *)(size_t)current_struct,
                                                db);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_insert_batch_ext: exit");
          return rollback_preserve_error(db, rc);
        }
      }
    }

    if (progress_cb) {
      rc = progress_cb(i + actual_chunk, num_items, progress_ctx);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_insert_batch_ext: aborted by progress_cb");
        return rollback_preserve_error(db, rc);
      }
    }
    continue;

  insert_batch_sb_err:
    c_orm_string_builder_free(sb);
    return rollback_preserve_error(db, rc);

  insert_batch_err: {
    fin_rc = db->vtable->finalize(query);
    if (fin_rc != C_ORM_OK) {
      return rollback_preserve_error(db, fin_rc);
    }
    LOG_DEBUG("c_orm_insert_batch_ext: exit");
    return rollback_preserve_error(db, rc);
  }
  }

  rc = c_orm_transaction_commit(db);
  if (rc != C_ORM_OK)
    return rollback_preserve_error(db, rc);

  {
    LOG_DEBUG("c_orm_insert_batch_ext: exit");
    return rc;
  }
}

/**
 * @brief Insert an array of records into the database in bulk.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_array Pointer to an array of structs containing data to insert.
 * @param num_items The total number of structs in the array.
 * @param chunk_size The number of structs to process per SQL query. 0 to
 * auto-calculate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_insert_batch(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_array,
                                              size_t num_items,
                                              size_t chunk_size) {
  c_orm_error_t rc;

  {
    LOG_DEBUG("c_orm_insert_batch: entry");
    rc = c_orm_insert_batch_ext(db, meta, in_array, num_items, chunk_size,
                                C_ORM_ON_CONFLICT_FAIL, NULL, NULL);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_insert_batch: exit");
    return rc;
  }
}

C_ORM_EXPORT c_orm_error_t c_orm_upsert_batch(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_array,
                                              size_t num_items,
                                              size_t chunk_size) {
  if (!db || !meta || (!in_array && num_items > 0)) {
    return C_ORM_ERROR_VALIDATION;
  }
  if (db->driver_name && strcmp(db->driver_name, "memory") == 0) {
    size_t idx;
    c_orm_error_t rc;
    if (num_items == 0) {
      return C_ORM_OK;
    }
    rc = c_orm_transaction_begin(db);
    if (rc != C_ORM_OK) {
      return rc;
    }
    for (idx = 0; idx < num_items; ++idx) {
      rc = c_orm_upsert(db, meta,
                        (const char *)in_array + (idx * meta->struct_size));
      if (rc != C_ORM_OK) {
        return rollback_preserve_error(db, rc);
      }
    }
    rc = c_orm_transaction_commit(db);
    if (rc != C_ORM_OK) {
      return rollback_preserve_error(db, rc);
    }
    return C_ORM_OK;
  }
  return c_orm_insert_batch_ext(db, meta, in_array, num_items, chunk_size,
                                C_ORM_ON_CONFLICT_DO_UPDATE, NULL, NULL);
}

/**
 * @brief Branch-free upsert builder dialect/flag configuration and compilation
 * for non-NULL `ib`.
 * @param ib Initialized insert builder.
 * @param dialect Target SQL dialect.
 * @param out_sql Output pointer receiving compiled SQL string.
 * @return C_ORM_OK on success, or builder error code.
 */
static c_orm_error_t api_setup_and_compile_upsert_ib(c_orm_insert_builder_t *ib,
                                                     c_orm_dialect_t dialect,
                                                     char **out_sql) {
  c_orm_error_t rc1 = c_orm_insert_builder_set_dialect_kind(ib, dialect);
  c_orm_error_t rc2 = c_orm_insert_builder_set_upsert(ib, 1);
  c_orm_error_t rc3 = c_orm_insert_builder_compile(ib, out_sql);
  c_orm_error_t s_rc = (c_orm_error_t)((rc1 != C_ORM_OK) * (int)rc1 +
                                       (rc1 == C_ORM_OK) * (int)rc2);
  return (c_orm_error_t)((s_rc != C_ORM_OK) * (int)s_rc +
                         (s_rc == C_ORM_OK) * (int)rc3);
}

C_ORM_EXPORT c_orm_error_t c_orm_upsert(c_orm_db_t *db,
                                        const c_orm_table_meta_t *meta,
                                        const void *in_struct) {
  c_orm_insert_builder_t *ib = NULL;
  char *sql = NULL;
  c_orm_query_t *query = NULL;
  c_orm_dialect_t dialect = C_ORM_DIALECT_SQLITE;
  c_orm_error_t rc;
  c_orm_error_t fin_rc;
  int bind_idx = 1;
  int has_row = 0;

  if (!db || !meta || !in_struct) {
    return C_ORM_ERROR_VALIDATION;
  }
  if (meta->is_view) {
    return C_ORM_ERROR_READ_ONLY;
  }
  if (db->driver_name && strcmp(db->driver_name, "memory") == 0) {
    rc = c_orm_insert(db, meta, in_struct);
    if (rc != C_ORM_OK) {
      if (rc == C_ORM_ERROR_CONSTRAINT || rc == C_ORM_ERROR_SQL ||
          rc == C_ORM_ERROR_UNKNOWN) {
        return c_orm_update(db, meta, in_struct);
      }
      return rc;
    }
    return C_ORM_OK;
  }

  if (db->driver_name) {
    if (strcmp(db->driver_name, "db2") == 0) {
      dialect = C_ORM_DIALECT_DB2;
    } else if (strcmp(db->driver_name, "odbc") == 0) {
      dialect = C_ORM_DIALECT_ODBC;
    } else if (strcmp(db->driver_name, "postgres") == 0) {
      dialect = C_ORM_DIALECT_POSTGRES;
    } else if (strcmp(db->driver_name, "mysql") == 0) {
      dialect = C_ORM_DIALECT_MYSQL;
    }
  }

  db->active_hook_meta = meta;
  if (meta->hooks[C_ORM_HOOK_BEFORE_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  rc = c_orm_insert_builder_init(meta, &ib);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = api_setup_and_compile_upsert_ib(ib, dialect, &sql);
  c_orm_insert_builder_free(ib);
  ib = NULL;
  if (rc != C_ORM_OK) {
    return rc;
  }

  rc = c_orm_prepare_cached(db, sql, &query);
  c_orm_system_free(sql);
  sql = NULL;
  if (rc != C_ORM_OK) {
    return rc;
  }

  rc = c_orm_api_bind_row(db, query, meta, in_struct, 0, &bind_idx);
  if (rc != C_ORM_OK) {
    goto upsert_cleanup_query;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto upsert_cleanup_query;
  }
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }

  db->active_hook_meta = meta;
  if (meta->hooks[C_ORM_HOOK_AFTER_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  return C_ORM_OK;

upsert_cleanup_query:
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  return rc;
}
/**
 * @brief Delete records matching the PKs in the given array in bulk.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_array Pointer to an array of structs containing PKs to delete.
 * @param num_items The total number of structs in the array.
 * @param chunk_size The number of structs to process per SQL query. 0 to
 * auto-calculate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_batch(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_array,
                                              size_t num_items,
                                              size_t chunk_size) {
  c_orm_error_t rc;
  c_orm_error_t fin_rc;

  size_t i, j;
  size_t actual_chunk;
  const c_orm_column_meta_t *pk_col = NULL;

  LOG_DEBUG("c_orm_delete_batch: entry");
  if (!db || !meta || !in_array) {
    LOG_DEBUG("c_orm_delete_batch: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_delete_batch: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_delete_batch: exit");
    return rc;
  }
  if (num_items == 0) {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_delete_batch: exit");
    return rc;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
      break;
    }
  }

  if (!pk_col) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_delete_batch: exit");
    return rc;
  }

  if (chunk_size == 0) {
    chunk_size = 1000;
  }

  rc = c_orm_transaction_begin(db);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_delete_batch: exit");
    return rc;
  }

  for (i = 0; i < num_items; i += actual_chunk) {
    c_orm_query_t *query;
    c_orm_string_builder_t *sb;
    const char *sql_str;
    int has_row;

    actual_chunk = chunk_size;
    if (i + actual_chunk > num_items) {
      actual_chunk = num_items - i;
    }

    rc = c_orm_string_builder_init(&sb);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_delete_batch: OOM");
      LOG_DEBUG("c_orm_delete_batch: exit");
      return rollback_preserve_error(db, rc);
    }

    rc = c_orm_string_builder_append(sb, "DELETE FROM ");
    if (rc != C_ORM_OK) {
      goto delete_batch_sb_err;
    }
    rc = c_orm_append_dialect_table(sb, db, meta->name);
    if (rc != C_ORM_OK) {
      goto delete_batch_sb_err;
    }
    rc = c_orm_string_builder_append(sb, " WHERE ");
    if (rc != C_ORM_OK) {
      goto delete_batch_sb_err;
    }
    rc = c_orm_append_dialect_col(sb, db, pk_col->name);
    if (rc != C_ORM_OK) {
      goto delete_batch_sb_err;
    }
    rc = c_orm_string_builder_append(sb, " IN (");
    if (rc != C_ORM_OK) {
      goto delete_batch_sb_err;
    }

    for (j = 0; j < actual_chunk; j++) {
      if (j > 0) {
        rc = c_orm_string_builder_append(sb, ", ");
        if (rc != C_ORM_OK) {
          goto delete_batch_sb_err;
        }
      }
      rc = c_orm_append_placeholder(
          sb,
          (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0,
          j + 1U);
      if (rc != C_ORM_OK) {
        goto delete_batch_sb_err;
      }
    }
    rc = c_orm_string_builder_append(sb, ")");
    if (rc != C_ORM_OK) {
      goto delete_batch_sb_err;
    }

    if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
      goto delete_batch_sb_err;
    }

    rc = db->vtable->prepare(db, sql_str, &query);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_delete_batch: exit");
      goto delete_batch_sb_err;
    }
    c_orm_string_builder_free(sb);

    for (j = 0; j < actual_chunk; j++) {
      const void *current_struct =
          (const char *)in_array + ((i + j) * meta->struct_size);
      const void *field_ptr = (const char *)current_struct + pk_col->offset;
      int bind_idx = (int)(j + 1);

      if (meta->hooks[C_ORM_HOOK_BEFORE_DELETE]) {
        rc = meta->hooks[C_ORM_HOOK_BEFORE_DELETE](
            (void *)(size_t)current_struct, db);
        if (rc != C_ORM_OK) {
          goto delete_batch_err;
        }
      }

      rc = c_orm_api_bind_pk_scalar(db, query, bind_idx, pk_col, field_ptr);
      if (rc != C_ORM_OK) {
        goto delete_batch_err;
      }
    }

    rc = db->vtable->step(query, &has_row);
    if (rc != C_ORM_OK) {
      goto delete_batch_err;
    }
    fin_rc = db->vtable->finalize(query);
    if (fin_rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_delete_batch: exit");
      return rollback_preserve_error(db, fin_rc);
    }

    for (j = 0; j < actual_chunk; j++) {
      const void *current_struct =
          (const char *)in_array + ((i + j) * meta->struct_size);
      if (meta->hooks[C_ORM_HOOK_AFTER_DELETE]) {
        rc = meta->hooks[C_ORM_HOOK_AFTER_DELETE](
            (void *)(size_t)current_struct, db);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_delete_batch: exit");
          return rollback_preserve_error(db, rc);
        }
      }
    }
    continue;

  delete_batch_sb_err:
    c_orm_string_builder_free(sb);
    return rollback_preserve_error(db, rc);

  delete_batch_err: {
    fin_rc = db->vtable->finalize(query);
    if (fin_rc != C_ORM_OK) {
      return rollback_preserve_error(db, fin_rc);
    }
    LOG_DEBUG("c_orm_delete_batch: exit");
    return rollback_preserve_error(db, rc);
  }
  }

  rc = c_orm_transaction_commit(db);
  if (rc != C_ORM_OK)
    return rollback_preserve_error(db, rc);

  {
    LOG_DEBUG("c_orm_delete_batch: exit");
    return rc;
  }
}

/**
 * @brief Update an array of records in the database in bulk.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_array Pointer to an array of structs containing data to update.
 * @param num_items The total number of structs in the array.
 * @param chunk_size The number of structs to process per SQL query. 0 to
 * auto-calculate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_update_batch(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_array,
                                              size_t num_items,
                                              size_t chunk_size) {
  c_orm_error_t rc;
  c_orm_error_t fin_rc;

  size_t i, j, k;
  size_t actual_chunk;
  const c_orm_column_meta_t *pk_col = NULL;

  LOG_DEBUG("c_orm_update_batch: entry");
  if (!db || !meta || !in_array) {
    LOG_DEBUG("c_orm_update_batch: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_update_batch: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_update_batch: exit");
    return rc;
  }
  if (num_items == 0) {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_update_batch: exit");
    return rc;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
      break;
    }
  }

  if (!pk_col) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_update_batch: exit");
    return rc;
  }

  /* CASE WHEN generates 2 params per column per row, plus 1 for IN clause.
     Total params = chunk_size * ( (num_cols - 1)*2 + 1 )
     Keep total params under 30000 */
  if (chunk_size == 0) {
    size_t params_per_row = (meta->num_columns - 1) * 2 + 1;
    chunk_size = 30000 / params_per_row;
    if (chunk_size > 500)
      chunk_size = 500;
  }

  rc = c_orm_transaction_begin(db);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_update_batch: exit");
    return rc;
  }

  for (i = 0; i < num_items; i += actual_chunk) {
    c_orm_query_t *query;
    c_orm_string_builder_t *sb;
    const char *sql_str;
    int has_row;
    int bind_idx = 1;
    int first_col = 1;
    size_t ph_idx = 1U;

    actual_chunk = chunk_size;
    if (i + actual_chunk > num_items) {
      actual_chunk = num_items - i;
    }

    rc = c_orm_string_builder_init(&sb);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update_batch: OOM");
      LOG_DEBUG("c_orm_update_batch: exit");
      return rollback_preserve_error(db, rc);
    }

    rc = c_orm_string_builder_append(sb, "UPDATE ");
    if (rc != C_ORM_OK) {
      goto update_batch_sb_err;
    }
    rc = c_orm_append_dialect_table(sb, db, meta->name);
    if (rc != C_ORM_OK) {
      goto update_batch_sb_err;
    }
    rc = c_orm_string_builder_append(sb, " SET ");
    if (rc != C_ORM_OK) {
      goto update_batch_sb_err;
    }

    for (k = 0; k < meta->num_columns; k++) {
      if (meta->columns[k].is_pk)
        continue;

      if (!first_col) {
        rc = c_orm_string_builder_append(sb, ", ");
        if (rc != C_ORM_OK) {
          goto update_batch_sb_err;
        }
      }
      first_col = 0;

      rc = c_orm_append_dialect_col(sb, db, meta->columns[k].name);
      if (rc != C_ORM_OK) {
        goto update_batch_sb_err;
      }
      rc = c_orm_string_builder_append(sb, " = CASE ");
      if (rc != C_ORM_OK) {
        goto update_batch_sb_err;
      }
      rc = c_orm_append_dialect_col(sb, db, pk_col->name);
      if (rc != C_ORM_OK) {
        goto update_batch_sb_err;
      }

      for (j = 0; j < actual_chunk; j++) {
        rc = c_orm_append_dialect_when_then(sb, db, &ph_idx);
        if (rc != C_ORM_OK) {
          goto update_batch_sb_err;
        }
      }
      rc = c_orm_string_builder_append(sb, " END");
      if (rc != C_ORM_OK) {
        goto update_batch_sb_err;
      }
    }

    rc = c_orm_string_builder_append(sb, " WHERE ");
    if (rc != C_ORM_OK) {
      goto update_batch_sb_err;
    }
    rc = c_orm_append_dialect_col(sb, db, pk_col->name);
    if (rc != C_ORM_OK) {
      goto update_batch_sb_err;
    }
    rc = c_orm_string_builder_append(sb, " IN (");
    if (rc != C_ORM_OK) {
      goto update_batch_sb_err;
    }

    for (j = 0; j < actual_chunk; j++) {
      if (j > 0) {
        rc = c_orm_string_builder_append(sb, ", ");
        if (rc != C_ORM_OK) {
          goto update_batch_sb_err;
        }
      }
      rc = c_orm_append_placeholder(
          sb,
          (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0,
          ph_idx++);
      if (rc != C_ORM_OK) {
        goto update_batch_sb_err;
      }
    }
    rc = c_orm_string_builder_append(sb, ")");
    if (rc != C_ORM_OK) {
      goto update_batch_sb_err;
    }

    if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
      goto update_batch_sb_err;
    }

    rc = db->vtable->prepare(db, sql_str, &query);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update_batch: exit");
      goto update_batch_sb_err;
    }
    c_orm_string_builder_free(sb);

    /* Bind SET CASE WHEN params */
    for (k = 0; k < meta->num_columns; k++) {
      if (meta->columns[k].is_pk)
        continue;

      for (j = 0; j < actual_chunk; j++) {
        const void *current_struct =
            (const char *)in_array + ((i + j) * meta->struct_size);
        const void *pk_ptr = (const char *)current_struct + pk_col->offset;

        /* Bind PK for WHEN */
        rc = c_orm_api_bind_pk_scalar(db, query, bind_idx++, pk_col, pk_ptr);
        if (rc != C_ORM_OK)
          goto update_err;

        /* Bind Field for THEN */
        {
          /* Temporary struct meta wrapper to reuse bind_row */
          c_orm_table_meta_t temp_meta = *meta;
          c_orm_column_meta_t temp_col = meta->columns[k];
          temp_meta.columns = &temp_col;
          temp_meta.num_columns = 1;
          rc = c_orm_api_bind_row(db, query, &temp_meta, current_struct, 0,
                                  &bind_idx);
          if (rc != C_ORM_OK)
            goto update_err;
        }
      }
    }

    /* Bind WHERE IN params */
    for (j = 0; j < actual_chunk; j++) {
      const void *current_struct =
          (const char *)in_array + ((i + j) * meta->struct_size);
      const void *pk_ptr = (const char *)current_struct + pk_col->offset;

      rc = c_orm_api_bind_pk_scalar(db, query, bind_idx++, pk_col, pk_ptr);
      if (rc != C_ORM_OK)
        goto update_err;
    }

    rc = db->vtable->step(query, &has_row);
    if (rc != C_ORM_OK) {
      goto update_err;
    }
    fin_rc = db->vtable->finalize(query);
    if (fin_rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update_batch: exit");
      return rollback_preserve_error(db, fin_rc);
    }

    for (j = 0; j < actual_chunk; j++) {
      const void *current_struct =
          (const char *)in_array + ((i + j) * meta->struct_size);
      if (meta->hooks[C_ORM_HOOK_AFTER_UPDATE]) {
        rc = meta->hooks[C_ORM_HOOK_AFTER_UPDATE](
            (void *)(size_t)current_struct, db);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_update_batch: exit");
          return rollback_preserve_error(db, rc);
        }
      }
      if (meta->hooks[C_ORM_HOOK_AFTER_SAVE]) {
        rc = meta->hooks[C_ORM_HOOK_AFTER_SAVE]((void *)(size_t)current_struct,
                                                db);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_update_batch: exit");
          return rollback_preserve_error(db, rc);
        }
      }
    }
    continue;

  update_batch_sb_err:
    c_orm_string_builder_free(sb);
    return rollback_preserve_error(db, rc);

  update_err: {
    fin_rc = db->vtable->finalize(query);
    if (fin_rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update_batch: exit");
      return rollback_preserve_error(db, fin_rc);
    }
    LOG_DEBUG("c_orm_update_batch: exit");
    return rollback_preserve_error(db, rc);
  }
  }

  rc = c_orm_transaction_commit(db);
  if (rc != C_ORM_OK)
    return rollback_preserve_error(db, rc);

  {
    LOG_DEBUG("c_orm_update_batch: exit");
    return rc;
  }
}
