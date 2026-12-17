/**
 * @file test_api_hydration.c
 * @brief Deep row hydration, field accessors, dirty tracking, and column
 * introspection tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Test entity containing binary blob payload.
 */
struct BlobTestObj {
  int32_t id;            /**< Primary key identifier. */
  c_orm_blob_t blob_val; /**< Binary large object data. */
};

/**
 * @brief Test entity with 64-bit primary key identifier.
 */
struct T64Obj {
  char *name; /**< Entity name string. */
  int64_t id; /**< 64-bit integer primary key. */
};

/**
 * @brief Tests field introspection helper utilities and miscellaneous API
 * functions.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_field_helpers_and_misc(void) {
  static char c_mut_s0[] = "valid_pk";

  struct NestedParent p;
  c_orm_column_meta_t cols[1];
  c_orm_table_meta_t meta;

  memset(&p, 0, sizeof(p));
  memset(cols, 0, sizeof(cols));
  memset(&meta, 0, sizeof(meta));

  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_INT32;
  cols[0].offset = offsetof(struct NestedParent, id);
  cols[0].is_pk = 1;

  meta.name = "v_test";
  meta.columns = cols;
  meta.num_columns = 1;
  meta.struct_size = sizeof(p);

  /* 1. c_orm_save with view */
  meta.is_view = 1;
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY, c_orm_save(&test_api_g_db, &meta, &p));
  meta.is_view = 0;

  /* 2. c_orm_save with string PK set */
  {
    struct StringPkObj sobj;
    c_orm_column_meta_t scols[1];
    c_orm_table_meta_t smeta;
    memset(&sobj, 0, sizeof(sobj));
    memset(scols, 0, sizeof(scols));
    memset(&smeta, 0, sizeof(smeta));
    sobj.id = c_mut_s0;
    scols[0].name = "id";
    scols[0].type = C_ORM_TYPE_STRING;
    scols[0].is_pk = 1;
    scols[0].offset = offsetof(struct StringPkObj, id);
    smeta.name = "s_table";
    smeta.columns = scols;
    smeta.num_columns = 1;
    smeta.struct_size = sizeof(sobj);
    smeta.query_update = "UPDATE s_table SET id=? WHERE id=?";
    test_api_g_step_count = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_save(&test_api_g_db, &smeta, &sobj));
  }

  /* 3. Hydrate BLOB column with NULL / 0 size (exercises lines 433-435) */
  {
    struct BlobTestObj bobj;
    c_orm_column_meta_t bcols[2];
    c_orm_table_meta_t bmeta;

    memset(&bobj, 0, sizeof(bobj));
    memset(bcols, 0, sizeof(bcols));
    memset(&bmeta, 0, sizeof(bmeta));

    bcols[0].name = "id";
    bcols[0].type = C_ORM_TYPE_INT32;
    bcols[0].is_pk = 1;
    bcols[0].offset = offsetof(struct BlobTestObj, id);

    bcols[1].name = "blob_val";
    bcols[1].type = C_ORM_TYPE_BLOB;
    bcols[1].offset = offsetof(struct BlobTestObj, blob_val);

    bmeta.name = "blob_table";
    bmeta.columns = bcols;
    bmeta.num_columns = 2;
    bmeta.struct_size = sizeof(bobj);
    bmeta.query_select_by_pk = "SELECT id, blob_val FROM blob_table WHERE id=?";

    test_api_g_mock_blob_null = 1;
    test_api_g_step_count = 0;
    ASSERT_EQ(C_ORM_OK,
              c_orm_find_by_id_int32(&test_api_g_db, &bmeta, 1, &bobj));
    ASSERT_EQ(NULL, bobj.blob_val.data);
    ASSERT_EQ(0, bobj.blob_val.size);
    test_api_g_mock_blob_null = 0;
  }

  PASS();
}

/* ========================================================================= */
/* --- Deep Hydrate and Bind Coverage --- */
/* ========================================================================= */

/**
 * @brief Complex model entity containing comprehensive data types for deep
 * hydration testing.
 */
struct DeepHydrateObj {
  int32_t id;            /**< Primary key integer. */
  bool *b_nullable;      /**< Optional boolean flag pointer. */
  unsigned char b_val;   /**< Byte value. */
  int64_t *i64_nullable; /**< Optional 64-bit integer pointer. */
  int64_t i64_val;       /**< 64-bit integer value. */
  float *f_nullable;     /**< Optional float pointer. */
  float f_val;           /**< Single precision float value. */
  double *d_nullable;    /**< Optional double pointer. */
  double d_val;          /**< Double precision float value. */
  char *ts_val;          /**< Timestamp string value. */
  char *sec_val;         /**< Encrypted secure text value. */
  c_orm_point_t pt;      /**< Spatial 2D point coordinate. */
  c_orm_polygon_t poly;  /**< Spatial polygon value. */
  c_orm_blob_t blob;     /**< Binary large object. */
};

