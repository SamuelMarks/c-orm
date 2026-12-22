/**
 * @file test_gcc_branch_coverage.c
 * @defgroup test_gcc_branch_coverage GCC Short-Circuit and OOM Branch Suite
 * @brief Exercises remaining GCC gcov short-circuit, OOM, POSIX mutex, SQLite
 * incremental BLOB abort, COBOL Copybook, decimal, SQL DDL, and OpenAPI codegen
 * branches using greatest.h OOM sweeps, DEFER, and enum assertions.
 */

#if !defined(_WIN32) && !defined(_WIN64)
#ifndef _XOPEN_SOURCE
#define _XOPEN_SOURCE 600
#endif
#ifndef _DEFAULT_SOURCE
#define _DEFAULT_SOURCE 1
#endif
#endif

/* clang-format off */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32) && !defined(_WIN64) && !defined(EMSCRIPTEN_NO_THREADS) && \
    !defined(C_ORM_NO_THREADS)
#include <pthread.h>
#endif
#include "greatest.h"
#include "test_oom_bridge.h"
#include "abstract_struct.h"
#include "c_cdd/json_dom.h"
#include "c_orm_api.h"
#include "c_orm_c_to_sql.h"
#ifdef C_ORM_ENABLE_COPYBOOK
#include "c_orm_copybook.h"
#endif
#include "c_orm_db.h"
#include "c_orm_decimal.h"
#include "c_orm_fs.h"
#include "c_orm_memory.h"
#include "c_orm_memory_internal.h"
#include "c_orm_migrations.h"
#ifdef C_ORM_ENABLE_ODBC
#include "c_orm_odbc.h"
#include "test_odbc_common.h"
#endif
#include "c_orm_oauth2.h"
#include "c_orm_safe_crt.h"
#include "c_orm_sql.h"
#include "c_orm_sql_to_c.h"
#include "c_orm_sqlite.h"
#include "orm_gen.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#if !defined(_WIN32) && !defined(_WIN64) && !defined(EMSCRIPTEN_NO_THREADS) && \
    !defined(C_ORM_NO_THREADS) && defined(C_ORM_TEST_ALLOCATOR)
/**
 * @brief Function pointer type for POSIX mutex initialization hook.
 */
typedef c_orm_error_t (*gcc_cov_mutex_init_fn_t)(
    pthread_mutex_t *mutex, const pthread_mutexattr_t *attr);

/**
 * @brief Function pointer type for POSIX mutex lock/unlock/destroy hooks.
 */
typedef c_orm_error_t (*gcc_cov_mutex_op_fn_t)(pthread_mutex_t *mutex);

/** @brief Exported test hook for cache pthread_mutex_init. */
C_ORM_EXPORT extern gcc_cov_mutex_init_fn_t c_orm_mutex_init_ptr;
/** @brief Exported test hook for cache pthread_mutex_lock. */
C_ORM_EXPORT extern gcc_cov_mutex_op_fn_t c_orm_mutex_lock_ptr;
/** @brief Exported test hook for cache pthread_mutex_unlock. */
C_ORM_EXPORT extern gcc_cov_mutex_op_fn_t c_orm_mutex_unlock_ptr;
/** @brief Exported test hook for cache pthread_mutex_destroy. */
C_ORM_EXPORT extern gcc_cov_mutex_op_fn_t c_orm_mutex_destroy_ptr;
#endif

/* ==========================================================================
 * 1. JSON DOM + c-orm Tracked OOM Bridge & Sweeps
 * ========================================================================== */

/**
 * @brief Tracked JSON DOM malloc callback forwarding to `greatest`
 * `TRACK_ALLOC`.
 * @param sz Requested allocation byte size.
 * @return Allocated pointer on success, or NULL on injected OOM.
 */
static void *oom_json_dom_malloc(size_t sz) {
  void *ptr = NULL;
  greatest_err_t rc = TRACK_ALLOC(sz, &ptr);
  return rc == GREATEST_ERR_SUCCESS ? ptr : NULL;
}

/**
 * @brief Tracked JSON DOM free callback forwarding to `greatest` `TRACK_FREE`.
 * @param ptr Tracked pointer to deallocate (safe if NULL).
 */
static void oom_json_dom_free(void *ptr) {
  greatest_err_t rc = TRACK_FREE(ptr);
  if (rc != GREATEST_ERR_SUCCESS) {
    return;
  }
}

/**
 * @brief LIFO `DEFER` callback restoring default JSON DOM and `c-orm`
 * allocators.
 * @param udata Unused closure pointer.
 * @return GREATEST_ERR_SUCCESS on success.
 */
NO_DISCARD static greatest_err_t restore_json_and_orm_oom_cb(void *udata) {
  cdd_c_error_t jrc = cdd_json_set_allocation_functions(NULL, NULL);
  greatest_err_t grc = c_orm_greatest_oom_restore_cb(udata);
  if (jrc != CDD_C_SUCCESS) {
    return GREATEST_ERR_FAILURE;
  }
  return grc;
}

/**
 * @brief OOM sweep target exercising `cdd_c_abstract_struct_from_json` when
 * both `cdd_json_parse_string` and `c-orm` allocations are tracked by
 * `greatest`.
 * @param udata Unused closure pointer.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_abstract_from_json_target(void *udata) {
  cdd_c_abstract_struct_t as;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc = C_ORM_OK;
  (void)udata;
  memset(&as, 0, sizeof(as));
  rc = cdd_c_abstract_struct_from_json("{\"id\":42,\"tag\":\"ok\"}", &as);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }
  frc = cdd_c_abstract_struct_free(&as);
  return c_orm_to_greatest_oom_err(frc);
}

/**
 * @brief OOM sweep target exercising `c_orm_oauth2_token_parse_json` when both
 * `cdd_json_parse_string` and `c-orm` allocations are tracked by `greatest`.
 * @param udata Unused closure pointer.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_oauth2_parse_token_target(void *udata) {
  c_orm_oauth2_token_t tok;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc = C_ORM_OK;
  (void)udata;
  memset(&tok, 0, sizeof(tok));
  rc = c_orm_oauth2_token_parse_json(
      "{\"access_token\":\"at_1\",\"token_type\":\"Bearer\",\"expires_in\":60}",
      &tok);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }
  frc = c_orm_free_columns(&c_orm_token_meta, &tok);
  return c_orm_to_greatest_oom_err(frc);
}

/**
 * @brief Verifies sticky and single-shot OOM sweeps across JSON parsing in
 * `cdd_c_abstract_struct_from_json` and `c_orm_oauth2_token_parse_json`, plus
 * tab-delimited OAuth2 scope validation.
 * @return GREATEST test result.
 */
