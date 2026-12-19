/**
 * @file test_standalone_fixtures.c
 * @defgroup test_standalone_fixtures Standalone Fixtures Test Runner
 * @brief Test runner for standalone database fixtures.
 */

/* clang-format off */
#if defined(_MSC_VER) && defined(_DEBUG)
#include <crtdbg.h>
#endif
#define GREATEST_IMPLEMENTATION
#include "greatest.h"
#include "c_orm_meta.h"
#include "test_c_to_sql.h"
#include "test_sql.h"
#include "test_sql_to_c.h"
/* clang-format on */

/**
 * @brief Main entry point for standalone database fixture tests.
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return 0 on test success.
 */
int main(int argc, char **argv) {
#if defined(_MSC_VER) && defined(_DEBUG)
  _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
  _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
  _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
  _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
#endif
  GREATEST_MAIN_BEGIN();
  RUN_SUITE(test_c_to_sql_suite);
  RUN_SUITE(sql_suite);
  RUN_SUITE(sql_to_c_suite);
  GREATEST_MAIN_END();
}
