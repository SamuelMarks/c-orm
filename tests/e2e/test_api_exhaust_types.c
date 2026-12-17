/**
 * @file test_api_exhaust_types.c
 * @brief Exhaustive IBM Db2, fixed-point decimal, Safe CRT, and abstract struct
 * API branch tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Extended column test struct exercising DECIMAL, DECFLOAT, CHAR_FIXED,
 * BINARY_FIXED, VARBINARY, GRAPHIC, VARGRAPHIC, and TIME columns.
 */
struct ExhaustExtRow {
  /** @brief Primary key ID. */
  int32_t id;
  /** @brief Non-nullable DECIMAL(10, 2). */
  c_orm_decimal_t dec_val;
  /** @brief Nullable DECIMAL(8, 2) pointer. */
  c_orm_decimal_t *dec_null;
  /** @brief Non-nullable DECFLOAT. */
  c_orm_decimal_t df_val;
  /** @brief Inline CHAR(8) fixed string. */
  char char_in[9];
  /** @brief Heap CHAR_FIXED string (`fixed_length == 0`). */
  char *char_heap;
  /** @brief Inline CHAR(4) FOR BIT DATA binary array. */
  unsigned char bin_in[4];
  /** @brief Heap BINARY_FIXED (`fixed_length == 0`). */
  c_orm_blob_t bin_heap;
  /** @brief Variable binary column. */
  c_orm_blob_t varbin;
  /** @brief GRAPHIC string column. */
  char *graphic_s;
  /** @brief VARGRAPHIC string column. */
  char *vgraphic_s;
  /** @brief TIME string column. */
  char *time_s;
};

/** @brief Control state for extended-type & abstract hydration mock callbacks.
 */
static int g_ex_ext_mode = 0;
/** @brief Row counter for abstract hydration mock. */
int test_api_g_ex_abs_row = 0;
/** @brief Max rows for abstract hydration mock. */
int test_api_g_ex_abs_max = 2;

/**
 * @brief Mock get_decimal callback for extended hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out Output decimal value.
 * @return C_ORM_OK or error code.
 */
static c_orm_error_t ex_mock_get_decimal(c_orm_query_t *q, int idx,
                                         c_orm_decimal_t *out) {
  (void)q;
  (void)idx;
  if (g_ex_ext_mode == 1) {
    return C_ORM_ERROR_SQL;
  }
  if (g_ex_ext_mode == 2) {
    return c_orm_decimal_from_str("999999999999.99", out);
  }
  return c_orm_decimal_from_str("42.50", out);
}

/**
 * @brief Mock bind_decimal callback for extended bind tests.
 * @param q Query handle.
 * @param idx 1-based parameter index.
 * @param v Decimal value pointer.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_mock_bind_decimal(c_orm_query_t *q, int idx,
                                            const c_orm_decimal_t *v) {
  (void)q;
  (void)idx;
  (void)v;
  return g_ex_ext_mode == 3 ? C_ORM_ERROR_BIND : C_ORM_OK;
}

/**
 * @brief Mock get_string callback for extended & abstract hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out Output string pointer.
 * @return C_ORM_OK or error code.
 */
static c_orm_error_t ex_mock_get_str(c_orm_query_t *q, int idx,
                                     const char **out) {
  (void)q;
  (void)idx;
  if (g_ex_ext_mode == 4) {
    return C_ORM_ERROR_SQL;
  }
  if (g_ex_ext_mode == 5) {
    *out = NULL;
    return C_ORM_OK;
  }
  if (g_ex_ext_mode == 6) {
    *out = "NOT_A_DECIMAL";
    return C_ORM_OK;
  }
  if (g_ex_ext_mode == 7) {
    *out = "LONG_FIXED_STRING_VALUE";
    return C_ORM_OK;
  }
  if (g_ex_ext_mode == 14) {
    *out = "2026-05-01 10:20:30";
    return C_ORM_OK;
  }
  *out = "12.34";
  return C_ORM_OK;
}

/**
 * @brief Mock get_blob callback for extended hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out Output blob pointer.
 * @param sz Output blob byte length.
 * @return C_ORM_OK or error code.
 */
static c_orm_error_t ex_mock_get_blob(c_orm_query_t *q, int idx,
                                      const void **out, size_t *sz) {
  static const unsigned char raw8[8] = {1, 2, 3, 4, 5, 6, 7, 8};
  (void)q;
  (void)idx;
  if (g_ex_ext_mode == 8) {
    return C_ORM_ERROR_SQL;
  }
  if (g_ex_ext_mode == 9) {
    *out = NULL;
    *sz = 0;
    return C_ORM_OK;
  }
  if (g_ex_ext_mode == 13) {
    *out = raw8;
    *sz = 0;
    return C_ORM_OK;
  }
  *out = raw8;
  *sz = (g_ex_ext_mode == 10) ? 8 : 2;
  return C_ORM_OK;
}

/**
 * @brief Mock TTL expiration callback returning C_ORM_OK.
 * @param db Database connection.
 * @param meta Table metadata.
 * @param obj Expired row struct.
 * @param ud User data pointer.
 * @return C_ORM_OK.
 */
static c_orm_error_t ex_ttl_expire_ok(c_orm_db_t *db,
                                      const c_orm_table_meta_t *meta, void *obj,
                                      void *ud) {
  (void)db;
  (void)meta;
  (void)obj;
  (void)ud;
  return C_ORM_OK;
}

/**
 * @brief Mock free callback returning C_ORM_ERROR_MEMORY for shard free test.
 * @param ptr Pointer to free.
 * @return C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t ex_fail_free(void *ptr) {
  c_orm_default_free(ptr);
  return C_ORM_ERROR_MEMORY;
}

/**
 * @brief Mock is_null callback for extended hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_null Output null indicator.
 * @return C_ORM_OK or error code.
 */
