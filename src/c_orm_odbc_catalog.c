/**
 * @file c_orm_odbc_catalog.c
 * @brief Generic ODBC 3.52 connection bootstrap, transactions, catalog
 * introspection, and array batch execution.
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
/* clang-format on */

/**
 * @brief Bootstraps an ODBC 3.52 or IBM Db2 CLI connection handle over a
 * resolved `c_orm_odbc_api_t` function table.
 *
 * @param api Resolved ODBC / Db2 CLI function pointer table.
 * @param conn_str Semicolon-delimited ODBC connection string.
 * @param driver_name Logical driver tag (`"odbc"` or `"db2"`).
 * @param vtable_override Optional custom vtable override (NULL uses Generic
 * ODBC vtable).
 * @param login_timeout_sec Login timeout in seconds (`<= 0` leaves driver
 * default).
 * @param autocommit Initial autocommit setting (`1` = enabled, `0` = manual).
 * @param prefer_wide Non-zero to prefer wide UTF-16 (`*W`) ODBC entry points.
 * @param out_db Output pointer receiving newly connected database handle.
 * @return C_ORM_OK on success, or mapped diagnostic/connection error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_odbc_connect_raw(
    const c_orm_odbc_api_t *api, const char *conn_str, const char *driver_name,
    const c_orm_driver_vtable_t *vtable_override, int login_timeout_sec,
    int autocommit, int prefer_wide, c_orm_db_t **out_db) {
  c_orm_db_t *db = NULL;
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlhandle_t henv = C_ORM_SQL_NULL_HANDLE;
  c_orm_sqlhandle_t hdbc = C_ORM_SQL_NULL_HANDLE;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  if (!api || !conn_str || !driver_name || !out_db) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_db = NULL;

  rc = c_orm_system_calloc(1, sizeof(c_orm_db_t), (void **)&db);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_system_calloc(1, sizeof(c_orm_odbc_conn_t), (void **)&conn);
  if (rc != C_ORM_OK) {
    goto connect_fail;
  }

  conn->magic = C_ORM_ODBC_CONN_MAGIC;
  conn->api = api;
  conn->prefer_wide = prefer_wide ? 1 : 0;
  conn->base_autocommit = autocommit ? 1 : 0;
  conn->in_tx = 0;
  db->vtable = vtable_override ? vtable_override : &c_orm_odbc_g_odbc_vtable;
  db->driver_data = conn;
  db->driver_name = driver_name;

  rc = C_ORM_STRCPY(conn->last_sqlstate, sizeof(conn->last_sqlstate), "00000");
  if (rc != C_ORM_OK) {
    goto connect_fail;
  }

  sret =
      api->SQLAllocHandle(C_ORM_SQL_HANDLE_ENV, C_ORM_SQL_NULL_HANDLE, &henv);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = C_ORM_ERROR_CONNECTION;
    goto connect_fail;
  }
  conn->henv = henv;

  sret = api->SQLSetEnvAttr(henv, C_ORM_SQL_ATTR_ODBC_VERSION,
                            (c_orm_sqlpointer_t)(size_t)C_ORM_SQL_OV_ODBC3,
                            C_ORM_SQL_IS_UINTEGER);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_odbc_harvest_and_disconnect(
        db, C_ORM_SQL_HANDLE_ENV, henv, 0, "SQLSetEnvAttr(ODBC3)",
        C_ORM_ERROR_CONNECTION);
  }

  sret = api->SQLAllocHandle(C_ORM_SQL_HANDLE_DBC, henv, &hdbc);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_odbc_harvest_and_disconnect(
        db, C_ORM_SQL_HANDLE_ENV, henv, 0, "SQLAllocHandle(DBC)",
        C_ORM_ERROR_CONNECTION);
  }
  conn->hdbc = hdbc;

  if (login_timeout_sec > 0 && api->SQLSetConnectAttr) {
    api->SQLSetConnectAttr(hdbc, C_ORM_SQL_ATTR_LOGIN_TIMEOUT,
                           (c_orm_sqlpointer_t)(size_t)login_timeout_sec,
                           C_ORM_SQL_IS_UINTEGER);
  }

  if (api->SQLSetConnectAttr) {
    size_t ac_val = conn->base_autocommit ? C_ORM_SQL_AUTOCOMMIT_ON
                                          : C_ORM_SQL_AUTOCOMMIT_OFF;
    api->SQLSetConnectAttr(hdbc, C_ORM_SQL_ATTR_AUTOCOMMIT,
                           (c_orm_sqlpointer_t)ac_val, C_ORM_SQL_IS_UINTEGER);
  }

  if (conn->prefer_wide && api->SQLDriverConnectW) {
    size_t clen = strlen(conn_str);
    c_orm_sqlwchar_t *wconn = NULL;
    size_t wunits = 0;
    c_orm_sqlsmallint_t out_len = 0;
    rc = c_orm_system_malloc((clen + 1) * sizeof(c_orm_sqlwchar_t),
                             (void **)&wconn);
    if (rc != C_ORM_OK) {
      goto connect_fail;
    }
    rc = c_orm_utf8_to_utf16(conn_str, clen, 0, wconn, clen + 1, &wunits);
    if (rc != C_ORM_OK) {
      c_orm_system_free(wconn);
      goto connect_fail;
    }
    sret =
        api->SQLDriverConnectW(hdbc, NULL, wconn, (c_orm_sqlsmallint_t)wunits,
                               NULL, 0, &out_len, C_ORM_SQL_DRIVER_NOPROMPT);
    c_orm_system_free(wconn);
  } else if (api->SQLDriverConnect) {
    c_orm_sqlsmallint_t out_len = 0;
    char *conn_mut = NULL;
    rc = c_orm_strdup(conn_str, &conn_mut);
    if (rc != C_ORM_OK) {
      goto connect_fail;
    }
    sret = api->SQLDriverConnect(hdbc, NULL, (c_orm_sqlchar_t *)conn_mut,
                                 C_ORM_SQL_NTS, NULL, 0, &out_len,
                                 C_ORM_SQL_DRIVER_NOPROMPT);
    c_orm_system_free(conn_mut);
  } else if (api->SQLConnect) {
    char *conn_mut = NULL;
    rc = c_orm_strdup(conn_str, &conn_mut);
    if (rc != C_ORM_OK) {
      goto connect_fail;
    }
    sret = api->SQLConnect(hdbc, (c_orm_sqlchar_t *)conn_mut, C_ORM_SQL_NTS,
                           NULL, 0, NULL, 0);
    c_orm_system_free(conn_mut);
  } else {
    rc = C_ORM_ERROR_DRIVER_LOAD;
    goto connect_fail;
  }

  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_odbc_harvest_and_disconnect(db, C_ORM_SQL_HANDLE_DBC,
                                                  hdbc, 1, "SQLDriverConnect",
                                                  C_ORM_ERROR_CONNECTION);
  }
  conn->connected = 1;

  *out_db = db;
  return C_ORM_OK;

connect_fail:
  c_orm_odbc_odbc_conn_and_db_free(db);
  return rc;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_connect(const char *url,
                                              c_orm_db_t **out_db) {
  const c_orm_odbc_api_t *api = NULL;
  char conn_str[2048];
  int login_timeout = 0;
  int autocommit = 1;
  int prefer_wide = 0;
  c_orm_error_t rc;

  if (!url || !out_db) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_db = NULL;

  rc = c_orm_odbc_build_conn_string(url, conn_str, sizeof(conn_str),
                                    &login_timeout, &autocommit);
  if (rc != C_ORM_OK) {
    return rc;
  }

  rc = c_orm_odbc_load_driver_manager(&api);
  if (rc != C_ORM_OK) {
    return rc;
  }

#if defined(UNICODE) || defined(_UNICODE)
  prefer_wide = (api->SQLDriverConnectW != NULL) ? 1 : 0;
#else
  prefer_wide = 0;
#endif

  return c_orm_odbc_connect_raw(api, conn_str, "odbc",
                                &c_orm_odbc_g_odbc_vtable, login_timeout,
                                autocommit, prefer_wide, out_db);
}

C_ORM_EXPORT c_orm_error_t
c_orm_odbc_set_isolation(c_orm_db_t *db, unsigned long txn_isolation_mask) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (txn_isolation_mask != C_ORM_SQL_TXN_READ_UNCOMMITTED &&
      txn_isolation_mask != C_ORM_SQL_TXN_READ_COMMITTED &&
      txn_isolation_mask != C_ORM_SQL_TXN_REPEATABLE_READ &&
      txn_isolation_mask != C_ORM_SQL_TXN_SERIALIZABLE) {
    return C_ORM_ERROR_VALIDATION;
  }
  if (!conn->api->SQLSetConnectAttr) {
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }
  sret = conn->api->SQLSetConnectAttr(
      conn->hdbc, C_ORM_SQL_ATTR_TXN_ISOLATION,
      (c_orm_sqlpointer_t)(size_t)txn_isolation_mask, C_ORM_SQL_IS_UINTEGER);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                   "SQLSetConnectAttr(TXN_ISOLATION)",
                                   C_ORM_ERROR_ODBC_DIAG);
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_begin_transaction(c_orm_db_t *db) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!conn->api->SQLSetConnectAttr) {
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }
  sret = conn->api->SQLSetConnectAttr(
      conn->hdbc, C_ORM_SQL_ATTR_AUTOCOMMIT,
      (c_orm_sqlpointer_t)(size_t)C_ORM_SQL_AUTOCOMMIT_OFF,
      C_ORM_SQL_IS_UINTEGER);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                   "SQLSetConnectAttr(AUTOCOMMIT_OFF)",
                                   C_ORM_ERROR_ODBC_DIAG);
  }
  conn->in_tx = 1;
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_commit(c_orm_db_t *db) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  sret =
      conn->api->SQLEndTran(C_ORM_SQL_HANDLE_DBC, conn->hdbc, C_ORM_SQL_COMMIT);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                   "SQLEndTran(COMMIT)", C_ORM_ERROR_ODBC_DIAG);
  }
  conn->in_tx = 0;
  if (conn->base_autocommit && conn->api->SQLSetConnectAttr) {
    conn->api->SQLSetConnectAttr(
        conn->hdbc, C_ORM_SQL_ATTR_AUTOCOMMIT,
        (c_orm_sqlpointer_t)(size_t)C_ORM_SQL_AUTOCOMMIT_ON,
        C_ORM_SQL_IS_UINTEGER);
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_rollback(c_orm_db_t *db) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlreturn_t sret;
  c_orm_error_t rc;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  sret = conn->api->SQLEndTran(C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                               C_ORM_SQL_ROLLBACK);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                   "SQLEndTran(ROLLBACK)",
                                   C_ORM_ERROR_ODBC_DIAG);
  }
  conn->in_tx = 0;
  if (conn->base_autocommit && conn->api->SQLSetConnectAttr) {
    conn->api->SQLSetConnectAttr(
        conn->hdbc, C_ORM_SQL_ATTR_AUTOCOMMIT,
        (c_orm_sqlpointer_t)(size_t)C_ORM_SQL_AUTOCOMMIT_ON,
        C_ORM_SQL_IS_UINTEGER);
  }
  return C_ORM_OK;
}

/**
 * @brief Internal infallible helper to release string list allocations.
 * @param tables Array of strings.
 * @param count Number of strings.
 * @return C_ORM_OK.
 */
