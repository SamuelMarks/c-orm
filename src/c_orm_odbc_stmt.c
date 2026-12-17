/**
 * @file c_orm_odbc_stmt.c
 * @brief Generic ODBC 3.52 prepared statement execution, parameter binding,
 * streaming SQLGetData, and vtable.
 */

/* clang-format off */
#include "c_orm_odbc_internal.h"
#include "c_orm_ebcdic.h"
#include "c_orm_log.h"
#include "c_orm_safe_crt.h"
#include "c_orm_string_builder.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__DOS__) || defined(MSDOS) || defined(_DOS)
#include <time.h>
#elif !defined(_WIN32) && !defined(_WIN64)
#include <sys/time.h>
#endif
/* clang-format on */

#if defined(_WIN32) || defined(_WIN64)
/**
 * @brief Minimal Win32 64-bit performance counter union without <windows.h>.
 * @var u Split 32-bit low/high halves.
 * @var QuadPart Signed 64-bit tick count.
 */
typedef union c_orm_odbc_qpc_val {
  /** @brief Split 32-bit low/high halves. */
  struct {
    /** @brief Low 32 bits. */
    unsigned long LowPart;
    /** @brief High 32 bits. */
    long HighPart;
  } u; /**< @brief Split 32-bit low/high halves. */
  /** @brief Signed 64-bit tick count. */
  c_orm_int64_t QuadPart;
} c_orm_odbc_qpc_t;

/**
 * @brief Retrieves the current value of the Win32 performance counter.
 * @param lpPerformanceCount Output pointer receiving counter ticks.
 * @return Non-zero on success, or 0 on failure.
 */
extern __declspec(dllimport) int __stdcall QueryPerformanceCounter(
    c_orm_odbc_qpc_t *lpPerformanceCount);

/**
 * @brief Retrieves the frequency of the Win32 performance counter.
 * @param lpFrequency Output pointer receiving ticks per second.
 * @return Non-zero on success, or 0 on failure.
 */
extern __declspec(dllimport) int __stdcall QueryPerformanceFrequency(
    c_orm_odbc_qpc_t *lpFrequency);
#endif
/**
 * @brief Internal infallible statement teardown helper.
 * @param query Prepared statement handle.
 * @return C_ORM_OK.
 */
static c_orm_error_t odbc_stmt_free(c_orm_query_t *query);

/**
 * @brief Prepares an SQL statement on an ODBC/Db2 connection.
 * @param db Database connection.
 * @param sql Null-terminated UTF-8 SQL statement.
 * @param out_query Output prepared statement pointer.
 * @return C_ORM_OK on success, or mapped diagnostic/OOM error.
 */
static c_orm_error_t odbc_prepare(c_orm_db_t *db, const char *sql,
                                  c_orm_query_t **out_query) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_odbc_stmt_t *stmt = NULL;
  c_orm_sqlhandle_t raw_stmt = C_ORM_SQL_NULL_HANDLE;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  if (!db || !sql || !out_query) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_query = NULL;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }

  rc = c_orm_system_calloc(1, sizeof(c_orm_odbc_stmt_t), (void **)&stmt);
  if (rc != C_ORM_OK) {
    return rc;
  }
  stmt->db = db;
  stmt->conn = conn;

  rc = c_orm_strdup(sql, &stmt->sql_text);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  sret =
      conn->api->SQLAllocHandle(C_ORM_SQL_HANDLE_STMT, conn->hdbc, &raw_stmt);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                 "SQLAllocHandle(STMT)", C_ORM_ERROR_SQL);
    goto cleanup;
  }
  stmt->hstmt = raw_stmt;

  if ((conn->prefer_wide || !conn->api->SQLPrepare) && conn->api->SQLPrepareW) {
    size_t slen = strlen(sql);
    c_orm_sqlwchar_t *wsql = NULL;
    size_t wunits = 0;
    rc = c_orm_system_malloc((slen + 1) * sizeof(c_orm_sqlwchar_t),
                             (void **)&wsql);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_utf8_to_utf16(sql, slen, 0, wsql, slen + 1, &wunits);
    if (rc != C_ORM_OK) {
      c_orm_system_free(wsql);
      goto cleanup;
    }
    sret =
        conn->api->SQLPrepareW(stmt->hstmt, wsql, (c_orm_sqlinteger_t)wunits);
    c_orm_system_free(wsql);
  } else if (conn->api->SQLPrepare) {
    sret = conn->api->SQLPrepare(stmt->hstmt, (c_orm_sqlchar_t *)stmt->sql_text,
                                 C_ORM_SQL_NTS);
  } else {
    rc = C_ORM_ERROR_DRIVER_LOAD;
    goto cleanup;
  }

  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                 "SQLPrepare", C_ORM_ERROR_SQL);
    goto cleanup;
  }

  *out_query = (c_orm_query_t *)stmt;
  return C_ORM_OK;

cleanup:
  odbc_stmt_free((c_orm_query_t *)stmt);
  return rc;
}

