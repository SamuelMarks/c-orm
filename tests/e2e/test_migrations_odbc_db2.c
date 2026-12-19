/**
 * @file test_migrations_odbc_db2.c
 * @brief Generic ODBC and IBM Db2 migration dialect, catalog introspection, and
 * directory tests.
 */

/* clang-format off */
#include "test_migrations_common.h"
/* clang-format on */

static int g_mig_cat_mode = 0;
static int g_mig_cat_row = 0;
static int g_mig_cat_total = 2;
static int g_mig_fail_op = 0;
static int g_mig_dummy = 1;

/**
 * @brief Mock SQLAllocHandle for migration ODBC/Db2 tests.
 * @param t Handle type.
 * @param i Input parent handle.
 * @param o Output handle pointer.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_AllocHandle(
    c_orm_sqlsmallint_t t, c_orm_sqlhandle_t i, c_orm_sqlhandle_t *o) {
  (void)t;
  (void)i;
  *o = &g_mig_dummy;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFreeHandle for migration ODBC/Db2 tests.
 * @param t Handle type.
 * @param h Handle to free.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_FreeHandle(c_orm_sqlsmallint_t t,
                                                          c_orm_sqlhandle_t h) {
  (void)t;
  (void)h;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLSetEnvAttr for migration ODBC/Db2 tests.
 * @param h Environment handle.
 * @param a Attribute ID.
 * @param v Attribute value.
 * @param l Attribute length.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
MigOdbc_SetEnvAttr(c_orm_sqlhenv_t h, c_orm_sqlinteger_t a,
                   c_orm_sqlpointer_t v, c_orm_sqlinteger_t l) {
  (void)h;
  (void)a;
  (void)v;
  (void)l;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLSetConnectAttr for migration ODBC/Db2 tests.
 * @param h Connection handle.
 * @param a Attribute ID.
 * @param v Attribute value.
 * @param l Attribute length.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_ERROR.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
MigOdbc_SetConnectAttr(c_orm_sqlhdbc_t h, c_orm_sqlinteger_t a,
                       c_orm_sqlpointer_t v, c_orm_sqlinteger_t l) {
  (void)h;
  (void)a;
  (void)v;
  (void)l;
  return g_mig_fail_op == 10 ? C_ORM_SQL_ERROR : C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDriverConnect for migration ODBC/Db2 tests.
 * @param h Connection handle.
 * @param w Window handle.
 * @param in Input connection string.
 * @param l1 Input length.
 * @param out Output buffer.
 * @param cap Output capacity.
 * @param l2 Output length pointer.
 * @param d Driver completion mode.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_DriverConnect(
    c_orm_sqlhdbc_t h, c_orm_sqlhwnd_t w, c_orm_sqlchar_t *in,
    c_orm_sqlsmallint_t l1, c_orm_sqlchar_t *out, c_orm_sqlsmallint_t cap,
    c_orm_sqlsmallint_t *l2, c_orm_sqlusmallint_t d) {
  (void)h;
  (void)w;
  (void)in;
  (void)l1;
  (void)out;
  (void)cap;
  (void)d;
  *l2 = 0;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDisconnect for migration ODBC/Db2 tests.
 * @param h Connection handle.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_Disconnect(c_orm_sqlhdbc_t h) {
  (void)h;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLEndTran for migration ODBC/Db2 tests.
 * @param t Handle type.
 * @param h Handle.
 * @param c Commit or rollback completion code.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_ERROR.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_EndTran(c_orm_sqlsmallint_t t,
                                                       c_orm_sqlhandle_t h,
                                                       c_orm_sqlsmallint_t c) {
  (void)t;
  (void)h;
  (void)c;
  return (g_mig_fail_op == 11 || g_mig_fail_op == 12) ? C_ORM_SQL_ERROR
                                                      : C_ORM_SQL_SUCCESS;
}
static int g_mig_is_applied_q = 0;

/**
 * @brief Mock SQLPrepare for migration ODBC/Db2 tests.
 * @param h Statement handle.
 * @param s SQL text.
 * @param l SQL length.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_ERROR.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_Prepare(c_orm_sqlhstmt_t h,
                                                       c_orm_sqlchar_t *s,
                                                       c_orm_sqlinteger_t l) {
  (void)h;
  (void)l;
  g_mig_is_applied_q =
      (strstr((const char *)s, "SELECT version, name, hash") != NULL) ? 1 : 0;
  if ((g_mig_fail_op == 12 || g_mig_fail_op == 13) &&
      strstr((const char *)s, "LOCK TABLE") != NULL) {
    return C_ORM_SQL_ERROR;
  }
  if (g_mig_fail_op == 14) {
    return C_ORM_SQL_ERROR;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLExecute for migration ODBC/Db2 tests.
 * @param h Statement handle.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_ERROR.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_Execute(c_orm_sqlhstmt_t h) {
  (void)h;
  g_mig_cat_row = 0;
  return g_mig_fail_op == 15 ? C_ORM_SQL_ERROR : C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLBindParameter for migration ODBC/Db2 tests.
 * @param h Statement handle.
 * @param p 1-based parameter ordinal.
 * @param io Input/output direction.
 * @param vt C value type.
 * @param pt SQL parameter type.
 * @param cs Column size.
 * @param dd Decimal digits.
 * @param vp Value buffer pointer.
 * @param bl Buffer length.
 * @param ind Length/null indicator pointer.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_ERROR.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_BindParameter(
    c_orm_sqlhstmt_t h, c_orm_sqlusmallint_t p, c_orm_sqlsmallint_t io,
    c_orm_sqlsmallint_t vt, c_orm_sqlsmallint_t pt, c_orm_sqlulen_t cs,
    c_orm_sqlsmallint_t dd, c_orm_sqlpointer_t vp, c_orm_sqllen_t bl,
    c_orm_sqllen_t *ind) {
  (void)h;
  (void)io;
  (void)vt;
  (void)pt;
  (void)cs;
  (void)dd;
  (void)vp;
  (void)bl;
  (void)ind;
  if ((g_mig_fail_op == 16 && p == 2) || (g_mig_fail_op == 17 && p == 3) ||
      (g_mig_fail_op == 18 && p == 1)) {
    return C_ORM_SQL_ERROR;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLNumResultCols for migration ODBC/Db2 tests.
 * @param h Statement handle.
 * @param c Output result column count.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
MigOdbc_NumResultCols(c_orm_sqlhstmt_t h, c_orm_sqlsmallint_t *c) {
  (void)h;
  *c = (c_orm_sqlsmallint_t)(g_mig_is_applied_q ? 3 : 0);
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFetch for migration ODBC/Db2 tests.
 * @param h Statement handle.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_NO_DATA.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_Fetch(c_orm_sqlhstmt_t h) {
  (void)h;
  g_mig_cat_row++;
  return g_mig_cat_row <= g_mig_cat_total ? C_ORM_SQL_SUCCESS
                                          : C_ORM_SQL_NO_DATA;
}

/**
 * @brief Mock SQLGetData for migration ODBC/Db2 tests.
 * @param h Statement handle.
 * @param col 1-based column ordinal.
 * @param tt Target C type.
 * @param vp Output value buffer.
 * @param bl Buffer capacity.
 * @param ind Output length/null indicator.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_GetData(
    c_orm_sqlhstmt_t h, c_orm_sqlusmallint_t col, c_orm_sqlsmallint_t tt,
    c_orm_sqlpointer_t vp, c_orm_sqllen_t bl, c_orm_sqllen_t *ind) {
  (void)h;
  (void)tt;
  if (g_mig_is_applied_q) {
    const char *v = (col == 1) ? "001" : ((col == 2) ? "init" : "h");
    C_ORM_STRCPY((char *)vp, (size_t)bl, v);
    *ind = (c_orm_sqllen_t)strlen(v);
    return C_ORM_SQL_SUCCESS;
  }
  if (col == 4) {
    char cn[32];
    C_ORM_SPRINTF(cn, sizeof(cn), "C_%d", g_mig_cat_row);
    C_ORM_STRCPY((char *)vp, (size_t)bl, cn);
    *ind = (c_orm_sqllen_t)strlen(cn);
  } else if (col == 6) {
    C_ORM_STRCPY((char *)vp, (size_t)bl, "INTEGER");
    *ind = 7;
  } else if (col == 7) {
    *(c_orm_sqlinteger_t *)vp = 10;
    *ind = 4;
  } else if (col == 9) {
    *(c_orm_sqlsmallint_t *)vp = 0;
    *ind = 2;
  } else {
    if ((int)col != 18) {
      return C_ORM_SQL_ERROR;
    }
    C_ORM_STRCPY((char *)vp, (size_t)bl, "NO");
    *ind = 2;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFreeStmt for migration ODBC/Db2 tests.
 * @param h Statement handle.
 * @param o Free option.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
MigOdbc_FreeStmt(c_orm_sqlhstmt_t h, c_orm_sqlusmallint_t o) {
  (void)h;
  (void)o;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLGetDiagRec for migration ODBC/Db2 tests.
 * @param ht Handle type.
 * @param h Handle.
 * @param r 1-based record ordinal.
 * @param st Output SQLSTATE buffer.
 * @param ne Output native error code.
 * @param m Output diagnostic message buffer.
 * @param bl Buffer capacity.
 * @param tl Output message length.
 * @return C_ORM_SQL_NO_DATA.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_GetDiagRec(
    c_orm_sqlsmallint_t ht, c_orm_sqlhandle_t h, c_orm_sqlsmallint_t r,
    c_orm_sqlchar_t *st, c_orm_sqlinteger_t *ne, c_orm_sqlchar_t *m,
    c_orm_sqlsmallint_t bl, c_orm_sqlsmallint_t *tl) {
  (void)ht;
  (void)h;
  (void)r;
  (void)st;
  (void)ne;
  (void)m;
  (void)bl;
  (void)tl;
  return C_ORM_SQL_NO_DATA;
}

/**
 * @brief Mock SQLColumns for migration ODBC/Db2 catalog introspection tests.
 * @param h Statement handle.
 * @param c1 Catalog name.
 * @param l1 Catalog length.
 * @param c2 Schema name.
 * @param l2 Schema length.
 * @param c3 Table name.
 * @param l3 Table length.
 * @param c4 Column filter.
 * @param l4 Column filter length.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_ERROR.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API MigOdbc_Columns(
    c_orm_sqlhstmt_t h, c_orm_sqlchar_t *c1, c_orm_sqlsmallint_t l1,
    c_orm_sqlchar_t *c2, c_orm_sqlsmallint_t l2, c_orm_sqlchar_t *c3,
    c_orm_sqlsmallint_t l3, c_orm_sqlchar_t *c4, c_orm_sqlsmallint_t l4) {
  (void)h;
  (void)c1;
  (void)l1;
  (void)c2;
  (void)l2;
  (void)c3;
  (void)l3;
  (void)c4;
  (void)l4;
  if (g_mig_fail_op == 20) {
    return C_ORM_SQL_ERROR;
  }
  g_mig_is_applied_q = 0;
  g_mig_cat_row = 0;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock prepare vtable callback for Db2 migration schema tests.
 * @param db Database handle.
 * @param sql SQL query string.
 * @param out_q Output prepared query handle.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t mig_db2_prepare(c_orm_db_t *db, const char *sql,
                                     c_orm_query_t **out_q) {
  (void)db;
  if (strstr(sql, "WHERE 1 = 0") != NULL) {
    if (g_mig_cat_mode == 12) {
      return C_ORM_ERROR_MEMORY;
    }
    g_mig_cat_row = (g_mig_cat_mode == 11)   ? -99
                    : (g_mig_cat_mode == 13) ? -98
                                             : 0;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (strstr(sql, "WHERE version = ?") != NULL) {
    if (g_mig_cat_mode == 20) {
      return C_ORM_ERROR_MEMORY;
    }
    if (g_mig_cat_mode == 21) {
      return C_ORM_ERROR_SQL;
    }
    g_mig_cat_row = (g_mig_cat_mode == 22)   ? -99
                    : (g_mig_cat_mode == 23) ? -98
                                             : 0;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (strstr(sql, "FAIL_UP") != NULL ||
      (g_mig_cat_mode >= 30 && strstr(sql, "ROLLBACK TO SAVEPOINT") != NULL) ||
      (g_mig_cat_mode == 31 && strstr(sql, "RELEASE SAVEPOINT") != NULL) ||
      (g_mig_fail_op == 40 && strstr(sql, "BEGIN") != NULL)) {
    return C_ORM_ERROR_SQL;
  }
  if (strstr(sql, "SAVEPOINT") != NULL ||
      strstr(sql, "CREATE TABLE IF NOT EXISTS") != NULL ||
      strstr(sql, "BEGIN") != NULL || strstr(sql, "COMMIT") != NULL) {
    g_mig_cat_row = 999;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (g_mig_cat_mode == 6) {
    return C_ORM_ERROR_MEMORY;
  }
  if (g_mig_cat_mode == 7) {
    g_mig_cat_row = -98;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (g_mig_cat_mode == 1 && strstr(sql, "SYSCAT.COLUMNS") != NULL) {
    g_mig_cat_row = 0;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (g_mig_cat_mode == 2 && strstr(sql, "SYSIBM.SYSCOLUMNS") != NULL) {
    g_mig_cat_row = 0;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (g_mig_cat_mode == 3) {
    g_mig_cat_row = (strstr(sql, "SYSCAT") != NULL) ? -99 : 0;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (g_mig_cat_mode == 4) {
    g_mig_cat_row = -99;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  if (g_mig_cat_mode == 5 && strstr(sql, "SYSIBM.SYSCOLUMNS") != NULL) {
    g_mig_cat_row = -99;
    *out_q = (c_orm_query_t *)&g_mig_dummy;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_SQL;
}

/**
 * @brief Mock bind_string vtable callback for Db2 migration schema tests.
 * @param q Query handle.
 * @param idx 1-based parameter index.
 * @param v String value.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
static c_orm_error_t mig_db2_bind_str(c_orm_query_t *q, int idx,
                                      const char *v) {
  (void)q;
  (void)idx;
  (void)v;
  if (g_mig_fail_op == 19) {
    return C_ORM_ERROR_MEMORY;
  }
  return (g_mig_fail_op == 1 || g_mig_fail_op == 41) ? C_ORM_ERROR_BIND
                                                     : C_ORM_OK;
}

/**
 * @brief Mock step vtable callback for Db2 migration schema tests.
 * @param q Query handle.
 * @param out_has Output row availability flag.
 * @return C_ORM_OK or C_ORM_ERROR_STEP.
 */
