/**
 * @file c_orm_api_relations.c
 * @brief Lazy relationship loading, N+1 batch resolution, relation memory
 * teardown, and attach/detach/sync graph mutators.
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
 * @brief Compares two variants for equality across integer and string keys.
 * @param a First variant.
 * @param b Second variant.
 * @return 1 when equal, 0 otherwise.
 */
static int api_calc_variant_eq(const cdd_c_variant_t *a,
                               const cdd_c_variant_t *b) {
  if (a->type != b->type) {
    return 0;
  }
  if (a->type == CDD_C_VARIANT_TYPE_INT) {
    return (a->value.i_val == b->value.i_val) ? 1 : 0;
  }
  if (a->type == CDD_C_VARIANT_TYPE_STRING) {
    return (strcmp(a->value.s_val, b->value.s_val) == 0) ? 1 : 0;
  }
  return 0;
}

/**
 * @brief Resolves N+1 relationship queries across a `Generic_Array` of parent
 * structs using batched `WHERE fk IN (...)` execution.
 *
 * @param db Database connection.
 * @param array Pointer to the array to inspect for unhydrated relations.
 * @param meta The table metadata containing relation offsets.
 * @param target_relation The specific relation index to resolve via bulk IN
 * query.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_resolve_n_plus_one(
    c_orm_db_t *db, void *array, const c_orm_table_meta_t *meta,
    size_t target_relation) {
  c_orm_error_t rc;
  struct Generic_Array *parent_arr;
  const c_orm_relation_meta_t *rel;
  const c_orm_column_meta_t *parent_key_col = NULL;
  size_t i;
  int is_pg;
  int bind_idx = 1;
  int has_row = 0;
  int any_attached = 0;
  c_orm_string_builder_t *sb = NULL;
  const char *sql_str = NULL;
  c_orm_query_t *query = NULL;
  void *child_buf = NULL;
  unsigned char *pre_loaded = NULL;

  LOG_DEBUG("c_orm_resolve_n_plus_one: entry");
  if (!db || !array || !meta) {
    return C_ORM_ERROR_MEMORY;
  }
  if (target_relation >= meta->num_relations) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  parent_arr = (struct Generic_Array *)array;
  if (parent_arr->length == 0 || !parent_arr->data) {
    return C_ORM_OK;
  }
  rel = &meta->relations[target_relation];
  if (!rel->target_meta) {
    return C_ORM_ERROR_UNKNOWN;
  }

  rc = c_orm_system_calloc(parent_arr->length, sizeof(unsigned char),
                           (void **)&pre_loaded);
  if (rc != C_ORM_OK) {
    return rc;
  }
  for (i = 0; i < parent_arr->length; ++i) {
    const void *p_obj =
        (const char *)parent_arr->data + (i * meta->struct_size);
    pre_loaded[i] = (unsigned char)c_orm_api_api_calc_rel_is_loaded(p_obj, rel);
  }

  if (rel->type != C_ORM_RELATION_ONE_TO_ONE &&
      rel->type != C_ORM_RELATION_ONE_TO_MANY) {
    for (i = 0; i < parent_arr->length; ++i) {
      void *p_obj = (char *)parent_arr->data + (i * meta->struct_size);
      rc = c_orm_load_relation(db, p_obj, meta, target_relation);
      if (rc != C_ORM_OK) {
        size_t k;
        for (k = 0; k < i; ++k) {
          if (!pre_loaded[k]) {
            c_orm_api_api_single_rel_cleanup_free(
                (char *)parent_arr->data + (k * meta->struct_size), rel);
          }
        }
        c_orm_system_free(pre_loaded);
        return rc;
      }
    }
    c_orm_system_free(pre_loaded);
    return C_ORM_OK;
  }

  for (i = 0; i < meta->num_columns; ++i) {
    if (rel->local_key && strcmp(meta->columns[i].name, rel->local_key) == 0) {
      parent_key_col = &meta->columns[i];
      break;
    }
  }
  if (!parent_key_col || !rel->foreign_key) {
    c_orm_system_free(pre_loaded);
    return C_ORM_ERROR_UNKNOWN;
  }

  is_pg = (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0;
  rc = c_orm_string_builder_init(&sb);
  if (rc != C_ORM_OK) {
    c_orm_system_free(pre_loaded);
    return rc;
  }
  {
    const char *hdr[5];
    size_t k;
    hdr[0] = "SELECT * FROM ";
    hdr[1] = rel->target_meta->name;
    hdr[2] = " WHERE ";
    hdr[3] = rel->foreign_key;
    hdr[4] = " IN (";
    for (k = 0; k < 5; ++k) {
      rc = c_orm_string_builder_append(sb, hdr[k]);
      if (rc != C_ORM_OK) {
        goto resolve_sb_err;
      }
    }
  }
  for (i = 0; i < parent_arr->length; ++i) {
    if (i > 0) {
      rc = c_orm_string_builder_append(sb, ", ");
      if (rc != C_ORM_OK) {
        goto resolve_sb_err;
      }
    }
    rc = c_orm_append_placeholder(sb, is_pg, i + 1);
    if (rc != C_ORM_OK) {
      goto resolve_sb_err;
    }
  }
  rc = c_orm_string_builder_append(sb, ")");
  if (rc != C_ORM_OK) {
    goto resolve_sb_err;
  }
  rc = c_orm_string_builder_get(sb, &sql_str);
  if (rc != C_ORM_OK) {
    goto resolve_sb_err;
  }

  rc = c_orm_prepare_cached(db, sql_str, &query);
  if (rc != C_ORM_OK) {
    goto resolve_sb_err;
  }
  c_orm_string_builder_free(sb);
  sb = NULL;

  for (i = 0; i < parent_arr->length; ++i) {
    const void *p_obj =
        (const char *)parent_arr->data + (i * meta->struct_size);
    rc = c_orm_api_bind_single_col(db, query, parent_key_col, p_obj, &bind_idx);
    if (rc != C_ORM_OK) {
      goto resolve_err;
    }
  }

  rc = c_orm_system_calloc(1, rel->target_meta->struct_size, &child_buf);
  if (rc != C_ORM_OK) {
    goto resolve_err;
  }

  for (;;) {
    cdd_c_variant_t child_fk;
    int attached = 0;
    rc = db->vtable->step(query, &has_row);
    if (rc != C_ORM_OK) {
      goto resolve_err;
    }
    if (!has_row) {
      break;
    }
    memset(child_buf, 0, rel->target_meta->struct_size);
    rc = c_orm_hydrate_row(db, query, rel->target_meta, child_buf);
    if (rc != C_ORM_OK) {
      goto resolve_err;
    }
    rc = c_orm_get_field_value(rel->target_meta, child_buf, rel->foreign_key,
                               &child_fk);
    if (rc != C_ORM_OK) {
      c_orm_api_api_row_cleanup_free(rel->target_meta, child_buf);
      goto resolve_err;
    }
    for (i = 0; i < parent_arr->length && !attached; ++i) {
      void *p_obj = (char *)parent_arr->data + (i * meta->struct_size);
      cdd_c_variant_t p_pk;
      int eq = 0;
      rc = c_orm_get_field_value(meta, p_obj, rel->local_key, &p_pk);
      if (rc != C_ORM_OK) {
        c_orm_api_api_row_cleanup_free(rel->target_meta, child_buf);
        cdd_c_variant_free(&child_fk);
        goto resolve_err;
      }
      eq = api_calc_variant_eq(&p_pk, &child_fk);
      cdd_c_variant_free(&p_pk);
      if (eq) {
        void *data_ptr = (char *)p_obj + rel->data_offset;
        if (rel->type == C_ORM_RELATION_ONE_TO_ONE) {
          void *slot = NULL;
          if (!*(void **)data_ptr) {
            rc = c_orm_system_malloc(rel->target_meta->struct_size, &slot);
            if (rc != C_ORM_OK) {
              c_orm_api_api_row_cleanup_free(rel->target_meta, child_buf);
              cdd_c_variant_free(&child_fk);
              goto resolve_err;
            }
            memcpy(slot, child_buf, rel->target_meta->struct_size);
            *(void **)data_ptr = slot;
            attached = 1;
            any_attached = 1;
          }
        } else {
          struct Generic_Array *carr = (struct Generic_Array *)data_ptr;
          if (carr->length >= carr->capacity) {
            void *new_items = NULL;
            size_t new_cap = carr->capacity == 0 ? 2 : carr->capacity * 2;
            rc = c_orm_system_realloc(carr->data,
                                      new_cap * rel->target_meta->struct_size,
                                      &new_items);
            if (rc != C_ORM_OK) {
              c_orm_api_api_row_cleanup_free(rel->target_meta, child_buf);
              cdd_c_variant_free(&child_fk);
              goto resolve_err;
            }
            carr->data = new_items;
            carr->capacity = new_cap;
          }
          memcpy((char *)carr->data +
                     (carr->length * rel->target_meta->struct_size),
                 child_buf, rel->target_meta->struct_size);
          carr->length++;
          attached = 1;
          any_attached = 1;
        }
      }
    }
    if (!attached) {
      c_orm_api_api_row_cleanup_free(rel->target_meta, child_buf);
    }
    cdd_c_variant_free(&child_fk);
  }

  c_orm_system_free(child_buf);
  child_buf = NULL;
  rc = c_orm_finalize_cached(db, query);
  query = NULL;
  if (rc != C_ORM_OK) {
    goto resolve_cleanup_attached;
  }
  for (i = 0; i < parent_arr->length; ++i) {
    void *p_obj = (char *)parent_arr->data + (i * meta->struct_size);
    c_orm_lazy_load_context_t *lctx = NULL;
    int has_lctx = 0;
    rc = c_orm_api_api_rel_lazy_ctx(p_obj, rel, &lctx, &has_lctx);
    if (has_lctx) {
      lctx->is_loaded = 1;
    }
  }
  c_orm_system_free(pre_loaded);
  return rc;

resolve_sb_err:
  c_orm_string_builder_free(sb);
  c_orm_system_free(pre_loaded);
  return rc;

resolve_err: {
  c_orm_error_t fin_rc;
  c_orm_system_free(child_buf);
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    rc = fin_rc;
  }
}
resolve_cleanup_attached:
  if (any_attached) {
    for (i = 0; i < parent_arr->length; ++i) {
      if (!pre_loaded[i]) {
        void *p_obj = (char *)parent_arr->data + (i * meta->struct_size);
        void *data_ptr = (char *)p_obj + rel->data_offset;
        c_orm_lazy_load_context_t *lctx = NULL;
        int has_lctx = 0;
        c_orm_error_t lrc =
            c_orm_api_api_rel_lazy_ctx(p_obj, rel, &lctx, &has_lctx);
        rc = (c_orm_error_t)((rc != C_ORM_OK) * (int)rc +
                             (rc == C_ORM_OK) * (int)lrc);
        if (rel->type == C_ORM_RELATION_ONE_TO_ONE) {
          void *ptr = *(void **)data_ptr;
          if (ptr) {
            c_orm_api_api_row_cleanup_free(rel->target_meta, ptr);
            c_orm_system_free(ptr);
            *(void **)data_ptr = NULL;
          }
        } else {
          struct Generic_Array *carr = (struct Generic_Array *)data_ptr;
          c_orm_api_api_array_cleanup_free(rel->target_meta, carr);
        }
        if (has_lctx) {
          lctx->is_loaded = 0;
        }
      }
    }
  }
  c_orm_system_free(pre_loaded);
  return rc;
}
/**
 * @brief Manually trigger lazy loading for a specific relation.
 *
 * @param db Database connection.
 * @param obj The object containing the lazy load context.
 * @param meta Metadata for the table containing the relation.
 * @param target_relation Index of the relation to load.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_load_relation(c_orm_db_t *db, void *obj,
                                               const c_orm_table_meta_t *meta,
                                               size_t target_relation) {
  LOG_DEBUG("c_orm_load_relation: entry");
  LOG_DEBUG("c_orm_load_relation: exit");
  return c_orm_load_relation_ext(db, obj, meta, target_relation, 0, 0);
}

/**
 * @brief Manually trigger paginated lazy loading for a specific relation.
 *
 * @param db Database connection.
 * @param obj The object containing the lazy load context.
 * @param meta Metadata for the table containing the relation.
 * @param target_relation Index of the relation to load.
 * @param limit Maximum rows to return (0 for unlimited).
 * @param offset Number of rows to skip.
 * @return C_ORM_OK on success.
 */
