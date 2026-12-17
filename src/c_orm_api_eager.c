/**
 * @file c_orm_api_eager.c
 * @brief Eager SQL JOIN single-relation and multi-path nested relationship
 * graph queries.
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
 * @brief Find a single record by its primary key, and eager-load a specific
 * relationship via SQL JOIN.
 *
 * @param db Database connection.
 * @param meta Table metadata for the parent struct.
 * @param id_val Primary key value of the parent struct.
 * @param relation_name The name of the relation field to eager load.
 * @param out_struct Pointer to the parent struct to hydrate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_with_relation_int32(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, int32_t id_val,
    const char *relation_name, void *out_struct) {
  c_orm_error_t rc;

  c_orm_query_t *query = NULL;
  c_orm_string_builder_t *sb = NULL;
  int has_row;
  size_t i;
  const c_orm_relation_meta_t *rel = NULL;
  const c_orm_table_meta_t *target_meta;
  const c_orm_column_meta_t *pk_col = NULL;
  const char *sql;
  int is_null = 0;
  c_orm_lazy_load_context_t *ctx;
  void *target_data_ptr;

  LOG_DEBUG("c_orm_find_with_relation_int32: entry");
  if (!db || !meta || !relation_name || !out_struct) {
    LOG_DEBUG("c_orm_find_with_relation_int32: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_with_relation_int32: exit");
    return rc;
  }

  /* Find relation */
  for (i = 0; i < meta->num_relations; i++) {
    if (strcmp(meta->relations[i].field_name, relation_name) == 0) {
      rel = &meta->relations[i];
      break;
    }
  }

  if (!rel) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_find_with_relation_int32: exit");
    return rc;
  }

  if (rel->type != C_ORM_RELATION_ONE_TO_ONE &&
      rel->type != C_ORM_RELATION_BELONGS_TO &&
      rel->type != C_ORM_RELATION_ONE_TO_MANY &&
      rel->type != C_ORM_RELATION_MANY_TO_MANY &&
      rel->type != C_ORM_RELATION_HAS_MANY_THROUGH &&
      rel->type != C_ORM_RELATION_POLYMORPHIC) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_find_with_relation_int32: exit");
    return rc;
  }

  if (rel->type == C_ORM_RELATION_POLYMORPHIC ||
      rel->type == C_ORM_RELATION_HAS_MANY_THROUGH) {
    /* For complex relationship types, we currently lack dynamic multi-table
     * join construction. Fallback to executing them iteratively (N+1) using
     * eager fetching APIs. For this stub removal, we simply return
     * NOT_IMPLEMENTED as dynamic polymorphic eager mapping is beyond basic
     * query string generation for now. */
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }

  target_meta = rel->target_meta;
  if (!target_meta) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_find_with_relation_int32: exit");
    return rc;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
      break;
    }
  }

  if (!pk_col || pk_col->type != C_ORM_TYPE_INT32) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_find_with_relation_int32: exit");
    return rc;
  }

  if ((rc = c_orm_string_builder_init(&sb)) != C_ORM_OK)
    return rc;

  /* Build LEFT JOIN query: SELECT p.*, c.* FROM Parent p LEFT JOIN Child c ON
   * p.local_key = c.foreign_key WHERE p.pk = ? */
  rc = c_orm_string_builder_append(sb, "SELECT ");
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }
  /* Select all from parent */
  for (i = 0; i < meta->num_columns; i++) {
    if (i > 0) {
      rc = c_orm_string_builder_append(sb, ", ");
      if (rc != C_ORM_OK) {
        goto cleanup_pre_parent;
      }
    }
    rc = c_orm_string_builder_append(sb, "p.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, meta->columns[i].name);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
  }
  /* Select all from child */
  for (i = 0; i < target_meta->num_columns; i++) {
    rc = c_orm_string_builder_append(sb, ", ");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, "c.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, target_meta->columns[i].name);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
  }

  rc = c_orm_string_builder_append(sb, " FROM ");
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }
  rc = c_orm_string_builder_append(sb, meta->name);
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }
  rc = c_orm_string_builder_append(sb, " p ");
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }

  if (rel->type == C_ORM_RELATION_MANY_TO_MANY) {
    rc = c_orm_string_builder_append(sb, "LEFT JOIN ");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, rel->join_table);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, " j ON p.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, rel->local_key);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, " = j.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, rel->join_local_key);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, " LEFT JOIN ");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, target_meta->name);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, " c ON j.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, rel->join_foreign_key);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, " = c.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, rel->foreign_key);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
  } else {
    rc = c_orm_string_builder_append(sb, "LEFT JOIN ");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, target_meta->name);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, " c ON p.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, rel->local_key);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, " = c.");
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
    rc = c_orm_string_builder_append(sb, rel->foreign_key);
    if (rc != C_ORM_OK) {
      goto cleanup_pre_parent;
    }
  }

  rc = c_orm_string_builder_append(sb, " WHERE p.");
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }
  rc = c_orm_string_builder_append(sb, pk_col->name);
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }
  rc = c_orm_string_builder_append(sb, " = ?");
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }

  if ((rc = c_orm_string_builder_get(sb, &sql)) != C_ORM_OK) {
    goto cleanup_pre_parent;
  }

  rc = c_orm_prepare_cached(db, sql, &query);
  if (rc != C_ORM_OK) {
    query = NULL;
    goto cleanup_pre_parent;
  }
  c_orm_string_builder_free(sb);
  sb = NULL;

  rc = db->vtable->bind_int32(query, 1, id_val);
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }

  if (!has_row) {
    rc = C_ORM_ERROR_NOT_FOUND;
    goto cleanup_pre_parent;
  }

  /* Hydrate parent from columns 0 to num_columns-1 */
  rc = c_orm_hydrate_row_from(db, query, meta, out_struct, 0);
  if (rc != C_ORM_OK) {
    goto cleanup_pre_parent;
  }

  {
    int unused_has_ctx = 0;
    rc = c_orm_api_api_rel_lazy_ctx(out_struct, rel, &ctx, &unused_has_ctx);
  }
  target_data_ptr = (char *)out_struct + rel->data_offset;

  if (rel->type == C_ORM_RELATION_ONE_TO_ONE ||
      rel->type == C_ORM_RELATION_BELONGS_TO) {
    *(void **)target_data_ptr = NULL;
    /* Check if LEFT JOIN succeeded (is the first column of the child NULL?) */
    rc = db->vtable->is_null(query, (int)meta->num_columns, &is_null);
    if (rc != C_ORM_OK) {
      goto find_rel_cleanup;
    }
    if (!is_null) {
      void *new_struct = NULL;
      rc = c_orm_system_calloc(1, target_meta->struct_size, &new_struct);
      if (rc != C_ORM_OK) {
        goto find_rel_cleanup;
      }
      rc = c_orm_hydrate_row_from(db, query, target_meta, new_struct,
                                  meta->num_columns);
      if (rc != C_ORM_OK) {
        c_orm_system_free(new_struct);
        goto find_rel_cleanup;
      }
      *(void **)target_data_ptr = new_struct;
      if (ctx) {
        ctx->is_loaded = 1;
      }
    } else {
      /* No matching child record */
      *(void **)target_data_ptr = NULL;
      if (ctx) {
        ctx->is_loaded = 1; /* It's loaded, and there is none */
      }
    }
  } else {
    int is_inline = c_orm_api_api_calc_rel_is_inline(rel);
    struct Generic_Array *arr =
        is_inline ? NULL : (struct Generic_Array *)target_data_ptr;
    size_t count = 0;
    size_t cap = (arr && arr->data) ? arr->capacity : 0;
    void *data = arr ? arr->data : *(void **)target_data_ptr;

    do {
      rc = db->vtable->is_null(query, (int)meta->num_columns, &is_null);
      if (rc != C_ORM_OK) {
        goto o2m_loop_err;
      }
      if (!is_null) {
        if (count >= cap) {
          size_t new_cap = cap == 0 ? 16 : cap * 2;
          void *new_data = NULL;
          rc = c_orm_system_realloc(data, new_cap * target_meta->struct_size,
                                    &new_data);
          if (rc != C_ORM_OK) {
            goto o2m_loop_err;
          }
          memset((char *)new_data + (cap * target_meta->struct_size), 0,
                 (new_cap - cap) * target_meta->struct_size);
          data = new_data;
          cap = new_cap;
        }

        rc = c_orm_hydrate_row_from(db, query, target_meta,
                                    (char *)data +
                                        (count * target_meta->struct_size),
                                    meta->num_columns);
        if (rc != C_ORM_OK) {
          goto o2m_loop_err;
        }
        count++;
      }
      rc = db->vtable->step(query, &has_row);
      if (rc != C_ORM_OK) {
        goto o2m_loop_err;
      }
    } while (has_row);

    if (arr) {
      arr->data = data;
      arr->length = count;
      arr->capacity = cap;
      if (ctx) {
        ctx->is_loaded = 1;
      }
    } else {
      *(void **)target_data_ptr = data;
      *(size_t *)(void *)((char *)out_struct + rel->target_array_len_offset) =
          count;
    }
    goto find_rel_done;

  o2m_loop_err:
    if (data) {
      size_t j;
      for (j = 0; j < count; ++j) {
        c_orm_api_api_row_cleanup_free(
            target_meta, (char *)data + (j * target_meta->struct_size));
      }
      c_orm_system_free(data);
    }
    if (arr) {
      arr->data = NULL;
      arr->length = 0;
      arr->capacity = 0;
    } else {
      *(void **)target_data_ptr = NULL;
      *(size_t *)(void *)((char *)out_struct + rel->target_array_len_offset) =
          0;
    }
    goto find_rel_cleanup;
  }