/**
 * @brief Binds a 32-bit signed integer parameter (1-based).
 * @param query Prepared statement handle.
 * @param index 1-based parameter index.
 * @param val Integer value to bind.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BIND / C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t odbc_bind_int32(c_orm_query_t *query, int index,
                                     int32_t val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    return rc;
  }
  slot->i32_val = val;
  slot->ind = (c_orm_sqllen_t)sizeof(int32_t);
  sret = stmt->conn->api->SQLBindParameter(
      stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
      C_ORM_SQL_C_SLONG, C_ORM_SQL_INTEGER, 10, 0, &slot->i32_val,
      (c_orm_sqllen_t)sizeof(int32_t), &slot->ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLBindParameter(int32)", C_ORM_ERROR_BIND);
  }
  return C_ORM_OK;
}

/**
 * @brief Binds a 64-bit signed integer parameter (1-based).
 * @param query Prepared statement handle.
 * @param index 1-based parameter index.
 * @param val 64-bit integer value to bind.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BIND / C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t odbc_bind_int64(c_orm_query_t *query, int index,
                                     int64_t val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    return rc;
  }
  slot->i64_val = (c_orm_int64_t)val;
  slot->ind = (c_orm_sqllen_t)sizeof(c_orm_int64_t);
  sret = stmt->conn->api->SQLBindParameter(
      stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
      C_ORM_SQL_C_SBIGINT, C_ORM_SQL_BIGINT, 19, 0, &slot->i64_val,
      (c_orm_sqllen_t)sizeof(c_orm_int64_t), &slot->ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLBindParameter(int64)", C_ORM_ERROR_BIND);
  }
  return C_ORM_OK;
}

/**
 * @brief Binds an IEEE-754 double parameter (1-based).
 * @param query Prepared statement handle.
 * @param index 1-based parameter index.
 * @param val Double value to bind.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BIND / C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t odbc_bind_double(c_orm_query_t *query, int index,
                                      double val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    return rc;
  }
  slot->dbl_val = val;
  slot->ind = (c_orm_sqllen_t)sizeof(double);
  sret = stmt->conn->api->SQLBindParameter(
      stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
      C_ORM_SQL_C_DOUBLE, C_ORM_SQL_DOUBLE, 15, 0, &slot->dbl_val,
      (c_orm_sqllen_t)sizeof(double), &slot->ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLBindParameter(double)",
                                   C_ORM_ERROR_BIND);
  }
  return C_ORM_OK;
}

/**
 * @brief Binds a NULL parameter (1-based).
 * @param query Prepared statement handle.
 * @param index 1-based parameter index.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BIND / C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t odbc_bind_null(c_orm_query_t *query, int index) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    return rc;
  }
  slot->ind = C_ORM_SQL_NULL_DATA;
  sret = stmt->conn->api->SQLBindParameter(
      stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
      C_ORM_SQL_C_CHAR, C_ORM_SQL_VARCHAR, 1, 0, NULL, 0, &slot->ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLBindParameter(NULL)", C_ORM_ERROR_BIND);
  }
  return C_ORM_OK;
}

/**
 * @brief Binds a UTF-8 string parameter (retaining an owned copy in `stmt`).
 * @param query Prepared statement handle.
 * @param index 1-based parameter index.
 * @param val Null-terminated UTF-8 string, or NULL to bind SQL NULL.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BIND / C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t odbc_bind_string(c_orm_query_t *query, int index,
                                      const char *val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  void *new_buf = NULL;
  size_t wunits = 0;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;
  size_t len;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  if (!val) {
    return odbc_bind_null(query, index);
  }
  if (index < 1 || index > 32767) {
    return C_ORM_ERROR_BIND;
  }

  len = strlen(val);
  if (stmt->conn->prefer_wide) {
    c_orm_sqlwchar_t *wbuf = NULL;
    rc = c_orm_system_malloc((len + 1) * sizeof(c_orm_sqlwchar_t),
                             (void **)&wbuf);
    if (rc != C_ORM_OK) {
      return rc;
    }
    new_buf = wbuf;
    rc = c_orm_utf8_to_utf16(val, len, 0, wbuf, len + 1, &wunits);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    char *copy = NULL;
    rc = c_orm_strdup(val, &copy);
    if (rc != C_ORM_OK) {
      return rc;
    }
    new_buf = copy;
  }

  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  slot->heap_buf = new_buf;
  new_buf = NULL;
  if (stmt->conn->prefer_wide) {
    c_orm_sqlsmallint_t sql_type =
        len > 4000 ? C_ORM_SQL_WLONGVARCHAR : C_ORM_SQL_WVARCHAR;
    slot->ind = (c_orm_sqllen_t)(wunits * sizeof(c_orm_sqlwchar_t));
    sret = stmt->conn->api->SQLBindParameter(
        stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
        C_ORM_SQL_C_WCHAR, sql_type, (c_orm_sqlulen_t)(wunits > 0 ? wunits : 1),
        0, slot->heap_buf,
        (c_orm_sqllen_t)((wunits + 1) * sizeof(c_orm_sqlwchar_t)), &slot->ind);
  } else {
    c_orm_sqlsmallint_t sql_type =
        len > 8000 ? C_ORM_SQL_LONGVARCHAR : C_ORM_SQL_VARCHAR;
    slot->ind = (c_orm_sqllen_t)len;
    sret = stmt->conn->api->SQLBindParameter(
        stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
        C_ORM_SQL_C_CHAR, sql_type, (c_orm_sqlulen_t)(len > 0 ? len : 1), 0,
        slot->heap_buf, (c_orm_sqllen_t)(len + 1), &slot->ind);
  }

  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    c_orm_system_free(slot->heap_buf);
    slot->heap_buf = NULL;
    slot->ind = 0;
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLBindParameter(string)",
                                   C_ORM_ERROR_BIND);
  }
  return C_ORM_OK;

cleanup:
  c_orm_system_free(new_buf);
  return rc;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_bind_wide_param(
    c_orm_query_t *query, int index, const char *utf8_val,
    c_orm_sqlsmallint_t sql_param_type) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  c_orm_sqlwchar_t *wbuf = NULL;
  size_t len;
  size_t wunits = 0;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  if (!utf8_val) {
    return odbc_bind_null(query, index);
  }
  if (index < 1 || index > 32767) {
    return C_ORM_ERROR_BIND;
  }

  len = strlen(utf8_val);
  rc =
      c_orm_system_malloc((len + 1) * sizeof(c_orm_sqlwchar_t), (void **)&wbuf);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_utf8_to_utf16(utf8_val, len, 0, wbuf, len + 1, &wunits);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  slot->heap_buf = wbuf;
  wbuf = NULL;
  slot->ind = (c_orm_sqllen_t)(wunits * sizeof(c_orm_sqlwchar_t));
  sret = stmt->conn->api->SQLBindParameter(
      stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
      C_ORM_SQL_C_WCHAR, sql_param_type,
      (c_orm_sqlulen_t)(wunits > 0 ? wunits : 1), 0, slot->heap_buf,
      (c_orm_sqllen_t)((wunits + 1) * sizeof(c_orm_sqlwchar_t)), &slot->ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    c_orm_system_free(slot->heap_buf);
    slot->heap_buf = NULL;
    slot->ind = 0;
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLBindParameter(wide)", C_ORM_ERROR_BIND);
  }
  return C_ORM_OK;

cleanup:
  c_orm_system_free(wbuf);
  return rc;
}

/**
 * @brief Binds raw binary bytes (`BLOB` / `FOR BIT DATA`, retaining a copy).
 * @param query Prepared statement handle.
 * @param index 1-based parameter index.
 * @param val Source byte buffer (or NULL when `size == 0` / SQL NULL).
 * @param size Byte count to bind.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BIND / C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t odbc_bind_blob(c_orm_query_t *query, int index,
                                    const void *val, size_t size) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_sqlsmallint_t sql_type;
  c_orm_error_t rc;
  unsigned char *copy = NULL;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  if (!val) {
    if (size > 0) {
      return C_ORM_ERROR_NULL_POINTER;
    }
    return odbc_bind_null(query, index);
  }
  if (index < 1 || index > 32767) {
    return C_ORM_ERROR_BIND;
  }

  rc = c_orm_system_malloc(size > 0 ? size : 1, (void **)&copy);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (size > 0) {
    memcpy(copy, val, size);
  } else {
    copy[0] = 0;
  }

  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    c_orm_system_free(copy);
    return rc;
  }
  slot->heap_buf = copy;
  slot->ind = (c_orm_sqllen_t)size;
  sql_type = size > 8000 ? C_ORM_SQL_LONGVARBINARY : C_ORM_SQL_VARBINARY;

  sret = stmt->conn->api->SQLBindParameter(
      stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
      C_ORM_SQL_C_BINARY, sql_type, (c_orm_sqlulen_t)(size > 0 ? size : 1), 0,
      slot->heap_buf, (c_orm_sqllen_t)(size > 0 ? size : 1), &slot->ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    c_orm_system_free(slot->heap_buf);
    slot->heap_buf = NULL;
    slot->ind = 0;
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLBindParameter(blob)", C_ORM_ERROR_BIND);
  }
  return C_ORM_OK;
}

/**
 * @brief Binds an exact `c_orm_decimal_t` via `SQL_C_NUMERIC` (falling back
 * automatically to canonical `SQL_C_CHAR` / `SQL_DECIMAL` for ODBC 2.x).
 * @param query Prepared statement handle.
 * @param index 1-based parameter index.
 * @param val Exact decimal value to bind (or NULL to bind SQL NULL).
 * @return C_ORM_OK on success, or mapped error code.
 */