/**
 * @brief Combines two `c_orm_error_t` status codes branchlessly, keeping the
 * first non-`C_ORM_OK` error.
 * @param acc Accumulated error code.
 * @param step Next step error code.
 * @return First non-`C_ORM_OK` error code, or `C_ORM_OK`.
 */
static c_orm_error_t api_chain_err(c_orm_error_t acc, c_orm_error_t step) {
  return (c_orm_error_t)((acc != C_ORM_OK) * (int)acc +
                         (acc == C_ORM_OK) * (int)step);
}

/**
 * @brief Fluent AST builder for Many-to-Many join relation queries.
 * @param q Fluent AST query builder.
 * @param select_str Projection list string.
 * @param table_name Target table name.
 * @param join_table Pivot table name.
 * @param join_cond Join ON SQL condition.
 * @param join_local_key Pivot FK column matching parent PK.
 * @param local_val_str Serialized parent PK value.
 * @param is_string Non-zero if string literal.
 * @return C_ORM_OK on success, or first step error code.
 */
static c_orm_error_t
api_fluent_m2m_chain(c_orm_ast_query_t *q, const char *select_str,
                     const char *table_name, const char *join_table,
                     const char *join_cond, const char *join_local_key,
                     const char *local_val_str, int is_string) {
  c_orm_ast_node_t *raw_join = NULL;
  c_orm_ast_node_t *eq_where = NULL;
  c_orm_error_t rc = q->raw(q, join_cond, &raw_join);
  rc = api_chain_err(
      rc, q->eq(q, join_local_key, local_val_str, is_string, &eq_where));
  rc = api_chain_err(rc, q->select_(q, select_str));
  rc = api_chain_err(rc, q->from(q, table_name));
  rc = api_chain_err(rc, q->join(q, join_table, "INNER", raw_join));
  return api_chain_err(rc, q->where(q, eq_where));
}