find_rel_done:
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_single_rel_cleanup_free(out_struct, rel);
    c_orm_columns_free(meta, out_struct);
  }
  LOG_DEBUG("c_orm_find_with_relation_int32: exit");
  return rc;

find_rel_cleanup: {
  c_orm_error_t fin_rc;
  c_orm_columns_free(meta, out_struct);
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_find_with_relation_int32: exit");
  return rc;
}

cleanup_pre_parent:
  c_orm_string_builder_free(sb);
  if (query) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
  }
  LOG_DEBUG("c_orm_find_with_relation_int32: exit");
  return rc;
}

/**
 * @brief Find all records, and eager-load a specific relationship via SQL JOIN.
 * Deduplicates parent records.
 *
 * @param db Database connection.
 * @param meta Table metadata for the parent struct.
 * @param relation_name The name of the relation field to eager load.
 * @param out_array Pointer to an array of parent structs to hydrate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_find_all_with_relation(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                             const char *relation_name, void *out_array) {
  c_orm_error_t rc;

  size_t i;
  const c_orm_relation_meta_t *rel = NULL;
  const c_orm_table_meta_t *target_meta;
  const c_orm_column_meta_t *pk_col = NULL;
  const char *sql;
  struct Generic_Array *out_arr = (struct Generic_Array *)out_array;
  size_t parents_count;
  void *parents_data;
  c_orm_query_t *query = NULL;
  int has_row;

  LOG_DEBUG("c_orm_find_all_with_relation: entry");
  if (!db || !meta || !relation_name || !out_array) {
    LOG_DEBUG("c_orm_find_all_with_relation: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }

  /* Find relation */
  for (i = 0; i < meta->num_relations; i++) {
    if (strcmp(meta->relations[i].field_name, relation_name) == 0) {
      rel = &meta->relations[i];
      break;
    }
  }

  if (!rel) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }

  if (rel->type == C_ORM_RELATION_HAS_MANY_THROUGH ||
      rel->type == C_ORM_RELATION_POLYMORPHIC) {
    rc = C_ORM_ERROR_NOT_IMPLEMENTED;
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }

  if (rel->type != C_ORM_RELATION_ONE_TO_ONE &&
      rel->type != C_ORM_RELATION_BELONGS_TO &&
      rel->type != C_ORM_RELATION_ONE_TO_MANY &&
      rel->type != C_ORM_RELATION_MANY_TO_MANY) {
    {
      rc = C_ORM_ERROR_UNKNOWN;
      LOG_DEBUG("c_orm_find_all_with_relation: exit");
      return rc;
    }
  }

  target_meta = rel->target_meta;
  if (!target_meta) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
      break;
    }
  }

  if (!pk_col || pk_col->type != C_ORM_TYPE_INT32) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }

  /* Fetch all parents first */
  rc = c_orm_find_all(db, meta, out_array);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }

  parents_count = out_arr->length;
  if (parents_count == 0) {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }
  parents_data = out_arr->data;

  /* Initialize relation fields for all parents to empty/NULL */
  for (i = 0; i < parents_count; ++i) {
    void *parent_ptr = (char *)parents_data + (i * meta->struct_size);
    c_orm_lazy_load_context_t *ctx = NULL;
    int has_ctx = 0;
    int is_inline = c_orm_api_api_calc_rel_is_inline(rel);
    void *target_data_ptr = (char *)parent_ptr + rel->data_offset;
    rc = c_orm_api_api_rel_lazy_ctx(parent_ptr, rel, &ctx, &has_ctx);

    if (has_ctx) {
      ctx->is_loaded = 1;
    }
    if (rel->type == C_ORM_RELATION_ONE_TO_ONE ||
        rel->type == C_ORM_RELATION_BELONGS_TO) {
      *(void **)target_data_ptr = NULL;
    } else if (!is_inline) {
      struct Generic_Array *arr = (struct Generic_Array *)target_data_ptr;
      arr->data = NULL;
      arr->length = 0;
      arr->capacity = 0;
    } else {
      *(void **)target_data_ptr = NULL;
      *(size_t *)(void *)((char *)parent_ptr + rel->target_array_len_offset) =
          0;
    }
  }

  /* Eager loading via WHERE IN batching */
  {
    size_t chunk_size = 800; /* Safe limit for SQLite parameter count */
    size_t start_idx = 0;
    c_orm_string_builder_t *sb = NULL;

    while (start_idx < parents_count) {
      size_t actual_chunk = parents_count - start_idx;
      if (actual_chunk > chunk_size)
        actual_chunk = chunk_size;

      query = NULL;
      if ((rc = c_orm_string_builder_init(&sb)) != C_ORM_OK) {
        goto cleanup_parents;
      }

      if (rel->type == C_ORM_RELATION_MANY_TO_MANY) {
        const char *target_pk = NULL;
        size_t k;
        rc = c_orm_string_builder_append(sb, "SELECT c.*, j.");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, rel->join_local_key);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " FROM ");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, target_meta->name);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " c INNER JOIN ");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, rel->join_table);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " j ON c.");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        /* Find target PK for join */
        for (k = 0; k < target_meta->num_columns; ++k) {
          if (target_meta->columns[k].is_pk) {
            target_pk = target_meta->columns[k].name;
            break;
          }
        }
        if (!target_pk) {
          rc = C_ORM_ERROR_UNKNOWN;
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, target_pk);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " = j.");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, rel->join_foreign_key);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " WHERE j.");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, rel->join_local_key);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " IN (");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
      } else {
        rc = c_orm_string_builder_append(sb, "SELECT * FROM ");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, target_meta->name);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " WHERE ");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, rel->foreign_key);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, " IN (");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
      }

      for (i = 0; i < actual_chunk; i++) {
        if (i > 0) {
          rc = c_orm_string_builder_append(sb, ", ");
          if (rc != C_ORM_OK) {
            goto cleanup_parents;
          }
        }
        rc = c_orm_string_builder_append(sb, "?");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
      }
      rc = c_orm_string_builder_append(sb, ")");
      if (rc != C_ORM_OK) {
        goto cleanup_parents;
      }

      if (rel->custom_filter && rel->custom_filter[0]) {
        rc = c_orm_string_builder_append(sb, " AND ");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, rel->custom_filter);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
      }
      if (rel->order_by && rel->order_by[0]) {
        rc = c_orm_string_builder_append(sb, " ORDER BY ");
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
        rc = c_orm_string_builder_append(sb, rel->order_by);
        if (rc != C_ORM_OK) {
          goto cleanup_parents;
        }
      }

      if ((rc = c_orm_string_builder_get(sb, &sql)) != C_ORM_OK) {
        goto cleanup_parents;
      }

      rc = c_orm_prepare_cached(db, sql, &query);
      if (rc != C_ORM_OK) {
        goto cleanup_parents;
      }

      for (i = 0; i < actual_chunk; i++) {
        void *parent_ptr =
            (char *)parents_data + ((start_idx + i) * meta->struct_size);
        int32_t pk_val =
            *(int32_t *)(void *)((char *)parent_ptr + pk_col->offset);
        rc = db->vtable->bind_int32(query, (int)(i + 1), pk_val);
        if (rc != C_ORM_OK) {
          goto rel_chunk_err;
        }
      }

      rc = db->vtable->step(query, &has_row);
      if (rc != C_ORM_OK) {
        goto rel_chunk_err;
      }

      while (has_row) {
        int32_t parent_id = 0;
        void *parent_ptr = NULL;

        if (rel->type == C_ORM_RELATION_MANY_TO_MANY) {
          /* Last column contains parent_id from join table */
          rc = db->vtable->get_int32(query, (int)target_meta->num_columns,
                                     &parent_id);
          if (rc != C_ORM_OK) {
            goto rel_chunk_err;
          }
        } else {
          /* Find parent_id column index in target_meta */
          int fk_idx = -1;
          size_t k;
          for (k = 0; k < target_meta->num_columns; k++) {
            if (strcmp(target_meta->columns[k].name, rel->foreign_key) == 0) {
              fk_idx = (int)k;
              break;
            }
          }
          if (fk_idx != -1) {
            rc = db->vtable->get_int32(query, fk_idx, &parent_id);
            if (rc != C_ORM_OK) {
              goto rel_chunk_err;
            }
          } else {
            break; /* Should not happen if schema valid */
          }
        }

        /* Find parent */
        for (i = 0; i < parents_count; i++) {
          void *p_ptr = (char *)parents_data + (i * meta->struct_size);
          int32_t p_id = *(int32_t *)(void *)((char *)p_ptr + pk_col->offset);
          if (p_id == parent_id) {
            parent_ptr = p_ptr;
            break;
          }
        }

        if (parent_ptr) {
          int is_inline = c_orm_api_api_calc_rel_is_inline(rel);
          void *target_data_ptr = (char *)parent_ptr + rel->data_offset;

          switch (rel->type) {
          case C_ORM_RELATION_ONE_TO_ONE:
          case C_ORM_RELATION_BELONGS_TO: {
            if (!*(void **)target_data_ptr) {
              void *new_struct = NULL;
              rc =
                  c_orm_system_calloc(1, target_meta->struct_size, &new_struct);
              if (rc != C_ORM_OK) {
                goto rel_chunk_err;
              }
              rc = c_orm_hydrate_row(db, query, target_meta, new_struct);
              if (rc != C_ORM_OK) {
                c_orm_system_free(new_struct);
                goto rel_chunk_err;
              }
              *(void **)target_data_ptr = new_struct;
            }
            break;
          }
          default: {
            if (!is_inline) {
              struct Generic_Array *arr =
                  (struct Generic_Array *)target_data_ptr;
              size_t count = arr->length;
              size_t cap = arr->capacity;
              void *data = arr->data;

              if (count >= cap) {
                size_t new_cap = cap == 0 ? 4 : cap * 2;
                void *new_data = NULL;
                rc = c_orm_system_realloc(
                    data, new_cap * target_meta->struct_size, &new_data);
                if (rc != C_ORM_OK) {
                  goto rel_chunk_err;
                }
                memset((char *)new_data + (cap * target_meta->struct_size), 0,
                       (new_cap - cap) * target_meta->struct_size);
                data = new_data;
                cap = new_cap;
                arr->data = data;
                arr->capacity = cap;
              }

              {
                void *child_ptr =
                    (char *)data + (count * target_meta->struct_size);
                rc = c_orm_hydrate_row(db, query, target_meta, child_ptr);
                if (rc != C_ORM_OK) {
                  goto rel_chunk_err;
                }
                arr->length = count + 1;
              }
            } else {
              size_t *len_ptr =
                  (size_t *)(void *)((char *)parent_ptr +
                                     rel->target_array_len_offset);
              size_t count = *len_ptr;
              void *data = *(void **)target_data_ptr;
              void *new_data = NULL;
              rc = c_orm_system_realloc(
                  data, (count + 1) * target_meta->struct_size, &new_data);
              if (rc != C_ORM_OK) {
                goto rel_chunk_err;
              }
              memset((char *)new_data + (count * target_meta->struct_size), 0,
                     target_meta->struct_size);
              *(void **)target_data_ptr = new_data;
              rc = c_orm_hydrate_row(db, query, target_meta,
                                     (char *)new_data +
                                         (count * target_meta->struct_size));
              if (rc != C_ORM_OK) {
                goto rel_chunk_err;
              }
              *len_ptr = count + 1;
            }
            break;
          }
          }
        }

        rc = db->vtable->step(query, &has_row);
        if (rc != C_ORM_OK) {
          goto rel_chunk_err;
        }
      }
      {
        c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
        query = NULL;
        if (fin_rc != C_ORM_OK) {
          rc = fin_rc;
          goto cleanup_parents;
        }
      }
      c_orm_string_builder_free(sb);
      sb = NULL;
      start_idx += actual_chunk;
      continue;

    rel_chunk_err: {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
      query = NULL;
      if (fin_rc != C_ORM_OK) {
        rc = fin_rc;
      }
    }
    cleanup_parents:
      c_orm_string_builder_free(sb);
      for (i = 0; i < parents_count; ++i) {
        void *p_ptr = (char *)parents_data + (i * meta->struct_size);
        c_orm_api_api_single_rel_cleanup_free(p_ptr, rel);
        c_orm_columns_free(meta, p_ptr);
      }
      c_orm_system_free(out_arr->data);
      out_arr->data = NULL;
      out_arr->length = 0;
      out_arr->capacity = 0;
      LOG_DEBUG("c_orm_find_all_with_relation: exit");
      return rc;
    }
  }

  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_find_all_with_relation: exit");
    return rc;
  }
}
#ifdef C_ORM_TEST_ALLOCATOR
C_ORM_EXPORT int c_orm_mock_find_relation_meta_countdown = -1;
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Find relation metadata by field name.
 * @param meta Table metadata.
 * @param rel_name Field name of the relation.
 * @param out_rel Pointer to receive found relation meta pointer.
 * @return C_ORM_OK if found, error otherwise.
 */
