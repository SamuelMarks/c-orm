/**
 * @file test_api_batch_shard.c
 * @brief Identity map, batch CRUD, sharding, validation, FOR UPDATE, relation
 * meta builder, and prefix hydration tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Unit test for test_hydrate_set_null_field.
 * @return GREATEST test result.
 */
enum greatest_test_res test_hydrate_set_null_field(void) {
  c_orm_db_t db_mem;
  c_orm_driver_vtable_t vt;
  void *q = NULL;
  struct Users u;

  memset(&db_mem, 0, sizeof(db_mem));
  memset(&vt, 0, sizeof(vt));
  memset(&u, 0, sizeof(u));
  db_mem.vtable = &vt;

  vt.is_null = test_api_mock_is_null_true;
  vt.get_string = test_api_mock_get_string_null;
  vt.get_int32 = test_api_mock_get_int32_zero;

  vt.get_double = test_api_mock_get_double_zero;

  u.username = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, (void **)&u.username));
  ASSERT_EQ(C_ORM_OK, C_ORM_STRCPY(u.username, 10, "old"));
  c_orm_hydrate_row_from(&db_mem, q, &Users_meta, &u, 0);

  vt.is_null = test_api_mock_is_null_false;
  vt.get_string = test_api_mock_get_string_null;
  c_orm_hydrate_row_from(&db_mem, q, &Users_meta, &u, 0);
  test_free_meta_data(&Users_meta, &u);

  {
    /* Cover BLOB and POLYGON free in mega_meta */
    MegaBufUnion_t mega_buf_u;
    char *mega_buf = mega_buf_u.buf;
    c_orm_blob_t *blob_ptr;
    c_orm_polygon_t *poly_ptr;
    memset(mega_buf, 0, 256);

    blob_ptr = (c_orm_blob_t *)(void *)(mega_buf + 64);
    c_orm_system_malloc(8, &blob_ptr->data);
    blob_ptr->size = 8;

    poly_ptr = (c_orm_polygon_t *)(void *)(mega_buf + 80);
    c_orm_system_malloc(16, (void **)&poly_ptr->points);
    poly_ptr->num_points = 2;

    /* Make mega_meta columns nullable so they hit the NULL freeing branch */
    test_api_my_cols[test_api_mega_meta.num_columns - 3].is_nullable = 1;
    test_api_my_cols[test_api_mega_meta.num_columns - 2].is_nullable = 1;
    test_api_my_cols[test_api_mega_meta.num_columns - 1].is_nullable = 1;

    vt.is_null = test_api_mock_is_null_true;
    test_free_meta_data(&test_api_mega_meta, mega_buf);
    c_orm_hydrate_row_from(&db_mem, q, &test_api_mega_meta, mega_buf, 0);

    c_orm_system_free(blob_ptr->data);
    blob_ptr->data = NULL;
    c_orm_system_free(poly_ptr->points);
    poly_ptr->points = NULL;

    /* Dummy data removed to fix leaks */

    test_free_meta_data(&test_api_mega_meta, mega_buf);
  }

  PASS();
}

/**
 * @brief Unit test for test_identity_map_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_identity_map_coverage(void) {
  static char c_mut_s7[] = "str_pk_val";

  c_orm_identity_map_t map;
  c_orm_table_meta_t table;
  int32_t val;
  void *out;

  memset(&map, 0, sizeof(map));
  memset(&table, 0, sizeof(table));

  /* Test normal flow */
  c_orm_identity_map_init(&map);

  c_orm_identity_map_get_or_set_int(&map, &table, 1, &val, &out);
  c_orm_identity_map_get_or_set_int(&map, &table, 1, &val,
                                    &out); /* hit cache */

  c_orm_identity_map_get_or_set_str(&map, &table, "key", &val, &out);
  c_orm_identity_map_get_or_set_str(&map, &table, "key", &val,
                                    &out); /* hit cache */

  /* Lookup when not present */
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_identity_map_get_or_set_int(&map, &table, 999, NULL, &out));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_identity_map_get_or_set_str(&map, &table, "missing_key", NULL,
                                              &out));

  /* Hash collision testing: key 1 and key 65 (1 + 64) */
  c_orm_identity_map_get_or_set_int(&map, &table, 65, &val, &out);
  ASSERT_EQ(C_ORM_OK,
            c_orm_identity_map_get_or_set_int(&map, &table, 1, NULL, &out));
  ASSERT_EQ(C_ORM_OK,
            c_orm_identity_map_get_or_set_int(&map, &table, 65, NULL, &out));

  /* Hit malloc fail */
  test_api_g_malloc_fail = 1;
  test_api_g_malloc_count = 0;
  test_api_g_malloc_target = 0;
  c_orm_identity_map_get_or_set_int(&map, &table, 2, &val, &out);
  test_api_g_malloc_fail = 0;

  test_api_g_malloc_fail = 1;
  test_api_g_malloc_count = 0;
  test_api_g_malloc_target = 0;
  c_orm_identity_map_get_or_set_str(&map, &table, "key2", &val, &out);
  test_api_g_malloc_fail = 0;

  /* Test c_orm_hydrate_cache_row with identity map */
  {
    c_orm_table_meta_t h_meta;
    c_orm_column_meta_t h_col;
    CoverageIntObj_t h_obj;
    CoverageStrObj_t h_str_obj;
    void *cached_out = NULL;

    test_api_g_db.identity_map = &map;

    /* 1. INT32 PK */
    memset(&h_col, 0, sizeof(h_col));
    h_col.name = "id";
    h_col.type = C_ORM_TYPE_INT32;
    h_col.is_pk = 1;
    h_col.offset = 0;
    memset(&h_meta, 0, sizeof(h_meta));
    h_meta.columns = &h_col;
    h_meta.num_columns = 1;
    h_obj.id = 100;
    ASSERT_EQ(C_ORM_OK, c_orm_hydrate_cache_row(&test_api_g_db, &h_meta, &h_obj,
                                                &cached_out));
    ASSERT_EQ(&h_obj, cached_out);

    /* 2. STRING PK (non-null) */
    h_col.type = C_ORM_TYPE_STRING;
    h_str_obj.id = c_mut_s7;
    ASSERT_EQ(C_ORM_OK, c_orm_hydrate_cache_row(&test_api_g_db, &h_meta,
                                                &h_str_obj, &cached_out));
    ASSERT_EQ(&h_str_obj, cached_out);

    /* 3. STRING PK (NULL -> type mismatch) */
    h_str_obj.id = NULL;
    ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
              c_orm_hydrate_cache_row(&test_api_g_db, &h_meta, &h_str_obj,
                                      &cached_out));

    /* 4. Unsupported PK type (FLOAT) */
    h_col.type = C_ORM_TYPE_FLOAT;
    ASSERT_EQ(
        C_ORM_ERROR_UNKNOWN,
        c_orm_hydrate_cache_row(&test_api_g_db, &h_meta, &h_obj, &cached_out));

    /* 5. No PK column */
    h_col.is_pk = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_hydrate_cache_row(&test_api_g_db, &h_meta, &h_obj,
                                                &cached_out));

    test_api_g_db.identity_map = NULL;
  }

  c_orm_identity_map_free(&map);

  PASS();
}

/**
 * @brief Unit test for test_meta_free_helper.
 * @return GREATEST test result.
 */
enum greatest_test_res test_meta_free_helper(void) {
  c_orm_column_meta_t cols[5];
  c_orm_table_meta_t meta;
  CoverageMetaFreeObj_t test_obj;
  const char *out_s = NULL;
  const void *out_b = NULL;
  size_t out_sz = 0;
  void *tmp_p = NULL;

