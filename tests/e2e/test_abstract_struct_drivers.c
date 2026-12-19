/**
 * @file test_abstract_struct_drivers.c
 * @brief Fixed-point decimal, Generic ODBC, IBM Db2, and OOM abstract_struct
 * hydration tests.
 */

/* clang-format off */
#include "test_abstract_struct_common.h"
#include "test_abstract_struct_oom.h"
/* clang-format on */

static int g_as_db2_mode = 0;
static int g_as_row = 0;
static int g_as_fail_finalize = 0;
static int g_as_fail_step_on_2 = 0;
static int g_as_fail_bind = 0;
static int g_as_fail_getters = 0;
static int g_as_dummy_h = 1;

/**
 * @brief Mock SQLAllocHandle for abstract_struct ODBC schema inspection tests.
 * @param HandleType ODBC handle type.
 * @param InputHandle Parent handle.
 * @param OutputHandlePtr Output handle pointer.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_AllocHandle(
    c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t InputHandle,
    c_orm_sqlhandle_t *OutputHandlePtr) {
  (void)HandleType;
  (void)InputHandle;
  *OutputHandlePtr = &g_as_dummy_h;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFreeHandle for abstract_struct ODBC schema inspection tests.
 * @param HandleType ODBC handle type.
 * @param Handle Handle to release.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
ASMock_FreeHandle(c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t Handle) {
  (void)HandleType;
  (void)Handle;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLSetEnvAttr for abstract_struct ODBC schema inspection tests.
 * @param h Environment handle.
 * @param a Attribute identifier.
 * @param v Attribute value pointer.
 * @param l Attribute length.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_SetEnvAttr(c_orm_sqlhenv_t h,
                                                         c_orm_sqlinteger_t a,
                                                         c_orm_sqlpointer_t v,
                                                         c_orm_sqlinteger_t l) {
  (void)h;
  (void)a;
  (void)v;
  (void)l;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDriverConnect for abstract_struct ODBC schema tests.
 * @param h Connection handle.
 * @param w Window handle.
 * @param in Input connection string.
 * @param l1 Input string length.
 * @param out Output connection string buffer.
 * @param cap Output buffer capacity.
 * @param l2 Output string length pointer.
 * @param drv Driver completion flag.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_DriverConnect(
    c_orm_sqlhdbc_t h, c_orm_sqlhwnd_t w, c_orm_sqlchar_t *in,
    c_orm_sqlsmallint_t l1, c_orm_sqlchar_t *out, c_orm_sqlsmallint_t cap,
    c_orm_sqlsmallint_t *l2, c_orm_sqlusmallint_t drv) {
  (void)h;
  (void)w;
  (void)in;
  (void)l1;
  (void)out;
  (void)cap;
  (void)drv;
  *l2 = 0;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDisconnect for abstract_struct ODBC schema tests.
 * @param h Connection handle.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_Disconnect(c_orm_sqlhdbc_t h) {
  (void)h;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLEndTran for abstract_struct ODBC schema tests.
 * @param t Handle type.
 * @param h Handle.
 * @param c Completion type.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_EndTran(c_orm_sqlsmallint_t t,
                                                      c_orm_sqlhandle_t h,
                                                      c_orm_sqlsmallint_t c) {
  (void)t;
  (void)h;
  (void)c;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLPrepare for abstract_struct ODBC schema tests.
 * @param h Statement handle.
 * @param s SQL text.
 * @param l SQL text length.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_Prepare(c_orm_sqlhstmt_t h,
                                                      c_orm_sqlchar_t *s,
                                                      c_orm_sqlinteger_t l) {
  (void)h;
  (void)s;
  (void)l;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLExecute for abstract_struct ODBC schema tests.
 * @param h Statement handle.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_Execute(c_orm_sqlhstmt_t h) {
  (void)h;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLBindParameter for abstract_struct ODBC schema tests.
 * @param h Statement handle.
 * @param p 1-based parameter ordinal.
 * @param io Input/output direction.
 * @param vt C value type.
 * @param pt SQL parameter type.
 * @param cs Column size.
 * @param dd Decimal digits.
 * @param vp Parameter value buffer.
 * @param bl Buffer length.
 * @param ind Length/null indicator pointer.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_BindParameter(
    c_orm_sqlhstmt_t h, c_orm_sqlusmallint_t p, c_orm_sqlsmallint_t io,
    c_orm_sqlsmallint_t vt, c_orm_sqlsmallint_t pt, c_orm_sqlulen_t cs,
    c_orm_sqlsmallint_t dd, c_orm_sqlpointer_t vp, c_orm_sqllen_t bl,
    c_orm_sqllen_t *ind) {
  (void)h;
  (void)p;
  (void)io;
  (void)vt;
  (void)pt;
  (void)cs;
  (void)dd;
  (void)vp;
  (void)bl;
  (void)ind;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLNumResultCols for abstract_struct ODBC schema tests.
 * @param h Statement handle.
 * @param c Output column count.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
ASMock_NumResultCols(c_orm_sqlhstmt_t h, c_orm_sqlsmallint_t *c) {
  (void)h;
  *c = 0;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFetch for abstract_struct ODBC schema tests.
 * @param h Statement handle.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_NO_DATA.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_Fetch(c_orm_sqlhstmt_t h) {
  (void)h;
  g_as_row++;
  return g_as_row <= g_as_db2_mode ? C_ORM_SQL_SUCCESS : C_ORM_SQL_NO_DATA;
}

/**
 * @brief Mock SQLGetData returning catalog metadata columns.
 * @param h Statement handle.
 * @param col 1-based column ordinal.
 * @param tt Target C type.
 * @param vp Destination value buffer.
 * @param bl Buffer capacity.
 * @param ind Output byte length / null indicator.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_GetData(
    c_orm_sqlhstmt_t h, c_orm_sqlusmallint_t col, c_orm_sqlsmallint_t tt,
    c_orm_sqlpointer_t vp, c_orm_sqllen_t bl, c_orm_sqllen_t *ind) {
  (void)h;
  (void)tt;
  if (col == 4) {
    C_ORM_STRCPY((char *)vp, (size_t)bl, "AMT");
    *ind = 3;
  } else if (col == 6) {
    C_ORM_STRCPY((char *)vp, (size_t)bl, "DECIMAL");
    *ind = 7;
  } else if (col == 7) {
    *(c_orm_sqlinteger_t *)vp = 11;
    *ind = 4;
  } else if (col == 9) {
    *(c_orm_sqlsmallint_t *)vp = 2;
    *ind = 2;
  } else {
    if ((int)col != 18) {
      return C_ORM_SQL_ERROR;
    }
    C_ORM_STRCPY((char *)vp, (size_t)bl, g_as_row == 1 ? "NO" : "YES");
    *ind = g_as_row == 1 ? 2 : 3;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFreeStmt for abstract_struct ODBC schema tests.
 * @param h Statement handle.
 * @param o Free option.
 * @return C_ORM_SQL_SUCCESS.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_FreeStmt(c_orm_sqlhstmt_t h,
                                                       c_orm_sqlusmallint_t o) {
  (void)h;
  (void)o;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLGetDiagRec for abstract_struct ODBC schema tests.
 * @param ht Handle type.
 * @param h Handle.
 * @param r 1-based record ordinal.
 * @param st Output SQLSTATE buffer.
 * @param ne Output native error code.
 * @param m Output diagnostic message buffer.
 * @param bl Message buffer capacity.
 * @param tl Output message length.
 * @return C_ORM_SQL_NO_DATA.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_GetDiagRec(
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
 * @brief Mock SQLColumns for abstract_struct ODBC schema tests.
 * @param h Statement handle.
 * @param c1 Catalog name.
 * @param l1 Catalog name length.
 * @param c2 Schema name.
 * @param l2 Schema name length.
 * @param c3 Table name.
 * @param l3 Table name length.
 * @param c4 Column name filter.
 * @param l4 Column filter length.
 * @return C_ORM_SQL_SUCCESS or C_ORM_SQL_ERROR.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API ASMock_Columns(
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
  if (g_as_db2_mode < 0) {
    return C_ORM_SQL_ERROR;
  }
  g_as_row = 0;
  return C_ORM_SQL_SUCCESS;
}

static int g_as_max_rows = 2;

/**
 * @brief Mock prepare vtable callback for Db2 catalog introspection tests.
 * @param db Database handle.
 * @param sql SQL query string.
 * @param out_q Output prepared query handle.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t as_mock_prepare(c_orm_db_t *db, const char *sql,
                                     c_orm_query_t **out_q) {
  (void)db;
  if (g_as_db2_mode == 1 && strstr(sql, "SYSCAT.COLUMNS") != NULL) {
    g_as_row = 0;
    *out_q = (c_orm_query_t *)&g_as_dummy_h;
    return C_ORM_OK;
  }
  if (g_as_db2_mode == 2 && strstr(sql, "SYSIBM.SYSCOLUMNS") != NULL) {
    g_as_row = 0;
    *out_q = (c_orm_query_t *)&g_as_dummy_h;
    return C_ORM_OK;
  }
  if (g_as_db2_mode == 3) {
    /* Both prepare succeed, step fails on LUW, z/OS succeeds */
    g_as_row = (strstr(sql, "SYSCAT") != NULL) ? -99 : 0;
    *out_q = (c_orm_query_t *)&g_as_dummy_h;
    return C_ORM_OK;
  }
  if (g_as_db2_mode == 4) {
    /* Both prepare succeed, both fail on bind/step -> falls back to ODBC */
    g_as_row = -99;
    *out_q = (c_orm_query_t *)&g_as_dummy_h;
    return C_ORM_OK;
  }
  if (g_as_db2_mode == 5 && strstr(sql, "SYSIBM.SYSCOLUMNS") != NULL) {
    g_as_row = -99;
    *out_q = (c_orm_query_t *)&g_as_dummy_h;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_SQL;
}

