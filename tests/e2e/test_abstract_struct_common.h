/**
 * @file test_abstract_struct_common.h
 * @brief Shared headers and test prototypes for abstract_struct test suites.
 */

#ifndef C_ORM_TEST_ABSTRACT_STRUCT_COMMON_H
#define C_ORM_TEST_ABSTRACT_STRUCT_COMMON_H

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "abstract_struct.h"
#include "c_orm_odbc.h"
#include "c_orm_odbc_abi.h"
#include "c_orm_sql.h"
#include "c_orm_sqlite.h"
#include "cdd_c_orm_meta.h"
#include "c_cdd/json_dom.h"
#include <errno.h>
#define GREATEST_USE_LONGJMP 0
#include <greatest.h>
#include "test_assert_zero_branch.h"
#include <time.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/** @brief Comprehensive OOM coverage tests for abstract struct. */
enum greatest_test_res test_abstract_struct_oom_coverage(void);

/** @brief Covers DECIMAL variants and ODBC/Db2 schema inspection in
 * `src/abstract_struct.c`. */
enum greatest_test_res test_abstract_decimal_odbc_db2_coverage(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_ABSTRACT_STRUCT_COMMON_H */