  memset(&cols, 0, sizeof(cols));
  memset(&meta, 0, sizeof(meta));
  memset(&test_obj, 0, sizeof(test_obj));

  cols[0].type = C_ORM_TYPE_STRING;
  cols[0].offset = (size_t)((char *)&test_obj.s - (char *)&test_obj);

  cols[1].type = C_ORM_TYPE_BLOB;
  cols[1].offset = (size_t)((char *)&test_obj.b - (char *)&test_obj);

  cols[2].type = C_ORM_TYPE_POLYGON;
  cols[2].offset = (size_t)((char *)&test_obj.p - (char *)&test_obj);

  cols[3].is_nullable = 1;
  cols[3].offset = (size_t)((char *)&test_obj.null_ptr - (char *)&test_obj);

  cols[4].type = C_ORM_TYPE_INT32;
  cols[4].offset = (size_t)((char *)&test_obj.i - (char *)&test_obj);

  meta.columns = cols;
  meta.num_columns = 5;

  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(16, (void **)&test_obj.s));
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(16, &test_obj.b.data));
  test_obj.b.size = 16;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(sizeof(c_orm_point_t),
                                           (void **)&test_obj.p.points));
  test_obj.p.num_points = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(16, &test_obj.null_ptr));

  test_free_meta_data(&meta, &test_obj);
  ASSERT_EQ(NULL, test_obj.s);
  ASSERT_EQ(NULL, test_obj.b.data);
  ASSERT_EQ(NULL, test_obj.p.points);
  ASSERT_EQ(NULL, test_obj.null_ptr);

  /* mock_get_string failure */
  test_api_g_db_fail = 1;
  test_api_g_db_target = test_api_g_db_count;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, test_api_mock_get_string(NULL, 0, &out_s));
  test_api_g_db_fail = 0;

  /* mock_get_blob failure */
  test_api_g_db_fail = 1;
  test_api_g_db_target = test_api_g_db_count;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            test_api_mock_get_blob(NULL, 0, &out_b, &out_sz));
  test_api_g_db_fail = 0;

  /* mock_realloc_fail with NULL result */
  test_api_g_malloc_fail = 1;
  test_api_g_malloc_target = 0;
  test_api_g_malloc_count = 0;
  ASSERT_EQ(C_ORM_ERROR_MEMORY, test_api_mock_realloc_fail(NULL, 10, &tmp_p));
  ASSERT_EQ(NULL, tmp_p);
  test_api_g_malloc_fail = 0;

  /* mock_realloc_fail with untracked ptr */
  {
    void *untracked = NULL;
    void *reallocated = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, &untracked));
    ASSERT_EQ(C_ORM_OK,
              test_api_mock_realloc_fail(untracked, 20, &reallocated));
    test_api_free_tracked();
  }

  PASS();
}

/**
 * @brief Unit test for test_batch_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_batch_coverage(void) {
  static char c_mut_s8[] = "id1";
  static char c_mut_s9[] = "id2";

  CoverageBatchItem_t items[10];
  c_orm_column_meta_t cols[2];
  c_orm_table_meta_t meta;
  c_orm_table_meta_t view_meta;
  c_orm_table_meta_t no_pk_meta;
  struct c_orm_iterator *iter = NULL;
  size_t num_fetched = 0;
  size_t i;

  memset(items, 0, sizeof(items));
  for (i = 0; i < 10; i++) {
    items[i].id = (int32_t)(i + 1);
  }

  memset(cols, 0, sizeof(cols));
  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_INT32;
  cols[0].offset = 0;
  cols[0].is_pk = 1;

  cols[1].name = "name";
  cols[1].type = C_ORM_TYPE_STRING;
  cols[1].offset = sizeof(int32_t);

  memset(&meta, 0, sizeof(meta));
  meta.name = "items";
  meta.columns = cols;
  meta.num_columns = 2;
  meta.struct_size = sizeof(items[0]);
  meta.query_select_all = "SELECT id, name FROM items";

  view_meta = meta;
  view_meta.is_view = 1;

  no_pk_meta = meta;
  no_pk_meta.columns = cols;

  /* insert_batch_ext error & edge branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch_ext(NULL, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_FAIL, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_insert_batch_ext(&test_api_g_db, &view_meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_FAIL, NULL, NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 0, 2,
                                   C_ORM_ON_CONFLICT_FAIL, NULL, NULL));

  /* insert_batch normal execution */
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_UPDATE, NULL, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_insert_batch(&test_api_g_db, &meta, items, 5, 0));

  /* insert_batch with progress_cb and lifecycle hooks */
  meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = test_api_dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_AFTER_INSERT] = test_api_dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_lifecycle_hook;
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING,
                                   test_api_dummy_batch_progress, NULL));
  {
    int abort_flag = -1;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                     C_ORM_ON_CONFLICT_DO_NOTHING,
                                     test_api_dummy_batch_progress,
                                     &abort_flag));
  }
  memset(meta.hooks, 0, sizeof(meta.hooks));

  /* Failing hooks in insert_batch */
  meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_INSERT] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  /* delete_batch error & edge branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_batch(NULL, &meta, items, 5, 2));
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_delete_batch(&test_api_g_db, &view_meta, items, 5, 2));
  ASSERT_EQ(C_ORM_OK, c_orm_delete_batch(&test_api_g_db, &meta, items, 0, 2));

  cols[0].is_pk = 0;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_batch(&test_api_g_db, &no_pk_meta, items, 5, 2));
  cols[0].is_pk = 1;

  meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = test_api_dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_AFTER_DELETE] = test_api_dummy_lifecycle_hook;
  ASSERT_EQ(C_ORM_OK, c_orm_delete_batch(&test_api_g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_batch(&test_api_g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_DELETE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_batch(&test_api_g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  ASSERT_EQ(C_ORM_OK, c_orm_delete_batch(&test_api_g_db, &meta, items, 5, 0));

  /* update_batch error & edge branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update_batch(NULL, &meta, items, 5, 2));
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_update_batch(&test_api_g_db, &view_meta, items, 5, 2));
  ASSERT_EQ(C_ORM_OK, c_orm_update_batch(&test_api_g_db, &meta, items, 0, 2));

  cols[0].is_pk = 0;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_update_batch(&test_api_g_db, &no_pk_meta, items, 5, 2));
  cols[0].is_pk = 1;

  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_lifecycle_hook;
  ASSERT_EQ(C_ORM_OK, c_orm_update_batch(&test_api_g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_update_batch(&test_api_g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_update_batch(&test_api_g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  ASSERT_EQ(C_ORM_OK, c_orm_update_batch(&test_api_g_db, &meta, items, 5, 0));

  /* Conflict policy DO_UPDATE */
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&test_api_g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_UPDATE, NULL, NULL));

  /* STRING, INT64, and NOT_IMPLEMENTED PK in batch operations */
  {
    c_orm_table_meta_t str_bmeta;
    c_orm_column_meta_t str_bcol;
    CoverageStrBatchItem_t str_bitems[2];
    str_bmeta = meta;
    str_bcol = cols[0];
    str_bitems[0].id = c_mut_s8;
    str_bitems[0].val = 1;
    str_bitems[1].id = c_mut_s9;
    str_bitems[1].val = 2;
    str_bcol.type = C_ORM_TYPE_STRING;
    str_bmeta.columns = &str_bcol;
    str_bmeta.num_columns = 1;
    str_bmeta.struct_size = sizeof(str_bitems[0]);

    ASSERT_EQ(C_ORM_OK,
              c_orm_update_batch(&test_api_g_db, &str_bmeta, str_bitems, 2, 1));
    ASSERT_EQ(C_ORM_OK,
              c_orm_delete_batch(&test_api_g_db, &str_bmeta, str_bitems, 2, 1));

    str_bcol.type = C_ORM_TYPE_INT64;
    ASSERT_EQ(C_ORM_OK,
              c_orm_update_batch(&test_api_g_db, &str_bmeta, str_bitems, 2, 1));
    ASSERT_EQ(C_ORM_OK,
              c_orm_delete_batch(&test_api_g_db, &str_bmeta, str_bitems, 2, 1));

    str_bcol.type = C_ORM_TYPE_FLOAT;
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_update_batch(&test_api_g_db, &str_bmeta, str_bitems, 2, 1));
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_delete_batch(&test_api_g_db, &str_bmeta, str_bitems, 2, 1));
  }

  /* find_batch_init & iterator */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(NULL, &meta, NULL, 5, &iter));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(&test_api_g_db, &meta, NULL, 0, &iter));
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_batch_init(&test_api_g_db, &meta, NULL, 2, &iter));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(NULL, items, &num_fetched));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_iterator_next(iter, items, &num_fetched));
  ASSERT_EQ(1, num_fetched);
  ASSERT_EQ(C_ORM_OK, c_orm_iterator_next(iter, items, &num_fetched));
  ASSERT_EQ(0, num_fetched);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_close(NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_iterator_close(iter));

  PASS();
}