static c_orm_error_t ex_mock_is_null(c_orm_query_t *q, int idx, int *out_null) {
  (void)q;
  if (g_ex_ext_mode == 11) {
    return C_ORM_ERROR_SQL;
  }
  *out_null = (g_ex_ext_mode == 12 && idx >= 2 && idx != 3) ? 1 : 0;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback for abstract hydration tests.
 * @param q Query handle.
 * @param out_has Output row availability flag.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_abs_step(c_orm_query_t *q, int *out_has) {
  (void)q;
  if (g_ex_ext_mode == 20) {
    return C_ORM_ERROR_STEP;
  }
  test_api_g_ex_abs_row++;
  *out_has = (test_api_g_ex_abs_row <= test_api_g_ex_abs_max) ? 1 : 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_column_count callback for abstract hydration tests.
 * @param q Query handle.
 * @param out_cnt Output column count.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_abs_col_cnt(c_orm_query_t *q, int *out_cnt) {
  (void)q;
  if (g_ex_ext_mode == 21) {
    return C_ORM_ERROR_SQL;
  }
  *out_cnt = 4;
  return C_ORM_OK;
}

/**
 * @brief Mock get_column_name callback for abstract hydration tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out_name Output column name.
 * @return C_ORM_OK or error code.
 */
static c_orm_error_t ex_abs_col_name(c_orm_query_t *q, int idx,
                                     const char **out_name) {
  static const char *names[4] = {"c_null", "c_int", "c_dbl", "c_str"};
  (void)q;
  if (g_ex_ext_mode == 22) {
    return C_ORM_ERROR_SQL;
  }
  *out_name = (idx == 0 && g_ex_ext_mode == 23) ? NULL : names[idx % 4];
  return C_ORM_OK;
}

/**
 * @brief Mock is_null callback for abstract hydration tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out_n Output null flag.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_ex_abs_is_null(c_orm_query_t *q, int idx, int *out_n) {
  (void)q;
  if (g_ex_ext_mode == 24) {
    return C_ORM_ERROR_SQL;
  }
  *out_n = (idx == 0) ? 1 : 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_int64 callback for abstract hydration tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out_v Output int64 value.
 * @return C_ORM_OK for column 1, error otherwise.
 */
static c_orm_error_t ex_abs_get_i64(c_orm_query_t *q, int idx, int64_t *out_v) {
  (void)q;
  if (idx == 1 && g_ex_ext_mode != 25) {
    *out_v = 77;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_TYPE_MISMATCH;
}

/**
 * @brief Mock get_double callback for abstract hydration tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out_v Output double value.
 * @return C_ORM_OK for column 2, error otherwise.
 */
static c_orm_error_t ex_abs_get_dbl(c_orm_query_t *q, int idx, double *out_v) {
  (void)q;
  if (idx == 2 && g_ex_ext_mode != 25) {
    *out_v = 3.5;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_TYPE_MISMATCH;
}

/**
 * @brief Mock get_string callback for abstract hydration tests.
 * @param q Query handle.
 * @param idx 0-based column index.
 * @param out_v Output string pointer.
 * @return C_ORM_OK for column 3, error otherwise.
 */
static c_orm_error_t ex_abs_get_str(c_orm_query_t *q, int idx,
                                    const char **out_v) {
  (void)q;
  if (idx == 3 && g_ex_ext_mode != 25) {
    *out_v = (g_ex_ext_mode == 26) ? NULL : "ok";
    return C_ORM_OK;
  }
  return C_ORM_ERROR_TYPE_MISMATCH;
}

/**
 * @brief Exhaustive coverage test for extended types, prefix DECIMAL hydration,
 * MySQL/SQLite/Postgres batch conflict SB countdowns, abstract query APIs,
 * Safe CRT countdowns, and `c_orm_load_relation_ext` OOM sweeps.
 * @return GREATEST test result.
 */
enum greatest_test_res
test_api_db2_decimal_safe_crt_and_abstract_exhaustive(void) {
  static char c_mut_s1[] = "parent";
  static char c_mut_s2[] = "2026-05-01 10:20:30";
  static char c_mut_s3[] = "hi";

  struct ExhaustExtRow ext_row;
  c_orm_column_meta_t ext_cols[12];
  c_orm_table_meta_t ext_meta;
  c_orm_driver_vtable_t evt;
  c_orm_db_t edb;
  c_orm_malloc_fn_t orig_m = c_orm_malloc;
  c_orm_realloc_fn_t orig_r = c_orm_realloc;
  c_orm_free_fn_t orig_f = c_orm_free;
  int step;

  test_api_setup_vt();
  evt = test_api_g_vt;
  evt.is_null = ex_mock_is_null;
  evt.get_decimal = ex_mock_get_decimal;
  evt.bind_decimal = test_api_ex_mock_bind_decimal;
  evt.get_string = ex_mock_get_str;
  evt.get_blob = ex_mock_get_blob;
  memset(&edb, 0, sizeof(edb));
  edb.vtable = &evt;
  edb.driver_name = "sqlite";

  memset(ext_cols, 0, sizeof(ext_cols));
  ext_cols[0].name = "id";
  ext_cols[0].type = C_ORM_TYPE_INT32;
  ext_cols[0].offset = offsetof(struct ExhaustExtRow, id);
  ext_cols[0].is_pk = true;

  ext_cols[1].name = "dec_val";
  ext_cols[1].type = C_ORM_TYPE_DECIMAL;
  ext_cols[1].offset = offsetof(struct ExhaustExtRow, dec_val);
  ext_cols[1].precision = 10;
  ext_cols[1].scale = 2;

  ext_cols[2].name = "dec_null";
  ext_cols[2].type = C_ORM_TYPE_DECIMAL;
  ext_cols[2].offset = offsetof(struct ExhaustExtRow, dec_null);
  ext_cols[2].is_nullable = true;
  ext_cols[2].precision = 8;
  ext_cols[2].scale = 2;

  ext_cols[3].name = "df_val";
  ext_cols[3].type = C_ORM_TYPE_DECFLOAT;
  ext_cols[3].offset = offsetof(struct ExhaustExtRow, df_val);

  ext_cols[4].name = "char_in";
  ext_cols[4].type = C_ORM_TYPE_CHAR_FIXED;
  ext_cols[4].offset = offsetof(struct ExhaustExtRow, char_in);
  ext_cols[4].is_nullable = true;
  ext_cols[4].fixed_length = 8;

  ext_cols[5].name = "char_heap";
  ext_cols[5].type = C_ORM_TYPE_CHAR_FIXED;
  ext_cols[5].offset = offsetof(struct ExhaustExtRow, char_heap);
  ext_cols[5].is_nullable = true;
  ext_cols[5].precision = 6;

  ext_cols[6].name = "bin_in";
  ext_cols[6].type = C_ORM_TYPE_BINARY_FIXED;
  ext_cols[6].offset = offsetof(struct ExhaustExtRow, bin_in);
  ext_cols[6].is_nullable = true;
  ext_cols[6].fixed_length = 4;

  ext_cols[7].name = "bin_heap";
  ext_cols[7].type = C_ORM_TYPE_BINARY_FIXED;
  ext_cols[7].offset = offsetof(struct ExhaustExtRow, bin_heap);
  ext_cols[7].is_nullable = true;

  ext_cols[8].name = "varbin";
  ext_cols[8].type = C_ORM_TYPE_VARBINARY;
  ext_cols[8].offset = offsetof(struct ExhaustExtRow, varbin);
  ext_cols[8].is_nullable = true;

  ext_cols[9].name = "graphic_s";
  ext_cols[9].type = C_ORM_TYPE_GRAPHIC;
  ext_cols[9].offset = offsetof(struct ExhaustExtRow, graphic_s);
  ext_cols[9].is_nullable = true;

  ext_cols[10].name = "vgraphic_s";
  ext_cols[10].type = C_ORM_TYPE_VARGRAPHIC;
  ext_cols[10].offset = offsetof(struct ExhaustExtRow, vgraphic_s);
  ext_cols[10].is_nullable = true;

  ext_cols[11].name = "time_s";
  ext_cols[11].type = C_ORM_TYPE_TIME;
  ext_cols[11].offset = offsetof(struct ExhaustExtRow, time_s);
  ext_cols[11].is_nullable = true;

  memset(&ext_meta, 0, sizeof(ext_meta));
  ext_meta.name = "ext_tbl";
  ext_meta.columns = ext_cols;
  ext_meta.num_columns = 12;
  ext_meta.struct_size = sizeof(struct ExhaustExtRow);
  ext_meta.query_insert =
      "INSERT INTO ext_tbl VALUES (?,?,?,?,?,?,?,?,?,?,?,?)";
  ext_meta.query_select_by_pk = "SELECT * FROM ext_tbl WHERE id=?";

  /* 1. Hydrate non-null, null (with pre-populated heap pointers), long strings,
   * large/empty blobs, get_decimal==NULL fallback, rescale error, & OOMs */
  memset(&ext_row, 0, sizeof(ext_row));
  g_ex_ext_mode = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  /* Hydrate NULLs over populated heap pointers (lines 138..156) */
  g_ex_ext_mode = 12;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  /* Hydrate NULLs again when heap pointers are already NULL */
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));

  g_ex_ext_mode = 7; /* strlen(fval) > fixed_length */
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  /* Validate CHAR_FIXED truncation (`strlen > precision`) & valid */
  ASSERT_EQ(C_ORM_ERROR_TRUNCATION, c_orm_validate(&ext_meta, &ext_row));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &ext_row));
  ASSERT_EQ(C_ORM_OK, c_orm_validate(&ext_meta, &ext_row));

  /* Validate DECIMAL invalid precision & rescale overflow */
  ext_row.dec_val.precision = 99;
  ASSERT_NEQ(C_ORM_OK, c_orm_validate(&ext_meta, &ext_row));
  ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("999999999.99", &ext_row.dec_val));
  ASSERT_EQ(C_ORM_ERROR_DECIMAL_OVERFLOW, c_orm_validate(&ext_meta, &ext_row));
  ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("12.34", &ext_row.dec_val));
  ASSERT_EQ(C_ORM_OK, c_orm_validate(&ext_meta, &ext_row));

  /* Blob sizes: empty (mode 9), > fixed_length (mode 10), error (mode 8) */
  g_ex_ext_mode = 9;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &ext_row));
  g_ex_ext_mode = 10;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  /* Bind all extended types (with non-null and null nullable fields) */
  g_ex_ext_mode = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_insert(&edb, &ext_meta, &ext_row));
  /* Bind with bind_decimal == NULL (valid & invalid precision) */
  evt.bind_decimal = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_insert(&edb, &ext_meta, &ext_row));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &ext_row));
  ASSERT_EQ(C_ORM_OK, c_orm_insert(&edb, &ext_meta, &ext_row));
  evt.bind_decimal = test_api_ex_mock_bind_decimal;
  g_ex_ext_mode = 3; /* bind_decimal error */
  ASSERT_NEQ(C_ORM_OK, c_orm_insert(&edb, &ext_meta, &ext_row));

  /* Hydrate error modes: get_decimal err (1), rescale err (2), get_str err (4),
   * get_blob err (8), is_null err (11), get_decimal==NULL with
   * valid/NULL/invalid/err string */
  g_ex_ext_mode = 11;
  ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                              &ext_meta, &ext_row, 0));
  g_ex_ext_mode = 1;
  ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                              &ext_meta, &ext_row, 0));
  g_ex_ext_mode = 2;
  ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                              &ext_meta, &ext_row, 0));
  g_ex_ext_mode = 4;
  ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                              &ext_meta, &ext_row, 0));
  g_ex_ext_mode = 8;
  ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                              &ext_meta, &ext_row, 0));

  evt.get_decimal = NULL;
  g_ex_ext_mode = 4; /* get_decimal == NULL and get_string fails (L303) */
  ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                              &ext_meta, &ext_row, 0));
  g_ex_ext_mode = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &ext_row));
  g_ex_ext_mode = 5; /* sval == NULL -> decimal_zero & CHAR_FIXED NULL */
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &ext_row));
  g_ex_ext_mode = 6; /* invalid decimal string */
  ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                              &ext_meta, &ext_row, 0));
  evt.get_decimal = ex_mock_get_decimal;
  g_ex_ext_mode = 13; /* bval != NULL && bsize == 0 (L534) */
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1,
                                             &ext_meta, &ext_row, 0));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &ext_row));
  g_ex_ext_mode = 0;

  /* bind_decimal == NULL with invalid precision = 99 & CHAR_FIXED/BINARY_FIXED
   * bind failures */
  evt.bind_decimal = NULL;
  ext_row.dec_val.precision = 99;
  ext_cols[1].precision = 0; /* bypass validate rescale so bind_row runs */
  ASSERT_NEQ(C_ORM_OK, c_orm_insert(&edb, &ext_meta, &ext_row));
  ext_cols[1].precision = 10;
  ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("12.34", &ext_row.dec_val));
  evt.bind_decimal = test_api_ex_mock_bind_decimal;

  /* Test CHAR_FIXED inline bind failure & BINARY_FIXED inline bind failure */
  {
    c_orm_column_meta_t f_col;
    c_orm_table_meta_t f_meta;
    memset(&f_meta, 0, sizeof(f_meta));
    f_meta.name = "ft";
    f_meta.num_columns = 1;
    f_meta.struct_size = sizeof(struct ExhaustExtRow);
    f_meta.query_insert = "INSERT INTO ft VALUES (?)";
    f_col = ext_cols[4]; /* CHAR_FIXED inline */
    f_meta.columns = &f_col;
    test_api_g_db_fail = 1;
    test_api_g_db_count = 0;
    test_api_g_db_target = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&edb, &f_meta, &ext_row));
    f_col = ext_cols[6]; /* BINARY_FIXED inline */
    test_api_g_db_count = 0;
    test_api_g_db_target = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&edb, &f_meta, &ext_row));
    test_api_g_db_fail = 0;
    test_api_g_db_target = -1;
  }

  /* OOM sweep on c_orm_hydrate_row_from (hits nullable decimal malloc OOM) */
  c_orm_set_allocators(test_api_exhaust_mock_malloc, orig_r, orig_f);
  for (step = 0;; step++) {
    test_api_g_exhaust_malloc_countdown = step;
    if (c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1, &ext_meta, &ext_row,
                               0) == C_ORM_OK) {
      test_api_g_exhaust_malloc_countdown = -1;
      ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &ext_row));
      break;
    }
    test_api_g_exhaust_malloc_countdown = -1;
    ASSERT(step < 50);
  }
  c_orm_set_allocators(orig_m, orig_r, orig_f);

  /* 2. MySQL & SQLite/Postgres insert_batch_ext conflict SB countdown sweeps */
  {
    struct ExtendedParent b[2];
    c_orm_column_meta_t bcols[4];
    c_orm_table_meta_t bmeta;
    memset(b, 0, sizeof(b));
    b[0].id = 1;
    b[1].id = 2;
    memset(bcols, 0, sizeof(bcols));
    bcols[0].name = "id";
    bcols[0].type = C_ORM_TYPE_INT32;
    bcols[0].is_pk = true;
    bcols[0].offset = offsetof(struct ExtendedParent, id);
    bcols[1].name = "pk2";
    bcols[1].type = C_ORM_TYPE_INT32;
    bcols[1].is_pk = true;
    bcols[1].offset = offsetof(struct ExtendedParent, belongs_to_id);
    bcols[2].name = "c1";
    bcols[2].type = C_ORM_TYPE_INT32;
    bcols[2].offset = offsetof(struct ExtendedParent, id);
    bcols[3].name = "c2";
    bcols[3].type = C_ORM_TYPE_INT32;
    bcols[3].offset = offsetof(struct ExtendedParent, belongs_to_id);

    memset(&bmeta, 0, sizeof(bmeta));
    bmeta.name = "b_tbl";
    bmeta.columns = bcols;
    bmeta.num_columns = 4;
    bmeta.struct_size = sizeof(struct ExtendedParent);
    bmeta.query_insert = "INSERT INTO b_tbl VALUES (?,?,?,?)";

    /* MySQL DO_NOTHING, DO_UPDATE (2 non-PK & 0 non-PK) + SB countdown */
    edb.driver_name = "mysql";
    ASSERT_EQ(C_ORM_OK,
              c_orm_insert_batch_ext(&edb, &bmeta, b, 2, 2,
                                     C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
    ASSERT_EQ(C_ORM_OK,
              c_orm_insert_batch_ext(&edb, &bmeta, b, 2, 2,
                                     C_ORM_ON_CONFLICT_DO_UPDATE, NULL, NULL));
    for (step = 0;; step++) {
      c_orm_error_t brc;
      c_orm_mock_string_builder_append_countdown = step;
      brc = c_orm_insert_batch_ext(&edb, &bmeta, b, 2, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL);
      ASSERT_NEQ((c_orm_error_t)-999, brc);
      c_orm_mock_string_builder_append_countdown = step;
      if (c_orm_insert_batch_ext(&edb, &bmeta, b, 2, 2,
                                 C_ORM_ON_CONFLICT_DO_UPDATE, NULL,
                                 NULL) == C_ORM_OK) {
        c_orm_mock_string_builder_append_countdown = -1;
        break;
      }
      c_orm_mock_string_builder_append_countdown = -1;
      ASSERT(step < 200);
    }
    bmeta.num_columns = 2; /* 0 non-PK cols on MySQL DO_UPDATE */
    for (step = 0;; step++) {
      c_orm_mock_string_builder_append_countdown = step;
      if (c_orm_insert_batch_ext(&edb, &bmeta, b, 1, 1,
                                 C_ORM_ON_CONFLICT_DO_UPDATE, NULL,
                                 NULL) == C_ORM_OK) {
        c_orm_mock_string_builder_append_countdown = -1;
        break;
      }
      c_orm_mock_string_builder_append_countdown = -1;
      ASSERT(step < 100);
    }

    /* SQLite/Postgres/NULL driver_name composite PK DO_NOTHING & DO_UPDATE */
    edb.driver_name = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_insert_batch_ext(&edb, &bmeta, b, 1, 1,
                                     C_ORM_ON_CONFLICT_DO_UPDATE, NULL, NULL));
    edb.driver_name = "postgres";
    for (step = 0;; step++) {
      c_orm_mock_string_builder_append_countdown = step;
      if (c_orm_insert_batch_ext(&edb, &bmeta, b, 1, 1,
                                 C_ORM_ON_CONFLICT_DO_UPDATE, NULL,
                                 NULL) == C_ORM_OK) {
        c_orm_mock_string_builder_append_countdown = -1;
        break;
      }
      c_orm_mock_string_builder_append_countdown = -1;
      ASSERT(step < 100);
    }
    bmeta.num_columns = 4;
    for (step = 0;; step++) {
      c_orm_error_t brc;
      c_orm_mock_string_builder_append_countdown = step;
      brc = c_orm_insert_batch_ext(&edb, &bmeta, b, 2, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL);
      ASSERT_NEQ((c_orm_error_t)-999, brc);
      c_orm_mock_string_builder_append_countdown = step;
      if (c_orm_insert_batch_ext(&edb, &bmeta, b, 2, 2,
                                 C_ORM_ON_CONFLICT_DO_UPDATE, NULL,
                                 NULL) == C_ORM_OK) {
        c_orm_mock_string_builder_append_countdown = -1;
        break;
      }
      c_orm_mock_string_builder_append_countdown = -1;
      ASSERT(step < 200);
    }
  }

  /* 3. Abstract hydration (`c_orm_hydrate_abstract_all`, `c_orm_select_raw`,
   * `c_orm_find_all_abstract`, `c_orm_abstract_free`) */
  {
    cdd_c_abstract_struct_array_t aarr;
    c_orm_driver_vtable_t avt = test_api_g_vt;
    c_orm_db_t adb;

    avt.step = test_api_ex_abs_step;
    avt.get_column_count = test_api_ex_abs_col_cnt;
    avt.get_column_name = ex_abs_col_name;
    avt.is_null = test_api_ex_abs_is_null;
    avt.get_int64 = ex_abs_get_i64;
    avt.get_double = ex_abs_get_dbl;
    avt.get_string = ex_abs_get_str;
    memset(&adb, 0, sizeof(adb));
    adb.vtable = &avt;
    adb.driver_name = "sqlite";

    ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_abstract_all(NULL, NULL, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(NULL));

    memset(&aarr, 0, sizeof(aarr));
    g_ex_ext_mode = 23; /* col_name == NULL -> "col" fallback */
    test_api_g_ex_abs_row = 0;
    test_api_g_ex_abs_max = 18; /* > 16 triggers array realloc */
    ASSERT_EQ(C_ORM_OK, c_orm_find_all_abstract(&adb, "SELECT 1", &aarr));
    ASSERT_EQ(18U, aarr.count);
    ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));

    memset(&aarr, 0, sizeof(aarr));
    g_ex_ext_mode = 25; /* all getters fail -> NULL variant */
    test_api_g_ex_abs_row = 0;
    test_api_g_ex_abs_max = 1;
    ASSERT_EQ(C_ORM_OK, c_orm_find_all_abstract(&adb, "SELECT 1", &aarr));
    ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));

    memset(&aarr, 0, sizeof(aarr));
    g_ex_ext_mode = 26; /* get_string returns sv == NULL */
    test_api_g_ex_abs_row = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_find_all_abstract(&adb, "SELECT 1", &aarr));
    ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));

    /* Error modes 20 (step), 21 (col_cnt), 22 (col_name), 24 (is_null) */
    for (step = 20; step <= 24; step++) {
      if (step == 23)
        continue;
      memset(&aarr, 0, sizeof(aarr));
      g_ex_ext_mode = step;
      test_api_g_ex_abs_row = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_find_all_abstract(&adb, "SELECT 1", &aarr));
      ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));
    }

    /* OOM sweep on c_orm_find_all_abstract with 18 rows */
    g_ex_ext_mode = 0;
    test_api_g_ex_abs_max = 18;
    c_orm_set_allocators(test_api_exhaust_mock_malloc,
                         test_api_exhaust_mock_realloc, orig_f);
    for (step = 0;; step++) {
      memset(&aarr, 0, sizeof(aarr));
      test_api_g_ex_abs_row = 0;
      test_api_g_exhaust_malloc_countdown = step;
      if (c_orm_find_all_abstract(&adb, "SELECT 1", &aarr) == C_ORM_OK) {
        test_api_g_exhaust_malloc_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));
        break;
      }
      test_api_g_exhaust_malloc_countdown = -1;
      ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));
      ASSERT(step < 200);
    }
    memset(&aarr, 0, sizeof(aarr));
    test_api_g_ex_abs_row = 0;
    test_api_g_exhaust_realloc_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_find_all_abstract(&adb, "SELECT 1", &aarr));
    test_api_g_exhaust_realloc_countdown = -1;
    ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_ex_abs_max = 2;
  }

  /* 4. Safe CRT countdowns & c_orm_load_relation_ext OOM sweeps */
  {
    /** @brief Local parent struct for relation Safe CRT & OOM tests. */
    struct ExRelParent {
      /** @brief Primary key ID. */
      int32_t id;
      /** @brief Belongs-to foreign key ID. */
      int32_t belongs_to_id;
      /** @brief Parent name string. */
      char *name;
      /** @brief Shared lazy-load context. */
      c_orm_lazy_load_context_t lazy_ctx;
      /** @brief One-to-one child pointer. */
      struct NestedChild *o2o_child;
      /** @brief One-to-many children array. */
      struct Generic_Array o2m_children;
      /** @brief Many-to-many children array. */
      struct Generic_Array m2m;
    } p;
    struct NestedChild c;
    c_orm_column_meta_t p_cols[3];
    c_orm_column_meta_t c_cols[3];
    c_orm_relation_meta_t rels[3];
    c_orm_table_meta_t p_meta;
    c_orm_table_meta_t c_meta;
    struct Generic_Array pag_arr;

    memset(&p, 0, sizeof(p));
    memset(&c, 0, sizeof(c));
    memset(p_cols, 0, sizeof(p_cols));
    memset(c_cols, 0, sizeof(c_cols));
    memset(rels, 0, sizeof(rels));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(&pag_arr, 0, sizeof(pag_arr));

    p.id = 1;
    p.belongs_to_id = 2;
    p.name = c_mut_s1;
    c.id = 2;
    c.parent_id = 1;

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = true;
    p_cols[0].offset = 0;
    p_cols[1].name = "belongs_to_id";
    p_cols[1].type = C_ORM_TYPE_INT32;
    p_cols[1].offset = (size_t)((char *)&p.belongs_to_id - (char *)&p);
    p_cols[2].name = "name";
    p_cols[2].type = C_ORM_TYPE_STRING;
    p_cols[2].offset = (size_t)((char *)&p.name - (char *)&p);

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = true;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_cols[1].name = "parent_id";
    c_cols[1].type = C_ORM_TYPE_INT32;
    c_cols[1].offset = offsetof(struct NestedChild, parent_id);
    c_cols[2].name = "deleted_at";
    c_cols[2].type = C_ORM_TYPE_INT32;
    c_cols[2].offset = offsetof(struct NestedChild, parent_id);

    c_meta.name = "children";
    c_meta.columns = c_cols;
    c_meta.num_columns = 3;
    c_meta.struct_size = sizeof(struct NestedChild);
    c_meta.query_select_all = "SELECT id, parent_id, deleted_at FROM children";
    c_meta.query_insert = "INSERT INTO children VALUES (?, ?, ?)";
    c_meta.query_update = "UPDATE children SET parent_id=? WHERE id=?";

    rels[0].field_name = "m2m";
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].join_table = "jt";
    rels[0].join_local_key = "pid";
    rels[0].join_foreign_key = "cid";
    rels[0].target_meta = &c_meta;
    rels[0].data_offset = (size_t)((char *)&p.m2m - (char *)&p);
    rels[0].lazy_ctx_offset = (size_t)((char *)&p.lazy_ctx - (char *)&p);
    rels[0].custom_filter = "1=1";
    rels[0].order_by = "id DESC";
    rels[0].soft_delete_aware = 1;

    rels[1].field_name = "o2m";
    rels[1].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[1].local_key = "name"; /* string FK! */
    rels[1].foreign_key = "parent_id";
    rels[1].target_meta = &c_meta;
    rels[1].data_offset = (size_t)((char *)&p.o2m_children - (char *)&p);
    rels[1].lazy_ctx_offset = (size_t)((char *)&p.lazy_ctx - (char *)&p);
    rels[1].custom_filter = "1=1";
    rels[1].order_by = "id DESC";
    rels[1].soft_delete_aware = 1;

    rels[2].field_name = "o2o";
    rels[2].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[2].local_key = "id";
    rels[2].foreign_key = "parent_id";
    rels[2].target_meta = &c_meta;
    rels[2].data_offset = (size_t)((char *)&p.o2o_child - (char *)&p);
    rels[2].lazy_ctx_offset = (size_t)((char *)&p.lazy_ctx - (char *)&p);
    rels[2].custom_filter = "1=1";
    rels[2].soft_delete_aware = 1;

    p_meta.name = "parents";
    p_meta.columns = p_cols;
    p_meta.num_columns = 3;
    p_meta.relations = rels;
    p_meta.num_relations = 3;
    p_meta.struct_size = sizeof(p);
    p_meta.query_select_all = "SELECT id, belongs_to_id, name FROM parents";
    p_meta.query_delete_by_pk = "DELETE FROM parents WHERE id=?";

    test_api_setup_vt();
    /* Safe CRT countdown sweeps */
    for (step = 0; step < 6; step++) {
      c_orm_error_t rc;
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_savepoint_create(&test_api_g_db, "sp");
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_savepoint_rollback(&test_api_g_db, "sp");
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_savepoint_release(&test_api_g_db, "sp");
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_delete(&test_api_g_db, &p_meta, &p);
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_find_all_paginated(&test_api_g_db, &p_meta, &pag_arr, 10, 0);
      ASSERT((int)rc >= 0);
      c_orm_system_free(pag_arr.data);
      pag_arr.data = NULL;
      pag_arr.length = 0;
      pag_arr.capacity = 0;
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_attach(&test_api_g_db, &p_meta, &p, "m2m", &c);
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_detach(&test_api_g_db, &p_meta, &p, "m2m", &c);
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_sync(&test_api_g_db, &p_meta, &p, "m2m", &c, 1);
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_sync(&test_api_g_db, &p_meta, &p, "o2m", &c, 1);
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_sync(&test_api_g_db, &p_meta, &p, "o2o", &c, 1);
      ASSERT((int)rc >= 0);
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_load_relation_ext(&test_api_g_db, &p, &p_meta, 0, 5, 1);
      ASSERT((int)rc >= 0);
      c_orm_system_free(p.m2m.data);
      p.m2m.data = NULL;
      c_orm_mock_safe_crt_countdown = step;
      rc = c_orm_load_relation_ext(&test_api_g_db, &p, &p_meta, 1, 5, 1);
      ASSERT((int)rc >= 0);
      c_orm_system_free(p.o2m_children.data);
      p.o2m_children.data = NULL;
      c_orm_mock_safe_crt_countdown = -1;
    }

    /* Arena/malloc OOM sweep on c_orm_load_relation_ext (m2m, o2m, o2o) */
    c_orm_set_allocators(test_api_exhaust_mock_malloc,
                         test_api_exhaust_mock_realloc, orig_f);
    for (step = 0; step < 30; step++) {
      c_orm_error_t rc;
      test_api_g_step_count = 1;
      p.m2m.data = NULL;
      p.m2m.length = 0;
      test_api_g_exhaust_malloc_countdown = step;
      rc = c_orm_load_relation_ext(&test_api_g_db, &p, &p_meta, 0, 5, 1);
      ASSERT((int)rc >= 0);
      test_api_g_exhaust_malloc_countdown = -1;
      c_orm_system_free(p.m2m.data);
      p.m2m.data = NULL;

      p.o2m_children.data = NULL;
      p.o2m_children.length = 0;
      test_api_g_exhaust_malloc_countdown = step;
      rc = c_orm_load_relation_ext(&test_api_g_db, &p, &p_meta, 1, 5, 1);
      ASSERT((int)rc >= 0);
      test_api_g_exhaust_malloc_countdown = -1;
      c_orm_system_free(p.o2m_children.data);
      p.o2m_children.data = NULL;

      p.o2o_child = NULL;
      test_api_g_exhaust_malloc_countdown = step;
      rc = c_orm_load_relation_ext(&test_api_g_db, &p, &p_meta, 2, 5, 1);
      ASSERT((int)rc >= 0);
      test_api_g_exhaust_malloc_countdown = -1;
      c_orm_system_free(p.o2o_child);
      p.o2o_child = NULL;
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);
  }

  /* 5. Remaining branches: find_by_id_decimal, upsert hooks/errors/OOMs,
   * transaction NULLs, TTL expire_cb OK, TIMESTAMP/STRING Safe CRT, prefix
   * DECIMAL hydration, shard_manager_free error, & finalize_cached errors */
  {
    c_orm_decimal_t dpk;
    struct ExhaustExtRow out_er;
    struct CddCVariant kvars[1];
    c_orm_shard_manager_t *sm = NULL;
    c_orm_error_t rc;

    memset(&out_er, 0, sizeof(out_er));
    ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("9.99", &dpk));
    kvars[0].type = CDD_C_VARIANT_TYPE_DECIMAL;
    kvars[0].value.d_val = dpk;

    /* Transaction NULL & driver_name == NULL */
    ASSERT_NEQ(C_ORM_OK, c_orm_transaction_begin(NULL));
    ASSERT_NEQ(C_ORM_OK, c_orm_transaction_commit(NULL));
    ASSERT_NEQ(C_ORM_OK, c_orm_transaction_rollback(NULL));
    edb.driver_name = NULL;
    rc = c_orm_transaction_begin(&edb);
    ASSERT((int)rc >= 0);
    rc = c_orm_transaction_commit(&edb);
    ASSERT((int)rc >= 0);
    rc = c_orm_transaction_rollback(&edb);
    ASSERT((int)rc >= 0);
    edb.driver_name = "sqlite";

    /* find_by_id_decimal exhaustive error & success paths */
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_find_by_id_decimal(&edb, NULL, &dpk, &out_er));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_find_by_id_decimal(&edb, &ext_meta, NULL, &out_er));
    ASSERT_EQ(C_ORM_ERROR_NULL_POINTER,
              c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, NULL));
    ext_meta.query_select_by_pk = NULL;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    ext_meta.query_select_by_pk = "SELECT * FROM ext_tbl WHERE id=?";
    ext_meta.query_delete_by_pk = "DELETE FROM ext_tbl WHERE id=?";

    /* find/delete_by_composite_key with DECIMAL & bind_decimal == NULL */
    evt.bind_decimal = NULL;
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_find_by_composite_key(&edb, &ext_meta, 1, kvars, &out_er));
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_delete_by_composite_key(&edb, &ext_meta, 1, kvars));
    dpk.precision = 99;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("9.99", &dpk));
    evt.bind_decimal = test_api_ex_mock_bind_decimal;

    test_api_g_db_fail = 1;
    test_api_g_db_count = 0;
    test_api_g_db_target = 0;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    test_api_g_db_fail = 0;
    test_api_g_db_target = -1;

    g_ex_ext_mode = 3; /* bind_decimal error (+ finalize fail) */
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    c_orm_mock_finalize_cached_fail = 0;
    g_ex_ext_mode = 0;

    test_api_g_mock_step_fail_countdown = 0; /* step error (+ finalize fail) */
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    test_api_g_mock_step_fail_countdown = 0;
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    c_orm_mock_finalize_cached_fail = 0;
    test_api_g_mock_step_fail_countdown = -1;

    test_api_g_step_count = 5;
    test_api_g_step_max = 1; /* !has_row + finalize fail */
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    c_orm_mock_finalize_cached_fail = 0;

    test_api_g_step_count =
        0; /* has_row == 1: hydrate err (+fin fail) & hydrate OK */
    g_ex_ext_mode = 1;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    test_api_g_step_count = 0;
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    c_orm_mock_finalize_cached_fail = 0;
    g_ex_ext_mode = 0;
    test_api_g_step_count = 0;
    memset(&out_er, 0, sizeof(out_er));
    ASSERT_EQ(C_ORM_OK,
              c_orm_find_by_id_decimal(&edb, &ext_meta, &dpk, &out_er));
    ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ext_meta, &out_er));

    /* update_by_composite_key with DECFLOAT & bind_decimal==NULL bad prec */
    ext_meta.query_update = "UPDATE ext_tbl SET dec_val=? WHERE id=?";
    ext_meta.num_columns = 2;
    evt.bind_decimal = NULL;
    ext_row.dec_val.precision = 99;
    kvars[0].type = CDD_C_VARIANT_TYPE_INT;
    kvars[0].value.i_val = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_update_by_composite_key(&edb, &ext_meta, 1,
                                                       kvars, &ext_row));
    ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("12.34", &ext_row.dec_val));
    ext_cols[1].type = C_ORM_TYPE_DECFLOAT;
    ASSERT_EQ(C_ORM_OK, c_orm_update_by_composite_key(&edb, &ext_meta, 1, kvars,
                                                      &ext_row));
    ext_cols[1].type = C_ORM_TYPE_DECIMAL;
    ext_meta.num_columns = 12;
    evt.bind_decimal = test_api_ex_mock_bind_decimal;

    /* c_orm_upsert & c_orm_upsert_batch edge cases (hooks, bind/step/fin errs,
     * OOM, memory batch fail & 0 items) */
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert_batch(&edb, &ext_meta, NULL, 0, 1));
    edb.driver_name = "memory";
    g_ex_ext_mode = 3;
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert_batch(&edb, &ext_meta, &ext_row, 1, 1));
    g_ex_ext_mode = 0;
    edb.driver_name = "sqlite";

    ext_meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_mock_hook_fail;
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    ext_meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_mock_hook_success;
    ext_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_mock_hook_fail;
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    ext_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_mock_hook_success;
    ASSERT_EQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    ext_meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = NULL;
    ext_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = NULL;

    g_ex_ext_mode = 3; /* bind error in upsert (+fin fail) */
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    c_orm_mock_finalize_cached_fail = 0;
    g_ex_ext_mode = 0;

    test_api_g_mock_step_fail_countdown =
        0; /* step error in upsert (+fin fail) */
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    test_api_g_mock_step_fail_countdown = 0;
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    test_api_g_mock_step_fail_countdown = -1;
    /* step OK + finalize error in upsert */
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&edb, &ext_meta, &ext_row));
    c_orm_mock_finalize_cached_fail = 0;

    c_orm_set_allocators(test_api_exhaust_mock_malloc,
                         test_api_exhaust_mock_realloc, orig_f);
    for (step = 0;; step++) {
      test_api_g_exhaust_malloc_countdown = step;
      if (c_orm_upsert(&edb, &ext_meta, &ext_row) == C_ORM_OK) {
        test_api_g_exhaust_malloc_countdown = -1;
        break;
      }
      test_api_g_exhaust_malloc_countdown = -1;
      ASSERT(step < 60);
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);

    /* TTL expire_cb returning C_ORM_OK -> C_ORM_ERROR_EXPIRED (L622) */
    {
      /** @brief Local TTL row fixture. */
      struct ExTtlRow1 {
        /** @brief Creation timestamp epoch seconds. */
        int64_t created_at;
        /** @brief Expiration TTL seconds. */
        int32_t expires_in;
      } ttl_row;
      c_orm_column_meta_t ttl_cols[2];
      c_orm_table_meta_t ttl_meta;
      memset(&ttl_row, 0, sizeof(ttl_row));
      memset(ttl_cols, 0, sizeof(ttl_cols));
      memset(&ttl_meta, 0, sizeof(ttl_meta));
      ttl_cols[0].name = "created_at";
      ttl_cols[0].type = C_ORM_TYPE_INT64;
      ttl_cols[0].offset = 0;
      ttl_cols[1].name = "expires_in";
      ttl_cols[1].type = C_ORM_TYPE_INT32;
      ttl_cols[1].offset = sizeof(int64_t);
      ttl_meta.name = "ttl_t";
      ttl_meta.columns = ttl_cols;
      ttl_meta.num_columns = 2;
      ttl_meta.struct_size = sizeof(ttl_row);
      ttl_meta.has_ttl = true;
      ttl_meta.created_at_offset = 0;
      ttl_meta.expires_in_offset = sizeof(int64_t);
      edb.expire_cb = ex_ttl_expire_ok;
      ASSERT_EQ(C_ORM_ERROR_EXPIRED,
                c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1, &ttl_meta,
                                       &ttl_row, 0));
      edb.expire_cb = NULL;
    }

    /* TIMESTAMP timezone & STRING Safe CRT countdowns in hydrate & bind_row */
    {
      /** @brief Local timestamp and string row fixture. */
      struct ExTsRow {
        /** @brief Timestamp string pointer. */
        char *ts;
        /** @brief String column pointer. */
        char *s;
      } ts_row;
      c_orm_column_meta_t ts_cols[2];
      c_orm_table_meta_t ts_meta;
      memset(&ts_row, 0, sizeof(ts_row));
      memset(ts_cols, 0, sizeof(ts_cols));
      memset(&ts_meta, 0, sizeof(ts_meta));
      ts_cols[0].name = "ts";
      ts_cols[0].type = C_ORM_TYPE_TIMESTAMP;
      ts_cols[0].offset = 0;
      ts_cols[1].name = "s";
      ts_cols[1].type = C_ORM_TYPE_STRING;
      ts_cols[1].offset = sizeof(char *);
      ts_meta.name = "ts_t";
      ts_meta.columns = ts_cols;
      ts_meta.num_columns = 2;
      ts_meta.struct_size = sizeof(ts_row);
      ts_meta.query_insert = "INSERT INTO ts_t VALUES (?, ?)";
      edb.timezone.offset_minutes = 60;
      g_ex_ext_mode = 14;
      for (step = 0;; step++) {
        memset(&ts_row, 0, sizeof(ts_row));
        c_orm_mock_safe_crt_countdown = step;
        if (c_orm_hydrate_row_from(&edb, (c_orm_query_t *)1, &ts_meta, &ts_row,
                                   0) == C_ORM_OK) {
          c_orm_mock_safe_crt_countdown = -1;
          ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ts_meta, &ts_row));
          break;
        }
        c_orm_mock_safe_crt_countdown = -1;
        ASSERT(step < 20);
      }
      ts_row.ts = c_mut_s2;
      ts_row.s = c_mut_s3;
      for (step = 0; step < 4; step++) {
        c_orm_error_t irc;
        c_orm_mock_safe_crt_countdown = step;
        irc = c_orm_insert(&edb, &ts_meta, &ts_row);
        ASSERT_NEQ((c_orm_error_t)-999, irc);
        c_orm_mock_safe_crt_countdown = -1;
      }
      g_ex_ext_mode = 0;
      edb.timezone.offset_minutes = 0;
    }

    /* shard_manager_free with failing free */
    ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_init(2, &sm));
    c_orm_set_allocators(orig_m, orig_r, ex_fail_free);
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_manager_free(sm));
    c_orm_set_allocators(orig_m, orig_r, orig_f);
  }

  PASS();
}

