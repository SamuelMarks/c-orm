/**
 * @file c_orm_api_find.c
 * @brief Primary-key, composite-key, string-key, FOR UPDATE, existence,
 * paginated, and streaming iterator lookups.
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
 * @brief Find a single record by a composite primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param num_keys Number of primary key components.
 * @param key_values Array of CddCVariant structures representing the key
 * values.
 * @param out_struct Pointer to an already allocated struct to hydrate.
 * @return C_ORM_OK on success, C_ORM_ERROR_NOT_FOUND if no row.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_by_composite_key(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, size_t num_keys,
    const struct CddCVariant *key_values, void *out_struct) {
  c_orm_error_t rc;
  c_orm_query_t *query;
  int has_row;
  size_t i;

  LOG_DEBUG("c_orm_find_by_composite_key: entry");
  if (!db || !meta || !key_values || !out_struct) {
    LOG_DEBUG("c_orm_find_by_composite_key: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_by_composite_key: exit");
    return rc;
  }

  if (!meta->query_select_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_find_by_composite_key: exit");
    return rc;
  }

  rc = c_orm_prepare_cached(db, meta->query_select_by_pk, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_by_composite_key: exit");
    return rc;
  }

  for (i = 0; i < num_keys; ++i) {
    const struct CddCVariant *var = &key_values[i];
    if (var->type == CDD_C_VARIANT_TYPE_INT) {
      rc = db->vtable->bind_int64(query, (int)(i + 1), var->value.i_val);
      if (rc != C_ORM_OK) {
        goto comp_find_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_STRING) {
      rc = db->vtable->bind_string(query, (int)(i + 1), var->value.s_val);
      if (rc != C_ORM_OK) {
        goto comp_find_err;
      }
    } else if (var->type == CDD_C_VARIANT_TYPE_DECIMAL &&
               db->vtable->bind_decimal) {
      rc = db->vtable->bind_decimal(query, (int)(i + 1), &var->value.d_val);
      if (rc != C_ORM_OK) {
        goto comp_find_err;
      }
    } else {
      rc = C_ORM_ERROR_NOT_IMPLEMENTED;
      goto comp_find_err;
    }
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto comp_find_err;
  }

  if (!has_row) {
    rc = C_ORM_ERROR_NOT_FOUND;
    goto comp_find_err;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    goto comp_find_err;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
  }
  LOG_DEBUG("c_orm_find_by_composite_key: exit");
  return rc;

comp_find_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  LOG_DEBUG("c_orm_find_by_composite_key: exit");
  return rc;
}
}
/**
 * @brief Find a single record by its primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key value to search for (assumes string/int is passed
 * appropriately, but currently expects int32 for basic testing, we can pass as
 * void*). For safety we will pass as int32_t for now.
 * @param out_struct Pointer to an already allocated struct to hydrate.
 * @return C_ORM_OK on success, C_ORM_ERROR_NOT_FOUND if no row.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_find_by_id_int32(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                       int32_t id_val, void *out_struct) {
  c_orm_error_t rc;
  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_find_by_id_int32: entry");
  if (!db || !meta || !out_struct) {
    LOG_DEBUG("c_orm_find_by_id_int32: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_by_id_int32: exit");
    return rc;
  }

  if (!meta->query_select_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_find_by_id_int32: exit");
    return rc;
  }

  rc = c_orm_prepare_cached(db, meta->query_select_by_pk, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_by_id_int32: exit");
    return rc;
  }

  rc = db->vtable->bind_int32(query, 1, id_val);
  if (rc != C_ORM_OK) {
    goto find_i32_err;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto find_i32_err;
  }

  if (!has_row) {
    rc = C_ORM_ERROR_NOT_FOUND;
    goto find_i32_err;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    goto find_i32_err;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
  }
  LOG_DEBUG("c_orm_find_by_id_int32: exit");
  return rc;

find_i32_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_find_by_id_int32: exit");
  return rc;
}
}

C_ORM_EXPORT c_orm_error_t
c_orm_find_by_id_decimal(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                         const c_orm_decimal_t *id_val, void *out_struct) {
  c_orm_error_t rc;
  c_orm_query_t *query = NULL;
  int has_row = 0;

  LOG_DEBUG("c_orm_find_by_id_decimal: entry");
  if (!db || !meta || !id_val || !out_struct) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (!meta->query_select_by_pk) {
    return C_ORM_ERROR_UNKNOWN;
  }
  rc = c_orm_prepare_cached(db, meta->query_select_by_pk, &query);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (db->vtable->bind_decimal) {
    rc = db->vtable->bind_decimal(query, 1, id_val);
    if (rc != C_ORM_OK) {
      goto dec_find_err;
    }
  } else {
    char dbuf[64];
    rc = c_orm_decimal_to_str(id_val, dbuf, sizeof(dbuf), NULL);
    if (rc != C_ORM_OK) {
      goto dec_find_err;
    }
    rc = db->vtable->bind_string(query, 1, dbuf);
    if (rc != C_ORM_OK) {
      goto dec_find_err;
    }
  }
  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto dec_find_err;
  }
  if (!has_row) {
    rc = C_ORM_ERROR_NOT_FOUND;
    goto dec_find_err;
  }
  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    goto dec_find_err;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
  }
  return rc;

dec_find_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  return rc;
}
}
/**
 * @brief Batch find iterator structure.
 * @var db Database connection instance.
 * @var meta Table metadata.
 * @var query Active prepared query.
 * @var chunk_size Number of rows fetched per batch chunk.
 */