/**
 * @brief Unit test for test_shard_and_misc_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_shard_and_misc_coverage(void) {
  c_orm_shard_manager_t *sm = NULL;
  c_orm_db_t *node = NULL;
  void *scatter_arr = NULL;
  size_t scatter_cnt = 0;
  c_orm_table_meta_t meta;
  c_orm_column_meta_t cols[1];
  void *tmp_ptr = NULL;
  char dummy_buf[64];

  memset(cols, 0, sizeof(cols));
  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_INT32;
  cols[0].offset = 0;
  cols[0].is_pk = 1;

  memset(&meta, 0, sizeof(meta));
  meta.name = "items";
  meta.columns = cols;
  meta.num_columns = 1;
  meta.struct_size = sizeof(int32_t);

  {
    FILE *tf = NULL;
    char rbuf[32];
    size_t rlen = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_fclose(NULL));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_rewind_and_read(NULL, rbuf, sizeof(rbuf), NULL));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_fopen(NULL, "dummy", "r"));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_tmpfile(NULL));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_fopen(&tf, "non_existent_dir_9999/dummy", "r"));
    ASSERT_EQ(C_ORM_OK, c_orm_tmpfile(&tf));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_rewind_and_read(tf, NULL, sizeof(rbuf), NULL));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_rewind_and_read(tf, rbuf, 0, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_rewind_and_read(tf, rbuf, sizeof(rbuf), NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_rewind_and_read(tf, rbuf, sizeof(rbuf), &rlen));
    ASSERT_EQ(C_ORM_OK, c_orm_fclose(tf));
    tf = NULL;

    ASSERT_EQ(C_ORM_OK, c_orm_fopen(&tf, "test_fopen_tmp.txt", "w"));
    ASSERT_EQ(C_ORM_OK, c_orm_fclose(tf));
    tf = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_fopen(&tf, "test_fopen_tmp.txt", "w"));
    c_orm_mock_fclose_fail = 1;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_fclose(tf));
    c_orm_mock_fclose_fail = 0;
    tf = NULL;
    remove("test_fopen_tmp.txt");

    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK, cdd_c_hydrate_router_set_last_error("mock_err"));
    c_orm_mock_safe_crt_countdown = -1;
  }

  /* Shard manager init, add, route, scatter-gather, free */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_manager_init(0, &sm));
  ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_init(2, &sm));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_shard_manager_add_node(NULL, 0, &test_api_g_db));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_shard_manager_add_node(sm, 5, &test_api_g_db));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_shard_manager_add_node(sm, 0, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_add_node(sm, 0, &test_api_g_db));
  ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_add_node(sm, 1, &test_api_g_db));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(NULL, "key", &node));
  ASSERT_EQ(C_ORM_OK, c_orm_shard_route_hash(sm, "key123", &node));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_scatter_gather_generic(
                                    NULL, &meta, &scatter_arr, &scatter_cnt));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_scatter_gather_generic(sm, &meta, &scatter_arr,
                                                   &scatter_cnt));
  c_orm_free(scatter_arr);
  scatter_arr = NULL;

  c_orm_shard_manager_free(NULL);
  c_orm_shard_manager_free(sm);

  /* Misc APIs */
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_select_raw(NULL, NULL, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_register_timestamp_hooks(NULL));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_register_timestamp_hooks(&meta));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_register_soft_delete_hook(NULL));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_register_soft_delete_hook(&meta));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_resolve_n_plus_one(NULL, NULL, NULL, 0));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_resolve_n_plus_one(&test_api_g_db, dummy_buf, &meta, 5));

  /* System allocators */
  c_orm_system_free(NULL);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_system_malloc(10, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(10, &tmp_ptr));
  c_orm_system_free(tmp_ptr);
  tmp_ptr = NULL;

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_system_calloc(1, 10, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(1, 10, &tmp_ptr));
  c_orm_system_free(tmp_ptr);
  tmp_ptr = NULL;

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_system_realloc(NULL, 10, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_system_realloc(NULL, 10, &tmp_ptr));
  c_orm_system_free(tmp_ptr);
  tmp_ptr = NULL;

  {
    void *old_ptr = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(10, &old_ptr));
    ASSERT_EQ(C_ORM_OK, c_orm_system_realloc(old_ptr, 20, &tmp_ptr));
    c_orm_system_free(tmp_ptr);
    tmp_ptr = NULL;
  }

  PASS();
}

/**
 * @brief Mock relation attach handler callback.
 *
 * @param parent Pointer to parent object.
 * @param child Pointer to child object.
 * @param db Database handle.
 */
static c_orm_error_t mock_on_attach(void *parent, void *child, void *db) {
  (void)parent;
  (void)child;
  (void)db;
  return C_ORM_OK;
}

/**
 * @brief Mock is_null returning true only for child foreign key column.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param is_null Output pointer to receive boolean flag.
 */
static c_orm_error_t mock_is_null_child_only(c_orm_query_t *q, int index,
                                             int *is_null) {
  (void)q;
  if (index < 2)
    *is_null = 0;
  else
    *is_null = 1;
  return C_ORM_OK;
}