TEST test_json_oom_sweeps_and_oauth2_tab_scopes(void) {
  cdd_c_error_t jrc = CDD_C_SUCCESS;
  c_orm_error_t orc = C_ORM_OK;
  int is_valid = 0;

  TRY(c_orm_greatest_oom_install());
  jrc =
      cdd_json_set_allocation_functions(oom_json_dom_malloc, oom_json_dom_free);
  ASSERT_EQ_INT((int)CDD_C_SUCCESS, (int)jrc);
  DEFER(restore_json_and_orm_oom_cb, NULL);

  ASSERT_OOM_SWEEP(sweep_abstract_from_json_target, NULL, 1);
  ASSERT_OOM_SWEEP(sweep_abstract_from_json_target, NULL, 0);

  ASSERT_OOM_SWEEP(sweep_oauth2_parse_token_target, NULL, 1);
  ASSERT_OOM_SWEEP(sweep_oauth2_parse_token_target, NULL, 0);

  /* Tab-delimited granted and requested scopes */
  orc = c_orm_oauth2_validate_scope("\tadmin\twrite\tread\t", "\tread\twrite\t",
                                    &is_valid);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_EQ_INT(1, is_valid);

  orc = c_orm_oauth2_validate_scope("\t", "\t", &is_valid);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_EQ_INT(1, is_valid);

  PASS();
}

/* ==========================================================================
 * 2. ORM API Escape, Soft-Delete, Non-Null Bool Hydration & 16-Row Cap OOM
 * ========================================================================== */

/**
 * @brief Entity fixture with 4 columns (`id`, `deleted_at`, `is_deleted`,
 * `flag`) used for soft-delete loop-termination and non-null bool hydration.
 */
typedef struct GccCovSoftBoolRow {
  /** @brief Primary key. */
  int32_t id;
  /** @brief Soft-delete timestamp string. */
  char *deleted_at;
  /** @brief Soft-delete integer flag. */
  int32_t is_deleted;
  /** @brief Non-nullable boolean column. */
  unsigned char flag;
} GccCovSoftBoolRow_t;

/**
 * @brief Dynamic array container matching `struct Generic_Array` layout for
 * `GccCovSoftBoolRow_t`.
 */
typedef struct GccCovSoftBoolArray {
  /** @brief Heap array of hydrated rows. */
  GccCovSoftBoolRow_t *data;
  /** @brief Active hydrated row count. */
  size_t length;
  /** @brief Allocated row capacity. */
  size_t capacity;
} GccCovSoftBoolArray_t;

/**
 * @brief Verifies `c_orm_escape_string` with `NULL` driver name, 4-column
 * soft-delete early loop exit (`n_fields == 2` while `i < num_columns`),
 * non-nullable boolean `false` (`0`) hydration, and `c_orm_hydrate_all` error
 * unwind at the exact initial 16-row capacity boundary (`count == cap == 16`).
 * @return GREATEST test result.
 */
