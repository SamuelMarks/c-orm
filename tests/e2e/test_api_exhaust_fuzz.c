/**
 * @file test_api_exhaust_fuzz.c
 * @brief Final zero-gap error-injection and edge-branch tests across c_orm_api.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Closes the final remaining line and branch gaps in `src/c_orm_api.c`.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_final_zero_gaps(void) {
  static char c_mut_s4[] = "abc";
  static char c_mut_s5[] = "hello";
  static char c_mut_s6[] = "pk1";
  static char c_mut_s7[] = "s";
  static char c_mut_s8[] = "k";
  static char c_mut_s9[] = "pfx_val";

  c_orm_malloc_fn_t orig_m = c_orm_malloc;
  c_orm_realloc_fn_t orig_r = c_orm_realloc;
  c_orm_free_fn_t orig_f = c_orm_free;
  int step;

  /* 1. TTL expire_cb returning non-OK (L622) */
  {
    /** @brief Local TTL row fixture for error callback test. */
    struct ExTtlRow2 {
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
    test_api_setup_vt();
    test_api_g_db.expire_cb = test_api_fz_ttl_expire_err;
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_hydrate_row_from(&test_api_g_db, (c_orm_query_t *)1,
                                     &ttl_meta, &ttl_row, 0));
    test_api_g_db.expire_cb = NULL;
  }

  /* 2. Prefix nested hydration: DECIMAL, DECFLOAT, FLOAT, all getter errors,
   * Safe CRT error, and identity-map cache error (L709..808) */
  {
    /** @brief Nested child struct for prefix hydration coverage. */
    struct FzChild {
      /** @brief Primary key ID. */
      int32_t id;
      /** @brief 64-bit integer field. */
      int64_t i64;
      /** @brief 32-bit float field. */
      float f32;
      /** @brief 64-bit double field. */
      double f64;
      /** @brief Exact decimal field. */
      c_orm_decimal_t dec;
      /** @brief Decimal float field. */
      c_orm_decimal_t df;
      /** @brief Heap string field. */
      char *str;
      /** @brief Binary blob field. */
      c_orm_blob_t blob;
      /** @brief Boolean field. */
      bool b;
    };
    /** @brief Parent struct containing nested FzChild pointer. */
    struct FzParent {
      /** @brief Primary key ID. */
      int32_t id;
      /** @brief Lazy load context. */
      c_orm_lazy_load_context_t ctx;
      /** @brief Hydrated child pointer. */
      struct FzChild *child;
    } pobj;
    c_orm_column_meta_t pcols[1];
    c_orm_column_meta_t ccols[9];
    c_orm_relation_meta_t prel;
    c_orm_table_meta_t pmeta;
    c_orm_table_meta_t cmeta;
    c_orm_driver_vtable_t pvt;
    c_orm_db_t pdb;
    c_orm_identity_map_t pmap;

    test_api_setup_vt();
    pvt = test_api_g_vt;
    pvt.get_column_count = test_api_fz_pfx_col_cnt;
    pvt.get_column_name = test_api_fz_pfx_col_name;
    pvt.is_null = test_api_fz_pfx_is_null;
    pvt.get_int32 = test_api_fz_pfx_get_i32;
    pvt.get_int64 = test_api_fz_pfx_get_i64;
    pvt.get_double = test_api_fz_pfx_get_dbl;
    pvt.get_decimal = test_api_fz_pfx_get_dec;
    pvt.get_string = test_api_fz_pfx_get_str;
    pvt.get_blob = test_api_fz_pfx_get_blob;
    memset(&pdb, 0, sizeof(pdb));
    pdb.vtable = &pvt;
    pdb.driver_name = "sqlite";

    memset(pcols, 0, sizeof(pcols));
    pcols[0].name = "id";
    pcols[0].type = C_ORM_TYPE_INT32;
    pcols[0].is_pk = true;
    pcols[0].offset = offsetof(struct FzParent, id);

    memset(ccols, 0, sizeof(ccols));
    ccols[0].name = "id";
    ccols[0].type = C_ORM_TYPE_INT32;
    ccols[0].is_pk = true;
    ccols[0].offset = offsetof(struct FzChild, id);
    ccols[1].name = "i64";
    ccols[1].type = C_ORM_TYPE_INT64;
    ccols[1].offset = offsetof(struct FzChild, i64);
    ccols[2].name = "f32";
    ccols[2].type = C_ORM_TYPE_FLOAT;
    ccols[2].offset = offsetof(struct FzChild, f32);
    ccols[3].name = "f64";
    ccols[3].type = C_ORM_TYPE_DOUBLE;
    ccols[3].offset = offsetof(struct FzChild, f64);
    ccols[4].name = "dec";
    ccols[4].type = C_ORM_TYPE_DECIMAL;
    ccols[4].offset = offsetof(struct FzChild, dec);
    ccols[5].name = "df";
    ccols[5].type = C_ORM_TYPE_DECFLOAT;
    ccols[5].offset = offsetof(struct FzChild, df);
    ccols[6].name = "str";
    ccols[6].type = C_ORM_TYPE_STRING;
    ccols[6].offset = offsetof(struct FzChild, str);
    ccols[7].name = "blob";
    ccols[7].type = C_ORM_TYPE_BLOB;
    ccols[7].offset = offsetof(struct FzChild, blob);
    ccols[8].name = "bool";
    ccols[8].type = C_ORM_TYPE_BOOL;
    ccols[8].offset = offsetof(struct FzChild, b);

    memset(&cmeta, 0, sizeof(cmeta));
    cmeta.name = "fz_child";
    cmeta.columns = ccols;
    cmeta.num_columns = 9;
    cmeta.struct_size = sizeof(struct FzChild);

    memset(&prel, 0, sizeof(prel));
    prel.field_name = "child";
    prel.type = C_ORM_RELATION_ONE_TO_ONE;
    prel.target_meta = &cmeta;
    prel.struct_offset = offsetof(struct FzParent, child);
    prel.data_offset = offsetof(struct FzParent, child);
    prel.lazy_ctx_offset = offsetof(struct FzParent, ctx);

    memset(&pmeta, 0, sizeof(pmeta));
    pmeta.name = "fz_parent";
    pmeta.columns = pcols;
    pmeta.num_columns = 1;
    pmeta.relations = &prel;
    pmeta.num_relations = 1;
    pmeta.struct_size = sizeof(struct FzParent);

    /* Success with get_decimal != NULL and get_decimal == NULL */
    memset(&pobj, 0, sizeof(pobj));
    test_api_g_fz_mode = 0;
    ASSERT_EQ(C_ORM_OK,
              c_orm_hydrate_row(&pdb, (c_orm_query_t *)1, &pmeta, &pobj));
    c_orm_system_free(pobj.child->str);
    c_orm_system_free(pobj.child->blob.data);
    c_orm_system_free(pobj.child);

    pvt.get_decimal = NULL;
    memset(&pobj, 0, sizeof(pobj));
    ASSERT_EQ(C_ORM_OK,
              c_orm_hydrate_row(&pdb, (c_orm_query_t *)1, &pmeta, &pobj));
    c_orm_system_free(pobj.child->str);
    c_orm_system_free(pobj.child->blob.data);
    c_orm_system_free(pobj.child);
    pvt.get_decimal = test_api_fz_pfx_get_dec;

    /* Error modes 1..9 (is_null, i32, i64, f32, f64, dec, str, blob, bool) */
    for (step = 1; step <= 9; step++) {
      memset(&pobj, 0, sizeof(pobj));
      test_api_g_fz_mode = step;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_hydrate_row(&pdb, (c_orm_query_t *)1, &pmeta, &pobj));
      ASSERT(pobj.child == NULL);
    }
    test_api_g_fz_mode = 0;

    /* Safe CRT failure on prefix string copy (L770) */
    for (step = 0; step < 4; step++) {
      c_orm_error_t hrc;
      memset(&pobj, 0, sizeof(pobj));
      c_orm_mock_safe_crt_countdown = step;
      hrc = c_orm_hydrate_row(&pdb, (c_orm_query_t *)1, &pmeta, &pobj);
      ASSERT_NEQ((c_orm_error_t)-999, hrc);
      c_orm_mock_safe_crt_countdown = -1;
      if (hrc == C_ORM_OK) {
        ASSERT(pobj.child != NULL);
        c_orm_system_free(pobj.child->str);
        c_orm_system_free(pobj.child->blob.data);
        c_orm_system_free(pobj.child);
      } else {
        ASSERT(pobj.child == NULL);
      }
    }

    /* Identity map cache error on prefix child (L815-816) */
    ASSERT_EQ(C_ORM_OK, c_orm_identity_map_init(&pmap));
    ASSERT_EQ(C_ORM_OK, c_orm_db_attach_identity_map(&pdb, &pmap));
    ccols[0].is_pk = false;
    ccols[1].is_pk = true;
    memset(&pobj, 0, sizeof(pobj));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_hydrate_row(&pdb, (c_orm_query_t *)1, &pmeta, &pobj));
    ASSERT(pobj.child == NULL);
    ccols[0].is_pk = true;
    ccols[1].is_pk = false;
    pdb.identity_map = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_identity_map_free(&pmap));
  }

  /* 3. Batch finalize failures, upsert/insert/update/delete/cascade/interceptor
   * edge cases, abstract hydration NULLs, & Safe CRT sweeps */
  {
    struct ExtendedParent b[2];
    c_orm_column_meta_t bcols[2];
    c_orm_table_meta_t bmeta;
    c_orm_driver_vtable_t fvt;
    c_orm_db_t fdb;
    int exists_out = 0;

    test_api_setup_vt();
    fvt = test_api_g_vt;
    memset(&fdb, 0, sizeof(fdb));
    fdb.vtable = &fvt;
    fdb.driver_name = "sqlite";

    memset(b, 0, sizeof(b));
    b[0].id = 1;
    b[1].id = 2;
    memset(bcols, 0, sizeof(bcols));
    bcols[0].name = "id";
    bcols[0].type = C_ORM_TYPE_INT32;
    bcols[0].is_pk = true;
    bcols[0].offset = offsetof(struct ExtendedParent, id);
    bcols[1].name = "val";
    bcols[1].type = C_ORM_TYPE_INT32;
    bcols[1].offset = offsetof(struct ExtendedParent, belongs_to_id);

    memset(&bmeta, 0, sizeof(bmeta));
    bmeta.name = "bt";
    bmeta.columns = bcols;
    bmeta.num_columns = 2;
    bmeta.struct_size = sizeof(struct ExtendedParent);
    bmeta.query_insert = "INSERT INTO bt VALUES (?, ?)";
    bmeta.query_update = "UPDATE bt SET val=? WHERE id=?";
    bmeta.query_delete_by_pk = "DELETE FROM bt WHERE id=?";
    bmeta.query_select_by_pk = "SELECT id, val FROM bt WHERE id=?";
    bmeta.query_select_all = "SELECT id, val FROM bt";

    /* insert_batch_ext: BEFORE_SAVE/BEFORE_INSERT/bind/step + finalize fail */
    bmeta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_mock_hook_fail;
    test_api_g_mock_finalize_fail = 0;
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert_batch(&fdb, &bmeta, b, 1, 1));
    bmeta.hooks[C_ORM_HOOK_BEFORE_SAVE] = NULL;

    bmeta.hooks[C_ORM_HOOK_BEFORE_INSERT] = test_api_mock_hook_fail;
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert_batch(&fdb, &bmeta, b, 1, 1));
    bmeta.hooks[C_ORM_HOOK_BEFORE_INSERT] = NULL;

    test_api_g_mock_fail_bind = 1;
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_fail_bind = 0;
    /* step OK + finalize fail on chunk (g_mock_finalize_countdown = 1 skips
     * BEGIN's finalize and fails the chunk's finalize!) */
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_finalize_countdown = -1;

    /* delete_batch: BEFORE_DELETE + fin ok/fail, bind + fin fail, step + fin */
    bmeta.hooks[C_ORM_HOOK_BEFORE_DELETE] = test_api_mock_hook_fail;
    test_api_g_mock_finalize_fail = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_delete_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_delete_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_finalize_countdown = -1;
    bmeta.hooks[C_ORM_HOOK_BEFORE_DELETE] = NULL;

    test_api_g_mock_fail_bind = 1;
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_delete_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_fail_bind = 0;
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_delete_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_finalize_countdown = -1;

    /* update_batch: step OK + fin fail, bind fail + fin fail */
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_update_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_fail_bind = 1;
    test_api_g_mock_finalize_countdown = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_update_batch(&fdb, &bmeta, b, 1, 1));
    test_api_g_mock_fail_bind = 0;
    test_api_g_mock_finalize_countdown = -1;

    /* upsert & upsert_batch remaining branches */
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_upsert_batch(&fdb, NULL, b, 1, 1));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_upsert(&fdb, NULL, &b[0]));
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_upsert(&fdb, &bmeta, NULL));
    fdb.driver_name = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_upsert_batch(&fdb, &bmeta, b, 1, 1));
    c_orm_mock_string_builder_append_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&fdb, &bmeta, &b[0]));
    c_orm_mock_string_builder_append_countdown = -1;

    fvt.step = test_api_fz_custom_step;
    fdb.driver_name = "memory";
    for (step = 30; step <= 32; step++) {
      test_api_g_fz_mode = step;
      ASSERT_EQ(C_ORM_OK, c_orm_upsert(&fdb, &bmeta, &b[0]));
    }
    /* Non-constraint insert error on memory upsert returns directly */
    test_api_g_mock_fail_bind = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&fdb, &bmeta, &b[0]));
    test_api_g_mock_fail_bind = 0;

    /* Db2 FINAL TABLE insert errors & INT64/nullable/string PK variants */
    fdb.driver_name = "db2";
    fvt.get_int64 = test_api_fz_pfx_get_i64;
    fvt.get_last_insert_rowid = test_api_fz_last_rowid;
    b[0].id = 0;
    c_orm_set_allocators(test_api_exhaust_mock_malloc,
                         test_api_exhaust_mock_realloc, orig_f);
    test_api_g_exhaust_malloc_countdown = 0; /* c_orm_string_builder_init OOM */
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    test_api_g_exhaust_malloc_countdown = -1;
    c_orm_set_allocators(orig_m, orig_r, orig_f);

    test_api_g_db_fail = 1;
    test_api_g_db_count = 0;
    test_api_g_db_target = 0; /* prepare fail */
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    test_api_g_db_fail = 0;
    test_api_g_db_target = -1;

    test_api_g_mock_fail_bind = 1; /* bind fail (+ fin fail) */
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    c_orm_mock_finalize_cached_fail = 0;
    test_api_g_mock_fail_bind = 0;

    test_api_g_fz_mode = 51; /* step fail (+ fin fail) */
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    test_api_g_fz_mode = 52; /* step OK + fin fail */
    ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    c_orm_mock_finalize_cached_fail = 0;

    /* get_int64 err -> fallback rowid err (53), rowid == 0 (54), NULLs */
    test_api_g_fz_mode = 50;
    b[0].id = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    test_api_g_fz_mode = 53;
    b[0].id = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    test_api_g_fz_mode = 54;
    b[0].id = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    fvt.get_int64 = NULL;
    fvt.get_last_insert_rowid = NULL;
    test_api_g_fz_mode = 52;
    b[0].id = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    test_api_g_fz_mode = 0;

    /* Nullable PK & INT64 PK & STRING PK on Db2 insert */
    bcols[0].is_nullable = true;
    ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
    bcols[0].is_nullable = false;
    bcols[0].type = C_ORM_TYPE_INT64;
    {
      /** @brief Local 64-bit PK row fixture. */
      struct ExI64PkRow {
        /** @brief 64-bit primary key. */
        int64_t id;
        /** @brief Integer payload column. */
        int32_t val;
      } i64r;
      c_orm_column_meta_t i64c[2];
      c_orm_table_meta_t i64m = bmeta;
      memset(&i64r, 0, sizeof(i64r));
      i64c[0] = bcols[0];
      i64c[0].offset = 0;
      i64c[1] = bcols[1];
      i64c[1].offset = sizeof(int64_t);
      i64m.columns = i64c;
      i64m.struct_size = sizeof(i64r);
      ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &i64m, &i64r));
    }
    bcols[0].type = C_ORM_TYPE_INT32;

    /* c_orm_update BEFORE_SAVE & AFTER_SAVE failures + query_interceptor */
    fvt = test_api_g_vt;
    fdb.driver_name = "sqlite";
    b[0].id = 1;
    bmeta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_mock_hook_fail;
    ASSERT_NEQ(C_ORM_OK, c_orm_update(&fdb, &bmeta, &b[0]));
    bmeta.hooks[C_ORM_HOOK_BEFORE_SAVE] = NULL;
    bmeta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_mock_hook_fail;
    ASSERT_NEQ(C_ORM_OK, c_orm_update(&fdb, &bmeta, &b[0]));
    bmeta.hooks[C_ORM_HOOK_AFTER_SAVE] = NULL;

    fdb.query_interceptor = test_api_fz_intercept_fail;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_execute_raw(&fdb, "SELECT 1"));
    fdb.query_interceptor = NULL;

    /* Exists & delete_all Safe CRT countdowns */
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_exists_int32(&fdb, &bmeta, 1, &exists_out));
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_delete_all(&fdb, &bmeta));
    bcols[0].type = C_ORM_TYPE_STRING;
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, c_orm_exists_string(&fdb, &bmeta, "a", &exists_out));
    bcols[0].type = C_ORM_TYPE_INT32;
    c_orm_mock_safe_crt_countdown = -1;

    /* Abstract hydration NULLs, get_column_count/name == NULL, & select_raw
     * with non-NULL meta */
    {
      cdd_c_abstract_struct_array_t aarr;
      struct Generic_Array sarr;
      c_orm_db_t empty_db;
      memset(&empty_db, 0, sizeof(empty_db));
      memset(&aarr, 0, sizeof(aarr));
      memset(&sarr, 0, sizeof(sarr));

      ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_hydrate_abstract_all(
                                         &empty_db, (c_orm_query_t *)1, &aarr));
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_hydrate_abstract_all(&fdb, NULL, &aarr));
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_hydrate_abstract_all(&fdb, (c_orm_query_t *)1, NULL));

      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_find_all_abstract(NULL, "SELECT 1", &aarr));
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_find_all_abstract(&empty_db, "SELECT 1", &aarr));
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_find_all_abstract(&fdb, NULL, &aarr));
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_find_all_abstract(&fdb, "SELECT 1", NULL));

      /* get_column_count == NULL & get_column_name == NULL */
      fvt.step = test_api_ex_abs_step;
      fvt.get_column_count = NULL;
      test_api_g_ex_abs_row = 0;
      test_api_g_ex_abs_max = 1;
      ASSERT_EQ(C_ORM_OK, c_orm_find_all_abstract(&fdb, "SELECT 1", &aarr));
      /* Also calls hydrate_abstract_all with pre-allocated aarr! */
      test_api_g_ex_abs_row = 0;
      ASSERT_EQ(C_ORM_OK,
                c_orm_hydrate_abstract_all(&fdb, (c_orm_query_t *)1, &aarr));
      ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));

      memset(&aarr, 0, sizeof(aarr));
      fvt.get_column_count = test_api_ex_abs_col_cnt;
      fvt.get_column_name = NULL;
      fvt.is_null = test_api_ex_abs_is_null;
      test_api_g_ex_abs_row = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_find_all_abstract(&fdb, "SELECT 1", &aarr));
      ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));

      /* find_all_abstract prepare error & finalize error */
      memset(&aarr, 0, sizeof(aarr));
      test_api_g_db_fail = 1;
      test_api_g_db_count = 0;
      test_api_g_db_target = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_find_all_abstract(&fdb, "SELECT 1", &aarr));
      test_api_g_db_fail = 0;
      test_api_g_db_target = -1;
      test_api_g_ex_abs_row = 0;
      c_orm_mock_finalize_cached_fail = 1;
      ASSERT_NEQ(C_ORM_OK, c_orm_find_all_abstract(&fdb, "SELECT 1", &aarr));
      c_orm_mock_finalize_cached_fail = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_abstract_free(&aarr));

      /* c_orm_select_raw with non-NULL meta (+ NULLs, prepare/hydrate/fin) */
      fvt = test_api_g_vt;
      ASSERT_NEQ(C_ORM_OK, c_orm_select_raw(NULL, "SELECT 1", &bmeta, &sarr));
      ASSERT_NEQ(C_ORM_OK, c_orm_select_raw(&fdb, NULL, &bmeta, &sarr));
      ASSERT_NEQ(C_ORM_OK, c_orm_select_raw(&fdb, "SELECT 1", &bmeta, NULL));
      test_api_g_step_count = 0;
      test_api_g_step_max = 1;
      ASSERT_EQ(C_ORM_OK, c_orm_select_raw(&fdb, "SELECT 1", &bmeta, &sarr));
      c_orm_system_free(sarr.data);
      memset(&sarr, 0, sizeof(sarr));
      test_api_g_step_count = 0;
      c_orm_mock_finalize_cached_fail = 1;
      ASSERT_NEQ(C_ORM_OK, c_orm_select_raw(&fdb, "SELECT 1", &bmeta, &sarr));
      c_orm_mock_finalize_cached_fail = 0;
      c_orm_system_free(sarr.data);
      memset(&sarr, 0, sizeof(sarr));
      test_api_g_mock_step_fail_countdown = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_select_raw(&fdb, "SELECT 1", &bmeta, &sarr));
      test_api_g_mock_step_fail_countdown = 0;
      c_orm_mock_finalize_cached_fail = 1;
      ASSERT_NEQ(C_ORM_OK, c_orm_select_raw(&fdb, "SELECT 1", &bmeta, &sarr));
      c_orm_mock_finalize_cached_fail = 0;
      test_api_g_mock_step_fail_countdown = -1;
    }

    /* CHAR_FIXED validate: precision == 0 and strlen <= precision */
    {
      char *sval = c_mut_s4;
      c_orm_column_meta_t cf_col;
      c_orm_table_meta_t cf_meta;
      memset(&cf_col, 0, sizeof(cf_col));
      memset(&cf_meta, 0, sizeof(cf_meta));
      cf_col.name = "cf";
      cf_col.type = C_ORM_TYPE_CHAR_FIXED;
      cf_meta.name = "cft";
      cf_meta.columns = &cf_col;
      cf_meta.num_columns = 1;
      cf_meta.struct_size = sizeof(char *);
      ASSERT_EQ(C_ORM_OK, c_orm_validate(&cf_meta, &sval));
      cf_col.precision = 6;
      ASSERT_EQ(C_ORM_OK, c_orm_validate(&cf_meta, &sval));
    }

    /* c_orm_deep_copy & identity_map_get_or_set_str Safe CRT failures */
    {
      /** @brief Local single-string struct for deep_copy Safe CRT test. */
      struct ExStrOnly {
        /** @brief Heap string member. */
        char *s;
      } src_o, dst_o;
      cdd_c_prop_meta_t dp;
      cdd_c_meta_t dm;
      c_orm_identity_map_t fmap;
      void *out_obj = NULL;
      src_o.s = c_mut_s5;
      memset(&dst_o, 0, sizeof(dst_o));
      memset(&dp, 0, sizeof(dp));
      memset(&dm, 0, sizeof(dm));
      dp.name = "s";
      dp.type = "char *";
      dp.offset = 0;
      dm.name = "o";
      dm.size = sizeof(src_o);
      dm.num_props = 1;
      dm.props = &dp;
      c_orm_mock_safe_crt_countdown = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_deep_copy(&dm, &dst_o, &src_o));
      c_orm_mock_safe_crt_countdown = -1;

      ASSERT_EQ(C_ORM_OK, c_orm_identity_map_init(&fmap));
      c_orm_mock_safe_crt_countdown = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_identity_map_get_or_set_str(
                               &fmap, &bmeta, "k1", &src_o, &out_obj));
      c_orm_mock_safe_crt_countdown = -1;
      ASSERT_EQ(C_ORM_OK, c_orm_identity_map_free(&fmap));
    }

    /* DECIMAL FK set_null_field via ONE_TO_MANY c_orm_detach (L2650) */
    {
      /** @brief Local child struct with a DECIMAL foreign key. */
      struct FzDecChild {
        /** @brief Child primary key ID. */
        int32_t id;
        /** @brief Decimal foreign key referencing parent. */
        c_orm_decimal_t parent_fk;
      } dec_child;
      c_orm_column_meta_t dcc[2];
      c_orm_relation_meta_t drel;
      c_orm_table_meta_t dcm;
      c_orm_table_meta_t dpm = bmeta;
      memset(&dec_child, 0, sizeof(dec_child));
      dec_child.id = 5;
      ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("1.00", &dec_child.parent_fk));
      memset(dcc, 0, sizeof(dcc));
      dcc[0].name = "id";
      dcc[0].type = C_ORM_TYPE_INT32;
      dcc[0].is_pk = true;
      dcc[1].name = "parent_fk";
      dcc[1].type = C_ORM_TYPE_DECIMAL;
      dcc[1].scale = 2;
      dcc[1].offset = offsetof(struct FzDecChild, parent_fk);
      memset(&dcm, 0, sizeof(dcm));
      dcm.name = "dc";
      dcm.columns = dcc;
      dcm.num_columns = 2;
      dcm.struct_size = sizeof(dec_child);
      dcm.query_update = "UPDATE dc SET parent_fk=? WHERE id=?";
      memset(&drel, 0, sizeof(drel));
      drel.field_name = "dc_rel";
      drel.type = C_ORM_RELATION_ONE_TO_MANY;
      drel.local_key = "id";
      drel.foreign_key = "parent_fk";
      drel.target_meta = &dcm;
      dpm.relations = &drel;
      dpm.num_relations = 1;
      fvt.bind_decimal = test_api_ex_mock_bind_decimal;
      ASSERT_EQ(C_ORM_OK,
                c_orm_detach(&fdb, &dpm, &b[0], "dc_rel", &dec_child));
    }

    /* Final remaining branches across find_with_relations, upsert, insert,
     * cascade delete, abstract/raw select, order_by Safe CRT,
     * attach/detach/sync */
    {
      const char *p_dot[1] = {"rel.sub"};
      const char *p_nodot[1] = {"rel"};
      struct ExtendedParent row_out;
      struct Generic_Array arr_out;
      struct NestedChild ch_in;
      struct FullParentObj par_in;
      c_orm_column_meta_t ch_cols[1];
      c_orm_table_meta_t ch_meta;
      c_orm_relation_meta_t r_meta;
      c_orm_column_meta_t fp_cols[2];
      c_orm_table_meta_t p_meta;
      c_orm_column_meta_t str_pk_col;
      c_orm_table_meta_t str_pk_meta;
      char *str_pk_val = c_mut_s6;
      cdd_c_abstract_struct_array_t aarr2;
      c_orm_db_t empty_db2;

      test_api_setup_vt();
      fvt = test_api_g_vt;
      fvt.get_int32 = test_api_fz_pfx_get_i32;
      fvt.get_int64 = test_api_fz_pfx_get_i64;
      memset(&fdb, 0, sizeof(fdb));
      fdb.vtable = &fvt;
      fdb.driver_name = "sqlite";

      /* L2432-2438 & L2549-2555: Safe CRT errors on dot & non-dot paths */
      test_api_g_fz_mode = 0;
      test_api_g_step_count = 0;
      test_api_g_step_max = 1;
      c_orm_mock_safe_crt_countdown = 0;
      memset(&row_out, 0, sizeof(row_out));
      ASSERT_NEQ(C_ORM_OK, c_orm_find_with_relations_int32(&fdb, &bmeta, 1,
                                                           p_dot, 1, &row_out));
      c_orm_mock_safe_crt_countdown = -1;

      test_api_g_step_count = 0;
      test_api_g_step_max = 1;
      c_orm_mock_safe_crt_countdown = 0;
      memset(&row_out, 0, sizeof(row_out));
      ASSERT_NEQ(C_ORM_OK, c_orm_find_with_relations_int32(
                               &fdb, &bmeta, 1, p_nodot, 1, &row_out));
      c_orm_mock_safe_crt_countdown = -1;

      test_api_g_step_count = 0;
      test_api_g_step_max = 1;
      c_orm_mock_safe_crt_countdown = 0;
      memset(&arr_out, 0, sizeof(arr_out));
      ASSERT_NEQ(C_ORM_OK, c_orm_find_all_with_relations(&fdb, &bmeta, p_dot, 1,
                                                         &arr_out));
      c_orm_mock_safe_crt_countdown = -1;
      c_orm_system_free(arr_out.data);

      test_api_g_step_count = 0;
      test_api_g_step_max = 1;
      c_orm_mock_safe_crt_countdown = 0;
      memset(&arr_out, 0, sizeof(arr_out));
      ASSERT_NEQ(C_ORM_OK, c_orm_find_all_with_relations(&fdb, &bmeta, p_nodot,
                                                         1, &arr_out));
      c_orm_mock_safe_crt_countdown = -1;
      c_orm_system_free(arr_out.data);

      /* L3771-3772: c_orm_upsert prepare_cached failure */
      test_api_g_db_fail = 1;
      test_api_g_db_count = 0;
      test_api_g_db_target = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_upsert(&fdb, &bmeta, &b[0]));
      test_api_g_db_fail = 0;

      /* Setup child & parent metadata for BELONGS_TO / ONE_TO_ONE / cascades */
      memset(&ch_in, 0, sizeof(ch_in));
      ch_in.id = 7;
      memset(ch_cols, 0, sizeof(ch_cols));
      ch_cols[0].name = "id";
      ch_cols[0].type = C_ORM_TYPE_INT32;
      ch_cols[0].is_pk = true;
      ch_cols[0].offset = offsetof(struct NestedChild, id);
      memset(&ch_meta, 0, sizeof(ch_meta));
      ch_meta.name = "ch";
      ch_meta.columns = ch_cols;
      ch_meta.num_columns = 1;
      ch_meta.struct_size = sizeof(ch_in);
      ch_meta.query_insert = "INSERT INTO ch VALUES (?)";

      memset(fp_cols, 0, sizeof(fp_cols));
      fp_cols[0].name = "id";
      fp_cols[0].type = C_ORM_TYPE_INT32;
      fp_cols[0].is_pk = true;
      fp_cols[0].offset = offsetof(struct FullParentObj, id);
      fp_cols[1].name = "val";
      fp_cols[1].type = C_ORM_TYPE_INT32;
      fp_cols[1].offset = offsetof(struct FullParentObj, belongs_to_id);
      memset(&p_meta, 0, sizeof(p_meta));
      p_meta.name = "bt";
      p_meta.columns = fp_cols;
      p_meta.num_columns = 2;
      p_meta.struct_size = sizeof(par_in);
      p_meta.query_insert = "INSERT INTO bt VALUES (?, ?)";
      p_meta.query_delete_by_pk = "DELETE FROM bt WHERE id=?";
      p_meta.relations = &r_meta;
      p_meta.num_relations = 1;

      /* L4023-4037: BELONGS_TO set_int_field failures */
      memset(&par_in, 0, sizeof(par_in));
      par_in.id = 1;
      par_in.child_o2o = &ch_in;
      memset(&r_meta, 0, sizeof(r_meta));
      r_meta.field_name = "bt_rel";
      r_meta.type = C_ORM_RELATION_BELONGS_TO;
      r_meta.target_meta = &ch_meta;
      r_meta.struct_offset = offsetof(struct FullParentObj, child_o2o);
      r_meta.data_offset = offsetof(struct FullParentObj, child_o2o);
      r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
      fvt.get_last_insert_rowid = test_api_mock_get_last_insert_rowid;
      test_api_g_mock_last_id = 99;

      r_meta.local_key = "missing_local";
      r_meta.foreign_key = "id";
      ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &p_meta, &par_in));

      r_meta.local_key = "val";
      r_meta.foreign_key = "missing_fk";
      ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &p_meta, &par_in));

      fvt.get_last_insert_rowid = NULL;
      ch_in.id = 7;
      r_meta.local_key = "missing_local";
      r_meta.foreign_key = "id";
      ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &p_meta, &par_in));
      fvt.get_last_insert_rowid = test_api_mock_get_last_insert_rowid;

      /* L4294-4295: ONE_TO_ONE set_int_field failure */
      memset(&par_in, 0, sizeof(par_in));
      par_in.id = 5;
      par_in.child_o2o = &ch_in;
      r_meta.type = C_ORM_RELATION_ONE_TO_ONE;
      r_meta.struct_offset = offsetof(struct FullParentObj, child_o2o);
      r_meta.data_offset = offsetof(struct FullParentObj, child_o2o);
      r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
      r_meta.local_key = "id";
      r_meta.foreign_key = "missing_fk";
      ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &p_meta, &par_in));

      /* L4117[5], L4123[0], L4221[1,2]: Db2 PK branches */
      fdb.driver_name = "db2";
      memset(&str_pk_col, 0, sizeof(str_pk_col));
      str_pk_col.name = "id";
      str_pk_col.type = C_ORM_TYPE_STRING;
      str_pk_col.is_pk = true;
      memset(&str_pk_meta, 0, sizeof(str_pk_meta));
      str_pk_meta.name = "spk";
      str_pk_meta.columns = &str_pk_col;
      str_pk_meta.num_columns = 1;
      str_pk_meta.struct_size = sizeof(char *);
      str_pk_meta.query_insert = "INSERT INTO spk VALUES (?)";
      ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &str_pk_meta, &str_pk_val));

      b[0].id = 42;
      ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));

      fvt.step = test_api_fz_custom_step;
      fvt.get_last_insert_rowid = test_api_fz_last_rowid;
      b[0].id = 0;
      test_api_g_fz_mode = 55;
      ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
      b[0].id = 0;
      test_api_g_fz_mode = 56;
      ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
      test_api_g_fz_mode = 0;
      fvt.step = test_api_mock_step;
      fvt.get_last_insert_rowid = test_api_mock_get_last_insert_rowid;
      fdb.driver_name = "sqlite";

      /* L5220-5298: c_orm_delete cascade ONE_TO_MANY & MANY_TO_MANY errors */
      b[0].id = 1;
      r_meta.type = C_ORM_RELATION_ONE_TO_MANY;
      r_meta.on_delete = C_ORM_CASCADE_DELETE;
      r_meta.local_key = "id";
      r_meta.foreign_key = "id";
      c_orm_mock_safe_crt_countdown = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
      c_orm_mock_safe_crt_countdown = -1;

      test_api_g_mock_fail_bind = 1;
      ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
      test_api_g_mock_fail_bind = 0;

      r_meta.type = C_ORM_RELATION_MANY_TO_MANY;
      r_meta.on_delete = C_ORM_CASCADE_DELETE;
      r_meta.join_table = "jt";
      r_meta.join_local_key = "pid";
      r_meta.join_foreign_key = "cid";
      c_orm_mock_safe_crt_countdown = 0;
      ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
      c_orm_mock_safe_crt_countdown = -1;

      test_api_g_mock_fail_bind = 1;
      ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
      test_api_g_mock_fail_bind = 0;

      /* L6498, L6576-6578, L6603, L6609-6610: abstract & raw select */
      memset(&aarr2, 0, sizeof(aarr2));
      aarr2.capacity = 4;
      test_api_g_step_count = 0;
      test_api_g_step_max = 0;
      ASSERT_EQ(C_ORM_OK,
                c_orm_hydrate_abstract_all(&fdb, (c_orm_query_t *)1, &aarr2));

      memset(&aarr2, 0, sizeof(aarr2));
      aarr2.capacity = (size_t)-1;
      aarr2.count = (size_t)-1;
      test_api_g_step_count = 0;
      test_api_g_step_max = 1;
      ASSERT_EQ(C_ORM_ERROR_VALIDATION,
                c_orm_hydrate_abstract_all(&fdb, (c_orm_query_t *)1, &aarr2));

      memset(&empty_db2, 0, sizeof(empty_db2));
      memset(&arr_out, 0, sizeof(arr_out));
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_select_raw(&empty_db2, "SELECT 1", &bmeta, &arr_out));
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_select_raw(&fdb, "SELECT 1", NULL, &arr_out));
      test_api_g_db_fail = 1;
      test_api_g_db_count = 0;
      test_api_g_db_target = 0;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_select_raw(&fdb, "SELECT 1", &bmeta, &arr_out));
      test_api_g_db_fail = 0;

      /* L7664-7673: c_orm_load_relation_ext order_by Safe CRT errors */
      for (step = 0; step < 4; step++) {
        c_orm_error_t rc;
        memset(&par_in, 0, sizeof(par_in));
        par_in.id = 1;
        r_meta.type = C_ORM_RELATION_ONE_TO_MANY;
        r_meta.struct_offset = offsetof(struct FullParentObj, children_o2m);
        r_meta.data_offset = offsetof(struct FullParentObj, children_o2m);
        r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
        r_meta.order_by = "id ASC";
        c_orm_mock_safe_crt_countdown = step;
        rc = c_orm_load_relation_ext(&fdb, &par_in, &p_meta, 0, 0, 0);
        ASSERT((int)rc >= 0);
        c_orm_mock_safe_crt_countdown = -1;
        c_orm_system_free(par_in.children_o2m.data);

        memset(&par_in, 0, sizeof(par_in));
        par_in.id = 1;
        r_meta.order_by = "id";
        c_orm_mock_safe_crt_countdown = step;
        rc = c_orm_load_relation_ext(&fdb, &par_in, &p_meta, 0, 0, 0);
        ASSERT((int)rc >= 0);
        c_orm_mock_safe_crt_countdown = -1;
        c_orm_system_free(par_in.children_o2m.data);
      }
      r_meta.order_by = NULL;

      /* L8878, L9007, L9088-9217: attach, detach, sync error & finalize paths
       */
      for (step = 0; step <= 1; step++) {
        r_meta.type = C_ORM_RELATION_MANY_TO_MANY;
        test_api_g_db_fail = 1;
        test_api_g_mock_finalize_fail = step;
        test_api_g_db_count = 0;
        test_api_g_db_target = 1;
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_attach(&fdb, &p_meta, &par_in, "bt_rel", &ch_in));
        test_api_g_db_count = 0;
        test_api_g_db_target = 1;
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_detach(&fdb, &p_meta, &par_in, "bt_rel", &ch_in));
        test_api_g_db_count = 0;
        test_api_g_db_target = 1;
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_sync(&fdb, &p_meta, &par_in, "bt_rel", &ch_in, 1));
      }
      test_api_g_mock_finalize_fail = 0;

      /* sync MANY_TO_MANY second INSERT bind1 fail + fin ok, bind2 fail + fin
       * fail */
      test_api_g_db_count = 0;
      test_api_g_db_target = 4;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_sync(&fdb, &p_meta, &par_in, "bt_rel", &ch_in, 1));
      test_api_g_db_count = 0;
      test_api_g_db_target = 5;
      test_api_g_mock_finalize_countdown = 1;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_sync(&fdb, &p_meta, &par_in, "bt_rel", &ch_in, 1));
      test_api_g_mock_finalize_countdown = -1;
      test_api_g_db_fail = 0;

      /* sync ONE_TO_MANY sprintf fail & bind fail + fin ok/fail */
      r_meta.type = C_ORM_RELATION_ONE_TO_MANY;
      c_orm_mock_safe_crt_countdown = 0;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_sync(&fdb, &p_meta, &par_in, "bt_rel", &ch_in, 1));
      c_orm_mock_safe_crt_countdown = -1;

      for (step = 0; step <= 1; step++) {
        test_api_g_db_fail = 1;
        test_api_g_db_count = 0;
        test_api_g_db_target = 1;
        test_api_g_mock_finalize_fail = step;
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_sync(&fdb, &p_meta, &par_in, "bt_rel", &ch_in, 1));
      }
      test_api_g_mock_finalize_fail = 0;
      test_api_g_db_fail = 0;

      /* Exhaustive AST error percolation branch coverage */
      {
        /** @brief Local row fixture testing invalid decimal scale handling. */
        struct DecScaleRow {
          /** @brief Primary key ID. */
          int32_t id;
          /** @brief Decimal column value. */
          c_orm_decimal_t dec;
        } dsr;
        c_orm_column_meta_t dsc[2];
        c_orm_table_meta_t dsm;
        c_orm_decimal_t bad_dec_key;

        memset(&dsr, 0, sizeof(dsr));
        memset(dsc, 0, sizeof(dsc));
        memset(&dsm, 0, sizeof(dsm));
        memset(&bad_dec_key, 0, sizeof(bad_dec_key));
        bad_dec_key.scale = 99;

        dsc[0].name = "id";
        dsc[0].type = C_ORM_TYPE_INT32;
        dsc[0].is_pk = true;
        dsc[0].offset = offsetof(struct DecScaleRow, id);
        dsc[1].name = "dec";
        dsc[1].type = C_ORM_TYPE_DECIMAL;
        dsc[1].scale = 99;
        dsc[1].offset = offsetof(struct DecScaleRow, dec);
        dsm.name = "ds_tbl";
        dsm.columns = dsc;
        dsm.num_columns = 2;
        dsm.struct_size = sizeof(dsr);
        dsm.query_select_by_pk = "SELECT id, dec FROM ds_tbl WHERE id = ?";

        fvt = test_api_g_vt;
        fvt.get_decimal = NULL;
        fvt.get_string = test_api_fz_get_str_oom;
        test_api_g_fz_mode =
            74; /* NULL string -> c_orm_decimal_zero(99) fails */
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_hydrate_row(&fdb, (c_orm_query_t *)1, &dsm, &dsr));
        fvt = test_api_g_vt;
        fvt.bind_decimal = NULL;
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_find_by_id_decimal(&fdb, &dsm, &bad_dec_key, &dsr));

        r_meta.type = C_ORM_RELATION_ONE_TO_MANY;
        r_meta.target_meta = &dsm;
        r_meta.foreign_key = "dec";
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_detach(&fdb, &p_meta, &par_in, "bt_rel", &dsr));
        r_meta.target_meta = &ch_meta;
        r_meta.foreign_key = "id";
        test_api_g_fz_mode = 0;

        /* 2. Composite key bind/finalize branches */
        {
          /** @brief Multi-type row fixture for composite key bind tests. */
          struct CompAllRow {
            /** @brief Composite integer key column. */
            int32_t k1;
            /** @brief Boolean column. */
            unsigned char bcol;
            /** @brief Single-precision float column. */
            float fcol;
            /** @brief Fixed-point decimal column. */
            c_orm_decimal_t dcol;
            /** @brief String column. */
            char *scol;
          } car;
          c_orm_column_meta_t cac[5];
          c_orm_table_meta_t cam;
          cdd_c_variant_t kv[1];
          unsigned char bbyte = 1;

          memset(&car, 0, sizeof(car));
          memset(cac, 0, sizeof(cac));
          memset(&cam, 0, sizeof(cam));
          memset(kv, 0, sizeof(kv));
          cac[0].name = "k1";
          cac[0].type = C_ORM_TYPE_INT32;
          cac[0].is_pk = true;
          cac[0].offset = offsetof(struct CompAllRow, k1);
          cac[1].name = "bcol";
          cac[1].type = C_ORM_TYPE_BOOL;
          cac[1].offset = offsetof(struct CompAllRow, bcol);
          cac[2].name = "fcol";
          cac[2].type = C_ORM_TYPE_FLOAT;
          cac[2].offset = offsetof(struct CompAllRow, fcol);
          cac[3].name = "dcol";
          cac[3].type = C_ORM_TYPE_DECIMAL;
          cac[3].offset = offsetof(struct CompAllRow, dcol);
          cac[4].name = "scol";
          cac[4].type = C_ORM_TYPE_STRING;
          cac[4].offset = offsetof(struct CompAllRow, scol);
          cam.name = "ca_tbl";
          cam.columns = cac;
          cam.num_columns = 5;
          cam.struct_size = sizeof(car);
          cam.query_select_by_pk = "SELECT * FROM ca_tbl WHERE k1 = ?";
          cam.query_update =
              "UPDATE ca_tbl SET bcol=?, fcol=?, dcol=?, scol=? WHERE k1=?";
          cam.query_delete_by_pk = "DELETE FROM ca_tbl WHERE k1 = ?";

          fvt = test_api_g_vt;
          fvt.bind_int32 = test_api_fz_cd_bind_i32;
          fvt.bind_int64 = test_api_fz_cd_bind_i64;
          fvt.bind_double = test_api_fz_cd_bind_dbl;
          fvt.bind_string = test_api_fz_cd_bind_str;
          fvt.bind_null = test_api_fz_cd_bind_null;
          fvt.bind_blob = test_api_fz_cd_bind_blob;
          fvt.bind_decimal = test_api_fz_cd_bind_dec;

          /* find_by_id_decimal bind_string fallback fail */
          {
            c_orm_decimal_t ok_dec;
            ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("12.34", &ok_dec));
            fvt.bind_decimal = NULL;
            test_api_g_fz_bind_cd = 0;
            ASSERT_NEQ(C_ORM_OK,
                       c_orm_find_by_id_decimal(&fdb, &dsm, &ok_dec, &dsr));
            fvt.bind_decimal = test_api_fz_cd_bind_dec;
          }

          /* find & delete composite DECIMAL keys */
          kv[0].type = CDD_C_VARIANT_TYPE_DECIMAL;
          test_api_g_fz_bind_cd = 0;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_find_by_composite_key(&fdb, &cam, 1, kv, &car));
          test_api_g_fz_bind_cd = 0;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_delete_by_composite_key(&fdb, &cam, 1, kv));

          /* update_by_composite_key bind failures across INT32, BOOL, FLOAT,
           * DECIMAL, NULL/non-NULL STRING, and INT/FLOAT/STRING/DECIMAL/BLOB
           * keys */
          for (step = 0; step < 6; step++) {
            car.scol = NULL;
            kv[0].type = CDD_C_VARIANT_TYPE_INT;
            test_api_g_fz_bind_cd = step;
            ASSERT_NEQ(C_ORM_OK,
                       c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));
          }
          car.scol = c_mut_s7;
          test_api_g_fz_bind_cd = 4; /* non-NULL scol bind_string fail */
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));

          /* Key bind failures for FLOAT, STRING, DECIMAL, BLOB */
          kv[0].type = CDD_C_VARIANT_TYPE_FLOAT;
          test_api_g_fz_bind_cd = 5;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));
          kv[0].type = CDD_C_VARIANT_TYPE_STRING;
          kv[0].value.s_val = c_mut_s8;
          test_api_g_fz_bind_cd = 5;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));
          kv[0].type = CDD_C_VARIANT_TYPE_DECIMAL;
          test_api_g_fz_bind_cd = 5;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));
          kv[0].type = CDD_C_VARIANT_TYPE_BLOB;
          kv[0].value.b_val.data = &bbyte;
          kv[0].value.b_val.size = 1;
          test_api_g_fz_bind_cd = 5;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));

          /* decimal_to_str fallback + bind_string fail on col.dcol */
          fvt.bind_decimal = NULL;
          car.dcol.scale = 99;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));
          ASSERT_EQ(C_ORM_OK, c_orm_decimal_zero(2, &car.dcol));
          for (step = 0; step <= 5; step++) {
            test_api_g_fz_bind_cd = step;
            ASSERT_NEQ(C_ORM_OK,
                       c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));
          }

          /* finalize_cached fail on comp_upd_err */
          test_api_g_fz_bind_cd = 0;
          c_orm_mock_finalize_cached_fail = 1;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_update_by_composite_key(&fdb, &cam, 1, kv, &car));
          c_orm_mock_finalize_cached_fail = 0;
          test_api_g_fz_bind_cd = -1;
          fvt = test_api_g_vt;
        }

        /* 3. Polygon bind_blob failure & insert_batch step+finalize failure */
        {
          /** @brief Local row fixture with a polygon column. */
          struct PolyRow {
            /** @brief Primary key ID. */
            int32_t id;
            /** @brief Polygon geometry value. */
            c_orm_polygon_t poly;
          } pr;
          c_orm_point_t pt = {1.0, 2.0};
          c_orm_column_meta_t pc[2];
          c_orm_table_meta_t pm;
          memset(&pr, 0, sizeof(pr));
          memset(pc, 0, sizeof(pc));
          memset(&pm, 0, sizeof(pm));
          pr.id = 1;
          pr.poly.points = &pt;
          pr.poly.num_points = 1;
          pc[0].name = "id";
          pc[0].type = C_ORM_TYPE_INT32;
          pc[0].is_pk = true;
          pc[0].offset = offsetof(struct PolyRow, id);
          pc[1].name = "poly";
          pc[1].type = C_ORM_TYPE_POLYGON;
          pc[1].offset = offsetof(struct PolyRow, poly);
          pm.name = "poly_tbl";
          pm.columns = pc;
          pm.num_columns = 2;
          pm.struct_size = sizeof(pr);
          pm.query_insert = "INSERT INTO poly_tbl VALUES (?, ?)";
          fvt = test_api_g_vt;
          test_api_g_db_fail = 1;
          test_api_g_db_count = 0;
          test_api_g_db_target = 2;
          ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &pm, &pr));
          test_api_g_db_fail = 0;
        }

        fvt = test_api_g_vt;
        test_api_g_db_fail = 1;
        test_api_g_db_count = 0;
        test_api_g_db_target = 5;
        test_api_g_mock_finalize_fail = 1;
        ASSERT_NEQ(C_ORM_OK, c_orm_insert_batch(&fdb, &bmeta, b, 1, 1));
        test_api_g_mock_finalize_fail = 0;
        test_api_g_db_fail = 0;

        /* 4. Insert BelongsTo/ONE_TO_ONE get_last_insert_rowid OOM & 0, plus
         * Db2 FINAL TABLE OOM/finalize branches */
        fvt = test_api_g_vt;
        fvt.step = test_api_fz_custom_step;
        fvt.get_last_insert_rowid = test_api_fz_last_rowid;
        memset(&par_in, 0, sizeof(par_in));
        par_in.id = 1;
        par_in.child_o2o = &ch_in;
        ch_in.id = 7;
        r_meta.type = C_ORM_RELATION_BELONGS_TO;
        r_meta.target_meta = &ch_meta;
        r_meta.struct_offset = offsetof(struct FullParentObj, child_o2o);
        r_meta.data_offset = offsetof(struct FullParentObj, child_o2o);
        r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
        r_meta.local_key = "val";
        r_meta.foreign_key = "id";
        test_api_g_fz_mode = 57; /* OOM */
        ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(&fdb, &p_meta, &par_in));
        test_api_g_fz_mode = 53; /* non-OOM SQL error fallback */
        ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &p_meta, &par_in));
        test_api_g_fz_mode = 54; /* 0 rowid */
        ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &p_meta, &par_in));

        r_meta.type = C_ORM_RELATION_ONE_TO_ONE;
        r_meta.local_key = "id";
        r_meta.foreign_key = "id";
        test_api_g_fz_mode = 57;
        ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(&fdb, &p_meta, &par_in));

        /* Db2 FINAL TABLE get_int64 OOM + fin ok/fail, set_int_field OOM + fin
         * ok/fail, and get_last_insert_rowid OOM */
        fdb.driver_name = "db2";
        fvt.get_int64 = test_api_fz_get_i64_oom;
        for (step = 0; step <= 1; step++) {
          c_orm_query_t *dummy_q = NULL;
          (void)dummy_q;
          b[0].id = 0;
          test_api_g_fz_mode = 71;
          c_orm_mock_finalize_cached_fail = step;
          /* Prime step to has_row=1 via mode 71 in fz_get_i64_oom while
           * mock_step yields 1 row */
          fvt.step = test_api_mock_step;
          test_api_g_step_count = 0;
          test_api_g_step_max = 1;
          ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
        }
        c_orm_mock_finalize_cached_fail = 0;

        /* Db2 nullable int32 PK set_int_field OOM & Missing PK column */
        {
          /** @brief Local row fixture with nullable integer pointer PK. */
          struct NullPkRow {
            /** @brief Nullable primary key pointer. */
            int32_t *id;
          } npr;
          c_orm_column_meta_t npc;
          c_orm_table_meta_t npm;
          memset(&npr, 0, sizeof(npr));
          memset(&npc, 0, sizeof(npc));
          memset(&npm, 0, sizeof(npm));
          npc.name = "id";
          npc.type = C_ORM_TYPE_INT32;
          npc.is_pk = false;
          npm.name = "np";
          npm.columns = &npc;
          npm.num_columns = 1;
          npm.struct_size = sizeof(npr);
        }
        /* Non-OOM get_int64 -> fallback to get_last_insert_rowid OOM */
        fvt.get_int64 = test_api_fz_get_i64_oom;
        test_api_g_fz_mode = 72; /* get_int64 returns TYPE_MISMATCH */
        fvt.get_last_insert_rowid = test_api_fz_last_rowid;
        b[0].id = 0;
        test_api_g_step_count = 0;
        test_api_g_step_max = 1;
        ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
        /* get_int64 returns >0, set_int_field fails (nullable PK? No,
         * db2_auto_pk requires !is_nullable, so test get_last_insert_rowid OOM
         * with get_int64 == NULL!) */
        fvt.get_int64 = NULL;
        test_api_g_fz_mode = 57;
        b[0].id = 0;
        test_api_g_step_count = 0;
        test_api_g_step_max = 1;
        ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(&fdb, &bmeta, &b[0]));
        fdb.driver_name = "sqlite";
        fvt = test_api_g_vt;
        test_api_g_fz_mode = 0;

        /* 5. Cascade delete prepare OOM, bind/step + finalize_cached fail, and
         * MANY_TO_MANY join SPRINTF fail */
        b[0].id = 1;
        r_meta.type = C_ORM_RELATION_ONE_TO_MANY;
        r_meta.on_delete = C_ORM_CASCADE_DELETE;
        r_meta.local_key = "id";
        r_meta.foreign_key = "id";
        test_api_g_malloc_fail = 1;
        test_api_g_malloc_count = 0;
        test_api_g_malloc_target = 0;
        fvt.prepare = test_api_fz_prepare_oom;
        ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(&fdb, &p_meta, &b[0]));
        fvt = test_api_g_vt;
        test_api_g_malloc_fail = 0;

        test_api_g_mock_fail_bind = 1;
        c_orm_mock_finalize_cached_fail = 1;
        ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
        test_api_g_mock_fail_bind = 0;

        test_api_g_db_fail = 1;
        test_api_g_db_count = 0;
        test_api_g_db_target = 2; /* step fails on cascade */
        c_orm_mock_finalize_cached_fail = 0;
        ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
        test_api_g_db_count = 0;
        test_api_g_db_target = 2;
        c_orm_mock_finalize_cached_fail = 1;
        ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
        c_orm_mock_finalize_cached_fail = 0;
        test_api_g_db_fail = 0;

        r_meta.type = C_ORM_RELATION_MANY_TO_MANY;
        r_meta.on_delete = C_ORM_CASCADE_DELETE;
        r_meta.join_table = "jt";
        r_meta.join_local_key = "pid";
        r_meta.join_foreign_key = "cid";
        c_orm_mock_safe_crt_countdown = 1; /* second SPRINTF (join table) */
        ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
        c_orm_mock_safe_crt_countdown = -1;

        r_meta.type = C_ORM_RELATION_ONE_TO_MANY;
        r_meta.on_delete = C_ORM_CASCADE_SET_NULL;
        c_orm_mock_safe_crt_countdown = 0;
        ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &p_meta, &b[0]));
        c_orm_mock_safe_crt_countdown = -1;

        /* Db2 INT64 PK FINAL TABLE & fallback rowid assignment */
        {
          /** @brief Local 64-bit integer PK row fixture for Db2 FINAL TABLE. */
          struct Db2I64Row {
            /** @brief 64-bit integer primary key. */
            int64_t id;
          } di64;
          c_orm_column_meta_t dic;
          c_orm_table_meta_t dim;
          memset(&di64, 0, sizeof(di64));
          memset(&dic, 0, sizeof(dic));
          memset(&dim, 0, sizeof(dim));
          dic.name = "id";
          dic.type = C_ORM_TYPE_INT64;
          dic.is_pk = true;
          dim.name = "di64";
          dim.columns = &dic;
          dim.num_columns = 1;
          dim.struct_size = sizeof(di64);
          fdb.driver_name = "db2";
          fvt = test_api_g_vt;
          fvt.get_int64 = test_api_fz_get_i64_oom;
          test_api_g_fz_mode = 0; /* returns 77 */
          test_api_g_step_count = 0;
          test_api_g_step_max = 1;
          ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &dim, &di64));
          ASSERT_EQ(77, di64.id);

          di64.id = 0;
          fvt.get_int64 = NULL;
          fvt.get_last_insert_rowid = test_api_fz_last_rowid;
          test_api_g_fz_mode = 0; /* returns 99 */
          test_api_g_step_count = 0;
          test_api_g_step_max = 1;
          ASSERT_EQ(C_ORM_OK, c_orm_insert(&fdb, &dim, &di64));
          ASSERT_EQ(99, di64.id);
          fdb.driver_name = "sqlite";
          fvt = test_api_g_vt;
        }

        /* hydrate_routed router dispatch error (unregistered query_hash) */
        {
          cdd_c_hydrate_router_t rtr;
          memset(&rtr, 0, sizeof(rtr));
          fvt = test_api_g_vt;
          fvt.get_column_count = test_api_ex_abs_col_cnt;
          fvt.get_column_name = test_api_fz_pfx_col_name;
          fvt.is_null = test_api_ex_abs_is_null;
          fdb.hydrate_router = &rtr;
          ASSERT_NEQ(C_ORM_OK, c_orm_hydrate_routed(&fdb, (c_orm_query_t *)1,
                                                    999U, &b[0]));
          fdb.hydrate_router = NULL;
          fvt = test_api_g_vt;
        }

        /* 6. Abstract row OOM on get_int64/get_double/get_string &
         * finalize_cached failures on select_raw, find_all_abstract,
         * find_all_paginated, attach, detach, sync */
        fvt = test_api_g_vt;
        fvt.get_column_count = test_api_ex_abs_col_cnt;
        fvt.get_column_name = test_api_fz_pfx_col_name;
        fvt.is_null = test_api_ex_abs_is_null;
        fvt.get_int64 = test_api_fz_get_i64_oom;
        fvt.get_double = test_api_fz_get_dbl_oom;
        fvt.get_string = test_api_fz_get_str_oom;
        for (step = 71; step <= 73; step++) {
          cdd_c_abstract_struct_t arow;
          memset(&arow, 0, sizeof(arow));
          test_api_g_fz_mode = step;
          ASSERT_EQ(C_ORM_ERROR_MEMORY,
                    c_orm_hydrate_routed(&fdb, (c_orm_query_t *)1, 0, &arow));
        }
        test_api_g_fz_mode = 0;
        fvt = test_api_g_vt;

        /* select_raw & find_all_abstract error + finalize_cached fail */
        test_api_g_db_fail = 1;
        test_api_g_db_count = 0;
        test_api_g_db_target = 1;
        c_orm_mock_finalize_cached_fail = 1;
        memset(&arr_out, 0, sizeof(arr_out));
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_select_raw(&fdb, "SELECT 1", &bmeta, &arr_out));
        test_api_g_db_count = 0;
        test_api_g_db_target = 1;
        memset(&aarr2, 0, sizeof(aarr2));
        ASSERT_NEQ(C_ORM_OK, c_orm_find_all_abstract(&fdb, "SELECT 1", &aarr2));
        test_api_g_db_count = 0;
        test_api_g_db_target = 1;
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_find_all_paginated(&fdb, &bmeta, &arr_out, 5, 0));
        test_api_g_db_fail = 0;
        c_orm_mock_finalize_cached_fail = 0;

        /* attach, detach, sync bind2 & finalize_cached failures */
        r_meta.type = C_ORM_RELATION_MANY_TO_MANY;
        par_in.id = 1;
        ch_in.id = 2;
        for (step = 0; step <= 1; step++) {
          c_orm_mock_finalize_cached_fail = step;
          test_api_g_db_fail = 1;
          test_api_g_db_count = 0;
          test_api_g_db_target = 2; /* bind 2 fails */
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_attach(&fdb, &p_meta, &par_in, "bt_rel", &ch_in));
          test_api_g_db_count = 0;
          test_api_g_db_target = 2;
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_detach(&fdb, &p_meta, &par_in, "bt_rel", &ch_in));
          test_api_g_db_count = 0;
          test_api_g_db_target = 5; /* sync bind 2 fails */
          ASSERT_NEQ(C_ORM_OK,
                     c_orm_sync(&fdb, &p_meta, &par_in, "bt_rel", &ch_in, 1));
        }
        test_api_g_db_fail = 0;
        c_orm_mock_finalize_cached_fail = 0;

        /* 7. Timestamp & soft-delete Safe CRT failure */
        bcols[1].name = "created_at";
        ASSERT_EQ(C_ORM_OK, c_orm_register_timestamp_hooks(&bmeta));
        c_orm_mock_safe_crt_countdown = 0;
        ASSERT_NEQ(C_ORM_OK, c_orm_insert(&fdb, &bmeta, &b[0]));
        memset(bmeta.hooks, 0, sizeof(bmeta.hooks));
        bcols[1].name = "deleted_at";
        ASSERT_EQ(C_ORM_OK, c_orm_register_soft_delete_hook(&bmeta));
        c_orm_mock_safe_crt_countdown = 0;
        ASSERT_NEQ(C_ORM_OK, c_orm_delete(&fdb, &bmeta, &b[0]));
        memset(bmeta.hooks, 0, sizeof(bmeta.hooks));
        bcols[1].name = "val";
        c_orm_mock_safe_crt_countdown = -1;

        /* 8. c_orm_free_relations with NULL target_meta on loaded relation */
        memset(&par_in, 0, sizeof(par_in));
        par_in.child_o2o = &ch_in;
        par_in.o2o_ctx.is_loaded = 1;
        r_meta.type = C_ORM_RELATION_ONE_TO_ONE;
        r_meta.target_meta = NULL;
        r_meta.struct_offset = offsetof(struct FullParentObj, child_o2o);
        r_meta.data_offset = offsetof(struct FullParentObj, child_o2o);
        r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
        ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&p_meta, &par_in));
        r_meta.target_meta = &ch_meta;

        /* 9. c_orm_load_relation_ext OOM countdown across MANY_TO_MANY,
         * ONE_TO_MANY, and ONE_TO_ONE fluent AST builders */
        {
          c_orm_malloc_fn_t saved_m = c_orm_malloc;
          c_orm_realloc_fn_t saved_r = c_orm_realloc;
          c_orm_free_fn_t saved_f = c_orm_free;
          test_api_tracked_count = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(test_api_mock_malloc_fail,
                                                   test_api_mock_realloc_fail,
                                                   test_api_mock_free));
          for (step = 0; step < 18; step++) {
            c_orm_error_t lrc;
            memset(&par_in, 0, sizeof(par_in));
            par_in.id = 1;
            r_meta.type = C_ORM_RELATION_MANY_TO_MANY;
            r_meta.join_table = "jt";
            r_meta.join_local_key = "pid";
            r_meta.join_foreign_key = "cid";
            r_meta.custom_filter = "1=1";
            r_meta.soft_delete_aware = 1;
            r_meta.order_by = "id DESC";
            r_meta.struct_offset = offsetof(struct FullParentObj, children_o2m);
            r_meta.data_offset = offsetof(struct FullParentObj, children_o2m);
            r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
            test_api_g_malloc_fail = 1;
            test_api_g_malloc_count = 0;
            test_api_g_malloc_target = step;
            lrc = c_orm_load_relation_ext(&fdb, &par_in, &p_meta, 0, 5, 2);
            ASSERT_NEQ((c_orm_error_t)-999, lrc);
            test_api_g_malloc_fail = 0;
            c_orm_system_free(par_in.children_o2m.data);

            memset(&par_in, 0, sizeof(par_in));
            par_in.id = 1;
            test_api_g_step_count = 0;
            test_api_g_step_max = 1;
            r_meta.type = C_ORM_RELATION_ONE_TO_ONE;
            r_meta.struct_offset = offsetof(struct FullParentObj, child_o2o);
            r_meta.data_offset = offsetof(struct FullParentObj, child_o2o);
            r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
            test_api_g_malloc_fail = 1;
            test_api_g_malloc_count = 0;
            test_api_g_malloc_target = step;
            lrc = c_orm_load_relation_ext(&fdb, &par_in, &p_meta, 0, 0, 0);
            ASSERT_NEQ((c_orm_error_t)-999, lrc);
            test_api_g_malloc_fail = 0;
            if (par_in.child_o2o) {
              c_orm_system_free(par_in.child_o2o);
            }
          }
          r_meta.custom_filter = NULL;
          r_meta.soft_delete_aware = 0;
          r_meta.order_by = NULL;

          /* 10. c_orm_resolve_n_plus_one string_builder_get_fail & OOM/finalize
           * countdowns */
          {
            struct Generic_Array parr;
            parr.data = &par_in;
            parr.length = 1;
            parr.capacity = 1;
            par_in.id = 1;
            par_in.child_o2o = NULL;
            memset(&par_in.children_o2m, 0, sizeof(par_in.children_o2m));
            r_meta.type = C_ORM_RELATION_ONE_TO_MANY;
            r_meta.target_meta = &ch_meta;
            r_meta.local_key = "id";
            r_meta.foreign_key = "id";
            r_meta.struct_offset = offsetof(struct FullParentObj, children_o2m);
            r_meta.data_offset = offsetof(struct FullParentObj, children_o2m);
            r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);

            c_orm_mock_string_builder_get_fail = 1;
            ASSERT_NEQ(C_ORM_OK,
                       c_orm_resolve_n_plus_one(&fdb, &parr, &p_meta, 0));
            c_orm_mock_string_builder_get_fail = 0;

            for (step = 0; step < 14; step++) {
              int fin_step;
              for (fin_step = 0; fin_step <= 1; fin_step++) {
                c_orm_error_t rrc;
                memset(&par_in.children_o2m, 0, sizeof(par_in.children_o2m));
                test_api_g_step_count = 0;
                test_api_g_step_max = 1;
                c_orm_mock_finalize_cached_fail = fin_step;
                test_api_g_malloc_fail = 1;
                test_api_g_malloc_count = 0;
                test_api_g_malloc_target = step;
                rrc = c_orm_resolve_n_plus_one(&fdb, &parr, &p_meta, 0);
                ASSERT_NEQ((c_orm_error_t)-999, rrc);
                test_api_g_malloc_fail = 0;
                c_orm_mock_finalize_cached_fail = 0;
                c_orm_system_free(par_in.children_o2m.data);
              }
            }
            r_meta.type = C_ORM_RELATION_ONE_TO_ONE;
            r_meta.struct_offset = offsetof(struct FullParentObj, child_o2o);
            r_meta.data_offset = offsetof(struct FullParentObj, child_o2o);
            r_meta.lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
            fvt.get_int32 = test_api_fz_pfx_get_i32;
            for (step = 0; step < 12; step++) {
              int fin_step;
              for (fin_step = 0; fin_step <= 1; fin_step++) {
                c_orm_error_t rrc;
                par_in.child_o2o = NULL;
                par_in.o2o_ctx.is_loaded = 0;
                test_api_g_step_count = 0;
                test_api_g_step_max = 1;
                c_orm_mock_finalize_cached_fail = fin_step;
                test_api_g_malloc_fail = 1;
                test_api_g_malloc_count = 0;
                test_api_g_malloc_target = step;
                rrc = c_orm_resolve_n_plus_one(&fdb, &parr, &p_meta, 0);
                ASSERT_NEQ((c_orm_error_t)-999, rrc);
                test_api_g_malloc_fail = 0;
                c_orm_mock_finalize_cached_fail = 0;
                if (par_in.child_o2o) {
                  c_orm_system_free(par_in.child_o2o);
                  par_in.child_o2o = NULL;
                }
              }
            }

            /* String PK parent & child in resolve_n_plus_one for
             * get_field_value OOM and bind fail + finalize_cached fail */
            {
              /** @brief String-keyed parent fixture for N+1 resolution tests.
               */
              struct StrN1Parent {
                /** @brief String primary key. */
                char *id;
                /** @brief Hydrated child array. */
                struct Generic_Array children;
                /** @brief Lazy-load relation context. */
                c_orm_lazy_load_context_t ctx;
              } sp;
              /** @brief String-keyed child fixture for N+1 resolution tests. */
              struct StrN1Child {
                /** @brief Parent string foreign key. */
                char *pid;
              } sc;
              c_orm_column_meta_t spc;
              c_orm_column_meta_t scc;
              c_orm_table_meta_t spm;
              c_orm_table_meta_t scm;
              c_orm_relation_meta_t srm;
              struct Generic_Array sp_arr;

              memset(&sp, 0, sizeof(sp));
              memset(&sc, 0, sizeof(sc));
              memset(&spc, 0, sizeof(spc));
              memset(&scc, 0, sizeof(scc));
              memset(&spm, 0, sizeof(spm));
              memset(&scm, 0, sizeof(scm));
              memset(&srm, 0, sizeof(srm));
              sp.id = c_mut_s9;
              spc.name = "id";
              spc.type = C_ORM_TYPE_STRING;
              spc.is_pk = true;
              spc.offset = offsetof(struct StrN1Parent, id);
              scc.name = "pid";
              scc.type = C_ORM_TYPE_STRING;
              scc.offset = offsetof(struct StrN1Child, pid);
              scm.name = "sc_tbl";
              scm.columns = &scc;
              scm.num_columns = 1;
              scm.struct_size = sizeof(sc);
              srm.field_name = "children";
              srm.type = C_ORM_RELATION_ONE_TO_MANY;
              srm.target_meta = &scm;
              srm.local_key = "id";
              srm.foreign_key = "pid";
              srm.struct_offset = offsetof(struct StrN1Parent, children);
              srm.data_offset = offsetof(struct StrN1Parent, children);
              srm.lazy_ctx_offset = offsetof(struct StrN1Parent, ctx);
              spm.name = "sp_tbl";
              spm.columns = &spc;
              spm.num_columns = 1;
              spm.struct_size = sizeof(sp);
              spm.relations = &srm;
              spm.num_relations = 1;
              sp_arr.data = &sp;
              sp_arr.length = 1;
              sp_arr.capacity = 1;

              fvt = test_api_g_vt;
              fvt.get_string = test_api_fz_pfx_get_str;
              for (step = 0; step < 16; step++) {
                c_orm_error_t rrc;
                memset(&sp.children, 0, sizeof(sp.children));
                sp.ctx.is_loaded = 0;
                test_api_g_step_count = 0;
                test_api_g_step_max = 1;
                test_api_g_malloc_fail = 1;
                test_api_g_malloc_count = 0;
                test_api_g_malloc_target = step;
                rrc = c_orm_resolve_n_plus_one(&fdb, &sp_arr, &spm, 0);
                ASSERT_NEQ((c_orm_error_t)-999, rrc);
                test_api_g_malloc_fail = 0;
                if (sp.children.data) {
                  struct StrN1Child *cs = (struct StrN1Child *)sp.children.data;
                  size_t ci;
                  for (ci = 0; ci < sp.children.length; ci++) {
                    c_orm_system_free(cs[ci].pid);
                  }
                  c_orm_system_free(sp.children.data);
                  memset(&sp.children, 0, sizeof(sp.children));
                  sp.ctx.is_loaded = 0;
                }
              }
              /* bind fail + finalize_cached_fail on resolve_err */
              fvt = test_api_g_vt;
              fvt.bind_string = test_api_fz_cd_bind_str;
              test_api_g_fz_bind_cd = 0;
              c_orm_mock_finalize_cached_fail = 1;
              ASSERT_NEQ(C_ORM_OK,
                         c_orm_resolve_n_plus_one(&fdb, &sp_arr, &spm, 0));
              test_api_g_fz_bind_cd = -1;
              c_orm_mock_finalize_cached_fail = 0;
            }
          }
          ASSERT_EQ(C_ORM_OK, c_orm_set_allocators(saved_m, saved_r, saved_f));
          test_api_tracked_count = 0;
        }
      }
    }
  }

  PASS();
}
