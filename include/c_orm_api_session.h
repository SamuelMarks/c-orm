/**
 * @file c_orm_api_session.h
 * @brief High-level session, transaction, savepoint, pool, async, identity map,
 * sharding, cache, and hook APIs.
 */

#ifndef C_ORM_API_SESSION_H
#define C_ORM_API_SESSION_H

/* clang-format off */
#include "c_orm_db.h"
#include "c_orm_meta.h"
#include "abstract_struct.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Begin a database transaction.
 *
 * @param db Database connection.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_transaction_begin(c_orm_db_t *db);

/**
 * @brief Commit an active database transaction.
 *
 * @param db Database connection.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_transaction_commit(c_orm_db_t *db);

/**
 * @brief Rollback an active database transaction.
 *
 * @param db Database connection.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_transaction_rollback(c_orm_db_t *db);

/**
 * @brief Create a savepoint within an active transaction.
 *
 * @param db Database connection.
 * @param savepoint_name Name of the savepoint.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_savepoint_create(c_orm_db_t *db,
                                                  const char *savepoint_name);

/**
 * @brief Rollback to a specific savepoint.
 *
 * @param db Database connection.
 * @param savepoint_name Name of the savepoint.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_savepoint_rollback(c_orm_db_t *db,
                                                    const char *savepoint_name);

/**
 * @brief Release a savepoint.
 *
 * @param db Database connection.
 * @param savepoint_name Name of the savepoint.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_savepoint_release(c_orm_db_t *db,
                                                   const char *savepoint_name);

/**
 * @brief Registers default hooks on the given table metadata to automatically
 * set 'updated_at' to the current timestamp on update, and 'created_at' on
 * insert.
 *
 * @param meta Table metadata to modify (must be mutable before first use).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_register_timestamp_hooks(c_orm_table_meta_t *meta);

/**
 * @brief Registers a soft-delete hook on the given table metadata.
 * Instead of deleting the row, it will update 'deleted_at' to the current
 * timestamp.
 *
 * @param meta Table metadata to modify.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_register_soft_delete_hook(c_orm_table_meta_t *meta);

/**
 * @brief Initialize an identity map.
 * @param map Pointer to the identity map.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_init(c_orm_identity_map_t *map);

/**
 * @brief Opaque connection pool handle.
 */
typedef struct c_orm_pool c_orm_pool_t;

/**
 * @brief Initializes a thread-safe connection pool with wait timeouts and retry
 * logic.
 *
 * @param url Connection string.
 * @param min_conns Minimum number of connections to keep alive.
 * @param max_conns Maximum number of connections.
 * @param timeout_ms Milliseconds to wait before failing to acquire a
 * connection.
 * @param out_pool Pointer to receive the initialized pool.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_pool_init(const char *url, int min_conns,
                                           int max_conns, int timeout_ms,
                                           c_orm_pool_t **out_pool);

/**
 * @brief Acquire a session-based connection from the pool.
 *
 * @param pool The connection pool.
 * @param out_db Pointer to receive the acquired db connection session.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_pool_acquire(c_orm_pool_t *pool,
                                              c_orm_db_t **out_db);

/**
 * @brief Safely return a session-based connection to the pool.
 *
 * @param pool The connection pool.
 * @param db The connection to release.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_pool_release(c_orm_pool_t *pool,
                                              c_orm_db_t *db);

/**
 * @brief Destroy the connection pool.
 *
 * @param pool The pool to destroy.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_pool_destroy(c_orm_pool_t *pool);

/**
 * @brief Snapshot live telemetry metrics for a connection pool.
 *
 * @param pool The connection pool handle.
 * @param out_telemetry Output structure populated with active/idle counts,
 * exhaustion count, average wait time, and aggregated slow query count.
 * @return C_ORM_OK on success, or C_ORM_ERROR_VALIDATION on NULL arguments.
 */
C_ORM_EXPORT c_orm_error_t c_orm_pool_get_telemetry(
    c_orm_pool_t *pool, c_orm_pool_telemetry_t *out_telemetry);

/**
 * @brief Interceptor hooks for plugin architecture (Steps 194-199).
 *
 * Provides a standard callback interface injected before and after SQL queries.
 */