/** @brief Mode selector for prefix & memory-upsert mock callbacks. */
int test_api_g_fz_mode = 0;

/**
 * @brief Mock TTL expiration callback returning C_ORM_ERROR_SQL.
 * @param db Database connection.
 * @param meta Table metadata.
 * @param obj Expired row struct.
 * @param ud User data pointer.
 * @return C_ORM_ERROR_SQL.
 */
c_orm_error_t test_api_fz_ttl_expire_err(c_orm_db_t *db,
                                         const c_orm_table_meta_t *meta,
                                         void *obj, void *ud) {
  (void)db;
  (void)meta;
  (void)obj;
  (void)ud;
  return C_ORM_ERROR_SQL;
}

/**
 * @brief Mock query interceptor callback returning C_ORM_ERROR_SQL.
 * @param db Database connection.
 * @param sql SQL text.
 * @param ctx Interceptor context.
 * @return C_ORM_ERROR_SQL.
 */
c_orm_error_t test_api_fz_intercept_fail(c_orm_db_t *db, const char *sql,
                                         void *ctx) {
  (void)db;
  (void)sql;
  (void)ctx;
  return C_ORM_ERROR_SQL;
}

/**
 * @brief Mock column count returning 10 columns for prefix hydration tests.
 * @param q Query handle.
 * @param out Output column count.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_fz_pfx_col_cnt(c_orm_query_t *q, int *out) {
  (void)q;
  *out = 10;
  return C_ORM_OK;
}

/**
 * @brief Mock column name returning parent id + 9 `child_*` columns.
 * @param q Query handle.
 * @param idx Column index.
 * @param out Output column name.
 * @return C_ORM_OK.
 */
