/**
 * @file test_api_helpers.c
 * @brief Shared mock allocators, mock database vtable drivers, and OOM/DB
 * runners for API tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Async query completion callback for testing.
 * @param err Error enum.
 * @param ctx Context pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_dummy_cb(c_orm_error_t err, void *ctx) {
  (void)ctx;
  return (c_orm_error_t)((int)err * 0);
}
/**
 * @brief Batch operation progress callback.
 *
 * @param p Number of items processed so far.
 * @param t Total items to process.
 * @param ctx User context pointer.
 * @return C_ORM_OK, or C_ORM_ERROR_VALIDATION if ctx points to -1.
 */
c_orm_error_t test_api_dummy_batch_progress(size_t p, size_t t, void *ctx) {
  (void)p;
  (void)t;
  if (ctx && *(int *)ctx == -1) {
    return C_ORM_ERROR_VALIDATION;
  }
  return C_ORM_OK;
}
/**
 * @brief Lifecycle hook callback that succeeds.
 *
 * @param st Struct instance pointer.
 * @param user_data User data context pointer.
 */
c_orm_error_t test_api_dummy_lifecycle_hook(void *st, void *user_data) {
  (void)st;
  (void)user_data;
  return C_ORM_OK;
}
/**
 * @brief Lifecycle hook callback that fails.
 *
 * @param st Struct instance pointer.
 * @param user_data User data context pointer.
 */
c_orm_error_t test_api_dummy_failing_hook(void *st, void *user_data) {
  (void)st;
  (void)user_data;
  return C_ORM_ERROR_UNKNOWN;
}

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
                                    void **out, size_t *outs) {
  c_orm_error_t rc;
  (void)ctx;
  *out = NULL;
  rc = c_orm_system_malloc(ins, out);
  if (rc != C_ORM_OK)
    return rc;
  memcpy(*out, in, ins);
  *outs = ins;
  return C_ORM_OK;
}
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
                                    void **out, size_t *outs) {
  c_orm_error_t rc;
  (void)ctx;
  *out = NULL;
  rc = c_orm_system_malloc(ins, out);
  if (rc != C_ORM_OK)
    return rc;
  memcpy(*out, in, ins);
  *outs = ins;
  return C_ORM_OK;
}

int test_api_g_malloc_fail = 0;
int test_api_g_malloc_count = 0;
int test_api_g_malloc_target = -1;
/**
 * @brief Helper to free table metadata columns.
 *
 * @param meta Table metadata pointer.
 * @param obj Structure instance pointer.
 */
void test_free_meta_data(const c_orm_table_meta_t *meta, void *obj) {
  c_orm_free_columns(meta, obj);
}

static void *tracked_allocs[20000];
int test_api_tracked_count = 0;

/**
 * @brief Mock malloc with injection failure support.
 *
 * @param size Number of bytes to allocate.
 * @param out_ptr Output pointer receiving allocated address.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on failure.
 */