static c_orm_error_t mig_db2_step(c_orm_query_t *q, int *out_has) {
  (void)q;
  if (g_mig_cat_row == -98) {
    return C_ORM_ERROR_MEMORY;
  }
  if (g_mig_cat_row == -99) {
    return C_ORM_ERROR_STEP;
  }
  if (g_mig_cat_row == 999) {
    *out_has = 0;
    return C_ORM_OK;
  }
  g_mig_cat_row++;
  if ((g_mig_fail_op == 2 || g_mig_fail_op == 24) && g_mig_cat_row == 2) {
    return C_ORM_ERROR_STEP;
  }
  *out_has = (g_mig_cat_row <= g_mig_cat_total) ? 1 : 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_string vtable callback for Db2 migration schema tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out Output string pointer.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t mig_db2_get_str(c_orm_query_t *q, int idx,
                                     const char **out) {
  static char col_buf[32];
  (void)q;
  if (g_mig_fail_op == 30 || (g_mig_fail_op == 31 && idx == 1)) {
    return C_ORM_ERROR_MEMORY;
  }
  if (g_mig_fail_op == 3 || (g_mig_fail_op == 5 && idx == 1)) {
    return C_ORM_ERROR_SQL;
  }
  if (idx == 0) {
    C_ORM_SPRINTF(col_buf, sizeof(col_buf), "COL_%d", g_mig_cat_row);
    *out = col_buf;
  } else {
    *out = "DECIMAL";
  }
  return C_ORM_OK;
}

/**
 * @brief Failing migration logger callback.
 * @param msg Formatted migration log message.
 * @return C_ORM_ERROR_IO.
 */
static c_orm_error_t mig_log_fail_cb(const char *msg) {
  (void)msg;
  return C_ORM_ERROR_IO;
}

static int g_mig_fin_countdown = -1;

/**
 * @brief Mock finalize vtable callback for Db2 migration schema tests.
 * @param q Query handle.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t mig_db2_finalize(c_orm_query_t *q) {
  (void)q;
  if (g_mig_fin_countdown >= 0) {
    if (g_mig_fin_countdown == 0) {
      g_mig_fin_countdown = -1;
      return C_ORM_ERROR_SQL;
    }
    g_mig_fin_countdown--;
  }
  return (g_mig_fail_op == 4 || g_mig_fail_op == 24 || g_mig_fail_op == 41)
             ? C_ORM_ERROR_SQL
             : C_ORM_OK;
}

/** @brief Exhaustive Db2, ODBC, load_dir, and free-error tests for
 * `src/c_orm_migrations.c`. */
enum greatest_test_res test_migrations_db2_odbc_and_dir_exhaustive(void) {
  static char c_mut_s13[] = "CREATE TABLE T (ID INT)";
  static char c_mut_s14[] = "DROP TABLE T";
  static char c_mut_s15[] = "";
  static char c_mut_s16[] = "CREATE TABLE T (ID INT)";
  static char c_mut_s17[] = "";
  static char c_mut_s18[] = "SELECT 1";
  static char c_mut_s19[] = "FAIL_UP";
  static char c_mut_s20[] = "SELECT 1";

  c_orm_odbc_api_t oapi;
  c_orm_db_t *db2_db = NULL;
  c_orm_db_t *odbc_db = NULL;
  c_orm_driver_vtable_t dvt;
  c_orm_db_t mock_db2;
  cdd_c_meta_t *schema = NULL;
  int step;

  memset(&oapi, 0, sizeof(oapi));
  oapi.SQLAllocHandle = MigOdbc_AllocHandle;
  oapi.SQLFreeHandle = MigOdbc_FreeHandle;
  oapi.SQLSetEnvAttr = MigOdbc_SetEnvAttr;
  oapi.SQLSetConnectAttr = MigOdbc_SetConnectAttr;
  oapi.SQLDriverConnect = MigOdbc_DriverConnect;
  oapi.SQLDisconnect = MigOdbc_Disconnect;
  oapi.SQLEndTran = MigOdbc_EndTran;
  oapi.SQLPrepare = MigOdbc_Prepare;
  oapi.SQLExecute = MigOdbc_Execute;
  oapi.SQLBindParameter = MigOdbc_BindParameter;
  oapi.SQLNumResultCols = MigOdbc_NumResultCols;
  oapi.SQLFetch = MigOdbc_Fetch;
  oapi.SQLGetData = MigOdbc_GetData;
  oapi.SQLFreeStmt = MigOdbc_FreeStmt;
  oapi.SQLGetDiagRec = MigOdbc_GetDiagRec;
  oapi.SQLColumns = MigOdbc_Columns;

  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&oapi, "DSN=d", "db2", NULL, 0, 1,
                                             0, &db2_db));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&oapi, "DSN=o", "odbc", NULL, 0, 1,
                                             0, &odbc_db));

  /* 1. Db2 & ODBC init_table, lock, unlock, migrate_all, rollback */
  ASSERT_EQ(C_ORM_OK, c_orm_migration_init_table(db2_db));
  ASSERT_EQ(C_ORM_OK, c_orm_migration_init_table(odbc_db));
  g_mig_fail_op = 14; /* Prepare fails -> falls through to portable_ddl */
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_init_table(db2_db));
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_init_table(odbc_db));
  g_mig_fail_op = 0;

  /* Db2 lock/unlock success & failures */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_migration_lock(NULL));
  {
    c_orm_db_t bad_db;
    memset(&bad_db, 0, sizeof(bad_db));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_migration_init_table(&bad_db));
  }
  ASSERT_EQ(C_ORM_OK, c_orm_migration_lock(db2_db));
  ASSERT_EQ(C_ORM_OK, c_orm_migration_unlock(db2_db));
  g_mig_fail_op = 10; /* transaction_begin fails */
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_lock(db2_db));
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_lock(odbc_db));
  g_mig_fail_op = 12; /* LOCK TABLE fails AND rollback fails */
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_lock(db2_db));
  g_mig_fail_op = 13; /* LOCK TABLE fails, rollback succeeds */
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_lock(db2_db));
  g_mig_fail_op = 14; /* init_table fails in lock */
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_lock(odbc_db));
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_lock(db2_db));
  g_mig_fail_op = 0;

  ASSERT_EQ(C_ORM_OK, c_orm_migration_lock(odbc_db));
  g_mig_fail_op = 11; /* commit fails in unlock */
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_unlock(odbc_db));
  g_mig_fail_op = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_migration_unlock(odbc_db));

  /* Db2 migrate_all, rollback, NULL driver_name, NULL bind_string, & fin errs
   */
  {
    c_orm_migration_t dm;
    c_orm_migration_t *app = NULL;
    size_t acnt = 0;
    c_orm_db_t *sq_db = NULL;
    c_orm_driver_vtable_t sq_orig_vt;
    c_orm_driver_vtable_t sq_mock_vt;

    memset(&dm, 0, sizeof(dm));
    ASSERT_EQ(C_ORM_OK, C_ORM_STRCPY(dm.version, sizeof(dm.version), "001"));
    ASSERT_EQ(C_ORM_OK, C_ORM_STRCPY(dm.name, sizeof(dm.name), "init"));
    dm.up_sql = c_mut_s13;
    dm.down_sql = c_mut_s14;
    g_mig_cat_total = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db2_db, &dm, 1, NULL));

    /* Empty up_sql and non-empty hash */
    dm.up_sql = c_mut_s15;
    ASSERT_EQ(C_ORM_OK, C_ORM_STRCPY(dm.hash, sizeof(dm.hash), "abcd1234"));
    ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db2_db, &dm, 1, NULL));
    dm.up_sql = c_mut_s16;

    g_mig_fail_op = 16; /* bind_string(2) fails */
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_all(db2_db, &dm, 1, NULL));
    g_mig_fail_op = 17; /* bind_string(3) fails */
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_all(db2_db, &dm, 1, NULL));
    g_mig_fail_op = 18; /* bind_string(1) fails in INSERT & rollback DELETE */
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_all(db2_db, &dm, 1, NULL));
    g_mig_cat_total = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_rollback(db2_db, &dm, 1, 1, NULL));
    g_mig_fail_op = 0;
    dm.down_sql = NULL;
    g_mig_cat_total = 1;
    ASSERT_EQ(C_ORM_OK, c_orm_migrate_rollback(db2_db, &dm, 1, 1, NULL));
    dm.down_sql = c_mut_s17;
    g_mig_cat_total = 1;
    ASSERT_EQ(C_ORM_OK, c_orm_migrate_rollback(db2_db, &dm, 1, 1, NULL));
    g_mig_cat_total = 0;

    ASSERT_EQ(C_ORM_OK, c_orm_migration_get_applied(db2_db, &app, &acnt));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_array(app, acnt));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_get_applied(odbc_db, &app, &acnt));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_array(app, acnt));

    /* SQLite driver_name=NULL, bind_string=NULL, INSERT/DELETE finalize errs,
     * and fetch_table_schema free_rc!=OK on finalize failure */
    ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &sq_db));
    sq_orig_vt = *sq_db->vtable;
    sq_db->driver_name = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_migration_init_table(sq_db));
    dm.up_sql = NULL;
    dm.hash[0] = '\0';
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_migrate_all(sq_db, &dm, 1, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(sq_db, "COMMIT"));
    dm.down_sql = NULL;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_migrate_rollback(sq_db, &dm, 1, 1, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(sq_db, "COMMIT"));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_get_applied(sq_db, &app, &acnt));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_array(app, acnt));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_lock(sq_db));
    c_orm_execute_raw(sq_db, "COMMIT");
    ASSERT_EQ(C_ORM_OK, c_orm_migration_fetch_table_schema(
                            sq_db, "_c_orm_migrations", &schema));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

    sq_db->driver_name = "sqlite";
    sq_mock_vt = sq_orig_vt;
    test_mig_orig_prep = sq_orig_vt.prepare;
    test_mig_orig_step = sq_orig_vt.step;
    test_mig_orig_finalize = sq_orig_vt.finalize;
    sq_mock_vt.prepare = test_mig_my_mig_prep;
    sq_mock_vt.step = test_mig_my_mig_step;
    sq_mock_vt.finalize = test_mig_my_mig_finalize;
    sq_mock_vt.bind_string = NULL;
    sq_db->vtable = &sq_mock_vt;
    c_orm_execute_raw(sq_db, "DROP TABLE _c_orm_migrations");
    c_orm_execute_raw(
        sq_db,
        "CREATE TABLE _c_orm_migrations (id INTEGER PRIMARY KEY, version TEXT, "
        "name TEXT, hash TEXT, applied_at TEXT)");
    dm.down_sql = c_mut_s18;
    ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(sq_db, &dm, 1, NULL));
    sq_mock_vt.bind_string = sq_orig_vt.bind_string;
    /* INSERT & DELETE finalize fails when step succeeds (1) & fails (2) */
    c_orm_execute_raw(sq_db, "DELETE FROM _c_orm_migrations");
    dm.up_sql = NULL;
    test_mig_g_fail_ins_del_fin = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_all(sq_db, &dm, 1, NULL));
    test_mig_g_fail_ins_del_fin = 2;
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_all(sq_db, &dm, 1, NULL));
    test_mig_g_fail_ins_del_fin = 0;
    c_orm_execute_raw(
        sq_db,
        "INSERT INTO _c_orm_migrations (version, name, hash) VALUES ('001', "
        "'init', 'h')");
    test_mig_g_fail_ins_del_fin = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_rollback(sq_db, &dm, 1, 1, NULL));
    c_orm_execute_raw(
        sq_db,
        "INSERT INTO _c_orm_migrations (version, name, hash) VALUES ('001', "
        "'init', 'h')");
    test_mig_g_fail_ins_del_fin = 2;
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_rollback(sq_db, &dm, 1, 1, NULL));
    test_mig_g_fail_ins_del_fin = 0;

    /* Targeted free_rc != OK on fetch_table_schema finalize failure & OOM */
    sq_db->vtable = &sq_mock_vt;
    test_mig_fail_finalize = 1;
    test_mig_fail_free_active = 1;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migration_fetch_table_schema(
                                   sq_db, "_c_orm_migrations", &schema));
    test_mig_fail_finalize = 0;
    test_mig_fail_free_active = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_enable_statement_caching(sq_db, 16));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_fetch_table_schema(
                            sq_db, "_c_orm_migrations", &schema));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));
    test_mig_fail_free_active = 1;
    for (step = 0; step < 12; step++) {
      test_mig_oom_active = 1;
      test_mig_oom_countdown = step;
      c_orm_migration_fetch_table_schema(sq_db, "_c_orm_migrations", &schema);
      test_mig_oom_active = 0;
    }
    test_mig_fail_free_active = 0;
    c_orm_disable_statement_caching(sq_db);

    /* Test bind_string = NULL in rollback */
    c_orm_execute_raw(
        sq_db,
        "INSERT INTO _c_orm_migrations (version, name, hash) VALUES ('001', "
        "'init', 'h')");
    sq_mock_vt.bind_string = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_migrate_rollback(sq_db, &dm, 1, 1, NULL));
    sq_db->vtable = &sq_orig_vt;
    ASSERT_EQ(C_ORM_OK, sq_db->vtable->disconnect(sq_db));
  }

  /* 2. ODBC fetch_table_schema (0 cols, 2 cols, error, OOM) */
  ASSERT_EQ(C_ORM_SQL_SUCCESS, MigOdbc_FreeStmt(NULL, 0));
  g_mig_fail_op = 20;
  ASSERT_NEQ(C_ORM_OK,
             c_orm_migration_fetch_table_schema(odbc_db, "T", &schema));
  g_mig_fail_op = 0;
  g_mig_cat_total = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_migration_fetch_table_schema(odbc_db, "T", &schema));
  ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));
  g_mig_cat_total = 2;
  ASSERT_EQ(C_ORM_OK,
            c_orm_migration_fetch_table_schema(odbc_db, "T", &schema));
  ASSERT_EQ(2U, schema->num_props);
  test_mig_fail_free_active = 1;
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_migration_free_table_schema(schema));
  test_mig_fail_free_active = 0;

  for (step = 0;; step++) {
    schema = NULL;
    test_mig_oom_active = 1;
    test_mig_oom_countdown = step;
    if (c_orm_migration_fetch_table_schema(odbc_db, "T", &schema) == C_ORM_OK) {
      test_mig_oom_active = 0;
      c_orm_migration_free_table_schema(schema);
      break;
    }
    test_mig_oom_active = 0;
    ASSERT(step < 40);
  }

  /* 3. Db2 mock vtable: init_table finalize/step, fetch_table_schema LUW, z/OS,
   * >10 cols realloc, getter/step/finalize errors, and OOM sweep */
  memset(&dvt, 0, sizeof(dvt));
  dvt.prepare = mig_db2_prepare;
  dvt.bind_string = mig_db2_bind_str;
  dvt.step = mig_db2_step;
  dvt.get_string = mig_db2_get_str;
  dvt.finalize = mig_db2_finalize;
  memset(&mock_db2, 0, sizeof(mock_db2));
  mock_db2.vtable = &dvt;
  mock_db2.driver_name = "db2";

  g_mig_cat_mode = 12; /* WHERE 1 = 0 prepare OOM */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_migration_init_table(&mock_db2));
  g_mig_cat_mode = 13; /* WHERE 1 = 0 step OOM */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_migration_init_table(&mock_db2));
  g_mig_cat_mode = 1; /* probe step succeeds, finalize fails */
  g_mig_fail_op = 4;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migration_init_table(&mock_db2));
  g_mig_cat_mode = 11; /* probe step fails, finalize fails */
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migration_init_table(&mock_db2));
  g_mig_fail_op = 0;
  /* probe step fails, finalize succeeds -> falls through to portable_ddl */
  ASSERT_NEQ(C_ORM_OK, c_orm_migration_init_table(&mock_db2));

  /* mig_is_version_applied, log_cb, and mig_unwind_savepoint branches */
  {
    c_orm_migration_t mm;
    c_orm_migration_options_t mopts;
    memset(&mm, 0, sizeof(mm));
    C_ORM_STRCPY(mm.version, sizeof(mm.version), "001");
    C_ORM_STRCPY(mm.name, sizeof(mm.name), "m");
    mm.up_sql = c_mut_s19;
    mm.down_sql = c_mut_s20;
    memset(&mopts, 0, sizeof(mopts));
    mopts.log_cb = mig_log_fail_cb;

    mock_db2.driver_name = "sqlite";
    g_mig_cat_mode = 20; /* WHERE version = ? prepare OOM */
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_cat_mode = 21; /* WHERE version = ? prepare non-OOM + FAIL_UP */
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    /* SafeCRT failure & log_cb error on migrate_all */
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_migrate_all(&mock_db2, &mm, 1, &mopts));
    c_orm_mock_safe_crt_countdown = -1;
    ASSERT_EQ(C_ORM_ERROR_IO, c_orm_migrate_all(&mock_db2, &mm, 1, &mopts));
    /* ROLLBACK TO SAVEPOINT also fails inside mig_unwind_savepoint */
    g_mig_cat_total = 0;
    g_mig_cat_mode = 30;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_cat_total = 0;
    g_mig_cat_mode = 31;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));

    g_mig_cat_mode = 1;
    g_mig_cat_total = 0;
    g_mig_fail_op = 19; /* bind_string OOM in mig_is_version_applied */
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_fail_op = 1; /* bind_string non-OOM, finalize OK */
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_cat_mode = 22; /* step fails non-OOM */
    g_mig_fail_op = 0;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_fin_countdown = 2; /* step fails non-OOM + 3rd finalize fails */
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_fin_countdown = -1;
    g_mig_cat_mode = 23; /* step OOM */
    g_mig_fail_op = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_cat_mode =
        1; /* step succeeds, 3rd finalize fails in mig_is_version_applied */
    g_mig_fin_countdown = 2;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_fin_countdown = -1;

    /* bind_string non-OOM + finalize fails in mig_is_version_applied & catalog
     */
    g_mig_cat_mode = 1;
    g_mig_fail_op = 1;
    g_mig_fin_countdown = 2;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(&mock_db2, &mm, 1, NULL));
    g_mig_fin_countdown = -1;
    g_mig_fail_op = 41;
    mock_db2.driver_name = "db2";
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
    g_mig_fail_op = 0;

    /* SafeCRT failure & log_cb error on migrate_rollback */
    {
      c_orm_db_t *sq_rb = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &sq_rb));
      ASSERT_EQ(C_ORM_OK, c_orm_migration_init_table(sq_rb));
      ASSERT_EQ(C_ORM_OK,
                c_orm_execute_raw(
                    sq_rb, "INSERT INTO _c_orm_migrations "
                           "(version, name, hash) VALUES ('001','m','h')"));
      for (step = 0;; step++) {
        c_orm_error_t rb_rc;
        c_orm_mock_safe_crt_countdown = step;
        rb_rc = c_orm_migrate_rollback(sq_rb, &mm, 1, 1, &mopts);
        c_orm_mock_safe_crt_countdown = -1;
        ASSERT_NEQ(C_ORM_OK, rb_rc);
        if (rb_rc == C_ORM_ERROR_IO) {
          break;
        }
        ASSERT(step < 20);
      }
      ASSERT_EQ(C_ORM_OK, sq_rb->vtable->disconnect(sq_rb));
    }
  }

  /* Db2 catalog prepare OOM, bind OOM, step OOM, and get_string(0/1) OOM */
  g_mig_cat_mode = 6;
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_cat_mode = 7;
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_cat_mode = 1;
  g_mig_fail_op = 19;
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_cat_total = 1;
  g_mig_fail_op = 30;
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 31;
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 0;

  g_mig_cat_mode = 1; /* LUW >10 cols -> realloc */
  g_mig_cat_total = 12;
  ASSERT_EQ(C_ORM_OK,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  ASSERT_EQ(12U, schema->num_props);
  ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

  /* LUW bind_string fails -> falls back */
  g_mig_fail_op = 1;
  ASSERT_NEQ(C_ORM_OK,
             c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 0;

  g_mig_cat_mode = 2; /* z/OS */
  g_mig_cat_total = 2;
  ASSERT_EQ(C_ORM_OK,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

  g_mig_cat_mode = 3; /* LUW step fails -> z/OS succeeds; + LUW fin error */
  ASSERT_EQ(C_ORM_OK,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));
  g_mig_fail_op = 4;
  ASSERT_EQ(C_ORM_ERROR_SQL,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 0;

  g_mig_cat_mode = 4; /* Both fail -> falls back to ODBC; + z/OS fin error */
  ASSERT_NEQ(C_ORM_OK,
             c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_cat_mode = 5;
  g_mig_fail_op = 4;
  ASSERT_EQ(C_ORM_ERROR_SQL,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_cat_mode = 2;
  g_mig_fail_op = 1;
  ASSERT_NEQ(C_ORM_OK,
             c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 4;
  ASSERT_EQ(C_ORM_ERROR_SQL,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 0;

  /* Getter failure (col 0 and col 1), step failure (+fin fail), final fin fail
   */
  g_mig_cat_mode = 1;
  g_mig_fail_op = 3;
  ASSERT_EQ(C_ORM_OK,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));
  g_mig_fail_op = 5;
  ASSERT_EQ(C_ORM_OK,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

  g_mig_fail_op = 2;
  ASSERT_EQ(C_ORM_ERROR_STEP,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 24;
  ASSERT_EQ(C_ORM_ERROR_SQL,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 4;
  ASSERT_EQ(C_ORM_ERROR_SQL,
            c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema));
  g_mig_fail_op = 0;

  /* OOM sweep on Db2 fetch_table_schema (+ with finalize failing) */
  g_mig_cat_total = 12;
  for (step = 0;; step++) {
    schema = NULL;
    test_mig_oom_active = 1;
    test_mig_oom_countdown = step;
    if (c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema) ==
        C_ORM_OK) {
      test_mig_oom_active = 0;
      c_orm_migration_free_table_schema(schema);
      break;
    }
    test_mig_oom_active = 0;
    ASSERT(step < 60);
  }
  g_mig_fail_op = 4;
  for (step = 0; step < 35; step++) {
    schema = NULL;
    test_mig_oom_active = 1;
    test_mig_oom_countdown = step;
    c_orm_migration_fetch_table_schema(&mock_db2, "T", &schema);
    test_mig_oom_active = 0;
  }
  g_mig_fail_op = 0;

  /* 4. Directory loader exhaustive edge cases & OOM + free_array fail */
  {
    const char *mdir = "test_migs_ex_dir";
    FILE *fp = NULL;
    c_orm_migration_t *migs = NULL;
    size_t mcnt = 0;
    char long_up1[260];
    char long_up2[260];
    char long_dn1[260];
    char long_dn2[260];
    char long_sq1[260];
    char long_sq2[260];
    char long_nousc[260];
    int k;

    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_migration_load_dir("", &migs, &mcnt));

    /* Isolated .down.sql and .sql (up-only) slot-allocation OOM */
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_dn_oom", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_migs_dn_oom"));
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_dn_oom/0_a.down.sql", "wb"));
    fputs("SELECT 1;", fp);
    fclose(fp);
    for (step = 0;; step++) {
      migs = NULL;
      mcnt = 0;
      test_mig_oom_active = 1;
      test_mig_oom_countdown = step;
      if (c_orm_migration_load_dir("test_migs_dn_oom", &migs, &mcnt) ==
          C_ORM_OK) {
        test_mig_oom_active = 0;
        ASSERT_EQ(C_ORM_OK, c_orm_migration_free_array(migs, mcnt));
        break;
      }
      test_mig_oom_active = 0;
      ASSERT(step < 30);
    }
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_dn_oom", NULL));

    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_sq_oom", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_migs_sq_oom"));
    ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, "test_migs_sq_oom/a.sql", "wb"));
    fputs("-- UP\nSELECT 1;\n", fp);
    fclose(fp);
    ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, "test_migs_sq_oom/ab.sql", "wb"));
    fputs("SELECT 2;\n", fp);
    fclose(fp);
    for (step = 0;; step++) {
      migs = NULL;
      mcnt = 0;
      test_mig_oom_active = 1;
      test_mig_oom_countdown = step;
      if (c_orm_migration_load_dir("test_migs_sq_oom", &migs, &mcnt) ==
          C_ORM_OK) {
        test_mig_oom_active = 0;
        ASSERT_EQ(C_ORM_OK, c_orm_migration_free_array(migs, mcnt));
        break;
      }
      test_mig_oom_active = 0;
      ASSERT(step < 40);
    }
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_sq_oom", NULL));

    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all(mdir, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories(mdir));

    for (k = 0; k < 10; k++) {
      char pbuf[128];
      ASSERT_EQ(C_ORM_OK, C_ORM_SPRINTF(pbuf, sizeof(pbuf),
                                        "%s/%03d_m%d.up.sql", mdir, k, k));
      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, pbuf, "wb"));
      fputs("SELECT 1;", fp);
      fclose(fp);
    }
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_ex_dir/_lead.up.sql", "wb"));
    fclose(fp);
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_ex_dir/001_z.up.sql", "wb"));
    fputs("SELECT 2;", fp);
    fclose(fp);
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_ex_dir/000_m0.down.sql", "wb"));
    fputs("SELECT 0;", fp);
    fclose(fp);
    ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, "test_migs_ex_dir/000_m0.sql", "wb"));
    fputs("-- UP\nSELECT 10;\n-- DOWN\nSELECT 20;\n", fp);
    fclose(fp);
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_ex_dir/nounderscore.sql", "wb"));
    fputs("-- DOWN\nSELECT 30;\n", fp);
    fclose(fp);
