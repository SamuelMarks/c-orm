/**
 * @file test_odbc_driver.c
 * @brief Generic ODBC URI escaping, CRUD data types, streaming SQLGetData, and
 * dynamic loader tests.
 */

/* clang-format off */
#include "test_odbc_common.h"
/* clang-format on */

/**
 * @brief Symbol lookup callback used to test `c_orm_odbc_populate_api`.
 * @param handle Mode selector (`(int *)handle`).
 * @param symbol_name Requested ODBC symbol name.
 * @param out_fn Output function pointer.
 * @return C_ORM_OK or simulated error.
 */
static c_orm_error_t mock_sym_resolver(void *handle, const char *symbol_name,
                                       void **out_fn) {
  int mode = *(int *)handle;
  if (mode == 2) {
    return C_ORM_ERROR_DRIVER_LOAD;
  }
  if (mode == 1 && strcmp(symbol_name, "SQLFetch") == 0) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  *out_fn = (void *)(size_t)test_odbc_SQLMock_AllocHandle;
  return C_ORM_OK;
}

/**
 * @brief Slow-query logger callback for testing telemetry.
 * @param msg Formatted slow-query log message.
 * @param user_data Counter pointer.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t slow_log_cb(const char *msg, void *user_data) {
  int *cnt = (int *)user_data;
  if (strstr(msg, "SLOW QUERY") == NULL) {
    return C_ORM_ERROR_VALIDATION;
  }
  (*cnt)++;
  return C_ORM_OK;
}

int test_odbc_g_oom_countdown = -1;

/**
 * @brief Fault-injecting malloc wrapper for OOM path verification.
 * @param size Requested allocation size.
 * @param out_ptr Output allocated pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_odbc_oom_malloc(size_t size, void **out_ptr) {
  if (test_odbc_g_oom_countdown == 0) {
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  if (test_odbc_g_oom_countdown > 0) {
    test_odbc_g_oom_countdown--;
  }
  return c_orm_default_malloc(size, out_ptr);
}

/**
 * @brief Fault-injecting realloc wrapper for OOM path verification.
 * @param ptr Existing allocation pointer.
 * @param size New requested size.
 * @param out_ptr Output reallocated pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_odbc_oom_realloc(void *ptr, size_t size, void **out_ptr) {
  if (test_odbc_g_oom_countdown == 0) {
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  if (test_odbc_g_oom_countdown > 0) {
    test_odbc_g_oom_countdown--;
  }
  return c_orm_default_realloc(ptr, size, out_ptr);
}

/**
 * @brief Matching free wrapper for OOM tests.
 * @param ptr Block to free.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_oom_free(void *ptr) {
  c_orm_default_free(ptr);
  return C_ORM_OK;
}

/**
 * @brief Sets an environment variable portably without `<windows.h>`.
 * @param key Variable name.
 * @param val Variable value (or `""` to clear).
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_set_test_env(const char *key, const char *val) {
  if (val[0] != '\0') {
    return c_orm_setenv(key, val);
  }
  return c_orm_unsetenv(key);
}

/** @brief Verifies loader symbol resolution, OS dlopen paths, and mock hooks.
 */
TEST test_odbc_loader_and_populate(void) {
  c_orm_odbc_api_t api;
  const c_orm_odbc_api_t *loaded = NULL;
  int mode = 0;

  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_populate_api(NULL, &mode, &api));
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_populate_api(mock_sym_resolver, &mode, NULL));

  mode = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_populate_api(mock_sym_resolver, &mode, &api));
  ASSERT(api.SQLAllocHandle != NULL);

  mode = 1; /* Missing SQLFetch */
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD,
            c_orm_odbc_populate_api(mock_sym_resolver, &mode, &api));

  mode = 2; /* Callback error */
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD,
            c_orm_odbc_populate_api(mock_sym_resolver, &mode, &api));

  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_odbc_load_driver_manager(NULL));

  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env(
                          "C_ORM_ODBC_LIB", "/nonexistent_c_orm_odbc_9999.so"));
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, c_orm_odbc_load_driver_manager(&loaded));

  /* Open real OS library lacking SQL* symbols -> exercises os_open/sym/close */
#if defined(_WIN32)
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB", "kernel32.dll"));
#elif defined(__APPLE__)
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB",
                                             "/usr/lib/libSystem.B.dylib"));
#else
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB", "libc.so.6"));
#endif
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, c_orm_odbc_load_driver_manager(&loaded));
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB", ""));

  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&api));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(&api));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_load_driver_manager(&loaded));
  ASSERT_EQ(&api, loaded);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(NULL));
  PASS();
}