TEST test_api_escape_soft_delete_bool_and_hydrate_cap(void) {
  static const c_orm_column_meta_t cols[4] = {
      {"id", C_ORM_TYPE_INT32, offsetof(GccCovSoftBoolRow_t, id), true, false,
       NULL, false, false, 0U, 0U, 0U, 0U},
      {"deleted_at", C_ORM_TYPE_STRING,
       offsetof(GccCovSoftBoolRow_t, deleted_at), false, true, NULL, false,
       false, 0U, 0U, 0U, 0U},
      {"is_deleted", C_ORM_TYPE_INT32,
       offsetof(GccCovSoftBoolRow_t, is_deleted), false, false, NULL, false,
       false, 0U, 0U, 0U, 0U},
      {"flag", C_ORM_TYPE_BOOL, offsetof(GccCovSoftBoolRow_t, flag), false,
       false, NULL, false, false, 0U, 0U, 0U, 0U}};
  static char up_ddl[] =
      "CREATE TABLE sb_rows (id INT PRIMARY KEY, deleted_at TEXT, "
      "is_deleted INT, flag INT);";
  c_orm_table_meta_t meta;
  c_orm_db_t fake_db;
  c_orm_db_t *db = NULL;
  c_orm_query_t *q = NULL;
  GccCovSoftBoolRow_t row;
  GccCovSoftBoolRow_t out_row;
  GccCovSoftBoolArray_t arr;
  char esc_buf[32];
  int k = 0;
  c_orm_error_t orc = C_ORM_OK;

  memset(&fake_db, 0, sizeof(fake_db));
  memset(esc_buf, 0, sizeof(esc_buf));
  /* driver_name == NULL and driver_name == "mysql" branches in
   * c_orm_escape_string */
  orc = c_orm_escape_string(&fake_db, "a'b\\c", esc_buf, sizeof(esc_buf));
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_STR_EQ("a''b\\c", esc_buf);
  fake_db.driver_name = "mysql";
  orc = c_orm_escape_string(&fake_db, "a'b\\c", esc_buf, sizeof(esc_buf));
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_STR_EQ("a''b\\\\c", esc_buf);
  fake_db.driver_name = "sqlite";
  orc = c_orm_escape_string(&fake_db, "a'b\\c", esc_buf, sizeof(esc_buf));
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_STR_EQ("a''b\\c", esc_buf);

  memset(&meta, 0, sizeof(meta));
  meta.name = "sb_rows";
  meta.columns = cols;
  meta.num_columns = 4U;
  meta.struct_size = sizeof(GccCovSoftBoolRow_t);
  meta.query_select_all =
      "SELECT id, deleted_at, is_deleted, flag FROM sb_rows";
  meta.query_select_by_pk =
      "SELECT id, deleted_at, is_deleted, flag FROM sb_rows WHERE id = ?";
  meta.query_insert = "INSERT INTO sb_rows (id, deleted_at, is_deleted, flag) "
                      "VALUES (?, ?, ?, ?)";
  meta.query_delete_by_pk = "DELETE FROM sb_rows WHERE id = ?";

  orc = c_orm_register_soft_delete_hook(&meta);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  orc = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  /* Apply migration under sqlite, and probe dry-run migration under real mock
   * "odbc" connection */
  {
    c_orm_migration_t mig;
    memset(&mig, 0, sizeof(mig));
    ASSERT_ENUM_EQ(C_ORM_OK,
                   C_ORM_STRCPY(mig.version, sizeof(mig.version), "2026121901"),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK,
                   C_ORM_STRCPY(mig.name, sizeof(mig.name), "init_sb"),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK,
                   C_ORM_STRCPY(mig.hash, sizeof(mig.hash), "hash_sb_01"),
                   c_orm_err_enum_str);
    mig.up_sql = up_ddl;
    orc = c_orm_migrate_all(db, &mig, 1U, NULL);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
#ifdef C_ORM_ENABLE_ODBC
    {
      c_orm_odbc_api_t mock_api;
      c_orm_db_t *odbc_db = NULL;
      c_orm_migration_options_t dry_opts;
      memset(&dry_opts, 0, sizeof(dry_opts));
      dry_opts.dry_run = 1;
      ASSERT_ENUM_EQ(C_ORM_OK, test_odbc_reset_mock_state(),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(&mock_api),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK,
                     c_orm_odbc_connect("odbc://localhost/db", &odbc_db),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_migrate_all(odbc_db, &mig, 1U, &dry_opts),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, odbc_db->vtable->disconnect(odbc_db),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(NULL),
                     c_orm_err_enum_str);
    }
#endif
  }

  /* Insert 17 rows with flag alternating 0 and 1 */
  for (k = 1; k <= 17; k++) {
    memset(&row, 0, sizeof(row));
    row.id = (int32_t)k;
    row.deleted_at = NULL;
    row.is_deleted = 0;
    row.flag = (unsigned char)((k % 2 == 0) ? 1U : 0U);
    orc = c_orm_insert(db, &meta, &row);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  }

  /* Hydrate row 1 (flag == 0 -> non-nullable C_ORM_TYPE_BOOL val == 0) and row
   * 2 (flag == 1) */
  memset(&out_row, 0, sizeof(out_row));
  out_row.flag = 99U;
  orc = c_orm_find_by_id_int32(db, &meta, 1, &out_row);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  EXPECT_EQ_INT(0, (int)out_row.flag);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_free_columns(&meta, &out_row),
                 c_orm_err_enum_str);

  memset(&out_row, 0, sizeof(out_row));
  orc = c_orm_find_by_id_int32(db, &meta, 2, &out_row);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  EXPECT_EQ_INT(1, (int)out_row.flag);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_free_columns(&meta, &out_row),
                 c_orm_err_enum_str);

  /* Soft-delete row 1 across 4-column meta (n_fields reaches 2 at i=2 while
   * i < 4) */
  memset(&row, 0, sizeof(row));
  row.id = 1;
  orc = c_orm_delete(db, &meta, &row);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_free_columns(&meta, &row), c_orm_err_enum_str);

  /* OOM on realloc from cap=16 to cap=32 in c_orm_hydrate_all (count==16,
   * cap==16 -> j <= count && j < cap terminates on j < cap at j=16!) */
  orc = db->vtable->prepare(db, meta.query_select_all, &q);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  TRY(c_orm_greatest_oom_install());
  /* Alloc 1 is initial realloc(NULL, 16 * struct_size) + Alloc 2 for row 1's
   * non-null deleted_at string -> fail on the 3rd allocation (1-based, realloc
   * from cap=16 to cap=32 when count==16 and cap==16) */
  OOM_FAIL_AFTER(3UL, 1);
  memset(&arr, 0, sizeof(arr));
  orc = c_orm_hydrate_all(db, q, &meta, &arr);
  ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);
  ASSERT_NULL(arr.data);
  ASSERT_NO_LEAKS();
  TRY(c_orm_greatest_oom_restore_cb(NULL));

  ASSERT_ENUM_EQ(C_ORM_OK, db->vtable->finalize(q), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, db->vtable->disconnect(db), c_orm_err_enum_str);
  PASS();
}

/* ==========================================================================
 * 3. POSIX Mutex Error-Check, Compat Env/Tmpfile & SQLite Aborted BLOB Close
 * ========================================================================== */

#if !defined(_WIN32) && !defined(_WIN64) && !defined(EMSCRIPTEN_NO_THREADS) && \
    !defined(C_ORM_NO_THREADS) && defined(C_ORM_TEST_ALLOCATOR)
/**
 * @brief Static-duration holder ensuring the `PTHREAD_MUTEX_ERRORCHECK` test
 * mutex outlives the test stack frame when `greatest_test_post` drains `DEFER`
 * callbacks (and never leaves a dangling stack node in musl `robust_list`).
 */
typedef struct GccCovErrMutexGuard {
  /** @brief Underlying POSIX error-checking mutex. */
  pthread_mutex_t mtx;
  /** @brief Non-zero while `mtx` is initialized and not yet destroyed. */
  int initialized;
  /** @brief Non-zero while `mtx` is owned by the active test thread. */
  int locked;
} GccCovErrMutexGuard_t;

/** @brief Static-duration instance passed to `DEFER(cleanup_errcheck_mutex_cb,
 * ...)`. */
static GccCovErrMutexGuard_t gcc_cov_err_mutex_guard;

/**
 * @brief LIFO `DEFER` callback unlocking (if still held) and destroying a
 * `GccCovErrMutexGuard_t` before the enclosing test's stack frame exits.
 * @param udata Pointer to `GccCovErrMutexGuard_t`.
 * @return GREATEST_ERR_SUCCESS on clean teardown, or GREATEST_ERR_FAILURE.
 */
NO_DISCARD static greatest_err_t cleanup_errcheck_mutex_cb(void *udata) {
  GccCovErrMutexGuard_t *guard = (GccCovErrMutexGuard_t *)udata;
  c_orm_error_t urc = C_ORM_OK;
  c_orm_error_t drc = C_ORM_OK;
  if (guard == NULL || !guard->initialized) {
    return GREATEST_ERR_SUCCESS;
  }
  if (guard->locked) {
    urc = c_orm_mutex_unlock_ptr(&guard->mtx);
    guard->locked = 0;
  }
  drc = c_orm_mutex_destroy_ptr(&guard->mtx);
  guard->initialized = 0;
  return (urc == C_ORM_OK && drc == C_ORM_OK) ? GREATEST_ERR_SUCCESS
                                              : GREATEST_ERR_FAILURE;
}

static gcc_cov_mutex_op_fn_t gcc_cov_saved_destroy_ptr = NULL;

