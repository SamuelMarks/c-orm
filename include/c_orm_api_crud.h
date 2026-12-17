/**
 * @file c_orm_api_crud.h
 * @brief High-level CRUD, batch, upsert, optimistic locking, and streaming
 * iterator APIs for c-orm.
 */

#ifndef C_ORM_API_CRUD_H
#define C_ORM_API_CRUD_H

/* clang-format off */
#include "c_orm_db.h"
#include "c_orm_meta.h"
#include "abstract_struct.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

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
                       int32_t id_val, void *out_struct);

/**
 * @brief Find a single record by an exact fixed-point decimal primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Pointer to the decimal primary key value to search for.
 * @param out_struct Pointer to an already allocated struct to hydrate.
 * @return C_ORM_OK on success, C_ORM_ERROR_NOT_FOUND if no row, or error code.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_find_by_id_decimal(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                         const c_orm_decimal_t *id_val, void *out_struct);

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
    const struct CddCVariant *key_values, void *out_struct);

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
    const struct CddCVariant *key_values, const void *in_struct);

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
    const struct CddCVariant *key_values);

/**
 * @brief Find all records.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param out_array Pointer to the generic Array struct. Data will be allocated
 * dynamically.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_all(c_orm_db_t *db,
                                          const c_orm_table_meta_t *meta,
                                          void *out_array);

/**
 * @brief Insert a new record into the database.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Pointer to the struct containing data to insert.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_insert(c_orm_db_t *db,
                                        const c_orm_table_meta_t *meta,
                                        const void *in_struct);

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
typedef enum {
  C_ORM_ON_CONFLICT_FAIL = 0,
  C_ORM_ON_CONFLICT_DO_NOTHING = 1,
  C_ORM_ON_CONFLICT_DO_UPDATE = 2
} c_orm_on_conflict_t;

/**
 * @brief Progress callback invoked after each batch chunk completes.
 * @param processed Number of items processed so far.
 * @param total Total number of items in the batch.
 * @param ctx User context pointer.
 * @return C_ORM_OK to continue, or non-zero error code to abort and roll back.
 */
typedef c_orm_error_t (*c_orm_batch_progress_cb)(size_t processed, size_t total,
                                                 void *ctx);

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
    c_orm_batch_progress_cb progress_cb, void *progress_ctx);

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
                                              size_t chunk_size);

struct c_orm_iterator;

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
    size_t chunk_size, struct c_orm_iterator **out_iter);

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
                                               size_t *out_num_fetched);

/**
 * @brief Close and free the iterator.
 *
 * @param iter The iterator to free.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_iterator_close(struct c_orm_iterator *iter);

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
                                              size_t chunk_size);

/**
 * @brief Delete records matching the PKs in the given array in bulk.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_array Pointer to an array of structs containing the PKs to delete.
 * @param num_items The total number of structs in the array.
 * @param chunk_size The number of structs to process per SQL query. 0 to
 * auto-calculate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_batch(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_array,
                                              size_t num_items,
                                              size_t chunk_size);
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
                                      const void *in_struct);

/**
 * @brief Upsert a single record (`MERGE INTO` on Db2/ODBC, `ON CONFLICT DO
 * UPDATE` on SQLite/PostgreSQL, `ON DUPLICATE KEY UPDATE` on MySQL).
 *
 * @param db Database connection.
 * @param meta Table metadata (must have at least one primary key column).
 * @param in_struct Pointer to record structure containing primary key and data.
 * @return C_ORM_OK on success, or an error enum on failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_upsert(c_orm_db_t *db,
                                        const c_orm_table_meta_t *meta,
                                        const void *in_struct);

/**
 * @brief Upsert an array of records in bulk (`MERGE INTO ... USING (VALUES
 * ...)` on Db2/ODBC, `ON CONFLICT DO UPDATE` on SQLite/PostgreSQL, `ON
 * DUPLICATE KEY UPDATE` on MySQL).
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_array Pointer to array of record structs.
 * @param num_items Total number of records in the array.
 * @param chunk_size Maximum records per statement (0 to auto-calculate).
 * @return C_ORM_OK on success, or an error enum on failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_upsert_batch(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_array,
                                              size_t num_items,
                                              size_t chunk_size);
/**
 * @brief Update an existing record in the database by its primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Pointer to the struct containing the updated data (and PK).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_update(c_orm_db_t *db,
                                        const c_orm_table_meta_t *meta,
                                        const void *in_struct);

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
                                        const void *in_struct);

/**
 * @brief Delete a record from the database by its primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key value to delete.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_by_id_int32(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, int32_t id_val);

/**
 * @brief Delete a record from the database by its string primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id_val Primary key string to delete.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_by_id_string(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, const char *id_val);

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
                                                size_t num_fields);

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
                                              int32_t id, int *out_exists);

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
                                               const char *id, int *out_exists);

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
                         void *out_array, size_t limit, size_t offset);

/**
 * @brief Delete all objects from a table.
 * @param db Database handle.
 * @param meta Table metadata.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_all(c_orm_db_t *db,
                                            const c_orm_table_meta_t *meta);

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
                        const char *id_val, void *out_struct);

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
    void *out_struct);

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
    void *out_struct);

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
C_ORM_EXPORT c_orm_error_t
c_orm_update_optimistic(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                        const char *version_column_name, const void *in_struct);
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
    const char *value, void *out_struct);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_API_CRUD_H */