#if !defined(_WIN32) && !defined(_MSC_VER) && !defined(__CYGWIN__)
    ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, "test_migs_ex_dir/a\\b", "wb"));
    fclose(fp);
#else
    ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, "test_migs_ex_dir/ab", "wb"));
    fclose(fp);
#endif

    /* Build <255-byte filenames triggering vlen>=64, nlen>=128, no-underscore
     * >=127, and deterministic slot collisions for .up.sql, .down.sql, .sql */
    {
      int pos = 0;
      memcpy(long_up1, "test_migs_ex_dir/", 17);
      pos = 17;
      memset(long_up1 + pos, '9', 66);
      pos += 66;
      long_up1[pos++] = '_';
      memset(long_up1 + pos, 'a', 130);
      pos += 130;
      memcpy(long_up2, long_up1, (size_t)pos);
      memcpy(long_dn1, long_up1, (size_t)pos);
      memcpy(long_dn2, long_up1, (size_t)pos);
      memcpy(long_sq1, long_up1, (size_t)pos);
      memcpy(long_sq2, long_up1, (size_t)pos);
      long_sq1[17] = '8';
      long_sq2[17] = '8';
      memcpy(long_up1 + pos, "1.up.sql", 9);
      memcpy(long_up2 + pos, "2.up.sql", 9);
      memcpy(long_dn1 + pos, "1.down.sql", 11);
      memcpy(long_dn2 + pos, "2.down.sql", 11);
      memcpy(long_sq1 + pos, "1.sql", 6);
      memcpy(long_sq2 + pos, "2.sql", 6);

      memcpy(long_nousc, "test_migs_ex_dir/", 17);
      memset(long_nousc + 17, 'b', 135);
      memcpy(long_nousc + 17 + 135, ".up.sql", 8);

      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, long_up1, "wb"));
      fputs("SELECT 1;", fp);
      fclose(fp);
      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, long_up2, "wb"));
      fputs("SELECT 2;", fp);
      fclose(fp);
      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, long_dn1, "wb"));
      fputs("SELECT 3;", fp);
      fclose(fp);
      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, long_dn2, "wb"));
      fputs("SELECT 4;", fp);
      fclose(fp);
      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, long_sq1, "wb"));
      fputs("-- UP\nSELECT 5;\n-- DOWN\nSELECT 6;\n", fp);
      fclose(fp);
      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, long_sq2, "wb"));
      fputs("-- UP\nSELECT 7;\n-- DOWN\nSELECT 8;\n", fp);
      fclose(fp);
      ASSERT_EQ(C_ORM_OK, C_ORM_FOPEN(&fp, long_nousc, "wb"));
      fclose(fp);
    }