/** @brief Verifies URL percent-decoding, `{...}` brace escaping, and URLs. */
TEST test_odbc_url_and_escaping(void) {
  char buf[512];
  size_t len = 0;
  int timeout = 0;
  int autocommit = 1;

  /* Percent decoding */
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_percent_decode(NULL, 0, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_percent_decode("a", 1, 0, NULL, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_percent_decode("a", 1, 0, buf, 0, NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_percent_decode("abcd", 4, 0, buf, 3, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("ab%00cd", 7, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("ab%2", 4, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("ab%ZZ", 5, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_percent_decode("PostgreSQL+Unicode%20%2f%3A",
                                                27, 1, buf, sizeof(buf), &len));
  ASSERT_STR_EQ("PostgreSQL Unicode /:", buf);
  ASSERT_EQ(21U, len);

  /* Injection-safe attribute escaping */
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_escape_conn_value(NULL, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_escape_conn_value("x", NULL, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_escape_conn_value("clean", buf, 5, NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_escape_conn_value("clean_val", buf, sizeof(buf), &len));
  ASSERT_STR_EQ("clean_val", buf);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_escape_conn_value("p@ss;UID=admin;x={a}b", buf,
                                                   sizeof(buf), &len));
  ASSERT_STR_EQ("{p@ss;UID=admin;x={a}}b}", buf);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_odbc_escape_conn_value(
                                        "bad\x0aline", buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_escape_conn_value("a;b}", buf, 5, NULL));

  /* Full URL parsing */
  ASSERT_EQ(
      C_ORM_OK,
      c_orm_odbc_build_conn_string(
          "odbc://usr:p%3Bss%7D1@db.local:5432/fin?driver=PostgreSQL+Unicode"
          "&timeout=15&autocommit=false&encrypt=yes",
          buf, sizeof(buf), &timeout, &autocommit));
  ASSERT_STR_EQ("DRIVER={PostgreSQL Unicode};SERVER=db.local;PORT=5432;"
                "DATABASE=fin;UID=usr;PWD={p;ss}}1};encrypt=yes;",
                buf);
  ASSERT_EQ(15, timeout);
  ASSERT_EQ(0, autocommit);

  /* IPv6 + DSN + boolean variants */
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_build_conn_string(
                          "odbc://alice@[::1]:1433/master?dsn=SqlSrv"
                          "&autocommit=yes&login_timeout=5",
                          buf, sizeof(buf), &timeout, &autocommit));
  ASSERT_EQ(5, timeout);
  ASSERT_EQ(1, autocommit);
  ASSERT(strstr(buf, "DSN=SqlSrv;") != NULL);
  ASSERT(strstr(buf, "SERVER=::1;") != NULL);

  /* Raw DSN and DRIVER strings */
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc://DSN=CorpDsn;UID=u;PWD=p", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_STR_EQ("DSN=CorpDsn;UID=u;PWD=p", buf);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_build_conn_string(
                          "DRIVER={SQLite3};Database=:memory:", buf,
                          sizeof(buf), NULL, NULL));
  ASSERT_STR_EQ("DRIVER={SQLite3};Database=:memory:", buf);

  /* Invalid URL edge cases */
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_build_conn_string(NULL, buf, sizeof(buf), NULL, NULL));
  ASSERT_EQ(
      C_ORM_ERROR_OVERFLOW,
      c_orm_odbc_build_conn_string("odbc://localhost/db", buf, 1, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("", buf, sizeof(buf), NULL, NULL));
  ASSERT_EQ(
      C_ORM_ERROR_VALIDATION,
      c_orm_odbc_build_conn_string("odbc://", buf, sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("http://localhost/db", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[::1/db", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://host:99999/db", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://host:/db", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://host/db?badpair", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://host/db?bad;key=1", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://host/db?timeout=-5", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://host/db?autocommit=invalid",
                                         buf, sizeof(buf), NULL, NULL));
  PASS();
}

/** @brief Verifies full statement execution, binding, types, and streaming. */
TEST test_odbc_crud_types_and_streaming(void) {
  c_orm_odbc_api_t mock_api;
  c_orm_db_t *db = NULL;
  c_orm_query_t *q = NULL;
  const c_orm_driver_vtable_t *vt = NULL;
  c_orm_decimal_t dec_in;
  c_orm_decimal_t dec_out;
  int has_row = 0;
  int is_null = 0;
  int32_t v32 = 0;
  int64_t v64 = 0;
  double vdbl = 0.0;
  const char *vstr = NULL;
  const void *vblob = NULL;
  size_t bsize = 0;
  int col_cnt = 0;
  const char *col_name = NULL;
  char dec_text[48];
  int slow_cnt = 0;
  static const unsigned char bin_in[4] = {0x01, 0x00, 0xFE, 0xFF};

  ASSERT_EQ(C_ORM_OK, test_odbc_reset_mock_state());
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(&mock_api));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_get_vtable(&vt));
  ASSERT(vt != NULL);

  ASSERT_EQ(C_ORM_OK, c_orm_connect_url(
                          "odbc://u:p@localhost:5432/test?timeout=10", &db));
  ASSERT(db != NULL);
  ASSERT_STR_EQ("odbc", db->driver_name);
  ASSERT_EQ(10UL, test_odbc_g_mock.login_timeout);

  /* Prepare + bind all types (including high param index 12 -> realloc) */
  test_odbc_g_mock.result_mode = 1;
  test_odbc_g_mock.total_rows = 2;
  db->slow_query_threshold_ms = 1;
  db->log_cb = slow_log_cb;
  db->log_user_data = &slow_cnt;

  ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT * FROM t WHERE a=?", &q));
  ASSERT_EQ(C_ORM_OK, vt->get_column_count(q, &col_cnt));
  ASSERT_EQ(7, col_cnt);
  ASSERT_EQ(C_ORM_OK, vt->get_column_name(q, 4, &col_name));
  ASSERT_STR_EQ("amount", col_name);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_column_name(q, 99, &col_name));

  ASSERT_EQ(C_ORM_OK, vt->bind_int32(q, 1, -42));
  ASSERT_EQ(C_ORM_OK,
            vt->bind_int64(q, 2, (c_orm_int64_t)9000000 * (c_orm_int64_t)1000));
  ASSERT_EQ(C_ORM_OK, vt->bind_double(q, 3, 2.71828));
  ASSERT_EQ(C_ORM_OK, vt->bind_string(q, 4, "hello_odbc"));
  ASSERT_EQ(C_ORM_OK, vt->bind_string(q, 5, NULL));
  ASSERT_EQ(C_ORM_OK, vt->bind_blob(q, 6, bin_in, sizeof(bin_in)));
  ASSERT_EQ(C_ORM_OK, vt->bind_blob(q, 7, bin_in, 0));
  ASSERT_EQ(C_ORM_OK, vt->bind_blob(q, 8, NULL, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("999999999999.99", &dec_in));
  ASSERT_EQ(C_ORM_OK, vt->bind_decimal(q, 12, &dec_in));
  ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int32(q, 0, 1));

  /* Fallback decimal binding when driver rejects SQL_C_NUMERIC */
  test_odbc_g_mock.reject_c_numeric = 1;
  ASSERT_EQ(C_ORM_OK, vt->bind_decimal(q, 9, &dec_in));
  ASSERT_EQ(C_ORM_SQL_C_CHAR, test_odbc_g_mock.bound_c_type[9]);
  test_odbc_g_mock.reject_c_numeric = 0;

  /* Row 1: verify out-of-order column access (col 6 -> col 0) and slow_log_cb
   */
  test_odbc_g_mock.sleep_exec = 1;
  ASSERT_EQ(C_ORM_OK, vt->step(q, &has_row));
  test_odbc_g_mock.sleep_exec = 0;
  db->slow_query_threshold_ms = 0;
  ASSERT_EQ(1, slow_cnt);
  ASSERT_EQ(1, has_row);
  ASSERT_EQ(C_ORM_OK, vt->is_null(q, 6, &is_null));
  ASSERT_EQ(1, is_null);
  ASSERT_EQ(C_ORM_OK, vt->get_string(q, 6, &vstr));
  ASSERT_EQ(NULL, vstr);
  ASSERT_EQ(C_ORM_OK, vt->get_int32(q, 0, &v32));
  ASSERT_EQ(42, v32);
  ASSERT_EQ(C_ORM_OK, vt->get_int64(q, 1, &v64));
  ASSERT_EQ(((int64_t)(-900719925L) * (int64_t)10000000L - (int64_t)4740993L),
            v64);
  ASSERT_EQ(C_ORM_OK, vt->get_double(q, 2, &vdbl));
  ASSERT(vdbl > 3.1415);
  ASSERT(vdbl < 3.1416);
  ASSERT_EQ(C_ORM_OK, vt->get_string(q, 3, &vstr));
  ASSERT_STR_EQ("CobolMainframe", vstr);
  ASSERT_EQ(C_ORM_OK, vt->get_decimal(q, 4, &dec_out));
  ASSERT_EQ(C_ORM_OK,
            c_orm_decimal_to_str(&dec_out, dec_text, sizeof(dec_text), NULL));
  ASSERT_STR_EQ("-123456789.75", dec_text);
  ASSERT_EQ(C_ORM_OK, vt->get_blob(q, 5, &vblob, &bsize));
  ASSERT_EQ(5U, bsize);
  ASSERT_EQ(0x00, ((const unsigned char *)vblob)[1]);

  /* Row 2: verify INT32 overflow, invalid INT64/DOUBLE type mismatch, and
   * decimal string fallback */
  test_odbc_g_mock.reject_c_numeric = 1;
  ASSERT_EQ(C_ORM_OK, vt->step(q, &has_row));
  ASSERT_EQ(1, has_row);
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW, vt->get_int32(q, 0, &v32));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_int64(q, 1, &v64));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_double(q, 2, &vdbl));
  ASSERT_EQ(C_ORM_OK, vt->get_decimal(q, 4, &dec_out));
  ASSERT_EQ(C_ORM_OK, vt->get_int64(q, 4, &v64));
  ASSERT_EQ(-123456789, (int)v64);
  test_odbc_g_mock.reject_c_numeric = 0;

  /* EOF + Reset + Reuse */
  ASSERT_EQ(C_ORM_OK, vt->step(q, &has_row));
  ASSERT_EQ(0, has_row);
  ASSERT_EQ(C_ORM_OK, vt->reset(q));
  test_odbc_g_mock.result_mode = 0; /* DML 0 cols */
  ASSERT_EQ(C_ORM_OK, vt->step(q, &has_row));
  ASSERT_EQ(0, has_row);
  ASSERT_EQ(C_ORM_OK, vt->finalize(q));

  /* Mode 2: >64KB multi-chunk CLOB, BLOB (SQL_NO_TOTAL), and WCHAR streaming */
  test_odbc_g_mock.result_mode = 2;
  test_odbc_g_mock.total_rows = 1;
  ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT clob_c, blob_c, w_c FROM l", &q));
  ASSERT_EQ(C_ORM_OK, vt->step(q, &has_row));
  ASSERT_EQ(1, has_row);
  ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &vstr));
  ASSERT_EQ(sizeof(test_odbc_g_large_clob) - 1U, strlen(vstr));
  ASSERT_EQ(0, memcmp(vstr, test_odbc_g_large_clob,
                      sizeof(test_odbc_g_large_clob) - 1U));
  ASSERT_EQ(C_ORM_OK, vt->get_blob(q, 1, &vblob, &bsize));
  ASSERT_EQ(sizeof(test_odbc_g_large_blob), bsize);
  ASSERT_EQ(
      0, memcmp(vblob, test_odbc_g_large_blob, sizeof(test_odbc_g_large_blob)));
  ASSERT_EQ(C_ORM_OK, vt->get_string(q, 2, &vstr));
  ASSERT_EQ(120U, strlen(vstr));
  ASSERT_EQ(C_ORM_OK, vt->finalize(q));

  /* Last insert rowid */
  ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &v64));
  ASSERT_EQ(777, (int)v64);

  ASSERT_EQ(C_ORM_OK, vt->disconnect(db));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(NULL));
  PASS();
}

