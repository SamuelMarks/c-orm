/**
 * @file c_orm_api_relations.h
 * @brief High-level row hydration, eager/lazy relationship loading, N+1
 * resolution, and graph sync APIs.
 */

#ifndef C_ORM_API_RELATIONS_H
#define C_ORM_API_RELATIONS_H

/* clang-format off */
#include "c_orm_db.h"
#include "c_orm_meta.h"
#include "abstract_struct.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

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
    const char *relation_name, void *out_struct);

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
    const char **relation_paths, size_t num_paths, void *out_struct);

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
                             const char *relation_name, void *out_array);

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
    size_t num_paths, void *out_array);

/**
 * @brief Hydrate an array from an already prepared and optionally bound query.
 *
 * @param db Database connection.
 * @param query Prepared and optionally bound query.
 * @param meta Table metadata.
 * @param out_array Pointer to the generic Array struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_hydrate_all(c_orm_db_t *db,
                                             c_orm_query_t *query,
                                             const c_orm_table_meta_t *meta,
                                             void *out_array);

/**
 * @brief Hydrate a struct from a row in a query, starting at a specific column
 index.
  *
  * @param db Database connection.
  * @param query Prepared and optionally bound query.
  * @param meta Table metadata.
  * @param out_struct Pointer to an already allocated struct to hydrate.
  * @param start_col The column index to start reading from.
  * @return C_ORM_OK on success.
  */
C_ORM_EXPORT c_orm_error_t c_orm_hydrate_row_from(
    c_orm_db_t *db, c_orm_query_t *query, const c_orm_table_meta_t *meta,
    void *out_struct, size_t start_col);

/**
 * @brief Hydrate a single record from a prepared query into the struct.
 *
 * @param db Database connection.
 * @param query Prepared and optionally bound query.
 * @param meta Table metadata.
 * @param out_struct Pointer to an already allocated struct to hydrate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_hydrate_row(c_orm_db_t *db,
                                             c_orm_query_t *query,
                                             const c_orm_table_meta_t *meta,
                                             void *out_struct);

/**
 * @brief Function to detect and resolve N+1 query scenarios during iteration
 *        by aggregating foreign keys into a single bulk IN clause dynamically.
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
    size_t target_relation);

/**
 * @brief Implement row caching in c_orm_identity_map_t during hydration
 *
 * @param db Database connection handling hydration.
 * @param meta Table metadata for the row being cached.
 * @param hydrated_row The raw generated struct pointer just hydrated.
 * @param out_cached_row Returns the pointer to the unique instance to use
 * (aliased).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_hydrate_cache_row(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                        void *hydrated_row, void **out_cached_row);
/**
 * @brief Execute a raw query string that returns no results.
 *
 * @param db Database connection.
 * @param sql Raw SQL statement string.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_execute_raw(c_orm_db_t *db, const char *sql);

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
                                               size_t target_relation);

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
C_ORM_EXPORT c_orm_error_t c_orm_load_relation_ext(
    c_orm_db_t *db, void *obj, const c_orm_table_meta_t *meta,
    size_t target_relation, size_t limit, size_t offset);

/**
 * @brief Proxy macro to automatically lazy load a specific struct relationship
 * seamlessly.
 *
 * Evaluates whether the specific relation logic has been fully loaded,
 * requesting the native backend to query it immediately if uninitialized.
 *
 * @param DB Database connection instance.
 * @param OBJ Pointer to the struct being referenced.
 * @param META Pointer to table metadata `c_orm_table_meta_t` defining the
 * table.
 * @param REL_INDEX Numeric index mapping the relation inside `META`.
 * @param PTR_VAR Target specific pointer inside the struct mapping to the
 * relation.
 * @param OUT_RC Output variable (`c_orm_error_t`) receiving `C_ORM_OK` if
 * already loaded or the error enum returned by `c_orm_load_relation`.
 */
#define C_ORM_LAZY_LOAD(DB, OBJ, META, REL_INDEX, PTR_VAR, OUT_RC)             \
  do {                                                                         \
    if (!(OBJ)->PTR_VAR) {                                                     \
      (OUT_RC) = c_orm_load_relation((DB), (OBJ), (META), (REL_INDEX));        \
    } else {                                                                   \
      (OUT_RC) = C_ORM_OK;                                                     \
    }                                                                          \
  } while (0)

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
                                                void *obj);

/**
 * @brief Free dynamically allocated column memory in an object.
 *
 * @param meta The table metadata.
 * @param obj The structure instance to free column allocations for.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_free_columns(const c_orm_table_meta_t *meta,
                                              void *obj);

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
                void *parent_obj, const char *relation_name);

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
    const char *relation_name, size_t limit, size_t offset);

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
                                        void *child_obj);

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
                                        void *child_obj);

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
    const char *relation_name, void *children_array, size_t num_children);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_API_RELATIONS_H */