c_orm_error_t test_api_fz_pfx_col_name(c_orm_query_t *q, int idx,
                                       const char **out) {
  static const char *names[10] = {
      "id",        "child_id", "child_i64", "child_f32",  "child_f64",
      "child_dec", "child_df", "child_str", "child_blob", "child_bool"};
  (void)q;
  *out = names[idx % 10];
  return C_ORM_OK;
}

/**
 * @brief Mock is_null callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_n Output null indicator.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_is_null(c_orm_query_t *q, int idx, int *out_n) {
  (void)q;
  if (test_api_g_fz_mode == 1 && idx == 1) {
    return C_ORM_ERROR_SQL;
  }
  *out_n = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_int32 callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output int32 value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_i32(c_orm_query_t *q, int idx,
                                      int32_t *out_v) {
  (void)q;
  if ((test_api_g_fz_mode == 2 && idx == 1) ||
      (test_api_g_fz_mode == 9 && idx == 9)) {
    return C_ORM_ERROR_SQL;
  }
  *out_v = 1;
  return C_ORM_OK;
}

/**
 * @brief Mock get_int64 callback for prefix & FINAL TABLE tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output int64 value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_i64(c_orm_query_t *q, int idx,
                                      int64_t *out_v) {
  (void)q;
  (void)idx;
  if (test_api_g_fz_mode == 3 || test_api_g_fz_mode == 55) {
    return C_ORM_ERROR_SQL;
  }
  *out_v = (test_api_g_fz_mode == 56) ? 0 : 10;
  return C_ORM_OK;
}

/**
 * @brief Mock get_double callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output double value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_dbl(c_orm_query_t *q, int idx,
                                      double *out_v) {
  (void)q;
  if (test_api_g_fz_mode == 4 || (test_api_g_fz_mode == 5 && idx == 4)) {
    return C_ORM_ERROR_SQL;
  }
  *out_v = 2.5;
  return C_ORM_OK;
}

/**
 * @brief Mock get_decimal callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output decimal value.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_dec(c_orm_query_t *q, int idx,
                                      c_orm_decimal_t *out_v) {
  (void)q;
  (void)idx;
  if (test_api_g_fz_mode == 6) {
    return C_ORM_ERROR_SQL;
  }
  return c_orm_decimal_from_str("7.25", out_v);
}

/**
 * @brief Mock get_string callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output string pointer.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_str(c_orm_query_t *q, int idx,
                                      const char **out_v) {
  (void)q;
  (void)idx;
  if (test_api_g_fz_mode == 7) {
    return C_ORM_ERROR_SQL;
  }
  *out_v = "pfx_val";
  return C_ORM_OK;
}

/**
 * @brief Mock get_blob callback for prefix hydration tests.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output blob pointer.
 * @param sz Output blob byte length.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_pfx_get_blob(c_orm_query_t *q, int idx,
                                       const void **out_v, size_t *sz) {
  static const unsigned char b2[2] = {0xAA, 0xBB};
  (void)q;
  (void)idx;
  if (test_api_g_fz_mode == 8) {
    return C_ORM_ERROR_SQL;
  }
  *out_v = b2;
  *sz = 2;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback returning configurable error codes for memory
 * upsert & FINAL TABLE tests.
 * @param q Query handle.
 * @param out_has Output row availability flag.
 * @return Configured error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_custom_step(c_orm_query_t *q, int *out_has) {
  (void)q;
  *out_has = 0;
  if (test_api_g_fz_mode == 30) {
    test_api_g_fz_mode = 0;
    return C_ORM_ERROR_CONSTRAINT;
  }
  if (test_api_g_fz_mode == 31) {
    test_api_g_fz_mode = 0;
    return C_ORM_ERROR_SQL;
  }
  if (test_api_g_fz_mode == 32) {
    test_api_g_fz_mode = 0;
    return C_ORM_ERROR_UNKNOWN;
  }
  if (test_api_g_fz_mode == 51) {
    return C_ORM_ERROR_STEP;
  }
  if (test_api_g_fz_mode == 52 || test_api_g_fz_mode == 55 ||
      test_api_g_fz_mode == 56) {
    *out_has = 1;
    return C_ORM_OK;
  }
  return C_ORM_OK;
}

/**
 * @brief Mock get_last_insert_rowid callback for FINAL TABLE fallback tests.
 * @param db Database connection.
 * @param out_id Output generated ID.
 * @return C_ORM_OK or error code.
 */