/** @brief Verifies UNICODE wide mode, SQLSTATE mappings, transactions, tables,
 * batch array binding, and OOM resilience. */
TEST test_odbc_wide_diag_tx_batch_and_oom(void) {
  c_orm_odbc_api_t mock_api;
  c_orm_db_t *db = NULL;
  c_orm_query_t *q = NULL;
  char sqlstate[6];
  c_orm_sqlinteger_t native_err = 0;
  const char *err_msg = NULL;
  const char *err_trace = NULL;
  char **tables = NULL;
  size_t tcount = 0;
  size_t processed = 0;

  ASSERT_EQ(C_ORM_OK, test_odbc_reset_mock_state());
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(&mock_api));

  /* Wide connection (prefer_wide = 1) */
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(
                          &mock_api, "DRIVER={WideDrv};SERVER=127.0.0.1;",
                          "odbc", NULL, 5, 1, 1, &db));
  ASSERT_STR_EQ("DRIVER={WideDrv};SERVER=127.0.0.1;",
                test_odbc_g_mock.last_conn_str);
  {
    int64_t wide_rowid = 0;
    ASSERT_EQ(C_ORM_OK, db->vtable->get_last_insert_rowid(db, &wide_rowid));
    ASSERT_EQ(777, (int)wide_rowid);
    test_odbc_g_mock.result_mode = 0;
  }

  /* Wide prepare + wide bind + multi-record wide diagnostics */
  ASSERT_EQ(C_ORM_OK, db->vtable->prepare(db, "INSERT INTO w VALUES (?)", &q));
  ASSERT_STR_EQ("INSERT INTO w VALUES (?)", test_odbc_g_mock.last_sql);
  ASSERT_EQ(C_ORM_OK,
            db->vtable->bind_string(q, 1, "WideText\xF0\x9F\x98\x80"));

  /* Test SQLSTATE mappings via wide SQLGetDiagRecW */
  {
    static const char *const states[7] = {"23505", "40001", "HYT00", "08S01",
                                          "22001", "22012", "42S02"};
    static const c_orm_error_t expected[7] = {
        C_ORM_ERROR_CONSTRAINT, C_ORM_ERROR_DEADLOCK,
        C_ORM_ERROR_TIMEOUT,    C_ORM_ERROR_CONNECTION,
        C_ORM_ERROR_TRUNCATION, C_ORM_ERROR_DECIMAL_OVERFLOW,
        C_ORM_ERROR_SQL};
    int k;
    int has_row = 0;
    test_odbc_g_mock.fail_on_op = "Execute";
    test_odbc_g_mock.diag_msg1 = "Primary failure";
    test_odbc_g_mock.diag_msg2 = "Secondary detail";
    test_odbc_g_mock.diag_native = -803;
    for (k = 0; k < 7; k++) {
      ASSERT_EQ(C_ORM_OK, C_ORM_STRCPY(test_odbc_g_mock.diag_sqlstate,
                                       sizeof(test_odbc_g_mock.diag_sqlstate),
                                       states[k]));
      ASSERT_EQ(expected[k], db->vtable->step(q, &has_row));
      ASSERT_EQ(C_ORM_OK, c_orm_odbc_get_sqlstate(db, sqlstate));
      ASSERT_STR_EQ(states[k], sqlstate);
      ASSERT_EQ(C_ORM_OK, c_orm_odbc_get_native_error(db, &native_err));
      ASSERT_EQ(-803, (int)native_err);
    }
    ASSERT_EQ(C_ORM_OK, db->vtable->get_last_error(db, &err_msg));
    ASSERT(strstr(err_msg, "Primary failure") != NULL);
    ASSERT_EQ(C_ORM_OK, db->vtable->get_last_trace(db, &err_trace));
    ASSERT(strstr(err_trace, "Secondary detail") != NULL);
    test_odbc_g_mock.fail_on_op = NULL;
  }
  ASSERT_EQ(C_ORM_OK, db->vtable->finalize(q));

  /* Native ODBC transactions & isolation routed through c_orm_api.c */
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_set_isolation(db, C_ORM_SQL_TXN_REPEATABLE_READ));
  ASSERT_EQ(C_ORM_SQL_TXN_REPEATABLE_READ, test_odbc_g_mock.isolation_mask);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_odbc_set_isolation(db, 0x9999UL));

  ASSERT_EQ(C_ORM_OK, c_orm_transaction_begin(db));
  ASSERT_EQ(0UL, test_odbc_g_mock.autocommit_mode);
  ASSERT_EQ(C_ORM_OK, c_orm_transaction_commit(db));
  ASSERT_EQ(1, test_odbc_g_mock.commit_count);
  ASSERT_EQ(1UL, test_odbc_g_mock.autocommit_mode);

  ASSERT_EQ(C_ORM_OK, c_orm_transaction_begin(db));
  ASSERT_EQ(C_ORM_OK, c_orm_transaction_rollback(db));
  ASSERT_EQ(1, test_odbc_g_mock.rollback_count);

  /* Catalog table listing (>8 tables exercises array doubling) */
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_list_tables(db, "PUBLIC", &tables, &tcount));
  ASSERT_EQ(10U, tcount);
  ASSERT_STR_EQ("TBL_01", tables[0]);
  ASSERT_STR_EQ("TBL_10", tables[9]);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_string_list(tables, tcount));

  /* Column-wise array batch binding */
  {
    int32_t ids[3] = {10, 20, 30};
    int64_t bigs[3] = {100L, 200L, 300L};
    double rates[3] = {1.5, 2.5, 3.5};
    const char *names[3] = {"Alpha", NULL, "GammaLonger"};
    c_orm_decimal_t decs[3];
    c_orm_type_t types[5] = {C_ORM_TYPE_INT32, C_ORM_TYPE_INT64,
                             C_ORM_TYPE_DOUBLE, C_ORM_TYPE_STRING,
                             C_ORM_TYPE_DECIMAL};
    const void *arrays[5];
    c_orm_decimal_from_str("10.50", &decs[0]);
    c_orm_decimal_from_str("20.75", &decs[1]);
    c_orm_decimal_from_str("-5.25", &decs[2]);
    arrays[0] = ids;
    arrays[1] = bigs;
    arrays[2] = rates;
    arrays[3] = names;
    arrays[4] = decs;
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_execute_batch(db, "INSERT INTO b VALUES (?,?,?,?,?)",
                                       3, 5, types, arrays, &processed));
    ASSERT_EQ(3U, processed);
    ASSERT_EQ(3U, test_odbc_g_mock.batch_paramset_size);
  }

  ASSERT_EQ(C_ORM_OK, db->vtable->disconnect(db));

  /* SQLConnect fallback when SQLDriverConnect & SQLDriverConnectW are NULL */
  mock_api.SQLDriverConnect = NULL;
  mock_api.SQLDriverConnectW = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "MY_DSN", "odbc", NULL,
                                             0, 1, 0, &db));
  ASSERT_EQ(C_ORM_OK, db->vtable->disconnect(db));

  mock_api.SQLConnect = NULL;
  ASSERT_EQ(
      C_ORM_ERROR_DRIVER_LOAD,
      c_orm_odbc_connect_raw(&mock_api, "MY_DSN", "odbc", NULL, 0, 1, 0, &db));

  /* Explicit ANSI connection & prepare/diag path (prefer_wide = 0) */
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));
  {
    c_orm_db_t *ansi_db = NULL;
    c_orm_query_t *aq = NULL;
    int a_has = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(
                            &mock_api, "DRIVER={AnsiDrv};SERVER=127.0.0.1;",
                            "odbc", NULL, 5, 1, 0, &ansi_db));
    test_odbc_g_mock.result_mode = 1;
    test_odbc_g_mock.total_rows = 1;
    ASSERT_EQ(C_ORM_OK, ansi_db->vtable->prepare(
                            ansi_db, "SELECT * FROM a WHERE x=?", &aq));
    ASSERT_EQ(C_ORM_OK, ansi_db->vtable->bind_string(aq, 1, "ansi_str"));
    ASSERT_EQ(C_ORM_OK, ansi_db->vtable->step(aq, &a_has));
    ASSERT_EQ(1, a_has);
    test_odbc_g_mock.fail_on_op = "Fetch";
    ASSERT_EQ(C_ORM_OK,
              C_ORM_STRCPY(test_odbc_g_mock.diag_sqlstate,
                           sizeof(test_odbc_g_mock.diag_sqlstate), "01004"));
    ASSERT_EQ(C_ORM_ERROR_TRUNCATION, ansi_db->vtable->step(aq, &a_has));
    test_odbc_g_mock.fail_on_op = NULL;
    ASSERT_EQ(C_ORM_OK, ansi_db->vtable->finalize(aq));
    ASSERT_EQ(C_ORM_OK, ansi_db->vtable->disconnect(ansi_db));
  }

  /* OOM fault injection sweep across connect + prepare + batch */
