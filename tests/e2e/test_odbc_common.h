/**
 * @file test_odbc_common.h
 * @brief Shared mock ODBC ABI state, OOM allocator hooks, and test prototypes
 * for ODBC driver tests.
 */

#ifndef C_ORM_TEST_ODBC_COMMON_H
#define C_ORM_TEST_ODBC_COMMON_H

/* clang-format off */
#if !defined(_WIN32) && !defined(_XOPEN_SOURCE)
#define _XOPEN_SOURCE 600
#endif
#if !defined(_WIN32) && !defined(_DEFAULT_SOURCE)
#define _DEFAULT_SOURCE 1
#endif
#include "c_orm_api.h"
#include "c_orm_decimal.h"
#include "c_orm_ebcdic.h"
#include "c_orm_odbc.h"
#include "c_orm_fs.h"
#include "c_orm_odbc_abi.h"
#include "c_orm_safe_crt.h"
#include "c_orm_sqlite.h"
#define GREATEST_USE_LONGJMP 0
#include "greatest.h"
#include "test_assert_zero_branch.h"
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32) && !defined(_WIN64)
#include <unistd.h>
#endif
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#if defined(_WIN32) || defined(_WIN64)
/**
 * @brief Win32 Sleep forward declaration (zero `<windows.h>`).
 * @param dwMilliseconds Duration in milliseconds.
 */
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
#endif

/**
 * @brief Scripted state for the deterministic in-memory mock ODBC 3.52 driver.
 */
typedef struct mock_odbc_state {
  /** @brief Captured connection string from SQLDriverConnect(W)/SQLConnect. */
  char last_conn_str[1024];
  /** @brief Captured prepared SQL text. */
  char last_sql[1024];
  /** @brief Number of SQLExecute calls. */
  int exec_count;
  /** @brief Number of SQLEndTran COMMIT calls. */
  int commit_count;
  /** @brief Number of SQLEndTran ROLLBACK calls. */
  int rollback_count;
  /** @brief Last autocommit attribute set (1 or 0). */
  unsigned long autocommit_mode;
  /** @brief Last isolation bitmask set. */
  unsigned long isolation_mask;
  /** @brief Last login timeout set. */
  unsigned long login_timeout;
  /** @brief Last batch PARAMSET_SIZE set. */
  size_t batch_paramset_size;
  /** @brief Reject SQL_C_NUMERIC bind/getdata to test ODBC 2.x fallback. */
  int reject_c_numeric;
  /** @brief Force failure on specific API name (or empty). */
  const char *fail_on_op;
  /** @brief SQLSTATE to emit on next SQLGetDiagRec(W). */
  char diag_sqlstate[6];
  /** @brief Native error code to emit on next SQLGetDiagRec(W). */
  c_orm_sqlinteger_t diag_native;
  /** @brief Primary diagnostic message. */
  const char *diag_msg1;
  /** @brief Optional second diagnostic message for multi-record trace test. */
  const char *diag_msg2;
  /** @brief Result mode: 0=DML(0 cols), 1=standard rowset, 2=large LOBs,
   * 3=tables catalog, 4=identity. */
  int result_mode;
  /** @brief Total rows to return in SQLFetch. */
  int total_rows;
  /** @brief Current 1-based fetched row index. */
  int cur_row;
  /** @brief Streaming byte offset inside column for multi-chunk SQLGetData. */
  size_t stream_offset[8];
  /** @brief Captured bound parameter count. */
  int bound_param_max;
  /** @brief Captured bound C type per 1-based param. */
  c_orm_sqlsmallint_t bound_c_type[16];
  /** @brief Captured bound SQL type per 1-based param. */
  c_orm_sqlsmallint_t bound_sql_type[16];
  /** @brief Captured bound value pointer per 1-based param. */
  c_orm_sqlpointer_t bound_val_ptr[16];
  /** @brief Captured bound indicator pointer per 1-based param. */
  c_orm_sqllen_t *bound_ind_ptr[16];
  /** @brief Custom SQL column type for single-col mode 6. */
  c_orm_sqlsmallint_t custom_col_type;
  /** @brief Custom string payload for single-col mode 6. */
  const char *custom_str;
  /** @brief Fail after N SQLGetData calls when > 0. */
  int getdata_fail_after;
  /** @brief Emit 0 length on DescribeColW / GetDiagRecW to test NUL scan. */
  int zero_wide_len;
  /** @brief Emit >2048 bytes of multi-record diagnostics. */
  int flood_diag_recs;
  /** @brief Leave batch processed == 0 so row_count fallback is used. */
  int batch_zero_proc;
  /** @brief Sleep 2ms in SQLExecute to trigger slow_query_threshold_ms. */
  int sleep_exec;
  /** @brief Return SQL_NO_DATA on Nth SQLGetData call when > 0. */
  int getdata_nodata_after;
  /** @brief Inject unpaired UTF-16 surrogate in wide callbacks (1..4). */
  int bad_wide_mode;
} mock_odbc_state_t;