/**
 * @brief Binds an exact fixed-point decimal parameter to an ODBC statement.
 * @param query Active ODBC statement handle.
 * @param index 1-based parameter index.
 * @param val Pointer to decimal value (or NULL to bind SQL NULL).
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t odbc_bind_decimal(c_orm_query_t *query, int index,
                                       const c_orm_decimal_t *val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_param_slot_t *slot = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;
  unsigned char prec = 0;
  signed char scale = 0;
  unsigned char odbc_sign = 1;
  c_orm_sql_numeric_struct_t num_tmp;

  if (!stmt) {
    return C_ORM_ERROR_BIND;
  }
  if (!val) {
    return odbc_bind_null(query, index);
  }
  if (index < 1 || index > 32767) {
    return C_ORM_ERROR_BIND;
  }

  memset(&num_tmp, 0, sizeof(num_tmp));
  rc = c_orm_decimal_to_odbc_numeric(val, num_tmp.val, &prec, &scale,
                                     &odbc_sign);
  if (rc != C_ORM_OK) {
    return rc;
  }
  num_tmp.precision = prec;
  num_tmp.scale = scale;
  num_tmp.sign = odbc_sign;

  rc = c_orm_odbc_ensure_param_slot(stmt, index, &slot);
  if (rc != C_ORM_OK) {
    return rc;
  }

  slot->num_val = num_tmp;
  slot->ind = (c_orm_sqllen_t)sizeof(c_orm_sql_numeric_struct_t);

  sret = stmt->conn->api->SQLBindParameter(
      stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
      C_ORM_SQL_C_NUMERIC, C_ORM_SQL_DECIMAL, (c_orm_sqlulen_t)prec,
      (c_orm_sqlsmallint_t)scale, &slot->num_val,
      (c_orm_sqllen_t)sizeof(c_orm_sql_numeric_struct_t), &slot->ind);
  if (C_ORM_SQL_SUCCEEDED(sret)) {
    return C_ORM_OK;
  }

  /* Fallback for minimal ODBC 2.x drivers without SQL_C_NUMERIC descriptor */
  {
    size_t slen = 0;
    c_orm_error_t drc =
        c_orm_decimal_to_str(val, slot->dec_str, sizeof(slot->dec_str), &slen);
    slot->ind = (c_orm_sqllen_t)(slen * (size_t)(drc == C_ORM_OK));
    sret = stmt->conn->api->SQLBindParameter(
        stmt->hstmt, (c_orm_sqlusmallint_t)index, C_ORM_SQL_PARAM_INPUT,
        C_ORM_SQL_C_CHAR, C_ORM_SQL_DECIMAL, (c_orm_sqlulen_t)prec,
        (c_orm_sqlsmallint_t)scale, slot->dec_str,
        (c_orm_sqllen_t)sizeof(slot->dec_str), &slot->ind);
    if (!C_ORM_SQL_SUCCEEDED(sret)) {
      return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT,
                                     stmt->hstmt, "SQLBindParameter(decimal)",
                                     C_ORM_ERROR_BIND);
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Populates `stmt->cols` metadata via `SQLNumResultCols` and
 * `SQLDescribeCol(W)` immediately after `SQLExecute`.
 * @param stmt Executed statement.
 * @return C_ORM_OK on success, or mapped diagnostic/OOM error.
 */
static c_orm_error_t describe_result_columns(c_orm_odbc_stmt_t *stmt) {
  c_orm_sqlsmallint_t ncols = 0;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;
  int i;

  sret = stmt->conn->api->SQLNumResultCols(stmt->hstmt, &ncols);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLNumResultCols", C_ORM_ERROR_STEP);
  }
  if (ncols <= 0) {
    stmt->num_cols = 0;
    return C_ORM_OK;
  }

  if ((int)ncols > stmt->col_cap) {
    c_orm_odbc_col_slot_t *grown = NULL;
    rc = c_orm_system_realloc(stmt->cols,
                              (size_t)ncols * sizeof(c_orm_odbc_col_slot_t),
                              (void **)&grown);
    if (rc != C_ORM_OK) {
      return rc;
    }
    memset(grown + stmt->col_cap, 0,
           (size_t)((int)ncols - stmt->col_cap) *
               sizeof(c_orm_odbc_col_slot_t));
    stmt->cols = grown;
    stmt->col_cap = (int)ncols;
  }
  stmt->num_cols = 0;

  for (i = 0; i < (int)ncols; i++) {
    c_orm_odbc_col_slot_t *col = &stmt->cols[i];
    c_orm_sqlsmallint_t name_len = 0;

    col->name[0] = '\0';
    col->sql_type = C_ORM_SQL_VARCHAR;
    col->col_size = 0;
    col->decimal_digits = 0;
    col->nullable = 1;
    col->fetched_kind = ODBC_CELL_UNFETCHED;
    col->has_dec = 0;
    col->used_heap = 0;
    col->byte_len = 0;

    if (stmt->conn->prefer_wide && stmt->conn->api->SQLDescribeColW) {
      c_orm_sqlwchar_t wname[128];
      memset(wname, 0, sizeof(wname));
      sret = stmt->conn->api->SQLDescribeColW(
          stmt->hstmt, (c_orm_sqlusmallint_t)(i + 1), wname, 128, &name_len,
          &col->sql_type, &col->col_size, &col->decimal_digits, &col->nullable);
      if (C_ORM_SQL_SUCCEEDED(sret)) {
        size_t units = name_len > 0 ? (size_t)name_len : 0;
        if (units == 0) {
          while (wname[units] != 0) {
            units++;
          }
        }
        rc = c_orm_utf16_to_utf8(wname, units, 0, col->name, sizeof(col->name),
                                 NULL);
        if (rc != C_ORM_OK) {
          return rc;
        }
      }
    } else if (stmt->conn->api->SQLDescribeCol) {
      c_orm_sqlchar_t aname[128];
      memset(aname, 0, sizeof(aname));
      sret = stmt->conn->api->SQLDescribeCol(
          stmt->hstmt, (c_orm_sqlusmallint_t)(i + 1), aname,
          (c_orm_sqlsmallint_t)sizeof(aname), &name_len, &col->sql_type,
          &col->col_size, &col->decimal_digits, &col->nullable);
      if (C_ORM_SQL_SUCCEEDED(sret)) {
        rc = C_ORM_STRCPY(col->name, sizeof(col->name), (const char *)aname);
        if (rc != C_ORM_OK) {
          return rc;
        }
      }
    }
  }
  stmt->num_cols = (int)ncols;
  return C_ORM_OK;
}

