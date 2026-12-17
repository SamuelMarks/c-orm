/**
 * @file test_migrations_common.h
 * @brief Shared headers, mock OOM state, and test prototypes for migration
 * runner test suites.
 */

#ifndef C_ORM_TEST_MIGRATIONS_COMMON_H
#define C_ORM_TEST_MIGRATIONS_COMMON_H

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_api.h"
#include "c_orm_fs.h"
#include "c_orm_migrations.h"
#include "c_orm_odbc.h"
#include "c_orm_odbc_abi.h"
#include "c_orm_sqlite.h"
#include "c_orm_sql_to_c.h"
#define GREATEST_USE_LONGJMP 0
#include <greatest.h>
#include "test_assert_zero_branch.h"
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32) && !defined(_MSC_VER) && !defined(__EMSCRIPTEN__) && !defined(__CYGWIN__)
#include <unistd.h>
#endif
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/** @brief Counter decremented before triggering OOM failure. */
extern int test_mig_oom_countdown;

/** @brief Flag activating mock out-of-memory errors. */
extern int test_mig_oom_active;

/** @brief Shared internal state `test_mig_fail_free_active`. */
extern int test_mig_fail_free_active;

/** @brief Flag simulating query finalize failure. */
extern int test_mig_fail_finalize;

/** @brief Saved original prepare function pointer. */
extern c_orm_error_t (*test_mig_orig_prep)(c_orm_db_t *, const char *,
                                           c_orm_query_t **);

/** @brief Saved original step function pointer. */
extern c_orm_error_t (*test_mig_orig_step)(c_orm_query_t *, int *);

/** @brief Saved original finalize function pointer. */
extern c_orm_error_t (*test_mig_orig_finalize)(c_orm_query_t *);

/** @brief Injects INSERT/DELETE finalize errors (1=step ok+fin err, 2=both
 * err). */
extern int test_mig_g_fail_ins_del_fin;

/**
 * @brief Custom prepare callback injecting SQL failure simulations.
 * @param db_v Database handle.
 * @param sql SQL statement string.
 * @param out_query Pointer to receive query handle.
 * @return C_ORM_OK or error enum.
 */
c_orm_error_t test_mig_my_mig_prep(c_orm_db_t *db_v, const char *sql,
                                   c_orm_query_t **out_query);

/**
 * @brief Custom step callback injecting step failure simulations.
 * @param query Query handle.
 * @param out_has_row Pointer to receive row availability indicator.
 * @return C_ORM_OK or error enum.
 */
c_orm_error_t test_mig_my_mig_step(c_orm_query_t *query, int *out_has_row);

/**
 * @brief Custom finalize callback injecting finalize failures.
 * @param query Query handle.
 * @return C_ORM_OK or error enum.
 */
c_orm_error_t test_mig_my_mig_finalize(c_orm_query_t *query);

/** @brief Exhaustive Db2, ODBC, load_dir, and free-error tests for
 * `src/c_orm_migrations.c`. */
enum greatest_test_res test_migrations_db2_odbc_and_dir_exhaustive(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_MIGRATIONS_COMMON_H */