/**
 * @brief Register a query interceptor plugin (Step 195).
 *
 * Useful for SQL query logging (Step 197) and profiling (Step 198).
 *
 * @param db Database connection.
 * @param hook The interceptor callback.
 * @param context Opaque user data for the plugin.
 */
C_ORM_EXPORT c_orm_error_t c_orm_register_query_interceptor(
    c_orm_db_t *db, c_orm_interceptor_cb hook, void *context);

/**
 * @brief Register a hydration interceptor plugin (Step 196).
 *
 * @param db Database connection.
 * @param hook The interceptor callback.
 * @param context Opaque user data for the plugin.
 */
C_ORM_EXPORT c_orm_error_t c_orm_register_hydration_interceptor(
    c_orm_db_t *db, c_orm_interceptor_cb hook, void *context);

/**
 * @brief Completion callback signature for asynchronous ORM operations.
 * @param status Operation result error code.
 * @param ctx Opaque user context pointer.
 * @return C_ORM_OK on success, or an error code.
 */
typedef c_orm_error_t (*c_orm_async_cb_t)(c_orm_error_t status, void *ctx);

/**
 * @brief Async execution wrapper for record insertion (Steps 207-210).
 *
 * When `C_ORM_THREADING=OFF` or no external event loop is bound, falls back to
 * synchronous execution on the calling thread and invokes `cb` inline before
 * returning.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Pointer to data.
 * @param cb Callback function executed upon completion.
 * @param ctx User context for callback.
 * @return C_ORM_OK on success, or error code propagated from `c_orm_insert` or
 * `cb`.
 */
C_ORM_EXPORT c_orm_error_t c_orm_insert_async(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_struct,
                                              c_orm_async_cb_t cb, void *ctx);

/**
 * @brief Asynchronous fetch all records wrapper (Step 209).
 *
 * When `C_ORM_THREADING=OFF` or no external event loop is bound, falls back to
 * synchronous execution on the calling thread and invokes `cb` inline before
 * returning.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param out_array Pointer to output array.
 * @param cb Callback function on completion.
 * @param ctx User context passed to callback.
 * @return C_ORM_OK on success, or error code propagated from `c_orm_find_all`
 * or `cb`.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_all_async(c_orm_db_t *db,
                                                const c_orm_table_meta_t *meta,
                                                void *out_array,
                                                c_orm_async_cb_t cb, void *ctx);

/**
 * @brief Asynchronous record update wrapper.
 *
 * Dispatches through `db->modality` / `db->modality_ctx` when configured, or
 * executes inline and invokes `cb` before returning.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Struct instance containing updated column values and PK.
 * @param cb Optional completion callback.
 * @param ctx User context passed to `cb`.
 * @return C_ORM_OK on success, or error code from `c_orm_update` / `cb`.
 */
C_ORM_EXPORT c_orm_error_t c_orm_update_async(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_struct,
                                              c_orm_async_cb_t cb, void *ctx);

/**
 * @brief Asynchronous record deletion wrapper.
 *
 * Dispatches through `db->modality` / `db->modality_ctx` when configured, or
 * executes inline and invokes `cb` before returning.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Struct instance identifying the row to delete.
 * @param cb Optional completion callback.
 * @param ctx User context passed to `cb`.
 * @return C_ORM_OK on success, or error code from `c_orm_delete` / `cb`.
 */
C_ORM_EXPORT c_orm_error_t c_orm_delete_async(c_orm_db_t *db,
                                              const c_orm_table_meta_t *meta,
                                              const void *in_struct,
                                              c_orm_async_cb_t cb, void *ctx);

/**
 * @brief Asynchronous raw SQL execution wrapper.
 *
 * Dispatches through `db->modality` / `db->modality_ctx` when configured, or
 * executes inline and invokes `cb` before returning.
 *
 * @param db Database connection.
 * @param sql Raw SQL statement string.
 * @param cb Optional completion callback.
 * @param ctx User context passed to `cb`.
 * @return C_ORM_OK on success, or error code from `c_orm_execute_raw` / `cb`.
 */
C_ORM_EXPORT c_orm_error_t c_orm_execute_raw_async(c_orm_db_t *db,
                                                   const char *sql,
                                                   c_orm_async_cb_t cb,
                                                   void *ctx);