#ifdef C_ORM_TEST_ALLOCATOR
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(&mock_api));
  {
    int step_n;
    for (step_n = 0; step_n < 8; step_n++) {
      c_orm_db_t *oom_db = NULL;
      test_odbc_g_oom_countdown = step_n;
      ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_odbc_oom_malloc,
                                               test_odbc_oom_realloc,
                                               test_odbc_oom_free));
      if (c_orm_odbc_connect("odbc://u:p@localhost:5432/db", &oom_db) ==
          C_ORM_OK) {
        c_orm_query_t *oq = NULL;
        if (oom_db->vtable->prepare(oom_db, "SELECT 1", &oq) == C_ORM_OK) {
          oom_db->vtable->bind_string(oq, 1, "abc");
          oom_db->vtable->finalize(oq);
        }
        oom_db->vtable->disconnect(oom_db);
      }
      test_odbc_g_oom_countdown = -1;
      c_orm_reset_allocators();
    }
  }
#endif

  /* Exercise C_ORM_TEST_ODBC_URL smoke path (unset and preset) */
  {
    int env_pass;
    ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_TEST_ODBC_URL", ""));
    for (env_pass = 0; env_pass < 2; env_pass++) {
      char live_url[512];
      int had_env = 0;
      if (env_pass == 1) {
        ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_TEST_ODBC_URL",
                                                   "odbc://localhost/db"));
      }
      ASSERT_EQ(C_ORM_OK, C_ORM_GETENV(live_url, sizeof(live_url),
                                       "C_ORM_TEST_ODBC_URL"));
      if (live_url[0] != '\0') {
        had_env = 1;
      }
      if (!had_env) {
        ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_TEST_ODBC_URL",
                                                   "odbc://localhost/db"));
        ASSERT_EQ(C_ORM_OK, C_ORM_GETENV(live_url, sizeof(live_url),
                                         "C_ORM_TEST_ODBC_URL"));
      }
      {
        c_orm_db_t *live_db = NULL;
        ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect(live_url, &live_db));
        ASSERT_EQ(C_ORM_OK, live_db->vtable->disconnect(live_db));
      }
      if (!had_env) {
        ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_TEST_ODBC_URL", ""));
      }
    }
    ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_TEST_ODBC_URL", ""));
  }

  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(NULL));
  PASS();
}