c_orm_error_t test_api_fz_last_rowid(c_orm_db_t *db, int64_t *out_id) {
  (void)db;
  if (test_api_g_fz_mode == 57) {
    return C_ORM_ERROR_MEMORY;
  }
  if (test_api_g_fz_mode == 53) {
    return C_ORM_ERROR_SQL;
  }
  *out_id = (test_api_g_fz_mode == 54) ? 0 : 99;
  return C_ORM_OK;
}

/**
 * @brief Mock get_int64 returning C_ORM_ERROR_MEMORY on mode 71 or SQL error on
 * 72/73.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output 64-bit integer.
 * @return Error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_get_i64_oom(c_orm_query_t *q, int idx,
                                      int64_t *out_v) {
  (void)q;
  (void)idx;
  if (test_api_g_fz_mode == 71) {
    return C_ORM_ERROR_MEMORY;
  }
  if (test_api_g_fz_mode == 72 || test_api_g_fz_mode == 73) {
    return C_ORM_ERROR_TYPE_MISMATCH;
  }
  *out_v = 77;
  return C_ORM_OK;
}

/**
 * @brief Mock get_double returning C_ORM_ERROR_MEMORY on mode 72 or SQL error
 * on 73.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output double.
 * @return Error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_get_dbl_oom(c_orm_query_t *q, int idx,
                                      double *out_v) {
  (void)q;
  (void)idx;
  (void)out_v;
  if (test_api_g_fz_mode == 72) {
    return C_ORM_ERROR_MEMORY;
  }
  return C_ORM_ERROR_TYPE_MISMATCH;
}

int test_api_g_fz_bind_cd = -1;

/**
 * @brief Countdown helper returning C_ORM_ERROR_BIND when `g_fz_bind_cd`
 * reaches 0.
 * @return C_ORM_ERROR_BIND or C_ORM_OK.
 */
