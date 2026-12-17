/**
 * @file test_copybook_common.h
 * @brief Shared COBOL Copybook wire test fixtures, OOM hooks, and suite
 * prototypes.
 */

#ifndef C_ORM_TEST_COPYBOOK_COMMON_H
#define C_ORM_TEST_COPYBOOK_COMMON_H

/* clang-format off */
#include "abstract_struct.h"
#include "c_orm_api.h"
#include "c_orm_codegen.h"
#include "c_orm_copybook.h"
#include "c_orm_decimal.h"
#include "c_orm_ebcdic.h"
#include "c_orm_fs.h"
#include "c_orm_inline_macros.h"
#include "c_orm_safe_crt.h"
#include "c_orm_sql.h"
#include "c_orm_sqlite.h"
#include "c_orm_string_builder.h"
#include "c_orm_struct.h"
#define GREATEST_USE_LONGJMP 0
#include "greatest.h"
#include "test_assert_zero_branch.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief External CLI runner entry point compiled in `test_cli.c`.
 * @param argc Argument count.
 * @param argv Argument vector.
 * @return C_ORM_OK on success, or error code.
 */
extern c_orm_error_t c_orm_cli_run(int argc, char **argv);

/**
 * @brief Financial mainframe account record C89 struct for wire pack/unpack
 * tests.
 */
typedef struct TestAcctWire {
  /** @brief `ACCT-ID PIC S9(9) COMP` (4 bytes BE). */
  int32_t acct_id;
  /** @brief `ACCT-NAME PIC X(10)` (10 bytes EBCDIC). */
  char acct_name[11];
  /** @brief `ACCT-BAL PIC S9(7)V99 COMP-3` (5 bytes BCD). */
  c_orm_decimal_t acct_bal;
  /** @brief `ACCT-LIMIT PIC S9(7)V99 SIGN LEADING SEPARATE` (10 bytes Zoned).
   */
  c_orm_decimal_t acct_limit;
  /** @brief `ACCT-STATUS PIC X(1)` (`'A'`, `'F'`, `'C'`). */
  char acct_status[2];
  /** @brief `ACCT-MONTH PIC 99` (`01` THRU `12`). */
  int32_t acct_month;
} TestAcctWire;

/**
 * @brief Complex wire struct covering DCLGEN `49`-level `VARCHAR`/`VARGRAPHIC`,
 * `COMP-1`, `COMP-2`, `COMP-5`, `GRAPHIC`, `FOR BIT DATA`, `BLANK WHEN ZERO`,
 * and `OCCURS DEPENDING ON`.
 */
typedef struct TestComplexWire {
  /** @brief `CUST-SEQ PIC S9(18) COMP-5`. */
  c_orm_int64_t cust_seq;
  /** @brief `CUST-RATE USAGE COMP-1`. */
  float cust_rate;
  /** @brief `CUST-SCORE USAGE COMP-2`. */
  double cust_score;
  /** @brief `CUST-NOTE` (`49` `VARCHAR(20)`). */
  char *cust_note;
  /** @brief `CUST-GNOTE` (`49` `VARGRAPHIC(8)`). */
  char *cust_gnote;
  /** @brief `CUST-KANJI PIC G(4) USAGE DISPLAY-1`. */
  char *cust_kanji;
  /** @brief `CUST-RAW PIC X(4)` (`FOR BIT DATA`). */
  unsigned char cust_raw[4];
  /** @brief `CUST-BWZ PIC 9(5) BLANK WHEN ZERO`. */
  c_orm_decimal_t cust_bwz;
  /** @brief `ITEM-CNT PIC S9(4) COMP`. */
  int32_t item_cnt;
  /** @brief `ITEM-AMT PIC S9(5)V99 COMP-3 OCCURS 1 TO 5 DEPENDING ON ITEM-CNT`.
   */
  c_orm_cobol_odo_array_t item_amt;
} TestComplexWire;

#ifdef C_ORM_CLI_EXECUTABLE
#define CPY_CLI_BIN C_ORM_CLI_EXECUTABLE
#elif defined(_WIN32)
#define CPY_CLI_BIN "c-orm-cli.exe"
#else
#define CPY_CLI_BIN "./bin/c-orm-cli"
#endif

/** @brief Shared internal state `test_cpy_g_cpy_oom_countdown`. */
extern int test_cpy_g_cpy_oom_countdown;

/**
 * @brief Deterministic OOM-injecting `malloc` callback for Copybook tests.
 * @param size Allocation size in bytes.
 * @param out_ptr Output pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_cpy_cpy_oom_malloc(size_t size, void **out_ptr);

/**
 * @brief Deterministic OOM-injecting `realloc` callback for Copybook tests.
 * @param ptr Existing allocation or NULL.
 * @param size Requested new size in bytes.
 * @param out_ptr Output pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_cpy_cpy_oom_realloc(void *ptr, size_t size, void **out_ptr);

/**
 * @brief Matching `free` callback for Copybook OOM tests.
 * @param ptr Pointer to release.
 * @return C_ORM_OK.
 */
c_orm_error_t test_cpy_cpy_oom_free(void *ptr);

/**
 * @brief Writes a UTF-8 string to `path` for CLI and file-based parser tests.
 * @param path Destination file path.
 * @param text File contents to write.
 * @return C_ORM_OK on success, or C_ORM_ERROR_IO on failure.
 */
c_orm_error_t test_cpy_cpy_test_write_file(const char *path, const char *text);

/**
 * @brief Concatenates an array of C90-safe short line strings into `out_buf`
 * (avoiding >509-byte string literals under strict ISO C90 `-pedantic`).
 * @param lines Array of null-terminated line strings.
 * @param count Number of lines in `lines`.
 * @param out_buf Destination buffer.
 * @param out_cap Capacity of `out_buf` in bytes.
 * @return C_ORM_OK on success, or C_ORM_ERROR_OVERFLOW if `out_buf` is full.
 */
c_orm_error_t test_cpy_cpy_join_lines(const char *const *lines, size_t count,
                                      char *out_buf, size_t out_cap);

/**
 * @brief Exhaustively exercises `c_orm_copybook_wire.c` across nullable/heap
 * column types, cross-type coercions, `FILLER`, `REDEFINES`, `66`, `OCCURS`/
 * `ODO` arrays, `COMP-1`/`COMP-2`/`GRAPHIC`/`VARGRAPHIC` endianness, abstract
 * structs, level-`88` evaluation, Safe CRT errors, and OOM sweeps.
 */
enum greatest_test_res test_copybook_wire_exhaustive_and_oom(void);

/**
 * @brief Exhaustively exercises `c_orm_copybook_codegen.c` across C89 header/
 * source emission, all 5 SQL DDL dialects, `meta_to_copybook_emit` &
 * `sql_to_copybook_emit` (fixed/free, DCLGEN/plain), Safe CRT & OOM sweeps,
 * and subprocess `c-orm-cli` invocations.
 */
enum greatest_test_res test_copybook_codegen_and_cli_exhaustive(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_COPYBOOK_COMMON_H */
