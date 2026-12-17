/**
 * @file c_orm_api_reflection.c
 * @brief Runtime validation, relation AST builder, abstract struct hydration,
 * JSON/dict conversion, deep copy, and generic map CRUD.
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
 * @brief DFS cycle detection for relation validation.
 * @param tables Array of table metadata pointers.
 * @param num_tables Total number of tables in the array.
 * @param current Current table metadata being inspected.
 * @param visited Array tracking visited tables.
 * @return C_ORM_OK if valid, or error code if circular dependency found.
 */
static c_orm_error_t c_orm_dfs_validate_table(const c_orm_table_meta_t **tables,
                                              size_t num_tables,
                                              const c_orm_table_meta_t *current,
                                              int *visited) {
  c_orm_error_t rc;
  size_t current_idx = (size_t)-1;
  size_t i, j;
  LOG_DEBUG("c_orm_dfs_validate_table: entry");
  for (i = 0; i < num_tables; i++) {
    if (tables[i] == current) {
      current_idx = i;
      break;
    }
  }
  if (current_idx == (size_t)-1) {
    LOG_DEBUG("c_orm_dfs_validate_table: exit");
    return C_ORM_ERROR_NOT_FOUND;
  }
  if (visited[current_idx] == 1) {
    LOG_DEBUG("c_orm_dfs_validate_table: exit");
    return C_ORM_ERROR_RECURSION;
  }
  if (visited[current_idx] == 2) {
    LOG_DEBUG("c_orm_dfs_validate_table: exit");
    return C_ORM_OK;
  }
  visited[current_idx] = 1;
  for (i = 0; i < current->num_relations; i++) {
    const c_orm_table_meta_t *target = NULL;
    if (current->relations[i].target_table) {
      for (j = 0; j < num_tables; j++) {
        if (strcmp(tables[j]->name, current->relations[i].target_table) == 0) {
          target = tables[j];
          break;
        }
      }
    }
    if (!target && current->relations[i].target_meta) {
      target = current->relations[i].target_meta;
    }
    if (target) {
      rc = c_orm_dfs_validate_table(tables, num_tables, target, visited);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_dfs_validate_table: exit");
        return rc;
      }
    }
  }
  visited[current_idx] = 2;
  LOG_DEBUG("c_orm_dfs_validate_table: exit");
  return C_ORM_OK;
}

/**
 * @brief Implement runtime validation wrapping cdd-c dynamic validation rules
 * (Steps 154-156).
 *
 * @param meta Table metadata.
 * @param obj Struct instance to validate.
 * @return C_ORM_OK on success, C_ORM_ERROR_VALIDATION if validation fails.
 */
C_ORM_EXPORT c_orm_error_t c_orm_validate(const c_orm_table_meta_t *meta,
                                          const void *obj) {
  c_orm_error_t rc;
  size_t i, j;

  LOG_DEBUG("c_orm_validate: entry");
  if (!meta || !obj) {
    LOG_DEBUG("c_orm_validate: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_validate: exit");
    return rc;
  }

  for (i = 0; i < meta->num_relations; i++) {
    const c_orm_relation_meta_t *rel = &meta->relations[i];
    if (rel->type == C_ORM_RELATION_BELONGS_TO) {
      for (j = 0; j < meta->num_columns; j++) {
        if (strcmp(meta->columns[j].name, rel->foreign_key) == 0) {
          if (!meta->columns[j].is_nullable) {
            const void *rel_ptr = (const char *)obj + rel->struct_offset;
            const void *target_data_ptr =
                (const char *)rel_ptr + (rel->data_offset - rel->struct_offset);
            const void *data = *(const void *const *)target_data_ptr;

            if (c_orm_api_api_calc_get_int_or_zero(meta, obj,
                                                   rel->foreign_key) == 0 &&
                !data) {
              LOG_DEBUG("c_orm_validate: exit");
              return C_ORM_ERROR_VALIDATION;
            }
          }
          break;
        }
      }
    }
  }

  for (i = 0; i < meta->num_columns; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    const void *field_ptr = (const char *)obj + col->offset;
    if (col->type == C_ORM_TYPE_DECIMAL || col->type == C_ORM_TYPE_DECFLOAT) {
      const c_orm_decimal_t *dptr = NULL;
      int is_z = 0;
      if (col->is_nullable) {
        dptr = *(const c_orm_decimal_t *const *)field_ptr;
      } else {
        dptr = (const c_orm_decimal_t *)field_ptr;
      }
      if (dptr) {
        rc = c_orm_decimal_is_zero(dptr, &is_z);
        if (rc != C_ORM_OK) {
          return rc;
        }
        if (col->precision > 0) {
          c_orm_decimal_t tmp;
          rc = c_orm_decimal_rescale(dptr, col->precision, col->scale,
                                     C_ORM_ROUND_TRUNCATE, &tmp);
          if (rc != C_ORM_OK) {
            return rc;
          }
        }
      }
    } else if (col->type == C_ORM_TYPE_CHAR_FIXED && col->fixed_length == 0 &&
               col->precision > 0) {
      const char *sval = *(const char *const *)field_ptr;
      if (sval && strlen(sval) > (size_t)col->precision) {
        return C_ORM_ERROR_TRUNCATION;
      }
    }
  }

  LOG_DEBUG("c_orm_validate: exit");
  return C_ORM_OK;
}