/**
 * @brief Fluent AST builder for direct FK relation queries.
 * @param q Fluent AST query builder.
 * @param table_name Target table name.
 * @param fk_col Target FK column name.
 * @param local_val_str Serialized parent key value.
 * @param is_string Non-zero if string literal.
 * @return C_ORM_OK on success, or first step error code.
 */
static c_orm_error_t api_fluent_fk_chain(c_orm_ast_query_t *q,
                                         const char *table_name,
                                         const char *fk_col,
                                         const char *local_val_str,
                                         int is_string) {
  c_orm_ast_node_t *eq_where = NULL;
  c_orm_error_t rc = q->eq(q, fk_col, local_val_str, is_string, &eq_where);
  rc = api_chain_err(rc, q->select_(q, "*"));
  rc = api_chain_err(rc, q->from(q, table_name));
  return api_chain_err(rc, q->where(q, eq_where));
}

/**
 * @brief Appends a raw SQL `AND` filter expression to `q`.
 * @param q Fluent AST query builder.
 * @param expr Raw SQL condition string.
 * @return C_ORM_OK on success, or first step error code.
 */
static c_orm_error_t api_fluent_and_raw(c_orm_ast_query_t *q,
                                        const char *expr) {
  c_orm_ast_node_t *raw_node = NULL;
  c_orm_error_t rc = q->raw(q, expr, &raw_node);
  return api_chain_err(rc, q->and_where(q, raw_node));
}

