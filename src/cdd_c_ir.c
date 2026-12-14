/**
 * @file cdd_c_ir.c
 * @brief Implementation of the top-level Intermediate Representation for CDD-C
 *
 * @author Samuel Marks
 */

/* clang-format off */
#include "cdd_c_ir.h"
#include <stdlib.h>
#include <string.h>
#include "c_orm_meta.h"
/* clang-format on */

/**
 * @brief Initialize a CDD-C intermediate representation structure.
 * @param ir Pointer to the IR structure to initialize.
 * @return C_ORM_OK on success, or C_ORM_ERROR_UNKNOWN if ir is NULL.
 */
c_orm_error_t cdd_c_ir_init(cdd_c_ir_t *ir) {
  if (!ir)
    return C_ORM_ERROR_UNKNOWN;
  ir->tables = NULL;
  ir->n_tables = 0;
  ir->capacity_tables = 0;

  ir->projections = NULL;
  ir->n_projections = 0;
  ir->capacity_projections = 0;
  return C_ORM_OK;
}

c_orm_error_t cdd_c_ir_add_table(cdd_c_ir_t *ir,
                                 const struct sql_table_t *table) {
  struct sql_table_t *new_tables = NULL;
  size_t new_cap;
  if (!ir || !table)
    return C_ORM_ERROR_UNKNOWN;

  if (ir->n_tables >= ir->capacity_tables) {
    c_orm_error_t rc;
    new_cap = ir->capacity_tables == 0 ? 4 : ir->capacity_tables * 2;
    rc = c_orm_system_realloc(ir->tables, new_cap * sizeof(struct sql_table_t),
                              (void **)&new_tables);
    if (rc != C_ORM_OK)
      return rc;
    ir->tables = new_tables;
    ir->capacity_tables = new_cap;
  }

  ir->tables[ir->n_tables] =
      *table; /* Shallow copy: assumes ownership is transferred */
  ir->n_tables++;
  return C_ORM_OK;
}