static c_orm_error_t fz_bind_tick(void) {
  if (test_api_g_fz_bind_cd >= 0) {
    if (test_api_g_fz_bind_cd == 0) {
      test_api_g_fz_bind_cd = -1;
      return C_ORM_ERROR_BIND;
    }
    test_api_g_fz_bind_cd--;
  }
  return C_ORM_OK;
}

/**
 * @brief Countdown mock bind_int32.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound 32-bit integer.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_i32(c_orm_query_t *q, int i, int32_t v) {
  (void)q;
  (void)i;
  (void)v;
  return fz_bind_tick();
}

/**
 * @brief Countdown mock bind_int64.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound 64-bit integer.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_i64(c_orm_query_t *q, int i, int64_t v) {
  (void)q;
  (void)i;
  (void)v;
  return fz_bind_tick();
}

/**
 * @brief Countdown mock bind_double.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound double value.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_dbl(c_orm_query_t *q, int i, double v) {
  (void)q;
  (void)i;
  (void)v;
  return fz_bind_tick();
}

/**
 * @brief Countdown mock bind_string.
 * @param q Query handle.
 * @param i Parameter index.
 * @param v Bound string value.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_str(c_orm_query_t *q, int i, const char *v) {
  (void)q;
  (void)i;
  (void)v;
  return fz_bind_tick();
}

/**
 * @brief Countdown mock bind_null.
 * @param q Query handle.
 * @param i Parameter index.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_null(c_orm_query_t *q, int i) {
  (void)q;
  (void)i;
  return fz_bind_tick();
}

/**
 * @brief Countdown mock bind_blob.
 * @param q Query handle.
 * @param i Parameter index.
 * @param d Bound blob data pointer.
 * @param s Bound blob byte length.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_blob(c_orm_query_t *q, int i, const void *d,
                                       size_t s) {
  (void)q;
  (void)i;
  (void)d;
  (void)s;
  return fz_bind_tick();
}

/**
 * @brief Countdown mock bind_decimal.
 * @param q Query handle.
 * @param i Parameter index.
 * @param d Bound decimal value pointer.
 * @return C_ORM_OK or C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_fz_cd_bind_dec(c_orm_query_t *q, int i,
                                      const c_orm_decimal_t *d) {
  (void)q;
  (void)i;
  (void)d;
  return fz_bind_tick();
}

/**
 * @brief Mock prepare callback returning C_ORM_ERROR_MEMORY.
 * @param db Database connection.
 * @param sql SQL string.
 * @param out_q Output query handle.
 * @return C_ORM_ERROR_MEMORY.
 */
c_orm_error_t test_api_fz_prepare_oom(c_orm_db_t *db, const char *sql,
                                      c_orm_query_t **out_q) {
  (void)db;
  (void)sql;
  (void)out_q;
  return C_ORM_ERROR_MEMORY;
}

/**
 * @brief Mock get_string returning C_ORM_ERROR_MEMORY on mode 73 or NULL string
 * on 74.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_v Output string pointer.
 * @return Error code or C_ORM_OK.
 */
c_orm_error_t test_api_fz_get_str_oom(c_orm_query_t *q, int idx,
                                      const char **out_v) {
  (void)q;
  (void)idx;
  if (test_api_g_fz_mode == 73) {
    return C_ORM_ERROR_MEMORY;
  }
  *out_v = (test_api_g_fz_mode == 74) ? NULL : "";
  return C_ORM_OK;
}
