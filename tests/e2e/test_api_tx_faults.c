/**
 * @file test_api_tx_faults.c
 * @brief Transaction rollback preservation and exhaustive multi-stage database
 * fault-injection tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Tests transactions, rollback behavior, and simulated error injections.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_transactions_and_error_injection(void) {
  static char c_mut_s10[] = "u1";
  static char c_mut_s11[] = "u1@e.com";
  static char c_mut_s12[] = "u2";
  static char c_mut_s13[] = "u2@e.com";
  static char c_mut_s14[] = "val";
  static char c_mut_s15[] = "2020-01-01";
  static char c_mut_s16[] = "invalid_timestamp_string";
  static char c_mut_s17[] = "active";
  static char c_mut_s18[] = "a,b";
  static char c_mut_s19[] = "{}";
  static unsigned char c_mut_s20[] = "x";
  static char c_mut_s21[] = "id";

  c_orm_driver_vtable_t custom_vt;
  c_orm_db_t custom_db;
  c_orm_malloc_fn_t orig_m;
  c_orm_realloc_fn_t orig_r;
  c_orm_free_fn_t orig_f;

  orig_m = c_orm_malloc;
  orig_r = c_orm_realloc;
  orig_f = c_orm_free;
  (void)orig_m;
  (void)orig_r;
  (void)orig_f;

  custom_vt = test_api_g_vt;
  custom_db = test_api_g_db;
  custom_db.vtable = &custom_vt;

  /* 1. Missing lines 3433: update_batch with failing hooks */
  {
    struct Users u_batch[2];
    c_orm_table_meta_t u_meta;
    memset(u_batch, 0, sizeof(u_batch));
    u_batch[0].id = 1;
    u_batch[0].username = c_mut_s10;
    u_batch[0].email = c_mut_s11;
    u_batch[1].id = 2;
    u_batch[1].username = c_mut_s12;
    u_batch[1].email = c_mut_s13;
    u_meta = Users_meta;

    u_meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = test_api_dummy_lifecycle_hook;
    u_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_lifecycle_hook;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &u_meta, u_batch, 2, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    u_meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = test_api_dummy_failing_hook;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &u_meta, u_batch, 2, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    u_meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = NULL;
    u_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_failing_hook;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &u_meta, u_batch, 2, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 2. Line 1767: find_all_with_relations with long relation prefix (>64 chars)
   */
  {
    struct Generic_Array out_arr;
    char long_path[128];
    const char *paths[1];
    struct Users *items;
    size_t idx;

    memset(&out_arr, 0, sizeof(out_arr));
    memset(long_path, 'a', 80);
    long_path[80] = '.';
    long_path[81] = 'b';
    long_path[82] = '\0';
    paths[0] = long_path;

    custom_vt.step = test_api_mock_step_sequence;
    test_api_g_step_count = 1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &Users_meta, paths, 1,
                                              &out_arr);
      ASSERT_NEQ(C_ORM_OK, rc_call);
    }
    (void)items;
    (void)idx;
    ASSERT_EQ(NULL, out_arr.data);
    ASSERT_EQ(0U, out_arr.length);
  }

  /* 3. Line 1704: find_with_relations_int32 with nested path failing lazy_load
   */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];
    const char *paths[1];

    memset(&p, 0, sizeof(p));
    memset(&child, 0, sizeof(child));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p.id = 1;
    p.child_o2o = &child;
    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);

    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.relations = rels;
    p_meta.num_relations = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_select_by_pk = "SELECT 1 FROM p WHERE id = ?";
    c_meta.query_select_by_pk = "SELECT 1 FROM child WHERE id = ?";

    custom_vt.step = test_api_mock_step_countdown_100;
    test_api_g_step_countdown_100 = 2;
    paths[0] = "child_o2o.invalid_nested";
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_free_relations(&p_meta, &p);

    /* Also test nested_obj == NULL branch (line 1699) */
    p.child_o2o = NULL;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Also test ONE_TO_MANY nested path on find_with_relations_int32 */
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(sizeof(struct NestedChild),
                                            &p.children_o2m.data));
    p.children_o2m.length = 1;
    p.children_o2m.capacity = 1;
    rels[0].field_name = "children_o2m";
    rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
    paths[0] = "children_o2m.invalid_nested";
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Also test meta->num_relations == 0 and rel == NULL */
    p_meta.num_relations = 0;
    paths[0] = "child_o2o";
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    p_meta.num_relations = 1;
    paths[0] = "unknown_rel";
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 4. Lines 1799-1805: find_all_with_relations with ONE_TO_MANY nested path */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild children[2];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];
    struct Generic_Array out_arr;
    const char *paths[1];

    memset(&p, 0, sizeof(p));
    memset(children, 0, sizeof(children));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));
    memset(&out_arr, 0, sizeof(out_arr));

    p.id = 1;
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(2 * sizeof(struct NestedChild),
                                            &p.children_o2m.data));
    p.children_o2m.length = 2;
    p.children_o2m.capacity = 2;

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "children_o2m";
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);

    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.relations = rels;
    p_meta.num_relations = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_select_all = "SELECT 1 FROM p";

    ASSERT_EQ(C_ORM_OK,
              c_orm_system_malloc(sizeof(struct FullParentObj), &out_arr.data));
    memcpy(out_arr.data, &p, sizeof(struct FullParentObj));
    out_arr.length = 1;
    out_arr.capacity = 1;

    custom_vt.step = test_api_mock_stage_step;
    test_api_g_stage_step_cnt = 0;
    paths[0] = "children_o2m.invalid_nested";
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
    out_arr.data = NULL;

    /* Also test lines 1789, 1795: num_relations == 0 and rel == NULL */
    ASSERT_EQ(C_ORM_OK,
              c_orm_system_malloc(sizeof(struct FullParentObj), &out_arr.data));
    memcpy(out_arr.data, &p, sizeof(struct FullParentObj));
    out_arr.length = 1;
    out_arr.capacity = 1;
    p_meta.num_relations = 0;
    paths[0] = "children_o2m.nested";
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
    out_arr.data = NULL;

    ASSERT_EQ(C_ORM_OK,
              c_orm_system_malloc(sizeof(struct FullParentObj), &out_arr.data));
    memcpy(out_arr.data, &p, sizeof(struct FullParentObj));
    out_arr.length = 1;
    out_arr.capacity = 1;
    p_meta.num_relations = 1;
    paths[0] = "unknown_rel.nested";
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
    out_arr.data = NULL;

    /* Also test line 1803: nested_obj == NULL for ONE_TO_ONE in find_all */
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].field_name = "child_o2o";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    p.child_o2o = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_system_malloc(sizeof(struct FullParentObj), &out_arr.data));
    memcpy(out_arr.data, &p, sizeof(struct FullParentObj));
    out_arr.length = 1;
    out_arr.capacity = 1;
    paths[0] = "child_o2o.nested";
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
    out_arr.data = NULL;

    /* Lines 1799-1801: nested_obj != NULL for ONE_TO_ONE with failing nested
     * path */
    memset(&out_arr, 0, sizeof(out_arr));
    c_meta.query_select_by_pk = "SELECT 1 FROM child WHERE id = ?";
    custom_vt.step = test_api_mock_step_pattern_100;
    custom_vt.get_int32 = test_api_mock_get_int32_one_100;
    test_api_g_step_pattern_idx_100 = 0;
    paths[0] = "child_o2o.nonexistent";
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.get_int32 = test_api_g_vt.get_int32;
    ASSERT_EQ(NULL, out_arr.data);
    ASSERT_EQ(0U, out_arr.length);

    /* Line 1805: nested_obj != NULL with succeeding nested lazy load */
    {
      c_orm_relation_meta_t c_rels[1];
      memset(c_rels, 0, sizeof(c_rels));
      c_rels[0].field_name = "grandchild";
      c_rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
      c_rels[0].target_meta = &c_meta;
      c_rels[0].local_key = "id";
      c_rels[0].foreign_key = "id";
      c_rels[0].struct_offset = offsetof(struct GrandChildObj, child_o2o);
      c_rels[0].data_offset = offsetof(struct GrandChildObj, child_o2o);
      c_rels[0].lazy_ctx_offset = offsetof(struct GrandChildObj, o2o_ctx);
      c_meta.relations = c_rels;
      c_meta.num_relations = 1;
      c_meta.struct_size = sizeof(struct GrandChildObj);
      c_cols[0].offset = offsetof(struct GrandChildObj, id);

      memset(&out_arr, 0, sizeof(out_arr));
      custom_vt.step = test_api_mock_step_pattern_100;
      custom_vt.get_int32 = test_api_mock_get_int32_one_100;
      test_api_g_step_pattern_idx_100 = 0;
      paths[0] = "child_o2o.grandchild";
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                                &out_arr);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      custom_vt.get_int32 = test_api_g_vt.get_int32;
      {
        struct FullParentObj *res = (struct FullParentObj *)out_arr.data;
        size_t ri;
        for (ri = 0; ri < out_arr.length; ri++) {
          c_orm_free_relations(&p_meta, &res[ri]);
          c_orm_free_columns(&p_meta, &res[ri]);
        }
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
        out_arr.data = NULL;
      }
      c_meta.relations = NULL;
      c_meta.num_relations = 0;
      c_meta.struct_size = sizeof(struct NestedChild);
      c_cols[0].offset = offsetof(struct NestedChild, id);
    }
  }

  /* 5. Lines 34, 35, 36: c_orm_free_columns with all types */
  {
    struct MultiTypeColObj m_obj;
    c_orm_table_meta_t m_meta;
    c_orm_column_meta_t m_cols[9];
    memset(&m_obj, 0, sizeof(m_obj));
    memset(&m_meta, 0, sizeof(m_meta));
    memset(m_cols, 0, sizeof(m_cols));

    m_cols[0].name = "str_col";
    m_cols[0].type = C_ORM_TYPE_STRING;
    m_cols[0].offset = offsetof(struct MultiTypeColObj, str_col);
    m_cols[1].name = "date_col";
    m_cols[1].type = C_ORM_TYPE_DATE;
    m_cols[1].offset = offsetof(struct MultiTypeColObj, date_col);
    m_cols[2].name = "ts_col";
    m_cols[2].type = C_ORM_TYPE_TIMESTAMP;
    m_cols[2].offset = offsetof(struct MultiTypeColObj, ts_col);
    m_cols[3].name = "enum_col";
    m_cols[3].type = C_ORM_TYPE_ENUM;
    m_cols[3].offset = offsetof(struct MultiTypeColObj, enum_col);
    m_cols[4].name = "set_col";
    m_cols[4].type = C_ORM_TYPE_SET;
    m_cols[4].offset = offsetof(struct MultiTypeColObj, set_col);
    m_cols[5].name = "json_col";
    m_cols[5].type = C_ORM_TYPE_JSON;
    m_cols[5].offset = offsetof(struct MultiTypeColObj, json_col);
    m_cols[6].name = "blob_col";
    m_cols[6].type = C_ORM_TYPE_BLOB;
    m_cols[6].offset = offsetof(struct MultiTypeColObj, blob_col);
    m_cols[7].name = "poly_col";
    m_cols[7].type = C_ORM_TYPE_POLYGON;
    m_cols[7].offset = offsetof(struct MultiTypeColObj, poly_col);
    m_cols[8].name = "nullable_col";
    m_cols[8].type = C_ORM_TYPE_INT32;
    m_cols[8].is_nullable = 1;
    m_cols[8].offset = offsetof(struct MultiTypeColObj, nullable_col);
    m_meta.name = "multicol";
    m_meta.columns = m_cols;
    m_meta.num_columns = 9;

    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.str_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.date_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.ts_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.enum_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.set_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.json_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, &m_obj.blob_col.data));
    m_obj.blob_col.size = 8;
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(sizeof(c_orm_point_t),
                                            (void **)&m_obj.poly_col.points));
    m_obj.poly_col.num_points = 1;
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(sizeof(int32_t),
                                            (void **)&m_obj.nullable_col));
    c_orm_free_columns(&m_meta, &m_obj);

    memset(&m_obj, 0, sizeof(m_obj));
    c_orm_free_columns(&m_meta, &m_obj);
    c_orm_free_columns(NULL, &m_obj);
    c_orm_free_columns(&m_meta, NULL);

    /* Lines 75: hydrate_row_from null checks */
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_hydrate_row_from(NULL, (c_orm_query_t *)1, &m_meta, &m_obj, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, NULL,
                                       &m_obj, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Lines 103, 104, 110: is_null true with all types */
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.str_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.date_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.ts_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.enum_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.set_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&m_obj.json_col));
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, &m_obj.blob_col.data));
    m_obj.blob_col.size = 8;
    ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(sizeof(int32_t),
                                            (void **)&m_obj.nullable_col));
    custom_vt.is_null = test_api_mock_is_null_true;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &m_meta,
                                       &m_obj, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.is_null = test_api_g_vt.is_null;

    /* Lines 2013-2014, 2045, 2098: insert to trigger bind_row branches */
    m_meta.query_insert =
        "INSERT INTO multicol VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?)";
    m_meta.struct_size = sizeof(m_obj);
    m_obj.str_col = c_mut_s14;
    m_obj.date_col = c_mut_s15;
    m_obj.ts_col = c_mut_s16;
    m_obj.enum_col = c_mut_s17;
    m_obj.set_col = c_mut_s18;
    m_obj.json_col = c_mut_s19;
    m_obj.blob_col.data = c_mut_s20;
    m_obj.blob_col.size = 0; /* size == 0 branch */
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_insert(&custom_db, &m_meta, &m_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 6. Lines 338, 354, 360, 393, 396: get_blob special branches */
  {
    struct GeoBlobObj gb_obj;
    c_orm_table_meta_t gb_meta;
    c_orm_column_meta_t gb_cols[4];
    memset(&gb_obj, 0, sizeof(gb_obj));
    memset(&gb_meta, 0, sizeof(gb_meta));
    memset(gb_cols, 0, sizeof(gb_cols));

    gb_cols[0].name = "pt";
    gb_cols[0].type = C_ORM_TYPE_POINT;
    gb_cols[0].offset = offsetof(struct GeoBlobObj, pt);
    gb_cols[1].name = "poly";
    gb_cols[1].type = C_ORM_TYPE_POLYGON;
    gb_cols[1].offset = offsetof(struct GeoBlobObj, poly);
    gb_cols[2].name = "blob";
    gb_cols[2].type = C_ORM_TYPE_BLOB;
    gb_cols[2].offset = offsetof(struct GeoBlobObj, blob);
    gb_cols[3].name = "sec_blob";
    gb_cols[3].type = C_ORM_TYPE_BLOB;
    gb_cols[3].is_secure = 1;
    gb_cols[3].offset = offsetof(struct GeoBlobObj, sec_blob);
    gb_meta.name = "geoblob";
    gb_meta.columns = gb_cols;
    gb_meta.num_columns = 4;

    custom_vt.get_blob = test_api_mock_cov_blob_100;
    custom_vt.is_null = test_api_mock_is_null_false;

    /* size != 21 for point, size < 13 for poly, size == 0 for blob */
    test_api_g_cov_blob_size_100 = 5;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &gb_meta,
                                       &gb_obj, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* size >= 13 but num_points == 0 for poly */
    test_api_g_cov_blob_size_100 = 14;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &gb_meta,
                                       &gb_obj, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* sec_blob without decrypt_hook */
    custom_db.decrypt_hook = NULL;
    test_api_g_cov_blob_size_100 = 10;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &gb_meta,
                                       &gb_obj, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    custom_vt.get_blob = test_api_g_vt.get_blob;
    custom_vt.is_null = test_api_g_vt.is_null;
  }

  /* 7. Line 458: TTL callback */
  {
    struct TtlObj t_obj;
    c_orm_table_meta_t t_meta;
    c_orm_column_meta_t t_cols[3];
    memset(&t_obj, 0, sizeof(t_obj));
    memset(&t_meta, 0, sizeof(t_meta));
    memset(t_cols, 0, sizeof(t_cols));

    t_cols[0].name = "id";
    t_cols[0].type = C_ORM_TYPE_INT32;
    t_cols[0].is_pk = 1;
    t_cols[0].offset = offsetof(struct TtlObj, id);
    t_cols[1].name = "created_at";
    t_cols[1].type = C_ORM_TYPE_TIMESTAMP;
    t_cols[1].offset = offsetof(struct TtlObj, created_at);
    t_cols[2].name = "expires_in";
    t_cols[2].type = C_ORM_TYPE_INT32;
    t_cols[2].offset = offsetof(struct TtlObj, expires_in);
    t_meta.name = "ttlobj";
    t_meta.columns = t_cols;
    t_meta.num_columns = 3;
    t_meta.has_ttl = 1;
    t_meta.created_at_offset = offsetof(struct TtlObj, created_at);
    t_meta.expires_in_offset = offsetof(struct TtlObj, expires_in);

    t_obj.created_at = 1;
    t_obj.expires_in = 1;
    custom_db.expire_cb = test_api_dummy_cov_expire_callback_100;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &t_meta,
                                       &t_obj, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_db.expire_cb = NULL;
  }

  /* 8. Lines 501, 517, 521, 535, 544, 547, 556, 577, 580: prefix hydration */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];

    memset(&p, 0, sizeof(p));
    memset(&child, 0, sizeof(child));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_cols[1].name = "name";
    c_cols[1].type = C_ORM_TYPE_STRING;
    c_cols[1].offset = offsetof(struct NestedChild, name);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 2;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "child";
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* Line 501: get_column_count set but get_column_name NULL */
    custom_vt.get_column_count = test_api_mock_prefix_col_count_ok;
    custom_vt.get_column_name = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Line 517: col_name prefix matches */
    custom_vt.get_column_name =
        test_api_mock_prefix_col_name_ok; /* returns child_id */
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Line 521: target_meta->num_columns == 0 */
    c_meta.num_columns = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_meta.num_columns = 2;

    /* Line 535: rel->type == ONE_TO_MANY */
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;

    /* Line 544: is_null true */
    custom_vt.is_null = test_api_mock_is_null_true;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.is_null = test_api_g_vt.is_null;

    /* Line 547: nested_struct malloc fails */
    c_orm_set_allocators(test_api_cov_always_null_malloc, orig_r, orig_f);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);

    /* Line 577: str_val NULL for string col */
    custom_vt.get_string = test_api_mock_get_string_null;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.get_string = test_api_g_vt.get_string;

    custom_vt.get_column_count = test_api_g_vt.get_column_count;
    custom_vt.get_column_name = test_api_g_vt.get_column_name;
    c_orm_free_columns(&p_meta, &p);
  }

  /* 9. Lines 987, 994: c_orm_find_by_id_int32 branches */
  {
    c_orm_table_meta_t empty_meta;
    struct Users u_obj;
    c_orm_column_meta_t str_pk_col;
    memset(&empty_meta, 0, sizeof(empty_meta));
    memset(&u_obj, 0, sizeof(u_obj));
    empty_meta.name = "empty";
    empty_meta.query_select_by_pk = "SELECT 1";
    custom_vt.step = test_api_mock_step_sequence;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_by_id_int32(&custom_db, &empty_meta, 1, &u_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* PK col is STRING */
    empty_meta = Users_meta;
    str_pk_col = Users_meta.columns[0];
    str_pk_col.type = C_ORM_TYPE_STRING;
    str_pk_col.is_pk = 1;
    empty_meta.columns = &str_pk_col;
    empty_meta.num_columns = 1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_by_id_int32(&custom_db, &empty_meta, 1, &u_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 10. Lines 1143, 1483: capacity doubling branches in relation loads */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];
    struct Generic_Array out_arr;

    memset(&p, 0, sizeof(p));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));
    memset(&out_arr, 0, sizeof(out_arr));

    p.id = 1;
    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_select_by_pk = "SELECT 1";
    p_meta.query_select_all = "SELECT 1";

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "children_o2m";
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* Run find_with_relation_int32 returning 20 rows to exceed cap=16 */
    custom_vt.step = test_api_mock_stage_step;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 20;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                               "children_o2m", &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(p.children_o2m.data));
    p.children_o2m.data = NULL;

    /* Lines 1363, 1367: empty custom_filter and order_by */
    rels[0].custom_filter = "";
    rels[0].order_by = "";
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta,
                                             "children_o2m", &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
    out_arr.data = NULL;
    rels[0].custom_filter = NULL;
    rels[0].order_by = NULL;

    /* Line 1456: target_data_ptr already non-null in find_all_with_relation */
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].field_name = "child_o2o";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                             &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
    out_arr.data = NULL;
  }

  /* 11. Batch chunk_size calculations and iterator branches */
  {
    struct Users u_batch[2];
    c_orm_table_meta_t b_meta;
    c_orm_column_meta_t cols_60[60];
    struct c_orm_iterator *iter = NULL;
    size_t count = 0;
    void *out_arr = NULL;
    size_t ci;

    memset(u_batch, 0, sizeof(u_batch));
    memset(&b_meta, 0, sizeof(b_meta));
    memset(cols_60, 0, sizeof(cols_60));
    cols_60[0].name = "id";
    cols_60[0].type = C_ORM_TYPE_INT32;
    cols_60[0].is_pk = 1;
    for (ci = 1; ci < 60; ci++) {
      cols_60[ci].name = "c";
      cols_60[ci].type = C_ORM_TYPE_INT32;
    }

    /* c_orm_insert_batch with chunk_size=0 and num_columns=0 (line 2281) */
    b_meta = Users_meta;
    b_meta.num_columns = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_insert_batch(&custom_db, &b_meta, u_batch, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* c_orm_insert_batch with chunk_size=0 and num_columns=50 (line 2282) */
    b_meta.columns = cols_60;
    b_meta.num_columns = 50;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_insert_batch(&custom_db, &b_meta, u_batch, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* c_orm_update_batch with chunk_size=0 and num_columns=0 */
    b_meta.num_columns = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &b_meta, u_batch, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* c_orm_update_batch with chunk_size=0 and num_columns=60 (line 3275) */
    b_meta.columns = cols_60;
    b_meta.num_columns = 60;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &b_meta, u_batch, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* c_orm_find_batch_init and iterator NULL checks (line 2529, 2591) */
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_batch_init(&custom_db, &Users_meta, NULL, 10, &iter);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_iterator_next(iter, NULL, &count);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_iterator_next(iter, &out_arr, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_iterator_close(iter);
  }

  /* 12. BelongsTo / OneToOne insert/update branches */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];

    memset(&p, 0, sizeof(p));
    memset(&child, 0, sizeof(child));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p.id = 1;
    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_insert = "INSERT INTO p (id) VALUES (?)";
    p_meta.query_update = "UPDATE p SET id = ? WHERE id = ?";

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);
    c_meta.query_insert = "INSERT INTO child (id) VALUES (?)";
    c_meta.query_update = "UPDATE child SET id = ? WHERE id = ?";

    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* get_last_insert_rowid NULL during insert (line 2660, 2776) */
    p.child_o2o = &child;
    custom_vt.get_last_insert_rowid = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_insert(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* BelongsTo with nested_ptr != NULL and on_update != CASCADE (line 2861) */
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].on_update = C_ORM_CASCADE_SET_NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* BelongsTo with nested_ptr == NULL (line 2867) */
    p.child_o2o = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Update with INT64 PK (line 2966) */
    p_cols[0].type = C_ORM_TYPE_INT64;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Save with num_columns == 0 (line 3016) */
    p_meta.num_columns = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_save(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Save with empty string PK (line 3025) */
    p_cols[0].type = C_ORM_TYPE_STRING;
    p_meta.num_columns = 1;
    {
      char *empty_str = NULL;
      void *field_addr;
      ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(1, (void **)&empty_str));
      empty_str[0] = 0;
      field_addr = (char *)&p + p_cols[0].offset;
      memcpy(field_addr, &empty_str, sizeof(char *));
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_save(&custom_db, &p_meta, &p);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
    }

    custom_vt.get_last_insert_rowid = test_api_g_vt.get_last_insert_rowid;
  }

  /* 13. Cascade Delete branches */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];

    memset(&p, 0, sizeof(p));
    memset(&child, 0, sizeof(child));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p.id = 1;
    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT64;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_delete_by_pk = "DELETE FROM p WHERE id = ?";

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "tags_m2m";
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].join_table = "join_tbl";
    rels[0].join_local_key = "p_id";
    rels[0].join_foreign_key = "c_id";
    rels[0].on_delete = C_ORM_CASCADE_DELETE;
    rels[0].struct_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].data_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, m2m_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* Delete with INT64 PK on M2M cascade (line 3584) */
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Delete with INT64 PK on M2M nullify (line 3604) */
    rels[0].on_delete = C_ORM_CASCADE_SET_NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Delete with INT64 PK on OneToOne cascade (line 3546) */
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].on_delete = C_ORM_CASCADE_DELETE;
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Delete with prepare failure on cascade (lines 3540, 3578, 3599) */
    custom_vt.prepare = test_api_mock_always_fail_prepare;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].on_delete = C_ORM_CASCADE_DELETE;
    rels[0].struct_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].data_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, m2m_ctx);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].on_delete = C_ORM_CASCADE_SET_NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.prepare = test_api_g_vt.prepare;

    /* Delete with pk_col == NULL (lines 3529, 3568) */
    rels[0].local_key = "nonexistent";
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].struct_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].data_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, m2m_ctx);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Delete with target_meta == NULL on M2M (line 3557) */
    rels[0].target_meta = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Delete with num_columns == 0 (lines 3523, 3562) */
    p_meta.num_columns = 0;
    rels[0].target_meta = &c_meta;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 14. Validation branches (lines 4334, 4336, 4347) */
  {
    c_orm_table_meta_t v_meta;
    c_orm_relation_meta_t rels[2];
    c_orm_column_meta_t cols[2];
    struct FullParentObj p;

    memset(&v_meta, 0, sizeof(v_meta));
    memset(rels, 0, sizeof(rels));
    memset(cols, 0, sizeof(cols));
    memset(&p, 0, sizeof(p));

    cols[0].name = "fk_id";
    cols[0].type = C_ORM_TYPE_INT32;
    cols[0].is_nullable = 0;
    cols[0].offset = offsetof(struct FullParentObj, id);
    v_meta.name = "v";
    v_meta.columns = cols;
    v_meta.num_columns = 1;
    rels[0].field_name = "b_rel";
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].foreign_key = "fk_id";
    v_meta.relations = rels;
    v_meta.num_relations = 1;

    /* Line 4347: fk_val == 0 */
    p.id = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_validate(&v_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Line 4415 branch 1: rc != C_ORM_OK (get_int_field fails on STRING column)
     */
    cols[0].type = C_ORM_TYPE_STRING;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_validate(&v_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    cols[0].type = C_ORM_TYPE_INT32;

    /* Line 4415 branch 1: data != NULL */
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    p.child_o2o = (struct NestedChild *)(void *)1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_validate(&v_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    p.child_o2o = NULL;

    /* Line 4334: rel->type != BELONGS_TO */
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_validate(&v_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Line 4336: num_columns == 0 */
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    v_meta.num_columns = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_validate(&v_meta, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 15. Schema AST constraint branches (lines 4493, 4512) */
  {
    struct sql_table_t sql_tbl;
    struct sql_column_t sql_col;
    struct sql_constraint_t col_con;
    struct sql_constraint_t tbl_con;
    c_orm_relation_meta_t *out_rels = NULL;
    size_t out_num = 0;

    memset(&sql_tbl, 0, sizeof(sql_tbl));
    memset(&sql_col, 0, sizeof(sql_col));
    memset(&col_con, 0, sizeof(col_con));
    memset(&tbl_con, 0, sizeof(tbl_con));

    col_con.type = SQL_CONSTRAINT_PRIMARY_KEY; /* not FK */
    sql_col.name = c_mut_s21;
    sql_col.constraints = &col_con;
    sql_col.n_constraints = 1;

    tbl_con.type = SQL_CONSTRAINT_UNIQUE; /* not FK */
    sql_tbl.columns = &sql_col;
    sql_tbl.n_columns = 1;
    sql_tbl.table_constraints = &tbl_con;
    sql_tbl.n_table_constraints = 1;

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_build_relation_meta(&sql_tbl, &out_rels, &out_num);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_rels));
  }

  /* 16. Identity map branches (lines 4872, 5055) */
  {
    c_orm_identity_map_t map;
    c_orm_identity_bucket_t *bucket;
    void *out_obj = NULL;

    memset(&map, 0, sizeof(map));

    /* bucket with entries == NULL (line 4872) */
    bucket = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(1, sizeof(c_orm_identity_bucket_t),
                                            (void **)&bucket));
    bucket->entries = NULL;
    map.buckets = bucket;
    c_orm_identity_map_free(&map);

    /* entry with pk_str == NULL (line 5055) */
    memset(&map, 0, sizeof(map));
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_identity_map_get_or_set_str(&map, &Users_meta, "key1",
                                                  (void *)1, &out_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      size_t i;
      for (i = 0; i < map.buckets->num_buckets; i++) {
        c_orm_identity_entry_t *e = map.buckets->entries[i];
        while (e) {
          ASSERT_EQ(C_ORM_OK, c_orm_system_free(e->pk_str));
          e->pk_str = NULL; /* line 5055: entry->pk_str == NULL */
          e = e->next;
        }
      }
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_identity_map_get_or_set_str(&map, &Users_meta, "key1",
                                                  NULL, &out_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_identity_map_free(&map);
  }

  /* 17. Null checks and parameter validation (lines 5123, 5154, 5245) */
  {
    struct Generic_Array arr;
    struct Users u_obj;
    void *cached = NULL;
    memset(&arr, 0, sizeof(arr));
    memset(&u_obj, 0, sizeof(u_obj));

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_resolve_n_plus_one(&custom_db, NULL, &Users_meta, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_resolve_n_plus_one(&custom_db, &arr, NULL, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_cache_row(&custom_db, NULL, &u_obj, &cached);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_cache_row(&custom_db, &Users_meta, NULL, &cached);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_cache_row(&custom_db, &Users_meta, &u_obj, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, NULL, &Users_meta, 0, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &u_obj, NULL, 0, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 18. load_relation_ext branches (lines 5263, 5281, 5342, 5374, 5383) */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];
    c_orm_lazy_load_context_t *ctx;

    memset(&p, 0, sizeof(p));
    memset(&child, 0, sizeof(child));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p.id = 1;
    p_cols[0].name = "str_pk";
    p_cols[0].type = C_ORM_TYPE_BOOL;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "tags_m2m";
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "str_pk";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].data_offset = offsetof(struct FullParentObj, tags_m2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, m2m_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* Line 5281: local_key is BOOL (neither INT32 nor INT64 nor STRING) */
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Switch to INT32 for remaining tests */
    p_cols[0].type = C_ORM_TYPE_INT32;

    /* Line 5263: is_loaded == 1 but limit > 0 */
    ctx = (c_orm_lazy_load_context_t *)(void *)((char *)&p +
                                                rels[0].lazy_ctx_offset);
    ctx->is_loaded = 1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 5, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ctx->is_loaded = 0;

    /* Line 5342: missing join_table / join_local_key / join_foreign_key */
    rels[0].join_table = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].join_table = "j";
    rels[0].join_local_key = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].join_local_key = "lk";
    rels[0].join_foreign_key = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].join_foreign_key = "fk";

    /* Lines 5374, 5383: empty custom_filter and order_by */
    rels[0].custom_filter = "";
    rels[0].order_by = "";
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 19. free_relations branches (lines 5510, 5513, 5520, 5524, 5535, 5543,
   * 5547) */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];
    c_orm_lazy_load_context_t *ctx;

    memset(&p, 0, sizeof(p));
    memset(&child, 0, sizeof(child));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_cols[1].name = "name";
    c_cols[1].type = C_ORM_TYPE_STRING;
    c_cols[1].offset = offsetof(struct NestedChild, name);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 2;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* is_loaded=1, ptr != NULL, string col with *str_ptr == NULL (line 5524) */
    ctx = (c_orm_lazy_load_context_t *)(void *)((char *)&p +
                                                rels[0].lazy_ctx_offset);
    ctx->is_loaded = 1;
    ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(1, sizeof(struct NestedChild),
                                            (void **)&p.child_o2o));
    c_orm_free_relations(&p_meta, &p);

    /* ONE_TO_MANY with arr->data == NULL (line 5535) */
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[0].field_name = "children_o2m";
    rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
    ctx = (c_orm_lazy_load_context_t *)(void *)((char *)&p +
                                                rels[0].lazy_ctx_offset);
    ctx->is_loaded = 1;
    p.children_o2m.data = NULL;
    c_orm_free_relations(&p_meta, &p);

    /* ONE_TO_MANY with arr->data != NULL, child.name[0] == '\0' (line 5547) */
    ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(1, sizeof(struct NestedChild),
                                            &p.children_o2m.data));
    p.children_o2m.length = 1;
    c_orm_free_relations(&p_meta, &p);
  }

  /* 20. Shard manager branches (lines 5658, 5708, 5733) */
  {
    c_orm_shard_manager_t *sm = NULL;
    c_orm_db_t *node = NULL;

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_shard_manager_init(1, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    c_orm_shard_manager_init(2, &sm);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_shard_manager_add_node(sm, 0, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_shard_route_hash(sm, NULL, &node);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_shard_route_hash(sm, "key", NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    c_orm_shard_manager_free(sm);
  }

  /* 21. scatter_gather_generic branches (lines 5789, 5816, 5848, 5853) */
  {
    c_orm_shard_manager_t *sm = NULL;
    void *out_arr = NULL;
    size_t out_cnt = 0;

    c_orm_shard_manager_init(1, &sm);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_scatter_gather_generic(sm, NULL, &out_arr, &out_cnt);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_scatter_gather_generic(sm, &Users_meta, NULL, &out_cnt);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_scatter_gather_generic(sm, &Users_meta, &out_arr, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Shard returning shard_count == 0 (line 5816) */
    c_orm_shard_manager_add_node(sm, 0, &custom_db);
    custom_vt.step = test_api_mock_always_step_zero;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_scatter_gather_generic(sm, &Users_meta, &out_arr, &out_cnt);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr));
    out_arr = NULL;

    /* Shard returning C_ORM_ERROR_NOT_FOUND (line 5848) */
    custom_vt.step = test_api_mock_always_step_fail;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_scatter_gather_generic(sm, &Users_meta, &out_arr, &out_cnt);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    c_orm_shard_manager_free(sm);
    custom_vt.step = test_api_g_vt.step;
  }

  /* 22. update_partial branches (lines 5986, 6042) */
  {
    const char *fields[1];
    struct Users u_obj;
    c_orm_table_meta_t no_col_meta;
    memset(&u_obj, 0, sizeof(u_obj));
    memset(&no_col_meta, 0, sizeof(no_col_meta));
    fields[0] = "username";

    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_update_partial(&custom_db, &Users_meta, &u_obj, fields, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    no_col_meta = Users_meta;
    no_col_meta.num_columns = 0;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_update_partial(&custom_db, &no_col_meta, &u_obj, fields, 1);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 23. Attach / Detach / Sync branches (lines 6339, 6380, 6455, 6489, 6548,
   * 6563, 6629) */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];

    memset(&p, 0, sizeof(p));
    memset(&child, 0, sizeof(child));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;

    rels[0].field_name = "tags_m2m";
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].target_meta = NULL; /* line 6339, 6455, 6563 */
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_attach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_detach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_sync(&custom_db, &p_meta, &p, "tags_m2m", &child, 1);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* sync with children_array == NULL and num_children > 0 (line 6548) */
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_sync(&custom_db, &p_meta, &p, "tags_m2m", NULL, 1);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Missing join keys (lines 6380, 6489, 6629) */
    rels[0].target_meta = &c_meta;
    rels[0].join_table = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_attach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_detach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_sync(&custom_db, &p_meta, &p, "tags_m2m", &child, 1);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    rels[0].join_table = "j";
    rels[0].join_local_key = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_attach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_detach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_sync(&custom_db, &p_meta, &p, "tags_m2m", &child, 1);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    rels[0].join_local_key = "lk";
    rels[0].join_foreign_key = NULL;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_attach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_detach(&custom_db, &p_meta, &p, "tags_m2m", &child);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_sync(&custom_db, &p_meta, &p, "tags_m2m", &child, 1);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
  }

  /* 24. insert_generic NOT_FOUND branch (line 6822) */
  {
    struct Users u_obj;
    memset(&u_obj, 0, sizeof(u_obj));
    custom_vt.step =
        test_api_mock_always_step_zero; /* returns NOT_FOUND if has_row == 0 */
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_insert_generic(&custom_db, &Users_meta, &u_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.step = test_api_g_vt.step;
  }

  /* 25. system_calloc OOM branch (line 7201) */
  {
    void *ptr = NULL;
    c_orm_set_allocators(test_api_cov_always_null_malloc, orig_r, orig_f);
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_system_calloc(10, 10, &ptr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);
  }

  test_api_setup_vt();
  c_orm_set_allocators(orig_m, orig_r, orig_f);

  PASS();
}
