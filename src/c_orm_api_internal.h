/**
 * @file c_orm_api_internal.h
 * @brief Internal shared generic-array layout, row binders, cleanup helpers,
 * and dialect formatters for c_orm_api.
 */

#ifndef C_ORM_API_INTERNAL_H
#define C_ORM_API_INTERNAL_H

/* clang-format off */
#include "cdd_c_orm_meta.h"
#include "abstract_struct.h"
#include "c_orm_safe_crt.h"
#include "c_orm_api.h"
#include "c_orm_string_builder.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Generic array layout matching cdd-c.
 * @var data Pointer to contiguous array elements.
 * @var length Current number of elements stored in the array.
 * @var capacity Total allocated capacity of the array.
 */
struct Generic_Array {
  /** @brief Pointer to contiguous array elements. */
  void *data;
  /** @brief Current number of elements stored in the array. */
  size_t length;
  /** @brief Total allocated capacity of the array. */
  size_t capacity;
};

/**
 * @brief Internal infallible helper to release heap-allocated column fields.
 *
 * @param meta The table metadata.
 * @param obj The structure instance to clear column allocations for.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_columns_free(const c_orm_table_meta_t *meta, void *obj);

/**
 * @brief Checks whether a relation uses inline `(Type *data, size_t len)`
 * layout (`C_ORM_DEFINE_RELATION` sentinel `lazy_ctx_offset == (size_t)-1`).
 * @param rel Relation metadata descriptor.
 * @return 1 if inline macro layout, 0 if `Generic_Array` layout.
 */
int c_orm_api_api_calc_rel_is_inline(const c_orm_relation_meta_t *rel);

/**
 * @brief Resolves a relation's lazy-load context pointer into `*out_ctx`, or
 * sets `*out_ctx = NULL` when inline sentinel `(size_t)-1` is configured or
 * `lazy_ctx_offset` aliases `data_offset`.
 * @param obj Struct instance pointer.
 * @param rel Relation metadata descriptor.
 * @param out_ctx Output pointer receiving `c_orm_lazy_load_context_t *` or
 * NULL.
 * @param out_has_ctx Output flag set to 1 when `*out_ctx` is non-NULL, 0 when
 * absent.
 * @return C_ORM_OK.
 */
NO_DISCARD c_orm_error_t c_orm_api_api_rel_lazy_ctx(
    void *obj, const c_orm_relation_meta_t *rel,
    c_orm_lazy_load_context_t **out_ctx, int *out_has_ctx);

/**
 * @brief Determines whether a relation field on `obj` is currently loaded.
 * @param obj Struct instance pointer.
 * @param rel Relation metadata descriptor.
 * @return 1 if loaded, 0 otherwise.
 */
int c_orm_api_api_calc_rel_is_loaded(const void *obj,
                                     const c_orm_relation_meta_t *rel);

/**
 * @brief Releases heap allocations for a single relation `rel` on `obj`.
 * @param obj Parent struct instance pointer.
 * @param rel Relation metadata descriptor to release.
 * @return C_ORM_OK.
 */
c_orm_error_t
c_orm_api_api_single_rel_cleanup_free(void *obj,
                                      const c_orm_relation_meta_t *rel);

/**
 * @brief Releases both loaded relations and column heap allocations on `obj`.
 * @param meta Table metadata.
 * @param obj Struct instance to clean up.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_api_api_row_cleanup_free(const c_orm_table_meta_t *meta,
                                             void *obj);

/**
 * @brief Releases all elements and the data buffer of a `Generic_Array`.
 * @param meta Table metadata for elements.
 * @param arr Array container to clean up and reset.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_api_api_array_cleanup_free(const c_orm_table_meta_t *meta,
                                               struct Generic_Array *arr);

/**
 * @brief Find relation metadata by field name.
 * @param meta Table metadata.
 * @param rel_name Field name of the relation.
 * @param out_rel Pointer to receive found relation meta pointer.
 * @return C_ORM_OK if found, error otherwise.
 */
NO_DISCARD c_orm_error_t c_orm_api_find_relation_meta(
    const c_orm_table_meta_t *meta, const char *rel_name,
    const c_orm_relation_meta_t **out_rel);