#if !defined(_WIN32) && !defined(_MSC_VER) && !defined(__EMSCRIPTEN__) &&      \
    !defined(__CYGWIN__)
    ASSERT(geteuid() != 0);
    ASSERT_EQ(C_ORM_OK,
              c_orm_fs_set_permissions("test_migs_ex_dir/001_z.up.sql", 0U));
    ASSERT_EQ(C_ORM_ERROR_IO, c_orm_migration_load_dir(mdir, &migs, &mcnt));
    ASSERT_EQ(C_ORM_OK,
              c_orm_fs_set_permissions("test_migs_ex_dir/001_z.up.sql", 0644U));
    ASSERT_EQ(C_ORM_OK,
              c_orm_fs_set_permissions("test_migs_ex_dir/000_m0.down.sql", 0U));
    ASSERT_EQ(C_ORM_ERROR_IO, c_orm_migration_load_dir(mdir, &migs, &mcnt));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_set_permissions(
                            "test_migs_ex_dir/000_m0.down.sql", 0644U));
    ASSERT_EQ(C_ORM_OK,
              c_orm_fs_set_permissions("test_migs_ex_dir/000_m0.sql", 0U));
    ASSERT_NEQ(C_ORM_OK, c_orm_migration_load_dir(mdir, &migs, &mcnt));
    ASSERT_EQ(C_ORM_OK,
              c_orm_fs_set_permissions("test_migs_ex_dir/000_m0.sql", 0644U));