/**
 * @brief Executes/fetches the next row on a prepared ODBC/Db2 statement.
 * @param query Prepared statement handle.
 * @param out_has_row Output set to 1 when positioned on a row, 0 on EOF/DML.
 * @return C_ORM_OK on success, or mapped diagnostic error.
 */
static c_orm_error_t odbc_step(c_orm_query_t *query, int *out_has_row) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;
  double elapsed = 0.0;
#if defined(_WIN32) || defined(_WIN64)
  c_orm_odbc_qpc_t start_t;
  c_orm_odbc_qpc_t end_t;
  c_orm_odbc_qpc_t freq_t;
  start_t.QuadPart = 0;
  end_t.QuadPart = 0;
  freq_t.QuadPart = 0;
#elif defined(__DOS__) || defined(MSDOS) || defined(_DOS)
  clock_t start_t = 0;
  clock_t end_t = 0;
#else
  struct timeval start_t;
  struct timeval end_t;
  start_t.tv_sec = 0;
  start_t.tv_usec = 0;
  end_t.tv_sec = 0;
  end_t.tv_usec = 0;
#endif

  if (!stmt || !out_has_row) {
    return C_ORM_ERROR_STEP;
  }
  *out_has_row = 0;

  if (!stmt->executed) {
    if (stmt->db->slow_query_threshold_ms > 0) {
#if defined(_WIN32) || defined(_WIN64)
      QueryPerformanceFrequency(&freq_t);
      QueryPerformanceCounter(&start_t);
#elif defined(__DOS__) || defined(MSDOS) || defined(_DOS)
      start_t = clock();
#else
      gettimeofday(&start_t, NULL);
#endif
    }

    sret = stmt->conn->api->SQLExecute(stmt->hstmt);

    if (stmt->db->slow_query_threshold_ms > 0) {
#if defined(_WIN32) || defined(_WIN64)
      QueryPerformanceCounter(&end_t);
      if (freq_t.QuadPart > 0) {
        elapsed = (double)(end_t.QuadPart - start_t.QuadPart) * 1000.0 /
                  (double)freq_t.QuadPart;
      }
#elif defined(__DOS__) || defined(MSDOS) || defined(_DOS)
      end_t = clock();
      elapsed = (double)(end_t - start_t) * 1000.0 / (double)CLOCKS_PER_SEC;
#else
      gettimeofday(&end_t, NULL);
      elapsed = (double)(end_t.tv_sec - start_t.tv_sec) * 1000.0 +
                (double)(end_t.tv_usec - start_t.tv_usec) / 1000.0;
#endif
      if (elapsed >= (double)stmt->db->slow_query_threshold_ms) {
        stmt->db->telemetry.slow_queries_logged++;
        if (stmt->db->log_cb) {
          char log_msg[1024];
          rc = C_ORM_SPRINTF(log_msg, sizeof(log_msg),
                             "SLOW QUERY (%.2fms): %.960s", elapsed,
                             stmt->sql_text);
          if (rc != C_ORM_OK) {
            stmt->conn->api->SQLFreeStmt(stmt->hstmt, C_ORM_SQL_CLOSE);
            return rc;
          }
          rc = stmt->db->log_cb(log_msg, stmt->db->log_user_data);
          if (rc != C_ORM_OK) {
            stmt->conn->api->SQLFreeStmt(stmt->hstmt, C_ORM_SQL_CLOSE);
            return rc;
          }
        }
      }
    }

    if (sret == C_ORM_SQL_NO_DATA) {
      stmt->executed = 1;
      stmt->num_cols = 0;
      *out_has_row = 0;
      return C_ORM_OK;
    }
    if (!C_ORM_SQL_SUCCEEDED(sret)) {
      return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT,
                                     stmt->hstmt, "SQLExecute",
                                     C_ORM_ERROR_STEP);
    }

    rc = describe_result_columns(stmt);
    if (rc != C_ORM_OK) {
      stmt->conn->api->SQLFreeStmt(stmt->hstmt, C_ORM_SQL_CLOSE);
      return rc;
    }
    stmt->executed = 1;
    if (stmt->num_cols == 0) {
      *out_has_row = 0;
      return C_ORM_OK;
    }
  }

  c_orm_odbc_odbc_row_cells_free(stmt);
  sret = stmt->conn->api->SQLFetch(stmt->hstmt);
  if (sret == C_ORM_SQL_NO_DATA) {
    *out_has_row = 0;
    return C_ORM_OK;
  }
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLFetch", C_ORM_ERROR_STEP);
  }

  stmt->has_active_row = 1;
  *out_has_row = 1;
  return C_ORM_OK;
}

/**
 * @brief Ensures `col->heap_buf` has at least `needed` bytes of capacity.
 * @param col Result column slot.
 * @param needed Required capacity in bytes.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t ensure_col_heap(c_orm_odbc_col_slot_t *col,
                                     size_t needed) {
  size_t new_cap;
  unsigned char *grown = NULL;
  c_orm_error_t rc;
  if (needed <= col->heap_cap) {
    return C_ORM_OK;
  }
  new_cap = col->heap_cap == 0 ? 512 : col->heap_cap;
  while (new_cap < needed) {
    new_cap *= 2;
  }
  rc = c_orm_system_realloc(col->heap_buf, new_cap, (void **)&grown);
  if (rc != C_ORM_OK) {
    return rc;
  }
  col->heap_buf = grown;
  col->heap_cap = new_cap;
  return C_ORM_OK;
}

/**
 * @brief Streams an arbitrarily large `SQL_C_CHAR` or `SQL_C_BINARY` column
 * via multi-chunk `SQLGetData` into `col`.
 * @param stmt Statement instance.
 * @param col_idx 0-based column index.
 * @param target_c_type `C_ORM_SQL_C_CHAR` or `C_ORM_SQL_C_BINARY`.
 * @return C_ORM_OK on success, or mapped diagnostic/OOM error.
 */
