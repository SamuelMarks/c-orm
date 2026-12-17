/**
 * @file c_orm_odbc_internal.h
 * @brief Internal Generic ODBC / IBM Db2 CLI connection, statement, parameter,
 * and cell structures.
 */

#ifndef C_ORM_ODBC_INTERNAL_H
#define C_ORM_ODBC_INTERNAL_H

/* clang-format off */
#include "c_orm_odbc.h"
#include "c_orm_api.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/** @brief Magic tag identifying an ODBC/Db2 driver_data payload. */
#define C_ORM_ODBC_CONN_MAGIC 0x4F444243UL

/** @brief Unfetched cell state. */
#define ODBC_CELL_UNFETCHED 0
/** @brief SQL NULL cell state. */
#define ODBC_CELL_NULL 1
/** @brief Materialized UTF-8 / binary buffer cell state. */
#define ODBC_CELL_BYTES 2

/**
 * @brief Per-connection state shared by Generic ODBC and IBM Db2 CLI drivers.
 */
typedef struct c_orm_odbc_conn {
  /** @brief Integrity tag (`C_ORM_ODBC_CONN_MAGIC`). */
  unsigned long magic;
  /** @brief Active ODBC / Db2 CLI function pointer table. */
  const c_orm_odbc_api_t *api;
  /** @brief Allocated ODBC environment handle. */
  c_orm_sqlhenv_t henv;
  /** @brief Allocated ODBC connection handle. */
  c_orm_sqlhdbc_t hdbc;
  /** @brief Non-zero when wide (`*W`) APIs are preferred. */
  int prefer_wide;
  /** @brief Base autocommit setting configured at connect time (1 or 0). */
  int base_autocommit;
  /** @brief Non-zero while inside an explicit `c_orm_odbc_begin_transaction`.
   */
  int in_tx;
  /** @brief Non-zero once `SQLDriverConnect(W)` / `SQLConnect` has succeeded.
   */
  int connected;
  /** @brief 5-char ANSI SQLSTATE from most recent diagnostic. */
  char last_sqlstate[6];
  /** @brief Vendor native error code (e.g. Db2 SQLCODE) from last diag. */
  c_orm_sqlinteger_t last_native_error;
  /** @brief Primary human-readable diagnostic summary. */
  char last_error[512];
  /** @brief Multi-record diagnostic trace buffer. */
  char last_trace[1024];
} c_orm_odbc_conn_t;

/**
 * @brief Retained parameter slot bound to an `SQLHSTMT`.
 *
 * ODBC `SQLBindParameter` stores application buffer addresses and reads them at
 * `SQLExecute` time, so all bound values and `StrLen_or_Ind` indicators must
 * outlive the `bind_*` call.
 */
typedef struct c_orm_odbc_param_slot {
  /** @brief Retained 32-bit signed integer value. */
  int32_t i32_val;
  /** @brief Retained 64-bit signed integer value. */
  c_orm_int64_t i64_val;
  /** @brief Retained IEEE-754 double value. */
  double dbl_val;
  /** @brief Retained ODBC binary numeric struct. */
  c_orm_sql_numeric_struct_t num_val;
  /** @brief Retained canonical decimal ASCII buffer for fallback binding. */
  char dec_str[48];
  /** @brief Heap-allocated copy for string, wide string, or binary blob. */
  void *heap_buf;
  /** @brief Retained ODBC length or `C_ORM_SQL_NULL_DATA` indicator. */
  c_orm_sqllen_t ind;
} c_orm_odbc_param_slot_t;

/**
 * @brief Cached descriptor and current-row value buffer for one result column.
 */
typedef struct c_orm_odbc_col_slot {
  /** @brief Null-terminated UTF-8 column name. */
  char name[128];
  /** @brief Reported SQL data type (`C_ORM_SQL_*`). */
  c_orm_sqlsmallint_t sql_type;
  /** @brief Reported column precision/size. */
  c_orm_sqlulen_t col_size;
  /** @brief Reported fractional scale. */
  c_orm_sqlsmallint_t decimal_digits;
  /** @brief Reported nullability indicator. */
  c_orm_sqlsmallint_t nullable;
  /** @brief Current row state (`ODBC_CELL_*`). */
  int fetched_kind;
  /** @brief Non-zero if `dec_val` holds a decoded `c_orm_decimal_t`. */
  int has_dec;
  /** @brief Non-zero if active value is stored in `heap_buf`. */
  int used_heap;
  /** @brief Decoded exact decimal value when fetched via `SQL_C_NUMERIC`. */
  c_orm_decimal_t dec_val;
  /** @brief Inline zero-malloc buffer for short strings/numbers/blobs. */
  unsigned char inline_buf[128];
  /** @brief Dynamic buffer for >127-byte CLOB/BLOB/VARGRAPHIC payloads. */
  unsigned char *heap_buf;
  /** @brief Allocated capacity of `heap_buf` in bytes. */
  size_t heap_cap;
  /** @brief Active payload byte length (excluding trailing NUL on strings). */
  size_t byte_len;
} c_orm_odbc_col_slot_t;

/**
 * @brief Prepared statement state implementing `struct c_orm_driver_stmt`.
 */