/**
 * @brief Unit test for test_relations_extended_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_relations_extended_coverage(void) {
  struct Parent parent;
  struct Child child, children[3];
  struct Tag tag;

  c_orm_column_meta_t parent_cols[2];
  c_orm_column_meta_t child_cols[3];
  c_orm_column_meta_t tag_cols[2];
  c_orm_relation_meta_t rels[2];
  c_orm_table_meta_t parent_meta;
  c_orm_table_meta_t child_meta;
  c_orm_table_meta_t tag_meta;
  const char *rel_paths[1];
  struct Generic_Array out_arr;

  rel_paths[0] = "children";

  memset(&parent, 0, sizeof(parent));
  parent.id = 1;
  memset(&child, 0, sizeof(child));
  child.id = 10;
  memset(children, 0, sizeof(children));
  children[0].id = 10;
  children[1].id = 11;
  memset(&tag, 0, sizeof(tag));
  tag.tag_id = 100;
  memset(&out_arr, 0, sizeof(out_arr));

  /* Child cols */
  memset(child_cols, 0, sizeof(child_cols));
  child_cols[0].name = "id";
  child_cols[0].type = C_ORM_TYPE_INT64;
  child_cols[0].offset = 0;
  child_cols[0].is_pk = 1;

  child_cols[1].name = "parent_id";
  child_cols[1].type = C_ORM_TYPE_INT64;
  child_cols[1].offset = (size_t)((char *)&child.parent_id - (char *)&child);
  child_cols[1].is_nullable = 1;

  child_cols[2].name = "val";
  child_cols[2].type = C_ORM_TYPE_STRING;
  child_cols[2].offset = (size_t)((char *)&child.val - (char *)&child);

  memset(&child_meta, 0, sizeof(child_meta));
  child_meta.name = "children";
  child_meta.columns = child_cols;
  child_meta.num_columns = 3;
  child_meta.struct_size = sizeof(struct Child);
  child_meta.query_insert =
      "INSERT INTO children (id, parent_id, val) VALUES (?, ?, ?)";
  child_meta.query_update =
      "UPDATE children SET id = ?, parent_id = ?, val = ? WHERE id = ?";

  /* Tag cols */
  memset(tag_cols, 0, sizeof(tag_cols));
  tag_cols[0].name = "tag_id";
  tag_cols[0].type = C_ORM_TYPE_INT64;
  tag_cols[0].offset = 0;
  tag_cols[0].is_pk = 1;

  tag_cols[1].name = "tag_name";
  tag_cols[1].type = C_ORM_TYPE_STRING;
  tag_cols[1].offset = (size_t)((char *)&tag.tag_name - (char *)&tag);

  memset(&tag_meta, 0, sizeof(tag_meta));
  tag_meta.name = "tags";
  tag_meta.columns = tag_cols;
  tag_meta.num_columns = 2;
  tag_meta.struct_size = sizeof(struct Tag);

  /* Parent cols & relations */
  memset(parent_cols, 0, sizeof(parent_cols));
  parent_cols[0].name = "id";
  parent_cols[0].type = C_ORM_TYPE_INT32;
  parent_cols[0].offset = 0;
  parent_cols[0].is_pk = 1;

  parent_cols[1].name = "name";
  parent_cols[1].type = C_ORM_TYPE_STRING;
  parent_cols[1].offset = (size_t)((char *)&parent.name - (char *)&parent);

  memset(rels, 0, sizeof(rels));
  rels[0].field_name = "children";
  rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[0].local_key = "id";
  rels[0].foreign_key = "parent_id";
  rels[0].target_meta = &child_meta;
  rels[0].on_attach = mock_on_attach;
  rels[0].on_detach = mock_on_attach;
  rels[0].struct_offset = (size_t)((char *)&parent.ctx - (char *)&parent);
  rels[0].lazy_ctx_offset = (size_t)((char *)&parent.ctx - (char *)&parent);
  rels[0].data_offset =
      (size_t)((char *)&parent.children_arr - (char *)&parent);

  rels[1].field_name = "tags";
  rels[1].type = C_ORM_RELATION_MANY_TO_MANY;
  rels[1].local_key = "id";
  rels[1].foreign_key = "tag_id";
  rels[1].join_table = "parent_tags";
  rels[1].join_local_key = "parent_id";
  rels[1].join_foreign_key = "tag_id";
  rels[1].target_meta = &tag_meta;
  rels[1].struct_offset = (size_t)((char *)&parent.ctx - (char *)&parent);
  rels[1].lazy_ctx_offset = (size_t)((char *)&parent.ctx - (char *)&parent);
  rels[1].data_offset =
      (size_t)((char *)&parent.children_arr - (char *)&parent);

  memset(&parent_meta, 0, sizeof(parent_meta));
  parent_meta.name = "parents";
  parent_meta.columns = parent_cols;
  parent_meta.num_columns = 2;
  parent_meta.relations = rels;
  parent_meta.num_relations = 2;
  parent_meta.struct_size = sizeof(struct Parent);
  parent_meta.query_select_all = "SELECT id, name FROM parents";
  parent_meta.query_select_by_pk = "SELECT id, name FROM parents WHERE id = ?";

  /* resolve_n_plus_one with valid relation on empty parent array */
  {
    struct Users_Array empty_parr = {NULL, 0, 0};
    ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(&test_api_g_db, &empty_parr,
                                                 &parent_meta, 0));
  }

  /* attach error & success branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(NULL, &parent_meta, &parent, "children", &child));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_attach(&test_api_g_db, &parent_meta, &parent, "nonexistent",
                         &child));
  ASSERT_EQ(C_ORM_OK, c_orm_attach(&test_api_g_db, &parent_meta, &parent,
                                   "children", &child));
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&test_api_g_db, &parent_meta, &parent, "tags", &tag));

  /* detach error & success branches (exercises set_null_field!) */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(NULL, &parent_meta, &parent, "children", &child));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_detach(&test_api_g_db, &parent_meta, &parent, "nonexistent",
                         &child));
  ASSERT_EQ(C_ORM_OK, c_orm_detach(&test_api_g_db, &parent_meta, &parent,
                                   "children", &child));
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&test_api_g_db, &parent_meta, &parent, "tags", &tag));

  /* sync error & success branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(NULL, &parent_meta, &parent, "children", children, 2));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_sync(&test_api_g_db, &parent_meta, &parent, "nonexistent",
                       children, 2));
  ASSERT_EQ(C_ORM_OK, c_orm_sync(&test_api_g_db, &parent_meta, &parent,
                                 "children", children, 2));
  ASSERT_EQ(C_ORM_OK,
            c_orm_sync(&test_api_g_db, &parent_meta, &parent, "tags", &tag, 1));

  /* find_all_with_relation error branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all_with_relation(
                                    NULL, &parent_meta, "children", &out_arr));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                         "nonexistent", &out_arr));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                                   "children", &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                                   "tags", &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[0].data_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                                   "children", &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                                   "children", &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[0].data_offset =
      (size_t)((char *)&parent.children_arr - (char *)&parent);

  /* find_with_relation_int32 branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relation_int32(NULL, &parent_meta, 1, "children",
                                           &parent));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "nonexistent", &parent));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
  parent.children_arr.data = NULL;
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(
                          &test_api_g_db, &parent_meta, 1, "tags", &parent));
  ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
  parent.children_arr.data = NULL;
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[0].data_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  c_orm_free(parent.child_ptr);
  parent.child_ptr = NULL;

  /* Test HAS_MANY_THROUGH */
  rels[0].type = C_ORM_RELATION_HAS_MANY_THROUGH;
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                         "children", &parent));

  /* Test POLYMORPHIC */
  rels[0].type = C_ORM_RELATION_POLYMORPHIC;
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                         "children", &parent));

  /* Test unknown relation type */
  rels[0].type = 999;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                         "children", &parent));
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  c_orm_free(parent.child_ptr);
  parent.child_ptr = NULL;
  rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[0].data_offset =
      (size_t)((char *)&parent.children_arr - (char *)&parent);

  /* find_with_relation_int32 not_found and edge branches */
  test_api_g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  test_api_g_step_count = 0;

  /* ONE_TO_ONE with null child */
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[0].struct_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  rels[0].data_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  parent.child_ptr = (void *)1;
  {
    c_orm_driver_vtable_t is_null_vt;
    c_orm_db_t is_null_db;
    is_null_vt = test_api_g_vt;
    is_null_db = test_api_g_db;
    is_null_vt.is_null = mock_is_null_child_only;
    is_null_db.vtable = &is_null_vt;
    test_api_g_step_count = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(
                            &is_null_db, &parent_meta, 1, "children", &parent));
    ASSERT_EQ(NULL, parent.child_ptr);
  }

  /* Invalid relation type */
  rels[0].type = (c_orm_relation_type_t)99;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                         "children", &out_arr));

  /* Missing target_meta */
  rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[0].target_meta = NULL;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                         "children", &out_arr));
  rels[0].target_meta = &child_meta;

  /* Missing / wrong PK type */
  parent_cols[0].type = C_ORM_TYPE_STRING;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&test_api_g_db, &parent_meta, 1,
                                           "children", &parent));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_all_with_relation(&test_api_g_db, &parent_meta,
                                         "children", &out_arr));
  parent_cols[0].type = C_ORM_TYPE_INT32;
  rels[0].data_offset =
      (size_t)((char *)&parent.children_arr - (char *)&parent);

  /* find_with_relations_int32 paths */
  {
    const char *bad_paths[1];
    bad_paths[0] = "nonexistent";
    test_api_g_step_count = 0;
    ASSERT_EQ(C_ORM_OK,
              c_orm_find_with_relations_int32(&test_api_g_db, &parent_meta, 1,
                                              rel_paths, 0, &parent));
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
              c_orm_find_with_relations_int32(&test_api_g_db, &parent_meta, 1,
                                              bad_paths, 1, &parent));
  }

  /* find_all_with_relations error branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(NULL, &parent_meta, rel_paths, 1,
                                          &out_arr));
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_all_with_relations(&test_api_g_db, &parent_meta,
                                          rel_paths, 0, &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_all_with_relations(&test_api_g_db, &parent_meta,
                                          rel_paths, 1, &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  /* find_with_relations_int32 error branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relations_int32(NULL, &parent_meta, 1, rel_paths, 1,
                                            &parent));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_with_relations_int32(&test_api_g_db, &parent_meta, 1,
                                            rel_paths, 0, &parent));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_with_relations_int32(&test_api_g_db, &parent_meta, 1,
                                            rel_paths, 1, &parent));
  ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
  parent.children_arr.data = NULL;
  {
    const char *nested_paths[1];
    nested_paths[0] = "children.val";
    test_api_g_step_count = 0;
    c_orm_find_with_relations_int32(&test_api_g_db, &parent_meta, 1,
                                    nested_paths, 1, &parent);
    ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
    parent.children_arr.data = NULL;
    test_api_g_step_count = 0;
    c_orm_find_all_with_relations(&test_api_g_db, &parent_meta, nested_paths, 1,
                                  &out_arr);
    c_orm_free(out_arr.data);
    memset(&out_arr, 0, sizeof(out_arr));
  }

  PASS();
}

/**
 * @brief Unit test for test_escape_string_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_escape_string_coverage(void) {
  char buf[64];
  char tiny[2];

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(NULL, "abc", buf, sizeof(buf)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&test_api_g_db, NULL, buf, sizeof(buf)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&test_api_g_db, "abc", NULL, sizeof(buf)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&test_api_g_db, "abc", buf, 0));

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&test_api_g_db, "abc", tiny, sizeof(tiny)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&test_api_g_db, "'", tiny, sizeof(tiny)));

  ASSERT_EQ(C_ORM_OK, c_orm_escape_string(&test_api_g_db, "hello world", buf,
                                          sizeof(buf)));
  ASSERT_STR_EQ("hello world", buf);

  ASSERT_EQ(C_ORM_OK, c_orm_escape_string(&test_api_g_db, "O'Reilly's", buf,
                                          sizeof(buf)));
  ASSERT_STR_EQ("O''Reilly''s", buf);

  PASS();
}

/**
 * @brief Unit test for test_validation_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_validation_coverage(void) {
  struct ValParent val_parent;

  c_orm_column_meta_t cols[2];
  c_orm_relation_meta_t rels[1];
  c_orm_table_meta_t val_meta;
  int dummy_child;

  dummy_child = 42;
  memset(&val_parent, 0, sizeof(val_parent));
  memset(&val_meta, 0, sizeof(val_meta));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_validate(NULL, &val_parent));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_validate(&val_meta, NULL));

  memset(&cols, 0, sizeof(cols));
  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_INT64;
  cols[0].offset = offsetof(struct ValParent, id);
  cols[0].is_nullable = 0;

  cols[1].name = "fk_id";
  cols[1].type = C_ORM_TYPE_INT64;
  cols[1].offset = offsetof(struct ValParent, fk_id);
  cols[1].is_nullable = 0;

  memset(&rels, 0, sizeof(rels));
  rels[0].field_name = "child";
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  rels[0].foreign_key = "fk_id";
  rels[0].struct_offset = offsetof(struct ValParent, child_ptr);
  rels[0].data_offset = offsetof(struct ValParent, child_ptr);
  rels[0].lazy_ctx_offset = offsetof(struct ValParent, ctx);

  memset(&val_meta, 0, sizeof(val_meta));
  val_meta.columns = cols;
  val_meta.num_columns = 2;
  val_meta.relations = rels;
  val_meta.num_relations = 1;
  val_meta.struct_size = sizeof(struct ValParent);

  memset(&val_parent, 0, sizeof(val_parent));
  val_parent.id = 1;
  val_parent.fk_id = 0;
  val_parent.child_ptr = NULL;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_validate(&val_meta, &val_parent));

  val_parent.fk_id = 99;
  ASSERT_EQ(C_ORM_OK, c_orm_validate(&val_meta, &val_parent));

  val_parent.fk_id = 0;
  val_parent.child_ptr = &dummy_child;
  ASSERT_EQ(C_ORM_OK, c_orm_validate(&val_meta, &val_parent));

  cols[1].is_nullable = 1;
  val_parent.child_ptr = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_validate(&val_meta, &val_parent));

  PASS();
}

/**
 * @brief Unit test for test_find_for_update_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_find_for_update_coverage(void) {
  struct S out_s;
  c_orm_table_meta_t meta;
  c_orm_column_meta_t cols[2];

  memset(&cols, 0, sizeof(cols));
  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_INT32;
  cols[0].offset = offsetof(struct S, id);
  cols[1].name = "name";
  cols[1].type = C_ORM_TYPE_STRING;
  cols[1].offset = offsetof(struct S, name);

  memset(&meta, 0, sizeof(meta));
  meta.name = "test_s";
  meta.columns = cols;
  meta.num_columns = 2;
  meta.struct_size = sizeof(struct S);

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(NULL, &meta, 1, &out_s));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(&test_api_g_db, NULL, 1, &out_s));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(&test_api_g_db, &meta, 1, NULL));

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(NULL, &meta, "abc", &out_s));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_for_update_by_id_string(
                                    &test_api_g_db, NULL, "abc", &out_s));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_for_update_by_id_string(
                                    &test_api_g_db, &meta, "abc", NULL));

  meta.query_select_by_pk = "SELECT id, name FROM test_s WHERE id = ?";
  meta.query_select_by_pk_for_update = NULL;
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_for_update_by_id_int32(&test_api_g_db, &meta,
                                                        1, &out_s));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_for_update_by_id_string(&test_api_g_db, &meta,
                                                         "1", &out_s));

  meta.query_select_by_pk_for_update =
      "SELECT id, name FROM test_s WHERE id = ? FOR UPDATE";
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_for_update_by_id_int32(&test_api_g_db, &meta,
                                                        1, &out_s));
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_for_update_by_id_string(&test_api_g_db, &meta,
                                                         "1", &out_s));

  PASS();
}

/**
 * @brief Unit test for test_free_relations_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_free_relations_coverage(void) {
  struct FreeParent parent;

  c_orm_column_meta_t child_cols[1];
  c_orm_relation_meta_t parent_rels[2];
  c_orm_table_meta_t child_meta;
  c_orm_table_meta_t parent_meta;
  struct TargetChild *elem;

  memset(&parent, 0, sizeof(parent));
  memset(&parent_meta, 0, sizeof(parent_meta));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_free_relations(NULL, &parent));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_free_relations(&parent_meta, NULL));

  memset(&child_cols, 0, sizeof(child_cols));
  child_cols[0].name = "name";
  child_cols[0].type = C_ORM_TYPE_STRING;
  child_cols[0].offset = offsetof(struct TargetChild, name);

  memset(&child_meta, 0, sizeof(child_meta));
  child_meta.columns = child_cols;
  child_meta.num_columns = 1;
  child_meta.struct_size = sizeof(struct TargetChild);

  memset(&parent_rels, 0, sizeof(parent_rels));
  parent_rels[0].field_name = "single";
  parent_rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  parent_rels[0].struct_offset = offsetof(struct FreeParent, single_child);
  parent_rels[0].data_offset = offsetof(struct FreeParent, single_child);
  parent_rels[0].lazy_ctx_offset = offsetof(struct FreeParent, single_ctx);
  parent_rels[0].target_meta = &child_meta;

  parent_rels[1].field_name = "multi";
  parent_rels[1].type = C_ORM_RELATION_ONE_TO_MANY;
  parent_rels[1].struct_offset = offsetof(struct FreeParent, children_arr);
  parent_rels[1].data_offset = offsetof(struct FreeParent, children_arr);
  parent_rels[1].lazy_ctx_offset = offsetof(struct FreeParent, multi_ctx);
  parent_rels[1].target_meta = &child_meta;

  memset(&parent_meta, 0, sizeof(parent_meta));
  parent_meta.relations = parent_rels;
  parent_meta.num_relations = 2;
  parent_meta.struct_size = sizeof(struct FreeParent);

  memset(&parent, 0, sizeof(parent));

  parent.single_ctx.is_loaded = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(sizeof(struct TargetChild),
                                          (void **)&parent.single_child));
  ASSERT_EQ(C_ORM_OK,
            c_orm_system_malloc(16, (void **)&parent.single_child->name));
  C_ORM_STRCPY(parent.single_child->name, 16, "single_val");

  parent.multi_ctx.is_loaded = 1;
  parent.children_arr.length = 1;
  parent.children_arr.capacity = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(sizeof(struct TargetChild),
                                          &parent.children_arr.data));
  elem = (struct TargetChild *)parent.children_arr.data;
  ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(16, (void **)&elem->name));
  C_ORM_STRCPY(elem->name, 16, "multi_val");

  ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&parent_meta, &parent));

  ASSERT_EQ(0, parent.single_ctx.is_loaded);
  ASSERT(parent.single_child == NULL);
  ASSERT_EQ(0, parent.multi_ctx.is_loaded);
  ASSERT(parent.children_arr.data == NULL);

  PASS();
}

/**
 * @brief Unit test for test_relation_meta_builder_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_relation_meta_builder_coverage(void) {
  static char c_mut_s10[] = "team_id";
  static char c_mut_s11[] = "teams";
  static char c_mut_s12[] = "id";
  static char c_mut_s13[] = "roles";
  static char c_mut_s14[] = "role_id";
  static char c_mut_s15[] = "users";

  struct sql_table_t tbl;
  struct sql_column_t cols[1];
  struct sql_constraint_t col_cons[1];
  struct sql_constraint_t tbl_cons[1];
  c_orm_relation_meta_t *built_rels = NULL;
  size_t n_rels = 0;

  memset(&tbl, 0, sizeof(tbl));
  memset(cols, 0, sizeof(cols));
  memset(col_cons, 0, sizeof(col_cons));
  memset(tbl_cons, 0, sizeof(tbl_cons));

  cols[0].name = c_mut_s10;
  cols[0].constraints = col_cons;
  cols[0].n_constraints = 1;
  col_cons[0].type = SQL_CONSTRAINT_FOREIGN_KEY;
  col_cons[0].reference_table = c_mut_s11;
  col_cons[0].reference_column = c_mut_s12;

  tbl_cons[0].type = SQL_CONSTRAINT_FOREIGN_KEY;
  tbl_cons[0].reference_table = c_mut_s13;
  tbl_cons[0].reference_column = c_mut_s14;

  tbl.name = c_mut_s15;
  tbl.columns = cols;
  tbl.n_columns = 1;
  tbl.table_constraints = tbl_cons;
  tbl.n_table_constraints = 1;

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_build_relation_meta(NULL, &built_rels, &n_rels));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_build_relation_meta(&tbl, NULL, &n_rels));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_build_relation_meta(&tbl, &built_rels, NULL));

  /* 0 FKs */
  col_cons[0].type = SQL_CONSTRAINT_NOT_NULL;
  tbl_cons[0].type = SQL_CONSTRAINT_PRIMARY_KEY;
  ASSERT_EQ(C_ORM_OK, c_orm_build_relation_meta(&tbl, &built_rels, &n_rels));
  ASSERT_EQ(0, n_rels);
  ASSERT_EQ(NULL, built_rels);

  /* Column and table FKs */
  col_cons[0].type = SQL_CONSTRAINT_FOREIGN_KEY;
  tbl_cons[0].type = SQL_CONSTRAINT_FOREIGN_KEY;
  ASSERT_EQ(C_ORM_OK, c_orm_build_relation_meta(&tbl, &built_rels, &n_rels));
  ASSERT_EQ(2, n_rels);
  ASSERT(built_rels != NULL);
  c_orm_free(built_rels);

  PASS();
}