/**
 * @brief Implement validation logic for recursive relationship definitions
 * across multiple tables.
 *
 * @param tables Array of table metadata pointers.
 * @param num_tables Number of tables in the array.
 * @return C_ORM_OK on success, C_ORM_ERROR_RECURSION if a cyclic dependency is
 * detected.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_validate_relations(const c_orm_table_meta_t **tables, size_t num_tables) {
  c_orm_error_t rc;
  int *visited;
  size_t i;

  LOG_DEBUG("c_orm_validate_relations: entry");
  if (!tables || num_tables == 0) {
    LOG_DEBUG("c_orm_validate_relations: OOM");
    return C_ORM_ERROR_MEMORY;
  }

  visited = NULL;
  rc = c_orm_system_malloc(num_tables * sizeof(int), (void **)&visited);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_validate_relations: OOM");
    return rc;
  }

  for (i = 0; i < num_tables; i++) {
    visited[i] = 0;
  }

  for (i = 0; i < num_tables; i++) {
    if (visited[i] == 0) {
      rc = c_orm_dfs_validate_table(tables, num_tables, tables[i], visited);
      if (rc != C_ORM_OK) {
        c_orm_system_free(visited);
        LOG_DEBUG("c_orm_validate_relations: exit");
        return rc;
      }
    }
  }

  c_orm_system_free(visited);
  LOG_DEBUG("c_orm_validate_relations: exit");
  return C_ORM_OK;
}

#if defined(__GNUC__) || defined(__clang__)
#endif
#if defined(__GNUC__) || defined(__clang__)
#endif

/**
 * @brief Implement c_orm integration layer to parse FOREIGN KEY constraints
 * into c_orm_relation_meta_t via cdd-c AST.
 *
 * @param sql_table Parsed table AST from cdd-c.
 * @param out_relations Pointer to array of relation metadata to populate.
 * @param out_num_relations Number of relations found and populated.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_build_relation_meta(
    const struct sql_table_t *sql_table, c_orm_relation_meta_t **out_relations,
    size_t *out_num_relations) {
  c_orm_error_t rc;

  size_t total_fks = 0;
  size_t i, j, current_fk;
  c_orm_relation_meta_t *relations;

  LOG_DEBUG("c_orm_build_relation_meta: entry");
  if (!sql_table || !out_relations || !out_num_relations) {
    {
      LOG_DEBUG("c_orm_build_relation_meta: OOM");
      rc = C_ORM_ERROR_MEMORY;
      LOG_DEBUG("c_orm_build_relation_meta: exit");
      return rc;
    }
  }

  /* Count column-level foreign keys */
  for (i = 0; i < sql_table->n_columns; i++) {
    for (j = 0; j < sql_table->columns[i].n_constraints; j++) {
      if (sql_table->columns[i].constraints[j].type ==
          SQL_CONSTRAINT_FOREIGN_KEY) {
        total_fks++;
      }
    }
  }

  /* Count table-level foreign keys */
  for (i = 0; i < sql_table->n_table_constraints; i++) {
    if (sql_table->table_constraints[i].type == SQL_CONSTRAINT_FOREIGN_KEY) {
      total_fks++;
    }
  }

  if (total_fks == 0) {
    *out_relations = NULL;
    *out_num_relations = 0;
    {
      rc = C_ORM_OK;
      LOG_DEBUG("c_orm_build_relation_meta: exit");
      return rc;
    }
  }

  relations = NULL;
  rc = c_orm_system_calloc(total_fks, sizeof(c_orm_relation_meta_t),
                           (void **)&relations);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_build_relation_meta: OOM");
    LOG_DEBUG("c_orm_build_relation_meta: exit");
    return rc;
  }

  current_fk = 0;

  /* Populate column-level foreign keys */
  for (i = 0; i < sql_table->n_columns; i++) {
    for (j = 0; j < sql_table->columns[i].n_constraints; j++) {
      if (sql_table->columns[i].constraints[j].type ==
          SQL_CONSTRAINT_FOREIGN_KEY) {
        relations[current_fk].field_name = sql_table->columns[i].name;
        relations[current_fk].type = C_ORM_RELATION_ONE_TO_ONE;
        relations[current_fk].target_table =
            sql_table->columns[i].constraints[j].reference_table;
        relations[current_fk].foreign_key =
            sql_table->columns[i].constraints[j].reference_column;
        relations[current_fk].local_key = sql_table->columns[i].name;
        relations[current_fk].struct_offset = 0; /* Set by generator later */
        relations[current_fk].target_array_len_offset = 0;
        relations[current_fk].target_ir = NULL; /* Set by generator later */
        current_fk++;
      }
    }
  }

  /* Populate table-level foreign keys */
  for (i = 0; i < sql_table->n_table_constraints; i++) {
    if (sql_table->table_constraints[i].type == SQL_CONSTRAINT_FOREIGN_KEY) {
      const char *local_col = sql_table->table_constraints[i].column_name;
      if (!local_col && sql_table->table_constraints[i].n_columns > 0 &&
          sql_table->table_constraints[i].columns) {
        local_col = sql_table->table_constraints[i].columns[0];
      }
      if (!local_col) {
        local_col = sql_table->table_constraints[i].reference_column;
      }
      relations[current_fk].field_name = local_col;
      relations[current_fk].type = C_ORM_RELATION_ONE_TO_ONE;
      relations[current_fk].target_table =
          sql_table->table_constraints[i].reference_table;
      relations[current_fk].foreign_key =
          sql_table->table_constraints[i].reference_column;
      relations[current_fk].local_key = local_col;
      relations[current_fk].struct_offset = 0;
      relations[current_fk].target_array_len_offset = 0;
      relations[current_fk].target_ir = NULL;
      current_fk++;
    }
  }

  *out_relations = relations;
  *out_num_relations = total_fks;
  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_build_relation_meta: exit");
    return rc;
  }
}