#endif

    ASSERT_EQ(C_ORM_OK, c_orm_migration_load_dir(mdir, &migs, &mcnt));
    ASSERT(mcnt >= 12U);
    test_mig_fail_free_active = 1;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_migration_free_array(migs, mcnt));
    test_mig_fail_free_active = 0;

    for (step = 0;; step++) {
      migs = NULL;
      mcnt = 0;
      test_mig_oom_active = 1;
      test_mig_oom_countdown = step;
      if (c_orm_migration_load_dir(mdir, &migs, &mcnt) == C_ORM_OK) {
        test_mig_oom_active = 0;
        ASSERT_EQ(C_ORM_OK, c_orm_migration_free_array(migs, mcnt));
        break;
      }
      test_mig_oom_active = 0;
      ASSERT(step < 150);
    }

    for (step = 0;; step++) {
      migs = NULL;
      mcnt = 0;
      c_orm_mock_safe_crt_countdown = step;
      if (c_orm_migration_load_dir(mdir, &migs, &mcnt) == C_ORM_OK) {
        c_orm_mock_safe_crt_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_migration_free_array(migs, mcnt));
        break;
      }
      c_orm_mock_safe_crt_countdown = -1;
      ASSERT(step < 150);
    }

    mock_db2.driver_name = "sqlite";
    g_mig_fail_op = 40;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_up(&mock_db2, mdir, NULL));
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_down(&mock_db2, mdir, 1, NULL));
    g_mig_fail_op = 0;
    mock_db2.driver_name = "db2";

    for (k = 0; k < 10; k++) {
      char pbuf[128];
      ASSERT_EQ(C_ORM_OK, C_ORM_SPRINTF(pbuf, sizeof(pbuf),
                                        "%s/%03d_m%d.up.sql", mdir, k, k));
      ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(pbuf, NULL));
    }
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_migs_ex_dir/_lead.up.sql", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_migs_ex_dir/001_z.up.sql", NULL));
    ASSERT_EQ(C_ORM_OK,
              c_orm_fs_remove("test_migs_ex_dir/000_m0.down.sql", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_migs_ex_dir/000_m0.sql", NULL));
    ASSERT_EQ(C_ORM_OK,
              c_orm_fs_remove("test_migs_ex_dir/nounderscore.sql", NULL));
#if !defined(_WIN32) && !defined(_MSC_VER) && !defined(__CYGWIN__)
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_migs_ex_dir/a\\b", NULL));
#else
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove("test_migs_ex_dir/ab", NULL));
#endif
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(long_up1, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(long_up2, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(long_dn1, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(long_dn2, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(long_sq1, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(long_sq2, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove(long_nousc, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all(mdir, NULL));
  }

  ASSERT_EQ(C_ORM_OK, db2_db->vtable->disconnect(db2_db));
  ASSERT_EQ(C_ORM_OK, odbc_db->vtable->disconnect(odbc_db));
  PASS();
}