C_ORM_EXPORT c_orm_error_t c_orm_load_relation_ext(
    c_orm_db_t *db, void *obj, const c_orm_table_meta_t *meta,
    size_t target_relation, size_t limit, size_t offset) {
  c_orm_error_t rc;
  c_orm_error_t ast_rc = C_ORM_OK;

  const c_orm_relation_meta_t *rel;
  void *context_ptr;
  c_orm_lazy_load_context_t *ctx;
  int has_ctx = 0;
  const c_orm_table_meta_t *target_meta;
  size_t i;
  char local_val_str[256];
  int is_string = 0;
  c_orm_ast_query_t *q;
  void *target_data_ptr;

  LOG_DEBUG("c_orm_load_relation_ext: entry");
  if (!db || !obj || !meta) {
    LOG_DEBUG("c_orm_load_relation_ext: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_load_relation_ext: exit");
    return rc;
  }
  if (target_relation >= meta->num_relations) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_load_relation_ext: exit");
    return rc;
  }

  rel = &meta->relations[target_relation];
  context_ptr = (char *)obj + rel->struct_offset;
  rc = c_orm_api_api_rel_lazy_ctx(obj, rel, &ctx, &has_ctx);

  if (c_orm_api_api_calc_rel_is_loaded(obj, rel) && limit == 0 && offset == 0) {
    {
      LOG_DEBUG("c_orm_load_relation_ext: exit");
      return rc;
    } /* Already loaded */
  }

  target_meta = rel->target_meta;
  if (!target_meta) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_load_relation_ext: exit");
    return rc;
  }

  local_val_str[0] = '\0';
  for (i = 0; i < meta->num_columns; i++) {
    if (strcmp(meta->columns[i].name, rel->local_key) == 0) {
      switch (meta->columns[i].type) {
      case C_ORM_TYPE_INT32:
      case C_ORM_TYPE_INT64: {
        int64_t val = 0;
        if (c_orm_api_get_int_field(meta, obj, rel->local_key, &val) !=
            C_ORM_OK) {
          rc = C_ORM_OK;
          LOG_DEBUG("c_orm_load_relation_ext: exit");
          return rc;
        }
        rc = C_ORM_SPRINTF(local_val_str, sizeof(local_val_str),
                           C_ORM_INT64_FORMAT, (c_orm_int64_t)val);
        if (rc != C_ORM_OK)
          return rc;
        break;
      }
      case C_ORM_TYPE_STRING: {
        void *field_ptr = (char *)obj + meta->columns[i].offset;
        const char *s = *(const char **)field_ptr;
        if (!s) {
          rc = C_ORM_OK;
          LOG_DEBUG("c_orm_load_relation_ext: exit");
          return rc;
        } /* Nullable FK string is null, relation is inherently
empty */
        rc = C_ORM_STRCPY(local_val_str, sizeof(local_val_str), s);
        if (rc != C_ORM_OK)
          return rc;
        is_string = 1;
        break;
      }
      default: {
        rc = C_ORM_ERROR_UNKNOWN;
        LOG_DEBUG("c_orm_load_relation_ext: exit");
        return rc;
      }
      }
      break;
    }
  }

  if (local_val_str[0] == '\0') {
    {
      rc = C_ORM_ERROR_NOT_FOUND;
      LOG_DEBUG("c_orm_load_relation_ext: exit");
      return rc;
    }
  }

  rc = c_orm_query_new(&q);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_load_relation_ext: exit");
    return rc;
  }

  if (rel->type == C_ORM_RELATION_MANY_TO_MANY ||
      rel->type == C_ORM_RELATION_HAS_MANY_THROUGH) {
    char select_str[256];
    char join_cond[256];
    const char *target_pk = NULL;
    size_t k;

    for (k = 0; k < target_meta->num_columns; ++k) {
      if (target_meta->columns[k].is_pk) {
        target_pk = target_meta->columns[k].name;
        break;
      }
    }
    if (!target_pk || !rel->join_table || !rel->join_local_key ||
        !rel->join_foreign_key) {
      rc = C_ORM_ERROR_UNKNOWN;
      goto cleanup;
    }

    rc = C_ORM_SPRINTF(select_str, sizeof(select_str), "%s.*",
                       target_meta->name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    if (rel->type == C_ORM_RELATION_HAS_MANY_THROUGH) {
      rc = C_ORM_SPRINTF(join_cond, sizeof(join_cond), "%s.%s = %s.%s",
                         target_meta->name, rel->foreign_key, rel->join_table,
                         rel->join_foreign_key);
    } else {
      rc = C_ORM_SPRINTF(join_cond, sizeof(join_cond), "%s.%s = %s.%s",
                         target_meta->name, target_pk, rel->join_table,
                         rel->join_foreign_key);
    }
    if (rc != C_ORM_OK) {
      goto cleanup;
    }

    ast_rc = api_fluent_m2m_chain(
        q, select_str, target_meta->name, rel->join_table, join_cond,
        rel->join_local_key, local_val_str, is_string);
  } else {
    ast_rc = api_fluent_fk_chain(q, target_meta->name, rel->foreign_key,
                                 local_val_str, is_string);
  }

  if (rel->custom_filter && rel->custom_filter[0]) {
    ast_rc = api_chain_err(ast_rc, api_fluent_and_raw(q, rel->custom_filter));
  }
  if (rel->soft_delete_aware) {
    char soft_delete_cond[64];
    rc = C_ORM_SPRINTF(soft_delete_cond, sizeof(soft_delete_cond),
                       "%s.deleted_at IS NULL", target_meta->name);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    ast_rc = api_chain_err(ast_rc, api_fluent_and_raw(q, soft_delete_cond));
  }
  if (rel->order_by && rel->order_by[0]) {
    int is_desc = 0;
    char order_col[64];
    const char *desc_pos = strstr(rel->order_by, " DESC");
    if (!desc_pos)
      desc_pos = strstr(rel->order_by, " desc");
    if (desc_pos) {
      is_desc = 1;
      rc = C_ORM_STRNCPY(order_col, sizeof(order_col), rel->order_by,
                         (size_t)(desc_pos - rel->order_by));
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      order_col[(size_t)(desc_pos - rel->order_by)] = '\0';
    } else {
      const char *asc_pos = strstr(rel->order_by, " ASC");
      if (!asc_pos)
        asc_pos = strstr(rel->order_by, " asc");
      if (asc_pos) {
        rc = C_ORM_STRNCPY(order_col, sizeof(order_col), rel->order_by,
                           (size_t)(asc_pos - rel->order_by));
        if (rc != C_ORM_OK) {
          goto cleanup;
        }
        order_col[(size_t)(asc_pos - rel->order_by)] = '\0';
      } else {
        rc = C_ORM_STRCPY(order_col, sizeof(order_col), rel->order_by);
        if (rc != C_ORM_OK) {
          goto cleanup;
        }
      }
    }
    ast_rc = api_chain_err(ast_rc, q->order_by(q, order_col, is_desc));
  }

  if (limit > 0) {
    ast_rc = api_chain_err(ast_rc, q->limit(q, limit));
  }
  if (offset > 0) {
    ast_rc = api_chain_err(ast_rc, q->offset(q, offset));
  }

  target_data_ptr =
      (char *)context_ptr + (rel->data_offset - rel->struct_offset);

  if (rel->type == C_ORM_RELATION_ONE_TO_ONE ||
      rel->type == C_ORM_RELATION_BELONGS_TO) {
    void *new_struct = NULL;
    int had_prev_loaded = (ctx && ctx->is_loaded) ? 1 : 0;
    void *old_struct = had_prev_loaded ? *(void **)target_data_ptr : NULL;
    ast_rc = api_chain_err(ast_rc, q->limit(q, 1));
    if (ast_rc != C_ORM_OK) {
      rc = ast_rc;
      goto cleanup;
    }
    rc = c_orm_system_calloc(1, target_meta->struct_size, &new_struct);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_load_relation_ext: OOM");
      goto cleanup;
    }

    rc = c_orm_query_fetch_one(db, q, target_meta, new_struct);
    if (rc != C_ORM_OK) {
      c_orm_api_api_row_cleanup_free(target_meta, new_struct);
      c_orm_system_free(new_struct);
      if (rc == C_ORM_ERROR_NOT_FOUND) {
        if (old_struct) {
          c_orm_api_api_row_cleanup_free(target_meta, old_struct);
          c_orm_system_free(old_struct);
        }
        *(void **)target_data_ptr = NULL;
        rc = C_ORM_OK;
      }
      goto cleanup;
    }
    if (old_struct) {
      c_orm_api_api_row_cleanup_free(target_meta, old_struct);
      c_orm_system_free(old_struct);
    }
    *(void **)target_data_ptr = new_struct;
    if (ctx) {
      ctx->is_loaded = 1;
    }
  } else {
    if (ast_rc != C_ORM_OK) {
      rc = ast_rc;
      goto cleanup;
    }
    if (limit > 0 || offset > 0) {
      struct Generic_Array *arr = (struct Generic_Array *)target_data_ptr;
      size_t j;
      for (j = 0; j < arr->length; ++j) {
        c_orm_api_api_row_cleanup_free(
            target_meta, (char *)arr->data + (j * target_meta->struct_size));
      }
      arr->length = 0;
    }

    rc = c_orm_query_fetch_all(db, q, target_meta, target_data_ptr);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    if (ctx) {
      ctx->is_loaded = 1;
    }
  }
  rc = C_ORM_OK;