/**
 * @brief Mock `c_orm_free_fn_t` that releases heap memory and simulates a
 * deallocation error (`C_ORM_ERROR_MEMORY`).
 * @param ptr Heap pointer to free.
 * @return C_ORM_ERROR_MEMORY.
 */
NO_DISCARD static c_orm_error_t gcc_cov_fail_after_free(void *ptr) {
  free(ptr);
  return C_ORM_ERROR_MEMORY;
}

/**
 * @brief Mock POSIX mutex init callback simulating `pthread_mutex_init`
 * failure.
 * @param mutex Unused mutex pointer.
 * @param attr Unused attribute pointer.
 * @return C_ORM_ERROR_BUSY.
 */
NO_DISCARD static c_orm_error_t
gcc_cov_fail_mutex_init(pthread_mutex_t *mutex,
                        const pthread_mutexattr_t *attr) {
  (void)mutex;
  (void)attr;
  return C_ORM_ERROR_BUSY;
}

/**
 * @brief Mock POSIX mutex destroy callback destroying the underlying mutex and
 * simulating a `C_ORM_ERROR_BUSY` status.
 * @param mutex Initialized mutex pointer.
 * @return C_ORM_ERROR_BUSY.
 */
NO_DISCARD static c_orm_error_t
gcc_cov_fail_mutex_destroy(pthread_mutex_t *mutex) {
  c_orm_error_t drc = C_ORM_OK;
  if (gcc_cov_saved_destroy_ptr != NULL) {
    drc = gcc_cov_saved_destroy_ptr(mutex);
  }
  return drc == C_ORM_OK ? C_ORM_ERROR_BUSY : drc;
}
#endif

/**
 * @brief Exercises POSIX `pthread_mutex_*` failure branches via NULL guards and
 * `PTHREAD_MUTEX_ERRORCHECK`, `c_orm_tmpfile` / `c_orm_setenv` /
 * `c_orm_unsetenv` failure paths, in-memory driver cell/DDL edge cases, and
 * SQLite incremental `c_orm_sqlite_blob_close` after row-deletion abort.
 * @return GREATEST test result.
 */
TEST test_posix_mutex_compat_memory_and_sqlite_blob_abort(void) {
  FILE *tmp_fp = NULL;
  c_orm_db_t *db = NULL;
  void *blob_h = NULL;
  c_orm_error_t orc = C_ORM_OK;

#if !defined(_WIN32) && !defined(_WIN64) && !defined(EMSCRIPTEN_NO_THREADS) && \
    !defined(C_ORM_NO_THREADS) && defined(C_ORM_TEST_ALLOCATOR)
  {
    pthread_mutexattr_t attr;
    int prc = 0;

    TRY(cleanup_errcheck_mutex_cb(&gcc_cov_err_mutex_guard));
    memset(&gcc_cov_err_mutex_guard, 0, sizeof(gcc_cov_err_mutex_guard));

    /* 1. NULL mutex guards across init / lock / unlock / destroy wrappers */
    ASSERT_ENUM_EQ(C_ORM_ERROR_BUSY, c_orm_mutex_init_ptr(NULL, NULL),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_BUSY, c_orm_mutex_lock_ptr(NULL),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_BUSY, c_orm_mutex_unlock_ptr(NULL),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_BUSY, c_orm_mutex_destroy_ptr(NULL),
                   c_orm_err_enum_str);

    prc = pthread_mutexattr_init(&attr);
    ASSERT_EQ_INT(0, prc);
    prc = pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    ASSERT_EQ_INT(0, prc);
    orc = c_orm_mutex_init_ptr(&gcc_cov_err_mutex_guard.mtx, &attr);
    prc = pthread_mutexattr_destroy(&attr);
    ASSERT_EQ_INT(0, prc);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    gcc_cov_err_mutex_guard.initialized = 1;
    DEFER(cleanup_errcheck_mutex_cb, &gcc_cov_err_mutex_guard);

    /* 2. Unlocking an unlocked ERRORCHECK mutex -> EPERM -> C_ORM_ERROR_BUSY */
    orc = c_orm_mutex_unlock_ptr(&gcc_cov_err_mutex_guard.mtx);
    ASSERT_ENUM_EQ(C_ORM_ERROR_BUSY, orc, c_orm_err_enum_str);

    /* Also exercise c_orm_mutex_unlock with c_orm_mock_cache_unlock_fail=1 when
     * urc != C_ORM_OK */
    c_orm_mock_cache_unlock_fail = 1;
    orc = c_orm_mutex_unlock(&gcc_cov_err_mutex_guard.mtx);
    c_orm_mock_cache_unlock_fail = 0;
    ASSERT_ENUM_EQ(C_ORM_ERROR_BUSY, orc, c_orm_err_enum_str);

    /* 3. Relocking an already-locked ERRORCHECK mutex -> EDEADLK */
    orc = c_orm_mutex_lock_ptr(&gcc_cov_err_mutex_guard.mtx);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    gcc_cov_err_mutex_guard.locked = 1;
    orc = c_orm_mutex_lock_ptr(&gcc_cov_err_mutex_guard.mtx);
    ASSERT_ENUM_EQ(C_ORM_ERROR_BUSY, orc, c_orm_err_enum_str);

    /* 4. Clean unlock and destroy (avoiding POSIX UB of destroying a locked
     * mutex, where musl/Emscripten returns 0 and leaves robust_list linked) */
    ASSERT_ENUM_EQ(C_ORM_OK,
                   c_orm_mutex_unlock_ptr(&gcc_cov_err_mutex_guard.mtx),
                   c_orm_err_enum_str);
    gcc_cov_err_mutex_guard.locked = 0;
    ASSERT_ENUM_EQ(C_ORM_OK,
                   c_orm_mutex_destroy_ptr(&gcc_cov_err_mutex_guard.mtx),
                   c_orm_err_enum_str);
    gcc_cov_err_mutex_guard.initialized = 0;

    /* 5. Exercise c_orm_system_free failure percolation in c_orm_mutex_create
     * and c_orm_mutex_destroy */
    {
      void *lk = NULL;
      c_orm_malloc_fn_t orig_m = c_orm_malloc;
      c_orm_realloc_fn_t orig_r = c_orm_realloc;
      gcc_cov_mutex_init_fn_t orig_init_ptr = c_orm_mutex_init_ptr;
      gcc_cov_mutex_op_fn_t orig_destroy_ptr = c_orm_mutex_destroy_ptr;

      gcc_cov_saved_destroy_ptr = orig_destroy_ptr;
      ASSERT_ENUM_EQ(
          C_ORM_OK,
          c_orm_set_allocators(orig_m, orig_r, gcc_cov_fail_after_free),
          c_orm_err_enum_str);

      c_orm_mock_cache_init_fail = 1;
      orc = c_orm_mutex_create(&lk);
      c_orm_mock_cache_init_fail = 0;
      ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);
      ASSERT_NULL(lk);

      c_orm_mutex_init_ptr = gcc_cov_fail_mutex_init;
      orc = c_orm_mutex_create(&lk);
      c_orm_mutex_init_ptr = orig_init_ptr;
      ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);
      ASSERT_NULL(lk);

      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_reset_allocators(), c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_mutex_create(&lk), c_orm_err_enum_str);
      ASSERT_ENUM_EQ(
          C_ORM_OK,
          c_orm_set_allocators(orig_m, orig_r, gcc_cov_fail_after_free),
          c_orm_err_enum_str);
      c_orm_mutex_destroy_ptr = gcc_cov_fail_mutex_destroy;
      orc = c_orm_mutex_destroy(lk);
      c_orm_mutex_destroy_ptr = orig_destroy_ptr;
      ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);

      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_reset_allocators(), c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_mutex_create(&lk), c_orm_err_enum_str);
      ASSERT_ENUM_EQ(
          C_ORM_OK,
          c_orm_set_allocators(orig_m, orig_r, gcc_cov_fail_after_free),
          c_orm_err_enum_str);
      c_orm_mock_cache_destroy_fail = 1;
      orc = c_orm_mutex_destroy(lk);
      c_orm_mock_cache_destroy_fail = 0;
      ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);

      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_reset_allocators(), c_orm_err_enum_str);
      gcc_cov_saved_destroy_ptr = NULL;
    }
  }