/**
 * @brief SubCompany struct for prefix column hydration testing.
 * @var id Company ID.
 * @var name Company name string.
 * @var score Numeric score.
 * @var is_active Active flag.
 * @var salary Salary value.
 * @var logo Logo blob.
 */
struct SubCompany {
  int32_t id;
  char *name;
  double score;
  int32_t is_active;
  int64_t salary;
  c_orm_blob_t logo;
};

/**
 * @brief UserSubCompany struct for prefix column hydration testing.
 * @var id User ID.
 * @var ctx Lazy loading context.
 * @var company SubCompany reference pointer.
 */
struct UserSubCompany {
  int32_t id;
  c_orm_lazy_load_context_t ctx;
  struct SubCompany *company;
};

/**
 * @brief Mock get_column_count returning prefixed column count.
 *
 * @param q Query handle.
 * @param count Output pointer to store column count.
 */
c_orm_error_t test_api_mock_prefix_get_column_count(c_orm_query_t *q,
                                                    int *count) {
  (void)q;
  if (!count)
    return C_ORM_ERROR_MEMORY;
  *count = 9;
  return C_ORM_OK;
}

/**
 * @brief Mock get_column_name returning prefixed column name.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param name Output pointer to receive column name string.
 */
c_orm_error_t test_api_mock_prefix_get_column_name(c_orm_query_t *q, int index,
                                                   const char **name) {
  (void)q;
  if (!name)
    return C_ORM_ERROR_MEMORY;
  switch (index) {
  case 0:
    *name = "id";
    break;
  case 1:
    *name = "company_id";
    break;
  case 2:
    *name = "company_name";
    break;
  case 3:
    *name = "company_score";
    break;
  case 4:
    *name = "company_is_active";
    break;
  case 5:
    *name = "company_salary";
    break;
  case 6:
    *name = "company_logo";
    break;
  case 7:
    *name = "company_extra";
    break;
  case 8:
    *name = "unknown_prefix_col";
    break;
  default:
    *name = "";
    break;
  }
  return C_ORM_OK;
}