/**
 * @brief Hydrates the current positioned row of `query` into an abstract
 * struct dictionary.
 * @param db Database handle.
 * @param query Positioned query handle.
 * @param out_row Output `cdd_c_abstract_struct_t` to initialize and populate.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t
c_orm_hydrate_abstract_row(c_orm_db_t *db, c_orm_query_t *query,
                           cdd_c_abstract_struct_t *out_row) {
  c_orm_error_t rc;
  int col_count = 0;
  int col_idx;

  out_row->kvs = NULL;
  out_row->count = 0;
  out_row->capacity = 0;
  if (db->vtable->get_column_count) {
    rc = db->vtable->get_column_count(query, &col_count);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  for (col_idx = 0; col_idx < col_count; ++col_idx) {
    const char *col_name = NULL;
    int is_null = 0;
    cdd_c_variant_t var;

    if (db->vtable->get_column_name) {
      rc = db->vtable->get_column_name(query, col_idx, &col_name);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
    }
    if (!col_name) {
      col_name = "col";
    }

    rc = db->vtable->is_null(query, col_idx, &is_null);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }

    if (is_null) {
      var.type = CDD_C_VARIANT_TYPE_NULL;
    } else {
      int64_t iv = 0;
      double dv = 0.0;
      const char *sv = NULL;
      c_orm_error_t grc_i = db->vtable->get_int64(query, col_idx, &iv);
      if (grc_i != C_ORM_OK) {
        c_orm_error_t grc_d;
        if (grc_i == C_ORM_ERROR_MEMORY) {
          rc = grc_i;
          goto cleanup;
        }
        grc_d = db->vtable->get_double(query, col_idx, &dv);
        if (grc_d != C_ORM_OK) {
          c_orm_error_t grc_s;
          if (grc_d == C_ORM_ERROR_MEMORY) {
            rc = grc_d;
            goto cleanup;
          }
          grc_s = db->vtable->get_string(query, col_idx, &sv);
          if (grc_s != C_ORM_OK) {
            if (grc_s == C_ORM_ERROR_MEMORY) {
              rc = grc_s;
              goto cleanup;
            }
            var.type = CDD_C_VARIANT_TYPE_NULL;
          } else if (sv) {
            var.type = CDD_C_VARIANT_TYPE_STRING;
            memcpy(&var.value.s_val, &sv, sizeof(char *));
          } else {
            var.type = CDD_C_VARIANT_TYPE_NULL;
          }
        } else {
          var.type = CDD_C_VARIANT_TYPE_FLOAT;
          var.value.f_val = dv;
        }
      } else {
        var.type = CDD_C_VARIANT_TYPE_INT;
        var.value.i_val = (c_orm_int64_t)iv;
      }
    }

    rc = cdd_c_abstract_set(out_row, col_name, &var);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }
  return C_ORM_OK;

cleanup:
  cdd_c_abstract_struct_free(out_row);
  return rc;
}

/**
 * @brief Implement fallback routing to cdd_c_abstract_struct_t if specific
 * struct is absent
 *
 * @param db Database connection.
 * @param query Compiled query object.
 * @param out_array Pointer to cdd_c_abstract_struct_array_t to populate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_hydrate_abstract_all(c_orm_db_t *db, c_orm_query_t *query,
                           struct CddCAbstractStructArray *out_array) {
  c_orm_error_t rc;
  cdd_c_abstract_struct_array_t *arr =
      (cdd_c_abstract_struct_array_t *)out_array;
  int has_row = 0;

  LOG_DEBUG("c_orm_hydrate_abstract_all: entry");
  if (!db || !db->vtable || !query || !arr) {
    LOG_DEBUG("c_orm_hydrate_abstract_all: invalid args");
    return C_ORM_ERROR_UNKNOWN;
  }

  if (!arr->items && arr->capacity == 0) {
    rc = cdd_c_abstract_struct_array_init(arr, 16);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }

  for (;;) {
    cdd_c_abstract_struct_t row;

    rc = db->vtable->step(query, &has_row);
    if (rc != C_ORM_OK) {
      c_orm_abstract_free(arr);
      return rc;
    }
    if (!has_row) {
      break;
    }

    rc = c_orm_hydrate_abstract_row(db, query, &row);
    if (rc != C_ORM_OK) {
      c_orm_abstract_free(arr);
      return rc;
    }

    rc = cdd_c_abstract_struct_array_append(arr, &row);
    if (rc != C_ORM_OK) {
      cdd_c_abstract_struct_free(&row);
      c_orm_abstract_free(arr);
      return rc;
    }
  }

  LOG_DEBUG("c_orm_hydrate_abstract_all: exit");
  return C_ORM_OK;
}

/**
 * @brief Map custom SQL to an existing specific struct array.
 *
 * @param db Database connection.
 * @param sql Raw SQL query.
 * @param meta Table metadata.
 * @param out_array Pointer to generic struct array block.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_select_raw(c_orm_db_t *db, const char *sql,
                                            const c_orm_table_meta_t *meta,
                                            void *out_array) {
  c_orm_error_t rc;
  c_orm_error_t fin_rc;
  c_orm_query_t *query = NULL;

  LOG_DEBUG("c_orm_select_raw: entry");
  if (!db || !db->vtable || !sql || !meta || !out_array) {
    LOG_DEBUG("c_orm_select_raw: exit");
    return C_ORM_ERROR_UNKNOWN;
  }

  rc = c_orm_prepare_cached(db, sql, &query);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_hydrate_all(db, query, meta, out_array);
  if (rc != C_ORM_OK) {
    fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK) {
      return fin_rc;
    }
    LOG_DEBUG("c_orm_select_raw: exit");
    return rc;
  }
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    c_orm_api_api_array_cleanup_free(meta, (struct Generic_Array *)out_array);
    return fin_rc;
  }
  LOG_DEBUG("c_orm_select_raw: exit");
  return C_ORM_OK;
}

/**
 * @brief Execute query and return abstract dynamic rows.
 *
 * @param db Database connection.
 * @param sql Raw SQL query.
 * @param out_array Pointer to cdd_c_abstract_struct_array_t to populate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_find_all_abstract(c_orm_db_t *db, const char *sql,
                        struct CddCAbstractStructArray *out_array) {
  c_orm_error_t rc;
  c_orm_error_t fin_rc;
  c_orm_query_t *query = NULL;

  LOG_DEBUG("c_orm_find_all_abstract: entry");
  if (!db || !db->vtable || !sql || !out_array) {
    LOG_DEBUG("c_orm_find_all_abstract: exit");
    return C_ORM_ERROR_UNKNOWN;
  }

  rc = c_orm_prepare_cached(db, sql, &query);
  if (rc != C_ORM_OK) {
    return rc;
  }

  rc = c_orm_hydrate_abstract_all(db, query, out_array);
  if (rc != C_ORM_OK) {
    fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK) {
      return fin_rc;
    }
    LOG_DEBUG("c_orm_find_all_abstract: exit");
    return rc;
  }
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    c_orm_abstract_free(out_array);
    return fin_rc;
  }
  LOG_DEBUG("c_orm_find_all_abstract: exit");
  return C_ORM_OK;
}

/**
 * @brief Free an abstract array generated by find_all_abstract.
 *
 * @param arr The array.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_abstract_free(struct CddCAbstractStructArray *arr) {
  LOG_DEBUG("c_orm_abstract_free: entry");
  if (!arr) {
    return C_ORM_OK;
  }
  return cdd_c_abstract_struct_array_free((cdd_c_abstract_struct_array_t *)arr);
}

/**
 * @brief Hydrates a query row via a registered `cdd_c_hydrate_router_t` or
 * falls back to `cdd_c_abstract_struct_t` when `query_hash == 0`.
 *
 * @param db Database connection.
 * @param query Compiled query object.
 * @param query_hash The query's hash for routing.
 * @param out_struct Pointer to allocated output struct or abstract struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_hydrate_routed(c_orm_db_t *db,
                                                c_orm_query_t *query,
                                                c_orm_uint64_t query_hash,
                                                void *out_struct) {
  c_orm_error_t rc;
  const cdd_c_hydrate_router_t *router;
  cdd_c_abstract_struct_t row;

  LOG_DEBUG("c_orm_hydrate_routed: entry");
  if (!db || !query || !out_struct) {
    return C_ORM_ERROR_MEMORY;
  }
  if (query_hash == 0) {
    return c_orm_hydrate_abstract_row(db, query,
                                      (struct CddCAbstractStruct *)out_struct);
  }
  router = (const cdd_c_hydrate_router_t *)db->hydrate_router;
  if (!router) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  rc = c_orm_hydrate_abstract_row(db, query, &row);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = cdd_c_hydrate_router_dispatch(router, query_hash, &row, out_struct);
  if (rc != C_ORM_OK) {
    cdd_c_abstract_struct_free(&row);
    return rc;
  }
  cdd_c_abstract_struct_free(&row);
  LOG_DEBUG("c_orm_hydrate_routed: exit");
  return C_ORM_OK;
}

/**
 * @brief Implement mapping from abstract struct to JSON for dynamic use cases.
 *
 * @param astruct The abstract struct.
 * @param out_json Pointer to receive the allocated JSON string.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_abstract_to_json(
    const struct CddCAbstractStruct *astruct, char **out_json) {
  LOG_DEBUG("c_orm_abstract_to_json: entry");
  if (!astruct || !out_json) {
    return C_ORM_ERROR_MEMORY;
  }
  return cdd_c_abstract_struct_to_json(astruct, out_json);
}

/**
 * @brief Implement dynamic struct field accessor wrapping cdd-c reflection
 * (c_orm_get_field_value)
 *
 * @param meta Table metadata.
 * @param obj Struct instance.
 * @param field_name Name of the field.
 * @param out_variant The parsed value from the struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_get_field_value(const c_orm_table_meta_t *meta, const void *obj,
                      const char *field_name, struct CddCVariant *out_variant) {
  size_t i;
  const c_orm_column_meta_t *col = NULL;
  const void *field_ptr;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_get_field_value: entry");
  if (!meta || !obj || !field_name || !out_variant) {
    return C_ORM_ERROR_MEMORY;
  }
  memset(out_variant, 0, sizeof(*out_variant));
  for (i = 0; i < meta->num_columns; ++i) {
    if (strcmp(meta->columns[i].name, field_name) == 0) {
      col = &meta->columns[i];
      break;
    }
  }
  if (!col) {
    return C_ORM_ERROR_NOT_FOUND;
  }

  field_ptr = (const char *)obj + col->offset;
  if (col->type == C_ORM_TYPE_CHAR_FIXED && col->fixed_length > 0) {
    char *s_dup = NULL;
    rc = c_orm_strdup((const char *)field_ptr, &s_dup);
    if (rc != C_ORM_OK) {
      return rc;
    }
    out_variant->value.s_val = s_dup;
    out_variant->type = CDD_C_VARIANT_TYPE_STRING;
    return C_ORM_OK;
  }
  switch (col->type) {
  case C_ORM_TYPE_CHAR_FIXED:
  case C_ORM_TYPE_STRING:
  case C_ORM_TYPE_DATE:
  case C_ORM_TYPE_TIME:
  case C_ORM_TYPE_TIMESTAMP:
  case C_ORM_TYPE_ENUM:
  case C_ORM_TYPE_SET:
  case C_ORM_TYPE_JSON:
  case C_ORM_TYPE_GRAPHIC:
  case C_ORM_TYPE_VARGRAPHIC: {
    const char *s = *(const char *const *)field_ptr;
    char *s_dup = NULL;
    if (!s) {
      out_variant->type = CDD_C_VARIANT_TYPE_NULL;
      return C_ORM_OK;
    }
    rc = c_orm_strdup(s, &s_dup);
    if (rc != C_ORM_OK) {
      return rc;
    }
    out_variant->value.s_val = s_dup;
    out_variant->type = CDD_C_VARIANT_TYPE_STRING;
    return C_ORM_OK;
  }
  case C_ORM_TYPE_BLOB:
  case C_ORM_TYPE_VARBINARY: {
    const c_orm_blob_t *b = (const c_orm_blob_t *)field_ptr;
    if (!b->data || b->size == 0) {
      out_variant->type = CDD_C_VARIANT_TYPE_NULL;
      return C_ORM_OK;
    }
    rc = c_orm_system_malloc(b->size, (void **)&out_variant->value.b_val.data);
    if (rc != C_ORM_OK) {
      return rc;
    }
    memcpy(out_variant->value.b_val.data, b->data, b->size);
    out_variant->value.b_val.size = b->size;
    out_variant->type = CDD_C_VARIANT_TYPE_BLOB;
    return C_ORM_OK;
  }
  default:
    break;
  }

  if (col->is_nullable && col->type != C_ORM_TYPE_POINT &&
      col->type != C_ORM_TYPE_POLYGON) {
    const void *p = *(const void *const *)field_ptr;
    if (!p) {
      out_variant->type = CDD_C_VARIANT_TYPE_NULL;
      return C_ORM_OK;
    }
    field_ptr = p;
  }
  switch (col->type) {
  case C_ORM_TYPE_INT32:
    out_variant->type = CDD_C_VARIANT_TYPE_INT;
    out_variant->value.i_val = (c_orm_int64_t)(*(const int32_t *)field_ptr);
    return C_ORM_OK;
  case C_ORM_TYPE_INT64:
    out_variant->type = CDD_C_VARIANT_TYPE_INT;
    out_variant->value.i_val = *(const int64_t *)field_ptr;
    return C_ORM_OK;
  case C_ORM_TYPE_BOOL:
    out_variant->type = CDD_C_VARIANT_TYPE_INT;
    out_variant->value.i_val = (*(const unsigned char *)field_ptr) ? 1 : 0;
    return C_ORM_OK;
  case C_ORM_TYPE_FLOAT:
    out_variant->type = CDD_C_VARIANT_TYPE_FLOAT;
    out_variant->value.f_val = (double)(*(const float *)field_ptr);
    return C_ORM_OK;
  case C_ORM_TYPE_DOUBLE:
    out_variant->type = CDD_C_VARIANT_TYPE_FLOAT;
    out_variant->value.f_val = *(const double *)field_ptr;
    return C_ORM_OK;
  case C_ORM_TYPE_DECIMAL:
  case C_ORM_TYPE_DECFLOAT:
    out_variant->type = CDD_C_VARIANT_TYPE_DECIMAL;
    out_variant->value.d_val = *(const c_orm_decimal_t *)field_ptr;
    return C_ORM_OK;
  default:
    out_variant->type = CDD_C_VARIANT_TYPE_NULL;
    return C_ORM_OK;
  }
}

/**
 * @brief Implement dynamic struct field mutator wrapping cdd-c reflection
 * (c_orm_set_field_value)
 *
 * @param meta Table metadata.
 * @param obj Struct instance.
 * @param field_name Name of the field.
 * @param in_variant The parsed value to apply to the struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_set_field_value(
    const c_orm_table_meta_t *meta, void *obj, const char *field_name,
    const struct CddCVariant *in_variant) {
  size_t i;
  const c_orm_column_meta_t *col = NULL;
  void *field_ptr;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_set_field_value: entry");
  if (!meta || !obj || !field_name || !in_variant) {
    return C_ORM_ERROR_MEMORY;
  }
  for (i = 0; i < meta->num_columns; ++i) {
    if (strcmp(meta->columns[i].name, field_name) == 0) {
      col = &meta->columns[i];
      break;
    }
  }
  if (!col) {
    return C_ORM_ERROR_NOT_FOUND;
  }

  field_ptr = (char *)obj + col->offset;
  if (col->type == C_ORM_TYPE_CHAR_FIXED && col->fixed_length > 0) {
    if (in_variant->type == CDD_C_VARIANT_TYPE_NULL) {
      ((char *)field_ptr)[0] = '\0';
      return C_ORM_OK;
    }
    if (in_variant->type != CDD_C_VARIANT_TYPE_STRING ||
        !in_variant->value.s_val) {
      return C_ORM_ERROR_TYPE_MISMATCH;
    }
    return C_ORM_STRNCPY((char *)field_ptr, col->fixed_length + 1,
                         in_variant->value.s_val, col->fixed_length);
  }
  switch (col->type) {
  case C_ORM_TYPE_CHAR_FIXED:
  case C_ORM_TYPE_STRING:
  case C_ORM_TYPE_DATE:
  case C_ORM_TYPE_TIME:
  case C_ORM_TYPE_TIMESTAMP:
  case C_ORM_TYPE_ENUM:
  case C_ORM_TYPE_SET:
  case C_ORM_TYPE_JSON:
  case C_ORM_TYPE_GRAPHIC:
  case C_ORM_TYPE_VARGRAPHIC: {
    char **sptr = (char **)field_ptr;
    char *dup = NULL;
    if (in_variant->type == CDD_C_VARIANT_TYPE_NULL) {
      if (*sptr) {
        c_orm_system_free(*sptr);
        *sptr = NULL;
      }
      return C_ORM_OK;
    }
    if (in_variant->type != CDD_C_VARIANT_TYPE_STRING ||
        !in_variant->value.s_val) {
      return C_ORM_ERROR_TYPE_MISMATCH;
    }
    rc = c_orm_strdup(in_variant->value.s_val, &dup);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (*sptr) {
      c_orm_system_free(*sptr);
    }
    *sptr = dup;
    return C_ORM_OK;
  }
  case C_ORM_TYPE_BLOB:
  case C_ORM_TYPE_VARBINARY: {
    c_orm_blob_t *b = (c_orm_blob_t *)field_ptr;
    void *nb = NULL;
    if (in_variant->type == CDD_C_VARIANT_TYPE_NULL) {
      if (b->data) {
        c_orm_system_free(b->data);
      }
      b->data = NULL;
      b->size = 0;
      return C_ORM_OK;
    }
    if (in_variant->type != CDD_C_VARIANT_TYPE_BLOB) {
      return C_ORM_ERROR_TYPE_MISMATCH;
    }
    if (in_variant->value.b_val.size > 0) {
      rc = c_orm_system_malloc(in_variant->value.b_val.size, &nb);
      if (rc != C_ORM_OK) {
        return rc;
      }
      memcpy(nb, in_variant->value.b_val.data, in_variant->value.b_val.size);
    }
    if (b->data) {
      c_orm_system_free(b->data);
    }
    b->data = nb;
    b->size = in_variant->value.b_val.size;
    return C_ORM_OK;
  }
  default:
    break;
  }
  if (col->is_nullable && col->type != C_ORM_TYPE_POINT &&
      col->type != C_ORM_TYPE_POLYGON) {
    void **pptr = (void **)field_ptr;
    if (in_variant->type == CDD_C_VARIANT_TYPE_NULL) {
      if (*pptr) {
        c_orm_system_free(*pptr);
        *pptr = NULL;
      }
      return C_ORM_OK;
    }
  } else if (in_variant->type == CDD_C_VARIANT_TYPE_NULL) {
    return C_ORM_OK;
  }

  {
    int32_t v_i32 = 0;
    int64_t v_i64 = 0;
    unsigned char v_bool = 0;
    float v_f32 = 0.0f;
    double v_f64 = 0.0;
    c_orm_decimal_t v_dec;
    const void *src_val = NULL;
    size_t val_sz = 0;

    switch (col->type) {
    case C_ORM_TYPE_INT32:
      if (in_variant->type != CDD_C_VARIANT_TYPE_INT) {
        return C_ORM_ERROR_TYPE_MISMATCH;
      }
      v_i32 = (int32_t)in_variant->value.i_val;
      src_val = &v_i32;
      val_sz = sizeof(int32_t);
      break;
    case C_ORM_TYPE_INT64:
      if (in_variant->type != CDD_C_VARIANT_TYPE_INT) {
        return C_ORM_ERROR_TYPE_MISMATCH;
      }
      v_i64 = (int64_t)in_variant->value.i_val;
      src_val = &v_i64;
      val_sz = sizeof(int64_t);
      break;
    case C_ORM_TYPE_BOOL:
      if (in_variant->type != CDD_C_VARIANT_TYPE_INT) {
        return C_ORM_ERROR_TYPE_MISMATCH;
      }
      v_bool = (unsigned char)(in_variant->value.i_val != 0 ? 1 : 0);
      src_val = &v_bool;
      val_sz = sizeof(unsigned char);
      break;
    case C_ORM_TYPE_FLOAT:
      if (in_variant->type == CDD_C_VARIANT_TYPE_FLOAT) {
        v_f32 = (float)in_variant->value.f_val;
      } else if (in_variant->type == CDD_C_VARIANT_TYPE_INT) {
        v_f32 = (float)in_variant->value.i_val;
      } else {
        return C_ORM_ERROR_TYPE_MISMATCH;
      }
      src_val = &v_f32;
      val_sz = sizeof(float);
      break;
    case C_ORM_TYPE_DOUBLE:
      if (in_variant->type == CDD_C_VARIANT_TYPE_FLOAT) {
        v_f64 = in_variant->value.f_val;
      } else if (in_variant->type == CDD_C_VARIANT_TYPE_INT) {
        v_f64 = (double)in_variant->value.i_val;
      } else {
        return C_ORM_ERROR_TYPE_MISMATCH;
      }
      src_val = &v_f64;
      val_sz = sizeof(double);
      break;
    case C_ORM_TYPE_DECIMAL:
    case C_ORM_TYPE_DECFLOAT:
      if (in_variant->type == CDD_C_VARIANT_TYPE_DECIMAL) {
        v_dec = in_variant->value.d_val;
      } else if (in_variant->type == CDD_C_VARIANT_TYPE_STRING &&
                 in_variant->value.s_val) {
        rc = c_orm_decimal_from_str(in_variant->value.s_val, &v_dec);
        if (rc != C_ORM_OK) {
          return rc;
        }
      } else {
        return C_ORM_ERROR_TYPE_MISMATCH;
      }
      src_val = &v_dec;
      val_sz = sizeof(c_orm_decimal_t);
      break;
    default:
      return C_ORM_ERROR_TYPE_MISMATCH;
    }

    if (col->is_nullable) {
      void **pptr = (void **)field_ptr;
      if (!*pptr) {
        rc = c_orm_system_calloc(1, val_sz, pptr);
        if (rc != C_ORM_OK) {
          return rc;
        }
      }
      field_ptr = *pptr;
    }
    memcpy(field_ptr, src_val, val_sz);
    return C_ORM_OK;
  }
}

/**
 * @brief Implement mapping from JSON back to abstract struct for dynamic use
 * cases.
 *
 * @param json The JSON string.
 * @param out_astruct Pointer to the initialized abstract struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_abstract_from_json(
    const char *json, struct CddCAbstractStruct *out_astruct) {
  LOG_DEBUG("c_orm_abstract_from_json: entry");
  if (!json || !out_astruct) {
    return C_ORM_ERROR_MEMORY;
  }
  return cdd_c_abstract_struct_from_json(json, out_astruct);
}

/**
 * @brief Implement c_orm_to_json serializer handling specific structs (Step
 * 147).
 *
 * @param meta Table metadata.
 * @param obj Struct instance.
 * @param out_json Pointer to receive the allocated JSON string.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_to_json(const c_orm_table_meta_t *meta,
                                         const void *obj, char **out_json) {
  cdd_c_abstract_struct_t dict;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_to_json: entry");
  if (!meta || !obj || !out_json) {
    return C_ORM_ERROR_MEMORY;
  }
  rc = c_orm_to_dict(meta, obj, &dict);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_abstract_to_json(&dict, out_json);
  if (rc != C_ORM_OK) {
    cdd_c_abstract_struct_free(&dict);
    return rc;
  }
  cdd_c_abstract_struct_free(&dict);
  LOG_DEBUG("c_orm_to_json: exit");
  return C_ORM_OK;
}

/**
 * @brief Implement c_orm_from_json deserializer for specific structs (Step
 * 148).
 *
 * @param meta Table metadata.
 * @param json The JSON string.
 * @param out_obj Pointer to the uninitialized/allocated target struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_from_json(const c_orm_table_meta_t *meta,
                                           const char *json, void *out_obj) {
  cdd_c_abstract_struct_t dict;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_from_json: entry");
  if (!meta || !json || !out_obj) {
    return C_ORM_ERROR_MEMORY;
  }
  rc = c_orm_abstract_from_json(json, &dict);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_from_dict(meta, &dict, out_obj);
  if (rc != C_ORM_OK) {
    cdd_c_abstract_struct_free(&dict);
    return rc;
  }
  cdd_c_abstract_struct_free(&dict);
  LOG_DEBUG("c_orm_from_json: exit");
  return C_ORM_OK;
}

/**
 * @brief Implement c_orm_to_dict (hashmap) representation (Step 152).
 *
 * @param meta Table metadata.
 * @param obj Struct instance.
 * @param out_dict Pointer to the target abstract struct dictionary.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_to_dict(const c_orm_table_meta_t *meta,
                                         const void *obj,
                                         struct CddCAbstractStruct *out_dict) {
  size_t i;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_to_dict: entry");
  if (!meta || !obj || !out_dict) {
    return C_ORM_ERROR_MEMORY;
  }
  out_dict->kvs = NULL;
  out_dict->count = 0;
  out_dict->capacity = 0;
  for (i = 0; i < meta->num_columns; ++i) {
    cdd_c_variant_t v;
    rc = c_orm_get_field_value(meta, obj, meta->columns[i].name, &v);
    if (rc != C_ORM_OK) {
      cdd_c_abstract_struct_free(out_dict);
      return rc;
    }
    rc = cdd_c_abstract_set(out_dict, meta->columns[i].name, &v);
    if (rc != C_ORM_OK) {
      cdd_c_variant_free(&v);
      cdd_c_abstract_struct_free(out_dict);
      return rc;
    }
    cdd_c_variant_free(&v);
  }
  LOG_DEBUG("c_orm_to_dict: exit");
  return C_ORM_OK;
}

/**
 * @brief Implement c_orm_from_dict (Step 153).
 *
 * @param meta Table metadata.
 * @param in_dict The source abstract struct dictionary.
 * @param out_obj Pointer to the target struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_from_dict(const c_orm_table_meta_t *meta,
                const struct CddCAbstractStruct *in_dict, void *out_obj) {
  size_t i;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_from_dict: entry");
  if (!meta || !in_dict || !out_obj) {
    return C_ORM_ERROR_MEMORY;
  }
  memset(out_obj, 0, meta->struct_size);
  for (i = 0; i < meta->num_columns; ++i) {
    cdd_c_variant_t *v = NULL;
    if (cdd_c_abstract_get(in_dict, meta->columns[i].name, &v) != C_ORM_OK) {
      continue;
    }
    rc = c_orm_set_field_value(meta, out_obj, meta->columns[i].name, v);
    if (rc != C_ORM_OK) {
      c_orm_columns_free(meta, out_obj);
      return rc;
    }
  }
  LOG_DEBUG("c_orm_from_dict: exit");
  return C_ORM_OK;
}

/**
 * @brief Implement deep free logic utilizing cdd-c nested struct traversals.
 *
 * @param meta The reflection metadata representing the struct type.
 * @param obj The structure to recursively free. Does not free `obj` itself,
 * only its allocations.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_deep_free(const struct cdd_c_meta *meta,
                                           void *obj) {
  size_t i;
  LOG_DEBUG("c_orm_deep_free: entry");
  if (!meta || !obj) {
    return C_ORM_ERROR_MEMORY;
  }
  for (i = 0; i < meta->num_props; i++) {
    const cdd_c_prop_meta_t *prop = &meta->props[i];
    if (!prop->type) {
      continue;
    }
    if (strstr(prop->type, "*")) {
      void *ptr_loc = NULL;
      memcpy(&ptr_loc, (char *)obj + prop->offset, sizeof(ptr_loc));
      if (ptr_loc) {
        void *zero_ptr = NULL;
        c_orm_system_free(ptr_loc);
        memcpy((char *)obj + prop->offset, &zero_ptr, sizeof(zero_ptr));
      }
    } else if (strcmp(prop->type, "c_orm_blob_t") == 0) {
      c_orm_blob_t *b = (c_orm_blob_t *)(void *)((char *)obj + prop->offset);
      c_orm_system_free(b->data);
      b->data = NULL;
      b->size = 0;
    } else if (strcmp(prop->type, "c_orm_polygon_t") == 0) {
      c_orm_polygon_t *poly =
          (c_orm_polygon_t *)(void *)((char *)obj + prop->offset);
      c_orm_system_free(poly->points);
      poly->points = NULL;
      poly->num_points = 0;
    }
  }
  LOG_DEBUG("c_orm_deep_free: exit");
  return C_ORM_OK;
}

/**
 * @brief Computes scalar allocation size for a pointer property in
 * `c_orm_deep_copy`.
 * @param type_str Property type string.
 * @return Element byte size.
 */