#endif

  /* Compat tmpfile / setenv / unsetenv failure branches */
  c_orm_mock_tmpfile_fail = 1;
  orc = c_orm_tmpfile(&tmp_fp);
  c_orm_mock_tmpfile_fail = 0;
  ASSERT_ENUM_EQ(C_ORM_ERROR_UNKNOWN, orc, c_orm_err_enum_str);
  ASSERT_NULL(tmp_fp);

  orc = c_orm_tmpfile(&tmp_fp);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(tmp_fp);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_fclose(tmp_fp), c_orm_err_enum_str);

  ASSERT_ENUM_EQ(C_ORM_ERROR_UNKNOWN, c_orm_setenv("BAD=KEY", "1"),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_ERROR_UNKNOWN, c_orm_setenv("", "1"),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_ERROR_UNKNOWN, c_orm_unsetenv("BAD=KEY"),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_ERROR_UNKNOWN, c_orm_unsetenv(""), c_orm_err_enum_str);

  /* Memory driver internal cell clone (s == NULL) & NULL cell compare &
   * unclosed table constraint paren */
  {
    mem_cell_t src_cell;
    mem_cell_t *cloned = NULL;
    int ord = 0;

    memset(&src_cell, 0, sizeof(src_cell));
    src_cell.type = MEM_VAL_STRING;
    src_cell.s = NULL;
    orc = c_orm_mem_clone_mem_cell(&src_cell, &cloned);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    ASSERT_NOT_NULL(cloned);
    ASSERT_NULL(cloned->s);
    ASSERT_ENUM_EQ(C_ORM_OK, c_orm_system_free(cloned), c_orm_err_enum_str);

    src_cell.type = MEM_VAL_INT32;
    src_cell.i32 = 5;
    ASSERT_EQ_INT(1, c_orm_mem_mem_cmp_cells(NULL, &src_cell, &ord));
    EXPECT_EQ_INT(-1, ord);
    ASSERT_EQ_INT(1, c_orm_mem_mem_cmp_cells(&src_cell, NULL, &ord));
    EXPECT_EQ_INT(1, ord);
    ASSERT_EQ_INT(1, c_orm_mem_mem_cmp_cells(NULL, NULL, &ord));
    EXPECT_EQ_INT(0, ord);
    {
      mem_cell_t null_cell;
      memset(&null_cell, 0, sizeof(null_cell));
      null_cell.type = MEM_VAL_NULL;
      ASSERT_EQ_INT(1, c_orm_mem_mem_cmp_cells(&null_cell, &src_cell, &ord));
      EXPECT_EQ_INT(-1, ord);
    }

    orc = c_orm_memory_connect(":memory:", &db);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    orc = c_orm_execute_raw(db, "CREATE TABLE t_unc (id INT, PRIMARY KEY (id");
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    orc = c_orm_execute_raw(
        db, "CREATE TABLE t_pk_end (id INT, PRIMARY KEY (id));");
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK, db->vtable->disconnect(db), c_orm_err_enum_str);
    db = NULL;
  }

  /* SQLite incremental BLOB commit blocked by concurrent reader SHARED lock on
   * 8.3 file DB -> sqlite3_blob_close returns SQLITE_BUSY != SQLITE_OK */
  {
    c_orm_db_t *db2 = NULL;
    c_orm_query_t *hold_q = NULL;
    int has_r = 0;

    ASSERT_ENUM_EQ(C_ORM_OK, c_orm_fs_remove("BLB_LCK.DB", NULL),
                   c_orm_err_enum_str);
    orc = c_orm_sqlite_connect("BLB_LCK.DB", &db);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    ASSERT_ENUM_EQ(
        C_ORM_OK,
        c_orm_execute_raw(
            db, "CREATE TABLE b_abort (id INTEGER PRIMARY KEY, payload BLOB);"),
        c_orm_err_enum_str);
    ASSERT_ENUM_EQ(
        C_ORM_OK,
        c_orm_execute_raw(db, "INSERT INTO b_abort VALUES (1, zeroblob(16));"),
        c_orm_err_enum_str);

    orc = c_orm_sqlite_connect("BLB_LCK.DB", &db2);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    ASSERT_ENUM_EQ(
        C_ORM_OK, db2->vtable->prepare(db2, "SELECT id FROM b_abort;", &hold_q),
        c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK, db2->vtable->step(hold_q, &has_r),
                   c_orm_err_enum_str);
    EXPECT_EQ_INT(1, has_r);

    orc =
        c_orm_sqlite_blob_open(db, "main", "b_abort", "payload", 1, 1, &blob_h);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    ASSERT_NOT_NULL(blob_h);
    orc = c_orm_sqlite_blob_write(blob_h, "abcd", 4, 0);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    /* db2 holds SHARED lock via unfinalized hold_q -> implicit commit in
     * sqlite3_blob_close fails with SQLITE_BUSY! */
    orc = c_orm_sqlite_blob_close(blob_h);
    ASSERT_ENUM_EQ(C_ORM_ERROR_UNKNOWN, orc, c_orm_err_enum_str);

    ASSERT_ENUM_EQ(C_ORM_OK, db2->vtable->finalize(hold_q), c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK, db2->vtable->disconnect(db2), c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK, db->vtable->disconnect(db), c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK, c_orm_fs_remove("BLB_LCK.DB", NULL),
                   c_orm_err_enum_str);
  }
  PASS();
}

