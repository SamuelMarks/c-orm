/**
 * @file test_api_mocks.h
 * @brief Prototypes for shared mock driver vtable and allocator callbacks in
 * c_orm_api tests.
 */

#ifndef C_ORM_TEST_API_MOCKS_H
#define C_ORM_TEST_API_MOCKS_H

/* clang-format off */
#include "c_orm_api.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/** @brief Runs deterministic OOM allocation sweep across `max_allocs` points.
 */
#define TEST_OOM(test_func, max_allocs)                                        \
  do {                                                                         \
    printf("TEST_OOM %s\n", #test_func);                                       \
    test_oom_runner(test_func, max_allocs);                                    \
  } while (0)

/** @brief Runs deterministic DB driver failure sweep across `max_calls` points.
 */
#define TEST_DB(test_func, max_calls) test_db_runner(test_func, max_calls)

/**
 * @brief Async query completion callback for testing.
 * @param err Error enum.
 * @param ctx Context pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_dummy_cb(c_orm_error_t err, void *ctx);

/**
 * @brief Batch operation progress callback.
 *
 * @param p Number of items processed so far.
 * @param t Total items to process.
 * @param ctx User context pointer.
 * @return C_ORM_OK, or C_ORM_ERROR_VALIDATION if ctx points to -1.
 */
c_orm_error_t test_api_dummy_batch_progress(size_t p, size_t t, void *ctx);

/**
 * @brief Lifecycle hook callback that succeeds.
 *
 * @param st Struct instance pointer.
 * @param user_data User data context pointer.
 */
c_orm_error_t test_api_dummy_lifecycle_hook(void *st, void *user_data);

/**
 * @brief Lifecycle hook callback that fails.
 *
 * @param st Struct instance pointer.
 * @param user_data User data context pointer.
 */
c_orm_error_t test_api_dummy_failing_hook(void *st, void *user_data);

/**
 * @brief Mock decryption routine for testing.
 *
 * @param in Input encrypted bytes.
 * @param ins Input byte length.
 * @param ctx Encryption context pointer.
 * @param out Output decrypted buffer pointer.
 * @param outs Output decrypted byte length pointer.
 */
c_orm_error_t test_api_mock_decrypt(const void *in, size_t ins, void *ctx,
                                    void **out, size_t *outs);

/**
 * @brief Mock encryption routine for testing.
 *
 * @param in Input plaintext bytes.
 * @param ins Input byte length.
 * @param ctx Encryption context pointer.
 * @param out Output encrypted buffer pointer.
 * @param outs Output encrypted byte length pointer.
 */
c_orm_error_t test_api_mock_encrypt(const void *in, size_t ins, void *ctx,
                                    void **out, size_t *outs);

/**
 * @brief Helper to free table metadata columns.
 *
 * @param meta Table metadata pointer.
 * @param obj Structure instance pointer.
 */
void test_free_meta_data(const c_orm_table_meta_t *meta, void *obj);

/**
 * @brief Mock malloc with injection failure support.
 *
 * @param size Number of bytes to allocate.
 * @param out_ptr Output pointer receiving allocated address.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on failure.
 */
c_orm_error_t test_api_mock_malloc_fail(size_t size, void **out_ptr);

/**
 * @brief Mock realloc with injection failure support.
 *
 * @param ptr Existing buffer pointer.
 * @param size New size in bytes.
 * @param out_ptr Output pointer receiving reallocated address.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on failure.
 */
c_orm_error_t test_api_mock_realloc_fail(void *ptr, size_t size,
                                         void **out_ptr);

/**
 * @brief Mock free tracking allocations.
 *
 * @param ptr Pointer to memory to free.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_free(void *ptr);

/**
 * @brief Free all tracked mock allocations.
 */
void test_api_free_tracked(void);

/**
 * @brief Mock is_null query column check.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param out Output pointer to store is_null boolean flag.
 */
c_orm_error_t test_api_mock_is_null(c_orm_query_t *q, int i, int *out);

/**
 * @brief Mock query preparation.
 *
 * @param db Database handle.
 * @param sql SQL query string.
 * @param out Output query handle pointer.
 */
c_orm_error_t test_api_mock_prepare(c_orm_db_t *db, const char *sql,
                                    c_orm_query_t **out);

/**
 * @brief Mock query step operation.
 *
 * @param q Query handle.
 * @param out Output step result pointer.
 */
c_orm_error_t test_api_mock_step(c_orm_query_t *q, int *out);

/**
 * @brief Mock get_string column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param out Output string pointer.
 */
c_orm_error_t test_api_mock_get_string(c_orm_query_t *q, int i,
                                       const char **out);

/**
 * @brief Mock bind_int32 query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v 32-bit integer value.
 */
c_orm_error_t test_api_mock_bind_int32(c_orm_query_t *q, int i, int32_t v);

/**
 * @brief Mock bind_int64 query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v 64-bit integer value.
 */
c_orm_error_t test_api_mock_bind_int64(c_orm_query_t *q, int i, int64_t v);

/**
 * @brief Mock bind_double query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Double value.
 */
c_orm_error_t test_api_mock_bind_double(c_orm_query_t *q, int i, double v);

/**
 * @brief Mock bind_string query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v String value.
 */
c_orm_error_t test_api_mock_bind_string(c_orm_query_t *q, int i, const char *v);

/**
 * @brief Mock bind_blob query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Blob data pointer.
 * @param s Blob byte length.
 */
c_orm_error_t test_api_mock_bind_blob(c_orm_query_t *q, int i, const void *v,
                                      size_t s);

/**
 * @brief Mock bind_null query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 */
c_orm_error_t test_api_mock_bind_null(c_orm_query_t *q, int i);

/**
 * @brief Mock get_int32 column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output 32-bit integer pointer.
 */
c_orm_error_t test_api_mock_get_int32(c_orm_query_t *q, int i, int32_t *o);

/**
 * @brief Mock get_int64 column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output 64-bit integer pointer.
 */
c_orm_error_t test_api_mock_get_int64(c_orm_query_t *q, int i, int64_t *o);

/**
 * @brief Mock get_double column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output double pointer.
 */
c_orm_error_t test_api_mock_get_double(c_orm_query_t *q, int i, double *o);

/**
 * @brief Mock get_blob column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output blob data pointer.
 * @param s Output blob size pointer.
 */
c_orm_error_t test_api_mock_get_blob(c_orm_query_t *q, int i, const void **o,
                                     size_t *s);

/**
 * @brief Mock query finalization.
 *
 * @param q Query handle to finalize.
 */
c_orm_error_t test_api_mock_finalize(c_orm_query_t *q);

/**
 * @brief Mock query reset operation.
 *
 * @param q Query handle to reset.
 */
c_orm_error_t test_api_mock_reset(c_orm_query_t *q);

/**
 * @brief Mock get_last_insert_rowid operation.
 *
 * @param db Database handle.
 * @param out_id Output pointer to receive last insert rowid.
 */
c_orm_error_t test_api_mock_get_last_insert_rowid(c_orm_db_t *db,
                                                  int64_t *out_id);

/**
 * @brief Initialize mock database vtable functions.
 */
void test_api_setup_vt(void);

/**
 * @brief Mock query step callback producing a finite sequence of rows.
 * @param q Query pointer.
 * @param has_row Output receiving 1 if row exists, 0 otherwise.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_step_sequence(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock get_int32 returning g_mock_child_fk_id.
 * @param q Query pointer.
 * @param index Column index.
 * @param val Output pointer receiving foreign key value.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_get_int32_fk(c_orm_query_t *q, int index,
                                         int32_t *val);

/**
 * @brief Mock get_string returning NULL string.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param val Output pointer to receive string pointer.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_get_string_null(c_orm_query_t *q, int index,
                                            const char **val);

/**
 * @brief Mock is_null always returning false.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param is_null Output pointer to receive 0 flag.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_is_null_false(c_orm_query_t *q, int index,
                                          int *is_null);

/**
 * @brief Mock is_null always returning true.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param is_null Output pointer to receive 1 flag.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_is_null_true(c_orm_query_t *q, int index,
                                         int *is_null);

/**
 * @brief Mock hook returning success.
 * @param st Struct pointer.
 * @param ctx Context pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_hook_success(void *st, void *ctx);

/**
 * @brief Mock hook returning error.
 * @param st Struct pointer.
 * @param ctx Context pointer.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_hook_fail(void *st, void *ctx);

/**
 * @brief Expiration callback stub for API tests.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param rec Expired record pointer.
 * @param ud User data pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_expire_cb(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                                 void *rec, void *ud);

/**
 * @brief Configurable mock step callback for multi-stage execution testing.
 * @param q Query pointer.
 * @param has_row Output receiving 1 if row exists, 0 otherwise.
 * @return C_ORM_OK on success, or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_step(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock prepare callback with stage error simulation.
 * @param db Database handle.
 * @param sql SQL string.
 * @param q Output query pointer.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_prepare(c_orm_db_t *db, const char *sql,
                                          c_orm_query_t **q);

/**
 * @brief Mock bind_int32 callback with stage error simulation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Parameter value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_bind_int32(c_orm_query_t *q, int i,
                                             int32_t val);

/**
 * @brief Mock bind_string callback with stage error simulation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val String parameter value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_bind_string(c_orm_query_t *q, int i,
                                              const char *val);

/**
 * @brief Mock bind_int64 callback with stage error simulation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Int64 parameter value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_bind_int64(c_orm_query_t *q, int i,
                                             int64_t val);

/**
 * @brief Mock finalize callback with stage error simulation.
 * @param q Query pointer.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_finalize(c_orm_query_t *q);

/**
 * @brief Mock reset callback with stage error simulation.
 * @param q Query pointer.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_reset(c_orm_query_t *q);

/**
 * @brief Mock is_null callback with stage error simulation.
 * @param q Query pointer.
 * @param i Column index.
 * @param out_null Output receiving 1 if NULL, 0 otherwise.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_is_null(c_orm_query_t *q, int i,
                                          int *out_null);

/**
 * @brief Mock get_int32 callback with stage error simulation.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output receiving int32 value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_get_int32(c_orm_query_t *q, int i,
                                            int32_t *o);

/**
 * @brief Mock step callback always returning 0 rows.
 * @param q Query pointer.
 * @param has_row Output receiving 0.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_always_step_zero(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step callback always returning 1 row.
 * @param q Query pointer.
 * @param has_row Output receiving 1.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_always_step_one(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock prepare callback always failing.
 * @param db Database handle.
 * @param sql SQL string.
 * @param q Output query pointer.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_prepare(c_orm_db_t *db, const char *sql,
                                                c_orm_query_t **q);

/**
 * @brief Mock bind_string callback always failing.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val String value.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_bind_string(c_orm_query_t *q, int i,
                                                    const char *val);

/**
 * @brief Mock bind_null callback always failing.
 * @param q Query pointer.
 * @param i Parameter index.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_bind_null(c_orm_query_t *q, int i);

/**
 * @brief Mock bind_blob callback always failing.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param v Blob data pointer.
 * @param s Blob data size.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_bind_blob(c_orm_query_t *q, int i,
                                                  const void *v, size_t s);

/**
 * @brief Mock encryption hook always failing.
 * @param in_data Input buffer.
 * @param in_size Input size.
 * @param ctx Context pointer.
 * @param out_data Output buffer pointer.
 * @param out_size Output size pointer.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_test_encrypt_hook_fail(const void *in_data,
                                                   size_t in_size, void *ctx,
                                                   void **out_data,
                                                   size_t *out_size);

/**
 * @brief Mock is_null callback always returning 0.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving 0.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_always_zero_is_null(c_orm_query_t *q, int i,
                                                int *out);

/**
 * @brief Mock step callback alternating parent and child row sequences.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_step_parent2_and_child2(c_orm_query_t *q,
                                                    int *has_row);

/**
 * @brief Mock get_int32 returning 2 for second column and 1 otherwise.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_stage_get_int32_2(c_orm_query_t *q, int i,
                                              int32_t *o);

/**
 * @brief Mock step callback returning rows for parent and child queries.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_step_parent_and_child(c_orm_query_t *q,
                                                  int *has_row);

/**
 * @brief Mock step callback failing on third invocation.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on first two steps, error on third.
 */
c_orm_error_t test_api_mock_step_fail_third(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step callback failing on second invocation.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on first step, then error.
 */
c_orm_error_t test_api_mock_step_fail_on_second(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step callback failing inside query loop.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on valid steps, error otherwise.
 */
c_orm_error_t test_api_mock_step_fail_inside_loop(c_orm_query_t *q,
                                                  int *has_row);

/**
 * @brief Mock prepare callback failing on second invocation.
 * @param db Database handle.
 * @param sql SQL statement.
 * @param q Output query pointer.
 * @return C_ORM_OK on first call, error thereafter.
 */
c_orm_error_t test_api_mock_prepare_fail_on_second(c_orm_db_t *db,
                                                   const char *sql,
                                                   c_orm_query_t **q);

/**
 * @brief Mock bind callback failing on second invocation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Value to bind.
 * @return C_ORM_OK on first call, error thereafter.
 */
c_orm_error_t test_api_mock_bind_fail_on_second(c_orm_query_t *q, int i,
                                                int32_t val);

/**
 * @brief Mock get callback failing for child foreign keys.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK for index 0, error thereafter.
 */
c_orm_error_t test_api_mock_get_fail_child_fk(c_orm_query_t *q, int i,
                                              int32_t *o);

/**
 * @brief Mock get callback failing on child hydration step.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return Error on second step index 0, C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_get_fail_child_hydrate(c_orm_query_t *q, int i,
                                                   int32_t *o);

/**
 * @brief Mock is_null callback failing for child columns.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving null indicator.
 * @return Error for index >= 2, C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_is_null_child_fail(c_orm_query_t *q, int i,
                                               int *out);

/**
 * @brief Mock is_null callback reporting non-null for index 1.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving null indicator.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_is_null_nonnull_fail(c_orm_query_t *q, int i,
                                                 int *out);

/**
 * @brief Mock get_string returning NULL string value.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving NULL pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_get_string_null_val(c_orm_query_t *q, int i,
                                                const char **out);

/**
 * @brief Mock step callback succeeding on first step, then failing.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on first call, error thereafter.
 */
c_orm_error_t test_api_mock_step_begin_ok_then_fail(c_orm_query_t *q,
                                                    int *has_row);

/**
 * @brief Mock get_int32 returning 999 on second step.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_stage_get_int32_999(c_orm_query_t *q, int i,
                                                int32_t *o);

/**
 * @brief Mock is_null returning 1 for child columns.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving null indicator.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_is_null_child_true(c_orm_query_t *q, int i,
                                               int *out);

/**
 * @brief Mock encryption hook copying data directly.
 * @param in_data Input buffer.
 * @param in_size Input size.
 * @param ctx Context pointer.
 * @param out_data Output buffer pointer.
 * @param out_size Output size pointer.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_test_encrypt_hook_ok(const void *in_data,
                                                 size_t in_size, void *ctx,
                                                 void **out_data,
                                                 size_t *out_size);

/**
 * @brief Mock malloc with targeted allocation failure injection.
 * @param sz Allocation size in bytes.
 * @param out_ptr Output pointer receiving allocated block or NULL.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated failure.
 */
c_orm_error_t test_api_mock_deep_malloc(size_t sz, void **out_ptr);

/**
 * @brief Mock realloc with targeted allocation failure injection.
 * @param ptr Pointer to existing memory block.
 * @param sz New allocation size in bytes.
 * @param out_ptr Output pointer receiving reallocated block or NULL.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated failure.
 */
c_orm_error_t test_api_mock_deep_realloc(void *ptr, size_t sz, void **out_ptr);

/**
 * @brief Mock step callback that always returns an error.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_step_fail(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock bind_int32 callback that always returns an error.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Parameter value.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_bind_int32_fail(c_orm_query_t *q, int i,
                                                   int32_t val);

/**
 * @brief Mock bind_string callback that always returns an error.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val String value.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_bind_string_fail(c_orm_query_t *q, int i,
                                                    const char *val);

/**
 * @brief Mock get_int32 with failure targeting.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK or error.
 */
c_orm_error_t test_api_mock_deep_get_int32(c_orm_query_t *q, int i, int32_t *o);

/**
 * @brief Mock get_int64 with failure targeting.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int64 pointer.
 * @return C_ORM_OK or error.
 */
c_orm_error_t test_api_mock_deep_get_int64(c_orm_query_t *q, int i, int64_t *o);

/**
 * @brief Mock get_double with failure targeting.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output double pointer.
 * @return C_ORM_OK or error.
 */
c_orm_error_t test_api_mock_deep_get_double(c_orm_query_t *q, int i, double *o);

/**
 * @brief Mock get_blob returning geometry WKB or string data with failure
 * targeting.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output data pointer.
 * @param s Output data size pointer.
 * @return C_ORM_OK or error.
 */
c_orm_error_t test_api_mock_deep_get_blob(c_orm_query_t *q, int i,
                                          const void **o, size_t *s);

/**
 * @brief Mock get_string returning timestamp string.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output string pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_deep_get_string(c_orm_query_t *q, int i,
                                            const char **o);

/**
 * @brief Mock is_null returning 0 for deep coverage tests.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output null indicator.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_deep_is_null_false(c_orm_query_t *q, int i, int *o);

/**
 * @brief Mock decryption hook that always fails.
 * @param in Input buffer.
 * @param ins Input size.
 * @param ctx Context pointer.
 * @param out Output buffer.
 * @param outs Output size.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_failing_decrypt_hook(const void *in, size_t ins,
                                                 void *ctx, void **out,
                                                 size_t *outs);

/**
 * @brief Mock encryption hook that always fails.
 * @param in Input buffer.
 * @param ins Input size.
 * @param ctx Context pointer.
 * @param out Output buffer.
 * @param outs Output size.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_failing_encrypt_hook(const void *in, size_t ins,
                                                 void *ctx, void **out,
                                                 size_t *outs);

/**
 * @brief Mock get_blob returning g_dummy_blob_data_100.
 * @param q Query pointer.
 * @param i Column index.
 * @param val Output data pointer.
 * @param size Output size pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_cov_blob_100(c_orm_query_t *q, int i,
                                         const void **val, size_t *size);

/**
 * @brief Dummy record expiration callback.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param obj Record pointer.
 * @param ud User data pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_dummy_cov_expire_callback_100(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, void *obj, void *ud);

/**
 * @brief Mock malloc that always returns C_ORM_ERROR_MEMORY.
 * @param s Allocation size in bytes.
 * @param out_ptr Output pointer receiving NULL.
 * @return C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_api_cov_always_null_malloc(size_t s, void **out_ptr);

/**
 * @brief Out of memory test iteration runner.
 *
 * @param test_func Test function pointer to execute.
 * @param max_allocs Maximum allocation iterations to attempt.
 */
void test_oom_runner(void (*test_func)(void), int max_allocs);

/**
 * @brief Database failure test iteration runner.
 *
 * @param test_func Test function pointer to execute.
 * @param max_calls Maximum database call iterations to attempt.
 */
void test_db_runner(void (*test_func)(void), int max_calls);

/**
 * @brief Mock malloc callback simulating memory exhaustion conditions.
 * @param sz Allocation size in bytes.
 * @param out_ptr Output pointer receiving allocated memory or NULL.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated exhaustion.
 */
c_orm_error_t test_api_exhaust_mock_malloc(size_t sz, void **out_ptr);

/**
 * @brief Mock realloc callback simulating memory exhaustion conditions.
 * @param ptr Existing memory pointer.
 * @param sz New allocation size in bytes.
 * @param out_ptr Output pointer receiving reallocated memory or NULL.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated exhaustion.
 */
c_orm_error_t test_api_exhaust_mock_realloc(void *ptr, size_t sz,
                                            void **out_ptr);

/**
 * @brief Mock bind_decimal callback for extended bind tests.
 * @param q Query handle.
 * @param idx 1-based parameter index.
 * @param v Decimal value pointer.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_mock_bind_decimal(c_orm_query_t *q, int idx,
                                            const c_orm_decimal_t *v);

/**
 * @brief Mock step callback for abstract hydration tests.
 * @param q Query handle.
 * @param out_has Output row availability flag.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_abs_step(c_orm_query_t *q, int *out_has);

/**
 * @brief Mock get_column_count callback for abstract hydration tests.
 * @param q Query handle.
 * @param out_cnt Output column count.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_abs_col_cnt(c_orm_query_t *q, int *out_cnt);

/**
 * @brief Mock is_null callback for abstract hydration tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out_n Output null flag.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_abs_is_null(c_orm_query_t *q, int idx, int *out_n);

/**
 * @brief Mock TTL expiration callback returning C_ORM_ERROR_SQL.
 * @param db Database connection.
 * @param meta Table metadata.
 * @param obj Expired row struct.
 * @param ud User data pointer.
 * @return C_ORM_ERROR_SQL.
 */
c_orm_error_t test_api_fz_ttl_expire_err(c_orm_db_t *db,
                                         const c_orm_table_meta_t *meta,
                                         void *obj, void *ud);

/**
 * @brief Mock query interceptor callback returning C_ORM_ERROR_SQL.
 * @param db Database connection.
 * @param sql SQL text.
 * @param ctx Interceptor context.
 * @return C_ORM_ERROR_SQL.
 */
c_orm_error_t test_api_fz_intercept_fail(c_orm_db_t *db, const char *sql,
                                         void *ctx);

/**
 * @brief Mock column count returning 10 columns for prefix hydration tests.
 * @param q Query handle.
 * @param out Output column count.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_fz_pfx_col_cnt(c_orm_query_t *q, int *out);

/**
 * @brief Mock column name returning parent id + 9 `child_*` columns.
 * @param q Query handle.
 * @param idx Column index.
 * @param out Output column name.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_fz_pfx_col_name(c_orm_query_t *q, int idx,
                                       const char **out);

/**
 * @brief Mock is_null callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_n Output null indicator.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_is_null(c_orm_query_t *q, int idx, int *out_n);

/**
 * @brief Mock get_int32 callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output int32 value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_i32(c_orm_query_t *q, int idx,
                                      int32_t *out_v);

/**
 * @brief Mock get_int64 callback for prefix & FINAL TABLE tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output int64 value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_i64(c_orm_query_t *q, int idx,
                                      int64_t *out_v);

/**
 * @brief Mock get_double callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output double value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_dbl(c_orm_query_t *q, int idx, double *out_v);

/**
 * @brief Mock get_decimal callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output decimal value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_dec(c_orm_query_t *q, int idx,
                                      c_orm_decimal_t *out_v);

/**
 * @brief Mock get_string callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output string pointer.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_str(c_orm_query_t *q, int idx,
                                      const char **out_v);

/**
 * @brief Mock get_blob callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output blob pointer.
 * @param sz Output blob byte length.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_blob(c_orm_query_t *q, int idx,
                                       const void **out_v, size_t *sz);

/**
 * @brief Mock step callback returning configurable error codes for memory
 * upsert & FINAL TABLE tests.
 * @param q Query handle.
 * @param out_has Output row availability flag.
 * @return Configured error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_custom_step(c_orm_query_t *q, int *out_has);

/**
 * @brief Mock get_last_insert_rowid callback for FINAL TABLE fallback tests.
 * @param db Database connection.
 * @param out_id Output generated ID.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_last_rowid(c_orm_db_t *db, int64_t *out_id);

/**
 * @brief Mock get_int64 returning C_ORM_ERROR_MEMORY on mode 71 or SQL error on
 * 72/73.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output 64-bit integer.
 * @return Error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_get_i64_oom(c_orm_query_t *q, int idx,
                                      int64_t *out_v);

/**
 * @brief Mock get_double returning C_ORM_ERROR_MEMORY on mode 72 or SQL error
 * on 73.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output double.
 * @return Error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_get_dbl_oom(c_orm_query_t *q, int idx, double *out_v);

/**
 * @brief Countdown mock bind_int32.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound 32-bit integer.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_i32(c_orm_query_t *q, int i, int32_t v);

/**
 * @brief Countdown mock bind_int64.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound 64-bit integer.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_i64(c_orm_query_t *q, int i, int64_t v);

/**
 * @brief Countdown mock bind_double.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound double value.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_dbl(c_orm_query_t *q, int i, double v);

/**
 * @brief Countdown mock bind_string.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound string value.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_str(c_orm_query_t *q, int i, const char *v);

/**
 * @brief Countdown mock bind_null.
 * @param q Query handle.
 * @param i Parameter index.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_null(c_orm_query_t *q, int i);

/**
 * @brief Countdown mock bind_blob.
 * @param q Query handle.
 * @param i Parameter index.
 * @param d Bound blob data pointer.
 * @param s Bound blob byte length.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_blob(c_orm_query_t *q, int i, const void *d,
                                       size_t s);

/**
 * @brief Countdown mock bind_decimal.
 * @param q Query handle.
 * @param i Parameter index.
 * @param d Bound decimal value pointer.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_dec(c_orm_query_t *q, int i,
                                      const c_orm_decimal_t *d);

/**
 * @brief Mock prepare callback returning C_ORM_ERROR_MEMORY.
 * @param db Database connection.
 * @param sql SQL string.
 * @param out_q Output query handle.
 * @return C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_api_fz_prepare_oom(c_orm_db_t *db, const char *sql,
                                      c_orm_query_t **out_q);

/**
 * @brief Mock get_string returning C_ORM_ERROR_MEMORY on mode 73 or NULL string
 * on 74.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output string pointer.
 * @return Error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_get_str_oom(c_orm_query_t *q, int idx,
                                      const char **out_v);

/**
 * @brief Mock query column count returning 4 columns for prefix testing.
 * @param q Query pointer.
 * @param cnt Column count output pointer.
 * @return Error code.
 */
c_orm_error_t test_api_mock_prefix_col_count_ok(c_orm_query_t *q, int *cnt);

/**
 * @brief Mock query column name returning prefixed column names.
 * @param q Query pointer.
 * @param i Column index.
 * @param n Column name output pointer.
 * @return Error code.
 */
c_orm_error_t test_api_mock_prefix_col_name_ok(c_orm_query_t *q, int i,
                                               const char **n);

/**
 * @brief Mock step function returning 1 then 0 for mixed scatter-gather
 * testing.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_scatter_mixed_step(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step function returning 1 only for parent query instances.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_parent_only(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step function for one-to-many relationship queries.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_rel_o2m(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step function for one-to-one relationship queries.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_rel_o2o(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock driver is_null implementation for relation testing.
 * @param q Query pointer.
 * @param index Column index.
 * @param is_null Output pointer receiving null indicator.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_is_null_child_check(c_orm_query_t *q, int index,
                                                int *is_null);

/**
 * @brief Mock driver bind_int32 implementation for eager relation tests.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Integer value to bind.
 * @return C_ORM_OK on success or simulated error.
 */
c_orm_error_t test_api_mock_eager_bind_int32(c_orm_query_t *q, int i,
                                             int32_t val);

/**
 * @brief Mock driver step implementation for eager relation tests.
 * @param q Query pointer.
 * @param has_row Output pointer receiving row indicator.
 * @return C_ORM_OK on success or simulated error.
 */
c_orm_error_t test_api_mock_eager_step(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock driver step implementation for relation synchronization tests.
 * @param q Query pointer.
 * @param has_row Output pointer receiving row indicator.
 * @return C_ORM_OK on success or simulated error.
 */
c_orm_error_t test_api_mock_sync_step(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step function stepping while countdown is positive.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_countdown_100(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock step function yielding a fixed pattern of row availability.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_pattern_100(c_orm_query_t *q, int *has_row);

/**
 * @brief Mock integer reader returning 1 for any column index.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Pointer to output integer.
 * @return Error code.
 */
c_orm_error_t test_api_mock_get_int32_one_100(c_orm_query_t *q, int i,
                                              int32_t *o);

/**
 * @brief Unit test for test_mock_vt.
 * @return GREATEST test result.
 */
void test_mock_vt(void);

/**
 * @brief Mock get_int32 returning zero.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param val Output pointer to receive integer value.
 */
c_orm_error_t test_api_mock_get_int32_zero(c_orm_query_t *q, int index,
                                           int32_t *val);

/**
 * @brief Mock get_double returning zero.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param val Output pointer to receive double value.
 */
c_orm_error_t test_api_mock_get_double_zero(c_orm_query_t *q, int index,
                                            double *val);

/**
 * @brief Mock get_column_count returning prefixed column count.
 *
 * @param q Query handle.
 * @param count Output pointer to store column count.
 */
c_orm_error_t test_api_mock_prefix_get_column_count(c_orm_query_t *q,
                                                    int *count);

/**
 * @brief Mock get_column_name returning prefixed column name.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param name Output pointer to receive column name string.
 */
c_orm_error_t test_api_mock_prefix_get_column_name(c_orm_query_t *q, int index,
                                                   const char **name);

/**
 * @brief Mock encrypt function returning success.
 *
 * @param in_data Plaintext data.
 * @param in_size Plaintext length.
 * @param context Encryption context.
 * @param out_data Output ciphertext buffer pointer.
 * @param out_size Output ciphertext length pointer.
 */
c_orm_error_t test_api_mock_encrypt_ok(const void *in_data, size_t in_size,
                                       void *context, void **out_data,
                                       size_t *out_size);

/**
 * @brief Mock bind_string callback that unconditionally fails with
 * C_ORM_ERROR_BIND.
 * @param q Query handle (unused).
 * @param idx Parameter index (unused).
 * @param val String value (unused).
 * @return C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_mock_uuid_fail_bind_string(c_orm_query_t *q, int idx,
                                                  const char *val);

/**
 * @brief Query interceptor failing SQL statements matching the target keyword
 * passed via `user_data`.
 * @param db Database handle (unused).
 * @param sql Executed SQL string.
 * @param user_data Target SQL string to reject.
 * @return C_ORM_ERROR_SQL on match, or C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_tx_keyword_interceptor(c_orm_db_t *db,
                                                   const char *sql,
                                                   void *user_data);

/**
 * @brief Before-save hook failing when leading `int32_t` ID equals 2 to test
 * batch upsert rollback on the second item.
 * @param obj Pointer to row struct starting with `int32_t id`.
 * @param user_data Active database handle (unused).
 * @return C_ORM_ERROR_SQL when `id == 2`, or C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_upsert_fail_id2_hook(void *obj, void *user_data);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_API_MOCKS_H */