/**
 * @brief Releases dynamically allocated fields in DeepHydrateObj test instance.
 * @param obj DeepHydrateObj instance pointer.
 */
static void free_deep_obj(struct DeepHydrateObj *obj) {
  if (obj->b_nullable) {
    c_orm_system_free(obj->b_nullable);
    obj->b_nullable = NULL;
  }
  if (obj->i64_nullable) {
    c_orm_system_free(obj->i64_nullable);
    obj->i64_nullable = NULL;
  }
  if (obj->f_nullable) {
    c_orm_system_free(obj->f_nullable);
    obj->f_nullable = NULL;
  }
  if (obj->d_nullable) {
    c_orm_system_free(obj->d_nullable);
    obj->d_nullable = NULL;
  }
  if (obj->ts_val) {
    c_orm_system_free(obj->ts_val);
    obj->ts_val = NULL;
  }
  if (obj->sec_val) {
    c_orm_system_free(obj->sec_val);
    obj->sec_val = NULL;
  }
  if (obj->poly.points) {
    c_orm_system_free(obj->poly.points);
    obj->poly.points = NULL;
  }
}

/**
 * @brief Child entity for prefix-based column aliasing and hydration testing.
 */
struct PrefixChildObj {
  int32_t id;            /**< Child entity primary key. */
  char *name;            /**< Child entity name. */
  c_orm_blob_t blob;     /**< Child entity binary blob. */
  unsigned char is_flag; /**< Child boolean flag byte. */
};

/**
 * @brief Parent entity containing relation to PrefixChildObj.
 */
struct PrefixParentObj {
  int32_t id;                          /**< Parent entity primary key. */
  struct PrefixChildObj *child;        /**< Child entity pointer. */
  c_orm_lazy_load_context_t child_ctx; /**< Lazy loading context. */
};

/**
 * @brief Mock query column count returning error for prefix testing.
 * @param q Query pointer.
 * @param cnt Column count output pointer.
 * @return Error code.
 */
static c_orm_error_t mock_prefix_col_count_err(c_orm_query_t *q, int *cnt) {
  (void)q;
  (void)cnt;
  return C_ORM_ERROR_UNKNOWN;
}
/**
 * @brief Mock query column name returning failure for error testing.
 * @param q Query pointer.
 * @param i Column index.
 * @param n Column name output pointer.
 * @return Error code.
 */
static c_orm_error_t mock_prefix_col_name_err(c_orm_query_t *q, int i,
                                              const char **n) {
  (void)q;
  (void)i;
  (void)n;
  return C_ORM_ERROR_UNKNOWN;
}
/**
 * @brief Mock query column name returning NULL string for robustness testing.
 * @param q Query pointer.
 * @param i Column index.
 * @param n Column name output pointer.
 * @return Error code.
 */
static c_orm_error_t mock_prefix_col_name_null(c_orm_query_t *q, int i,
                                               const char **n) {
  (void)q;
  (void)i;
  *n = NULL;
  return C_ORM_OK;
}
/**
 * @brief Mock query column count returning 4 columns for prefix testing.
 * @param q Query pointer.
 * @param cnt Column count output pointer.
 * @return Error code.
 */
c_orm_error_t test_api_mock_prefix_col_count_ok(c_orm_query_t *q, int *cnt) {
  (void)q;
  *cnt = 5;
  return C_ORM_OK;
}
/**
 * @brief Mock query column name returning prefixed column names.
 * @param q Query pointer.
 * @param i Column index.
 * @param n Column name output pointer.
 * @return Error code.
 */
c_orm_error_t test_api_mock_prefix_col_name_ok(c_orm_query_t *q, int i,
                                               const char **n) {
  (void)q;
  if (!n)
    return C_ORM_OK;
  if (i == 1)
    *n = "child_id";
  else if (i == 2)
    *n = "child_name";
  else if (i == 3)
    *n = "child_blob";
  else if (i == 4)
    *n = "child_is_flag";
  else
    *n = "id";
  return C_ORM_OK;
}

/**
 * @brief Model entity tracking modification bit flags on fields.
 */
struct DirtyTrackedObj {
  uint64_t flags;        /**< Field modification dirty bitmask. */
  int32_t id;            /**< Entity primary key. */
  char *name;            /**< Entity name string. */
  c_orm_blob_t sec_blob; /**< Encrypted binary blob. */
  c_orm_polygon_t poly;  /**< Spatial polygon value. */
};