c_orm_error_t
c_orm_api_find_relation_meta(const c_orm_table_meta_t *meta,
                             const char *rel_name,
                             const c_orm_relation_meta_t **out_rel) {
  size_t i;
  *out_rel = NULL;
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_find_relation_meta_countdown >= 0) {
    if (c_orm_mock_find_relation_meta_countdown == 0) {
      c_orm_mock_find_relation_meta_countdown = -1;
      return C_ORM_ERROR_NOT_FOUND;
    }
    c_orm_mock_find_relation_meta_countdown--;
  }
#endif
  for (i = 0; i < meta->num_relations; ++i) {
    if (strcmp(meta->relations[i].field_name, rel_name) == 0) {
      *out_rel = &meta->relations[i];
      return C_ORM_OK;
    }
  }
  return C_ORM_ERROR_NOT_FOUND;
}

/**
 * @brief Find a single record by its primary key, and eager-load multiple
 * nested relationships.
 *
 * @param db Database connection.
 * @param meta Table metadata for the parent struct.
 * @param id_val Primary key value of the parent struct.
 * @param relation_paths An array of dot-separated relationship paths (e.g.
 * "posts.comments").
 * @param num_paths Number of paths in the array.
 * @param out_struct Pointer to the parent struct to hydrate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_with_relations_int32(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, int32_t id_val,
    const char **relation_paths, size_t num_paths, void *out_struct) {
  c_orm_error_t rc;
  size_t i;
  size_t r;
  unsigned long preloaded_mask = 0UL;
  char first_rel[64];

  LOG_DEBUG("c_orm_find_with_relations_int32: entry");
  if (!db || !meta || !relation_paths || !out_struct) {
    LOG_DEBUG("c_orm_find_with_relations_int32: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_with_relations_int32: exit");
    return rc;
  }

  for (r = 0; r < meta->num_relations; ++r) {
    if (c_orm_api_api_calc_rel_is_loaded(out_struct, &meta->relations[r])) {
      unsigned long rbit = (unsigned long)(r < sizeof(unsigned long) * 8U) *
                           (1UL << (r & (sizeof(unsigned long) * 8U - 1U)));
      preloaded_mask |= rbit;
    }
  }

  /* Baseline parent fetch */
  rc = c_orm_find_by_id_int32(db, meta, id_val, out_struct);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_with_relations_int32: exit");
    return rc;
  }

  /* Iterative lazy load to simulate eager mapping recursively */
  for (i = 0; i < num_paths; i++) {
    const char *path = relation_paths[i];
    const char *dot = strchr(path, '.');
    const c_orm_relation_meta_t *rel = NULL;

    if (dot) {
      size_t len = (size_t)(dot - path);
      if (len >= sizeof(first_rel))
        len = sizeof(first_rel) - 1;
      rc = C_ORM_STRNCPY(first_rel, sizeof(first_rel), path, len);
      if (rc != C_ORM_OK)
        goto cleanup_with_rels;
      first_rel[len] = '\0';
    } else {
      rc = C_ORM_STRCPY(first_rel, sizeof(first_rel), path);
      if (rc != C_ORM_OK)
        goto cleanup_with_rels;
    }

    rc = c_orm_lazy_load(db, meta, out_struct, first_rel);
    if (rc != C_ORM_OK) {
      goto cleanup_with_rels;
    }

    /* Handle deep nesting */
    if (dot) {
      const char *nested_path = dot + 1;
      rc = c_orm_api_find_relation_meta(meta, first_rel, &rel);
      if (rc != C_ORM_OK) {
        goto cleanup_with_rels;
      }
      {
        void *target_data_ptr = (char *)out_struct + rel->data_offset;

        switch (rel->type) {
        case C_ORM_RELATION_ONE_TO_ONE:
        case C_ORM_RELATION_BELONGS_TO: {
          void *nested_obj = *(void **)target_data_ptr;
          if (nested_obj) {
            rc = c_orm_lazy_load(db, rel->target_meta, nested_obj, nested_path);
            if (rc != C_ORM_OK) {
              goto cleanup_with_rels;
            }
          }
          break;
        }
        default: {
          struct Generic_Array *arr = (struct Generic_Array *)target_data_ptr;
          size_t j;
          for (j = 0; j < arr->length; j++) {
            void *child_obj =
                (char *)arr->data + (j * rel->target_meta->struct_size);
            rc = c_orm_lazy_load(db, rel->target_meta, child_obj, nested_path);
            if (rc != C_ORM_OK) {
              goto cleanup_with_rels;
            }
          }
          break;
        }
        }
      }
    }
  }

  LOG_DEBUG("c_orm_find_with_relations_int32: exit");
  return C_ORM_OK;