static c_orm_error_t odbc_string_list_free(char **tables, size_t count) {
  size_t i;
  if (!tables) {
    return C_ORM_OK;
  }
  for (i = 0; i < count; i++) {
    c_orm_system_free(tables[i]);
  }
  c_orm_system_free(tables);
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_free_string_list(char **tables,
                                                       size_t count) {
  if (!tables) {
    return C_ORM_OK;
  }
  {
    size_t i;
    for (i = 0; i < count; i++) {
      c_orm_system_free(tables[i]);
    }
  }
  return c_orm_system_free(tables);
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_list_tables(c_orm_db_t *db,
                                                  const char *schema_pattern,
                                                  char ***out_tables,
                                                  size_t *out_count) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlhandle_t hstmt = C_ORM_SQL_NULL_HANDLE;
  c_orm_sqlreturn_t sret;
  char **list = NULL;
  size_t count = 0;
  size_t cap = 0;
  c_orm_error_t rc;

  if (!out_tables || !out_count) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_tables = NULL;
  *out_count = 0;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!conn->api->SQLTables) {
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }

  sret = conn->api->SQLAllocHandle(C_ORM_SQL_HANDLE_STMT, conn->hdbc, &hstmt);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                   "SQLAllocHandle(SQLTables)",
                                   C_ORM_ERROR_ODBC_DIAG);
  }

  {
    c_orm_sqlchar_t table_type_buf[8];
    char *schema_mut = NULL;
    memcpy(table_type_buf, "TABLE", 6);
    if (schema_pattern) {
      rc = c_orm_strdup(schema_pattern, &schema_mut);
      if (rc != C_ORM_OK) {
        goto tables_err;
      }
    }
    sret = conn->api->SQLTables(hstmt, NULL, 0, (c_orm_sqlchar_t *)schema_mut,
                                schema_mut ? C_ORM_SQL_NTS : 0, NULL, 0,
                                table_type_buf, C_ORM_SQL_NTS);
    c_orm_system_free(schema_mut);
  }
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_STMT, hstmt, "SQLTables",
                                 C_ORM_ERROR_ODBC_DIAG);
    goto tables_err;
  }

  for (;;) {
    char tname[256];
    c_orm_sqllen_t ind = 0;
    sret = conn->api->SQLFetch(hstmt);
    if (sret == C_ORM_SQL_NO_DATA) {
      break;
    }
    if (!C_ORM_SQL_SUCCEEDED(sret)) {
      rc =
          c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_STMT, hstmt,
                                  "SQLFetch(SQLTables)", C_ORM_ERROR_ODBC_DIAG);
      goto tables_err;
    }
    memset(tname, 0, sizeof(tname));
    /* ODBC SQLTables column 3 is TABLE_NAME */
    sret = conn->api->SQLGetData(hstmt, 3, C_ORM_SQL_C_CHAR, tname,
                                 (c_orm_sqllen_t)sizeof(tname), &ind);
    if (C_ORM_SQL_SUCCEEDED(sret) && ind != C_ORM_SQL_NULL_DATA &&
        tname[0] != '\0') {
      char *dup = NULL;
      if (count >= cap) {
        size_t new_cap = cap == 0 ? 8 : (cap * 2);
        char **grown = NULL;
        rc = c_orm_system_realloc(list, new_cap * sizeof(char *),
                                  (void **)&grown);
        if (rc != C_ORM_OK) {
          goto tables_err;
        }
        list = grown;
        cap = new_cap;
      }
      rc = c_orm_strdup(tname, &dup);
      if (rc != C_ORM_OK) {
        goto tables_err;
      }
      list[count++] = dup;
    }
  }

  conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_STMT, hstmt);
  *out_tables = list;
  *out_count = count;
  return C_ORM_OK;