/**
 * @brief Duplicates a query projection into a destination structure.
 * @param dest Destination query projection pointer.
 * @param src Source query projection pointer.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t duplicate_projection(cdd_c_query_projection_t *dest,
                                          const cdd_c_query_projection_t *src) {
  size_t i;
  c_orm_error_t rc;
  dest->fields = NULL;
  dest->n_fields = 0;
  dest->capacity = 0;
  dest->source_table = NULL;
  dest->mapping_meta.target_name = NULL;
  dest->mapping_meta.kind = src->mapping_meta.kind;
  for (i = 0; i < src->n_fields; ++i) {
    rc = cdd_c_query_projection_add_field(dest, &src->fields[i]);
    if (rc != C_ORM_OK) {
      cdd_c_query_projection_free(dest);
      return rc;
    }
  }
  if (src->source_table) {
    rc = c_orm_strdup(src->source_table, &dest->source_table);
    if (rc != C_ORM_OK) {
      cdd_c_query_projection_free(dest);
      return rc;
    }
  }
  dest->mapping_meta.kind = src->mapping_meta.kind;
  if (src->mapping_meta.target_name) {
    rc = c_orm_strdup(src->mapping_meta.target_name,
                      &dest->mapping_meta.target_name);
    if (rc != C_ORM_OK) {
      cdd_c_query_projection_free(dest);
      return rc;
    }
  } else {
    dest->mapping_meta.target_name = NULL;
  }
  return C_ORM_OK;
}

c_orm_error_t cdd_c_ir_add_projection(cdd_c_ir_t *ir,
                                      const cdd_c_query_projection_t *proj) {
  cdd_c_query_projection_t *new_projs = NULL;
  size_t new_cap;
  c_orm_error_t rc;
  if (!ir || !proj)
    return C_ORM_ERROR_UNKNOWN;

  if (ir->n_projections >= ir->capacity_projections) {
    new_cap = ir->capacity_projections == 0 ? 4 : ir->capacity_projections * 2;
    rc = c_orm_system_realloc(ir->projections,
                              new_cap * sizeof(cdd_c_query_projection_t),
                              (void **)&new_projs);
    if (rc != C_ORM_OK)
      return rc;
    ir->projections = new_projs;
    ir->capacity_projections = new_cap;
  }

  rc = duplicate_projection(&ir->projections[ir->n_projections], proj);
  if (rc != C_ORM_OK)
    return rc;

  ir->n_projections++;
  return C_ORM_OK;
}

c_orm_error_t cdd_c_ir_free(cdd_c_ir_t *ir) {
  size_t i;
  if (!ir)
    return C_ORM_ERROR_UNKNOWN;

  for (i = 0; i < ir->n_tables; ++i) {
    sql_table_free(&ir->tables[i]);
  }
  c_orm_system_free(ir->tables);

  for (i = 0; i < ir->n_projections; ++i) {
    cdd_c_query_projection_free(&ir->projections[i]);
  }
  c_orm_system_free(ir->projections);

  ir->tables = NULL;
  ir->n_tables = 0;
  ir->capacity_tables = 0;

  ir->projections = NULL;
  ir->n_projections = 0;
  ir->capacity_projections = 0;
  return C_ORM_OK;
}

c_orm_error_t parse_sql_into_ir(const char *sql_data, cdd_c_ir_t *out_ir) {
  struct sql_token_list_t *list = NULL;
  struct sql_table_t *table = NULL;
  cdd_c_query_projection_t *proj = NULL;
  struct sql_parse_error_t err;
  az_span span;
  c_orm_error_t rc;
  size_t i;
  size_t start_idx = 0;
  size_t orig_n_tables;
  size_t orig_n_projs;
  int orig_tables_empty;
  int orig_projs_empty;
  int in_table = 0;
  int in_select = 0;

  if (!sql_data || !out_ir)
    return C_ORM_ERROR_UNKNOWN;

  orig_n_tables = out_ir->n_tables;
  orig_n_projs = out_ir->n_projections;
  orig_tables_empty = (out_ir->tables == NULL) ? 1 : 0;
  orig_projs_empty = (out_ir->projections == NULL) ? 1 : 0;

  span = az_span_create_from_str(sql_data);
  rc = sql_lex(span, &list);
  if (rc != C_ORM_OK)
    return rc;

  for (i = 0; i < list->size; ++i) {
    if (!in_table && !in_select && list->tokens[i].kind == SQL_TOKEN_KEYWORD) {
      if (list->tokens[i].length == 6 &&
          strncmp(list->tokens[i].start, "CREATE", 6) == 0) {
        start_idx = i;
        in_table = 1;
      } else if (list->tokens[i].length == 6 &&
                 strncmp(list->tokens[i].start, "SELECT", 6) == 0) {
        start_idx = i;
        in_select = 1;
      }
    }

    if ((in_table || in_select) &&
        list->tokens[i].kind == SQL_TOKEN_SEMICOLON) {
      struct sql_token_list_t sublist;
      sublist.tokens = &list->tokens[start_idx];
      sublist.size = i - start_idx + 1;
      sublist.capacity = sublist.size;

      if (in_table) {
        table = NULL;
        rc = sql_parse_table(&sublist, &table, &err);
        if (rc != C_ORM_OK) {
          goto cleanup_err;
        }
        rc = cdd_c_ir_add_table(out_ir, table);
        if (rc != C_ORM_OK) {
          goto cleanup_err;
        }
        c_orm_system_free(table);
        table = NULL;
        in_table = 0;
      } else {
        proj = NULL;
        rc = sql_parse_select(&sublist, &proj, &err);
        if (rc != C_ORM_OK) {
          goto cleanup_err;
        }
        rc = cdd_c_ir_add_projection(out_ir, proj);
        if (rc != C_ORM_OK) {
          goto cleanup_err;
        }
        cdd_c_query_projection_free(proj);
        c_orm_system_free(proj);
        proj = NULL;
        in_select = 0;
      }
    }
  }

  /* Process RETURNING if present, could be attached to INSERT/UPDATE/DELETE */
  /* For now, parse them as separate projections if standalone RETURNING keyword
   * appears */
  proj = NULL;
  rc = sql_parse_returning(list, &proj, &err);
  if (rc != C_ORM_OK) {
    goto cleanup_err;
  }
  rc = cdd_c_ir_add_projection(out_ir, proj);
  if (rc != C_ORM_OK) {
    goto cleanup_err;
  }
  cdd_c_query_projection_free(proj);
  c_orm_system_free(proj);
  proj = NULL;

  return sql_token_list_free(list);

cleanup_err:
  if (table) {
    sql_table_free(table);
    c_orm_system_free(table);
  }
  if (proj) {
    cdd_c_query_projection_free(proj);
    c_orm_system_free(proj);
  }
  while (out_ir->n_tables > orig_n_tables) {
    out_ir->n_tables--;
    sql_table_free(&out_ir->tables[out_ir->n_tables]);
  }
  if (orig_tables_empty && out_ir->tables) {
    c_orm_system_free(out_ir->tables);
    out_ir->tables = NULL;
    out_ir->capacity_tables = 0;
  }
  while (out_ir->n_projections > orig_n_projs) {
    out_ir->n_projections--;
    cdd_c_query_projection_free(&out_ir->projections[out_ir->n_projections]);
  }
  if (orig_projs_empty && out_ir->projections) {
    c_orm_system_free(out_ir->projections);
    out_ir->projections = NULL;
    out_ir->capacity_projections = 0;
  }
  sql_token_list_free(list);
  return rc;
}