static c_orm_error_t fetch_stream_bytes(c_orm_odbc_stmt_t *stmt, int col_idx,
                                        c_orm_sqlsmallint_t target_c_type) {
  c_orm_odbc_col_slot_t *col = &stmt->cols[col_idx];
  c_orm_sqllen_t ind = 0;
  c_orm_sqlreturn_t sret;
  size_t is_char = (target_c_type == C_ORM_SQL_C_CHAR) ? 1U : 0U;
  size_t first_cap = sizeof(col->inline_buf);
  c_orm_error_t rc;

  sret = stmt->conn->api->SQLGetData(
      stmt->hstmt, (c_orm_sqlusmallint_t)(col_idx + 1), target_c_type,
      col->inline_buf, (c_orm_sqllen_t)first_cap, &ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLGetData", C_ORM_ERROR_STEP);
  }
  if (ind == C_ORM_SQL_NULL_DATA) {
    col->fetched_kind = ODBC_CELL_NULL;
    return C_ORM_OK;
  }

  /* Fast path: entire value fit inside inline_buf[128] on first call */
  if (sret == C_ORM_SQL_SUCCESS) {
    col->byte_len = (size_t)ind;
    if (is_char) {
      col->inline_buf[col->byte_len] = '\0';
    }
    col->fetched_kind = ODBC_CELL_BYTES;
    return C_ORM_OK;
  }

  /* Multi-chunk path (>127 bytes or SQL_NO_TOTAL stream) */
  {
    size_t written = is_char ? (first_cap - 1U) : first_cap;
    size_t hint = (ind > 0) ? ((size_t)ind + 2U) : 4096U;
    rc = ensure_col_heap(col, hint > written + 258U ? hint : written + 258U);
    if (rc != C_ORM_OK) {
      return rc;
    }
    memcpy(col->heap_buf, col->inline_buf, written);

    while (sret == C_ORM_SQL_SUCCESS_WITH_INFO) {
      size_t chunk_cap;
      size_t got;
      if (col->heap_cap - written < 258U) {
        rc = ensure_col_heap(col, col->heap_cap * 2U);
        if (rc != C_ORM_OK) {
          return rc;
        }
      }
      chunk_cap = (col->heap_cap - 1U) - written;
      ind = 0;
      sret = stmt->conn->api->SQLGetData(
          stmt->hstmt, (c_orm_sqlusmallint_t)(col_idx + 1), target_c_type,
          col->heap_buf + written, (c_orm_sqllen_t)chunk_cap, &ind);
      if (sret == C_ORM_SQL_NO_DATA) {
        break;
      }
      if (!C_ORM_SQL_SUCCEEDED(sret)) {
        return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT,
                                       stmt->hstmt, "SQLGetData(chunk)",
                                       C_ORM_ERROR_STEP);
      }
      got = (sret == C_ORM_SQL_SUCCESS_WITH_INFO) ? (chunk_cap - is_char)
                                                  : (size_t)ind;
      written += got;
    }

    col->heap_buf[written] = '\0';
    col->used_heap = 1;
    col->byte_len = written;
    col->fetched_kind = ODBC_CELL_BYTES;
  }
  return C_ORM_OK;
}

/**
 * @brief Streams a UTF-16 (`SQL_C_WCHAR`) column (such as Db2 `GRAPHIC`,
 * `VARGRAPHIC`, `DBCLOB`, or ODBC `WVARCHAR`) and transcodes to UTF-8.
 * @param stmt Statement instance.
 * @param col_idx 0-based column index.
 * @return C_ORM_OK on success, or mapped diagnostic/codepage/OOM error.
 */
static c_orm_error_t fetch_stream_wide(c_orm_odbc_stmt_t *stmt, int col_idx) {
  c_orm_odbc_col_slot_t *col = &stmt->cols[col_idx];
  c_orm_sqlwchar_t winline[64];
  c_orm_sqlwchar_t *wheap = NULL;
  size_t wcap_units = 0;
  size_t wunits_total = 0;
  c_orm_sqllen_t ind = 0;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  memset(winline, 0, sizeof(winline));
  sret = stmt->conn->api->SQLGetData(
      stmt->hstmt, (c_orm_sqlusmallint_t)(col_idx + 1), C_ORM_SQL_C_WCHAR,
      winline, (c_orm_sqllen_t)sizeof(winline), &ind);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLGetData(WCHAR)", C_ORM_ERROR_STEP);
  }
  if (ind == C_ORM_SQL_NULL_DATA) {
    col->fetched_kind = ODBC_CELL_NULL;
    return C_ORM_OK;
  }

  if (sret == C_ORM_SQL_SUCCESS) {
    size_t u16_len = (size_t)ind / sizeof(c_orm_sqlwchar_t);
    size_t utf8_cap = u16_len * 3U + 2U;
    size_t utf8_len = 0;
    if (utf8_cap <= sizeof(col->inline_buf)) {
      rc = c_orm_utf16_to_utf8(winline, u16_len, 0, (char *)col->inline_buf,
                               sizeof(col->inline_buf), &utf8_len);
      if (rc != C_ORM_OK) {
        return rc;
      }
    } else {
      rc = ensure_col_heap(col, utf8_cap);
      if (rc != C_ORM_OK) {
        return rc;
      }
      col->used_heap = 1;
      rc = c_orm_utf16_to_utf8(winline, u16_len, 0, (char *)col->heap_buf,
                               col->heap_cap, &utf8_len);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    col->byte_len = utf8_len;
    col->fetched_kind = ODBC_CELL_BYTES;
    return C_ORM_OK;
  }

  /* Multi-chunk wide stream */
  wunits_total = (sizeof(winline) / sizeof(c_orm_sqlwchar_t)) - 1U;
  wcap_units = (ind > 0) ? (((size_t)ind / 2U) + 16U) : 1024U;
  if (wcap_units < wunits_total + 40U) {
    wcap_units = wunits_total + 40U;
  }
  rc = c_orm_system_malloc(wcap_units * sizeof(c_orm_sqlwchar_t),
                           (void **)&wheap);
  if (rc != C_ORM_OK) {
    return rc;
  }
  memcpy(wheap, winline, wunits_total * sizeof(c_orm_sqlwchar_t));

  while (sret == C_ORM_SQL_SUCCESS_WITH_INFO) {
    size_t avail_units;
    size_t got_units;
    if (wcap_units - wunits_total < 64U) {
      c_orm_sqlwchar_t *wgrown = NULL;
      wcap_units *= 2U;
      rc = c_orm_system_realloc(wheap, wcap_units * sizeof(c_orm_sqlwchar_t),
                                (void **)&wgrown);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      wheap = wgrown;
    }
    avail_units = wcap_units - wunits_total;
    ind = 0;
    sret = stmt->conn->api->SQLGetData(
        stmt->hstmt, (c_orm_sqlusmallint_t)(col_idx + 1), C_ORM_SQL_C_WCHAR,
        wheap + wunits_total,
        (c_orm_sqllen_t)(avail_units * sizeof(c_orm_sqlwchar_t)), &ind);
    if (sret == C_ORM_SQL_NO_DATA) {
      break;
    }
    if (!C_ORM_SQL_SUCCEEDED(sret)) {
      rc = c_orm_odbc_harvest_diag(stmt->db, C_ORM_SQL_HANDLE_STMT, stmt->hstmt,
                                   "SQLGetData(WCHAR chunk)", C_ORM_ERROR_STEP);
      goto cleanup;
    }
    got_units = (sret == C_ORM_SQL_SUCCESS_WITH_INFO)
                    ? (avail_units - 1U)
                    : ((size_t)ind / sizeof(c_orm_sqlwchar_t));
    wunits_total += got_units;
  }

  {
    size_t utf8_cap = wunits_total * 3U + 2U;
    size_t utf8_len = 0;
    rc = ensure_col_heap(col, utf8_cap);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_utf16_to_utf8(wheap, wunits_total, 0, (char *)col->heap_buf,
                             col->heap_cap, &utf8_len);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    col->used_heap = 1;
    col->byte_len = utf8_len;
    col->fetched_kind = ODBC_CELL_BYTES;
    rc = C_ORM_OK;
  }

cleanup:
  c_orm_system_free(wheap);
  return rc;
}