tables_err:
  conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_STMT, hstmt);
  odbc_string_list_free(list, count);
  return rc;
}

/**
 * @brief Internal infallible helper to release column list allocations.
 * @param cols Array of column descriptors.
 * @param count Number of descriptors.
 * @return C_ORM_OK.
 */
static c_orm_error_t odbc_column_list_free(c_orm_odbc_column_info_t *cols,
                                           size_t count) {
  size_t i;
  if (!cols) {
    return C_ORM_OK;
  }
  for (i = 0; i < count; ++i) {
    c_orm_system_free(cols[i].name);
    c_orm_system_free(cols[i].type_name);
  }
  c_orm_system_free(cols);
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t
c_orm_odbc_free_column_list(c_orm_odbc_column_info_t *cols, size_t count) {
  return odbc_column_list_free(cols, count);
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_list_columns(
    c_orm_db_t *db, const char *schema_name, const char *table_name,
    c_orm_odbc_column_info_t **out_cols, size_t *out_count) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlhandle_t hstmt = C_ORM_SQL_NULL_HANDLE;
  c_orm_sqlreturn_t sret;
  c_orm_odbc_column_info_t *list = NULL;
  size_t count = 0;
  size_t cap = 0;
  c_orm_error_t rc;

  if (!db || !table_name || !out_cols || !out_count) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (table_name[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_cols = NULL;
  *out_count = 0;

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!conn->api->SQLColumns) {
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }

  sret = conn->api->SQLAllocHandle(C_ORM_SQL_HANDLE_STMT, conn->hdbc, &hstmt);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                   "SQLAllocHandle(SQLColumns)",
                                   C_ORM_ERROR_SQL);
  }

  sret = conn->api->SQLColumns(
      hstmt, NULL, 0,
      schema_name ? (c_orm_sqlchar_t *)(size_t)schema_name : NULL,
      (c_orm_sqlsmallint_t)(schema_name ? C_ORM_SQL_NTS : 0),
      (c_orm_sqlchar_t *)(size_t)table_name, C_ORM_SQL_NTS, NULL, 0);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_STMT, hstmt, "SQLColumns",
                                 C_ORM_ERROR_SQL);
    goto cols_err;
  }

  for (;;) {
    char cname[256];
    char tname[128];
    char nul_str[16];
    c_orm_sqlinteger_t col_sz = 0;
    c_orm_sqlsmallint_t dec_dig = 0;
    c_orm_sqllen_t ind = 0;

    sret = conn->api->SQLFetch(hstmt);
    if (sret == C_ORM_SQL_NO_DATA) {
      break;
    }
    if (!C_ORM_SQL_SUCCEEDED(sret)) {
      rc = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_STMT, hstmt,
                                   "SQLFetch(SQLColumns)", C_ORM_ERROR_STEP);
      goto cols_err;
    }

    cname[0] = '\0';
    tname[0] = '\0';
    nul_str[0] = '\0';
    sret = conn->api->SQLGetData(hstmt, 4, C_ORM_SQL_C_CHAR, cname,
                                 (c_orm_sqllen_t)sizeof(cname), &ind);
    if (!C_ORM_SQL_SUCCEEDED(sret) || ind == C_ORM_SQL_NULL_DATA ||
        cname[0] == '\0') {
      continue;
    }
    conn->api->SQLGetData(hstmt, 6, C_ORM_SQL_C_CHAR, tname,
                          (c_orm_sqllen_t)sizeof(tname), &ind);
    if (ind == C_ORM_SQL_NULL_DATA || tname[0] == '\0') {
      rc = C_ORM_STRCPY(tname, sizeof(tname), "VARCHAR");
      if (rc != C_ORM_OK) {
        goto cols_err;
      }
    }
    ind = 0;
    conn->api->SQLGetData(hstmt, 7, C_ORM_SQL_C_SLONG, &col_sz,
                          (c_orm_sqllen_t)sizeof(col_sz), &ind);
    if (ind == C_ORM_SQL_NULL_DATA) {
      col_sz = 0;
    }
    ind = 0;
    conn->api->SQLGetData(hstmt, 9, C_ORM_SQL_C_SSHORT, &dec_dig,
                          (c_orm_sqllen_t)sizeof(dec_dig), &ind);
    if (ind == C_ORM_SQL_NULL_DATA) {
      dec_dig = 0;
    }
    ind = 0;
    conn->api->SQLGetData(hstmt, 18, C_ORM_SQL_C_CHAR, nul_str,
                          (c_orm_sqllen_t)sizeof(nul_str), &ind);

    if (count >= cap) {
      size_t new_cap = cap == 0 ? 8 : cap * 2;
      c_orm_odbc_column_info_t *grown = NULL;
      rc = c_orm_system_realloc(
          list, new_cap * sizeof(c_orm_odbc_column_info_t), (void **)&grown);
      if (rc != C_ORM_OK) {
        goto cols_err;
      }
      list = grown;
      cap = new_cap;
    }

    memset(&list[count], 0, sizeof(c_orm_odbc_column_info_t));
    rc = c_orm_strdup(cname, &list[count].name);
    if (rc != C_ORM_OK) {
      goto cols_err;
    }
    rc = c_orm_strdup(tname, &list[count].type_name);
    if (rc != C_ORM_OK) {
      c_orm_system_free(list[count].name);
      goto cols_err;
    }
    list[count].column_size = (int)col_sz;
    list[count].decimal_digits = (int)dec_dig;
    list[count].is_nullable = (strcmp(nul_str, "NO") == 0) ? 0 : 1;
    count++;
  }

  conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_STMT, hstmt);
  *out_cols = list;
  *out_count = count;
  return C_ORM_OK;