/**
 * @brief Unit test for test_prefix_column_hydration_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_prefix_column_hydration_coverage(void) {
  struct UserSubCompany user_obj;
  c_orm_column_meta_t pcols[1];
  c_orm_column_meta_t ccols[7];
  c_orm_relation_meta_t rels[1];
  c_orm_table_meta_t parent_meta;
  c_orm_table_meta_t company_meta;
  c_orm_db_t local_db;
  c_orm_driver_vtable_t local_vt;
  c_orm_query_t *q = (c_orm_query_t *)1;

  memset(&user_obj, 0, sizeof(user_obj));
  memset(&local_db, 0, sizeof(local_db));
  memset(&local_vt, 0, sizeof(local_vt));

  local_vt = test_api_g_vt;
  local_vt.get_column_count = test_api_mock_prefix_get_column_count;
  local_vt.get_column_name = test_api_mock_prefix_get_column_name;
  local_db.vtable = &local_vt;

  memset(pcols, 0, sizeof(pcols));
  pcols[0].name = "id";
  pcols[0].type = C_ORM_TYPE_INT32;
  pcols[0].offset = offsetof(struct UserSubCompany, id);
  pcols[0].is_pk = 1;

  memset(ccols, 0, sizeof(ccols));
  ccols[0].name = "id";
  ccols[0].type = C_ORM_TYPE_INT32;
  ccols[0].offset = offsetof(struct SubCompany, id);

  ccols[1].name = "name";
  ccols[1].type = C_ORM_TYPE_STRING;
  ccols[1].offset = offsetof(struct SubCompany, name);

  ccols[2].name = "score";
  ccols[2].type = C_ORM_TYPE_DOUBLE;
  ccols[2].offset = offsetof(struct SubCompany, score);

  ccols[3].name = "is_active";
  ccols[3].type = C_ORM_TYPE_BOOL;
  ccols[3].offset = offsetof(struct SubCompany, is_active);

  ccols[4].name = "salary";
  ccols[4].type = C_ORM_TYPE_INT64;
  ccols[4].offset = offsetof(struct SubCompany, salary);

  ccols[5].name = "logo";
  ccols[5].type = C_ORM_TYPE_BLOB;
  ccols[5].offset = offsetof(struct SubCompany, logo);

  ccols[6].name = "extra";
  ccols[6].type = (c_orm_type_t)999;
  ccols[6].offset = offsetof(struct SubCompany, id);

  memset(&company_meta, 0, sizeof(company_meta));
  company_meta.name = "company";
  company_meta.columns = ccols;
  company_meta.num_columns = 7;
  company_meta.struct_size = sizeof(struct SubCompany);

  memset(rels, 0, sizeof(rels));
  rels[0].field_name = "company";
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  rels[0].struct_offset = offsetof(struct UserSubCompany, company);
  rels[0].data_offset = offsetof(struct UserSubCompany, company);
  rels[0].lazy_ctx_offset = offsetof(struct UserSubCompany, ctx);
  rels[0].target_meta = &company_meta;

  memset(&parent_meta, 0, sizeof(parent_meta));
  parent_meta.name = "users";
  parent_meta.columns = pcols;
  parent_meta.num_columns = 1;
  parent_meta.relations = rels;
  parent_meta.num_relations = 1;
  parent_meta.struct_size = sizeof(struct UserSubCompany);

  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(&local_db, q, &parent_meta, &user_obj));
  ASSERT(user_obj.company != NULL);
  c_orm_free(user_obj.company->name);
  c_orm_free(user_obj.company);
  user_obj.company = NULL;

  PASS();
}

/**
 * @brief GeoSecureStruct for point/polygon/security testing.
 * @var id Struct ID.
 * @var pt Geometric point.
 * @var poly Geometric polygon.
 * @var sec_str Encrypted string.
 */