/**
 * @brief Fetches one unfetched column `col_idx` from the current row.
 * @param stmt Statement instance.
 * @param col_idx 0-based column index.
 * @return C_ORM_OK on success, or mapped error code.
 */
static c_orm_error_t fetch_single_col(c_orm_odbc_stmt_t *stmt, int col_idx) {
  c_orm_odbc_col_slot_t *col = &stmt->cols[col_idx];
  c_orm_sqlsmallint_t st = col->sql_type;
  size_t k;
  static const c_orm_sqlsmallint_t bin_types[4] = {
      C_ORM_SQL_BINARY, C_ORM_SQL_VARBINARY, C_ORM_SQL_LONGVARBINARY,
      C_ORM_SQL_BLOB};
  static const c_orm_sqlsmallint_t wide_types[7] = {
      C_ORM_SQL_GRAPHIC,     C_ORM_SQL_VARGRAPHIC, C_ORM_SQL_LONGVARGRAPHIC,
      C_ORM_SQL_DBCLOB,      C_ORM_SQL_WCHAR,      C_ORM_SQL_WVARCHAR,
      C_ORM_SQL_WLONGVARCHAR};

  for (k = 0; k < 4U; k++) {
    if (st == bin_types[k]) {
      return fetch_stream_bytes(stmt, col_idx, C_ORM_SQL_C_BINARY);
    }
  }
  for (k = 0; k < 7U; k++) {
    if (st == wide_types[k]) {
      return fetch_stream_wide(stmt, col_idx);
    }
  }

  if (st == C_ORM_SQL_NUMERIC || st == C_ORM_SQL_DECIMAL) {
    c_orm_sql_numeric_struct_t num_s;
    c_orm_sqllen_t ind = 0;
    c_orm_sqlreturn_t sret;
    memset(&num_s, 0, sizeof(num_s));
    sret = stmt->conn->api->SQLGetData(
        stmt->hstmt, (c_orm_sqlusmallint_t)(col_idx + 1), C_ORM_SQL_C_NUMERIC,
        &num_s, (c_orm_sqllen_t)sizeof(num_s), &ind);
    if (C_ORM_SQL_SUCCEEDED(sret)) {
      c_orm_error_t rc;
      if (ind == C_ORM_SQL_NULL_DATA) {
        col->fetched_kind = ODBC_CELL_NULL;
        return C_ORM_OK;
      }
      rc = c_orm_decimal_from_odbc_numeric(
          num_s.val, num_s.precision,
          num_s.scale >= 0 ? num_s.scale : (signed char)col->decimal_digits,
          num_s.sign, &col->dec_val);
      if (rc != C_ORM_OK) {
        return rc;
      }
      rc = c_orm_decimal_to_str(&col->dec_val, (char *)col->inline_buf,
                                sizeof(col->inline_buf), &col->byte_len);
      col->has_dec = (int)(rc == C_ORM_OK);
      col->fetched_kind = (int)(rc == C_ORM_OK) * (int)ODBC_CELL_BYTES;
      return rc;
    }
    /* Fall through to SQL_C_CHAR if driver lacks SQL_C_NUMERIC */
  }

  {
    c_orm_error_t rc = fetch_stream_bytes(stmt, col_idx, C_ORM_SQL_C_CHAR);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (col->fetched_kind == ODBC_CELL_BYTES &&
        st == C_ORM_SQL_TYPE_TIMESTAMP && col->byte_len >= 19U &&
        strcmp(stmt->db->driver_name, "db2") == 0) {
      static const size_t pos_idx[5] = {4U, 7U, 10U, 13U, 16U};
      static const unsigned char exp_ch[5] = {'-', '-', '-', '.', '.'};
      unsigned char *p = col->used_heap ? col->heap_buf : col->inline_buf;
      int match = 1;
      for (k = 0; k < 5U; k++) {
        if (p[pos_idx[k]] != exp_ch[k]) {
          match = 0;
          break;
        }
      }
      if (match) {
        p[10] = ' ';
        p[13] = ':';
        p[16] = ':';
      }
    }
    return C_ORM_OK;
  }
}

/**
 * @brief Guarantees columns `0 .. index` have been fetched in ascending order
 * for the current row, satisfying forward-only `SQL_GD_ORDER` cursors.
 * @param stmt Statement instance.
 * @param index 0-based target column index.
 * @param out_col Output pointer to `stmt->cols[index]`.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t ensure_col_fetched(c_orm_odbc_stmt_t *stmt, int index,
                                        c_orm_odbc_col_slot_t **out_col) {
  int c;
  c_orm_error_t rc;
  if (!stmt->has_active_row || index < 0 || index >= stmt->num_cols) {
    return C_ORM_ERROR_VALIDATION;
  }
  for (c = 0; c <= index; c++) {
    if (stmt->cols[c].fetched_kind == ODBC_CELL_UNFETCHED) {
      rc = fetch_single_col(stmt, c);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
  }
  *out_col = &stmt->cols[index];
  return C_ORM_OK;
}

/** @brief Resolves active byte/UTF-8 buffer inside a fetched column slot. */
#define ODBC_COL_ACTIVE_BUF(col)                                               \
  ((const unsigned char *)((col)->used_heap ? (col)->heap_buf                  \
                                            : (col)->inline_buf))