/**
 * @brief Free an identity map.
 * @param map Pointer to the identity map.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_free(c_orm_identity_map_t *map);

/**
 * @brief Attach an identity map to a database connection or session for
 * caching.
 * @param db Pointer to the database connection.
 * @param map Pointer to the identity map.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_db_attach_identity_map(c_orm_db_t *db, c_orm_identity_map_t *map);

/**
 * @brief Add or retrieve an object from the identity map by integer PK.
 * @param map Pointer to the identity map.
 * @param table Pointer to the table metadata.
 * @param pk_int The integer primary key.
 * @param object_ptr The object to store (if not found).
 * @param out_object Pointer to receive the cached object.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_get_or_set_int(
    c_orm_identity_map_t *map, const c_orm_table_meta_t *table, int32_t pk_int,
    void *object_ptr, void **out_object);

/**
 * @brief Add or retrieve an object from the identity map by string PK.
 * @param map Pointer to the identity map.
 * @param table Pointer to the table metadata.
 * @param pk_str The string primary key.
 * @param object_ptr The object to store (if not found).
 * @param out_object Pointer to receive the cached object.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_get_or_set_str(
    c_orm_identity_map_t *map, const c_orm_table_meta_t *table,
    const char *pk_str, void *object_ptr, void **out_object);

/**
 * @brief Add support for SQLite specific PRAGMAs via ORM config (Step 200).
 *
 * Executed automatically during connection initialization if provided.
 *
 * @param db Database connection.
 * @param pragma_string Raw PRAGMA statement to execute (e.g. `PRAGMA
 * foreign_keys = ON;`).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_config_sqlite_pragma(c_orm_db_t *db, const char *pragma_string);

/**
 * @brief Add support for Postgres specific SET statements via ORM config (Step
 * 201).
 *
 * @param db Database connection.
 * @param set_string Raw SET statement (e.g. `SET timezone = 'UTC';`).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_config_postgres_set(c_orm_db_t *db,
                                                     const char *set_string);

/**
 * @brief Add support for MySQL specific session variables via ORM config (Step
 * 202).
 *
 * @param db Database connection.
 * @param session_var_string Raw session string (e.g. `SET SESSION sql_mode =
 * 'STRICT_ALL_TABLES';`).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_config_mysql_session(c_orm_db_t *db, const char *session_var_string);

/**
 * @brief Opaque shard manager context.
 */
typedef struct c_orm_shard_manager c_orm_shard_manager_t;

/**
 * @brief Initialize table partitioning helpers and sharding support (Steps 203,
 * 204).
 *
 * @param num_shards Total number of database shards configured.
 * @param out_manager Pointer to receive initialized manager instance.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_shard_manager_init(
    size_t num_shards, c_orm_shard_manager_t **out_manager);

/**
 * @brief Bind a database connection (node) to a shard index.
 *
 * @param manager The shard manager.
 * @param index Shard index (0 to num_shards - 1).
 * @param node Live connection to the specific database instance.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_shard_manager_add_node(
    c_orm_shard_manager_t *manager, size_t index, c_orm_db_t *node);

/**
 * @brief Implement hash-based shard routing algorithm (Step 205).
 *
 * @param manager The shard manager.
 * @param routing_key String key to hash across available shards.
 * @param out_node Pointer to receive the specific db connection to execute
 * against.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_shard_route_hash(c_orm_shard_manager_t *manager, const char *routing_key,
                       c_orm_db_t **out_node);

/**
 * @brief Free resources linked to the shard manager.
 *
 * @param manager The shard manager.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_shard_manager_free(c_orm_shard_manager_t *manager);

/**
 * @brief Execute a scatter-gather find_all query across all shards in parallel.
 *
 * @param manager The shard manager.
 * @param meta The table metadata to query.
 * @param out_array Pointer to a void* to receive the dynamically allocated
 * combined results array.
 * @param out_count Pointer to receive the total number of combined results.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_scatter_gather_generic(
    c_orm_shard_manager_t *manager, const c_orm_table_meta_t *meta,
    void **out_array, size_t *out_count);

/**
 * @brief Asynchronous fetch by 32-bit integer primary key wrapper.
 *
 * Dispatches through `db->modality` / `db->modality_ctx` when configured, or
 * executes inline and invokes `cb` before returning.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param id 32-bit integer primary key value.
 * @param out_struct Output struct pointer to hydrate.
 * @param cb Optional completion callback.
 * @param ctx User context passed to `cb`.
 * @return C_ORM_OK on success, or error code from `c_orm_find_by_id_int32` /
 * `cb`.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_by_id_int32_async(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, int32_t id,
    void *out_struct, c_orm_async_cb_t cb, void *ctx);

/**
 * @brief Escapes a string to prevent SQL injection vulnerabilities (Steps 241,
 * 242).
 *
 * Designed to sanitize input buffers bound dynamically into abstract struct
 * mapping pipelines when parameterized bindings are unavailable (e.g., dynamic
 * IN clause array construction).
 *
 * @param db Database connection handling dialect-specific escaping rules.
 * @param input Raw string to sanitize.
 * @param output Pre-allocated buffer to store escaped string.
 * @param output_size Size of the pre-allocated output buffer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY if output buffer is too
 * small.
 */
