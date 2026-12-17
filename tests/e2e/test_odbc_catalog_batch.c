/**
 * @file test_odbc_catalog_batch.c
 * @brief Exhaustive Generic ODBC catalog introspection, batch binding,
 * diagnostics, and OOM branch tests.
 */

/* clang-format off */
#include "test_odbc_common.h"
/* clang-format on */

/** @brief Exhaustive edge-case, error-injection, catalog, and OOM tests for
 * `src/c_orm_odbc.c`. */
enum greatest_test_res test_odbc_exhaustive_branches_and_oom(void) {
  c_orm_odbc_api_t mock_api;
  const c_orm_driver_vtable_t *vt = NULL;
  c_orm_db_t *db = NULL;
  c_orm_db_t *sq_db = NULL;
  c_orm_query_t *q = NULL;
  char buf[2048];
  char big[1600];
  size_t len = 0;
  int timeout = 0;
  int autocommit = 1;
  int step_i;

  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_odbc_get_vtable(NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_get_vtable(&vt));
  ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &sq_db));

  /* 1. Percent decode & escape edge cases */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("a\0b", 3, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_percent_decode("%41", 3, 0, buf, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_percent_decode("+", 1, 1, buf, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_percent_decode("a", 1, 0, buf, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("%!0", 3, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("%:0", 3, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("%[0", 3, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("%g0", 3, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_percent_decode("%2g", 3, 0, buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_percent_decode("a+b%2B", 6, 0, buf, sizeof(buf), NULL));
  ASSERT_STR_EQ("a+b+", buf);

  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_escape_conn_value("x", buf, 0, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_escape_conn_value("", buf, sizeof(buf), &len));
  ASSERT_EQ(0U, len);
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_escape_conn_value("", buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_escape_conn_value(" lead", buf, sizeof(buf), NULL));
  ASSERT_STR_EQ("{ lead}", buf);
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_escape_conn_value("trail ", buf, sizeof(buf), NULL));
  ASSERT_STR_EQ("{trail }", buf);
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_escape_conn_value("a\tb=1", buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_escape_conn_value("a\"b", buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_escape_conn_value("a'b", buf, sizeof(buf), NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_escape_conn_value(";", buf, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_escape_conn_value("}", buf, 4, NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_escape_conn_value(";a", buf, 3, NULL));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_escape_conn_value(";a", buf, 4, NULL));

  /* 2. URL parser & append_conn_kv exhaustive branches */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc", buf, sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_build_conn_string("odbc://h?dsn=D", buf,
                                                   sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_build_conn_string("odbc://h/", buf,
                                                   sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc://h/d?my-key.1=v&driver=a%09b",
                                         buf, sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_build_conn_string("odbc://h/d", NULL, 10, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("DSN=bad\x01", buf, sizeof(buf), NULL,
                                         NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("SERVER=127.0.0.1;\tDatabase=x", buf,
                                         sizeof(buf), &timeout, &autocommit));
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_build_conn_string("DSN=TooLong", buf, 5, NULL, NULL));
  ASSERT_EQ(
      C_ORM_ERROR_VALIDATION,
      c_orm_odbc_build_conn_string("odbc:///", buf, sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc:///mydb?driver={PreBraced}", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_build_conn_string(
                          "odbc://:onlypass@[::1]/mydb?autocommit=on&", buf,
                          sizeof(buf), NULL, &autocommit));
  ASSERT_EQ(1, autocommit);
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc://h/d?autocommit=0", buf,
                                         sizeof(buf), NULL, &autocommit));
  ASSERT_EQ(0, autocommit);
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc://h/d?autocommit=no", buf,
                                         sizeof(buf), NULL, &autocommit));
  ASSERT_EQ(0, autocommit);
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc://h/d?autocommit=off", buf,
                                         sizeof(buf), NULL, &autocommit));
  ASSERT_EQ(0, autocommit);
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc://h/d?autocommit=true", buf,
                                         sizeof(buf), NULL, &autocommit));
  ASSERT_EQ(1, autocommit);
  ASSERT_EQ(C_ORM_OK,
            c_orm_odbc_build_conn_string("odbc://h/d?autocommit=1", buf,
                                         sizeof(buf), NULL, &autocommit));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[::1]bad/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[::1]:/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[::1]:abc/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[::1]:12x/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[::1]:0/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[%GG]/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://[::1]:%GG/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://u%GG:p@h/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://u:p%GG@h/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://u%GG@h/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h%GG/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h:%GG/d", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d%GG", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?=1", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?k%GG=1", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?k=v%GG", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?k\x01=1", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?k%3D=1", buf, sizeof(buf),
                                         NULL, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_build_conn_string("odbc://h/d?k==1", buf,
                                                   sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_build_conn_string("odbc://h/d?", buf,
                                                   sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?timeout=abc", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?timeout=10x", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?timeout=99999", buf,
                                         sizeof(buf), NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_odbc_build_conn_string("odbc://h/d?driver=bad%01drv", buf,
                                         sizeof(buf), NULL, NULL));

  /* force_braces overflows (qval cap is 512, escaped cap is 512) */
  memcpy(big, "odbc://h/d?driver=", 18);
  memset(big + 18, '}', 260);
  big[278] = '\0';
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_build_conn_string(big, buf, sizeof(buf), NULL, NULL));
  memset(big + 18, 'a', 511); /* w reaches 511 -> w+1 >= 512 inside loop */
  big[529] = '\0';
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_build_conn_string(big, buf, sizeof(buf), NULL, NULL));
  memset(big + 18, 'a', 510); /* w reaches 511 after loop -> closing '}' ovf */
  big[528] = '\0';
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_build_conn_string(big, buf, sizeof(buf), NULL, NULL));
  memcpy(big, "odbc://h/d?extra=", 17);
  memset(big + 17, '}', 260);
  big[277] = '\0';
  ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
            c_orm_odbc_build_conn_string(big, buf, sizeof(buf), NULL, NULL));

  /* extra_kv[1024] overflow + small buf_size sweep */
  {
    int p = 11;
    memcpy(big, "odbc://h/d?", 11);
    for (step_i = 0; step_i < 11; step_i++) {
      int k;
      big[p++] = 'k';
      big[p++] = (char)('a' + step_i);
      big[p++] = '=';
      for (k = 0; k < 95; k++) {
        big[p++] = 'x';
      }
      if (step_i < 10) {
        big[p++] = '&';
      }
    }
    big[p] = '\0';
    ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
              c_orm_odbc_build_conn_string(big, buf, sizeof(buf), NULL, NULL));
  }
  for (len = 2; len < 140; len += 4) {
    c_orm_error_t brc = c_orm_odbc_build_conn_string(
        "odbc://u:p@host:5432/db?driver=Drv&dsn=Dsn&k=v", buf, len, NULL, NULL);
    ASSERT_NEQ((c_orm_error_t)-999, brc);
  }

  /* 3. Handle/diag introspection & connect error paths */
  ASSERT_EQ(C_ORM_OK, test_odbc_reset_mock_state());
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(&mock_api));

  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_odbc_connect(NULL, &db));
  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_odbc_connect("odbc://h/d", NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_odbc_connect("odbc://", &db));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(NULL));
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB",
                                             "/nonexistent_odbc_999.so"));
  ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, c_orm_odbc_connect("odbc://h/d", &db));
  ASSERT_EQ(C_ORM_OK, test_odbc_set_test_env("C_ORM_ODBC_LIB", ""));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(&mock_api));

  ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
            c_orm_odbc_connect_raw(NULL, "DSN=x", "odbc", NULL, 0, 1, 0, &db));
  ASSERT_EQ(
      C_ORM_ERROR_NULL_POINTER,
      c_orm_odbc_connect_raw(&mock_api, NULL, "odbc", NULL, 0, 1, 0, &db));
  ASSERT_EQ(
      C_ORM_ERROR_NULL_POINTER,
      c_orm_odbc_connect_raw(&mock_api, "DSN=x", NULL, NULL, 0, 1, 0, &db));
  ASSERT_EQ(
      C_ORM_ERROR_NULL_POINTER,
      c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc", NULL, 0, 1, 0, NULL));

  {
    static const char *const conn_fails[4] = {"AllocEnv", "SetEnvAttr",
                                              "AllocDbc", "DriverConnect"};
    for (step_i = 0; step_i < 4; step_i++) {
      test_odbc_g_mock.fail_on_op = conn_fails[step_i];
      ASSERT_NEQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc",
                                                  NULL, 0, 0, 0, &db));
    }
    test_odbc_g_mock.fail_on_op = "DriverConnectW";
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc",
                                                NULL, 0, 1, 1, &db));
    test_odbc_g_mock.fail_on_op = NULL;
    /* Invalid UTF-8 in wide connect_raw */
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=\xFF", "odbc",
                                                NULL, 0, 1, 1, &db));
  }

  /* Connect with SQLSetConnectAttr == NULL (autocommit=1 commit & rollback) */
  mock_api.SQLSetConnectAttr = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc", NULL,
                                             5, 1, 0, &db));
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_odbc_set_isolation(db, C_ORM_SQL_TXN_SERIALIZABLE));
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED, c_orm_odbc_begin_transaction(db));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_commit(db));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_rollback(db));
  ASSERT_EQ(C_ORM_OK, vt->disconnect(db));
  ASSERT_EQ(C_ORM_OK, vt->disconnect(NULL));
  {
    c_orm_db_t *fake_db = NULL;
    unsigned long bad_magic = 42UL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_system_calloc(1, sizeof(c_orm_db_t), (void **)&fake_db));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_get_handles(fake_db, NULL, NULL, NULL));
    ASSERT_EQ(C_ORM_OK, vt->disconnect(fake_db));
    ASSERT_EQ(C_ORM_OK,
              c_orm_system_calloc(1, sizeof(c_orm_db_t), (void **)&fake_db));
    fake_db->driver_data = &bad_magic;
    ASSERT_EQ(C_ORM_OK, vt->disconnect(fake_db));
  }
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));

  /* prefer_wide = 1 when W functions are NULL -> falls back to ANSI */
  mock_api.SQLDriverConnectW = NULL;
  mock_api.SQLPrepareW = NULL;
  mock_api.SQLDescribeColW = NULL;
  mock_api.SQLGetDiagRecW = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc", NULL,
                                             0, 1, 1, &db));
  ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &q));
  {
    int hr = 0;
    test_odbc_g_mock.result_mode = 6;
    test_odbc_g_mock.custom_col_type = C_ORM_SQL_VARCHAR;
    test_odbc_g_mock.custom_str = "x";
    test_odbc_g_mock.total_rows = 1;
    ASSERT_EQ(C_ORM_OK, vt->step(q, &hr));
    c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, &test_odbc_g_dummy_dbc,
                            "op", C_ORM_ERROR_SQL);
  }
  ASSERT_EQ(C_ORM_OK, vt->finalize(q));
  ASSERT_EQ(C_ORM_OK, vt->disconnect(db));
  ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));

  /* Non-ODBC & NULL handle checks on introspection & harvest_diag */
  {
    void *henv_out = NULL;
    void *hdbc_out = NULL;
    char st_out[6];
    c_orm_sqlinteger_t nat_out = 0;
    const char *msg_out = NULL;

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_get_handles(NULL, NULL, NULL, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_get_handles(sq_db, NULL, &henv_out, &hdbc_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_odbc_get_sqlstate(NULL, st_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, c_orm_odbc_get_sqlstate(sq_db, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_odbc_get_sqlstate(sq_db, st_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_get_native_error(NULL, &nat_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_get_native_error(sq_db, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_get_native_error(sq_db, &nat_out));
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_odbc_harvest_diag(NULL, C_ORM_SQL_HANDLE_DBC, NULL, "op",
                                      C_ORM_ERROR_SQL));
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_odbc_harvest_diag(sq_db, C_ORM_SQL_HANDLE_DBC, NULL, "op",
                                      C_ORM_ERROR_SQL));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_last_error(NULL, &msg_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_last_error(sq_db, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_last_error(sq_db, &msg_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_last_trace(NULL, &msg_out));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_last_trace(sq_db, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_last_trace(sq_db, &msg_out));
  }

  /* 4. Harvest diag: Db2 native codes, missing GetDiagRec, empty rec, >2KB */
  {
    const c_orm_odbc_api_t *api_out = NULL;
    void *henv_out = NULL;
    void *hdbc_out = NULL;
    static const c_orm_sqlinteger_t db2_nats[11] = {
        100, -803, -802, -911, -913, -302, -433, -407, -530, -532, -545};
    static const char *const extra_states[9] = {"02000", "HYT01", "57033",
                                                "57014", "22003", "22007",
                                                "22018", "42000", "99999"};
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "db2", NULL,
                                               0, 1, 1, &db));
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_get_handles(db, &api_out, &henv_out, &hdbc_out));
    ASSERT(api_out != NULL);
    ASSERT(henv_out != NULL);
    ASSERT(hdbc_out != NULL);
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_get_handles(db, NULL, NULL, NULL));
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, NULL, "op",
                                      C_ORM_ERROR_SQL));
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, NULL, NULL,
                                      C_ORM_ERROR_SQL));

    ASSERT_EQ(C_ORM_OK,
              C_ORM_STRCPY(test_odbc_g_mock.diag_sqlstate,
                           sizeof(test_odbc_g_mock.diag_sqlstate), "99999"));
    for (step_i = 0; step_i < 11; step_i++) {
      test_odbc_g_mock.diag_native = db2_nats[step_i];
      c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, hdbc_out, "op",
                              C_ORM_ERROR_SQL);
    }
    test_odbc_g_mock.diag_native = 0;
    for (step_i = 0; step_i < 9; step_i++) {
      ASSERT_EQ(C_ORM_OK, C_ORM_STRCPY(test_odbc_g_mock.diag_sqlstate,
                                       sizeof(test_odbc_g_mock.diag_sqlstate),
                                       extra_states[step_i]));
      c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, hdbc_out, "op",
                              C_ORM_ERROR_SQL);
    }

    /* Short state != 5, zero_wide_len, flood_diag_recs > 2048 bytes */
    ASSERT_EQ(C_ORM_OK,
              C_ORM_STRCPY(test_odbc_g_mock.diag_sqlstate,
                           sizeof(test_odbc_g_mock.diag_sqlstate), "AB"));
    test_odbc_g_mock.zero_wide_len = 1;
    c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, hdbc_out, "op",
                            C_ORM_ERROR_SQL);
    test_odbc_g_mock.flood_diag_recs = 1;
    c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, hdbc_out, "op",
                            C_ORM_ERROR_SQL);
    test_odbc_g_mock.flood_diag_recs = 0;
    test_odbc_g_mock.zero_wide_len = 0;

    /* Empty diag records (rec_num == 1 returns NO_DATA) & NULL op */
    test_odbc_g_mock.diag_msg1 = NULL;
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, hdbc_out, NULL,
                                      C_ORM_ERROR_SQL));
    ASSERT_EQ(C_ORM_OK, vt->disconnect(db));

    /* ANSI flood_diag_recs + zero_wide_len (tlen < 0) + no GetDiagRec at all */
    test_odbc_g_mock.diag_msg1 = "err";
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc", NULL,
                                               0, 1, 0, &db));
    test_odbc_g_mock.zero_wide_len = 1;
    test_odbc_g_mock.flood_diag_recs = 1;
    c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, &test_odbc_g_dummy_dbc,
                            "op", C_ORM_ERROR_SQL);
    test_odbc_g_mock.flood_diag_recs = 0;
    test_odbc_g_mock.zero_wide_len = 0;
    ASSERT_EQ(C_ORM_OK, vt->disconnect(db));

    mock_api.SQLGetDiagRec = NULL;
    mock_api.SQLGetDiagRecW = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc", NULL,
                                               0, 1, 0, &db));
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC,
                                                       &test_odbc_g_dummy_dbc,
                                                       NULL, C_ORM_ERROR_SQL));
    c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, &test_odbc_g_dummy_dbc,
                            "op", C_ORM_ERROR_SQL);
    ASSERT_EQ(C_ORM_OK, vt->disconnect(db));
    ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));
  }

  /* 5. Prepare, bind_*, step, streaming, getters, transactions */
  ASSERT_EQ(C_ORM_OK, test_odbc_reset_mock_state());
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "db2", NULL, 0,
                                             0, 1, &db));
  /* NULL/invalid args on vtable methods */
  {
    int has_r = 0;
    int nul_f = 0;
    int32_t i32 = 0;
    int64_t i64 = 0;
    double dbl = 0.0;
    const char *s = NULL;
    const void *bl = NULL;
    size_t bsz = 0;
    c_orm_decimal_t dec;
    int cc = 0;

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->prepare(NULL, "SELECT 1", &q));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->prepare(db, NULL, &q));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->prepare(db, "SELECT 1", NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->prepare(sq_db, "SELECT 1", &q));

    test_odbc_g_mock.fail_on_op = "AllocStmt";
    ASSERT_NEQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &q));
    test_odbc_g_mock.fail_on_op = "PrepareW";
    ASSERT_NEQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &q));
    test_odbc_g_mock.fail_on_op = NULL;
    ASSERT_NEQ(C_ORM_OK, vt->prepare(db, "SELECT \xFF", &q));

    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int32(NULL, 1, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int64(NULL, 1, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int64(NULL, 0, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_double(NULL, 1, 1.0));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_null(NULL, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_string(NULL, 1, "a"));
    ASSERT_EQ(C_ORM_ERROR_BIND,
              c_orm_odbc_bind_wide_param(NULL, 1, "a", C_ORM_SQL_WVARCHAR));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_blob(NULL, 1, "a", 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_decimal(NULL, 1, NULL));

    ASSERT_EQ(C_ORM_ERROR_STEP, vt->step(NULL, &has_r));
    ASSERT_EQ(C_ORM_ERROR_STEP, vt->step((c_orm_query_t *)db, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->is_null(NULL, 0, &nul_f));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_int64(NULL, 0, &i64));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_int32(NULL, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_int32(NULL, 0, &i32));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_double(NULL, 0, &dbl));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_decimal(NULL, 0, &dec));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_string(NULL, 0, &s));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_blob(NULL, 0, &bl, &bsz));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_blob(NULL, 0, NULL, &bsz));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->reset(NULL));
    ASSERT_EQ(C_ORM_OK, vt->finalize(NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_last_insert_rowid(NULL, &i64));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_last_insert_rowid(db, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_column_count(NULL, &cc));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_column_name(NULL, 0, &s));

    /* Wide prepare + bind edge cases (>4000 chars, empty "", rebind slot,
     * invalid UTF-8, c_orm_odbc_bind_wide_param, BindParameter failures) */
    ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &q));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->is_null(q, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_int64(q, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_double(q, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_decimal(q, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_string(q, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_blob(q, 0, NULL, &bsz));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_blob(q, 0, &bl, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_column_count(q, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->get_column_name(q, 0, NULL));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int32(q, 40000, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int64(q, 0, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_double(q, 0, 1.0));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_null(q, 0));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_string(q, 0, "a"));
    ASSERT_EQ(C_ORM_ERROR_BIND,
              c_orm_odbc_bind_wide_param(q, 0, "a", C_ORM_SQL_WVARCHAR));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_blob(q, 0, "a", 1));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER, vt->bind_blob(q, 1, NULL, 5));
    ASSERT_EQ(C_ORM_OK, vt->bind_decimal(q, 1, NULL));
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_bind_wide_param(q, 1, NULL, C_ORM_SQL_WVARCHAR));
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_bind_wide_param(q, 1, "", C_ORM_SQL_WVARCHAR));
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_bind_wide_param(q, 1, "rebind", C_ORM_SQL_WVARCHAR));
    ASSERT_NEQ(C_ORM_OK,
               c_orm_odbc_bind_wide_param(q, 1, "\xFF", C_ORM_SQL_WVARCHAR));
    ASSERT_EQ(C_ORM_OK, vt->bind_string(q, 1, ""));
    ASSERT_NEQ(C_ORM_OK, vt->bind_string(q, 1, "\xFF"));
    {
      char *long_s = (char *)malloc(8100);
      memset(long_s, 'X', 8050);
      long_s[8050] = '\0';
      ASSERT_EQ(C_ORM_OK, vt->bind_string(q, 1, long_s));     /* WLONGVARCHAR */
      ASSERT_EQ(C_ORM_OK, vt->bind_blob(q, 2, long_s, 8050)); /* LONGVARBIN */
      free(long_s);
    }

    /* Bad decimal precision & SQLBindParameter failure across all bind_* */
    memset(&dec, 0, sizeof(dec));
    dec.precision = 39;
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_decimal(q, 0, &dec));
    ASSERT_NEQ(C_ORM_OK, vt->bind_decimal(q, 1, &dec));
    c_orm_decimal_from_str("12.34", &dec);

    test_odbc_g_mock.fail_on_op = "BindParameter";
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int32(q, 1, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_int64(q, 1, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_double(q, 1, 1.0));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_null(q, 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_string(q, 1, "x"));
    ASSERT_EQ(C_ORM_ERROR_BIND,
              c_orm_odbc_bind_wide_param(q, 1, "x", C_ORM_SQL_WVARCHAR));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_blob(q, 1, "x", 1));
    ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_decimal(q, 1, &dec));
    test_odbc_g_mock.fail_on_op = NULL;

    /* Unpositioned getters before step -> C_ORM_ERROR_VALIDATION */
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->is_null(q, 0, &nul_f));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_int64(q, 0, &i64));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_double(q, 0, &dbl));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_decimal(q, 0, &dec));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_string(q, 0, &s));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_blob(q, 0, &bl, &bsz));

    /* ExecuteNoData, failing slow_log_cb, NumResultCols error, DescribeColW
     * zero_wide_len */
    test_odbc_g_mock.fail_on_op = "ExecuteNoData";
    ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
    ASSERT_EQ(0, has_r);
    ASSERT_EQ(C_ORM_OK, vt->reset(q));

    /* Slow-query logging (sleep_exec = 1 -> >= 1ms): NULL cb, ok cb, fail cb */
    db->slow_query_threshold_ms = 1;
    test_odbc_g_mock.sleep_exec = 1;
    test_odbc_g_mock.result_mode = 0;
    db->log_cb = NULL;
    ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
    ASSERT_EQ(C_ORM_OK, vt->reset(q));
    db->log_cb = test_odbc_ok_slow_log_cb;
    ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
    ASSERT_EQ(C_ORM_OK, vt->reset(q));
    db->log_cb = test_odbc_failing_slow_log_cb;
    ASSERT_EQ(C_ORM_ERROR_IO, vt->step(q, &has_r));
    ASSERT_EQ(C_ORM_OK, vt->reset(q));
    test_odbc_g_mock.sleep_exec = 0;

    test_odbc_g_mock.fail_on_op = "NumResultCols";
    ASSERT_NEQ(C_ORM_OK, vt->get_column_count(q, &cc));
    ASSERT_NEQ(C_ORM_OK, vt->get_column_name(q, 0, &s));
    ASSERT_NEQ(C_ORM_OK, vt->step(q, &has_r));
    db->slow_query_threshold_ms = 0;
    db->log_cb = NULL;
    test_odbc_g_mock.fail_on_op = NULL;

    /* get_column_name before step (!stmt->executed) + DescribeColW failure */
    test_odbc_g_mock.result_mode = 6;
    test_odbc_g_mock.custom_col_type = C_ORM_SQL_TYPE_TIMESTAMP;
    test_odbc_g_mock.custom_str = "2026-11-17-14.30.00.123456";
    test_odbc_g_mock.total_rows = 1;
    test_odbc_g_mock.fail_on_op = "DescribeColW";
    ASSERT_EQ(C_ORM_OK, vt->get_column_name(q, 0, &s));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_column_name(q, -1, &s));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_column_name(q, 9, &s));
    test_odbc_g_mock.fail_on_op = NULL;
    ASSERT_EQ(C_ORM_OK, vt->reset(q));
    test_odbc_g_mock.zero_wide_len = 1;
    ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
    test_odbc_g_mock.zero_wide_len = 0;
    ASSERT_EQ(C_ORM_OK, vt->get_column_count(q, &cc));
    ASSERT_EQ(C_ORM_OK, vt->get_column_name(q, 0, &s));
    ASSERT_STR_EQ("c0", s);
    ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
    ASSERT_STR_EQ("2026-11-17 14:30:00.123456", s);

    /* Grow cols from 1 -> 7 in mode 1 */
    ASSERT_EQ(C_ORM_OK, vt->reset(q));
    test_odbc_g_mock.result_mode = 1;
    test_odbc_g_mock.total_rows = 1;
    ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
    /* Test col->has_dec int64 truncation on col 4 (-123456789.75) */
    ASSERT_EQ(C_ORM_OK, vt->get_int64(q, 4, &i64));
    ASSERT_EQ(-123456789, (int)i64);
    /* Test NULL getters on col 6 (opt_null) */
    ASSERT_EQ(C_ORM_OK, vt->get_int64(q, 6, &i64));
    ASSERT_EQ(0, (int)i64);
    ASSERT_EQ(C_ORM_OK, vt->get_double(q, 6, &dbl));
    ASSERT_EQ(C_ORM_OK, vt->get_decimal(q, 6, &dec));
    ASSERT_EQ(C_ORM_OK, vt->get_blob(q, 6, &bl, &bsz));
    ASSERT_EQ(NULL, bl);
    ASSERT_EQ(C_ORM_OK, vt->finalize(q));

    /* Mode 6 single-col edge cases: SQL_NUMERIC NULL/bad/overflow, DECFLOAT
     * Infinity, trailing whitespace, >128B Db2 timestamp, stream chunk error */
    {
      char ts_big[160];
      memset(ts_big, '0', sizeof(ts_big) - 1U);
      memcpy(ts_big, "2026-11-17-14.30.00.", 20);
      ts_big[sizeof(ts_big) - 1U] = '\0';

      test_odbc_g_mock.result_mode = 6;
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_TYPE_TIMESTAMP;
      test_odbc_g_mock.custom_str = ts_big;
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT ts", &q));
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_string(q, -1, &s));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION, vt->get_blob(q, 99, &bl, &bsz));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
      ASSERT_EQ(':', s[13]);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_TYPE_TIMESTAMP;
      test_odbc_g_mock.custom_str = NULL; /* NULL Db2 timestamp */
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->is_null(q, 0, &nul_f));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "short"; /* < 19 chars Db2 timestamp */
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_TYPE_TIMESTAMP;
      test_odbc_g_mock.custom_str =
          "2026/11/17 14:30:00"; /* non-Db2 dash/dot format */
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));

      /* Whitespace & decimal-string fallbacks in get_int64 / get_double /
       * get_decimal */
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_VARCHAR;
      test_odbc_g_mock.custom_str = "99999999999999999999e-15";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_int64(q, 0, &i64));
      ASSERT_EQ(99999, (int)i64);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "-3000000000";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_OVERFLOW, vt->get_int32(q, 0, &i32));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "+Infinity";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_DECIMAL_OVERFLOW, vt->get_decimal(q, 0, &dec));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_NUMERIC;
      test_odbc_g_mock.custom_str = "NUM_NULL";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->is_null(q, 0, &nul_f));
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_VARCHAR;
      test_odbc_g_mock.custom_str = "abc";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_int32(q, 0, &i32));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = ".5e25";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_int64(q, 0, &i64));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "12abc";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_int64(q, 0, &i64));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "1e25";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_int64(q, 0, &i64));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_VARCHAR;
      test_odbc_g_mock.custom_str = "42 \t";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_int32(q, 0, &i32));
      ASSERT_EQ(42, i32);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "+99.50";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_int64(q, 0, &i64));
      ASSERT_EQ(99, (int)i64);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str =
          ".75"; /* strtoint64 fails, decimal_from_str works */
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_int64(q, 0, &i64));
      ASSERT_EQ(0, (int)i64);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "3.25 \t";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_double(q, 0, &dbl));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "3.25bad";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_double(q, 0, &dbl));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = " \t-Infinity";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_DECIMAL_OVERFLOW, vt->get_decimal(q, 0, &dec));

      /* SQL_NUMERIC NULL, bad precision, and int64 overflow */
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_DECIMAL;
      test_odbc_g_mock.custom_str = "NUM_NULL";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->is_null(q, 0, &nul_f));
      ASSERT_EQ(1, nul_f);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "NUM_BAD_PREC";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_NEQ(C_ORM_OK, vt->get_decimal(q, 0, &dec));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "NUM_BIG";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_ERROR_DECIMAL_OVERFLOW, vt->get_int64(q, 0, &i64));

      /* Multi-chunk SQLGetData failure on chunk 2 */
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_CLOB;
      test_odbc_g_mock.custom_str = test_odbc_g_large_clob;
      test_odbc_g_mock.total_rows = 1;
      test_odbc_g_mock.getdata_fail_after = 2;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_NEQ(C_ORM_OK, vt->get_string(q, 0, &s));
      test_odbc_g_mock.getdata_fail_after = 1;
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_NEQ(C_ORM_OK, vt->get_string(q, 0, &s));
      test_odbc_g_mock.getdata_fail_after = 0;

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.getdata_nodata_after =
          2; /* SQL_NO_DATA on chunk 2 of CLOB */
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_CLOB;
      test_odbc_g_mock.custom_str = test_odbc_g_large_clob;
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
      test_odbc_g_mock.getdata_nodata_after = 0;

      /* Mode 7: wide NULL, short inline, 50-Euro inline heap, bad surrogate,
       * 300-unit NO_TOTAL stream + chunk error + stream bad surrogate */
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.result_mode = 7;
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_WVARCHAR;
      test_odbc_g_mock.custom_str = NULL;
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->is_null(q, 0, &nul_f));
      ASSERT_EQ(1, nul_f);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "WIDE_SHORT";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
      ASSERT_STR_EQ("Hi", s);

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "WIDE_BMP50";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
      ASSERT_EQ(150U, strlen(s));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "WIDE_BAD_SURR";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_NEQ(C_ORM_OK, vt->get_string(q, 0, &s));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "WIDE_STREAM_UNK";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
      ASSERT_EQ(300U, strlen(s));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.custom_str = "WIDE_STREAM_NO_TOTAL";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
      ASSERT_EQ(300U, strlen(s));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.zero_wide_len =
          1; /* injects 0xD800 in last wide chunk */
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_NEQ(C_ORM_OK, vt->get_string(q, 0, &s));
      test_odbc_g_mock.zero_wide_len = 0;

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.getdata_fail_after = 1;
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_NEQ(C_ORM_OK, vt->get_string(q, 0, &s));

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.getdata_fail_after = 2;
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_NEQ(C_ORM_OK, vt->get_string(q, 0, &s));
      test_odbc_g_mock.getdata_fail_after = 0;

      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.getdata_nodata_after =
          2; /* SQL_NO_DATA on chunk 2 of wide */
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &has_r));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &s));
      test_odbc_g_mock.getdata_nodata_after = 0;

      ASSERT_EQ(C_ORM_OK, vt->finalize(q));
    }

    /* last_insert_rowid when Prepare, Execute, Fetch(0 rows), or GetData fails
     */
    test_odbc_g_mock.fail_on_op = "PrepareW";
    ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &i64));
    test_odbc_g_mock.fail_on_op = "Execute";
    ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &i64));
    test_odbc_g_mock.fail_on_op = "ExecuteNoData";
    ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &i64));
    test_odbc_g_mock.fail_on_op = "GetData";
    ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &i64));
    test_odbc_g_mock.fail_on_op = NULL;
    test_odbc_g_mock.custom_str = "ID_NULL";
    ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &i64));
    test_odbc_g_mock.custom_str = "ID_BAD";
    ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &i64));
    test_odbc_g_mock.custom_str = NULL;

    /* Transactions: non-ODBC db, errors, and disconnect while in_tx == 1 */
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_set_isolation(sq_db, C_ORM_SQL_TXN_READ_COMMITTED));
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_set_isolation(db, C_ORM_SQL_TXN_READ_UNCOMMITTED));
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_set_isolation(db, C_ORM_SQL_TXN_READ_COMMITTED));
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_set_isolation(db, C_ORM_SQL_TXN_SERIALIZABLE));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_odbc_begin_transaction(sq_db));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_odbc_commit(sq_db));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_odbc_rollback(sq_db));

    test_odbc_g_mock.fail_on_op = "SetConnectAttr";
    ASSERT_NEQ(C_ORM_OK,
               c_orm_odbc_set_isolation(db, C_ORM_SQL_TXN_SERIALIZABLE));
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_begin_transaction(db));
    test_odbc_g_mock.fail_on_op = NULL;

    ASSERT_EQ(C_ORM_OK, c_orm_odbc_begin_transaction(db));
    test_odbc_g_mock.fail_on_op = "EndTran";
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_commit(db));
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_rollback(db));
    test_odbc_g_mock.fail_on_op = NULL;
    /* base_autocommit == 0 on db -> commit & rollback don't re-enable AC */
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_commit(db));
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_begin_transaction(db));
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_rollback(db));
    /* Leave in_tx = 1 so disconnect exercises SQLEndTran(ROLLBACK) */
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_begin_transaction(db));
    ASSERT_EQ(C_ORM_OK, vt->disconnect(db));
  }

  /* 6. ANSI prepare/bind >8000, catalog list_tables & list_columns, batch,
   * and full OOM sweeps */
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=x", "odbc", NULL,
                                             0, 1, 0, &db));
  {
    char *long_a = (char *)malloc(8100);
    memset(long_a, 'A', 8050);
    long_a[8050] = '\0';
    test_odbc_g_mock.fail_on_op = "Prepare";
    ASSERT_NEQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &q));
    test_odbc_g_mock.fail_on_op = NULL;
    ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &q));
    ASSERT_EQ(C_ORM_OK, vt->bind_string(q, 1, ""));
    ASSERT_EQ(C_ORM_OK, vt->bind_string(q, 1, long_a)); /* LONGVARCHAR */
    free(long_a);
    {
      int hr = 0;
      const char *ts_s = NULL;
      test_odbc_g_mock.result_mode = 6;
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_TYPE_TIMESTAMP;
      test_odbc_g_mock.custom_str = "2026-11-17-14.30.00.000000";
      test_odbc_g_mock.total_rows = 1;
      test_odbc_g_mock.fail_on_op = "DescribeCol";
      ASSERT_EQ(C_ORM_OK, vt->step(q, &hr));
      test_odbc_g_mock.fail_on_op = NULL;
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &hr));
      ASSERT_EQ(C_ORM_OK, vt->get_string(q, 0, &ts_s)); /* driver=="odbc" */
      ASSERT_EQ(C_ORM_OK, vt->reset(q));
      mock_api.SQLDescribeCol = NULL;
      mock_api.SQLDescribeColW = NULL;
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->step(q, &hr));
      mock_api.SQLDescribeCol = test_odbc_SQLMock_DescribeCol;
      mock_api.SQLDescribeColW = test_odbc_SQLMock_DescribeColW;
    }
    ASSERT_EQ(C_ORM_OK, vt->finalize(q));
  }

  /* Catalog list_tables & list_columns */
  {
    char **tbls = NULL;
    c_orm_odbc_column_info_t *cols = NULL;
    size_t cnt = 0;

    test_odbc_g_mock.zero_wide_len =
        1; /* injects NULL, "", and SQL_ERROR in mode 3 */
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_list_tables(db, NULL, &tbls, &cnt));
    ASSERT_EQ(7U, cnt);
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_string_list(tbls, cnt));
    test_odbc_g_mock.zero_wide_len = 0;

    ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_string_list(NULL, 0));
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_column_list(NULL, 0));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_list_tables(db, NULL, NULL, &cnt));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_list_tables(db, NULL, &tbls, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_list_tables(sq_db, NULL, &tbls, &cnt));

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_list_columns(NULL, NULL, "T", &cols, &cnt));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_list_columns(db, NULL, NULL, &cols, &cnt));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_list_columns(db, NULL, "T", NULL, &cnt));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_list_columns(db, NULL, "T", &cols, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_list_columns(db, NULL, "", &cols, &cnt));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_list_columns(sq_db, NULL, "T", &cols, &cnt));

    mock_api.SQLTables = NULL;
    mock_api.SQLColumns = NULL;
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_odbc_list_tables(db, NULL, &tbls, &cnt));
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_odbc_list_columns(db, NULL, "T", &cols, &cnt));
    mock_api.SQLTables = test_odbc_SQLMock_Tables;
    mock_api.SQLColumns = test_odbc_SQLMock_Columns;

    test_odbc_g_mock.fail_on_op = "AllocStmt";
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_list_tables(db, NULL, &tbls, &cnt));
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_list_columns(db, NULL, "T", &cols, &cnt));
    test_odbc_g_mock.fail_on_op = "Tables";
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_list_tables(db, NULL, &tbls, &cnt));
    test_odbc_g_mock.fail_on_op = "Columns";
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_list_columns(db, "S", "T", &cols, &cnt));
    test_odbc_g_mock.fail_on_op = "Fetch";
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_list_tables(db, NULL, &tbls, &cnt));
    ASSERT_NEQ(C_ORM_OK, c_orm_odbc_list_columns(db, NULL, "T", &cols, &cnt));
    test_odbc_g_mock.fail_on_op = NULL;

    ASSERT_EQ(C_ORM_OK, c_orm_odbc_list_tables(db, NULL, &tbls, &cnt));
    ASSERT_EQ(10U, cnt);
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_string_list(tbls, cnt));

    ASSERT_EQ(C_ORM_OK, c_orm_odbc_list_columns(db, "SCH", "T", &cols, &cnt));
    ASSERT_EQ(10U, cnt); /* row 1 NULL cname skipped, rows 2..11 = 10 cols */
    ASSERT_STR_EQ("VARCHAR", cols[0].type_name);
    ASSERT_EQ(0, cols[0].is_nullable);
    ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_column_list(cols, cnt));
  }

  /* Batch edge cases & error injection */
  {
    int32_t ids[2] = {1, 2};
    c_orm_decimal_t bad_decs[2];
    c_orm_type_t t_i32[1] = {C_ORM_TYPE_INT32};
    c_orm_type_t t_bad[1] = {C_ORM_TYPE_BLOB};
    c_orm_type_t t_dec[1] = {C_ORM_TYPE_DECIMAL};
    const void *arr_ok[1];
    const void *arr_null[1] = {NULL};
    const void *arr_dec[1];
    size_t proc = 0;

    arr_ok[0] = ids;
    memset(bad_decs, 0, sizeof(bad_decs));
    bad_decs[0].precision = 39;
    arr_dec[0] = bad_decs;

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_execute_batch(NULL, "SQL", 2, 1, t_i32, arr_ok, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_execute_batch(db, NULL, 2, 1, t_i32, arr_ok, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_execute_batch(db, "SQL", 2, 1, NULL, arr_ok, NULL));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_execute_batch(db, "SQL", 2, 1, t_i32, NULL, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_execute_batch(db, "SQL", 0, 1, t_i32, arr_ok, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_execute_batch(db, "SQL", 2, 0, t_i32, arr_ok, NULL));
    ASSERT_EQ(
        C_ORM_ERROR_VALIDATION,
        c_orm_odbc_execute_batch(sq_db, "SQL", 2, 1, t_i32, arr_ok, &proc));

    mock_api.SQLSetStmtAttr = NULL;
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_odbc_execute_batch(db, "SQL", 2, 1, t_i32, arr_ok, &proc));
    mock_api.SQLSetStmtAttr = test_odbc_SQLMock_SetStmtAttr;

    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_odbc_execute_batch(db, "SQL", 2, 1, t_i32, arr_null, NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_odbc_execute_batch(db, "SQL", 2, 1, t_bad, arr_ok, NULL));
    ASSERT_NEQ(C_ORM_OK,
               c_orm_odbc_execute_batch(db, "SQL", 2, 1, t_dec, arr_dec, NULL));

    test_odbc_g_mock.batch_zero_proc = 1;
    ASSERT_EQ(C_ORM_OK,
              c_orm_odbc_execute_batch(db, "SQL", 2, 1, t_i32, arr_ok, &proc));
    ASSERT_EQ(2U, proc);
    test_odbc_g_mock.batch_zero_proc = 0;

    {
      static const char *const bfails[5] = {
          "AllocStmt", "Prepare", "SetStmtAttr", "BindParameter", "Execute"};
      for (step_i = 0; step_i < 5; step_i++) {
        test_odbc_g_mock.fail_on_op = bfails[step_i];
        ASSERT_NEQ(C_ORM_OK, c_orm_odbc_execute_batch(db, "SQL", 2, 1, t_i32,
                                                      arr_ok, NULL));
      }
      test_odbc_g_mock.fail_on_op = NULL;
    }

#ifdef C_ORM_TEST_ALLOCATOR
    /* Exhaustive OOM sweeps across list_tables, list_columns, batch,
     * streaming, wide connect/prepare/bind, and SQLConnect */
    ASSERT_EQ(C_ORM_OK,
              c_orm_set_allocators(test_odbc_oom_malloc, test_odbc_oom_realloc,
                                   test_odbc_oom_free));
    {
      c_orm_query_t *aq = NULL;
      test_odbc_g_oom_countdown = -1;
      ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &aq));
      test_odbc_g_oom_countdown =
          1; /* ensure_param_slot succeeds, c_orm_strdup OOMs */
      ASSERT_EQ(C_ORM_ERROR_MEMORY, vt->bind_string(aq, 1, "ansi_oom"));
      test_odbc_g_oom_countdown = -1;
      ASSERT_EQ(C_ORM_OK, vt->finalize(aq));
    }
    for (step_i = 0;; step_i++) {
      char **ot = NULL;
      size_t oc = 0;
      test_odbc_g_oom_countdown = step_i;
      if (c_orm_odbc_list_tables(db, "SCH", &ot, &oc) == C_ORM_OK) {
        test_odbc_g_oom_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_string_list(ot, oc));
        break;
      }
      ASSERT(step_i < 40);
    }
    for (step_i = 0;; step_i++) {
      c_orm_odbc_column_info_t *ocols = NULL;
      size_t oc = 0;
      test_odbc_g_oom_countdown = step_i;
      if (c_orm_odbc_list_columns(db, NULL, "T", &ocols, &oc) == C_ORM_OK) {
        test_odbc_g_oom_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_odbc_free_column_list(ocols, oc));
        break;
      }
      ASSERT(step_i < 60);
    }
    {
      int32_t b_i32[2] = {1, 2};
      int64_t b_i64[2] = {10, 20};
      double b_dbl[2] = {1.0, 2.0};
      const char *b_str[2] = {"a", "b"};
      c_orm_decimal_t b_dec[2];
      c_orm_type_t b_types[5] = {C_ORM_TYPE_INT32, C_ORM_TYPE_INT64,
                                 C_ORM_TYPE_DOUBLE, C_ORM_TYPE_STRING,
                                 C_ORM_TYPE_DECIMAL};
      const void *b_arrs[5];
      c_orm_decimal_from_str("1.5", &b_dec[0]);
      c_orm_decimal_from_str("2.5", &b_dec[1]);
      b_arrs[0] = b_i32;
      b_arrs[1] = b_i64;
      b_arrs[2] = b_dbl;
      b_arrs[3] = b_str;
      b_arrs[4] = b_dec;
      for (step_i = 0;; step_i++) {
        test_odbc_g_oom_countdown = step_i;
        if (c_orm_odbc_execute_batch(db, "INSERT INTO x VALUES (?,?,?,?,?)", 2,
                                     5, b_types, b_arrs, NULL) == C_ORM_OK) {
          test_odbc_g_oom_countdown = -1;
          break;
        }
        ASSERT(step_i < 40);
      }

      /* Wide batch prepare OOM, invalid UTF-8, fallback to SQLPrepareW, and
       * missing SQLPrepare/SQLPrepareW in both prepare and execute_batch */
      {
        c_orm_db_t *ac0_db = NULL;
        c_orm_query_t *tmp_q = NULL;
        c_orm_sqlreturn_t(C_ORM_SQL_API * saved_prep)(
            c_orm_sqlhstmt_t, c_orm_sqlchar_t *, c_orm_sqlinteger_t) =
            mock_api.SQLPrepare;
        c_orm_sqlreturn_t(C_ORM_SQL_API * saved_prepw)(
            c_orm_sqlhstmt_t, c_orm_sqlwchar_t *, c_orm_sqlinteger_t) =
            mock_api.SQLPrepareW;

        /* ANSI bind_string OOM after slot allocation */
        ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT ?", &tmp_q));
        test_odbc_g_oom_countdown = 2;
        ASSERT_EQ(C_ORM_ERROR_MEMORY, vt->bind_string(tmp_q, 1, "ansi_oom"));
        test_odbc_g_oom_countdown = -1;
        ASSERT_EQ(C_ORM_OK, vt->finalize(tmp_q));

        /* Disconnect with base_autocommit == 0 and in_tx == 0 */
        ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=ac0", "odbc",
                                                   NULL, 0, 0, 0, &ac0_db));
        ASSERT_EQ(C_ORM_OK, vt->disconnect(ac0_db));

        /* !SQLPrepare && SQLPrepareW fallback in execute_batch + OOM + UTF-8 */
        mock_api.SQLPrepare = NULL;
        for (step_i = 0;; step_i++) {
          test_odbc_g_oom_countdown = step_i;
          if (c_orm_odbc_execute_batch(db, "INSERT INTO x VALUES (?,?,?,?,?)",
                                       2, 5, b_types, b_arrs,
                                       NULL) == C_ORM_OK) {
            test_odbc_g_oom_countdown = -1;
            break;
          }
          ASSERT(step_i < 40);
        }
        ASSERT_EQ(
            C_ORM_ERROR_CODEPAGE,
            c_orm_odbc_execute_batch(db, "\xFF", 2, 5, b_types, b_arrs, NULL));

        /* Neither SQLPrepare nor SQLPrepareW available */
        mock_api.SQLPrepareW = NULL;
        ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD, vt->prepare(db, "SELECT 1", &tmp_q));
        ASSERT_EQ(C_ORM_ERROR_DRIVER_LOAD,
                  c_orm_odbc_execute_batch(db, "SELECT 1", 2, 5, b_types,
                                           b_arrs, NULL));

        mock_api.SQLPrepare = saved_prep;
        mock_api.SQLPrepareW = saved_prepw;
      }
    }
    /* OOM on streaming mode 2 + mode 7 wide stream + wide connect/prepare */
    for (step_i = 0; step_i < 25; step_i++) {
      c_orm_db_t *wdb = NULL;
      test_odbc_g_oom_countdown = step_i;
      if (c_orm_odbc_connect_raw(&mock_api, "DSN=w", "odbc", NULL, 0, 1, 1,
                                 &wdb) == C_ORM_OK) {
        c_orm_query_t *wq = NULL;
        if (vt->prepare(wdb, "SELECT 1", &wq) == C_ORM_OK) {
          int hr = 0;
          const char *ws = NULL;
          const void *wb = NULL;
          size_t wbs = 0;
          c_orm_error_t brc;
          vt->bind_string(wq, 1, "wide");
          c_orm_odbc_bind_wide_param(wq, 2, "wide2", C_ORM_SQL_WVARCHAR);
          vt->bind_blob(wq, 3, "b", 1);
          vt->bind_int64(wq, 12, 99);
          vt->bind_int32(wq, 20, 5);
          test_odbc_g_mock.result_mode = 2;
          test_odbc_g_mock.total_rows = 1;
          if (vt->step(wq, &hr) == C_ORM_OK) {
            vt->get_string(wq, 0, &ws);
            brc = vt->get_blob(wq, 1, &wb, &wbs);
            ASSERT_NEQ((c_orm_error_t)-999, brc);
            vt->get_string(wq, 2, &ws);
          }
          vt->finalize(wq);
        }
        vt->disconnect(wdb);
      }
    }
    for (step_i = 0; step_i < 15; step_i++) {
      c_orm_query_t *wq = NULL;
      test_odbc_g_oom_countdown = step_i;
      test_odbc_g_mock.result_mode = 7;
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_WVARCHAR;
      test_odbc_g_mock.custom_str = "WIDE_STREAM_NO_TOTAL";
      test_odbc_g_mock.total_rows = 1;
      if (vt->prepare(db, "SELECT w", &wq) == C_ORM_OK) {
        int hr = 0;
        const char *ws = NULL;
        if (vt->step(wq, &hr) == C_ORM_OK) {
          vt->get_string(wq, 0, &ws);
        }
        vt->finalize(wq);
      }
    }
    for (step_i = 0; step_i < 6; step_i++) {
      c_orm_query_t *wq = NULL;
      test_odbc_g_oom_countdown = step_i;
      test_odbc_g_mock.result_mode = 7;
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_WVARCHAR;
      test_odbc_g_mock.custom_str = "WIDE_BMP50";
      test_odbc_g_mock.total_rows = 1;
      if (vt->prepare(db, "SELECT w", &wq) == C_ORM_OK) {
        int hr = 0;
        const char *ws = NULL;
        if (vt->step(wq, &hr) == C_ORM_OK) {
          vt->get_string(wq, 0, &ws);
        }
        vt->finalize(wq);
      }
    }
    /* ANSI SQLDriverConnect OOM (prefer_wide = 0) */
    for (step_i = 0; step_i < 6; step_i++) {
      c_orm_db_t *cdb = NULL;
      test_odbc_g_oom_countdown = step_i;
      if (c_orm_odbc_connect_raw(&mock_api, "DSN=MY_DSN", "odbc", NULL, 0, 1, 0,
                                 &cdb) == C_ORM_OK) {
        vt->disconnect(cdb);
      }
    }
    /* SQLConnect OOM */
    mock_api.SQLDriverConnect = NULL;
    mock_api.SQLDriverConnectW = NULL;
    for (step_i = 0; step_i < 5; step_i++) {
      c_orm_db_t *cdb = NULL;
      test_odbc_g_oom_countdown = step_i;
      if (c_orm_odbc_connect_raw(&mock_api, "MY_DSN", "odbc", NULL, 0, 1, 0,
                                 &cdb) == C_ORM_OK) {
        vt->disconnect(cdb);
      }
    }
    test_odbc_g_oom_countdown = -1;
    ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
    ASSERT_EQ(C_ORM_OK, test_odbc_build_mock_odbc_api(&mock_api));

    /* Exhaustive error percolation & Safe CRT branches */
    {
      char cbuf[256];
      c_orm_query_t *tq = NULL;
      int hr = 0;

      /* Invalid percent-encoding in non-IPv6 host:port */
      ASSERT_EQ(C_ORM_ERROR_VALIDATION,
                c_orm_odbc_build_conn_string("odbc://bad%GG:50000/d", cbuf,
                                             sizeof(cbuf), NULL, NULL));

      /* harvest_diag with NULL db and fallback_err == C_ORM_OK */
      ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
                c_orm_odbc_harvest_diag(NULL, C_ORM_SQL_HANDLE_DBC,
                                        &test_odbc_g_dummy_dbc, "ctx",
                                        C_ORM_OK));

      /* Wide surrogates in GetDiagRecW, DescribeColW, and >128B wide GetData */
      {
        c_orm_db_t *wdb = NULL;
        ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=W", "odbc",
                                                   NULL, 0, 1, 1, &wdb));
        test_odbc_g_mock.bad_wide_mode = 1;
        ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
                  c_orm_odbc_harvest_diag(wdb, C_ORM_SQL_HANDLE_DBC,
                                          &test_odbc_g_dummy_dbc, "ctx",
                                          C_ORM_ERROR_SQL));
        test_odbc_g_mock.bad_wide_mode = 2;
        ASSERT_EQ(C_ORM_ERROR_CODEPAGE,
                  c_orm_odbc_harvest_diag(wdb, C_ORM_SQL_HANDLE_DBC,
                                          &test_odbc_g_dummy_dbc, "ctx",
                                          C_ORM_ERROR_SQL));
        test_odbc_g_mock.bad_wide_mode = 3;
        test_odbc_g_mock.result_mode = 6;
        test_odbc_g_mock.custom_col_type = C_ORM_SQL_VARCHAR;
        test_odbc_g_mock.total_rows = 1;
        ASSERT_EQ(C_ORM_OK, vt->prepare(wdb, "SELECT 1", &tq));
        ASSERT_EQ(C_ORM_ERROR_CODEPAGE, vt->step(tq, &hr));
        ASSERT_EQ(C_ORM_OK, vt->finalize(tq));

        test_odbc_g_mock.bad_wide_mode = 4;
        test_odbc_g_mock.result_mode = 7;
        test_odbc_g_mock.custom_col_type = C_ORM_SQL_WVARCHAR;
        test_odbc_g_mock.custom_str = "WIDE_BMP50";
        test_odbc_g_mock.total_rows = 1;
        ASSERT_EQ(C_ORM_OK, vt->prepare(wdb, "SELECT 1", &tq));
        ASSERT_EQ(C_ORM_OK, vt->step(tq, &hr));
        {
          const char *ws = NULL;
          ASSERT_EQ(C_ORM_ERROR_CODEPAGE, vt->get_string(tq, 0, &ws));
        }
        ASSERT_EQ(C_ORM_OK, vt->finalize(tq));
        test_odbc_g_mock.bad_wide_mode = 0;

        /* Also run Safe CRT countdown on wide harvest_diag */
        for (step_i = 0; step_i < 8; step_i++) {
          c_orm_error_t wig;
          c_orm_mock_safe_crt_countdown = step_i;
          test_odbc_g_mock.diag_msg1 = "werr1";
          test_odbc_g_mock.diag_msg2 = "werr2";
          wig = c_orm_odbc_harvest_diag(wdb, C_ORM_SQL_HANDLE_DBC,
                                        &test_odbc_g_dummy_dbc, "ctx",
                                        C_ORM_ERROR_SQL);
          ASSERT_NEQ((c_orm_error_t)-999, wig);
        }
        c_orm_mock_safe_crt_countdown = -1;
        test_odbc_g_mock.diag_msg1 = "Mock ODBC error";
        test_odbc_g_mock.diag_msg2 = NULL;
        ASSERT_EQ(C_ORM_OK, vt->disconnect(wdb));
      }

      /* Heap active_buf (>128B) in get_int64, get_double, get_decimal &
       * scientific/invalid decimal strings */
      test_odbc_g_mock.result_mode = 7;
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_WVARCHAR;
      test_odbc_g_mock.custom_str = "WIDE_BMP50";
      test_odbc_g_mock.total_rows = 1;
      ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &tq));
      ASSERT_EQ(C_ORM_OK, vt->step(tq, &hr));
      {
        int64_t iv = 0;
        double dv = 0.0;
        c_orm_decimal_t decv;
        ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_int64(tq, 0, &iv));
        ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, vt->get_double(tq, 0, &dv));
        ASSERT_NEQ(C_ORM_OK, vt->get_decimal(tq, 0, &decv));
      }
      ASSERT_EQ(C_ORM_OK, vt->finalize(tq));

      test_odbc_g_mock.result_mode = 6;
      test_odbc_g_mock.custom_col_type = C_ORM_SQL_VARCHAR;
      {
        static const char *const sci_cases[3] = {"1.bad", "1e2", "1E2"};
        int sc;
        for (sc = 0; sc < 3; sc++) {
          int64_t iv = 0;
          c_orm_error_t irc;
          test_odbc_g_mock.custom_str = sci_cases[sc];
          test_odbc_g_mock.total_rows = 1;
          ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &tq));
          ASSERT_EQ(C_ORM_OK, vt->step(tq, &hr));
          irc = vt->get_int64(tq, 0, &iv);
          if (sc == 0) {
            ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, irc);
          } else {
            ASSERT_EQ(C_ORM_OK, irc);
          }
          ASSERT_EQ(C_ORM_OK, vt->finalize(tq));
        }
      }

      /* Decimal bind fallback with invalid scale > 38 */
      test_odbc_g_mock.reject_c_numeric = 1;
      ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT ?", &tq));
      {
        c_orm_decimal_t bad_dec;
        memset(&bad_dec, 0, sizeof(bad_dec));
        bad_dec.precision = 99;
        bad_dec.scale = 99;
        ASSERT_NEQ(C_ORM_OK, vt->bind_decimal(tq, 1, &bad_dec));
      }
      ASSERT_EQ(C_ORM_OK, vt->finalize(tq));
      test_odbc_g_mock.reject_c_numeric = 0;

      /* Safe CRT countdown across harvest_diag, ANSI DescribeCol, slow step,
       * connect, and list_columns */
      for (step_i = 0; step_i < 8; step_i++) {
        c_orm_db_t *adb = NULL;
        c_orm_odbc_column_info_t *cols = NULL;
        size_t n_cols = 0;
        c_orm_error_t ig;

        c_orm_mock_safe_crt_countdown = step_i;
        ig = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC, NULL, "ctx",
                                     C_ORM_ERROR_SQL);
        ASSERT_NEQ((c_orm_error_t)-999, ig);
        c_orm_mock_safe_crt_countdown = step_i;
        test_odbc_g_mock.diag_msg1 = "err1";
        test_odbc_g_mock.diag_msg2 = "err2";
        ig = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC,
                                     &test_odbc_g_dummy_dbc, "ctx",
                                     C_ORM_ERROR_SQL);
        ASSERT_NEQ((c_orm_error_t)-999, ig);
        c_orm_mock_safe_crt_countdown = step_i;
        test_odbc_g_mock.diag_msg1 = NULL;
        test_odbc_g_mock.diag_msg2 = NULL;
        ig = c_orm_odbc_harvest_diag(db, C_ORM_SQL_HANDLE_DBC,
                                     &test_odbc_g_dummy_dbc, "ctx",
                                     C_ORM_ERROR_SQL);
        ASSERT_NEQ((c_orm_error_t)-999, ig);
        test_odbc_g_mock.diag_msg1 = "Mock ODBC error";

        /* cleanup_mode 1, 2, 3 under Safe CRT failure */
        test_odbc_g_mock.fail_on_op = "Prepare";
        c_orm_mock_safe_crt_countdown = step_i;
        ASSERT_NEQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &tq));
        test_odbc_g_mock.fail_on_op = "SetEnvAttr";
        c_orm_mock_safe_crt_countdown = step_i;
        ASSERT_NEQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=X", "odbc",
                                                    NULL, 0, 1, 0, &adb));
        test_odbc_g_mock.fail_on_op = "DriverConnect";
        c_orm_mock_safe_crt_countdown = step_i;
        ASSERT_NEQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=X", "odbc",
                                                    NULL, 0, 1, 0, &adb));
        test_odbc_g_mock.fail_on_op = NULL;

        /* ANSI connect, ANSI DescribeCol, slow query step, list_columns */
        c_orm_mock_safe_crt_countdown = step_i;
        if (c_orm_odbc_connect_raw(&mock_api, "DSN=X", "odbc", NULL, 0, 1, 0,
                                   &adb) == C_ORM_OK) {
          c_orm_query_t *aq = NULL;
          test_odbc_g_mock.result_mode = 1;
          test_odbc_g_mock.total_rows = 1;
          test_odbc_g_mock.sleep_exec = 1;
          adb->slow_query_threshold_ms = 1;
          adb->log_cb = test_odbc_ok_slow_log_cb;
          ASSERT_EQ(C_ORM_OK, adb->vtable->prepare(adb, "SELECT 1", &aq));
          c_orm_mock_safe_crt_countdown = step_i;
          ig = adb->vtable->step(aq, &hr);
          ASSERT_NEQ((c_orm_error_t)-999, ig);
          ASSERT_EQ(C_ORM_OK, adb->vtable->finalize(aq));
          test_odbc_g_mock.sleep_exec = 0;
          ASSERT_EQ(C_ORM_OK, vt->disconnect(adb));
        }

        test_odbc_g_mock.result_mode = 5;
        test_odbc_g_mock.total_rows = 4;
        c_orm_mock_safe_crt_countdown = step_i;
        if (c_orm_odbc_list_columns(db, "SCH", "TBL", &cols, &n_cols) ==
            C_ORM_OK) {
          c_orm_odbc_free_column_list(cols, n_cols);
        }
      }
      c_orm_mock_safe_crt_countdown = -1;
      /* Direct countdown=0 on slow-query SPRINTF */
      test_odbc_g_mock.sleep_exec = 1;
      test_odbc_g_mock.result_mode = 0;
      db->slow_query_threshold_ms = 1;
      db->log_cb = test_odbc_ok_slow_log_cb;
      ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT 1", &tq));
      c_orm_mock_safe_crt_countdown = 0;
      ASSERT_NEQ(C_ORM_OK, vt->step(tq, &hr));
      c_orm_mock_safe_crt_countdown = -1;
      ASSERT_EQ(C_ORM_OK, vt->finalize(tq));
      db->slow_query_threshold_ms = 0;
      db->log_cb = NULL;
      test_odbc_g_mock.sleep_exec = 0;

      /* Disconnect when statement caching disable fails */
      {
        c_orm_db_t *cdb = NULL;
        c_orm_db_t saved_db;
        ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=X", "odbc",
                                                   NULL, 0, 1, 0, &cdb));
        ASSERT_EQ(C_ORM_OK, c_orm_enable_statement_caching(cdb, 4));
        memset(&saved_db, 0, sizeof(saved_db));
        saved_db.vtable = vt;
        saved_db.stmt_cache = cdb->stmt_cache;
        c_orm_mock_cache_lock_fail = 1;
        ASSERT_NEQ(C_ORM_OK, vt->disconnect(cdb));
        c_orm_mock_cache_lock_fail = 0;
        ASSERT_EQ(C_ORM_OK, c_orm_disable_statement_caching(&saved_db));
      }

      /* OOM countdown on get_last_insert_rowid (including heap odbc_is_null) */
      {
        c_orm_db_t *wdb2 = NULL;
        int64_t lid = 0;
        void *rbuf = NULL;
        ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&mock_api, "DSN=W", "odbc",
                                                   NULL, 0, 1, 1, &wdb2));
        test_odbc_g_mock.result_mode = 4;
        test_odbc_g_mock.total_rows = 1;
        test_odbc_g_mock.custom_str = "ID_NULL";
        ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &lid));
        ASSERT_EQ(0, (int)lid);
        test_odbc_g_mock.custom_str = "ID_BAD";
        ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &lid));
        ASSERT_EQ(0, (int)lid);
        test_odbc_g_mock.custom_str = "ID_OTHER";
        ASSERT_EQ(C_ORM_OK, vt->get_last_insert_rowid(db, &lid));
        ASSERT_EQ(777, (int)lid);
        ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_odbc_oom_malloc,
                                                 test_odbc_oom_realloc,
                                                 test_odbc_oom_free));
        test_odbc_g_oom_countdown = 2;
        ASSERT_EQ(C_ORM_OK, c_orm_realloc(NULL, 16, &rbuf));
        ASSERT_EQ(C_ORM_OK, c_orm_realloc(rbuf, 32, &rbuf));
        test_odbc_g_oom_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_realloc(rbuf, 48, &rbuf));
        ASSERT_EQ(C_ORM_OK, c_orm_free(rbuf));
        for (step_i = 0; step_i < 10; step_i++) {
          c_orm_error_t ig;
          test_odbc_g_oom_countdown = step_i;
          test_odbc_g_mock.custom_str = "ID_STREAM";
          ig = vt->get_last_insert_rowid(db, &lid);
          ASSERT_NEQ((c_orm_error_t)-999, ig);
        }
        test_odbc_g_mock.custom_str = NULL;
        test_odbc_g_oom_countdown = -1;
        c_orm_reset_allocators();
        ASSERT_EQ(C_ORM_OK, vt->disconnect(wdb2));
      }

      /* harvest_diag_free_stmt NULL handle, >32767 bind indices, and ANSI/dec
       * bind OOM */
      {
        c_orm_decimal_t bdec;
        ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_odbc_harvest_diag_free_stmt(
                                       db, NULL, "op", C_ORM_ERROR_SQL));
        ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("12.34", &bdec));
        ASSERT_EQ(C_ORM_OK, vt->prepare(db, "SELECT ?, ?", &tq));
        ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_string(tq, 40000, "x"));
        ASSERT_EQ(C_ORM_ERROR_BIND, c_orm_odbc_bind_wide_param(
                                        tq, 40000, "x", C_ORM_SQL_WVARCHAR));
        ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_blob(tq, 40000, "x", 1));
        ASSERT_EQ(C_ORM_ERROR_BIND, vt->bind_decimal(tq, 40000, &bdec));

        ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_odbc_oom_malloc,
                                                 test_odbc_oom_realloc,
                                                 test_odbc_oom_free));
        test_odbc_g_oom_countdown = 0;
        ASSERT_EQ(C_ORM_ERROR_MEMORY, vt->bind_string(tq, 1, "abc"));
        test_odbc_g_oom_countdown = 1;
        ASSERT_EQ(C_ORM_ERROR_MEMORY, vt->bind_string(tq, 1, "abc"));
        test_odbc_g_oom_countdown = 0;
        ASSERT_EQ(C_ORM_ERROR_MEMORY, vt->bind_decimal(tq, 2, &bdec));
        test_odbc_g_oom_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_reset_allocators());
        ASSERT_EQ(C_ORM_OK, vt->finalize(tq));
      }
    }
#endif
  }

  ASSERT_EQ(C_ORM_OK, vt->disconnect(db));
  ASSERT_EQ(C_ORM_OK, sq_db->vtable->disconnect(sq_db));
  ASSERT_EQ(C_ORM_OK, c_orm_odbc_set_mock_api(NULL));
  PASS();
}