/**
 * @brief Set a field to null in a struct.
 * @param meta Table metadata.
 * @param struct_ptr Pointer to the structure instance.
 * @param field_name Name of the field to set null.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_api_set_null_field(
    const c_orm_table_meta_t *meta, void *struct_ptr, const char *field_name);

/**
 * @brief Set an integer field in a struct.
 * @param meta Table metadata.
 * @param struct_ptr Pointer to the structure instance.
 * @param field_name Name of the integer field.
 * @param val Integer value to assign.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_api_set_int_field(const c_orm_table_meta_t *meta,
                                                 void *struct_ptr,
                                                 const char *field_name,
                                                 int64_t val);

/**
 * @brief Get an integer field from a struct.
 * @param meta Table metadata.
 * @param struct_ptr Pointer to the structure instance.
 * @param field_name Name of the integer field.
 * @param out_val Pointer to store retrieved integer.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_api_get_int_field(const c_orm_table_meta_t *meta,
                                                 const void *struct_ptr,
                                                 const char *field_name,
                                                 int64_t *out_val);

/**
 * @brief Reads an integer field from a struct or returns 0 if absent/null.
 * @param meta Table metadata.
 * @param struct_ptr Source struct pointer.
 * @param field_name Field name to look up.
 * @return Field integer value, or 0 if not found/null.
 */
int64_t c_orm_api_api_calc_get_int_or_zero(const c_orm_table_meta_t *meta,
                                           const void *struct_ptr,
                                           const char *field_name);

/**
 * @brief Binds a single struct column value into a prepared statement.
 *
 * @param db Database connection.
 * @param query Prepared statement handle.
 * @param col Column metadata descriptor.
 * @param in_struct Source struct instance.
 * @param bind_idx In/out 1-based parameter index, incremented on success.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_api_bind_single_col(
    c_orm_db_t *db, c_orm_query_t *query, const c_orm_column_meta_t *col,
    const void *in_struct, int *bind_idx);

/**
 * @brief Binds all columns of a struct into a prepared statement.
 *
 * @param db Database connection.
 * @param query Prepared statement handle.
 * @param meta Table metadata.
 * @param in_struct Source struct instance.
 * @param skip_pk Non-zero to skip primary key column.
 * @param bind_idx Pointer to current bind index (1-based), updated on exit.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_api_bind_row(c_orm_db_t *db,
                                            c_orm_query_t *query,
                                            const c_orm_table_meta_t *meta,
                                            const void *in_struct, int skip_pk,
                                            int *bind_idx);

/**
 * @brief Appends a table identifier quoted for Db2/ODBC or unquoted otherwise.
 * @param sb Target string builder.
 * @param db Database connection handle.
 * @param name Table name (optionally schema-qualified).
 * @return C_ORM_OK on success, or builder error code.
 */
NO_DISCARD c_orm_error_t c_orm_append_dialect_table(c_orm_string_builder_t *sb,
                                                    const c_orm_db_t *db,
                                                    const char *name);

/**
 * @brief Appends a column identifier quoted for Db2/ODBC or unquoted otherwise.
 * @param sb Target string builder.
 * @param db Database connection handle.
 * @param name Column name.
 * @return C_ORM_OK on success, or builder error code.
 */
NO_DISCARD c_orm_error_t c_orm_append_dialect_col(c_orm_string_builder_t *sb,
                                                  const c_orm_db_t *db,
                                                  const char *name);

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
NO_DISCARD c_orm_error_t c_orm_api_bind_pk_scalar(
    c_orm_db_t *db, c_orm_query_t *query, int bind_idx,
    const c_orm_column_meta_t *pk_col, const void *field_ptr);

/**
 * @brief Internal infallible helper to recursively release loaded relation
 * allocations.
 *
 * @param meta Metadata for the table containing the relations.
 * @param obj Pointer to the structure instance.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_relations_free(const c_orm_table_meta_t *meta, void *obj);

/**
 * @brief Releases a contiguous raw buffer of `count` hydrated structs.
 * @param meta Table metadata for elements.
 * @param rows Raw contiguous buffer pointer.
 * @param count Number of hydrated elements in `rows`.
 * @return C_ORM_OK.
 */
c_orm_error_t
c_orm_api_api_raw_rows_cleanup_free(const c_orm_table_meta_t *meta, void *rows,
                                    size_t count);

/**
 * @brief Lifecycle before-delete hook executing soft-delete updates via
 * `db->active_hook_meta`.
 * @param obj Target struct instance.
 * @param user_data Active `c_orm_db_t *` connection handle.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_soft_delete_before_hook(void *obj,
                                                       void *user_data);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_API_INTERNAL_H */