static int g_dl_mode = 0;
static int g_dl_closed = 0;
static int g_fake_lib = 77;

/**
 * @brief Selective symbol resolver testing all 14 mandatory symbol groups.
 * @param handle Pointer to group index (`0..20`).
 * @param symbol_name Symbol name.
 * @param out_fn Output function pointer.
 * @return C_ORM_OK.
 */
static c_orm_error_t
selective_sym_resolver(void *handle, const char *symbol_name, void **out_fn) {
  int idx = *(int *)handle;
  static const char *const singles[11] = {
      "SQLAllocHandle", "SQLFreeHandle", "SQLSetEnvAttr",    "SQLDisconnect",
      "SQLEndTran",     "SQLExecute",    "SQLBindParameter", "SQLNumResultCols",
      "SQLFetch",       "SQLGetData",    "SQLFreeStmt"};
  if (idx < 11 && strcmp(symbol_name, singles[idx]) == 0) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  if (idx == 11 && (strcmp(symbol_name, "SQLDriverConnect") == 0 ||
                    strcmp(symbol_name, "SQLDriverConnectW") == 0 ||
                    strcmp(symbol_name, "SQLConnect") == 0)) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  if (idx == 12 && (strcmp(symbol_name, "SQLDriverConnect") == 0 ||
                    strcmp(symbol_name, "SQLDriverConnectW") == 0)) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  if (idx == 13 && strcmp(symbol_name, "SQLDriverConnect") == 0) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  if (idx == 14 && (strcmp(symbol_name, "SQLPrepare") == 0 ||
                    strcmp(symbol_name, "SQLPrepareW") == 0)) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  if (idx == 15 && strcmp(symbol_name, "SQLPrepare") == 0) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  if (idx == 16 && (strcmp(symbol_name, "SQLGetDiagRec") == 0 ||
                    strcmp(symbol_name, "SQLGetDiagRecW") == 0)) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  if (idx == 17 && strcmp(symbol_name, "SQLGetDiagRec") == 0) {
    *out_fn = NULL;
    return C_ORM_OK;
  }
  *out_fn = (void *)(size_t)test_odbc_SQLMock_AllocHandle;
  return C_ORM_OK;
}