/** @brief Shared internal state `test_odbc_g_mock`. */
extern mock_odbc_state_t test_odbc_g_mock;

/** @brief Shared internal state `test_odbc_g_dummy_dbc`. */
extern int test_odbc_g_dummy_dbc;

/** @brief Shared internal state `test_odbc_g_large_clob`. */
extern char test_odbc_g_large_clob[70000];

/** @brief Shared internal state `test_odbc_g_large_blob`. */
extern unsigned char test_odbc_g_large_blob[68000];

/** @brief Shared internal state `test_odbc_g_oom_countdown`. */
extern int test_odbc_g_oom_countdown;

/**
 * @brief Resets `g_mock` and deterministic large CLOB/BLOB test payloads.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_reset_mock_state(void);

/**
 * @brief Mock SQLAllocHandle.
 * @param HandleType Handle type identifier.
 * @param InputHandle Parent handle.
 * @param OutputHandlePtr Output handle pointer.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_AllocHandle(
    c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t InputHandle,
    c_orm_sqlhandle_t *OutputHandlePtr);

/**
 * @brief Mock SQLSetStmtAttr.
 * @param StatementHandle Statement handle.
 * @param Attribute Attribute code.
 * @param ValuePtr Value pointer.
 * @param StringLength Value byte length.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_SetStmtAttr(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlinteger_t Attribute,
    c_orm_sqlpointer_t ValuePtr, c_orm_sqlinteger_t StringLength);

/**
 * @brief Mock SQLDescribeCol (ANSI).
 * @param StatementHandle Statement handle.
 * @param ColumnNumber 1-based column index.
 * @param ColumnName Output column name buffer.
 * @param BufferLength Name buffer capacity.
 * @param NameLengthPtr Output name length.
 * @param DataTypePtr Output SQL data type.
 * @param ColumnSizePtr Output column precision.
 * @param DecimalDigitsPtr Output scale.
 * @param NullablePtr Output nullability.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_DescribeCol(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlusmallint_t ColumnNumber,
    c_orm_sqlchar_t *ColumnName, c_orm_sqlsmallint_t BufferLength,
    c_orm_sqlsmallint_t *NameLengthPtr, c_orm_sqlsmallint_t *DataTypePtr,
    c_orm_sqlulen_t *ColumnSizePtr, c_orm_sqlsmallint_t *DecimalDigitsPtr,
    c_orm_sqlsmallint_t *NullablePtr);

/**
 * @brief Mock SQLDescribeColW (UTF-16).
 * @param StatementHandle Statement handle.
 * @param ColumnNumber 1-based column index.
 * @param ColumnName Output wide column name buffer.
 * @param BufferLength Capacity in code units.
 * @param NameLengthPtr Output name code unit length.
 * @param DataTypePtr Output SQL data type.
 * @param ColumnSizePtr Output column precision.
 * @param DecimalDigitsPtr Output scale.
 * @param NullablePtr Output nullability.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_DescribeColW(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlusmallint_t ColumnNumber,
    c_orm_sqlwchar_t *ColumnName, c_orm_sqlsmallint_t BufferLength,
    c_orm_sqlsmallint_t *NameLengthPtr, c_orm_sqlsmallint_t *DataTypePtr,
    c_orm_sqlulen_t *ColumnSizePtr, c_orm_sqlsmallint_t *DecimalDigitsPtr,
    c_orm_sqlsmallint_t *NullablePtr);

/**
 * @brief Mock SQLColumns.
 * @param StatementHandle Statement handle.
 * @param CatalogName Catalog pattern.
 * @param NameLength1 Catalog length.
 * @param SchemaName Schema pattern.
 * @param NameLength2 Schema length.
 * @param TableName Table pattern.
 * @param NameLength3 Table length.
 * @param ColumnName Column pattern.
 * @param NameLength4 Column length.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_Columns(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlchar_t *CatalogName,
    c_orm_sqlsmallint_t NameLength1, c_orm_sqlchar_t *SchemaName,
    c_orm_sqlsmallint_t NameLength2, c_orm_sqlchar_t *TableName,
    c_orm_sqlsmallint_t NameLength3, c_orm_sqlchar_t *ColumnName,
    c_orm_sqlsmallint_t NameLength4);

/**
 * @brief Mock SQLTables.
 * @param StatementHandle Statement handle.
 * @param CatalogName Catalog pattern.
 * @param NameLength1 Catalog length.
 * @param SchemaName Schema pattern.
 * @param NameLength2 Schema length.
 * @param TableName Table pattern.
 * @param NameLength3 Table length.
 * @param TableType Type filter.
 * @param NameLength4 Type length.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_Tables(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlchar_t *CatalogName,
    c_orm_sqlsmallint_t NameLength1, c_orm_sqlchar_t *SchemaName,
    c_orm_sqlsmallint_t NameLength2, c_orm_sqlchar_t *TableName,
    c_orm_sqlsmallint_t NameLength3, c_orm_sqlchar_t *TableType,
    c_orm_sqlsmallint_t NameLength4);

/**
 * @brief Populates a complete mock `c_orm_odbc_api_t` dispatch table.
 * @param out_api Output dispatch table.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_build_mock_odbc_api(c_orm_odbc_api_t *out_api);

/**
 * @brief Fault-injecting malloc wrapper for OOM path verification.
 * @param size Requested allocation size.
 * @param out_ptr Output allocated pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_odbc_oom_malloc(size_t size, void **out_ptr);

/**
 * @brief Fault-injecting realloc wrapper for OOM path verification.
 * @param ptr Existing allocation pointer.
 * @param size New requested size.
 * @param out_ptr Output reallocated pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_odbc_oom_realloc(void *ptr, size_t size, void **out_ptr);

/**
 * @brief Matching free wrapper for OOM tests.
 * @param ptr Block to free.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_oom_free(void *ptr);

/**
 * @brief Sets an environment variable portably without `<windows.h>`.
 * @param key Variable name.
 * @param val Variable value (or `""` to clear).
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_set_test_env(const char *key, const char *val);

/**
 * @brief Succeeding slow-query log callback used to test slow-query logging.
 * @param msg Formatted slow-query log message.
 * @param user_data Optional caller context pointer.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_odbc_ok_slow_log_cb(const char *msg, void *user_data);

/**
 * @brief Failing slow-query log callback to test error percolation in step().
 * @param msg Log message.
 * @param user_data Unused.
 * @return C_ORM_ERROR_IO.
 */
c_orm_error_t test_odbc_failing_slow_log_cb(const char *msg, void *user_data);

/** @brief Exhaustive edge-case, error-injection, catalog, and OOM tests for
 * `src/c_orm_odbc.c`. */
enum greatest_test_res test_odbc_exhaustive_branches_and_oom(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_ODBC_COMMON_H */