/* ==========================================================================
 * 4. Decimal, ODBC Key, SQL DDL/sql_to_c, OpenAPI Gen & Copybook Branches
 * ========================================================================== */

/**
 * @brief LIFO `DEFER` cleanup removing temporary `8.3` OpenAPI codegen files.
 * @param udata Unused closure pointer.
 * @return GREATEST_ERR_SUCCESS on completion.
 */
NO_DISCARD static greatest_err_t cleanup_openapi_fk_files_cb(void *udata) {
  c_orm_error_t r1 = c_orm_fs_remove("FK_T.h", NULL);
  c_orm_error_t r2 = c_orm_fs_remove("FK_T.c", NULL);
  c_orm_error_t r3 = c_orm_fs_remove("FK_T_test.c", NULL);
  (void)udata;
  return (r1 == C_ORM_OK && r2 == C_ORM_OK && r3 == C_ORM_OK)
             ? GREATEST_ERR_SUCCESS
             : GREATEST_ERR_IO;
}

/**
 * @brief Frees a dynamically allocated array of `struct sql_table_t` tables.
 * @param tables Allocated table array (may be NULL).
 * @param n_tables Number of parsed tables.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t
free_parsed_ddl_tables(struct sql_table_t *tables, size_t n_tables) {
  size_t idx = 0U;
  c_orm_error_t rc = C_ORM_OK;
  if (tables == NULL) {
    return C_ORM_OK;
  }
  for (idx = 0U; idx < n_tables; idx++) {
    c_orm_error_t trc = sql_table_free(&tables[idx]);
    if (trc != C_ORM_OK && rc == C_ORM_OK) {
      rc = trc;
    }
  }
  {
    c_orm_error_t frc = c_orm_system_free(tables);
    if (frc != C_ORM_OK && rc == C_ORM_OK) {
      rc = frc;
    }
  }
  return rc;
}

/**
 * @brief Exercises remaining decimal exponent/negation branches, ODBC URL key
 * character-class boundaries, SQL DDL 7-letter non-PK/FK keyword and malformed
 * `GENERATED ALWAYS IDENTITY`, `sql_to_c` FK/type modifiers, OpenAPI trailing
 * FK column emission, and COBOL Copybook branches.
 * @return GREATEST test result.
 */
TEST test_decimal_odbc_sql_openapi_and_copybook_branches(void) {
  c_orm_decimal_t d_in;
  c_orm_decimal_t d_out;
  struct sql_table_t *tables = NULL;
  size_t n_tables = 0U;
  FILE *fp = NULL;
  c_orm_error_t orc = C_ORM_OK;

  /* 1. Decimal exponent non-digit (> '9' and < '0') & negating zero/pos/neg */
  ASSERT_ENUM_EQ(C_ORM_ERROR_DECIMAL_SYNTAX,
                 c_orm_decimal_from_str("12e3x", &d_in), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_ERROR_DECIMAL_SYNTAX,
                 c_orm_decimal_from_str("12e-", &d_in), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_ERROR_DECIMAL_SYNTAX,
                 c_orm_decimal_from_str("12e/", &d_in), c_orm_err_enum_str);

  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_decimal_from_str("0.00", &d_in),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_decimal_negate(&d_in, &d_out),
                 c_orm_err_enum_str);
  EXPECT_EQ_INT(0, (int)d_out.sign);

  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_decimal_from_str("42.5", &d_in),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_decimal_negate(&d_in, &d_out),
                 c_orm_err_enum_str);
  EXPECT_EQ_INT(1, (int)d_out.sign);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_decimal_negate(&d_out, &d_in),
                 c_orm_err_enum_str);
  EXPECT_EQ_INT(0, (int)d_in.sign);

  /* 2. ODBC connection-string query key character-class validation */
#ifdef C_ORM_ENABLE_ODBC
  {
    char conn_out[256];
    int l_to = 0;
    int ac = 0;
    orc = c_orm_odbc_build_conn_string(
        "odbc://u:p@localhost:5432/mydb?Key_1-a.Z9=ok", conn_out,
        sizeof(conn_out), &l_to, &ac);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

    ASSERT_ENUM_EQ(C_ORM_ERROR_VALIDATION,
                   c_orm_odbc_build_conn_string("odbc://localhost/db?bad@key=1",
                                                conn_out, sizeof(conn_out),
                                                NULL, NULL),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_VALIDATION,
                   c_orm_odbc_build_conn_string("odbc://localhost/db?bad~key=1",
                                                conn_out, sizeof(conn_out),
                                                NULL, NULL),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_VALIDATION,
                   c_orm_odbc_build_conn_string("odbc://localhost/db?bad/key=1",
                                                conn_out, sizeof(conn_out),
                                                NULL, NULL),
                   c_orm_err_enum_str);
  }