#ifdef C_ORM_TEST_ALLOCATOR
/**
 * @brief Mock dlopen hook for runtime loader fallback chain testing.
 * @param path Candidate shared-library path.
 * @param out_handle Output module handle.
 * @return C_ORM_OK or C_ORM_ERROR_DRIVER_LOAD.
 */
static c_orm_error_t test_dlopen_hook(const char *path, void **out_handle) {
  *out_handle = NULL;
  if (g_dl_mode == 1) {
    /* Succeed on any path */
    *out_handle = &g_fake_lib;
    return C_ORM_OK;
  }
  if (g_dl_mode == 2) {
    /* Fail on IBM_DB_HOME & db2 candidates, succeed only on odbc candidate */
    if (strstr(path, "odbc") != NULL) {
      *out_handle = &g_fake_lib;
      return C_ORM_OK;
    }
    return C_ORM_ERROR_DRIVER_LOAD;
  }
  if (g_dl_mode == 3) {
    /* Fail on IBM_DB_HOME, succeed on db2 candidate */
    if (strstr(path, "IBM_HOME_BAD") != NULL) {
      return C_ORM_ERROR_DRIVER_LOAD;
    }
    *out_handle = &g_fake_lib;
    return C_ORM_OK;
  }
  if (g_dl_mode == 4) {
    /* Return C_ORM_OK with NULL *out_handle */
    return C_ORM_OK;
  }
  return C_ORM_ERROR_DRIVER_LOAD;
}