c_orm_error_t test_api_mock_malloc_fail(size_t size, void **out_ptr) {
  void *ptr;
  c_orm_error_t rc;
  if (test_api_g_malloc_fail) {
    if (test_api_g_malloc_target == test_api_g_malloc_count++) {
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
  }
  ptr = NULL;
  rc = c_orm_default_malloc(size, &ptr);
  if (rc != C_ORM_OK) {
    return rc;
  }
  tracked_allocs[test_api_tracked_count++] = ptr;
  *out_ptr = ptr;
  return C_ORM_OK;
}

/**
 * @brief Mock realloc with injection failure support.
 *
 * @param ptr Existing buffer pointer.
 * @param size New size in bytes.
 * @param out_ptr Output pointer receiving reallocated address.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on failure.
 */
c_orm_error_t test_api_mock_realloc_fail(void *ptr, size_t size,
                                         void **out_ptr) {
  void *new_ptr;
  int i;
  c_orm_error_t rc;
  if (test_api_g_malloc_fail) {
    if (test_api_g_malloc_target == test_api_g_malloc_count++) {
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
  }
  new_ptr = NULL;
  rc = c_orm_default_realloc(ptr, size, &new_ptr);
  if (rc != C_ORM_OK) {
    return rc;
  }
  for (i = 0; i < test_api_tracked_count; i++) {
    if (tracked_allocs[i] == ptr) {
      tracked_allocs[i] = new_ptr;
      *out_ptr = new_ptr;
      return C_ORM_OK;
    }
  }
  tracked_allocs[test_api_tracked_count++] = new_ptr;
  *out_ptr = new_ptr;
  return C_ORM_OK;
}

/**
 * @brief Mock free tracking allocations.
 *
 * @param ptr Pointer to memory to free.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_free(void *ptr) {
  int i;
  if (!ptr)
    return C_ORM_OK;
  for (i = 0; i < test_api_tracked_count; i++) {
    if (tracked_allocs[i] == ptr) {
      tracked_allocs[i] = NULL;
    }
  }
  c_orm_default_free(ptr);
  return C_ORM_OK;
}

/**
 * @brief Free all tracked mock allocations.
 */
void test_api_free_tracked(void) {
  int i;
  for (i = 0; i < test_api_tracked_count; i++) {
    if (tracked_allocs[i]) {
      c_orm_default_free(tracked_allocs[i]);
      tracked_allocs[i] = NULL;
    }
  }
  test_api_tracked_count = 0;
}

int test_api_g_db_fail = 0;
int test_api_g_db_count = 0;
int test_api_g_db_target = -1;
/**
 * @brief Check whether database mock call should fail.
 */
static c_orm_error_t check_db_fail(void) {
  if (test_api_g_db_fail) {
    if (test_api_g_db_target == test_api_g_db_count++)
      return C_ORM_ERROR_UNKNOWN;
  }
  return C_ORM_OK;
}

int test_api_g_step_count = 0;
int test_api_g_mock_fail_col_index = -1;
int test_api_g_mock_is_null_fail_countdown = -1;
int test_api_g_mock_fail_bind = 0;
int test_api_g_mock_step_fail_countdown = -1;

/**
 * @brief Mock is_null query column check.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param out Output pointer to store is_null boolean flag.
 */
c_orm_error_t test_api_mock_is_null(c_orm_query_t *q, int i, int *out) {
  c_orm_error_t rc;
  if (test_api_g_mock_is_null_fail_countdown >= 0) {
    if (test_api_g_mock_is_null_fail_countdown == 0) {
      test_api_g_mock_is_null_fail_countdown = -1;
      return C_ORM_ERROR_UNKNOWN;
    }
    test_api_g_mock_is_null_fail_countdown--;
  }
  rc = check_db_fail();
  if (rc != C_ORM_OK)
    return rc;
  if (test_api_g_mock_fail_col_index == i)
    return C_ORM_ERROR_UNKNOWN;
  if (out)
    *out = 0;
  (void)q;
  (void)i;
  return C_ORM_OK;
}
/**
 * @brief Mock query preparation.
 *
 * @param db Database handle.
 * @param sql SQL query string.
 * @param out Output query handle pointer.
 */
c_orm_error_t test_api_mock_prepare(c_orm_db_t *db, const char *sql,
                                    c_orm_query_t **out) {
  c_orm_error_t rc = check_db_fail();
  if (rc != C_ORM_OK)
    return rc;
  if (out)
    *out = (c_orm_query_t *)1;
  (void)db;
  (void)sql;
  return C_ORM_OK;
}
int test_api_g_step_max = 1;
int test_api_g_step_pattern[16];
int test_api_g_step_pattern_len = 0;
int test_api_g_step_pattern_idx = 0;

/**
 * @brief Mock query step operation.
 *
 * @param q Query handle.
 * @param out Output step result pointer.
 */
c_orm_error_t test_api_mock_step(c_orm_query_t *q, int *out) {
  c_orm_error_t rc;
  if (test_api_g_mock_step_fail_countdown >= 0) {
    if (test_api_g_mock_step_fail_countdown == 0) {
      test_api_g_mock_step_fail_countdown = -1;
      return C_ORM_ERROR_UNKNOWN;
    }
    test_api_g_mock_step_fail_countdown--;
  }
  rc = check_db_fail();
  if (rc != C_ORM_OK)
    return rc;
  if (out) {
    if (test_api_g_step_pattern_len > 0) {
      *out = (test_api_g_step_pattern_idx < test_api_g_step_pattern_len)
                 ? test_api_g_step_pattern[test_api_g_step_pattern_idx++]
                 : 0;
    } else {
      *out = (test_api_g_step_count < test_api_g_step_max) ? 1 : 0;
    }
    test_api_g_step_count++;
  }
  (void)q;
  return C_ORM_OK;
}
/**
 * @brief Mock get_string column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param out Output string pointer.
 */
c_orm_error_t test_api_mock_get_string(c_orm_query_t *q, int i,
                                       const char **out) {
  c_orm_error_t rc = check_db_fail();
  if (rc != C_ORM_OK)
    return rc;
  if (out)
    *out = "2024-01-01 12:00:00";
  (void)q;
  (void)i;
  return C_ORM_OK;
}
/**
 * @brief Mock bind_int32 query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v 32-bit integer value.
 */
c_orm_error_t test_api_mock_bind_int32(c_orm_query_t *q, int i, int32_t v) {
  (void)q;
  (void)i;
  (void)v;
  if (test_api_g_mock_fail_bind)
    return C_ORM_ERROR_UNKNOWN;
  return check_db_fail();
}
/**
 * @brief Mock bind_int64 query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v 64-bit integer value.
 */
c_orm_error_t test_api_mock_bind_int64(c_orm_query_t *q, int i, int64_t v) {
  (void)q;
  (void)i;
  (void)v;
  return check_db_fail();
}
/**
 * @brief Mock bind_double query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Double value.
 */
c_orm_error_t test_api_mock_bind_double(c_orm_query_t *q, int i, double v) {
  (void)q;
  (void)i;
  (void)v;
  return check_db_fail();
}
/**
 * @brief Mock bind_string query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v String value.
 */
c_orm_error_t test_api_mock_bind_string(c_orm_query_t *q, int i,
                                        const char *v) {
  (void)q;
  (void)i;
  (void)v;
  return check_db_fail();
}
/**
 * @brief Mock bind_blob query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Blob data pointer.
 * @param s Blob byte length.
 */
c_orm_error_t test_api_mock_bind_blob(c_orm_query_t *q, int i, const void *v,
                                      size_t s) {
  (void)q;
  (void)i;
  (void)v;
  (void)s;
  return check_db_fail();
}
/**
 * @brief Mock bind_null query parameter.
 *
 * @param q Query handle.
 * @param i Parameter index.
 */
c_orm_error_t test_api_mock_bind_null(c_orm_query_t *q, int i) {
  (void)q;
  (void)i;
  return check_db_fail();
}
/**
 * @brief Mock get_int32 column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output 32-bit integer pointer.
 */
c_orm_error_t test_api_mock_get_int32(c_orm_query_t *q, int i, int32_t *o) {
  (void)q;
  (void)i;
  *o = 0;
  return check_db_fail();
}
/**
 * @brief Mock get_int64 column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output 64-bit integer pointer.
 */
c_orm_error_t test_api_mock_get_int64(c_orm_query_t *q, int i, int64_t *o) {
  (void)q;
  (void)i;
  *o = 0;
  return check_db_fail();
}
/**
 * @brief Mock get_double column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output double pointer.
 */
c_orm_error_t test_api_mock_get_double(c_orm_query_t *q, int i, double *o) {
  (void)q;
  (void)i;
  *o = 0.0;
  return check_db_fail();
}
int test_api_g_mock_blob_null = 0;
const void *test_api_g_custom_blob_data = NULL;
size_t test_api_g_custom_blob_size = 0;

/**
 * @brief Mock get_blob column retrieval.
 *
 * @param q Query handle.
 * @param i Column index.
 * @param o Output blob data pointer.
 * @param s Output blob size pointer.
 */
c_orm_error_t test_api_mock_get_blob(c_orm_query_t *q, int i, const void **o,
                                     size_t *s) {
  c_orm_error_t rc = check_db_fail();
  if (rc != C_ORM_OK)
    return rc;
  if (test_api_g_mock_blob_null) {
    if (o)
      *o = NULL;
    if (s)
      *s = 0;
  } else if (test_api_g_custom_blob_data) {
    if (o)
      *o = test_api_g_custom_blob_data;
    if (s)
      *s = test_api_g_custom_blob_size;
  } else {
    if (o)
      *o = "blobdata";
    if (s)
      *s = 8;
  }
  (void)q;
  (void)i;
  return C_ORM_OK;
}
int test_api_g_mock_finalize_fail = 0;
int test_api_g_mock_finalize_countdown = -1;
/**
 * @brief Mock query finalization.
 *
 * @param q Query handle to finalize.
 */
c_orm_error_t test_api_mock_finalize(c_orm_query_t *q) {
  (void)q;
  if (test_api_g_mock_finalize_fail)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_finalize_countdown >= 0) {
    if (test_api_g_mock_finalize_countdown == 0) {
      test_api_g_mock_finalize_countdown = -1;
      return C_ORM_ERROR_UNKNOWN;
    }
    test_api_g_mock_finalize_countdown--;
  }
  return C_ORM_OK;
}
/**
 * @brief Mock query reset operation.
 *
 * @param q Query handle to reset.
 */
c_orm_error_t test_api_mock_reset(c_orm_query_t *q) {
  (void)q;
  return C_ORM_OK;
}
int64_t test_api_g_mock_last_id = 123;
/**
 * @brief Mock get_last_insert_rowid operation.
 *
 * @param db Database handle.
 * @param out_id Output pointer to receive last insert rowid.
 */
c_orm_error_t test_api_mock_get_last_insert_rowid(c_orm_db_t *db,
                                                  int64_t *out_id) {
  (void)db;
  *out_id = test_api_g_mock_last_id;
  return C_ORM_OK;
}

c_orm_driver_vtable_t test_api_g_vt = {0};
c_orm_db_t test_api_g_db = {0};

c_orm_column_meta_t test_api_my_cols[20];
c_orm_table_meta_t test_api_mega_meta;

/**
 * @brief Initialize mock database vtable functions.
 */
void test_api_setup_vt(void) {
  test_api_g_vt.is_null = test_api_mock_is_null;
  test_api_g_vt.prepare = test_api_mock_prepare;
  test_api_g_vt.step = test_api_mock_step;
  test_api_g_vt.get_string = test_api_mock_get_string;
  test_api_g_vt.bind_int32 = test_api_mock_bind_int32;
  test_api_g_vt.bind_int64 = test_api_mock_bind_int64;
  test_api_g_vt.bind_double = test_api_mock_bind_double;
  test_api_g_vt.bind_string = test_api_mock_bind_string;
  test_api_g_vt.bind_blob = test_api_mock_bind_blob;
  test_api_g_vt.bind_null = test_api_mock_bind_null;
  test_api_g_vt.get_int32 = test_api_mock_get_int32;
  test_api_g_vt.get_int64 = test_api_mock_get_int64;
  test_api_g_vt.get_double = test_api_mock_get_double;
  test_api_g_vt.get_blob = test_api_mock_get_blob;
  test_api_g_vt.finalize = test_api_mock_finalize;
  test_api_g_vt.reset = test_api_mock_reset;
  test_api_g_vt.get_last_insert_rowid = test_api_mock_get_last_insert_rowid;
  test_api_g_db.vtable = &test_api_g_vt;
  test_api_g_db.timezone.offset_minutes = 60;
  test_api_g_db.decrypt_hook = test_api_mock_decrypt;
  test_api_g_db.encrypt_hook = test_api_mock_encrypt;

  memcpy(&test_api_mega_meta, &Users_meta, sizeof(c_orm_table_meta_t));
  memcpy(test_api_my_cols, Users_meta.columns,
         sizeof(c_orm_column_meta_t) * Users_meta.num_columns);
  test_api_mega_meta.columns = test_api_my_cols;

  test_api_my_cols[test_api_mega_meta.num_columns].name = "test_blob";
  test_api_my_cols[test_api_mega_meta.num_columns].type = C_ORM_TYPE_BLOB;
  test_api_my_cols[test_api_mega_meta.num_columns].is_secure = 1;
  test_api_my_cols[test_api_mega_meta.num_columns].offset = 64;
  test_api_mega_meta.num_columns++;

  test_api_my_cols[test_api_mega_meta.num_columns].name = "test_ts";
  test_api_my_cols[test_api_mega_meta.num_columns].type = C_ORM_TYPE_TIMESTAMP;
  test_api_my_cols[test_api_mega_meta.num_columns].is_secure = 0;
  test_api_my_cols[test_api_mega_meta.num_columns].offset = 72;
  test_api_mega_meta.num_columns++;

  test_api_my_cols[test_api_mega_meta.num_columns].name = "test_polygon";
  test_api_my_cols[test_api_mega_meta.num_columns].type = C_ORM_TYPE_POLYGON;
  test_api_my_cols[test_api_mega_meta.num_columns].is_secure = 0;
  test_api_my_cols[test_api_mega_meta.num_columns].offset = 80;
  test_api_mega_meta.num_columns++;

  /* Reset relations so they don't crash us */
  test_api_mega_meta.relations = NULL;
  test_api_mega_meta.num_relations = 0;
  test_api_mega_meta.query_select_by_pk_for_update =
      "SELECT * FROM users WHERE id = ? FOR UPDATE";
}

/**
 * @brief Mock query step callback producing a finite sequence of rows.
 * @param q Query pointer.
 * @param has_row Output receiving 1 if row exists, 0 otherwise.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_step_sequence(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_step_count > 0) {
    *has_row = 1;
    test_api_g_step_count--;
  } else {
    *has_row = 0;
  }
  return C_ORM_OK;
}

/** @brief Foreign key ID returned by mock_get_int32_fk. */
int32_t test_api_g_mock_child_fk_id = 1;

/**
 * @brief Mock get_int32 returning g_mock_child_fk_id.
 * @param q Query pointer.
 * @param index Column index.
 * @param val Output pointer receiving foreign key value.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_get_int32_fk(c_orm_query_t *q, int index,
                                         int32_t *val) {
  (void)q;
  (void)index;
  *val = test_api_g_mock_child_fk_id;
  return C_ORM_OK;
}

/**
 * @brief Mock get_string returning NULL string.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param val Output pointer to receive string pointer.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_get_string_null(c_orm_query_t *q, int index,
                                            const char **val) {
  (void)q;
  (void)index;
  *val = NULL;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null always returning false.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param is_null Output pointer to receive 0 flag.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_is_null_false(c_orm_query_t *q, int index,
                                          int *is_null) {
  (void)q;
  (void)index;
  *is_null = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null always returning true.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param is_null Output pointer to receive 1 flag.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_api_mock_is_null_true(c_orm_query_t *q, int index,
                                         int *is_null) {
  (void)q;
  (void)index;
  *is_null = 1;
  return C_ORM_OK;
}

/** @brief Error stage selector for mock stage drivers. */
int test_api_g_mock_err_stage = 0;
/** @brief Counter tracking step calls in mock stage. */
int test_api_g_stage_step_cnt = 0;
/** @brief Maximum step calls returning rows in mock stage. */
int test_api_g_stage_step_max = 1;
/** @brief Flag controlling simulated primary key bind failures. */
int test_api_g_mock_fail_pk_bind = 0;
/** @brief Flag controlling 801-row sequence return. */
int test_api_g_mock_return_801 = 0;

/**
 * @brief Mock hook returning success.
 * @param st Struct pointer.
 * @param ctx Context pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_hook_success(void *st, void *ctx) {
  (void)st;
  (void)ctx;
  return C_ORM_OK;
}

/**
 * @brief Mock hook returning error.
 * @param st Struct pointer.
 * @param ctx Context pointer.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_hook_fail(void *st, void *ctx) {
  (void)st;
  (void)ctx;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Expiration callback stub for API tests.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param rec Expired record pointer.
 * @param ud User data pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_expire_cb(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                                 void *rec, void *ud) {
  (void)db;
  (void)meta;
  (void)rec;
  (void)ud;
  return C_ORM_OK;
}

/**
 * @brief Configurable mock step callback for multi-stage execution testing.
 * @param q Query pointer.
 * @param has_row Output receiving 1 if row exists, 0 otherwise.
 * @return C_ORM_OK on success, or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_step(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_err_stage == 1)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_err_stage == 10 && test_api_g_stage_step_cnt >= 2)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_return_801 && test_api_g_stage_step_cnt++ < 801) {
    *has_row = 1;
    return C_ORM_OK;
  }
  if (test_api_g_stage_step_cnt++ < test_api_g_stage_step_max) {
    *has_row = 1;
  } else {
    *has_row = 0;
  }
  return C_ORM_OK;
}

/**
 * @brief Mock prepare callback with stage error simulation.
 * @param db Database handle.
 * @param sql SQL string.
 * @param q Output query pointer.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_prepare(c_orm_db_t *db, const char *sql,
                                          c_orm_query_t **q) {
  (void)db;
  (void)sql;
  if (test_api_g_mock_err_stage == 2)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_err_stage == 9) {
    if (strstr(sql, "INSERT"))
      return C_ORM_ERROR_UNKNOWN;
  }
  *q = (c_orm_query_t *)1;
  return C_ORM_OK;
}

/**
 * @brief Mock bind_int32 callback with stage error simulation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Parameter value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_bind_int32(c_orm_query_t *q, int i,
                                             int32_t val) {
  (void)q;
  (void)val;
  if (test_api_g_mock_err_stage == 3)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_fail_pk_bind && i >= 3)
    return C_ORM_ERROR_UNKNOWN;
  return C_ORM_OK;
}

/**
 * @brief Mock bind_string callback with stage error simulation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val String parameter value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_bind_string(c_orm_query_t *q, int i,
                                              const char *val) {
  (void)q;
  (void)val;
  if (test_api_g_mock_fail_pk_bind == 1 && i >= 3)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_fail_pk_bind == 2 && i == 2)
    return C_ORM_ERROR_UNKNOWN;
  return C_ORM_OK;
}

/**
 * @brief Mock bind_int64 callback with stage error simulation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Int64 parameter value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_bind_int64(c_orm_query_t *q, int i,
                                             int64_t val) {
  (void)q;
  (void)val;
  if (test_api_g_mock_fail_pk_bind == 1) {
    if (i >= 3)
      return C_ORM_ERROR_UNKNOWN;
  }
  return C_ORM_OK;
}

/** @brief Counter tracking finalize invocations in mock stage. */
int test_api_g_stage_finalize_cnt = 0;

/**
 * @brief Mock finalize callback with stage error simulation.
 * @param q Query pointer.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_finalize(c_orm_query_t *q) {
  (void)q;
  if (test_api_g_mock_err_stage == 4)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_err_stage == 11 && test_api_g_stage_finalize_cnt++ >= 1)
    return C_ORM_ERROR_UNKNOWN;
  return C_ORM_OK;
}

/**
 * @brief Mock reset callback with stage error simulation.
 * @param q Query pointer.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_reset(c_orm_query_t *q) {
  (void)q;
  if (test_api_g_mock_err_stage == 5)
    return C_ORM_ERROR_UNKNOWN;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null callback with stage error simulation.
 * @param q Query pointer.
 * @param i Column index.
 * @param out_null Output receiving 1 if NULL, 0 otherwise.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_is_null(c_orm_query_t *q, int i,
                                          int *out_null) {
  (void)q;
  (void)i;
  if (test_api_g_mock_err_stage == 6)
    return C_ORM_ERROR_UNKNOWN;
  *out_null = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_int32 callback with stage error simulation.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output receiving int32 value.
 * @return C_ORM_OK on success or C_ORM_ERROR_UNKNOWN on injected error.
 */
c_orm_error_t test_api_mock_stage_get_int32(c_orm_query_t *q, int i,
                                            int32_t *o) {
  (void)q;
  if (test_api_g_mock_err_stage == 7 && i >= 2)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_mock_err_stage == 8) {
    if (i == 0)
      return C_ORM_ERROR_UNKNOWN;
  }
  *o = 1;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback always returning 0 rows.
 * @param q Query pointer.
 * @param has_row Output receiving 0.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_always_step_zero(c_orm_query_t *q, int *has_row) {
  (void)q;
  *has_row = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback always returning 1 row.
 * @param q Query pointer.
 * @param has_row Output receiving 1.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_always_step_one(c_orm_query_t *q, int *has_row) {
  (void)q;
  *has_row = 1;
  return C_ORM_OK;
}

/**
 * @brief Mock prepare callback always failing.
 * @param db Database handle.
 * @param sql SQL string.
 * @param q Output query pointer.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_prepare(c_orm_db_t *db, const char *sql,
                                                c_orm_query_t **q) {
  (void)db;
  (void)sql;
  (void)q;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock bind_string callback always failing.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val String value.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_bind_string(c_orm_query_t *q, int i,
                                                    const char *val) {
  (void)q;
  (void)i;
  (void)val;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock bind_null callback always failing.
 * @param q Query pointer.
 * @param i Parameter index.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_bind_null(c_orm_query_t *q, int i) {
  (void)q;
  (void)i;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock bind_blob callback always failing.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param v Blob data pointer.
 * @param s Blob data size.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_fail_bind_blob(c_orm_query_t *q, int i,
                                                  const void *v, size_t s) {
  (void)q;
  (void)i;
  (void)v;
  (void)s;
  return C_ORM_ERROR_UNKNOWN;
}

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
                                                   size_t *out_size) {
  (void)in_data;
  (void)in_size;
  (void)ctx;
  (void)out_data;
  (void)out_size;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock is_null callback always returning 0.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving 0.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_always_zero_is_null(c_orm_query_t *q, int i,
                                                int *out) {
  (void)q;
  (void)i;
  *out = 0;
  return C_ORM_OK;
}

/** @brief Counter tracking prepare calls in stage testing. */
int test_api_g_stage_prepare_cnt = 0;
/** @brief Counter tracking bind calls in stage testing. */
int test_api_g_stage_bind_cnt = 0;

/**
 * @brief Mock step callback alternating parent and child row sequences.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_step_parent2_and_child2(c_orm_query_t *q,
                                                    int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_stage_step_cnt == 0 || test_api_g_stage_step_cnt == 1 ||
      test_api_g_stage_step_cnt == 3)
    *has_row = 1;
  else
    *has_row = 0;
  test_api_g_stage_step_cnt++;
  return C_ORM_OK;
}

/**
 * @brief Mock get_int32 returning 2 for second column and 1 otherwise.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_stage_get_int32_2(c_orm_query_t *q, int i,
                                              int32_t *o) {
  (void)q;
  if (i == 1) {
    *o = 2;
    return C_ORM_OK;
  }
  *o = 1;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback returning rows for parent and child queries.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_step_parent_and_child(c_orm_query_t *q,
                                                  int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_stage_step_cnt == 0 || test_api_g_stage_step_cnt == 2)
    *has_row = 1;
  else
    *has_row = 0;
  test_api_g_stage_step_cnt++;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback failing on third invocation.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on first two steps, error on third.
 */
c_orm_error_t test_api_mock_step_fail_third(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_stage_step_cnt == 0 || test_api_g_stage_step_cnt == 1) {
    *has_row = 1;
    test_api_g_stage_step_cnt++;
    return C_ORM_OK;
  }
  test_api_g_stage_step_cnt++;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock step callback failing on second invocation.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on first step, then error.
 */
c_orm_error_t test_api_mock_step_fail_on_second(c_orm_query_t *q,
                                                int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_stage_step_cnt == 0) {
    *has_row = 1;
  } else if (test_api_g_stage_step_cnt == 1) {
    *has_row = 0;
  } else {
    return C_ORM_ERROR_UNKNOWN;
  }
  test_api_g_stage_step_cnt++;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback failing inside query loop.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on valid steps, error otherwise.
 */
c_orm_error_t test_api_mock_step_fail_inside_loop(c_orm_query_t *q,
                                                  int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_stage_step_cnt == 0 || test_api_g_stage_step_cnt == 2) {
    *has_row = 1;
  } else if (test_api_g_stage_step_cnt == 1) {
    *has_row = 0;
  } else {
    return C_ORM_ERROR_UNKNOWN;
  }
  test_api_g_stage_step_cnt++;
  return C_ORM_OK;
}

/**
 * @brief Mock prepare callback failing on second invocation.
 * @param db Database handle.
 * @param sql SQL statement.
 * @param q Output query pointer.
 * @return C_ORM_OK on first call, error thereafter.
 */
c_orm_error_t test_api_mock_prepare_fail_on_second(c_orm_db_t *db,
                                                   const char *sql,
                                                   c_orm_query_t **q) {
  (void)db;
  (void)sql;
  if (test_api_g_stage_prepare_cnt++ >= 1)
    return C_ORM_ERROR_UNKNOWN;
  *q = (c_orm_query_t *)1;
  return C_ORM_OK;
}

/**
 * @brief Mock bind callback failing on second invocation.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Value to bind.
 * @return C_ORM_OK on first call, error thereafter.
 */
c_orm_error_t test_api_mock_bind_fail_on_second(c_orm_query_t *q, int i,
                                                int32_t val) {
  (void)q;
  (void)val;
  if (test_api_g_stage_bind_cnt++ >= 1) {
    if (i > 0)
      return C_ORM_ERROR_UNKNOWN;
  }
  return C_ORM_OK;
}

/**
 * @brief Mock get callback failing for child foreign keys.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK for index 0, error thereafter.
 */
c_orm_error_t test_api_mock_get_fail_child_fk(c_orm_query_t *q, int i,
                                              int32_t *o) {
  (void)q;
  if (i >= 1)
    return C_ORM_ERROR_UNKNOWN;
  *o = 1;
  return C_ORM_OK;
}

/**
 * @brief Mock get callback failing on child hydration step.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return Error on second step index 0, C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_get_fail_child_hydrate(c_orm_query_t *q, int i,
                                                   int32_t *o) {
  (void)q;
  if (test_api_g_stage_step_cnt >= 2 && i == 0)
    return C_ORM_ERROR_UNKNOWN;
  *o = 1;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null callback failing for child columns.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving null indicator.
 * @return Error for index >= 2, C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_is_null_child_fail(c_orm_query_t *q, int i,
                                               int *out) {
  (void)q;
  if (i >= 2)
    return C_ORM_ERROR_UNKNOWN;
  *out = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null callback reporting non-null for index 1.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving null indicator.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_is_null_nonnull_fail(c_orm_query_t *q, int i,
                                                 int *out) {
  (void)q;
  if (i == 1) {
    *out = 1;
    return C_ORM_OK;
  }
  *out = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_string returning NULL string value.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving NULL pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_get_string_null_val(c_orm_query_t *q, int i,
                                                const char **out) {
  (void)q;
  (void)i;
  *out = NULL;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback succeeding on first step, then failing.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_OK on first call, error thereafter.
 */
c_orm_error_t test_api_mock_step_begin_ok_then_fail(c_orm_query_t *q,
                                                    int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_stage_step_cnt++ == 0) {
    *has_row = 1;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock get_int32 returning 999 on second step.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_stage_get_int32_999(c_orm_query_t *q, int i,
                                                int32_t *o) {
  (void)q;
  (void)i;
  if (test_api_g_stage_step_cnt >= 2) {
    *o = 999;
    return C_ORM_OK;
  }
  *o = 1;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null returning 1 for child columns.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Output receiving null indicator.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_is_null_child_true(c_orm_query_t *q, int i,
                                               int *out) {
  (void)q;
  if (i >= 2) {
    *out = 1;
    return C_ORM_OK;
  }
  *out = 0;
  return C_ORM_OK;
}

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
                                                 size_t *out_size) {
  c_orm_error_t rc;
  (void)ctx;
  if (!in_data)
    return C_ORM_ERROR_MEMORY;
  *out_data = NULL;
  rc = c_orm_system_malloc(in_size, out_data);
  if (rc != C_ORM_OK)
    return rc;
  memcpy(*out_data, in_data, in_size);
  *out_size = in_size;
  return C_ORM_OK;
}

/** @brief Index of column that should trigger simulated getter failure. */
int test_api_g_deep_fail_get = -1;
/** @brief Index of allocation that should trigger simulated OOM in
 * mock_deep_malloc. */
int test_api_g_deep_fail_oom = -1;
/** @brief Allocation invocation counter for mock_deep_malloc. */
int test_api_g_deep_alloc_cnt = 0;

/**
 * @brief Mock malloc with targeted allocation failure injection.
 * @param sz Allocation size in bytes.
 * @param out_ptr Output pointer receiving allocated block or NULL.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated failure.
 */
c_orm_error_t test_api_mock_deep_malloc(size_t sz, void **out_ptr) {
  if (test_api_g_deep_fail_oom == test_api_g_deep_alloc_cnt++) {
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  return c_orm_default_malloc(sz, out_ptr);
}

/** @brief Index of realloc call that should trigger failure in
 * mock_deep_realloc. */
int test_api_g_deep_fail_realloc = -1;
/** @brief Reallocation invocation counter for mock_deep_realloc. */
int test_api_g_deep_realloc_cnt = 0;

/**
 * @brief Mock realloc with targeted allocation failure injection.
 * @param ptr Pointer to existing memory block.
 * @param sz New allocation size in bytes.
 * @param out_ptr Output pointer receiving reallocated block or NULL.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated failure.
 */
c_orm_error_t test_api_mock_deep_realloc(void *ptr, size_t sz, void **out_ptr) {
  if (test_api_g_deep_fail_realloc == test_api_g_deep_realloc_cnt++ ||
      (test_api_g_deep_fail_realloc == 99 && sz >= 200)) {
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  return c_orm_default_realloc(ptr, sz, out_ptr);
}

/**
 * @brief Mock step callback that always returns an error.
 * @param q Query pointer.
 * @param has_row Output receiving row status.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_step_fail(c_orm_query_t *q, int *has_row) {
  (void)q;
  (void)has_row;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock bind_int32 callback that always returns an error.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val Parameter value.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_bind_int32_fail(c_orm_query_t *q, int i,
                                                   int32_t val) {
  (void)q;
  (void)i;
  (void)val;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock bind_string callback that always returns an error.
 * @param q Query pointer.
 * @param i Parameter index.
 * @param val String value.
 * @return C_ORM_ERROR_UNKNOWN.
 */
c_orm_error_t test_api_mock_always_bind_string_fail(c_orm_query_t *q, int i,
                                                    const char *val) {
  (void)q;
  (void)i;
  (void)val;
  return C_ORM_ERROR_UNKNOWN;
}

/** @brief Well-known binary (WKB) data representation for a Point. */
static unsigned char g_deep_pt_wkb[21] = {
    1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xf0, 0x3f, 0, 0, 0, 0, 0, 0, 0x00, 0x40};

/** @brief Well-known binary (WKB) data representation for a Polygon. */
static unsigned char g_deep_poly_wkb[45] = {
    1, 3, 0, 0, 0,    1,    0,    0, 0, 2, 0, 0, 0,    0,    0,
    0, 0, 0, 0, 0xf0, 0x3f, 0,    0, 0, 0, 0, 0, 0x00, 0x40, 0,
    0, 0, 0, 0, 0,    0x08, 0x40, 0, 0, 0, 0, 0, 0,    0x10, 0x40};

/** @brief Dummy timestamp string for deep coverage tests. */
const char *test_api_g_deep_ts_str = "2024-01-01 12:00:00";

/**
 * @brief Mock get_int32 with failure targeting.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int32 pointer.
 * @return C_ORM_OK or error.
 */
c_orm_error_t test_api_mock_deep_get_int32(c_orm_query_t *q, int i,
                                           int32_t *o) {
  (void)q;
  if (test_api_g_deep_fail_get == 0 && i > 0)
    return C_ORM_ERROR_UNKNOWN;
  *o = 1;
  (void)i;
  return C_ORM_OK;
}

/**
 * @brief Mock get_int64 with failure targeting.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output int64 pointer.
 * @return C_ORM_OK or error.
 */
c_orm_error_t test_api_mock_deep_get_int64(c_orm_query_t *q, int i,
                                           int64_t *o) {
  (void)q;
  (void)i;
  if (test_api_g_deep_fail_get == 1)
    return C_ORM_ERROR_UNKNOWN;
  *o = 1234567890;
  return C_ORM_OK;
}

/**
 * @brief Mock get_double with failure targeting.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output double pointer.
 * @return C_ORM_OK or error.
 */
c_orm_error_t test_api_mock_deep_get_double(c_orm_query_t *q, int i,
                                            double *o) {
  (void)q;
  (void)i;
  if (test_api_g_deep_fail_get == 2)
    return C_ORM_ERROR_UNKNOWN;
  *o = 2.71828;
  return C_ORM_OK;
}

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
                                          const void **o, size_t *s) {
  (void)q;
  if (test_api_g_deep_fail_get == 3) {
    if (i == 11)
      return C_ORM_ERROR_UNKNOWN;
  }
  if (test_api_g_deep_fail_get == 4) {
    if (i == 12)
      return C_ORM_ERROR_UNKNOWN;
  }
  if (i == 11) {
    *o = g_deep_pt_wkb;
    *s = sizeof(g_deep_pt_wkb);
  } else if (i == 12) {
    *o = g_deep_poly_wkb;
    *s = sizeof(g_deep_poly_wkb);
  } else {
    *o = "blobdata";
    *s = 8;
  }
  return C_ORM_OK;
}

/**
 * @brief Mock get_string returning timestamp string.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output string pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_deep_get_string(c_orm_query_t *q, int i,
                                            const char **o) {
  (void)q;
  (void)i;
  *o = test_api_g_deep_ts_str;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null returning 0 for deep coverage tests.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Output null indicator.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_deep_is_null_false(c_orm_query_t *q, int i,
                                               int *o) {
  (void)q;
  (void)i;
  *o = 0;
  return C_ORM_OK;
}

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
                                                 size_t *outs) {
  (void)in;
  (void)ins;
  (void)ctx;
  (void)out;
  (void)outs;
  return C_ORM_ERROR_UNKNOWN;
}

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
                                                 size_t *outs) {
  (void)in;
  (void)ins;
  (void)ctx;
  (void)out;
  (void)outs;
  return C_ORM_ERROR_UNKNOWN;
}

/** @brief Static buffer of dummy blob data. */
const unsigned char test_api_g_dummy_blob_data_100[64] = {
    0x01, 0x03, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
/** @brief Size parameter for mock_cov_blob_100. */
size_t test_api_g_cov_blob_size_100 = 0;

/**
 * @brief Mock get_blob returning g_dummy_blob_data_100.
 * @param q Query pointer.
 * @param i Column index.
 * @param val Output data pointer.
 * @param size Output size pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_mock_cov_blob_100(c_orm_query_t *q, int i,
                                         const void **val, size_t *size) {
  (void)q;
  (void)i;
  *val = test_api_g_dummy_blob_data_100;
  *size = test_api_g_cov_blob_size_100;
  return C_ORM_OK;
}

/**
 * @brief Dummy record expiration callback.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param obj Record pointer.
 * @param ud User data pointer.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_dummy_cov_expire_callback_100(
    c_orm_db_t *db, const c_orm_table_meta_t *meta, void *obj, void *ud) {
  (void)db;
  (void)meta;
  (void)obj;
  (void)ud;
  return C_ORM_OK;
}

/**
 * @brief Mock malloc that always returns C_ORM_ERROR_MEMORY.
 * @param s Allocation size in bytes.
 * @param out_ptr Output pointer receiving NULL.
 * @return C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_api_cov_always_null_malloc(size_t s, void **out_ptr) {
  (void)s;
  *out_ptr = NULL;
  return C_ORM_ERROR_MEMORY;
}

/**
 * @brief Out of memory test iteration runner.
 *
 * @param test_func Test function pointer to execute.
 * @param max_allocs Maximum allocation iterations to attempt.
 */
void test_oom_runner(void (*test_func)(void), int max_allocs) {
  int i;
  for (i = 0; i < max_allocs; i++) {
    test_api_g_malloc_target = i;
    test_api_g_malloc_count = 0;
    test_api_g_step_count = 0;
    test_api_g_malloc_fail = 1;
    test_func();
    test_api_free_tracked();
    test_api_g_malloc_fail = 0;
    if (test_api_g_malloc_count < i)
      break;
  }
  test_api_g_malloc_fail = 0;
  test_api_g_step_count = 0;
  test_func();
  test_api_free_tracked();
}

/**
 * @brief Database failure test iteration runner.
 *
 * @param test_func Test function pointer to execute.
 * @param max_calls Maximum database call iterations to attempt.
 */
void test_db_runner(void (*test_func)(void), int max_calls) {
  int i;
  for (i = 0; i < max_calls; i++) {
    test_api_g_db_target = i;
    test_api_g_db_count = 0;
    test_api_g_step_count = 0;
    test_api_g_db_fail = 1;
    test_func();
    test_api_free_tracked();
    test_api_g_db_fail = 0;
    if (test_api_g_db_count < i)
      break;
  }
  test_api_g_db_fail = 0;
  test_api_g_step_count = 0;
  test_func();
  test_api_free_tracked();
}