#endif

  /* 3. SQL DDL: 7-letter keyword column name ("DEFAULT") & GENERATED variants
   */
  tables = NULL;
  n_tables = 0U;
  orc = parse_sql_ddl("CREATE TABLE kw7 (DEFAULT INT, id INT);", &tables,
                      &n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, free_parsed_ddl_tables(tables, n_tables),
                 c_orm_err_enum_str);

  tables = NULL;
  n_tables = 0U;
  orc = parse_sql_ddl("CREATE TABLE g1 (id INT GENERATED ALWAYS IDENTITY);",
                      &tables, &n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  EXPECT_EQ_SIZE((size_t)0, n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, free_parsed_ddl_tables(tables, n_tables),
                 c_orm_err_enum_str);

  tables = NULL;
  n_tables = 0U;
  orc = parse_sql_ddl("CREATE TABLE g2 (id INT GENERATED AS IDENTITY);",
                      &tables, &n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  EXPECT_EQ_SIZE((size_t)0, n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, free_parsed_ddl_tables(tables, n_tables),
                 c_orm_err_enum_str);

  tables = NULL;
  n_tables = 0U;
  orc = parse_sql_ddl("CREATE TABLE g3 (id INT GENERATED ALWAYS AS BOGUS);",
                      &tables, &n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  EXPECT_EQ_SIZE((size_t)0, n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, free_parsed_ddl_tables(tables, n_tables),
                 c_orm_err_enum_str);

  /* 4. sql_to_c: FK with/without target col at non-last and last positions +
   * bare/parameterized DECIMAL/DECFLOAT/CHAR/GRAPHIC/BINARY */
  tables = NULL;
  n_tables = 0U;
  orc = parse_sql_ddl("CREATE TABLE s2c_mix ("
                      "fk_col1 INT REFERENCES parent_a(id), "
                      "fk_bare1 INT REFERENCES parent_b, "
                      "d_bare DECIMAL, "
                      "d_prec DECIMAL(10), "
                      "d_full DECIMAL(10, 2), "
                      "df_bare DECFLOAT, "
                      "df_len DECFLOAT(16), "
                      "c_bare CHAR, "
                      "c_len CHAR(4), "
                      "g_bare GRAPHIC, "
                      "b_bare BINARY, "
                      "fk_col_last INT REFERENCES parent_c(id)"
                      ");",
                      &tables, &n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_EQ_SIZE((size_t)1, n_tables);
  orc = c_orm_tmpfile(&fp);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, sql_to_c_source_emit(fp, &tables[0], "S2cMix.h"),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_fclose(fp), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, free_parsed_ddl_tables(tables, n_tables),
                 c_orm_err_enum_str);

  tables = NULL;
  n_tables = 0U;
  orc = parse_sql_ddl("CREATE TABLE s2c_bare_last ("
                      "id INT PRIMARY KEY, "
                      "fk_bare_last INT REFERENCES parent_d"
                      ");",
                      &tables, &n_tables);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_EQ_SIZE((size_t)1, n_tables);
  orc = c_orm_tmpfile(&fp);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, sql_to_c_source_emit(fp, &tables[0], "S2cBare.h"),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_fclose(fp), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, free_parsed_ddl_tables(tables, n_tables),
                 c_orm_err_enum_str);

  /* 5. OpenAPI orm_gen: FK field as the last field of a schema */
  {
    static char schema_name[] = "FkTailItem";
    char *schema_names[2];
    struct StructField fk_fields[2];
    struct StructFields fk_sf;
    struct OpenAPI_Spec spec;
    struct OpenApiClientConfig config;

    DEFER(cleanup_openapi_fk_files_cb, NULL);
    memset(&spec, 0, sizeof(spec));
    memset(&config, 0, sizeof(config));
    memset(fk_fields, 0, sizeof(fk_fields));
    memset(&fk_sf, 0, sizeof(fk_sf));

    ASSERT_ENUM_EQ(
        C_ORM_OK,
        C_ORM_STRCPY(fk_fields[0].name, sizeof(fk_fields[0].name), "id"),
        c_orm_err_enum_str);
    ASSERT_ENUM_EQ(
        C_ORM_OK,
        C_ORM_STRCPY(fk_fields[0].type, sizeof(fk_fields[0].type), "integer"),
        c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK,
                   C_ORM_STRCPY(fk_fields[0].description,
                                sizeof(fk_fields[0].description), "[PK]"),
                   c_orm_err_enum_str);

    ASSERT_ENUM_EQ(
        C_ORM_OK,
        C_ORM_STRCPY(fk_fields[1].name, sizeof(fk_fields[1].name), "org_id"),
        c_orm_err_enum_str);
    ASSERT_ENUM_EQ(
        C_ORM_OK,
        C_ORM_STRCPY(fk_fields[1].type, sizeof(fk_fields[1].type), "integer"),
        c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_OK,
                   C_ORM_STRCPY(fk_fields[1].description,
                                sizeof(fk_fields[1].description), "[FK=Org]"),
                   c_orm_err_enum_str);

    fk_sf.size = 2U;
    fk_sf.fields = fk_fields;
    schema_names[0] = schema_name;
    schema_names[1] = NULL;
    spec.n_defined_schemas = 1U;
    spec.defined_schema_names = schema_names;
    spec.defined_schemas = &fk_sf;
    config.filename_base = "FK_T";

    orc = openapi_orm_generate(&spec, &config);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  }

  /* 6. COBOL Copybook remaining branches */
#ifdef C_ORM_ENABLE_COPYBOOK
  {
    c_orm_cobol_record_t *rec = NULL;
    char *ddl_s = NULL;
    char *cpy_s = NULL;

    /* NULL argument short-circuit branches on parse_string */
    ASSERT_ENUM_EQ(C_ORM_ERROR_NULL_POINTER,
                   c_orm_copybook_parse_string(NULL, C_ORM_COBOL_FORMAT_FREE,
                                               NULL, 0U, &rec),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_NULL_POINTER,
                   c_orm_copybook_parse_string(
                       "01 R PIC X.", C_ORM_COBOL_FORMAT_FREE, NULL, 0U, NULL),
                   c_orm_err_enum_str);

    /* DCLGEN 49-level COMP-5 & non-COMP DISPLAY, DISPLAY-1, PIC >18 digits,
     * edited PIC A/A + CR/DB, FOR BIT DATA OCCURS, multi-value 88 THRU, and
     * >128-char 88 literal (split across two <=509-byte C89 literals) */
    {
      static const char cpy_part1[] =
          "EXEC SQL DECLARE T_EDGE TABLE ("
          "  RAW_ARR CHAR(4) FOR BIT DATA"
          ") END-EXEC.\n"
          "01 EDGE-REC.\n"
          "   05 VC-C5.\n"
          "      49 VC-C5-LEN PIC S9(4) USAGE COMP-5.\n"
          "      49 VC-C5-TXT PIC X(8).\n"
          "   05 VC-DISP.\n"
          "      49 VC-DISP-LEN PIC 9(4) USAGE DISPLAY.\n"
          "      49 VC-DISP-TXT PIC X(8).\n"
          "   05 BIG-INT PIC 9(20).\n"
          "   05 NAT-D1 PIC X(4) USAGE DISPLAY-1.\n";
      static const char cpy_part2[] =
          "   05 ED-ALPHA PIC A/A.\n"
          "   05 ED-CR PIC 99CR.\n"
          "   05 ED-DB PIC 99DB.\n"
          "   05 RAW-ARR PIC X(4) OCCURS 2 TIMES.\n"
          "   05 TXT-ARR PIC X(4) OCCURS 2 TIMES.\n"
          "   05 MULTI-88 PIC X(1).\n"
          "      88 M88-OK VALUE 'A' THRU 'C' 'Z'.\n"
          "   05 LONG-88 PIC X(4).\n"
          "      88 L88-VAL VALUE '"
          "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
          "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA"
          "'.\n";
      char cpy_edge[1024];
      FILE *h_fp = NULL;
      FILE *c_fp = NULL;

      ASSERT_ENUM_EQ(C_ORM_OK,
                     C_ORM_SPRINTF(cpy_edge, sizeof(cpy_edge), "%s%s",
                                   cpy_part1, cpy_part2),
                     c_orm_err_enum_str);
      orc = c_orm_copybook_parse_string(cpy_edge, C_ORM_COBOL_FORMAT_FREE, NULL,
                                        0U, &rec);
      ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
      ASSERT_NOT_NULL(rec);

      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_tmpfile(&h_fp), c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_copybook_emit_c_header(h_fp, rec),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_fclose(h_fp), c_orm_err_enum_str);

      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_tmpfile(&c_fp), c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK,
                     c_orm_copybook_emit_c_source(c_fp, rec, "Edge.h"),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_fclose(c_fp), c_orm_err_enum_str);

      ASSERT_ENUM_EQ(
          C_ORM_OK,
          c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2, &ddl_s),
          c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_system_free(ddl_s), c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_copybook_record_free(rec),
                     c_orm_err_enum_str);
      rec = NULL;
    }

    /* Invalid PIC trailing 'C', 'CX', 'DX' branches */
    ASSERT_ENUM_EQ(C_ORM_ERROR_COPYBOOK_SYNTAX,
                   c_orm_copybook_parse_string("01 R.\n 05 F PIC 99C.\n",
                                               C_ORM_COBOL_FORMAT_FREE, NULL,
                                               0U, &rec),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_COPYBOOK_SYNTAX,
                   c_orm_copybook_parse_string("01 R.\n 05 F PIC 99CX.\n",
                                               C_ORM_COBOL_FORMAT_FREE, NULL,
                                               0U, &rec),
                   c_orm_err_enum_str);
    ASSERT_ENUM_EQ(C_ORM_ERROR_COPYBOOK_SYNTAX,
                   c_orm_copybook_parse_string("01 R.\n 05 F PIC 99DX.\n",
                                               C_ORM_COBOL_FORMAT_FREE, NULL,
                                               0U, &rec),
                   c_orm_err_enum_str);

    /* Reverse meta -> copybook (>64-char table name) & SQL -> copybook (CHAR
     * FOR BIT DATA) */
    {
      static const c_orm_column_meta_t mcol = {"id",  C_ORM_TYPE_INT32,
                                               0U,    true,
                                               false, NULL,
                                               false, false,
                                               0U,    0U,
                                               0U,    0U};
      c_orm_table_meta_t lmeta;
      memset(&lmeta, 0, sizeof(lmeta));
      lmeta.name = "long_table_identifier_exceeding_sixty_four_bytes_for_cobol_"
                   "truncation_guard";
      lmeta.columns = &mcol;
      lmeta.num_columns = 1U;
      lmeta.struct_size = sizeof(int32_t);
      ASSERT_ENUM_EQ(C_ORM_OK,
                     c_orm_meta_to_copybook_emit(
                         &lmeta, C_ORM_COBOL_FORMAT_FREE, 1, &cpy_s),
                     c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_system_free(cpy_s), c_orm_err_enum_str);
      cpy_s = NULL;

      ASSERT_ENUM_EQ(
          C_ORM_OK,
          c_orm_sql_to_copybook_emit(
              "CREATE TABLE t_bit (b CHAR(8) FOR BIT DATA, c CHAR(8));",
              C_ORM_COBOL_FORMAT_FREE, 1, &cpy_s),
          c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_system_free(cpy_s), c_orm_err_enum_str);
      cpy_s = NULL;
    }

    /* Wire unpack space-filled PIC X(1) -> empty trimmed string into
     * C_ORM_TYPE_BOOL struct slot */
    {
      /**
       * @brief Fixture row holding a single non-nullable boolean wire slot.
       */
      typedef struct BoolWireSlot {
        /** @brief Decoded boolean byte flag. */
        unsigned char bflag;
      } BoolWireSlot_t;
      static const c_orm_column_meta_t bcol = {"bflag",
                                               C_ORM_TYPE_BOOL,
                                               offsetof(BoolWireSlot_t, bflag),
                                               false,
                                               false,
                                               NULL,
                                               false,
                                               false,
                                               0U,
                                               0U,
                                               0U,
                                               0U};
      c_orm_table_meta_t bmeta;
      BoolWireSlot_t bslot;
      unsigned char space_wire[1];

      space_wire[0] = (unsigned char)' ';
      memset(&bmeta, 0, sizeof(bmeta));
      bmeta.name = "bslot";
      bmeta.columns = &bcol;
      bmeta.num_columns = 1U;
      bmeta.struct_size = sizeof(BoolWireSlot_t);
      bslot.bflag = 1U;

      ASSERT_ENUM_EQ(
          C_ORM_OK,
          c_orm_copybook_parse_string("01 B-REC.\n 05 BFLAG PIC X(1).\n",
                                      C_ORM_COBOL_FORMAT_FREE, NULL, 0U, &rec),
          c_orm_err_enum_str);
      ASSERT_ENUM_EQ(C_ORM_OK,
                     c_orm_copybook_unpack_struct(rec, &bmeta, space_wire, 1U,
                                                  C_ORM_CP_ASCII, 1, &bslot),
                     c_orm_err_enum_str);
      EXPECT_EQ_INT(0, (int)bslot.bflag);
      ASSERT_ENUM_EQ(C_ORM_OK, c_orm_copybook_record_free(rec),
                     c_orm_err_enum_str);
    }
  }
#endif

  PASS();
}

/**
 * @brief GCC short-circuit and OOM branch coverage suite runner.
 */
SUITE(gcc_branch_coverage_suite) {
  RUN_TEST(test_json_oom_sweeps_and_oauth2_tab_scopes);
  RUN_TEST(test_api_escape_soft_delete_bool_and_hydrate_cap);
  RUN_TEST(test_posix_mutex_compat_memory_and_sqlite_blob_abort);
  RUN_TEST(test_decimal_odbc_sql_openapi_and_copybook_branches);
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