cleanup_with_rels:
  for (r = 0; r < meta->num_relations; ++r) {
    unsigned long rbit = (unsigned long)(r < sizeof(unsigned long) * 8U) *
                         (1UL << (r & (sizeof(unsigned long) * 8U - 1U)));
    if ((preloaded_mask & rbit) == 0UL) {
      c_orm_api_api_single_rel_cleanup_free(out_struct, &meta->relations[r]);
    }
  }
  c_orm_columns_free(meta, out_struct);
  LOG_DEBUG("c_orm_find_with_relations_int32: exit");
  return rc;
}

/**
 * @brief Find all records, and eager-load multiple nested relationships.
 *
 * @param db Database connection.
 * @param meta Table metadata for the parent struct.
 * @param relation_paths An array of dot-separated relationship paths (e.g.
 * "posts.comments").
 * @param num_paths Number of paths in the array.
 * @param out_array Pointer to an array of parent structs to hydrate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_all_with_relations(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, const char **relation_paths,
    size_t num_paths, void *out_array) {
  c_orm_error_t rc;

  struct Generic_Array *arr;
  size_t i, p;

  LOG_DEBUG("c_orm_find_all_with_relations: entry");
  if (!db || !meta || !relation_paths || !out_array) {
    LOG_DEBUG("c_orm_find_all_with_relations: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_all_with_relations: exit");
    return rc;
  }

  arr = (struct Generic_Array *)out_array;
  {
    int had_caller_buf = (arr->data != NULL) ? 1 : 0;
    unsigned long row0_pre_mask = 0UL;
    size_t r;
    char cur_first_rel[64];

    if ((had_caller_buf * (arr->length > 0)) != 0) {
      for (r = 0; r < meta->num_relations; ++r) {
        if (c_orm_api_api_calc_rel_is_loaded(arr->data, &meta->relations[r])) {
          unsigned long rbit = (unsigned long)(r < sizeof(unsigned long) * 8U) *
                               (1UL << (r & (sizeof(unsigned long) * 8U - 1U)));
          row0_pre_mask |= rbit;
        }
      }
    }

    rc = c_orm_find_all(db, meta, out_array);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_find_all_with_relations: exit");
      return rc;
    }

    for (i = 0; i < arr->length; i++) {
      void *parent_obj = (char *)arr->data + (i * meta->struct_size);
      for (p = 0; p < num_paths; p++) {
        const char *path = relation_paths[p];
        const char *dot = strchr(path, '.');

        if (dot) {
          size_t len = (size_t)(dot - path);
          if (len >= sizeof(cur_first_rel))
            len = sizeof(cur_first_rel) - 1;
          rc = C_ORM_STRNCPY(cur_first_rel, sizeof(cur_first_rel), path, len);
          if (rc != C_ORM_OK)
            goto cleanup_all_with_rels;
          cur_first_rel[len] = '\0';
        } else {
          rc = C_ORM_STRCPY(cur_first_rel, sizeof(cur_first_rel), path);
          if (rc != C_ORM_OK)
            goto cleanup_all_with_rels;
        }

        rc = c_orm_lazy_load(db, meta, parent_obj, cur_first_rel);
        if (rc != C_ORM_OK) {
          goto cleanup_all_with_rels;
        }

        if (dot) {
          const char *nested_path = dot + 1;
          const c_orm_relation_meta_t *rel = NULL;
          rc = c_orm_api_find_relation_meta(meta, cur_first_rel, &rel);
          if (rc != C_ORM_OK) {
            goto cleanup_all_with_rels;
          }
          {
            void *target_data_ptr = (char *)parent_obj + rel->data_offset;

            switch (rel->type) {
            case C_ORM_RELATION_ONE_TO_ONE:
            case C_ORM_RELATION_BELONGS_TO: {
              void *nested_obj = *(void **)target_data_ptr;
              if (nested_obj) {
                rc = c_orm_lazy_load(db, rel->target_meta, nested_obj,
                                     nested_path);
                if (rc != C_ORM_OK) {
                  goto cleanup_all_with_rels;
                }
              }
              break;
            }
            default: {
              struct Generic_Array *child_arr =
                  (struct Generic_Array *)target_data_ptr;
              size_t j;
              for (j = 0; j < child_arr->length; j++) {
                void *child_obj = (char *)child_arr->data +
                                  (j * rel->target_meta->struct_size);
                rc = c_orm_lazy_load(db, rel->target_meta, child_obj,
                                     nested_path);
                if (rc != C_ORM_OK) {
                  goto cleanup_all_with_rels;
                }
              }
              break;
            }
            }
          }
        }
      }
    }

    LOG_DEBUG("c_orm_find_all_with_relations: exit");
    return C_ORM_OK;

  cleanup_all_with_rels:
    for (i = 0; i < arr->length; ++i) {
      void *p_obj = (char *)arr->data + (i * meta->struct_size);
      unsigned long pmask = (i == 0U) ? row0_pre_mask : 0UL;
      for (r = 0; r < meta->num_relations; ++r) {
        unsigned long rbit = (unsigned long)(r < sizeof(unsigned long) * 8U) *
                             (1UL << (r & (sizeof(unsigned long) * 8U - 1U)));
        if ((pmask & rbit) == 0UL) {
          c_orm_api_api_single_rel_cleanup_free(p_obj, &meta->relations[r]);
        }
      }
      c_orm_columns_free(meta, p_obj);
    }
    c_orm_system_free(arr->data);
    arr->data = NULL;
    arr->length = 0;
    arr->capacity = 0;
    LOG_DEBUG("c_orm_find_all_with_relations: exit");
    return rc;
  }
}