cols_err:
  conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_STMT, hstmt);
  odbc_column_list_free(list, count);
  return rc;
}

/**
 * @brief Internal infallible helper to release columnar batch arrays.
 * @param col_count Number of columns.
 * @param col_bufs Column value buffers.
 * @param col_inds Column indicator arrays.
 * @param status_arr Parameter status array.
 * @return C_ORM_OK.
 */
static c_orm_error_t odbc_batch_buffers_free(size_t col_count, void **col_bufs,
                                             c_orm_sqllen_t **col_inds,
                                             c_orm_sqlusmallint_t *status_arr) {
  size_t c;
  if (col_bufs) {
    for (c = 0; c < col_count; c++) {
      if (col_bufs[c]) {
        c_orm_system_free(col_bufs[c]);
      }
    }
    c_orm_system_free(col_bufs);
  }
  if (col_inds) {
    for (c = 0; c < col_count; c++) {
      if (col_inds[c]) {
        c_orm_system_free(col_inds[c]);
      }
    }
    c_orm_system_free(col_inds);
  }
  if (status_arr) {
    c_orm_system_free(status_arr);
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_odbc_execute_batch(
    c_orm_db_t *db, const char *sql, size_t row_count, size_t col_count,
    const c_orm_type_t *col_types, const void *const *col_arrays,
    size_t *out_rows_processed) {
  c_orm_odbc_conn_t *conn = NULL;
  c_orm_sqlhandle_t hstmt = C_ORM_SQL_NULL_HANDLE;
  c_orm_sqlreturn_t sret;
  c_orm_sqlulen_t processed = 0;
  c_orm_sqlusmallint_t *status_arr = NULL;
  void **col_bufs = NULL;
  c_orm_sqllen_t **col_inds = NULL;
  size_t c;
  size_t r;
  c_orm_error_t rc = C_ORM_OK;

  if (!db || !sql || !col_types || !col_arrays) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  if (row_count == 0 || col_count == 0) {
    return C_ORM_ERROR_VALIDATION;
  }
  if (out_rows_processed) {
    *out_rows_processed = 0;
  }

  rc = c_orm_odbc_extract_odbc_conn(db, &conn);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!conn->api->SQLSetStmtAttr) {
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }

  sret = conn->api->SQLAllocHandle(C_ORM_SQL_HANDLE_STMT, conn->hdbc, &hstmt);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    return c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, conn->hdbc,
                                   "SQLAllocHandle(batch)", C_ORM_ERROR_SQL);
  }

  rc = c_orm_system_calloc(row_count, sizeof(c_orm_sqlusmallint_t),
                           (void **)&status_arr);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_system_calloc(col_count, sizeof(void *), (void **)&col_bufs);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_system_calloc(col_count, sizeof(c_orm_sqllen_t *),
                           (void **)&col_inds);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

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
    sret = conn->api->SQLPrepareW(hstmt, wsql, (c_orm_sqlinteger_t)wunits);
    c_orm_system_free(wsql);
  } else if (conn->api->SQLPrepare) {
    char *sql_mut = NULL;
    rc = c_orm_strdup(sql, &sql_mut);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    sret =
        conn->api->SQLPrepare(hstmt, (c_orm_sqlchar_t *)sql_mut, C_ORM_SQL_NTS);
    c_orm_system_free(sql_mut);
  } else {
    rc = C_ORM_ERROR_DRIVER_LOAD;
    goto cleanup;
  }
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = c_orm_odbc_odbc_harvest_and_free_stmt(db, hstmt, "SQLPrepare(batch)",
                                               C_ORM_ERROR_SQL);
    hstmt = C_ORM_SQL_NULL_HANDLE;
    goto cleanup;
  }

  sret = conn->api->SQLSetStmtAttr(hstmt, C_ORM_SQL_ATTR_PARAMSET_SIZE,
                                   (c_orm_sqlpointer_t)row_count,
                                   C_ORM_SQL_IS_UINTEGER);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = c_orm_odbc_odbc_harvest_and_free_stmt(
        db, hstmt, "SQLSetStmtAttr(PARAMSET_SIZE)", C_ORM_ERROR_BIND);
    hstmt = C_ORM_SQL_NULL_HANDLE;
    goto cleanup;
  }
  conn->api->SQLSetStmtAttr(hstmt, C_ORM_SQL_ATTR_PARAMS_PROCESSED_PTR,
                            (c_orm_sqlpointer_t)&processed,
                            C_ORM_SQL_IS_POINTER);
  conn->api->SQLSetStmtAttr(hstmt, C_ORM_SQL_ATTR_PARAM_STATUS_PTR,
                            (c_orm_sqlpointer_t)status_arr,
                            C_ORM_SQL_IS_POINTER);

  for (c = 0; c < col_count; c++) {
    if (!col_arrays[c]) {
      rc = C_ORM_ERROR_NULL_POINTER;
      goto cleanup;
    }
    rc = c_orm_system_calloc(row_count, sizeof(c_orm_sqllen_t),
                             (void **)&col_inds[c]);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }

    if (col_types[c] == C_ORM_TYPE_INT32) {
      rc = c_orm_system_malloc(row_count * sizeof(int32_t), &col_bufs[c]);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      memcpy(col_bufs[c], col_arrays[c], row_count * sizeof(int32_t));
      for (r = 0; r < row_count; r++) {
        col_inds[c][r] = (c_orm_sqllen_t)sizeof(int32_t);
      }
      sret = conn->api->SQLBindParameter(
          hstmt, (c_orm_sqlusmallint_t)(c + 1), C_ORM_SQL_PARAM_INPUT,
          C_ORM_SQL_C_SLONG, C_ORM_SQL_INTEGER, 10, 0, col_bufs[c],
          (c_orm_sqllen_t)sizeof(int32_t), col_inds[c]);
    } else if (col_types[c] == C_ORM_TYPE_INT64) {
      rc = c_orm_system_malloc(row_count * sizeof(int64_t), &col_bufs[c]);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      memcpy(col_bufs[c], col_arrays[c], row_count * sizeof(int64_t));
      for (r = 0; r < row_count; r++) {
        col_inds[c][r] = (c_orm_sqllen_t)sizeof(int64_t);
      }
      sret = conn->api->SQLBindParameter(
          hstmt, (c_orm_sqlusmallint_t)(c + 1), C_ORM_SQL_PARAM_INPUT,
          C_ORM_SQL_C_SBIGINT, C_ORM_SQL_BIGINT, 19, 0, col_bufs[c],
          (c_orm_sqllen_t)sizeof(int64_t), col_inds[c]);
    } else if (col_types[c] == C_ORM_TYPE_DOUBLE) {
      rc = c_orm_system_malloc(row_count * sizeof(double), &col_bufs[c]);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      memcpy(col_bufs[c], col_arrays[c], row_count * sizeof(double));
      for (r = 0; r < row_count; r++) {
        col_inds[c][r] = (c_orm_sqllen_t)sizeof(double);
      }
      sret = conn->api->SQLBindParameter(
          hstmt, (c_orm_sqlusmallint_t)(c + 1), C_ORM_SQL_PARAM_INPUT,
          C_ORM_SQL_C_DOUBLE, C_ORM_SQL_DOUBLE, 15, 0, col_bufs[c],
          (c_orm_sqllen_t)sizeof(double), col_inds[c]);
    } else if (col_types[c] == C_ORM_TYPE_STRING) {
      const char *const *strs = (const char *const *)col_arrays[c];
      size_t max_len = 1;
      size_t stride;
      char *flat = NULL;
      for (r = 0; r < row_count; r++) {
        if (strs[r]) {
          size_t sl = strlen(strs[r]);
          if (sl > max_len) {
            max_len = sl;
          }
        }
      }
      stride = max_len + 1;
      rc = c_orm_system_calloc(row_count, stride, (void **)&flat);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      col_bufs[c] = flat;
      for (r = 0; r < row_count; r++) {
        if (!strs[r]) {
          col_inds[c][r] = C_ORM_SQL_NULL_DATA;
        } else {
          size_t sl = strlen(strs[r]);
          memcpy(flat + r * stride, strs[r], sl + 1);
          col_inds[c][r] = (c_orm_sqllen_t)sl;
        }
      }
      sret = conn->api->SQLBindParameter(
          hstmt, (c_orm_sqlusmallint_t)(c + 1), C_ORM_SQL_PARAM_INPUT,
          C_ORM_SQL_C_CHAR, C_ORM_SQL_VARCHAR, (c_orm_sqlulen_t)max_len, 0,
          flat, (c_orm_sqllen_t)stride, col_inds[c]);
    } else if (col_types[c] == C_ORM_TYPE_DECIMAL) {
      const c_orm_decimal_t *decs = (const c_orm_decimal_t *)col_arrays[c];
      char *flat = NULL;
      size_t stride = 48;
      rc = c_orm_system_calloc(row_count, stride, (void **)&flat);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      col_bufs[c] = flat;
      for (r = 0; r < row_count; r++) {
        size_t sl = 0;
        rc = c_orm_decimal_to_str(&decs[r], flat + r * stride, stride, &sl);
        if (rc != C_ORM_OK) {
          goto cleanup;
        }
        col_inds[c][r] = (c_orm_sqllen_t)sl;
      }
      sret = conn->api->SQLBindParameter(
          hstmt, (c_orm_sqlusmallint_t)(c + 1), C_ORM_SQL_PARAM_INPUT,
          C_ORM_SQL_C_CHAR, C_ORM_SQL_DECIMAL, 38,
          (c_orm_sqlsmallint_t)decs[0].scale, flat, (c_orm_sqllen_t)stride,
          col_inds[c]);
    } else {
      rc = C_ORM_ERROR_VALIDATION;
      goto cleanup;
    }

    if (!C_ORM_SQL_SUCCEEDED(sret)) {
      rc = c_orm_odbc_odbc_harvest_and_free_stmt(
          db, hstmt, "SQLBindParameter(batch)", C_ORM_ERROR_BIND);
      hstmt = C_ORM_SQL_NULL_HANDLE;
      goto cleanup;
    }
  }

  sret = conn->api->SQLExecute(hstmt);
  if (!C_ORM_SQL_SUCCEEDED(sret)) {
    rc = c_orm_odbc_odbc_harvest_and_free_stmt(db, hstmt, "SQLExecute(batch)",
                                               C_ORM_ERROR_STEP);
    hstmt = C_ORM_SQL_NULL_HANDLE;
    goto cleanup;
  }

  if (out_rows_processed) {
    *out_rows_processed = processed > 0 ? (size_t)processed : row_count;
  }

cleanup:
  if (hstmt) {
    conn->api->SQLFreeHandle(C_ORM_SQL_HANDLE_STMT, hstmt);
  }
  odbc_batch_buffers_free(col_count, col_bufs, col_inds, status_arr);
  return rc;
}