/**
 * @brief Checks whether result column `index` (0-based) is SQL NULL.
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_is_null Output set to 1 if NULL, 0 otherwise.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t odbc_is_null(c_orm_query_t *query, int index,
                                  int *out_is_null) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_col_slot_t *col = NULL;
  c_orm_error_t rc;

  if (!stmt || !out_is_null) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = ensure_col_fetched(stmt, index, &col);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_is_null = (col->fetched_kind == ODBC_CELL_NULL) ? 1 : 0;
  return C_ORM_OK;
}

/**
 * @brief Retrieves a 64-bit signed integer from result column `index`
 * (0-based).
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_val Output 64-bit integer.
 * @return C_ORM_OK on success, or `C_ORM_ERROR_TYPE_MISMATCH` / parse error.
 */
static c_orm_error_t odbc_get_int64(c_orm_query_t *query, int index,
                                    int64_t *out_val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_col_slot_t *col = NULL;
  const unsigned char *buf = NULL;
  const char *endp = NULL;
  int64_t parsed64 = 0;
  c_orm_int64_t dec_parsed = 0;
  c_orm_error_t rc;

  if (!stmt || !out_val) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = ensure_col_fetched(stmt, index, &col);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (col->fetched_kind == ODBC_CELL_NULL) {
    *out_val = 0;
    return C_ORM_OK;
  }
  if (col->has_dec) {
    rc = c_orm_decimal_to_int64(&col->dec_val, C_ORM_ROUND_TRUNCATE,
                                &dec_parsed);
    if (rc != C_ORM_OK) {
      return rc;
    }
    *out_val = (int64_t)dec_parsed;
    return C_ORM_OK;
  }
  buf = ODBC_COL_ACTIVE_BUF(col);
  if (strchr((const char *)buf, '.') != NULL ||
      strchr((const char *)buf, 'e') != NULL ||
      strchr((const char *)buf, 'E') != NULL) {
    if (!c_orm_odbc_odbc_calc_parse_decimal_int64((const char *)buf, out_val)) {
      return C_ORM_ERROR_TYPE_MISMATCH;
    }
    return C_ORM_OK;
  }
  if (!c_orm_odbc_odbc_calc_parse_int64((const char *)buf, &endp, &parsed64)) {
    return C_ORM_ERROR_TYPE_MISMATCH;
  }
  while (*endp == ' ' || *endp == 0x09) {
    endp++;
  }
  if (*endp != '\0') {
    return C_ORM_ERROR_TYPE_MISMATCH;
  }
  *out_val = parsed64;
  return C_ORM_OK;
}

/**
 * @brief Retrieves a 32-bit signed integer from result column `index`
 * (0-based).
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_val Output 32-bit integer.
 * @return C_ORM_OK on success, or `C_ORM_ERROR_OVERFLOW` /
 * `C_ORM_ERROR_TYPE_MISMATCH`.
 */
static c_orm_error_t odbc_get_int32(c_orm_query_t *query, int index,
                                    int32_t *out_val) {
  int64_t v64 = 0;
  c_orm_error_t rc;
  if (!out_val) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = odbc_get_int64(query, index, &v64);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (v64 < ((int64_t)(-2147483647L - 1L)) || v64 > (int64_t)2147483647L) {
    return C_ORM_ERROR_OVERFLOW;
  }
  *out_val = (int32_t)v64;
  return C_ORM_OK;
}

/**
 * @brief Retrieves a double value from result column `index` (0-based).
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_val Output double value.
 * @return C_ORM_OK on success, or `C_ORM_ERROR_TYPE_MISMATCH`.
 */
static c_orm_error_t odbc_get_double(c_orm_query_t *query, int index,
                                     double *out_val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_col_slot_t *col = NULL;
  const unsigned char *buf = NULL;
  char *endp = NULL;
  double v;
  c_orm_error_t rc;

  if (!stmt || !out_val) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = ensure_col_fetched(stmt, index, &col);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (col->fetched_kind == ODBC_CELL_NULL) {
    *out_val = 0.0;
    return C_ORM_OK;
  }
  buf = ODBC_COL_ACTIVE_BUF(col);
  v = strtod((const char *)buf, &endp);
  if (endp == (const char *)buf) {
    return C_ORM_ERROR_TYPE_MISMATCH;
  }
  while (*endp == ' ' || *endp == 0x09) {
    endp++;
  }
  if (*endp != '\0') {
    return C_ORM_ERROR_TYPE_MISMATCH;
  }
  *out_val = v;
  return C_ORM_OK;
}

/**
 * @brief Retrieves an exact `c_orm_decimal_t` from result column `index`
 * (0-based), handling `SQL_C_NUMERIC`, string `DECIMAL`, and Db2 `DECFLOAT`.
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_val Output `c_orm_decimal_t`.
 * @return C_ORM_OK on success, or decimal syntax/overflow error (e.g. Db2
 * `DECFLOAT` `Infinity` / `NaN`).
 */
static c_orm_error_t odbc_get_decimal(c_orm_query_t *query, int index,
                                      c_orm_decimal_t *out_val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_col_slot_t *col = NULL;
  const unsigned char *buf = NULL;
  c_orm_error_t rc;

  if (!stmt || !out_val) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = ensure_col_fetched(stmt, index, &col);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (col->fetched_kind == ODBC_CELL_NULL) {
    return c_orm_decimal_zero(0, out_val);
  }
  if (col->has_dec) {
    *out_val = col->dec_val;
    return C_ORM_OK;
  }
  buf = ODBC_COL_ACTIVE_BUF(col);
  {
    const char *s = (const char *)buf;
    while (*s == ' ' || *s == 0x09) {
      s++;
    }
    if (*s == '+' || *s == '-') {
      s++;
    }
    if (c_orm_odbc_odbc_cmp_istarts_with(s, "Infinity", 8)) {
      return C_ORM_ERROR_DECIMAL_OVERFLOW;
    }
  }
  return c_orm_decimal_from_str((const char *)buf, out_val);
}

/**
 * @brief Retrieves a NUL-terminated UTF-8 string from result column `index`.
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_val Output pointer receiving borrowed string (valid until next
 * step/reset/finalize), or NULL if column is SQL NULL.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t odbc_get_string(c_orm_query_t *query, int index,
                                     const char **out_val) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_col_slot_t *col = NULL;
  c_orm_error_t rc;

  if (!stmt || !out_val) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = ensure_col_fetched(stmt, index, &col);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (col->fetched_kind == ODBC_CELL_NULL) {
    *out_val = NULL;
    return C_ORM_OK;
  }
  *out_val = (const char *)ODBC_COL_ACTIVE_BUF(col);
  return C_ORM_OK;
}

/**
 * @brief Retrieves raw binary bytes from result column `index` (0-based).
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_val Output pointer receiving borrowed byte buffer.
 * @param out_size Output byte length.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t odbc_get_blob(c_orm_query_t *query, int index,
                                   const void **out_val, size_t *out_size) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  c_orm_odbc_col_slot_t *col = NULL;
  c_orm_error_t rc;

  if (!stmt || !out_val || !out_size) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = ensure_col_fetched(stmt, index, &col);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (col->fetched_kind == ODBC_CELL_NULL) {
    *out_val = NULL;
    *out_size = 0;
    return C_ORM_OK;
  }
  *out_val = (const void *)ODBC_COL_ACTIVE_BUF(col);
  *out_size = col->byte_len;
  return C_ORM_OK;
}

/**
 * @brief Resets a prepared statement (closing cursor and clearing parameters)
 * for statement-cache reuse.
 * @param query Prepared statement handle.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t odbc_reset(c_orm_query_t *query) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  if (!stmt) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  stmt->conn->api->SQLFreeStmt(stmt->hstmt, C_ORM_SQL_CLOSE);
  stmt->conn->api->SQLFreeStmt(stmt->hstmt, C_ORM_SQL_RESET_PARAMS);
  c_orm_odbc_odbc_stmt_params_free(stmt);
  c_orm_odbc_odbc_row_cells_free(stmt);
  stmt->executed = 0;
  return C_ORM_OK;
}

/**
 * @brief Internal infallible statement teardown helper.
 * @param query Prepared statement handle.
 * @return C_ORM_OK.
 */