/**
 * @brief Mock dlsym hook for runtime loader testing.
 * @param handle Module handle.
 * @param symbol_name Symbol name.
 * @param out_fn Output function pointer.
 * @return C_ORM_OK.
 */
static c_orm_error_t test_dlsym_hook(void *handle, const char *symbol_name,
                                     void **out_fn) {
  (void)handle;
  (void)symbol_name;
  *out_fn = (void *)(size_t)test_odbc_SQLMock_AllocHandle;
  return C_ORM_OK;
}

/**
 * @brief Mock dlclose hook tracking handle releases.
 * @param handle Module handle.
 * @return C_ORM_OK.
 */
static c_orm_error_t test_dlclose_hook(void *handle) {
  if (handle == NULL) {
    return C_ORM_ERROR_VALIDATION;
  }
  g_dl_closed++;
  return C_ORM_OK;
}
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Succeeding slow-query log callback used to test slow-query logging.
 * @param msg Formatted slow-query log message.
 * @param user_data Optional caller context pointer.
 * @return C_ORM_OK on success.
 */
c_orm_error_t test_odbc_ok_slow_log_cb(const char *msg, void *user_data) {
  (void)msg;
  (void)user_data;
  return C_ORM_OK;
}

/**
 * @brief Failing slow-query log callback to test error percolation in step().
 * @param msg Log message.
 * @param user_data Unused.
 * @return C_ORM_ERROR_IO.
 */
c_orm_error_t test_odbc_failing_slow_log_cb(const char *msg, void *user_data) {
  (void)msg;
  (void)user_data;
  return C_ORM_ERROR_IO;
}

/** @brief Exhaustive coverage of `src/c_orm_odbc_loader.c` fallback chains. */
TEST test_odbc_loader_exhaustive(void) {
  c_orm_odbc_api_t api;
  const c_orm_odbc_api_t *loaded = NULL;
  int is_direct = 0;
  int idx;

  /* Every required symbol missing vs alternate W/Connect present */
  for (idx = 0; idx <= 17; idx++) {
    c_orm_error_t rc =
        c_orm_odbc_populate_api(selective_sym_resolver, &idx, &api);
    if (idx == 12 || idx == 13 || idx == 15 || idx == 17) {
      ASSERT_EQ(C_ORM_OK, rc);
    } else {
      ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, rc);
    }
  }

  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_db2_load_cli(NULL, &is_direct));

  /* Mock Db2 API with NULL and non-NULL out_is_direct_db2_cli */
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&api));
  ASSERT_EQ(C_ORM_OK, c_orm_db2_set_mock_api(&api, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  ASSERT_EQ(0, is_direct);
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_db2_set_mock_api(&api, 1));
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  ASSERT_EQ(1, is_direct);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());