/**
 * @brief Mock bind_string vtable callback for Db2 catalog tests.
 * @param q Query handle.
 * @param idx 1-based bind index.
 * @param v String value.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
static c_orm_error_t as_mock_bind_str(c_orm_query_t *q, int idx,
                                      const char *v) {
  (void)q;
  (void)idx;
  (void)v;
  return g_as_fail_bind ? C_ORM_ERROR_BIND : C_ORM_OK;
}

/**
 * @brief Mock step vtable callback for Db2 catalog tests.
 * @param q Query handle.
 * @param out_has Output row availability flag.
 * @return C_ORM_OK or C_ORM_ERROR_STEP.
 */
static c_orm_error_t as_mock_step(c_orm_query_t *q, int *out_has) {
  (void)q;
  if (g_as_row == -99) {
    return C_ORM_ERROR_STEP;
  }
  g_as_row++;
  if (g_as_fail_step_on_2 && g_as_row == 2) {
    return C_ORM_ERROR_STEP;
  }
  *out_has = (g_as_row <= g_as_max_rows) ? 1 : 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_string vtable callback for Db2 catalog tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out Output string pointer.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t as_mock_get_str(c_orm_query_t *q, int idx,
                                     const char **out) {
  static const int fail_col[4] = {-1, 0, 1, 4};
  (void)q;
  if (g_as_fail_getters >= 1 && g_as_fail_getters <= 3 &&
      idx == fail_col[g_as_fail_getters]) {
    return C_ORM_ERROR_SQL;
  }
  if (g_as_fail_getters == 6) {
    if (idx == 0) {
      *out = (g_as_row == 1) ? NULL : "COL2";
    } else if (idx == 1) {
      *out = (g_as_row == 2) ? NULL : "DECIMAL";
    } else {
      *out = NULL;
    }
    return C_ORM_OK;
  }
  if (idx == 0) {
    *out = (g_as_row == 1) ? "BAL" : "NOTE";
  } else if (idx == 1) {
    *out = "DECIMAL";
  } else {
    *out = (g_as_row == 1) ? "N" : "Y";
  }
  return C_ORM_OK;
}

/**
 * @brief Mock get_int32 vtable callback for Db2 catalog tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out Output int32 value.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t as_mock_get_i32(c_orm_query_t *q, int idx, int32_t *out) {
  (void)q;
  if (g_as_fail_getters == 4 || (g_as_fail_getters == 5 && idx == 3)) {
    return C_ORM_ERROR_SQL;
  }
  *out = (idx == 2) ? 9 : 2;
  return C_ORM_OK;
}

/**
 * @brief Mock finalize vtable callback for Db2 catalog tests.
 * @param q Query handle.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t as_mock_finalize(c_orm_query_t *q) {
  (void)q;
  return g_as_fail_finalize ? C_ORM_ERROR_SQL : C_ORM_OK;
}

/** @brief Host struct fixture with an exact `c_orm_decimal_t` field. */
typedef struct MockDecStruct {
  /** @brief Price decimal field. */
  c_orm_decimal_t price;
} mock_dec_struct_t;

/** @brief Covers DECIMAL variants and ODBC/Db2 schema inspection in
 * `src/abstract_struct.c`. */
enum greatest_test_res test_abstract_decimal_odbc_db2_coverage(void) {
  static char c_mut_s14[] = "x";
  static char c_mut_s15[] = "hello";
  static char c_mut_s16[] = "77.25";
  static char c_mut_s17[] = "not_a_dec";

  cdd_c_abstract_struct_t as1;
  cdd_c_abstract_struct_t as2;
  cdd_c_abstract_struct_array_t arr;
  cdd_c_variant_t v;
  char *json = NULL;
  mock_dec_struct_t ds_in;
  mock_dec_struct_t ds_out;
  cdd_c_prop_meta_t dprop;
  cdd_c_meta_t dmeta;
  c_orm_table_meta_t tmeta;
  cdd_c_column_meta_t *out_cmeta = NULL;
  size_t out_nc = 0;
  c_orm_odbc_api_t oapi;
  c_orm_db_t *odb = NULL;
  c_orm_driver_vtable_t dvt;
  c_orm_db_t mock_db;
  int step;

  /* 1. DECIMAL variant copy, print, to_json, array_to_json (valid & invalid) */
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&as1));
  v.type = CDD_C_VARIANT_TYPE_DECIMAL;
  ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("12345.67", &v.value.d_val));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as1, "amount", &v));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_deep_copy(&as2, &as1));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_print(&as2));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_to_json(&as2, &json));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(json));
  json = NULL;

  /* Corrupt precision (>38) to exercise c_orm_decimal_to_str error branches */
  as2.kvs[0].value.value.d_val.precision = 99;
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_print(&as2));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, cdd_c_abstract_struct_to_json(&as2, &json));

  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_init(&arr, 2));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_append(&arr, &as1));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_to_json(&arr, &json));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(json));
  json = NULL;
  ASSERT_EQ(JSONSuccess, json_set_allocation_functions(mock_parson_malloc,
                                                       mock_parson_free));
  for (step = 0; step < 10; step++) {
    astruct_oom_countdown = step;
    if (cdd_c_abstract_struct_to_json(&arr.items[0], &json) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(json));
      json = NULL;
    }
  }
  for (step = 0; step < 15; step++) {
    astruct_oom_countdown = step;
    if (cdd_c_abstract_struct_array_to_json(&arr, &json) == C_ORM_OK) {
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(json));
      json = NULL;
    }
  }
  astruct_oom_countdown = -1;
  ASSERT_EQ(JSONSuccess, json_set_allocation_functions(NULL, NULL));

  /* cdd_c_realloc > 2147483647 size guard */
  {
    cdd_c_abstract_struct_array_t huge_arr;
    memset(&huge_arr, 0, sizeof(huge_arr));
    huge_arr.capacity =
        ((size_t)1073741824U / sizeof(cdd_c_abstract_struct_t)) + 1U;
    huge_arr.count = huge_arr.capacity;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              cdd_c_abstract_struct_array_append(&huge_arr, &as2));
  }
  arr.items[0].kvs[0].value.value.d_val.precision = 99;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            cdd_c_abstract_struct_array_to_json(&arr, &json));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_free(&arr));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as2));

  /* 2. DECIMAL hydration & table_meta_to_column_meta & specific<->abstract */
  {
    cdd_c_column_meta_t hcols[2];
    void *hrow[2];
    c_orm_decimal_t dval;
    c_orm_decimal_from_str("-99.95", &dval);
    hcols[0].name = "dec_col";
    hcols[0].inferred_type = SQL_TYPE_NUMERIC;
    hcols[1].name = "df_col";
    hcols[1].inferred_type = SQL_TYPE_DECFLOAT;
    hrow[0] = &dval;
    hrow[1] = &dval;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_hydrate(&as1, hrow, hcols, 2));
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as1));
  }

  {
    c_orm_column_meta_t all_tcols[11];
    c_orm_type_t all_types[11] = {
        C_ORM_TYPE_INT32,  C_ORM_TYPE_INT64,   C_ORM_TYPE_FLOAT,
        C_ORM_TYPE_DOUBLE, C_ORM_TYPE_DECIMAL, C_ORM_TYPE_BOOL,
        C_ORM_TYPE_BLOB,   C_ORM_TYPE_DATE,    C_ORM_TYPE_TIMESTAMP,
        C_ORM_TYPE_STRING, C_ORM_TYPE_DECFLOAT};
    memset(all_tcols, 0, sizeof(all_tcols));
    for (step = 0; step < 11; step++) {
      all_tcols[step].name = "col";
      all_tcols[step].type = all_types[step];
    }
    ASSERT_EQ(C_ORM_OK, c_orm_free_column_meta(NULL));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_table_meta_to_column_meta(NULL, &out_cmeta, &out_nc));
    memset(&tmeta, 0, sizeof(tmeta));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_table_meta_to_column_meta(&tmeta, NULL, &out_nc));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_table_meta_to_column_meta(&tmeta, &out_cmeta, NULL));
    tmeta.num_columns = 0;
    ASSERT_EQ(C_ORM_OK,
              c_orm_table_meta_to_column_meta(&tmeta, &out_cmeta, &out_nc));
    tmeta.columns = all_tcols;
    tmeta.num_columns = 11;
    old_malloc = c_orm_malloc;
    old_realloc = c_orm_realloc;
    c_orm_set_allocators(mock_malloc_astruct, old_realloc, c_orm_free);
    astruct_oom_countdown = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_table_meta_to_column_meta(&tmeta, &out_cmeta, &out_nc));
    astruct_oom_countdown = -1;
    c_orm_set_allocators(old_malloc, old_realloc, c_orm_free);
    ASSERT_EQ(C_ORM_OK,
              c_orm_table_meta_to_column_meta(&tmeta, &out_cmeta, &out_nc));
    ASSERT_EQ(C_ORM_OK, c_orm_free_column_meta(out_cmeta));
  }

  /* String abstract_to_specific inline NULL failure & heap strdup OOM */
  {
    /** @brief Local string layout fixture for abstract_to_specific tests. */
    struct AsStrOut {
      /** @brief Fixed-capacity inline string buffer. */
      char fixed_s[8];
      /** @brief Heap-allocated string pointer. */
      char *heap_s;
    } s_out;
    cdd_c_prop_meta_t sprops[2];
    cdd_c_meta_t smeta;
    memset(&s_out, 0, sizeof(s_out));
    memset(sprops, 0, sizeof(sprops));
    sprops[0].name = "fixed_s";
    sprops[0].type = "C_ORM_TYPE_STRING";
    sprops[0].offset = 0;
    sprops[0].length = 8;
    sprops[1].name = "heap_s";
    sprops[1].type = "C_ORM_TYPE_STRING";
    sprops[1].offset = 8;
    sprops[1].length = 0;
    smeta.name = "s_out";
    smeta.size = sizeof(s_out);
    smeta.num_props = 2;
    smeta.props = sprops;

    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&as1));
    v.type = CDD_C_VARIANT_TYPE_STRING;
    v.value.s_val = c_mut_s14;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as1, "fixed_s", &v));
    as1.kvs[0].value.value.s_val = NULL;
    ASSERT_NEQ(C_ORM_OK, cdd_c_abstract_to_specific(&s_out, &as1, &smeta, 0));
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as1));

    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&as1));
    v.type = CDD_C_VARIANT_TYPE_STRING;
    v.value.s_val = c_mut_s15;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as1, "heap_s", &v));
    old_malloc = c_orm_malloc;
    old_realloc = c_orm_realloc;
    c_orm_set_allocators(mock_malloc_astruct, old_realloc, c_orm_free);
    astruct_oom_countdown = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              cdd_c_abstract_to_specific(&s_out, &as1, &smeta, 0));
    astruct_oom_countdown = -1;
    c_orm_set_allocators(old_malloc, old_realloc, c_orm_free);
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as1));
  }

  memset(&dprop, 0, sizeof(dprop));
  dprop.name = "price";
  dprop.type = "C_ORM_TYPE_DECIMAL";
  dprop.offset = offsetof(mock_dec_struct_t, price);
  dmeta.name = "mock_dec_struct_t";
  dmeta.size = sizeof(mock_dec_struct_t);
  dmeta.num_props = 1;
  dmeta.props = &dprop;

  c_orm_decimal_from_str("42.50", &ds_in.price);
  ASSERT_EQ(C_ORM_OK, cdd_c_specific_to_abstract(&as1, &ds_in, &dmeta));
  memset(&ds_out, 0, sizeof(ds_out));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_to_specific(&ds_out, &as1, &dmeta, 1));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as1));

  /* abstract_to_specific DECIMAL from valid string, bad string, mismatch */
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&as1));
  v.type = CDD_C_VARIANT_TYPE_STRING;
  v.value.s_val = c_mut_s16;
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as1, "price", &v));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_to_specific(&ds_out, &as1, &dmeta, 1));
  v.value.s_val = c_mut_s17;
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as1, "price", &v));
  ASSERT_NEQ(C_ORM_OK, cdd_c_abstract_to_specific(&ds_out, &as1, &dmeta, 1));
  v.type = CDD_C_VARIANT_TYPE_INT;
  v.value.i_val = 5;
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as1, "price", &v));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            cdd_c_abstract_to_specific(&ds_out, &as1, &dmeta, 1));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_to_specific(&ds_out, &as1, &dmeta, 0));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as1));

  /* JSON non-object/array/boolean/null/float roundtrip branches */
  ASSERT_EQ(
      C_ORM_OK,
      cdd_c_abstract_struct_from_json(
          "{\"i\":1,\"f\":1.5,\"bt\":true,\"bf\":false,\"n\":null,\"a\":[]}",
          &as1));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as1));

  /* 3. cdd_c_inspect_schema_odbc & cdd_c_inspect_schema_db2 */
  memset(&oapi, 0, sizeof(oapi));
  oapi.SQLAllocHandle = ASMock_AllocHandle;
  oapi.SQLFreeHandle = ASMock_FreeHandle;
  oapi.SQLSetEnvAttr = ASMock_SetEnvAttr;
  oapi.SQLDriverConnect = ASMock_DriverConnect;
  oapi.SQLDisconnect = ASMock_Disconnect;
  oapi.SQLEndTran = ASMock_EndTran;
  oapi.SQLPrepare = ASMock_Prepare;
  oapi.SQLExecute = ASMock_Execute;
  oapi.SQLBindParameter = ASMock_BindParameter;
  oapi.SQLNumResultCols = ASMock_NumResultCols;
  oapi.SQLFetch = ASMock_Fetch;
  oapi.SQLGetData = ASMock_GetData;
  oapi.SQLFreeStmt = ASMock_FreeStmt;
  oapi.SQLGetDiagRec = ASMock_GetDiagRec;
  oapi.SQLColumns = ASMock_Columns;

  ASSERT_EQ(C_ORM_OK, c_orm_odbc_connect_raw(&oapi, "DSN=x", "odbc", NULL, 0, 1,
                                             0, &odb));
  {
    c_orm_sqlsmallint_t dummy_cols = 0;
    ASSERT_EQ(C_ORM_SQL_SUCCESS, oapi.SQLEndTran(0, NULL, 0));
    ASSERT_EQ(C_ORM_SQL_SUCCESS, oapi.SQLPrepare(NULL, NULL, 0));
    ASSERT_EQ(C_ORM_SQL_SUCCESS, oapi.SQLExecute(NULL));
    ASSERT_EQ(C_ORM_SQL_SUCCESS,
              oapi.SQLBindParameter(NULL, 1, 0, 0, 0, 0, 0, NULL, 0, NULL));
    ASSERT_EQ(C_ORM_SQL_SUCCESS, oapi.SQLNumResultCols(NULL, &dummy_cols));
    ASSERT_EQ(C_ORM_SQL_SUCCESS, oapi.SQLFreeStmt(NULL, 0));
  }
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, cdd_c_inspect_schema_odbc(NULL, "T", &arr));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, cdd_c_inspect_schema_odbc(odb, NULL, &arr));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, cdd_c_inspect_schema_odbc(odb, "T", NULL));

  g_as_db2_mode = -1;
  ASSERT_NEQ(C_ORM_OK, cdd_c_inspect_schema_odbc(odb, "T", &arr));
  g_as_db2_mode = 0; /* 0 columns */
  ASSERT_EQ(C_ORM_OK, cdd_c_inspect_schema_odbc(odb, "T", &arr));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_free(&arr));
  g_as_db2_mode = 2; /* 2 columns (NO and YES nullable) */
  ASSERT_EQ(C_ORM_OK, cdd_c_inspect_schema_odbc(odb, "T", &arr));
  ASSERT_EQ(2U, arr.count);
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_free(&arr));

  /* OOM sweep on cdd_c_inspect_schema_odbc */
  old_malloc = c_orm_malloc;
  old_realloc = c_orm_realloc;
  c_orm_set_allocators(mock_malloc_astruct, mock_realloc_astruct, c_orm_free);
  for (step = 0;; step++) {
    memset(&arr, 0, sizeof(arr));
    astruct_oom_countdown = step;
    if (cdd_c_inspect_schema_odbc(odb, "T", &arr) == C_ORM_OK) {
      astruct_oom_countdown = -1;
      cdd_c_abstract_struct_array_free(&arr);
      break;
    }
    astruct_oom_countdown = -1;
    cdd_c_abstract_struct_array_free(&arr);
    ASSERT(step < 60);
  }
  c_orm_set_allocators(old_malloc, old_realloc, c_orm_free);

  /* Db2 inspect schema: NULL args, LUW, z/OS, ODBC fallback, getter/step/fin
   * errors, and OOM sweep */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, cdd_c_inspect_schema_db2(NULL, "T", &arr));
  memset(&mock_db, 0, sizeof(mock_db));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  memset(&dvt, 0, sizeof(dvt));
  dvt.prepare = as_mock_prepare;
  dvt.bind_string = as_mock_bind_str;
  dvt.step = as_mock_step;
  dvt.get_string = as_mock_get_str;
  dvt.get_int32 = as_mock_get_i32;
  dvt.finalize = as_mock_finalize;
  mock_db.vtable = &dvt;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            cdd_c_inspect_schema_db2(&mock_db, NULL, &arr));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            cdd_c_inspect_schema_db2(&mock_db, "T", NULL));

  /* Mode 1: LUW SYSCAT.COLUMNS */
  g_as_db2_mode = 1;
  ASSERT_EQ(C_ORM_OK, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  ASSERT_EQ(2U, arr.count);
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_free(&arr));

  /* Mode 2: z/OS SYSIBM.SYSCOLUMNS */
  g_as_db2_mode = 2;
  ASSERT_EQ(C_ORM_OK, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  ASSERT_EQ(2U, arr.count);
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_free(&arr));

  /* Mode 3: LUW step fails -> z/OS succeeds; also LUW finalize fails */
  g_as_db2_mode = 3;
  ASSERT_EQ(C_ORM_OK, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_free(&arr));
  g_as_fail_finalize = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_finalize = 0;

  /* Mode 4: both LUW & z/OS step fail -> falls back to ODBC; also LUW bind
   * fail & z/OS fin fail */
  g_as_db2_mode = 4;
  ASSERT_NEQ(C_ORM_OK, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_db2_mode = 1;
  g_as_fail_bind = 1;
  ASSERT_NEQ(C_ORM_OK, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_db2_mode = 2;
  g_as_fail_finalize = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_bind = 0;
  g_as_db2_mode = 5;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_finalize = 0;

  /* Getter failures percolate C_ORM_ERROR_SQL; step error on row 2 (+fin err)
   */
  g_as_db2_mode = 1;
  g_as_fail_getters = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_finalize = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_finalize = 0;
  g_as_fail_getters = 2;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_getters = 3;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_getters = 4;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_getters = 5;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_getters = 6;
  g_as_max_rows = 3;
  ASSERT_EQ(C_ORM_OK, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_array_free(&arr));
  g_as_max_rows = 2;
  g_as_fail_getters = 0;

  g_as_fail_step_on_2 = 1;
  ASSERT_EQ(C_ORM_ERROR_STEP, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_finalize = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, cdd_c_inspect_schema_db2(&mock_db, "T", &arr));
  g_as_fail_finalize = 0;
  g_as_fail_step_on_2 = 0;

  /* OOM sweep on cdd_c_inspect_schema_db2 with 10 rows (+ with finalize
   * failing) */
  g_as_max_rows = 10;
  c_orm_set_allocators(mock_malloc_astruct, mock_realloc_astruct, c_orm_free);
  for (step = 0;; step++) {
    memset(&arr, 0, sizeof(arr));
    astruct_oom_countdown = step;
    if (cdd_c_inspect_schema_db2(&mock_db, "T", &arr) == C_ORM_OK) {
      astruct_oom_countdown = -1;
      cdd_c_abstract_struct_array_free(&arr);
      break;
    }
    astruct_oom_countdown = -1;
    cdd_c_abstract_struct_array_free(&arr);
    ASSERT(step < 150);
  }
  g_as_fail_finalize = 1;
  for (step = 0; step < 120; step++) {
    memset(&arr, 0, sizeof(arr));
    astruct_oom_countdown = step;
    cdd_c_inspect_schema_db2(&mock_db, "T", &arr);
    astruct_oom_countdown = -1;
    cdd_c_abstract_struct_array_free(&arr);
  }
  g_as_fail_finalize = 0;
  g_as_max_rows = 2;

  /* Overwrite existing key under OOM + cdd_c_abstract_to_specific partial
   * dynamic string rollback on subsequent field error */
  {
    cdd_c_abstract_struct_t as_rb;
    cdd_c_variant_t v_rb;
    char s_lit1[] = "init";
    char s_lit2[] = "replacement";
    char s_bad_dec[] = "NOT_DECIMAL";
    /** @brief Local struct exercising partial string rollback on conversion. */
    struct RbTarget {
      /** @brief 32-bit integer field. */
      int i32;
      /** @brief Fixed-size inline string buffer. */
      char s_fixed[8];
      /** @brief Missing optional dynamic string pointer. */
      char *s_missing;
      /** @brief Type-mismatched dynamic string pointer. */
      char *s_wrong_type;
      /** @brief Duplicated dynamic string pointer rolled back on error. */
      char *s_dyn;
      /** @brief Decimal field receiving malformed input. */
      c_orm_decimal_t dec;
    } rb_out;
    cdd_c_prop_meta_t rb_props[6];
    cdd_c_meta_t rb_meta;

    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&as_rb));
    v_rb.type = CDD_C_VARIANT_TYPE_STRING;
    v_rb.value.s_val = s_lit1;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as_rb, "s_dyn", &v_rb));
    v_rb.value.s_val = s_lit2;
    astruct_oom_countdown = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, cdd_c_abstract_set(&as_rb, "s_dyn", &v_rb));
    astruct_oom_countdown = -1;

    v_rb.type = CDD_C_VARIANT_TYPE_INT;
    v_rb.value.i_val = 7;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as_rb, "i32", &v_rb));
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as_rb, "s_wrong_type", &v_rb));
    v_rb.type = CDD_C_VARIANT_TYPE_STRING;
    v_rb.value.s_val = s_lit1;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as_rb, "s_fixed", &v_rb));
    v_rb.value.s_val = s_bad_dec;
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_set(&as_rb, "dec", &v_rb));

    memset(rb_props, 0, sizeof(rb_props));
    rb_props[0].name = "i32";
    rb_props[0].type = "C_ORM_TYPE_INT32";
    rb_props[0].offset = offsetof(struct RbTarget, i32);
    rb_props[1].name = "s_fixed";
    rb_props[1].type = "C_ORM_TYPE_STRING";
    rb_props[1].offset = offsetof(struct RbTarget, s_fixed);
    rb_props[1].length = sizeof(rb_out.s_fixed);
    rb_props[2].name = "s_missing";
    rb_props[2].type = "C_ORM_TYPE_STRING";
    rb_props[2].offset = offsetof(struct RbTarget, s_missing);
    rb_props[3].name = "s_wrong_type";
    rb_props[3].type = "C_ORM_TYPE_STRING";
    rb_props[3].offset = offsetof(struct RbTarget, s_wrong_type);
    rb_props[4].name = "s_dyn";
    rb_props[4].type = "C_ORM_TYPE_STRING";
    rb_props[4].offset = offsetof(struct RbTarget, s_dyn);
    rb_props[5].name = "dec";
    rb_props[5].type = "C_ORM_TYPE_DECIMAL";
    rb_props[5].offset = offsetof(struct RbTarget, dec);

    memset(&rb_meta, 0, sizeof(rb_meta));
    rb_meta.size = sizeof(rb_out);
    rb_meta.props = rb_props;
    rb_meta.num_props = 6;
    memset(&rb_out, 0, sizeof(rb_out));
    ASSERT_NEQ(C_ORM_OK,
               cdd_c_abstract_to_specific(&rb_out, &as_rb, &rb_meta, 0));
    ASSERT_EQ(NULL, rb_out.s_dyn);
    ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&as_rb));
  }

  c_orm_set_allocators(old_malloc, old_realloc, c_orm_free);

  ASSERT_EQ(C_ORM_OK, odb->vtable->disconnect(odb));
  PASS();
}