cleanup:
  c_orm_query_free(q);
  LOG_DEBUG("c_orm_load_relation_ext: exit");
  return rc;
}

/**
 * @brief Recursively free dynamically allocated memory associated with loaded
 * relationships.
 *
 * Handles cleaning up nested lazy/eager loaded elements ensuring no memory
 * leaks occur. Does not free the root `obj` pointer itself, nor does it free
 * basic string columns.
 *
 * @param meta Metadata for the table containing the relations.
 * @param obj The pointer to the structure.
 * @return C_ORM_OK on success.
 */
/**
 * @brief Internal infallible helper to recursively release loaded relation
 * allocations.
 *
 * @param meta Metadata for the table containing the relations.
 * @param obj Pointer to the structure instance.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_relations_free(const c_orm_table_meta_t *meta, void *obj) {
  size_t i;
  for (i = 0; i < meta->num_relations; i++) {
    c_orm_api_api_single_rel_cleanup_free(obj, &meta->relations[i]);
  }
  return C_ORM_OK;
}

/**
 * @brief Recursively free dynamically allocated memory associated with loaded
 * relationships.
 *
 * Handles cleaning up nested lazy/eager loaded elements ensuring no memory
 * leaks occur. Does not free the root `obj` pointer itself, nor does it free
 * basic string columns.
 *
 * @param meta Metadata for the table containing the relations.
 * @param obj The pointer to the structure.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_free_relations(const c_orm_table_meta_t *meta,
                                                void *obj) {
  LOG_DEBUG("c_orm_free_relations: entry");
  if (!meta || !obj) {
    LOG_DEBUG("c_orm_free_relations: OOM");
    LOG_DEBUG("c_orm_free_relations: exit");
    return C_ORM_ERROR_MEMORY;
  }
  LOG_DEBUG("c_orm_free_relations: exit");
  return c_orm_relations_free(meta, obj);
}
/**
 * @brief Performs a paginated lazy load for a specific relationship.
 *
 * Appends LIMIT and OFFSET specifically useful for HasMany and ManyToMany.
 *
 * @param db Database connection.
 * @param parent_meta Metadata for the parent table/struct.
 * @param parent_obj Pointer to the parent object containing the relationship.
 * @param relation_name The name of the relationship field to load.
 * @param limit Maximum number of records to return.
 * @param offset Number of records to skip.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_lazy_load_paginated(
    c_orm_db_t *db, const c_orm_table_meta_t *parent_meta, void *parent_obj,
    const char *relation_name, size_t limit, size_t offset) {
  c_orm_error_t rc;
  const c_orm_relation_meta_t *rel = NULL;
  LOG_DEBUG("c_orm_lazy_load_paginated: entry");
  if (!db || !parent_meta || !parent_obj || !relation_name) {
    LOG_DEBUG("c_orm_lazy_load_paginated: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_lazy_load_paginated: exit");
    return rc;
  }

  rc = c_orm_api_find_relation_meta(parent_meta, relation_name, &rel);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_lazy_load_paginated: exit");
    return rc;
  }

  LOG_DEBUG("c_orm_lazy_load_paginated: exit");
  return c_orm_load_relation_ext(db, parent_obj, parent_meta,
                                 (size_t)(rel - parent_meta->relations), limit,
                                 offset);
}

/**
 * @brief Performs a lazy load for a specific relationship on a given object.
 *
 * @param db Database connection.
 * @param parent_meta Metadata for the parent table/struct.
 * @param parent_obj Pointer to the parent object containing the relationship
 * proxy.
 * @param relation_name The name of the relationship field to load.
 * @return C_ORM_OK on success, C_ORM_ERROR_NOT_FOUND if the target doesn't
 * exist.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_lazy_load(c_orm_db_t *db, const c_orm_table_meta_t *parent_meta,
                void *parent_obj, const char *relation_name) {
  c_orm_error_t rc;

  {
    LOG_DEBUG("c_orm_lazy_load: entry");
    rc = c_orm_lazy_load_paginated(db, parent_meta, parent_obj, relation_name,
                                   0, 0);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_lazy_load: exit");
    return rc;
  }
}

/**
 * @brief Resolves the pointer slot of a nullable INT32/INT64 field on `obj` if
 * that pointer is currently NULL, or sets `*out_slot = NULL` otherwise.
 * @param meta Table metadata.
 * @param obj Target struct instance.
 * @param field_name Column name.
 * @param out_slot Output pointer receiving the NULL pointer field slot or NULL.
 * @return C_ORM_OK.
 */