C_ORM_EXPORT c_orm_error_t c_orm_escape_string(c_orm_db_t *db,
                                               const char *input, char *output,
                                               size_t output_size);

/**
 * @brief Implement prepared statement caching at the session level (Steps 243,
 * 244).
 *
 * Eviction policy implements LRU logic wrapping active `c_orm_query_t`
 * structures locally bound to the `c_orm_db_t` handle.
 *
 * @param db Database connection.
 * @param cache_size Number of statements to cache.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_enable_statement_caching(c_orm_db_t *db,
                                                          size_t cache_size);

/**
 * @brief Disable statement caching and free resources.
 *
 * @param db Database connection.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_disable_statement_caching(c_orm_db_t *db);

/**
 * @brief Prepare a statement, potentially pulling from cache.
 *
 * @param db Database connection.
 * @param sql SQL string.
 * @param out_query Pointer to receive the query handle.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_prepare_cached(c_orm_db_t *db, const char *sql,
                                                c_orm_query_t **out_query);

/**
 * @brief Finalize a statement or return it to the cache.
 *
 * @param db Database connection.
 * @param query Query handle.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_finalize_cached(c_orm_db_t *db,
                                                 c_orm_query_t *query);

#ifdef C_ORM_TEST_ALLOCATOR
/**
 * @brief Flag to simulate cached finalize failure.
 */
C_ORM_EXPORT extern int c_orm_mock_finalize_cached_fail;

/**
 * @brief Countdown counter to simulate cached finalize failure.
 */
C_ORM_EXPORT extern int c_orm_mock_finalize_cached_countdown;

/**
 * @brief Countdown counter to simulate find_relation_meta failure.
 */
C_ORM_EXPORT extern int c_orm_mock_find_relation_meta_countdown;

/**
 * @brief Flag to simulate c_orm_fclose failure.
 */
C_ORM_EXPORT extern int c_orm_mock_fclose_fail;
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @name Generic CRUD Backend
 * @{
 */

/**
 * @brief Connects to any supported database backend dispatched by URL scheme.
 *
 * Recognizes `sqlite://` (or bare file paths), `postgres://`, `postgresql://`,
 * `mysql://`, `mariadb://`, `memory://`, `odbc://`, and `db2://`.
 *
 * @param url Connection URL or SQLite path.
 * @param out_db Output pointer receiving connected database handle.
 * @return C_ORM_OK on success, or driver-specific error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_connect_url(const char *url,
                                             c_orm_db_t **out_db);

/** @} */

#ifdef __EMSCRIPTEN__
/**
 * @brief Callback invoked when Emscripten IDBFS syncfs completes.
 * @param status C_ORM_OK on success, or error code on sync failure.
 * @return C_ORM_OK on success.
 */
typedef c_orm_error_t (*c_orm_wasm_sync_cb_t)(c_orm_error_t status);

/**
 * @brief Emscripten specific initialization hook to mount and sync IDBFS.
 * @param callback Callback function to invoke when syncfs completes.
 * @return C_ORM_OK on success, or an error code on formatting failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_wasm_init_fs(c_orm_wasm_sync_cb_t callback);
#endif

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_API_SESSION_H */