struct c_orm_iterator {
  /** @brief Database connection instance. */
  c_orm_db_t *db;
  /** @brief Table metadata. */
  const c_orm_table_meta_t *meta;
  /** @brief Active prepared query. */
  c_orm_query_t *query;
  /** @brief Number of rows fetched per batch chunk. */
  size_t chunk_size;
};
/**
 * @brief Initialize an iterator to fetch a large number of rows in batches.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param sql The custom query or NULL to find all.
 * @param chunk_size The maximum number of structs to fetch per next() call.
 * @param out_iter Pointer to receive the initialized iterator.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_batch_init(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, const char *sql,
    size_t chunk_size, struct c_orm_iterator **out_iter) {
  c_orm_error_t rc;
  struct c_orm_iterator *iter;

  LOG_DEBUG("c_orm_find_batch_init: entry");
  if (!db || !meta || !out_iter || chunk_size == 0) {
    LOG_DEBUG("c_orm_find_batch_init: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_batch_init: exit");
    return rc;
  }

  iter = NULL;
  rc = c_orm_system_malloc(sizeof(struct c_orm_iterator), (void **)&iter);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_batch_init: OOM");
    return rc;
  }

  iter->db = db;
  iter->meta = meta;
  iter->chunk_size = chunk_size;

  if (!sql) {
    sql = meta->query_select_all;
  }

  rc = db->vtable->prepare(db, sql, &iter->query);
  if (rc != C_ORM_OK) {
    c_orm_system_free(iter);
    LOG_DEBUG("c_orm_find_batch_init: exit");
    return rc;
  }

  *out_iter = iter;
  LOG_DEBUG("c_orm_find_batch_init: exit");
  return C_ORM_OK;
}

/**
 * @brief Fetch the next chunk of rows into the provided array.
 *
 * @param iter The active iterator.
 * @param out_array Pointer to a pre-allocated array of structs capable of
 * holding chunk_size items.
 * @param out_num_fetched Pointer to receive the number of rows actually fetched
 * (0 if EOF).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_iterator_next(struct c_orm_iterator *iter,
                                               void *out_array,
                                               size_t *out_num_fetched) {
  c_orm_error_t rc;
  size_t count = 0;
  int has_row;

  LOG_DEBUG("c_orm_iterator_next: entry");
  if (!iter || !out_array || !out_num_fetched) {
    LOG_DEBUG("c_orm_iterator_next: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_iterator_next: exit");
    return rc;
  }

  *out_num_fetched = 0;

  while (count < iter->chunk_size) {
    rc = iter->db->vtable->step(iter->query, &has_row);
    if (rc != C_ORM_OK) {
      goto iter_cleanup_err;
    }
    if (!has_row)
      break;

    memset((char *)out_array + (count * iter->meta->struct_size), 0,
           iter->meta->struct_size);

    rc = c_orm_hydrate_row(iter->db, iter->query, iter->meta,
                           (char *)out_array +
                               (count * iter->meta->struct_size));
    if (rc != C_ORM_OK) {
      if (rc == C_ORM_ERROR_EXPIRED) {
        continue;
      }
      goto iter_cleanup_err;
    }
    count++;
  }

  *out_num_fetched = count;
  LOG_DEBUG("c_orm_iterator_next: exit");
  return C_ORM_OK;

iter_cleanup_err: {
  size_t j;
  for (j = 0; j < count; ++j) {
    void *elem = (char *)out_array + (j * iter->meta->struct_size);
    c_orm_api_api_row_cleanup_free(iter->meta, elem);
    memset(elem, 0, iter->meta->struct_size);
  }
  LOG_DEBUG("c_orm_iterator_next: exit");
  return rc;
}
}

/**
 * @brief Close and free the iterator.
 *
 * @param iter The iterator to free.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_iterator_close(struct c_orm_iterator *iter) {
  c_orm_error_t rc = C_ORM_OK;

  LOG_DEBUG("c_orm_iterator_close: entry");
  if (!iter) {
    LOG_DEBUG("c_orm_iterator_close: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_iterator_close: exit");
    return rc;
  }

  if (iter->query) {
    rc = iter->db->vtable->finalize(iter->query);
    if (rc != C_ORM_OK) {
      c_orm_system_free(iter);
      return rc;
    }
  }
  rc = c_orm_system_free(iter);
  {
    LOG_DEBUG("c_orm_iterator_close: exit");
    return rc;
  }
}
/**
 * @brief Find a single record by its string primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key value to search for.
 * @param out_struct Pointer to an already allocated struct to hydrate.
 * @return C_ORM_OK on success, C_ORM_ERROR_NOT_FOUND if no row.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_find_by_id_string(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                        const char *id_val, void *out_struct) {
  c_orm_error_t rc;

  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_find_by_id_string: entry");
  if (!db || !meta || !id_val || !out_struct) {
    LOG_DEBUG("c_orm_find_by_id_string: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_by_id_string: exit");
    return rc;
  }

  if (!meta->query_select_by_pk) {
    {
      rc = C_ORM_ERROR_UNKNOWN;
      LOG_DEBUG("c_orm_find_by_id_string: exit");
      return rc;
    }
  }

  rc = c_orm_prepare_cached(db, meta->query_select_by_pk, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_by_id_string: exit");
    return rc;
  }

  rc = db->vtable->bind_string(query, 1, id_val);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_by_id_string: exit");
    return rc;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_by_id_string: exit");
    return rc;
  }

  if (!has_row) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_by_id_string: exit");
    return C_ORM_ERROR_NOT_FOUND;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
  }
  LOG_DEBUG("c_orm_find_by_id_string: exit");
  return rc;
}

/**
 * @brief Implement pessimistic locking APIs (SELECT ... FOR UPDATE) for integer
 * PK.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key value.
 * @param out_struct Output struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_for_update_by_id_int32(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, int32_t id_val,
    void *out_struct) {
  c_orm_error_t rc;
  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_find_for_update_by_id_int32: entry");
  if (!db || !meta || !out_struct) {
    LOG_DEBUG("c_orm_find_for_update_by_id_int32: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_for_update_by_id_int32: exit");
    return rc;
  }

  if (!meta->query_select_by_pk_for_update) {
    LOG_DEBUG("c_orm_find_for_update_by_id_int32: exit");
    return c_orm_find_by_id_int32(db, meta, id_val, out_struct);
  }

  rc = c_orm_prepare_cached(db, meta->query_select_by_pk_for_update, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_for_update_by_id_int32: exit");
    return rc;
  }

  rc = db->vtable->bind_int32(query, 1, id_val);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_for_update_by_id_int32: exit");
    return rc;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_for_update_by_id_int32: exit");
    return rc;
  }

  if (!has_row) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_for_update_by_id_int32: exit");
    return C_ORM_ERROR_NOT_FOUND;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
  }
  LOG_DEBUG("c_orm_find_for_update_by_id_int32: exit");
  return rc;
}

/**
 * @brief Find a single row by string primary key and apply row-level locking.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key value.
 * @param out_struct Output struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_for_update_by_id_string(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, const char *id_val,
    void *out_struct) {
  c_orm_error_t rc;
  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_find_for_update_by_id_string: entry");
  if (!db || !meta || !id_val || !out_struct) {
    LOG_DEBUG("c_orm_find_for_update_by_id_string: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_for_update_by_id_string: exit");
    return rc;
  }

  if (!meta->query_select_by_pk_for_update) {
    LOG_DEBUG("c_orm_find_for_update_by_id_string: exit");
    return c_orm_find_by_id_string(db, meta, id_val, out_struct);
  }

  rc = c_orm_prepare_cached(db, meta->query_select_by_pk_for_update, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_for_update_by_id_string: exit");
    return rc;
  }

  rc = db->vtable->bind_string(query, 1, id_val);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_for_update_by_id_string: exit");
    return rc;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_for_update_by_id_string: exit");
    return rc;
  }

  if (!has_row) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_find_for_update_by_id_string: exit");
    return C_ORM_ERROR_NOT_FOUND;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
  }
  LOG_DEBUG("c_orm_find_for_update_by_id_string: exit");
  return rc;
}
/**
 * @brief Find a single record by a specific string column.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param column_name The column to filter by.
 * @param value The value to search for.
 * @param out_struct Pointer to an already allocated struct to hydrate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_one_by_string(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, const char *column_name,
    const char *value, void *out_struct) {
  c_orm_error_t rc;
  c_orm_select_builder_t *builder;
  char *sql;
  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_find_one_by_string: entry");
  if (!db || !meta || !column_name || !value || !out_struct) {
    LOG_DEBUG("c_orm_find_one_by_string: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_one_by_string: exit");
    return rc;
  }

  rc = c_orm_select_builder_init(meta, &builder);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_one_by_string: exit");
    return rc;
  }

  rc = c_orm_select_where_eq(builder, column_name);
  if (rc != C_ORM_OK) {
    goto find_str_builder_err;
  }
  rc = c_orm_select_limit(builder, 1);
  if (rc != C_ORM_OK) {
    goto find_str_builder_err;
  }

  rc = c_orm_select_builder_compile(builder, &sql);
  if (rc != C_ORM_OK) {
    goto find_str_builder_err;
  }
  c_orm_select_builder_free(builder);

  rc = c_orm_prepare_cached(db, sql, &query);
  c_orm_system_free(sql);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_one_by_string: exit");
    return rc;
  }

  rc = db->vtable->bind_string(query, 1, value);
  if (rc != C_ORM_OK) {
    goto find_str_query_err;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto find_str_query_err;
  }

  if (!has_row) {
    rc = C_ORM_ERROR_NOT_FOUND;
    goto find_str_query_err;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    goto find_str_query_err;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
  }
  LOG_DEBUG("c_orm_find_one_by_string: exit");
  return rc;

find_str_query_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_find_one_by_string: exit");
  return rc;
}

find_str_builder_err:
  c_orm_select_builder_free(builder);
  LOG_DEBUG("c_orm_find_one_by_string: exit");
  return rc;
}
/**
 * @brief Formats a dialect-aware `SELECT 1 FROM ... WHERE ... = ...` existence
 * query (`$1` on PostgreSQL, quoted identifiers on Db2/ODBC).
 * @param db Database connection handle.
 * @param table_name Target table name.
 * @param pk_name Primary key column name.
 * @param buf Output SQL buffer.
 * @param buf_cap Output SQL buffer capacity.
 * @return C_ORM_OK on success, or Safe CRT error code.
 */
