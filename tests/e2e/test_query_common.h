/**
 * @file test_query_common.h
 * @brief Shared fixture structures, OOM allocator state, and test prototypes
 * for fluent query coverage tests.
 */

#ifndef C_ORM_TEST_QUERY_COMMON_H
#define C_ORM_TEST_QUERY_COMMON_H

/* clang-format off */
#include "c_orm_api.h"
#include "c_orm_ast.h"
#include "c_orm_decimal.h"
#include "c_orm_safe_crt.h"
#include "c_orm_sqlite.h"
#include "c_orm_string_builder.h"
#define GREATEST_USE_LONGJMP 0
#include <greatest.h>
#include "test_assert_zero_branch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Generic dynamic array representation for test result containers.
 */
struct Generic_Array {
  void *data;      /**< Pointer to elements buffer. */
  size_t length;   /**< Current number of elements. */
  size_t capacity; /**< Total capacity. */
};

/**
 * @brief Dummy record structure for mapping and selection tests.
 */
struct DummyRecord {
  int32_t id;   /**< Record identifier. */
  char *val;    /**< Record string value. */
  double score; /**< Record score value. */
};

/** @brief Shared internal state `test_qcov_oom_countdown`. */
extern int test_qcov_oom_countdown;

/** @brief Shared internal state `test_qcov_oom_active`. */
extern int test_qcov_oom_active;

/** @brief Bitmask controlling which q_mock_free calls return error. */
extern unsigned int test_qcov_q_free_fail_mask;

/** @brief Invocation counter for q_mock_free when q_free_fail_mask is non-zero.
 */
extern unsigned int test_qcov_q_free_call_idx;

/**
 * @brief Mock malloc hook tracking countdown for OOM simulation.
 * @param size Allocation size in bytes.
 * @param out_ptr Output pointer receiving allocated pointer or NULL on OOM.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated OOM.
 */
c_orm_error_t test_qcov_q_mock_malloc(size_t size, void **out_ptr);

/**
 * @brief Mock realloc hook tracking countdown for OOM simulation.
 * @param ptr Pointer to previously allocated buffer.
 * @param size New allocation size in bytes.
 * @param out_ptr Output pointer receiving reallocated pointer or NULL on OOM.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated OOM.
 */
c_orm_error_t test_qcov_q_mock_realloc(void *ptr, size_t size, void **out_ptr);

/**
 * @brief Tests exhaustive OOM conditions across all fluent query methods.
 * @return GREATEST test result.
 */
enum greatest_test_res test_qcov_fluent_exhaustive_oom(void);

/**
 * @brief Exhaustive OOM tests for SQL query creation and execution paths.
 * @return GREATEST test result.
 */
enum greatest_test_res test_qcov_query_sql_exhaustive_oom(void);

/**
 * @brief Tests error state propagation across chained fluent builder
 * invocations.
 * @return GREATEST test result.
 */
enum greatest_test_res test_fluent_error_state_branches(void);

/**
 * @brief Comprehensive branch coverage for SQL clause generation logic.
 * @return GREATEST test result.
 */
enum greatest_test_res test_query_sql_all_branches(void);

/**
 * @brief Tests all append error branches and mock get failure in
 * c_orm_query_to_sql.
 * @return GREATEST test result.
 */
enum greatest_test_res test_query_sql_append_oom_branches(void);

/**
 * @brief Tests DML fluent nodes, Db2/ODBC SQL dialects, decimal parameter
 * binding, lock clauses, AST cloning, and free error percolation.
 * @return GREATEST test result.
 */
enum greatest_test_res test_fluent_dml_lock_decimal_and_sql_db2(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_QUERY_COMMON_H */