struct GeoSecureStruct {
  int32_t id;
  c_orm_point_t pt;
  c_orm_polygon_t poly;
  char *sec_str;
};

/**
 * @brief Unit test for test_point_polygon_secure_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_point_polygon_secure_coverage(void) {
  struct GeoSecureStruct geo_obj;
  c_orm_column_meta_t cols[4];
  c_orm_table_meta_t meta;
  c_orm_db_t local_db;
  c_orm_query_t *q = (c_orm_query_t *)1;
  unsigned char pt_wkb[21];
  unsigned char poly_wkb[29];
  double x = 1.23, y = 4.56;
  uint32_t n_pts = 1;

  memset(&geo_obj, 0, sizeof(geo_obj));
  memset(&local_db, 0, sizeof(local_db));
  local_db = test_api_g_db;
  local_db.decrypt_hook = test_api_mock_decrypt;

  memset(pt_wkb, 0, sizeof(pt_wkb));
  memcpy(&pt_wkb[5], &x, 8);
  memcpy(&pt_wkb[13], &y, 8);

  memset(poly_wkb, 0, sizeof(poly_wkb));
  memcpy(&poly_wkb[9], &n_pts, 4);
  memcpy(&poly_wkb[13], &x, 8);
  memcpy(&poly_wkb[21], &y, 8);

  memset(cols, 0, sizeof(cols));
  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_INT32;
  cols[0].offset = offsetof(struct GeoSecureStruct, id);
  cols[0].is_pk = 1;

  cols[1].name = "pt";
  cols[1].type = C_ORM_TYPE_POINT;
  cols[1].offset = offsetof(struct GeoSecureStruct, pt);

  cols[2].name = "poly";
  cols[2].type = C_ORM_TYPE_POLYGON;
  cols[2].offset = offsetof(struct GeoSecureStruct, poly);

  cols[3].name = "sec_str";
  cols[3].type = C_ORM_TYPE_STRING;
  cols[3].offset = offsetof(struct GeoSecureStruct, sec_str);
  cols[3].is_secure = 1;

  memset(&meta, 0, sizeof(meta));
  meta.name = "geo_secure";
  meta.columns = cols;
  meta.num_columns = 4;
  meta.struct_size = sizeof(struct GeoSecureStruct);

  test_api_g_custom_blob_data = pt_wkb;
  test_api_g_custom_blob_size = sizeof(pt_wkb);
  test_api_g_step_count = 0;

  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(&local_db, q, &meta, &geo_obj));
  ASSERT_IN_RANGE(1.23, geo_obj.pt.x, 1e-6);
  ASSERT_IN_RANGE(4.56, geo_obj.pt.y, 1e-6);

  ASSERT_EQ(C_ORM_OK, c_orm_free(geo_obj.poly.points));
  geo_obj.poly.points = NULL;
  c_orm_free(geo_obj.sec_str);
  geo_obj.sec_str = NULL;

  test_api_g_custom_blob_data = poly_wkb;
  test_api_g_custom_blob_size = sizeof(poly_wkb);
  test_api_g_step_count = 0;

  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(&local_db, q, &meta, &geo_obj));
  ASSERT_EQ(1, geo_obj.poly.num_points);
  ASSERT(geo_obj.poly.points != NULL);

  ASSERT_EQ(C_ORM_OK, c_orm_free(geo_obj.poly.points));
  geo_obj.poly.points = NULL;
  c_orm_free(geo_obj.sec_str);
  geo_obj.sec_str = NULL;

  test_api_g_custom_blob_data = NULL;
  test_api_g_custom_blob_size = 0;

  PASS();
}

/**
 * @brief Mock entity expiration callback for testing.
 *
 * @param db Database handle.
 * @param meta Table metadata.
 * @param obj Object instance pointer.
 * @param user_data User context pointer.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_expire_cb(c_orm_db_t *db,
                                    const c_orm_table_meta_t *meta, void *obj,
                                    void *user_data) {
  (void)db;
  (void)meta;
  (void)obj;
  *(int *)user_data = 1;
  return C_ORM_OK;
}

/**
 * @brief NullablePrimStruct for nullable primitive hydration tests.
 * @var i32_val Pointer to 32-bit integer.
 * @var b_val Pointer to boolean.
 * @var i64_val Pointer to 64-bit integer.
 * @var f_val Pointer to float.
 * @var d_val Pointer to double.
 */