static c_orm_error_t odbc_stmt_free(c_orm_query_t *query) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  size_t pi;
  int i;
  if (!stmt) {
    return C_ORM_OK;
  }
  if (stmt->hstmt) {
    stmt->conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_STMT, stmt->hstmt);
    stmt->hstmt = C_ORM_SQL_NULL_HANDLE;
  }
  c_orm_odbc_odbc_stmt_params_free(stmt);
  for (pi = 0; pi < stmt->param_cap; pi++) {
    c_orm_system_free(stmt->params[pi]);
  }
  if (stmt->params) {
    c_orm_system_free((void *)stmt->params);
  }
  for (i = 0; i < stmt->col_cap; i++) {
    if (stmt->cols[i].heap_buf) {
      c_orm_system_free(stmt->cols[i].heap_buf);
    }
  }
  if (stmt->cols) {
    c_orm_system_free(stmt->cols);
  }
  c_orm_system_free(stmt->sql_text);
  c_orm_system_free(stmt);
  return C_ORM_OK;
}

/**
 * @brief Finalizes and frees a prepared ODBC/Db2 statement and all owned
 * buffers.
 * @param query Prepared statement handle.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t odbc_finalize(c_orm_query_t *query) {
  return odbc_stmt_free(query);
}

/**
 * @brief Returns the last diagnostic error message on `db`.
 * @param db Database connection handle.
 * @param out_message Output pointer receiving borrowed error string.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t odbc_get_last_error(c_orm_db_t *db,
                                         const char **out_message) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_error_t rc;
  if (!out_message) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_message = conn->last_error;
  return C_ORM_OK;
}

/**
 * @brief Returns the last multi-record diagnostic trace on `db`.
 * @param db Database connection handle.
 * @param out_trace Output pointer receiving borrowed trace string.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t odbc_get_last_trace(c_orm_db_t *db,
                                         const char **out_trace) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_error_t rc;
  if (!out_trace) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_trace = conn->last_trace;
  return C_ORM_OK;
}

/**
 * @brief Queries the last generated identity value on a generic ODBC session
 * (`SELECT @@IDENTITY`), returning `0` if unsupported by the backend.
 * @param db Database connection handle.
 * @param out_id Output 64-bit identity value.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t odbc_get_last_insert_rowid(c_orm_db_t *db,
                                                int64_t *out_id) {
  c_orm_query_t *q = NULL;
  int has_row = 0;
  int is_null = 1;
  int64_t val = 0;
  c_orm_error_t qrc;

  if (!db || !out_id) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_id = 0;
  qrc = odbc_prepare(db, "SELECT @@IDENTITY", &q);
  if (qrc != C_ORM_OK) {
    return (qrc == C_ORM_ERROR_MEMORY) ? qrc : C_ORM_OK;
  }
  qrc = odbc_step(q, &has_row);
  if (qrc != C_ORM_OK) {
    goto cleanup;
  }
  if (has_row) {
    qrc = odbc_is_null(q, 0, &is_null);
    if (qrc != C_ORM_OK) {
      goto cleanup;
    }
    if (!is_null) {
      qrc = odbc_get_int64(q, 0, &val);
      if (qrc == C_ORM_OK) {
        *out_id = val;
      }
    }
  }

cleanup:
  odbc_stmt_free(q);
  return (qrc == C_ORM_ERROR_MEMORY) ? qrc : C_ORM_OK;
}

/**
 * @brief Retrieves the number of columns in the result set of `query`.
 * @param query Prepared statement handle.
 * @param out_count Output column count.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t odbc_get_column_count(c_orm_query_t *query,
                                           int *out_count) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  if (!stmt || !out_count) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (!stmt->executed) {
    c_orm_error_t rc = describe_result_columns(stmt);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  *out_count = stmt->num_cols;
  return C_ORM_OK;
}

/**
 * @brief Retrieves the UTF-8 name of 0-based result column `index`.
 * @param query Prepared statement handle.
 * @param index 0-based column index.
 * @param out_name Output pointer receiving borrowed column name.
 * @return C_ORM_OK on success, or `C_ORM_ERROR_VALIDATION` if out of bounds.
 */
static c_orm_error_t odbc_get_column_name(c_orm_query_t *query, int index,
                                          const char **out_name) {
  c_orm_odbc_stmt_t *stmt = (c_orm_odbc_stmt_t *)query;
  if (!stmt || !out_name) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (!stmt->executed) {
    c_orm_error_t rc = describe_result_columns(stmt);
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  if (index < 0 || index >= stmt->num_cols) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_name = stmt->cols[index].name;
  return C_ORM_OK;
}

/** @brief Static Generic ODBC virtual method table. */
const c_orm_driver_vtable_t c_orm_odbc_g_odbc_vtable = {
    c_orm_odbc_connect,
    c_orm_odbc_odbc_disconnect,
    odbc_prepare,
    odbc_bind_int32,
    odbc_bind_int64,
    odbc_bind_double,
    odbc_bind_string,
    odbc_bind_blob,
    odbc_bind_null,
    odbc_step,
    odbc_get_int32,
    odbc_get_int64,
    odbc_get_double,
    odbc_get_string,
    odbc_get_blob,
    odbc_is_null,
    odbc_finalize,
    odbc_reset,
    odbc_get_last_error,
    odbc_get_last_trace,
    odbc_get_last_insert_rowid,
    odbc_get_column_count,
    odbc_get_column_name,
    odbc_bind_decimal,
    odbc_get_decimal};

C_ORM_EXPORT c_orm_error_t
c_orm_odbc_get_vtable(const c_orm_driver_vtable_t **out_vtable) {
  if (!out_vtable) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_vtable = &c_orm_odbc_g_odbc_vtable;
  return C_ORM_OK;
}