static c_orm_error_t api_nullable_null_int_slot(const c_orm_table_meta_t *meta,
                                                void *obj,
                                                const char *field_name,
                                                void ***out_slot) {
  size_t i;
  *out_slot = NULL;
  for (i = 0; i < meta->num_columns; ++i) {
    if (strcmp(meta->columns[i].name, field_name) == 0) {
      int is_int = (meta->columns[i].type == C_ORM_TYPE_INT32) +
                   (meta->columns[i].type == C_ORM_TYPE_INT64);
      if (((meta->columns[i].is_nullable != 0) * (is_int != 0)) != 0) {
        void **slot = (void **)(void *)((char *)obj + meta->columns[i].offset);
        if (*slot == NULL) {
          *out_slot = slot;
        }
      }
      break;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Attach a child object to a parent object's relationship.
 *
 * Supports One-to-Many and Many-to-Many.
 *
 * @param db Database connection.
 * @param parent_meta Metadata for the parent table/struct.
 * @param parent_obj Pointer to the parent object.
 * @param relation_name The name of the relationship field.
 * @param child_obj Pointer to the child object.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_attach(c_orm_db_t *db,
                                        const c_orm_table_meta_t *parent_meta,
                                        void *parent_obj,
                                        const char *relation_name,
                                        void *child_obj) {
  c_orm_error_t rc;

  size_t i;
  const c_orm_relation_meta_t *rel = NULL;

  LOG_DEBUG("c_orm_attach: entry");
  if (!db || !parent_meta || !parent_obj || !relation_name || !child_obj) {
    LOG_DEBUG("c_orm_attach: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_attach: exit");
    return rc;
  }

  for (i = 0; i < parent_meta->num_relations; ++i) {
    if (strcmp(parent_meta->relations[i].field_name, relation_name) == 0) {
      rel = &parent_meta->relations[i];
      break;
    }
  }

  if (!rel || !rel->target_meta) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_attach: exit");
    return rc;
  }

  if (rel->on_attach) {
    rc = rel->on_attach(parent_obj, child_obj, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_attach: exit");
      return rc;
    }
  }

  if (rel->type == C_ORM_RELATION_ONE_TO_MANY) {
    int64_t parent_pk = 0;
    void **fk_alloc_slot = NULL;
    c_orm_error_t slot_rc = api_nullable_null_int_slot(
        rel->target_meta, child_obj, rel->foreign_key, &fk_alloc_slot);
    rc = c_orm_api_get_int_field(parent_meta, parent_obj, rel->local_key,
                                 &parent_pk);
    rc = (c_orm_error_t)((slot_rc != C_ORM_OK) * (int)slot_rc +
                         (slot_rc == C_ORM_OK) * (int)rc);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_attach: exit");
      return rc;
    }

    rc = c_orm_api_set_int_field(rel->target_meta, child_obj, rel->foreign_key,
                                 parent_pk);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_attach: exit");
      return rc;
    }

    rc = c_orm_save(db, rel->target_meta, child_obj);
    if (((rc != C_ORM_OK) * (fk_alloc_slot != NULL)) != 0) {
      c_orm_system_free(*fk_alloc_slot);
      *fk_alloc_slot = NULL;
    }
    LOG_DEBUG("c_orm_attach: exit");
    return rc;
  } else if (rel->type == C_ORM_RELATION_MANY_TO_MANY) {
    char sql[512];
    c_orm_query_t *q;
    int64_t parent_pk = 0;
    int64_t child_pk = 0;
    int has_row;

    if (!rel->join_table || !rel->join_local_key || !rel->join_foreign_key) {
      rc = C_ORM_ERROR_UNKNOWN;
      LOG_DEBUG("c_orm_attach: exit");
      return rc;
    }

    rc = c_orm_api_get_int_field(parent_meta, parent_obj, rel->local_key,
                                 &parent_pk);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_attach: exit");
      return rc;
    }

    rc = c_orm_api_get_int_field(rel->target_meta, child_obj, rel->foreign_key,
                                 &child_pk);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_attach: exit");
      return rc;
    }

    rc = C_ORM_SPRINTF(sql, sizeof(sql),
                       "INSERT INTO %s (%s, %s) VALUES (?, ?)", rel->join_table,
                       rel->join_local_key, rel->join_foreign_key);
    if (rc != C_ORM_OK)
      return rc;
    rc = c_orm_prepare_cached(db, sql, &q);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_attach: exit");
      return rc;
    }

    rc = db->vtable->bind_int64(q, 1, parent_pk);
    if (rc != C_ORM_OK) {
      goto attach_m2m_err;
    }
    rc = db->vtable->bind_int64(q, 2, child_pk);
    if (rc != C_ORM_OK) {
      goto attach_m2m_err;
    }
    rc = db->vtable->step(q, &has_row);
    if (rc != C_ORM_OK) {
      goto attach_m2m_err;
    }
    LOG_DEBUG("c_orm_attach: exit");
    return c_orm_finalize_cached(db, q);

  attach_m2m_err: {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, q);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  }

  LOG_DEBUG("c_orm_attach: exit");
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Detach a child object from a parent object's relationship.
 *
 * Supports One-to-Many and Many-to-Many.
 *
 * @param db Database connection.
 * @param parent_meta Metadata for the parent table/struct.
 * @param parent_obj Pointer to the parent object.
 * @param relation_name The name of the relationship field.
 * @param child_obj Pointer to the child object.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_detach(c_orm_db_t *db,
                                        const c_orm_table_meta_t *parent_meta,
                                        void *parent_obj,
                                        const char *relation_name,
                                        void *child_obj) {
  c_orm_error_t rc;

  size_t i;
  const c_orm_relation_meta_t *rel = NULL;

  LOG_DEBUG("c_orm_detach: entry");
  if (!db || !parent_meta || !parent_obj || !relation_name || !child_obj) {
    LOG_DEBUG("c_orm_detach: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_detach: exit");
    return rc;
  }

  for (i = 0; i < parent_meta->num_relations; ++i) {
    if (strcmp(parent_meta->relations[i].field_name, relation_name) == 0) {
      rel = &parent_meta->relations[i];
      break;
    }
  }

  if (!rel || !rel->target_meta) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_detach: exit");
    return rc;
  }

  if (rel->on_detach) {
    rc = rel->on_detach(parent_obj, child_obj, db);
    if (rc != C_ORM_OK) {
      {
        LOG_DEBUG("c_orm_detach: exit");
        return rc;
      }
    }
  }

  if (rel->type == C_ORM_RELATION_ONE_TO_MANY) {
    /* To detach a ONE_TO_MANY, we set the child's FK to 0/NULL and save it */
    rc =
        c_orm_api_set_null_field(rel->target_meta, child_obj, rel->foreign_key);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_detach: exit");
      return rc;
    }

    LOG_DEBUG("c_orm_detach: exit");
    return c_orm_save(db, rel->target_meta, child_obj);
  } else if (rel->type == C_ORM_RELATION_MANY_TO_MANY) {
    char sql[512];
    c_orm_query_t *q;
    int64_t parent_pk = 0;
    int64_t child_pk = 0;
    int has_row;

    if (!rel->join_table || !rel->join_local_key || !rel->join_foreign_key) {
      rc = C_ORM_ERROR_UNKNOWN;
      LOG_DEBUG("c_orm_detach: exit");
      return rc;
    }

    rc = c_orm_api_get_int_field(parent_meta, parent_obj, rel->local_key,
                                 &parent_pk);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_detach: exit");
      return rc;
    }

    rc = c_orm_api_get_int_field(rel->target_meta, child_obj, rel->foreign_key,
                                 &child_pk);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_detach: exit");
      return rc;
    }

    rc = C_ORM_SPRINTF(
        sql, sizeof(sql), "DELETE FROM %s WHERE %s = ? AND %s = ?",
        rel->join_table, rel->join_local_key, rel->join_foreign_key);
    if (rc != C_ORM_OK)
      return rc;
    rc = c_orm_prepare_cached(db, sql, &q);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_detach: exit");
      return rc;
    }

    rc = db->vtable->bind_int64(q, 1, parent_pk);
    if (rc != C_ORM_OK) {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, q);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      return rc;
    }
    rc = db->vtable->bind_int64(q, 2, child_pk);
    if (rc != C_ORM_OK) {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, q);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      return rc;
    }

    rc = db->vtable->step(q, &has_row);
    if (rc != C_ORM_OK) {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, q);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      return rc;
    }
    LOG_DEBUG("c_orm_detach: exit");
    return c_orm_finalize_cached(db, q);
  }

  LOG_DEBUG("c_orm_detach: exit");
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Sync a parent object's relationship with an array of children.
 *
 * Replaces the entire set of related children for Many-to-Many and One-to-Many.
 *
 * @param db Database connection.
 * @param parent_meta Metadata for the parent table/struct.
 * @param parent_obj Pointer to the parent object.
 * @param relation_name The name of the relationship field.
 * @param children_array Pointer to the contiguous array of children structs.
 * @param num_children The number of children in the array.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_sync(
    c_orm_db_t *db, const c_orm_table_meta_t *parent_meta, void *parent_obj,
    const char *relation_name, void *children_array, size_t num_children) {
  c_orm_error_t rc;

  size_t i;
  const c_orm_relation_meta_t *rel = NULL;

  LOG_DEBUG("c_orm_sync: entry");
  if (!db || !parent_meta || !parent_obj || !relation_name ||
      (!children_array && num_children > 0)) {
    LOG_DEBUG("c_orm_sync: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_sync: exit");
    return rc;
  }

  for (i = 0; i < parent_meta->num_relations; ++i) {
    if (strcmp(parent_meta->relations[i].field_name, relation_name) == 0) {
      rel = &parent_meta->relations[i];
      break;
    }
  }

  if (!rel || !rel->target_meta) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_sync: exit");
    return rc;
  }

  if (rel->type == C_ORM_RELATION_ONE_TO_MANY) {
    char sql[512];
    c_orm_query_t *q;
    int64_t parent_pk = 0;
    int has_row;

    rc = c_orm_api_get_int_field(parent_meta, parent_obj, rel->local_key,
                                 &parent_pk);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    /* Unset all existing children's foreign keys */
    rc = C_ORM_SPRINTF(sql, sizeof(sql), "UPDATE %s SET %s = NULL WHERE %s = ?",
                       rel->target_meta->name, rel->foreign_key,
                       rel->foreign_key);
    if (rc != C_ORM_OK)
      return rc;
    rc = c_orm_prepare_cached(db, sql, &q);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    rc = db->vtable->bind_int64(q, 1, parent_pk);
    if (rc != C_ORM_OK) {
      goto sync_o2m_q_err;
    }
    rc = db->vtable->step(q, &has_row);
    if (rc != C_ORM_OK) {
      goto sync_o2m_q_err;
    }
    rc = c_orm_finalize_cached(db, q);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    /* Now set the new children's foreign keys */
    for (i = 0; i < num_children; i++) {
      void *child_obj =
          (char *)children_array + (i * rel->target_meta->struct_size);
      void **fk_alloc_slot = NULL;
      rc = api_nullable_null_int_slot(rel->target_meta, child_obj,
                                      rel->foreign_key, &fk_alloc_slot);
      rc = c_orm_api_set_int_field(rel->target_meta, child_obj,
                                   rel->foreign_key, parent_pk);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_sync: exit");
        return rc;
      }
      rc = c_orm_save(db, rel->target_meta, child_obj);
      if (rc != C_ORM_OK) {
        if (fk_alloc_slot) {
          c_orm_system_free(*fk_alloc_slot);
          *fk_alloc_slot = NULL;
        }
        LOG_DEBUG("c_orm_sync: exit");
        return rc;
      }
    }
    LOG_DEBUG("c_orm_sync: exit");
    return C_ORM_OK;

  sync_o2m_q_err: {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, q);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  } else if (rel->type == C_ORM_RELATION_MANY_TO_MANY) {
    char sql[512];
    c_orm_query_t *q;
    int64_t parent_pk = 0;
    int has_row;

    if (!rel->join_table || !rel->join_local_key || !rel->join_foreign_key) {
      rc = C_ORM_ERROR_UNKNOWN;
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    rc = c_orm_api_get_int_field(parent_meta, parent_obj, rel->local_key,
                                 &parent_pk);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    /* Delete all existing links */
    rc = C_ORM_SPRINTF(sql, sizeof(sql), "DELETE FROM %s WHERE %s = ?",
                       rel->join_table, rel->join_local_key);
    if (rc != C_ORM_OK)
      return rc;
    rc = c_orm_prepare_cached(db, sql, &q);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    rc = db->vtable->bind_int64(q, 1, parent_pk);
    if (rc != C_ORM_OK) {
      goto sync_m2m_err;
    }
    rc = db->vtable->step(q, &has_row);
    if (rc != C_ORM_OK) {
      goto sync_m2m_err;
    }
    rc = c_orm_finalize_cached(db, q);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    /* Insert new links */
    rc = C_ORM_SPRINTF(sql, sizeof(sql),
                       "INSERT INTO %s (%s, %s) VALUES (?, ?)", rel->join_table,
                       rel->join_local_key, rel->join_foreign_key);
    if (rc != C_ORM_OK)
      return rc;
    rc = c_orm_prepare_cached(db, sql, &q);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_sync: exit");
      return rc;
    }

    for (i = 0; i < num_children; i++) {
      int64_t child_pk = 0;
      void *child_obj =
          (char *)children_array + (i * rel->target_meta->struct_size);

      rc = c_orm_api_get_int_field(rel->target_meta, child_obj,
                                   rel->foreign_key, &child_pk);
      if (rc != C_ORM_OK) {
        goto sync_m2m_err;
      }

      rc = db->vtable->bind_int64(q, 1, parent_pk);
      if (rc != C_ORM_OK) {
        goto sync_m2m_err;
      }
      rc = db->vtable->bind_int64(q, 2, child_pk);
      if (rc != C_ORM_OK) {
        goto sync_m2m_err;
      }
      rc = db->vtable->step(q, &has_row);
      if (rc != C_ORM_OK) {
        goto sync_m2m_err;
      }
      rc = db->vtable->reset(q);
      if (rc != C_ORM_OK) {
        goto sync_m2m_err;
      }
    }
    rc = c_orm_finalize_cached(db, q);
    if (rc != C_ORM_OK)
      return rc;
    LOG_DEBUG("c_orm_sync: exit");
    return C_ORM_OK;

  sync_m2m_err: {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, q);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    LOG_DEBUG("c_orm_sync: exit");
    return rc;
  }
  }

  LOG_DEBUG("c_orm_sync: exit");
  return C_ORM_ERROR_UNKNOWN;
}