typedef struct c_orm_odbc_stmt {
  /** @brief Parent c-orm database connection. */
  c_orm_db_t *db;
  /** @brief Parent ODBC connection state. */
  c_orm_odbc_conn_t *conn;
  /** @brief Underlying `SQLHSTMT` handle. */
  c_orm_sqlhstmt_t hstmt;
  /** @brief Heap-allocated SQL text retained for telemetry/diagnostics. */
  char *sql_text;
  /** @brief Dynamic pointer array of stable retained parameter buffers. */
  c_orm_odbc_param_slot_t **params;
  /** @brief Allocated element capacity of `params`. */
  size_t param_cap;
  /** @brief Cached result column slots for the current execution. */
  c_orm_odbc_col_slot_t *cols;
  /** @brief Number of result columns (`0` for non-SELECT DML). */
  int num_cols;
  /** @brief Allocated element capacity of `cols`. */
  int col_cap;
  /** @brief Non-zero once `SQLExecute` has run since prepare/reset. */
  int executed;
  /** @brief Non-zero when cursor is positioned on a valid fetched row. */
  int has_active_row;
} c_orm_odbc_stmt_t;

/** @brief Static Generic ODBC virtual method table. */
extern const c_orm_driver_vtable_t c_orm_odbc_g_odbc_vtable;

/**
 * @brief Case-insensitive ASCII prefix comparison.
 * @param str Input string.
 * @param pfx ASCII prefix.
 * @param n Number of characters to compare.
 * @return 1 if equal, 0 otherwise.
 */
int c_orm_odbc_odbc_cmp_istarts_with(const char *str, const char *pfx,
                                     size_t n);

/**
 * @brief Base-10 integer parse predicate wrapping `c_orm_strtoint64`.
 * @param s Input string.
 * @param endp Output pointer to first unconsumed character.
 * @param out_val Output 64-bit integer.
 * @return 1 if at least one base-10 digit was parsed, 0 otherwise.
 */
int c_orm_odbc_odbc_calc_parse_int64(const char *s, const char **endp,
                                     int64_t *out_val);

/**
 * @brief Decimal/scientific string to truncated int64 parse predicate.
 * @param s Input string containing `.`, `e`, or `E`.
 * @param out_val Output 64-bit integer.
 * @return 1 if valid and within int64 range, 0 otherwise.
 */
int c_orm_odbc_odbc_calc_parse_decimal_int64(const char *s, int64_t *out_val);

/**
 * @brief Extracts and validates the `c_orm_odbc_conn_t` pointer from `db`.
 * @param db Database connection handle.
 * @param out_conn Output connection state pointer.
 * @return C_ORM_OK on success, C_ORM_ERROR_NULL_POINTER, or
 * C_ORM_ERROR_VALIDATION.
 */
NO_DISCARD c_orm_error_t
c_orm_odbc_extract_odbc_conn(c_orm_db_t *db, c_orm_odbc_conn_t **out_conn);

/**
 * @brief Releases ODBC connection/environment handles and `db` wrapper memory.
 * @param db Database connection handle.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_odbc_odbc_conn_and_db_free(c_orm_db_t *db);

/**
 * @brief Releases all dynamic buffers inside a prepared statement's parameter
 * array.
 * @param stmt Statement instance.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t c_orm_odbc_odbc_stmt_params_free(c_orm_odbc_stmt_t *stmt);

/**
 * @brief Resets per-row fetched cell state across all result columns.
 * @param stmt Statement instance.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t c_orm_odbc_odbc_row_cells_free(c_orm_odbc_stmt_t *stmt);

/**
 * @brief Ensures `stmt->params` can hold 1-based parameter `index`.
 * @param stmt Statement instance.
 * @param index 1-based parameter number.
 * @param out_slot Output pointer to the cleared parameter slot.
 * @return C_ORM_OK on success, C_ORM_ERROR_BIND on invalid index, or
 * C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t c_orm_odbc_ensure_param_slot(
    c_orm_odbc_stmt_t *stmt, int index, c_orm_odbc_param_slot_t **out_slot);

/**
 * @brief Harvests diagnostics from a statement handle and immediately frees it.
 * @param db Database connection handle.
 * @param hstmt Statement handle to inspect and release.
 * @param context Diagnostic context string.
 * @param fallback_err Fallback error code when no SQLSTATE maps.
 * @return Mapped error code.
 */
NO_DISCARD c_orm_error_t c_orm_odbc_odbc_harvest_and_free_stmt(
    c_orm_db_t *db, c_orm_sqlhandle_t hstmt, const char *context,
    c_orm_error_t fallback_err);

/**
 * @brief Harvests connection/env diagnostics and tears down a failed connect.
 * @param db Database connection handle.
 * @param handle_type ODBC handle type (`ENV` or `DBC`).
 * @param handle ODBC handle to inspect.
 * @param drop_unconnected_dbc Non-zero to free `conn->hdbc` without
 * `SQLDisconnect`.
 * @param context Diagnostic context string.
 * @param fallback_err Fallback error code.
 * @return Mapped error code.
 */
NO_DISCARD c_orm_error_t c_orm_odbc_odbc_harvest_and_disconnect(
    c_orm_db_t *db, c_orm_sqlsmallint_t handle_type, c_orm_sqlhandle_t handle,
    int drop_unconnected_dbc, const char *context, c_orm_error_t fallback_err);

/**
 * @brief Disconnects an ODBC/Db2 database handle and releases ENV/DBC handles.
 * @param db Database connection handle.
 * @return C_ORM_OK on success.
 */
NO_DISCARD c_orm_error_t c_orm_odbc_odbc_disconnect(c_orm_db_t *db);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_ODBC_INTERNAL_H */