static c_orm_error_t c_orm_format_exists_sql(const c_orm_db_t *db,
                                             const char *table_name,
                                             const char *pk_name, char *buf,
                                             size_t buf_cap) {
  if (db->driver_name && (strcmp(db->driver_name, "db2") == 0 ||
                          strcmp(db->driver_name, "odbc") == 0)) {
    return C_ORM_SPRINTF(buf, buf_cap, "SELECT 1 FROM \"%s\" WHERE \"%s\" = ?",
                         table_name, pk_name);
  }
  if (db->driver_name && strcmp(db->driver_name, "postgres") == 0) {
    return C_ORM_SPRINTF(buf, buf_cap, "SELECT 1 FROM %s WHERE %s = $1",
                         table_name, pk_name);
  }
  return C_ORM_SPRINTF(buf, buf_cap, "SELECT 1 FROM %s WHERE %s = ?",
                       table_name, pk_name);
}

/**
 * @brief Check if an object exists by INT32 ID.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param id The ID.
 * @param out_exists Output boolean (1 = true, 0 = false).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_exists_int32(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              int32_t id, int *out_exists) {
  c_orm_error_t rc;

  char sql[256];
  c_orm_query_t *query;
  int has_row;
  const char *pk_name = "id";
  size_t i;

  LOG_DEBUG("c_orm_exists_int32: entry");
  if (!db || !meta || !out_exists) {
    LOG_DEBUG("c_orm_exists_int32: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_exists_int32: exit");
    return rc;
  }
  *out_exists = 0;
  if (!meta->query_select_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_exists_int32: exit");
    return rc;
  }
  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk && meta->columns[i].name) {
      pk_name = meta->columns[i].name;
      break;
    }
  }
  rc = c_orm_format_exists_sql(db, meta->name, pk_name, sql, sizeof(sql));
  if (rc != C_ORM_OK)
    return rc;
  rc = c_orm_prepare_cached(db, sql, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_exists_int32: exit");
    return rc;
  }
  {
    c_orm_error_t tmp_rc = db->vtable->bind_int32(query, 1, id);
    if (tmp_rc != C_ORM_OK) {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      return tmp_rc;
    }
    tmp_rc = db->vtable->step(query, &has_row);
    if (tmp_rc != C_ORM_OK) {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      return tmp_rc;
    }
    tmp_rc = c_orm_finalize_cached(db, query);
    if (tmp_rc != C_ORM_OK) {
      return tmp_rc;
    }
    *out_exists = has_row;
    LOG_DEBUG("c_orm_exists_int32: exit");
    return C_ORM_OK;
  }
}

/**
 * @brief Check if an object exists by STRING ID.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param id The ID.
 * @param out_exists Output boolean.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_exists_string(c_orm_db_t *db,
                                               const c_orm_table_meta_t *meta,
                                               const char *id,
                                               int *out_exists) {
  c_orm_error_t rc;
  char sql[256];
  c_orm_query_t *query;
  int has_row;
  const c_orm_column_meta_t *pk_col = NULL;
  size_t i;

  LOG_DEBUG("c_orm_exists_string: entry");
  if (!db || !meta || !id || !out_exists) {
    LOG_DEBUG("c_orm_exists_string: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_exists_string: exit");
    return rc;
  }
  *out_exists = 0;
  if (!meta->query_select_by_pk) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_exists_string: exit");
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
    LOG_DEBUG("c_orm_exists_string: exit");
    return rc;
  }
  rc = c_orm_format_exists_sql(db, meta->name, pk_col->name, sql, sizeof(sql));
  if (rc != C_ORM_OK)
    return rc;
  rc = c_orm_prepare_cached(db, sql, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_exists_string: exit");
    return rc;
  }
  {
    c_orm_error_t tmp_rc = db->vtable->bind_string(query, 1, id);
    if (tmp_rc != C_ORM_OK) {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      return tmp_rc;
    }
    tmp_rc = db->vtable->step(query, &has_row);
    if (tmp_rc != C_ORM_OK) {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      return tmp_rc;
    }
    tmp_rc = c_orm_finalize_cached(db, query);
    if (tmp_rc != C_ORM_OK) {
      return tmp_rc;
    }
    *out_exists = has_row;
    LOG_DEBUG("c_orm_exists_string: exit");
    return C_ORM_OK;
  }
}

/**
 * @brief Find all objects, paginated.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param limit Max objects to return.
 * @param offset Number of objects to skip.
 * @param out_array Output array.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_find_all_paginated(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                         void *out_array, size_t limit, size_t offset) {
  c_orm_error_t rc;
  char sql[256];
  c_orm_query_t *query;

  LOG_DEBUG("c_orm_find_all_paginated: entry");
  if (!db || !meta || !out_array) {
    LOG_DEBUG("c_orm_find_all_paginated: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_all_paginated: exit");
    return rc;
  }
  rc = C_ORM_SPRINTF(sql, sizeof(sql), "SELECT * FROM %s LIMIT %u OFFSET %u",
                     meta->name, (unsigned int)limit, (unsigned int)offset);
  if (rc != C_ORM_OK)
    return rc;
  rc = c_orm_prepare_cached(db, sql, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_all_paginated: exit");
    return rc;
  }

  rc = c_orm_hydrate_all(db, query, meta, out_array);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK) {
      return fin_rc;
    }
    return rc;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_array_cleanup_free(meta, (struct Generic_Array *)out_array);
  }
  LOG_DEBUG("c_orm_find_all_paginated: exit");
  return rc;
}