/**
 * @brief Tests comprehensive deep hydration and binding across complex nested
 * entities.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_hydrate_and_bind_deep(void) {
  static char c_mut_s1[] = "test_name";
  static char c_mut_s2[] = "rawbytes";

  struct DeepHydrateObj dobj;
  c_orm_column_meta_t cols[14];
  c_orm_table_meta_t dmeta;
  c_orm_driver_vtable_t dvt;
  c_orm_db_t ddb;
  c_orm_error_t rc;
  int i;
  c_orm_malloc_fn_t orig_m = c_orm_malloc;
  c_orm_realloc_fn_t orig_r = c_orm_realloc;
  c_orm_free_fn_t orig_f = c_orm_free;

  memset(&dobj, 0, sizeof(dobj));
  memset(cols, 0, sizeof(cols));
  memset(&dmeta, 0, sizeof(dmeta));
  memset(&dvt, 0, sizeof(dvt));
  memset(&ddb, 0, sizeof(ddb));

  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_INT32;
  cols[0].is_pk = 1;
  cols[0].offset = offsetof(struct DeepHydrateObj, id);
  cols[1].name = "b_null";
  cols[1].type = C_ORM_TYPE_BOOL;
  cols[1].is_nullable = 1;
  cols[1].offset = offsetof(struct DeepHydrateObj, b_nullable);
  cols[2].name = "b_val";
  cols[2].type = C_ORM_TYPE_BOOL;
  cols[2].offset = offsetof(struct DeepHydrateObj, b_val);
  cols[3].name = "i64_null";
  cols[3].type = C_ORM_TYPE_INT64;
  cols[3].is_nullable = 1;
  cols[3].offset = offsetof(struct DeepHydrateObj, i64_nullable);
  cols[4].name = "i64_val";
  cols[4].type = C_ORM_TYPE_INT64;
  cols[4].offset = offsetof(struct DeepHydrateObj, i64_val);
  cols[5].name = "f_null";
  cols[5].type = C_ORM_TYPE_FLOAT;
  cols[5].is_nullable = 1;
  cols[5].offset = offsetof(struct DeepHydrateObj, f_nullable);
  cols[6].name = "f_val";
  cols[6].type = C_ORM_TYPE_FLOAT;
  cols[6].offset = offsetof(struct DeepHydrateObj, f_val);
  cols[7].name = "d_null";
  cols[7].type = C_ORM_TYPE_DOUBLE;
  cols[7].is_nullable = 1;
  cols[7].offset = offsetof(struct DeepHydrateObj, d_nullable);
  cols[8].name = "d_val";
  cols[8].type = C_ORM_TYPE_DOUBLE;
  cols[8].offset = offsetof(struct DeepHydrateObj, d_val);
  cols[9].name = "ts_val";
  cols[9].type = C_ORM_TYPE_TIMESTAMP;
  cols[9].offset = offsetof(struct DeepHydrateObj, ts_val);
  cols[10].name = "sec_val";
  cols[10].type = C_ORM_TYPE_STRING;
  cols[10].is_secure = 1;
  cols[10].offset = offsetof(struct DeepHydrateObj, sec_val);
  cols[11].name = "pt";
  cols[11].type = C_ORM_TYPE_POINT;
  cols[11].offset = offsetof(struct DeepHydrateObj, pt);
  cols[12].name = "poly";
  cols[12].type = C_ORM_TYPE_POLYGON;
  cols[12].offset = offsetof(struct DeepHydrateObj, poly);
  cols[13].name = "blob";
  cols[13].type = C_ORM_TYPE_BLOB;
  cols[13].is_secure = 1;
  cols[13].offset = offsetof(struct DeepHydrateObj, blob);

  dmeta.name = "deep_table";
  dmeta.columns = cols;
  dmeta.num_columns = 14;
  dmeta.struct_size = sizeof(dobj);

  dvt.is_null = test_api_mock_deep_is_null_false;
  dvt.get_int32 = test_api_mock_deep_get_int32;
  dvt.get_int64 = test_api_mock_deep_get_int64;
  dvt.get_double = test_api_mock_deep_get_double;
  dvt.get_blob = test_api_mock_deep_get_blob;
  dvt.get_string = test_api_mock_deep_get_string;
  dvt.bind_int32 = test_api_mock_bind_int32;
  dvt.bind_int64 = test_api_mock_bind_int64;
  dvt.bind_double = test_api_mock_bind_double;
  dvt.bind_string = test_api_mock_bind_string;
  dvt.bind_blob = test_api_mock_bind_blob;
  dvt.bind_null = test_api_mock_bind_null;
  dvt.prepare = test_api_mock_prepare;
  dvt.step = test_api_mock_step;
  dvt.finalize = test_api_mock_finalize;
  dvt.reset = test_api_mock_reset;

  ddb.vtable = &dvt;
  ddb.timezone.offset_minutes = 60;
  ddb.decrypt_hook = test_api_mock_decrypt;
  ddb.encrypt_hook = test_api_mock_encrypt;

  /* 1. Normal successful hydration of all types */
  test_api_g_deep_fail_get = -1;
  test_api_g_deep_fail_oom = -1;
  rc = c_orm_hydrate_row_from(&ddb, (c_orm_query_t *)1, &dmeta, &dobj, 0);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT(dobj.b_nullable != NULL);
  ASSERT_EQ(1, *dobj.b_nullable);
  ASSERT(dobj.i64_nullable != NULL);
  ASSERT(dobj.f_nullable != NULL);
  ASSERT(dobj.d_nullable != NULL);
  ASSERT(dobj.ts_val != NULL);
  ASSERT(dobj.sec_val != NULL);
  ASSERT(dobj.poly.points != NULL);
  free_deep_obj(&dobj);

  /* 2. Getter failures */
  for (i = 0; i < 5; i++) {
    test_api_g_deep_fail_get = i;
    memset(&dobj, 0, sizeof(dobj));
    rc = c_orm_hydrate_row_from(&ddb, (c_orm_query_t *)1, &dmeta, &dobj, 0);
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
    free_deep_obj(&dobj);
  }
  test_api_g_deep_fail_get = -1;

  /* 2b. Invalid timestamp string to reach line 281 */
  test_api_g_deep_ts_str = "invalid_timestamp";
  memset(&dobj, 0, sizeof(dobj));
  rc = c_orm_hydrate_row_from(&ddb, (c_orm_query_t *)1, &dmeta, &dobj, 0);
  ASSERT_EQ(C_ORM_OK, rc);
  free_deep_obj(&dobj);
  test_api_g_deep_ts_str = "2024-01-01 12:00:00";

  /* 3. Decrypt hook failure */
  ddb.decrypt_hook = test_api_mock_failing_decrypt_hook;
  memset(&dobj, 0, sizeof(dobj));
  rc = c_orm_hydrate_row_from(&ddb, (c_orm_query_t *)1, &dmeta, &dobj, 0);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  free_deep_obj(&dobj);
  ddb.decrypt_hook = test_api_mock_decrypt;

  /* 4. OOM failures during hydration */
  c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
  cols[13].is_secure = 0; /* Plain blob for lines 423-428 */
  for (i = 0; i < 9; i++) {
    test_api_g_deep_fail_oom = i;
    test_api_g_deep_alloc_cnt = 0;
    memset(&dobj, 0, sizeof(dobj));
    rc = c_orm_hydrate_row_from(&ddb, (c_orm_query_t *)1, &dmeta, &dobj, 0);
    ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
    free_deep_obj(&dobj);
  }
  cols[13].is_secure = 1;
  c_orm_set_allocators(orig_m, orig_r, orig_f);
  test_api_g_deep_fail_oom = -1;

  /* 5. Prefix column hydration in c_orm_hydrate_row */
  {
    struct PrefixParentObj pobj;
    struct PrefixChildObj cobj;
    c_orm_column_meta_t p_col;
    c_orm_column_meta_t c_cols[4];
    c_orm_relation_meta_t prel;
    c_orm_table_meta_t p_meta;
    c_orm_table_meta_t c_meta;

    memset(&pobj, 0, sizeof(pobj));
    memset(&cobj, 0, sizeof(cobj));
    memset(&p_col, 0, sizeof(p_col));
    memset(c_cols, 0, sizeof(c_cols));
    memset(&prel, 0, sizeof(prel));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(&c_meta, 0, sizeof(c_meta));

    p_col.name = "id";
    p_col.type = C_ORM_TYPE_INT32;
    p_col.is_pk = 1;
    p_meta.name = "parent";
    p_meta.columns = &p_col;
    p_meta.num_columns = 1;
    p_meta.struct_size = sizeof(pobj);

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct PrefixChildObj, id);
    c_cols[1].name = "name";
    c_cols[1].type = C_ORM_TYPE_STRING;
    c_cols[1].offset = offsetof(struct PrefixChildObj, name);
    c_cols[2].name = "blob";
    c_cols[2].type = C_ORM_TYPE_BLOB;
    c_cols[2].offset = offsetof(struct PrefixChildObj, blob);
    c_cols[3].name = "is_flag";
    c_cols[3].type = C_ORM_TYPE_BOOL;
    c_cols[3].offset = offsetof(struct PrefixChildObj, is_flag);

    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 4;
    c_meta.struct_size = sizeof(cobj);

    prel.field_name = "child";
    prel.type = C_ORM_RELATION_ONE_TO_ONE;
    prel.target_meta = &c_meta;
    prel.struct_offset = offsetof(struct PrefixParentObj, child);
    prel.data_offset = offsetof(struct PrefixParentObj, child);
    prel.lazy_ctx_offset = offsetof(struct PrefixParentObj, child_ctx);

    p_meta.relations = &prel;
    p_meta.num_relations = 1;

    dvt.get_column_name = mock_prefix_col_name_err;
    dvt.get_column_count = mock_prefix_col_count_err;
    rc = c_orm_hydrate_row(&ddb, (c_orm_query_t *)1, &p_meta, &pobj);
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);

    dvt.get_column_count = test_api_mock_prefix_col_count_ok;
    dvt.get_column_name = mock_prefix_col_name_err;
    rc = c_orm_hydrate_row(&ddb, (c_orm_query_t *)1, &p_meta, &pobj);
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);

    dvt.get_column_name = mock_prefix_col_name_null;
    rc = c_orm_hydrate_row(&ddb, (c_orm_query_t *)1, &p_meta, &pobj);
    ASSERT_EQ(C_ORM_OK, rc);

    dvt.get_column_name = test_api_mock_prefix_col_name_ok;
    rc = c_orm_hydrate_row(&ddb, (c_orm_query_t *)1, &p_meta, &pobj);
    ASSERT_EQ(C_ORM_OK, rc);
    c_orm_system_free(pobj.child->name);
    c_orm_system_free(pobj.child);
    pobj.child = NULL;
  }

  /* 6. bind_row branches: dirty tracking, encryption errors, and polygon wkb */
  {
    struct DirtyTrackedObj tobj;
    c_orm_column_meta_t tcols[4];
    c_orm_table_meta_t tmeta;
    c_orm_point_t pts[2];

    memset(&tobj, 0, sizeof(tobj));
    memset(tcols, 0, sizeof(tcols));
    memset(&tmeta, 0, sizeof(tmeta));
    memset(pts, 0, sizeof(pts));

    pts[0].x = 1.0;
    pts[0].y = 2.0;
    pts[1].x = 3.0;
    pts[1].y = 4.0;
    tobj.flags = 0; /* Not dirty */
    tobj.id = 10;
    tobj.name = c_mut_s1;
    tobj.sec_blob.data = c_mut_s2;
    tobj.sec_blob.size = 8;
    tobj.poly.points = pts;
    tobj.poly.num_points = 2;

    tcols[0].name = "id";
    tcols[0].type = C_ORM_TYPE_INT32;
    tcols[0].is_pk = 1;
    tcols[0].offset = offsetof(struct DirtyTrackedObj, id);
    tcols[1].name = "name";
    tcols[1].type = C_ORM_TYPE_STRING;
    tcols[1].is_secure = 1;
    tcols[1].offset = offsetof(struct DirtyTrackedObj, name);
    tcols[2].name = "sec_blob";
    tcols[2].type = C_ORM_TYPE_BLOB;
    tcols[2].is_secure = 1;
    tcols[2].offset = offsetof(struct DirtyTrackedObj, sec_blob);
    tcols[3].name = "poly";
    tcols[3].type = C_ORM_TYPE_POLYGON;
    tcols[3].offset = offsetof(struct DirtyTrackedObj, poly);

    tmeta.name = "tracked";
    tmeta.columns = tcols;
    tmeta.num_columns = 4;
    tmeta.struct_size = sizeof(tobj);
    tmeta.query_insert =
        "INSERT INTO tracked (id, name, sec_blob, poly) VALUES (?, ?, ?, ?)";

    /* skip_clean = 1 with flags = 0 exercises line 2022 */
    rc = c_orm_insert(&ddb, &tmeta, &tobj);
    ASSERT_EQ(C_ORM_OK, rc);

    /* Encryption hook failure on string */
    ddb.encrypt_hook = test_api_mock_failing_encrypt_hook;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&ddb, &tmeta, &tobj));
    ddb.encrypt_hook = test_api_mock_encrypt;

    /* Encryption hook failure on blob (turn off secure for string to reach
     * blob) */
    tcols[1].is_secure = 0;
    ddb.encrypt_hook = test_api_mock_failing_encrypt_hook;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&ddb, &tmeta, &tobj));
    ddb.encrypt_hook = test_api_mock_encrypt;
    tcols[1].is_secure = 1;

    /* Polygon WKB OOM */
    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    rc = c_orm_insert(&ddb, &tmeta, &tobj);
    ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;
  }

  PASS();
}