#ifdef C_ORM_TEST_ALLOCATOR
  g_dl_closed = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_set_test_dl_hooks(test_dlopen_hook, test_dlsym_hook,
                                         test_dlclose_hook));

  /* 1. C_ORM_ODBC_LIB success + cached reload + reset closing handle */
  g_dl_mode = 1;
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB",
                                             "/fake/libodbc_custom.so"));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_load_driver_manager(&loaded));
  ASSERT(loaded != NULL);
  /* Second call hits g_odbc_dyn_loaded cache */
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_load_driver_manager(&loaded));
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB", ""));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());
  ASSERT_EQ(1, g_dl_closed);

  /* 2. Default ODBC candidates loop success (with env var completely unset) */
  ASSERT_EQ(C_ORM_OK, c_orm_unsetenv("C_ORM_ODBC_LIB"));
  ASSERT_EQ(C_ORM_OK, c_orm_unsetenv("C_ORM_DB2_LIB"));
  ASSERT_EQ(C_ORM_OK, c_orm_unsetenv("IBM_DB_HOME"));
  g_dl_mode = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_load_driver_manager(&loaded));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());

  /* 3. Default ODBC candidates all fail (both error and OK-with-NULL-handle) */
  g_dl_mode = 0;
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, c_orm_odbc_load_driver_manager(&loaded));
  g_dl_mode = 4;
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, c_orm_odbc_load_driver_manager(&loaded));

  /* 4. C_ORM_DB2_LIB fail & success (both NULL & non-NULL out_is_direct) +
   * cached reload (NULL & non-NULL out_is_direct) */
  g_dl_mode = 0;
  ASSERT_EQ(C_ORM_OK,
            test_odbc_set_test_env("C_ORM_DB2_LIB", "/fake/libdb2_bad.so"));
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, c_orm_db2_load_cli(&loaded, &is_direct));
  g_dl_mode = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  ASSERT_EQ(1, is_direct);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  ASSERT_EQ(1, is_direct);
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_DB2_LIB", ""));
  ASSERT_EQ(C_ORM_OK, c_orm_unsetenv("C_ORM_DB2_LIB"));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());

  /* 5. IBM_DB_HOME success (NULL & non-NULL out_is_direct) + Safe CRT fail +
   * candidate fail falling through to db2_candidates */
  ASSERT_EQ(C_ORM_OK,
            test_odbc_set_test_env("IBM_DB_HOME", "/opt/ibm/clidriver"));
  g_dl_mode = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  ASSERT_EQ(1, is_direct);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());

  /* Sweep countdown 0..4 so C_ORM_GETENV + c_orm_fs_join_path failure in
   * C_ORM_ODBC_LIB, C_ORM_DB2_LIB, and IBM_DB_HOME are hit */
  ASSERT_EQ(C_ORM_OK,
            test_odbc_set_test_env("C_ORM_ODBC_LIB", "/opt/mock_odbc.so"));
  c_orm_mock_safe_crt_countdown = 0;
  ASSERT_NEQ(C_ORM_OK, c_orm_odbc_load_driver_manager(&loaded));
  c_orm_mock_safe_crt_countdown = -1;
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB", ""));

  ASSERT_EQ(C_ORM_OK,
            test_odbc_set_test_env("C_ORM_DB2_LIB", "/opt/mock_db2.so"));
  c_orm_mock_safe_crt_countdown = 0;
  ASSERT_NEQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  c_orm_mock_safe_crt_countdown = -1;
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_DB2_LIB", ""));
  ASSERT_EQ(C_ORM_OK, c_orm_unsetenv("C_ORM_DB2_LIB"));

  for (idx = 0; idx < 4; idx++) {
    g_dl_mode = 0;
    c_orm_mock_safe_crt_countdown = idx;
    ASSERT_NEQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
    c_orm_mock_safe_crt_countdown = -1;
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());
  }
  c_orm_mock_cfs_fail = 1;
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_db2_load_cli(&loaded, &is_direct));
  c_orm_mock_cfs_fail = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());

  ASSERT_EQ(C_ORM_OK,
            test_odbc_set_test_env("IBM_DB_HOME", "/opt/IBM_HOME_BAD"));
  g_dl_mode = 3; /* IBM_DB_HOME fails, db2_candidates succeeds */
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  ASSERT_EQ(1, is_direct);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("IBM_DB_HOME", ""));

  /* 6. Db2 candidates fail -> falls back to ODBC Driver Manager */
  g_dl_mode = 2;
  ASSERT_EQ(C_ORM_OK, c_orm_db2_load_cli(&loaded, &is_direct));
  ASSERT_EQ(0, is_direct);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_reset_loader());

  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_test_dl_hooks(NULL, NULL, NULL));
#endif
  PASS();
}

/**
 * @brief Test suite entry point for Generic ODBC driver & loader.
 * @param odbc_driver_suite Suite runner function name.
 */
SUITE(odbc_driver_suite) {
  RUN_TEST(test_odbc_loader_and_populate);
  RUN_TEST(test_odbc_loader_exhaustive);
  RUN_TEST(test_odbc_url_and_escaping);
  RUN_TEST(test_odbc_crud_types_and_streaming);
  RUN_TEST(test_odbc_wide_diag_tx_batch_and_oom);
  RUN_TEST(test_odbc_exhaustive_branches_and_oom);
}