struct NullablePrimStruct {
  int32_t *i32_val;
  bool *b_val;
  int64_t *i64_val;
  float *f_val;
  double *d_val;
};

/**
 * @brief EdgeCaseStruct for edge case types testing.
 * @var created_at Creation timestamp.
 * @var expires_in Expiration delta.
 * @var sec_blob Secret encrypted blob.
 * @var empty_blob Empty blob.
 * @var tz_ts Timezone timestamp string.
 * @var bad_type_val Bad type test field.
 */
struct EdgeCaseStruct {
  int64_t created_at;
  int32_t expires_in;
  c_orm_blob_t sec_blob;
  c_orm_blob_t empty_blob;
  char *tz_ts;
  int32_t bad_type_val;
};

/**
 * @brief Unit test for test_hydrate_and_free_columns_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_hydrate_and_free_columns_coverage(void) {
  struct NullablePrimStruct np;
  c_orm_column_meta_t np_cols[5];
  c_orm_table_meta_t np_meta;
  c_orm_query_t *q = (c_orm_query_t *)1;
  struct EdgeCaseStruct ec;
  c_orm_column_meta_t ec_cols[3];
  c_orm_table_meta_t ec_meta;
  c_orm_db_t local_db;
  int expired_called = 0;

  memset(&np_meta, 0, sizeof(np_meta));
  /* 1. Test c_orm_free_columns error & type paths */
  c_orm_free_columns(NULL, NULL);
  c_orm_free_columns(&np_meta, NULL);

  memset(&np, 0, sizeof(np));
  memset(np_cols, 0, sizeof(np_cols));

  np_cols[0].name = "i32";
  np_cols[0].type = C_ORM_TYPE_INT32;
  np_cols[0].offset = offsetof(struct NullablePrimStruct, i32_val);
  np_cols[0].is_nullable = 1;

  np_cols[1].name = "b";
  np_cols[1].type = C_ORM_TYPE_BOOL;
  np_cols[1].offset = offsetof(struct NullablePrimStruct, b_val);
  np_cols[1].is_nullable = 1;

  np_cols[2].name = "i64";
  np_cols[2].type = C_ORM_TYPE_INT64;
  np_cols[2].offset = offsetof(struct NullablePrimStruct, i64_val);
  np_cols[2].is_nullable = 1;

  np_cols[3].name = "f";
  np_cols[3].type = C_ORM_TYPE_FLOAT;
  np_cols[3].offset = offsetof(struct NullablePrimStruct, f_val);
  np_cols[3].is_nullable = 1;

  np_cols[4].name = "d";
  np_cols[4].type = C_ORM_TYPE_DOUBLE;
  np_cols[4].offset = offsetof(struct NullablePrimStruct, d_val);
  np_cols[4].is_nullable = 1;

  memset(&np_meta, 0, sizeof(np_meta));
  np_meta.name = "nullable_prims";
  np_meta.columns = np_cols;
  np_meta.num_columns = 5;
  np_meta.struct_size = sizeof(struct NullablePrimStruct);

  /* Hydrate with non-null values */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(&test_api_g_db, q, &np_meta, &np));
  ASSERT(np.i32_val != NULL);
  ASSERT(np.b_val != NULL);
  ASSERT(np.i64_val != NULL);
  ASSERT(np.f_val != NULL);
  ASSERT(np.d_val != NULL);

  /* Free via c_orm_free_columns */
  c_orm_free_columns(&np_meta, &np);
  ASSERT(np.i32_val == NULL);
  ASSERT(np.b_val == NULL);
  ASSERT(np.i64_val == NULL);
  ASSERT(np.f_val == NULL);
  ASSERT(np.d_val == NULL);

  /* 2. Edge cases in hydrate_row: Timezone timestamp, secure blob, empty blob,
   * bad type, and TTL */
  memset(&ec, 0, sizeof(ec));
  memset(&local_db, 0, sizeof(local_db));
  local_db = test_api_g_db;
  local_db.timezone.offset_minutes = 60;
  local_db.decrypt_hook = test_api_mock_decrypt;
  local_db.expire_cb = mock_expire_cb;
  local_db.expire_user_data = &expired_called;

  memset(ec_cols, 0, sizeof(ec_cols));
  ec_cols[0].name = "tz_ts";
  ec_cols[0].type = C_ORM_TYPE_TIMESTAMP;
  ec_cols[0].offset = offsetof(struct EdgeCaseStruct, tz_ts);

  ec_cols[1].name = "sec_blob";
  ec_cols[1].type = C_ORM_TYPE_BLOB;
  ec_cols[1].offset = offsetof(struct EdgeCaseStruct, sec_blob);
  ec_cols[1].is_secure = 1;

  ec_cols[2].name = "empty_blob";
  ec_cols[2].type = C_ORM_TYPE_BLOB;
  ec_cols[2].offset = offsetof(struct EdgeCaseStruct, empty_blob);

  memset(&ec_meta, 0, sizeof(ec_meta));
  ec_meta.name = "edge_cases";
  ec_meta.columns = ec_cols;
  ec_meta.num_columns = 3;
  ec_meta.struct_size = sizeof(struct EdgeCaseStruct);
  ec_meta.has_ttl = 1;
  ec_meta.created_at_offset = offsetof(struct EdgeCaseStruct, created_at);
  ec_meta.expires_in_offset = offsetof(struct EdgeCaseStruct, expires_in);

  /* Test with valid blob and timestamp, and TTL expiration */
  test_api_g_custom_blob_data = "securedata";
  test_api_g_custom_blob_size = 10;
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_ERROR_EXPIRED,
            c_orm_hydrate_row(&local_db, q, &ec_meta, &ec));
  ASSERT_EQ(1, expired_called);
  c_orm_free_columns(&ec_meta, &ec);

  /* Test unsupported type returns C_ORM_ERROR_TYPE_MISMATCH */
  ec_meta.has_ttl = 0;
  ec_cols[2].type = C_ORM_TYPE_UNKNOWN;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_hydrate_row(&local_db, q, &ec_meta, &ec));

  test_api_g_custom_blob_data = NULL;
  test_api_g_custom_blob_size = 0;

  PASS();
}