static size_t api_calc_deep_copy_ptr_size(const char *type_str) {
  if (strstr(type_str, "c_orm_decimal_t") != NULL) {
    return sizeof(c_orm_decimal_t);
  }
  if (strstr(type_str, "double") != NULL) {
    return sizeof(double);
  }
  return sizeof(int);
}

/**
 * @brief Implement deep copy logic utilizing cdd-c nested struct traversals.
 *
 * @param meta The reflection metadata representing the struct type.
 * @param dest The destination structure (must be pre-allocated).
 * @param src The source structure to copy from.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_deep_copy(const struct cdd_c_meta *meta,
                                           void *dest, const void *src) {
  c_orm_error_t rc;
  size_t i;

  LOG_DEBUG("c_orm_deep_copy: entry");
  if (!meta || !dest || !src) {
    return C_ORM_ERROR_MEMORY;
  }
  if (dest == src) {
    return C_ORM_OK;
  }
  memcpy(dest, src, meta->size);
  for (i = 0; i < meta->num_props; i++) {
    const cdd_c_prop_meta_t *prop = &meta->props[i];
    if (!prop->type) {
      continue;
    }
    if (strstr(prop->type, "*")) {
      void *zero_ptr = NULL;
      memcpy((char *)dest + prop->offset, &zero_ptr, sizeof(zero_ptr));
    } else if (strcmp(prop->type, "c_orm_blob_t") == 0) {
      c_orm_blob_t *db = (c_orm_blob_t *)(void *)((char *)dest + prop->offset);
      db->data = NULL;
      db->size = 0;
    } else if (strcmp(prop->type, "c_orm_polygon_t") == 0) {
      c_orm_polygon_t *dp =
          (c_orm_polygon_t *)(void *)((char *)dest + prop->offset);
      dp->points = NULL;
      dp->num_points = 0;
    }
  }

  for (i = 0; i < meta->num_props; i++) {
    const cdd_c_prop_meta_t *prop = &meta->props[i];
    if (!prop->type) {
      continue;
    }
    if (strstr(prop->type, "*")) {
      void *src_ptr_loc = NULL;
      void *dest_ptr_loc = NULL;
      memcpy(&src_ptr_loc, (const char *)src + prop->offset,
             sizeof(src_ptr_loc));
      if (src_ptr_loc) {
        if (strstr(prop->type, "char")) {
          char *dup = NULL;
          size_t slen = strlen((const char *)src_ptr_loc) + 1;
          rc = c_orm_system_malloc(slen, (void **)&dup);
          if (rc != C_ORM_OK) {
            c_orm_deep_free(meta, dest);
            return rc;
          }
          rc = C_ORM_STRCPY(dup, slen, (const char *)src_ptr_loc);
          if (rc != C_ORM_OK) {
            c_orm_system_free(dup);
            c_orm_deep_free(meta, dest);
            return rc;
          }
          dest_ptr_loc = dup;
        } else {
          size_t elem_sz = api_calc_deep_copy_ptr_size(prop->type);
          rc = c_orm_system_malloc(elem_sz, &dest_ptr_loc);
          if (rc != C_ORM_OK) {
            c_orm_deep_free(meta, dest);
            return rc;
          }
          memcpy(dest_ptr_loc, src_ptr_loc, elem_sz);
        }
        memcpy((char *)dest + prop->offset, &dest_ptr_loc,
               sizeof(dest_ptr_loc));
      }
    } else if (strcmp(prop->type, "c_orm_blob_t") == 0) {
      const c_orm_blob_t *sb =
          (const c_orm_blob_t *)(const void *)((const char *)src +
                                               prop->offset);
      c_orm_blob_t *db = (c_orm_blob_t *)(void *)((char *)dest + prop->offset);
      if (sb->data && sb->size > 0) {
        rc = c_orm_system_malloc(sb->size, &db->data);
        if (rc != C_ORM_OK) {
          c_orm_deep_free(meta, dest);
          return rc;
        }
        memcpy(db->data, sb->data, sb->size);
        db->size = sb->size;
      }
    } else if (strcmp(prop->type, "c_orm_polygon_t") == 0) {
      const c_orm_polygon_t *sp =
          (const c_orm_polygon_t *)(const void *)((const char *)src +
                                                  prop->offset);
      c_orm_polygon_t *dp =
          (c_orm_polygon_t *)(void *)((char *)dest + prop->offset);
      if (sp->points && sp->num_points > 0) {
        size_t pbytes = sp->num_points * sizeof(c_orm_point_t);
        rc = c_orm_system_malloc(pbytes, (void **)&dp->points);
        if (rc != C_ORM_OK) {
          c_orm_deep_free(meta, dest);
          return rc;
        }
        memcpy(dp->points, sp->points, pbytes);
        dp->num_points = sp->num_points;
      }
    }
  }
  LOG_DEBUG("c_orm_deep_copy: exit");
  return C_ORM_OK;
}
/**
 * @brief Generic dynamically constructed insert.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param ptr Pointer to data struct to insert.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_insert_generic(c_orm_db_t *db,
                                                const c_orm_table_meta_t *meta,
                                                const void *ptr) {
  c_orm_error_t rc;

  c_orm_string_builder_t *sb;
  const char *sql_str;
  c_orm_query_t *query;
  size_t i;
  int bind_idx = 1;
  int has_row = 0;

  LOG_DEBUG("c_orm_insert_generic: entry");
  if (!db || !meta || !ptr) {
    LOG_DEBUG("c_orm_insert_generic: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_insert_generic: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_insert_generic: exit");
    return rc;
  }

  if ((rc = c_orm_string_builder_init(&sb)) != C_ORM_OK)
    return rc;

  rc = c_orm_string_builder_append(sb, "INSERT INTO ");
  if (rc != C_ORM_OK) {
    goto ins_gen_sb_err;
  }
  rc = c_orm_append_dialect_table(sb, db, meta->name);
  if (rc != C_ORM_OK) {
    goto ins_gen_sb_err;
  }
  rc = c_orm_string_builder_append(sb, " (");
  if (rc != C_ORM_OK) {
    goto ins_gen_sb_err;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (i > 0) {
      rc = c_orm_string_builder_append(sb, ", ");
      if (rc != C_ORM_OK) {
        goto ins_gen_sb_err;
      }
    }
    rc = c_orm_append_dialect_col(sb, db, meta->columns[i].name);
    if (rc != C_ORM_OK) {
      goto ins_gen_sb_err;
    }
  }

  rc = c_orm_string_builder_append(sb, ") VALUES (");
  if (rc != C_ORM_OK) {
    goto ins_gen_sb_err;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (i > 0) {
      rc = c_orm_string_builder_append(sb, ", ");
      if (rc != C_ORM_OK) {
        goto ins_gen_sb_err;
      }
    }
    rc = c_orm_append_placeholder(
        sb,
        (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0,
        i + 1U);
    if (rc != C_ORM_OK) {
      goto ins_gen_sb_err;
    }
  }
  rc = c_orm_string_builder_append(sb, ")");
  if (rc != C_ORM_OK) {
    goto ins_gen_sb_err;
  }

  if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
    goto ins_gen_sb_err;
  }

  rc = db->vtable->prepare(db, sql_str, &query);
  if (rc != C_ORM_OK) {
    goto ins_gen_sb_err;
  }
  c_orm_string_builder_free(sb);

  rc = c_orm_api_bind_row(db, query, meta, ptr, 0, &bind_idx);
  if (rc != C_ORM_OK) {
    goto ins_gen_q_err;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    if (rc != C_ORM_ERROR_NOT_FOUND) {
      goto ins_gen_q_err;
    }
  }
  rc = db->vtable->finalize(query);
  if (rc != C_ORM_OK)
    return rc;
  LOG_DEBUG("c_orm_insert_generic: exit");
  return C_ORM_OK;

ins_gen_q_err: {
  c_orm_error_t fin_rc = db->vtable->finalize(query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_insert_generic: exit");
  return rc;
}

ins_gen_sb_err:
  c_orm_string_builder_free(sb);
  LOG_DEBUG("c_orm_insert_generic: exit");
  return rc;
}

/**
 * @brief Generic dynamically constructed get by int32 PK.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param pk_val Primary key integer value.
 * @param out_struct Output struct pointer receiving hydrated data.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_get_generic(c_orm_db_t *db,
                                             const c_orm_table_meta_t *meta,
                                             int32_t pk_val, void *out_struct) {
  c_orm_error_t rc;

  c_orm_string_builder_t *sb;
  const char *sql_str;
  c_orm_query_t *query;
  const c_orm_column_meta_t *pk_col = NULL;
  size_t i;
  int has_row;

  LOG_DEBUG("c_orm_get_generic: entry");
  if (!db || !meta || !out_struct) {
    LOG_DEBUG("c_orm_get_generic: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_get_generic: exit");
    return rc;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
      break;
    }
  }

  if (!pk_col) {
    rc = C_ORM_ERROR_VALIDATION;
    LOG_DEBUG("c_orm_get_generic: exit");
    return rc;
  }

  if ((rc = c_orm_string_builder_init(&sb)) != C_ORM_OK)
    return rc;

  rc = c_orm_string_builder_append(sb, "SELECT * FROM ");
  if (rc != C_ORM_OK) {
    goto get_gen_sb_err;
  }
  rc = c_orm_append_dialect_table(sb, db, meta->name);
  if (rc != C_ORM_OK) {
    goto get_gen_sb_err;
  }
  rc = c_orm_string_builder_append(sb, " WHERE ");
  if (rc != C_ORM_OK) {
    goto get_gen_sb_err;
  }
  rc = c_orm_append_dialect_col(sb, db, pk_col->name);
  if (rc != C_ORM_OK) {
    goto get_gen_sb_err;
  }
  rc = c_orm_string_builder_append(sb, " = ");
  if (rc != C_ORM_OK) {
    goto get_gen_sb_err;
  }
  rc = c_orm_append_placeholder(
      sb, (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0,
      1U);
  if (rc != C_ORM_OK) {
    goto get_gen_sb_err;
  }

  if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
    goto get_gen_sb_err;
  }

  rc = db->vtable->prepare(db, sql_str, &query);
  if (rc != C_ORM_OK) {
    goto get_gen_sb_err;
  }
  c_orm_string_builder_free(sb);

  rc = db->vtable->bind_int32(query, 1, pk_val);
  if (rc != C_ORM_OK) {
    goto get_gen_q_err;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto get_gen_q_err;
  }

  if (!has_row) {
    rc = C_ORM_ERROR_NOT_FOUND;
    goto get_gen_q_err;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    goto get_gen_q_err;
  }
  rc = db->vtable->finalize(query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
    return rc;
  }
  LOG_DEBUG("c_orm_get_generic: exit");
  return C_ORM_OK;

get_gen_q_err: {
  c_orm_error_t fin_rc = db->vtable->finalize(query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_get_generic: exit");
  return rc;
}

get_gen_sb_err:
  c_orm_string_builder_free(sb);
  LOG_DEBUG("c_orm_get_generic: exit");
  return rc;
}

/**
 * @brief Generic dynamically constructed find_all with array allocation.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param out_array Pointer receiving allocated array of hydrated structs.
 * @param out_count Pointer receiving count of returned items.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_find_all_generic(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                       void **out_array, size_t *out_count) {
  c_orm_error_t rc;
  c_orm_string_builder_t *sb;
  const char *sql_str;
  c_orm_query_t *query;
  int has_row;
  size_t count = 0;
  size_t cap = 16;
  void *data;

  LOG_DEBUG("c_orm_find_all_generic: entry");
  if (!db || !meta || !out_array || !out_count) {
    LOG_DEBUG("c_orm_find_all_generic: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_all_generic: exit");
    return rc;
  }
  *out_array = NULL;
  *out_count = 0;

  if ((rc = c_orm_string_builder_init(&sb)) != C_ORM_OK)
    return rc;

  rc = c_orm_string_builder_append(sb, "SELECT * FROM ");
  if (rc != C_ORM_OK) {
    goto find_all_gen_sb_err;
  }
  rc = c_orm_append_dialect_table(sb, db, meta->name);
  if (rc != C_ORM_OK) {
    goto find_all_gen_sb_err;
  }

  if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
    goto find_all_gen_sb_err;
  }

  rc = db->vtable->prepare(db, sql_str, &query);
  if (rc != C_ORM_OK) {
    goto find_all_gen_sb_err;
  }
  c_orm_string_builder_free(sb);

  data = NULL;
  rc = c_orm_system_calloc(cap, meta->struct_size, &data);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_all_generic: OOM");
    goto find_all_gen_cleanup;
  }

  while (1) {
    rc = db->vtable->step(query, &has_row);
    if (rc != C_ORM_OK) {
      goto find_all_gen_cleanup;
    }
    if (!has_row)
      break;
    if (count >= cap) {
      void *new_data = NULL;
      cap *= 2;
      rc = c_orm_system_realloc(data, cap * meta->struct_size, &new_data);
      if (rc != C_ORM_OK) {
        goto find_all_gen_cleanup;
      }
      memset((char *)new_data + ((cap / 2) * meta->struct_size), 0,
             (cap - (cap / 2)) * meta->struct_size);
      data = new_data;
    }

    memset((char *)data + (count * meta->struct_size), 0, meta->struct_size);
    rc = c_orm_hydrate_row(db, query, meta,
                           (char *)data + (count * meta->struct_size));
    if (rc != C_ORM_OK) {
      if (rc == C_ORM_ERROR_EXPIRED) {
        continue;
      }
      goto find_all_gen_cleanup;
    }
    count++;
  }

  rc = db->vtable->finalize(query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_raw_rows_cleanup_free(meta, data, count);
    return rc;
  }
  *out_array = data;
  *out_count = count;
  LOG_DEBUG("c_orm_find_all_generic: exit");
  return C_ORM_OK;

find_all_gen_cleanup: {
  c_orm_error_t fin_rc;
  c_orm_api_api_raw_rows_cleanup_free(meta, data, count);
  fin_rc = db->vtable->finalize(query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_find_all_generic: exit");
  return rc;
}

find_all_gen_sb_err:
  c_orm_string_builder_free(sb);
  LOG_DEBUG("c_orm_find_all_generic: exit");
  return rc;
}
/**
 * @brief Generic dynamically constructed get by string PK.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param pk_val String primary key value.
 * @param out_struct Output struct pointer receiving hydrated data.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_get_generic_string(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                         const char *pk_val, void *out_struct) {
  c_orm_error_t rc;

  c_orm_string_builder_t *sb;
  const char *sql_str;
  c_orm_query_t *query;
  const c_orm_column_meta_t *pk_col = NULL;
  size_t i;
  int has_row;

  LOG_DEBUG("c_orm_get_generic_string: entry");
  if (!db || !meta || !pk_val || !out_struct) {
    LOG_DEBUG("c_orm_get_generic_string: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_get_generic_string: exit");
    return rc;
  }

  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      pk_col = &meta->columns[i];
      break;
    }
  }

  if (!pk_col) {
    rc = C_ORM_ERROR_VALIDATION;
    LOG_DEBUG("c_orm_get_generic_string: exit");
    return rc;
  }

  if ((rc = c_orm_string_builder_init(&sb)) != C_ORM_OK)
    return rc;

  rc = c_orm_string_builder_append(sb, "SELECT * FROM ");
  if (rc != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }
  rc = c_orm_append_dialect_table(sb, db, meta->name);
  if (rc != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }
  rc = c_orm_string_builder_append(sb, " WHERE ");
  if (rc != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }
  rc = c_orm_append_dialect_col(sb, db, pk_col->name);
  if (rc != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }
  rc = c_orm_string_builder_append(sb, " = ");
  if (rc != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }
  rc = c_orm_append_placeholder(
      sb, (db->driver_name && strcmp(db->driver_name, "postgres") == 0) ? 1 : 0,
      1U);
  if (rc != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }

  if ((rc = c_orm_string_builder_get(sb, &sql_str)) != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }

  rc = db->vtable->prepare(db, sql_str, &query);
  if (rc != C_ORM_OK) {
    goto get_gen_str_sb_err;
  }
  c_orm_string_builder_free(sb);

  rc = db->vtable->bind_string(query, 1, pk_val);
  if (rc != C_ORM_OK) {
    goto get_gen_str_q_err;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto get_gen_str_q_err;
  }

  if (!has_row) {
    rc = C_ORM_ERROR_NOT_FOUND;
    goto get_gen_str_q_err;
  }

  rc = c_orm_hydrate_row(db, query, meta, out_struct);
  if (rc != C_ORM_OK) {
    goto get_gen_str_q_err;
  }
  rc = db->vtable->finalize(query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_row_cleanup_free(meta, out_struct);
    return rc;
  }
  LOG_DEBUG("c_orm_get_generic_string: exit");
  return C_ORM_OK;

get_gen_str_q_err: {
  c_orm_error_t fin_rc = db->vtable->finalize(query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_get_generic_string: exit");
  return rc;
}

get_gen_str_sb_err:
  c_orm_string_builder_free(sb);
  LOG_DEBUG("c_orm_get_generic_string: exit");
  return rc;
}