/* ========================================================================= */
/* --- Field Helpers, Introspection, and Validation Coverage --- */
/* ========================================================================= */

/**
 * @brief Model entity containing integer and string helper test attributes.
 */
struct FieldHelperParent {
  int32_t id;        /**< Primary key identifier. */
  int32_t *i32_null; /**< Nullable 32-bit integer pointer. */
  int64_t *i64_null; /**< Nullable 64-bit integer pointer. */
  int64_t i64_val;   /**< 64-bit integer value. */
  char *str_val;     /**< String value pointer. */
};

/**
 * @brief Child model entity containing numeric fields for introspection
 * testing.
 */
struct FieldHelperChild {
  int32_t id;        /**< Primary key identifier. */
  int32_t *i32_null; /**< Nullable 32-bit integer pointer. */
  int64_t *i64_null; /**< Nullable 64-bit integer pointer. */
  int64_t i64_val;   /**< 64-bit integer value. */
  float f_val;       /**< Single precision float value. */
  double d_val;      /**< Double precision float value. */
};

/**
 * @brief Tests model field getter, setter, and introspection helpers.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_field_helpers_and_introspection(void) {
  static char c_mut_s3[] = "str";
  static char c_mut_s4[] = "test";

  struct FieldHelperParent parent;
  struct FieldHelperChild child;
  c_orm_column_meta_t p_cols[5];
  c_orm_column_meta_t c_cols[6];
  c_orm_relation_meta_t rel;
  c_orm_table_meta_t p_meta;
  c_orm_table_meta_t c_meta;
  c_orm_driver_vtable_t dvt;
  c_orm_db_t ddb;
  c_orm_error_t rc;
  int64_t i64_v = 200;
  c_orm_malloc_fn_t orig_m = c_orm_malloc;
  c_orm_realloc_fn_t orig_r = c_orm_realloc;
  c_orm_free_fn_t orig_f = c_orm_free;

  memset(&parent, 0, sizeof(parent));
  memset(&child, 0, sizeof(child));
  memset(p_cols, 0, sizeof(p_cols));
  memset(c_cols, 0, sizeof(c_cols));
  memset(&rel, 0, sizeof(rel));
  memset(&p_meta, 0, sizeof(p_meta));
  memset(&c_meta, 0, sizeof(c_meta));
  memset(&dvt, 0, sizeof(dvt));
  memset(&ddb, 0, sizeof(ddb));

  p_cols[0].name = "id";
  p_cols[0].type = C_ORM_TYPE_INT32;
  p_cols[0].is_pk = 1;
  p_cols[0].offset = offsetof(struct FieldHelperParent, id);
  p_cols[1].name = "i32_null";
  p_cols[1].type = C_ORM_TYPE_INT32;
  p_cols[1].is_nullable = 1;
  p_cols[1].offset = offsetof(struct FieldHelperParent, i32_null);
  p_cols[2].name = "i64_null";
  p_cols[2].type = C_ORM_TYPE_INT64;
  p_cols[2].is_nullable = 1;
  p_cols[2].offset = offsetof(struct FieldHelperParent, i64_null);
  p_cols[3].name = "i64_val";
  p_cols[3].type = C_ORM_TYPE_INT64;
  p_cols[3].offset = offsetof(struct FieldHelperParent, i64_val);
  p_cols[4].name = "str_val";
  p_cols[4].type = C_ORM_TYPE_STRING;
  p_cols[4].offset = offsetof(struct FieldHelperParent, str_val);

  p_meta.name = "fparent";
  p_meta.columns = p_cols;
  p_meta.num_columns = 5;
  p_meta.struct_size = sizeof(parent);
  p_meta.query_insert = "INSERT INTO fparent (id) VALUES (?)";
  p_meta.query_update = "UPDATE fparent SET id=? WHERE id=?";

  c_cols[0].name = "id";
  c_cols[0].type = C_ORM_TYPE_INT32;
  c_cols[0].is_pk = 1;
  c_cols[0].offset = offsetof(struct FieldHelperChild, id);
  c_cols[1].name = "i32_null";
  c_cols[1].type = C_ORM_TYPE_INT32;
  c_cols[1].is_nullable = 1;
  c_cols[1].offset = offsetof(struct FieldHelperChild, i32_null);
  c_cols[2].name = "i64_null";
  c_cols[2].type = C_ORM_TYPE_INT64;
  c_cols[2].is_nullable = 1;
  c_cols[2].offset = offsetof(struct FieldHelperChild, i64_null);
  c_cols[3].name = "i64_val";
  c_cols[3].type = C_ORM_TYPE_INT64;
  c_cols[3].offset = offsetof(struct FieldHelperChild, i64_val);
  c_cols[4].name = "f_val";
  c_cols[4].type = C_ORM_TYPE_FLOAT;
  c_cols[4].offset = offsetof(struct FieldHelperChild, f_val);
  c_cols[5].name = "d_val";
  c_cols[5].type = C_ORM_TYPE_DOUBLE;
  c_cols[5].offset = offsetof(struct FieldHelperChild, d_val);

  c_meta.name = "fchild";
  c_meta.columns = c_cols;
  c_meta.num_columns = 6;
  c_meta.struct_size = sizeof(child);
  c_meta.query_insert = "INSERT INTO fchild (id) VALUES (?)";
  c_meta.query_update = "UPDATE fchild SET id=? WHERE id=?";

  rel.field_name = "fchild_rel";
  rel.type = C_ORM_RELATION_ONE_TO_MANY;
  rel.target_meta = &c_meta;
  rel.local_key = "id";
  rel.foreign_key = "id";

  p_meta.relations = &rel;
  p_meta.num_relations = 1;

  dvt.prepare = test_api_mock_prepare;
  dvt.step = test_api_mock_step;
  dvt.finalize = test_api_mock_finalize;
  dvt.reset = test_api_mock_reset;
  dvt.bind_int32 = test_api_mock_bind_int32;
  dvt.bind_int64 = test_api_mock_bind_int64;
  dvt.bind_double = test_api_mock_bind_double;
  dvt.bind_string = test_api_mock_bind_string;
  dvt.bind_blob = test_api_mock_bind_blob;
  dvt.bind_null = test_api_mock_bind_null;
  dvt.is_null = test_api_mock_deep_is_null_false;
  dvt.get_int32 = test_api_mock_deep_get_int32;
  ddb.vtable = &dvt;

  /* 1. set_null_field via c_orm_detach */
  rel.foreign_key = "i64_val";
  child.i64_val = 999;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  ASSERT_EQ(0, child.i64_val);

  rel.foreign_key = "f_val";
  child.f_val = 99.0f;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  ASSERT_EQ(0, (int)child.f_val);

  rel.foreign_key = "d_val";
  child.d_val = 99.0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  ASSERT_EQ(0, (int)child.d_val);

  rel.foreign_key = "nonexistent";
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_detach(&ddb, &p_meta, &parent, "fchild_rel", &child));

  /* 2. get_int_field via c_orm_attach */
  parent.id = 55;
  rel.foreign_key = "id";

  /* 2a. i32_null is NULL -> NOT_FOUND */
  rel.local_key = "i32_null";
  parent.i32_null = NULL;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));

  /* 2b. i64_null is NULL -> NOT_FOUND (lines 1961-1962) */
  rel.local_key = "i64_null";
  parent.i64_null = NULL;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));

  /* 2c. i64_null is non-NULL -> success (line 1964) */
  parent.i64_null = &i64_v;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));

  /* 2d. i64_val is non-nullable -> success (line 1966-1967) */
  rel.local_key = "i64_val";
  parent.i64_val = 777;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));

  /* 2e. str_val -> TYPE_MISMATCH (line 1972) */
  rel.local_key = "str_val";
  parent.str_val = c_mut_s3;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));

  /* 2f. nonexistent local_key -> NOT_FOUND (line 1974) */
  rel.local_key = "nonexistent";
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));

  /* 3. set_int_field via c_orm_attach */
  rel.local_key = "id";
  parent.id = 42;

  /* 3a. i32_null is NULL -> malloc succeeds (lines 1892-1894) */
  rel.foreign_key = "i32_null";
  child.i32_null = NULL;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  ASSERT(child.i32_null != NULL);
  ASSERT_EQ(42, *child.i32_null);
  c_orm_system_free(child.i32_null);
  child.i32_null = NULL;

  /* 3b. i32_null is NULL -> malloc fails (line 1896) */
  c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
  test_api_g_deep_fail_oom = 0;
  test_api_g_deep_alloc_cnt = 0;
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  c_orm_set_allocators(orig_m, orig_r, orig_f);
  test_api_g_deep_fail_oom = -1;

  /* 3c. i64_null is NULL -> malloc succeeds (lines 1898, 1900-1902) */
  rel.foreign_key = "i64_null";
  child.i64_null = NULL;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  ASSERT(child.i64_null != NULL);
  ASSERT_EQ(42, *child.i64_null);
  c_orm_system_free(child.i64_null);
  child.i64_null = NULL;

  /* 3d. i64_null is NULL -> malloc fails (lines 1911, 1913) */
  c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
  test_api_g_deep_fail_oom = 0;
  test_api_g_deep_alloc_cnt = 0;
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  c_orm_set_allocators(orig_m, orig_r, orig_f);
  test_api_g_deep_fail_oom = -1;

  /* 3e. i64_val non-nullable -> sets val (line 1918) */
  rel.foreign_key = "i64_val";
  child.i64_val = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&ddb, &p_meta, &parent, "fchild_rel", &child));
  ASSERT_EQ(42, child.i64_val);

  /* 4. c_orm_dfs_validate_table & c_orm_validate_relations */
  {
    c_orm_table_meta_t ta, tb, tc, td;
    c_orm_relation_meta_t ra[2], rb[1], rc_rel[1];
    const c_orm_table_meta_t *tables[4];
    struct sql_table_t sql_tbl;
    struct sql_column_t sql_col;
    struct sql_constraint_t sql_c;
    c_orm_relation_meta_t *built_rels = NULL;
    size_t n_built = 0;

    memset(&ta, 0, sizeof(ta));
    memset(&tb, 0, sizeof(tb));
    memset(&tc, 0, sizeof(tc));
    memset(&td, 0, sizeof(td));
    memset(ra, 0, sizeof(ra));
    memset(rb, 0, sizeof(rb));
    memset(rc_rel, 0, sizeof(rc_rel));

    ta.name = "A";
    tb.name = "B";
    tc.name = "C";
    td.name = "D";

    /* Cycle: A -> B -> A */
    ra[0].target_table = "B";
    ta.relations = ra;
    ta.num_relations = 1;
    rb[0].target_table = "A";
    tb.relations = rb;
    tb.num_relations = 1;
    tables[0] = &ta;
    tables[1] = &tb;
    printf("validate_rel ret = %d\n", (int)c_orm_validate_relations(tables, 2));
    ASSERT_EQ(C_ORM_ERROR_RECURSION, c_orm_validate_relations(tables, 2));

    /* Diamond: A -> B, A -> C; B -> D, C -> D */
    ra[0].target_table = "B";
    ra[1].target_table = "C";
    ta.relations = ra;
    ta.num_relations = 2;
    rb[0].target_table = "D";
    tb.relations = rb;
    tb.num_relations = 1;
    rc_rel[0].target_table = "D";
    tc.relations = rc_rel;
    tc.num_relations = 1;
    td.relations = NULL;
    td.num_relations = 0;
    tables[0] = &ta;
    tables[1] = &tb;
    tables[2] = &tc;
    tables[3] = &td;
    ASSERT_EQ(C_ORM_OK, c_orm_validate_relations(tables, 4));

    /* c_orm_validate_relations OOM */
    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_validate_relations(tables, 4));
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;

    /* c_orm_build_relation_meta OOM */
    memset(&sql_tbl, 0, sizeof(sql_tbl));
    memset(&sql_col, 0, sizeof(sql_col));
    memset(&sql_c, 0, sizeof(sql_c));
    sql_c.type = SQL_CONSTRAINT_FOREIGN_KEY;
    sql_col.constraints = &sql_c;
    sql_col.n_constraints = 1;
    sql_tbl.columns = &sql_col;
    sql_tbl.n_columns = 1;

    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_build_relation_meta(&sql_tbl, &built_rels, &n_built));
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;
  }

  /* 6. c_orm_update_partial with INT64 PK */
  {
    struct T64Obj t64;
    c_orm_column_meta_t pk64_cols[2];
    c_orm_table_meta_t pk64_meta;
    const char *fields[1] = {"name"};

    memset(&t64, 0, sizeof(t64));
    memset(pk64_cols, 0, sizeof(pk64_cols));
    memset(&pk64_meta, 0, sizeof(pk64_meta));
    t64.name = c_mut_s4;
    t64.id = 12345;

    pk64_cols[0].name = "name";
    pk64_cols[0].type = C_ORM_TYPE_STRING;
    pk64_cols[0].offset = offsetof(struct T64Obj, name);
    pk64_cols[1].name = "id";
    pk64_cols[1].type = C_ORM_TYPE_INT64;
    pk64_cols[1].is_pk = 1;
    pk64_cols[1].offset = offsetof(struct T64Obj, id);

    pk64_meta.name = "t64";
    pk64_meta.columns = pk64_cols;
    pk64_meta.num_columns = 2;
    pk64_meta.struct_size = sizeof(t64);
    pk64_meta.query_update = "UPDATE t64 SET name=? WHERE id=?";
    pk64_meta.query_insert = "INSERT INTO t64 (name, id) VALUES (?, ?)";

    printf("Before c_orm_update_partial\n");
    test_api_g_step_count = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_update_partial(&test_api_g_db, &pk64_meta, &t64,
                                             fields, 1));
    printf("After c_orm_update_partial\n");

    /* 7. c_orm_save with INT64 PK */
    printf("Before c_orm_save\\n");
    ASSERT_EQ(C_ORM_OK, c_orm_save(&test_api_g_db, &pk64_meta, &t64));
    printf("After c_orm_save\\n");
  }

  /* 8. c_orm_lazy_load_paginated match */
  {
    ASSERT_EQ(C_ORM_OK, c_orm_lazy_load_paginated(&ddb, &p_meta, &parent,
                                                  "fchild_rel", 5, 0));
  }

  /* 9. c_orm_find_one_by_string builder failures */
  {
    c_orm_column_meta_t scol;
    c_orm_table_meta_t smeta;
    int32_t out_obj = 0;
    memset(&scol, 0, sizeof(scol));
    memset(&smeta, 0, sizeof(smeta));
    scol.name = "id";
    scol.type = C_ORM_TYPE_INT32;
    scol.is_pk = 1;
    smeta.name = "stbl";
    smeta.columns = &scol;
    smeta.num_columns = 1;
    smeta.struct_size = sizeof(out_obj);

    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 1;
    test_api_g_deep_alloc_cnt = 0;
    rc = c_orm_find_one_by_string(&ddb, &smeta, "id", "val", &out_obj);
    ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);

    test_api_g_deep_fail_oom = 2;
    test_api_g_deep_alloc_cnt = 0;
    rc = c_orm_find_one_by_string(&ddb, &smeta, "id", "val", &out_obj);
    ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;
  }

  PASS();
}
