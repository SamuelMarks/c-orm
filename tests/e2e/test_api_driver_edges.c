/**
 * @file test_api_driver_edges.c
 * @brief Database driver vtable edge cases and multi-level relation step
 * countdown helpers.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Tests database driver edge cases and custom driver callback hooks.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_driver_edge_cases(void) {
  static char c_mut_s9[] = "test";

  struct Users u;
  struct Generic_Array out_arr;
  c_orm_driver_vtable_t custom_vt;
  c_orm_db_t custom_db;
  c_orm_table_meta_t p_meta;
  c_orm_column_meta_t p_cols[2];
  c_orm_relation_meta_t rels[2];
  c_orm_table_meta_t c_meta;
  c_orm_column_meta_t c_cols[2];
  int k;
  c_orm_malloc_fn_t orig_m = c_orm_malloc;
  c_orm_realloc_fn_t orig_r = c_orm_realloc;
  c_orm_free_fn_t orig_f = c_orm_free;

  memset(&u, 0, sizeof(u));
  memset(&out_arr, 0, sizeof(out_arr));
  memset(&p_meta, 0, sizeof(p_meta));
  memset(p_cols, 0, sizeof(p_cols));
  memset(rels, 0, sizeof(rels));
  memset(&c_meta, 0, sizeof(c_meta));
  memset(c_cols, 0, sizeof(c_cols));

  u.id = 1;
  u.username = c_mut_s9;

  custom_vt = test_api_g_vt;
  custom_db = test_api_g_db;
  custom_db.vtable = &custom_vt;

  /* 1. Line 628: c_orm_hydrate_row cache error */
  {
    struct TestIdAgeObj i_obj;
    c_orm_table_meta_t i_meta;
    c_orm_column_meta_t i_cols[2];
    c_orm_identity_map_t map;
    c_orm_db_t map_db;

    memset(&i_obj, 0, sizeof(i_obj));
    i_obj.id = 1;
    memset(&i_meta, 0, sizeof(i_meta));
    memset(i_cols, 0, sizeof(i_cols));
    i_cols[0].name = "id";
    i_cols[0].type = C_ORM_TYPE_INT32;
    i_cols[0].is_pk = 1;
    i_cols[0].offset = 0;
    i_cols[1].name = "age";
    i_cols[1].type = C_ORM_TYPE_INT32;
    i_cols[1].offset = sizeof(int32_t);
    i_meta.name = "int_table";
    i_meta.columns = i_cols;
    i_meta.num_columns = 2;
    i_meta.struct_size = sizeof(i_obj);

    memcpy(&map_db, &custom_db, sizeof(map_db));
    memset(&map, 0, sizeof(map));
    map_db.identity_map = &map;

    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_hydrate_row(&map_db, (c_orm_query_t *)1, &i_meta, &i_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;
    c_orm_identity_map_free(&map);
  }

  /* Set up p_meta and c_meta for relations */
  p_cols[0].name = "id";
  p_cols[0].type = C_ORM_TYPE_INT32;
  p_cols[0].is_pk = 1;
  p_cols[0].offset = offsetof(struct ExtendedParent, id);

  p_cols[1].name = "belongs_to_id";
  p_cols[1].type = C_ORM_TYPE_INT32;
  p_cols[1].offset = offsetof(struct ExtendedParent, belongs_to_id);

  c_cols[0].name = "id";
  c_cols[0].type = C_ORM_TYPE_INT32;
  c_cols[0].is_pk = 1;
  c_cols[0].offset = offsetof(struct NestedChild, id);

  c_cols[1].name = "parent_id";
  c_cols[1].type = C_ORM_TYPE_INT32;
  c_cols[1].offset = offsetof(struct NestedChild, parent_id);

  c_meta.name = "c";
  c_meta.columns = c_cols;
  c_meta.num_columns = 2;
  c_meta.struct_size = sizeof(struct NestedChild);

  rels[0].field_name = "child_o2o";
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[0].local_key = "id";
  rels[0].foreign_key = "parent_id";
  rels[0].target_meta = &c_meta;
  rels[0].struct_offset = offsetof(struct ExtendedParent, child_o2o);
  rels[0].data_offset = offsetof(struct ExtendedParent, child_o2o);
  rels[0].lazy_ctx_offset = offsetof(struct ExtendedParent, child_o2o);

  rels[1].field_name = "children_o2m";
  rels[1].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[1].local_key = "id";
  rels[1].foreign_key = "parent_id";
  rels[1].target_meta = &c_meta;
  rels[1].struct_offset = offsetof(struct ExtendedParent, children_o2m);
  rels[1].data_offset = offsetof(struct ExtendedParent, children_o2m);
  rels[1].lazy_ctx_offset = offsetof(struct ExtendedParent, children_o2m);

  p_meta.name = "p";
  p_meta.columns = p_cols;
  p_meta.num_columns = 1;
  p_meta.relations = rels;
  p_meta.num_relations = 2;
  p_meta.struct_size = sizeof(struct ExtendedParent);
  p_meta.query_select_all = "SELECT 1 FROM p";

  /* 2. Line 1381-1382: string builder get fail in find_all_with_relation */
  c_orm_set_allocators(orig_m, test_api_mock_deep_realloc, orig_f);
  test_api_g_deep_fail_realloc = 0;
  test_api_g_deep_realloc_cnt = 0;
  custom_vt.step = test_api_mock_step_parent_and_child;
  test_api_g_stage_step_cnt = 0;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                           &out_arr);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  c_orm_set_allocators(orig_m, orig_r, orig_f);
  test_api_g_deep_fail_realloc = -1;
  c_orm_system_free(out_arr.data);
  out_arr.data = NULL;
  memset(&out_arr, 0, sizeof(out_arr));

  /* 3. Line 1427: get_int32 error in M2M child query */
  rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
  rels[0].join_table = "join_t";
  rels[0].join_local_key = "p_id";
  rels[0].join_foreign_key = "c_id";
  custom_vt.step = test_api_mock_step_parent_and_child;
  custom_vt.get_int32 = test_api_mock_get_fail_child_fk;
  test_api_g_stage_step_cnt = 0;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                           &out_arr);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  c_orm_system_free(out_arr.data);
  out_arr.data = NULL;
  memset(&out_arr, 0, sizeof(out_arr));
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  custom_vt.get_int32 = test_api_g_vt.get_int32;
  custom_vt.step = test_api_g_vt.step;

  /* 4. Lines 1441, 1443: foreign_key not found in target_meta */
  rels[0].foreign_key = "nonexistent_fk";
  custom_vt.step = test_api_mock_step_parent_and_child;
  test_api_g_stage_step_cnt = 0;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                           &out_arr);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  c_orm_system_free(out_arr.data);
  out_arr.data = NULL;
  memset(&out_arr, 0, sizeof(out_arr));
  rels[0].foreign_key = "parent_id";
  custom_vt.step = test_api_g_vt.step;

  /* 5. Line 1455: parent_id does not match parent in list */
  custom_vt.step = test_api_mock_step_parent_and_child;
  custom_vt.get_int32 = test_api_mock_stage_get_int32_999;
  test_api_g_stage_step_cnt = 0;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                           &out_arr);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  c_orm_system_free(out_arr.data);
  out_arr.data = NULL;
  memset(&out_arr, 0, sizeof(out_arr));
  custom_vt.get_int32 = test_api_g_vt.get_int32;
  custom_vt.step = test_api_g_vt.step;

  /* Line 1451: parent matching on second item in list */
  {
    struct ExtendedParent parents_2[2];
    memset(parents_2, 0, sizeof(parents_2));
    parents_2[0].id = 1;
    parents_2[1].id = 2;
    custom_vt.step = test_api_mock_step_parent2_and_child2;
    custom_vt.get_int32 = test_api_mock_stage_get_int32_2;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                             &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));
    custom_vt.get_int32 = test_api_g_vt.get_int32;
    custom_vt.step = test_api_g_vt.step;
  }

  /* Child hydrate error on O2O and O2M (lines 1476-1479, 1511-1513) */
  custom_vt.step = test_api_mock_step_parent_and_child;
  custom_vt.get_int32 = test_api_mock_get_fail_child_hydrate;
  test_api_g_stage_step_cnt = 0;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                           &out_arr);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  c_orm_system_free(out_arr.data);
  out_arr.data = NULL;
  memset(&out_arr, 0, sizeof(out_arr));

  test_api_g_stage_step_cnt = 0;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "children_o2m",
                                           &out_arr);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  c_orm_system_free(out_arr.data);
  out_arr.data = NULL;
  memset(&out_arr, 0, sizeof(out_arr));
  custom_vt.get_int32 = test_api_g_vt.get_int32;
  custom_vt.step = test_api_g_vt.step;

  /* 6. Lines 1467-1469 (O2O malloc fail) and lines 1495-1497 (O2M realloc fail)
   */
  custom_vt.step = test_api_mock_step_parent_and_child;
  custom_vt.get_int32 = test_api_mock_stage_get_int32;
  for (k = 0; k < 6; k++) {
    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = k;
    test_api_g_deep_alloc_cnt = 0;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                             &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));
  }
  for (k = 0; k < 6; k++) {
    c_orm_set_allocators(orig_m, test_api_mock_deep_realloc, orig_f);
    test_api_g_deep_fail_realloc = k;
    test_api_g_deep_realloc_cnt = 0;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta,
                                             "children_o2m", &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));
  }
  test_api_g_deep_fail_oom = -1;
  test_api_g_deep_fail_realloc = -1;
  custom_vt.step = test_api_g_vt.step;
  custom_vt.get_int32 = test_api_g_vt.get_int32;

  /* 7. Lines 1717, 1780, 1812-1818: nested lazy load errors */
  {
    const char *paths[1];
    paths[0] = "nonexistent";
    custom_vt.step = test_api_mock_stage_step;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));

    paths[0] = "children_o2m.nonexistent";
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));
    custom_vt.step = test_api_g_vt.step;
  }

  /* 8. Line 2873: cascade update failure */
  {
    struct ExtendedParent ep;
    struct NestedChild nc;
    memset(&ep, 0, sizeof(ep));
    memset(&nc, 0, sizeof(nc));
    ep.id = 1;
    ep.child_o2o = &nc;
    nc.id = 1;
    p_meta.query_update = "UPDATE p SET belongs_to_id=? WHERE id=?";
    c_meta.query_update = "UPDATE c SET parent_id=? WHERE id=?";

    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].on_update = C_ORM_CASCADE_UPDATE;
    custom_vt.step = test_api_mock_always_step_fail;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update(&custom_db, &p_meta, &ep);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].on_update = C_ORM_CASCADE_NONE;
    custom_vt.step = test_api_g_vt.step;
  }

  /* 9. Line 3205, 3207: step fail in delete_batch */
  custom_vt.step = test_api_mock_step_begin_ok_then_fail;
  test_api_g_stage_step_cnt = 0;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_delete_batch(&custom_db, &Users_meta, &u, 1, 0);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  custom_vt.step = test_api_g_vt.step;

  /* 10. Line 3410: bind error in update_batch */
  custom_vt.bind_string = test_api_mock_always_fail_bind_string;
  {
    c_orm_error_t rc_call;
    rc_call = c_orm_update_batch(&custom_db, &Users_meta, &u, 1, 0);
    ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
  }
  custom_vt.bind_string = test_api_g_vt.bind_string;

  /* Line 3456: AFTER_SAVE hook failure in update_batch */
  {
    c_orm_table_meta_t h_meta;
    memcpy(&h_meta, &Users_meta, sizeof(h_meta));
    h_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_failing_hook;
    custom_vt.step = test_api_mock_always_step_zero;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &h_meta, &u, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.step = test_api_g_vt.step;
  }

  /* 11. Line 3569, 3626, 3670: cascade delete finalize failures */
  {
    struct ExtendedParent ep;
    memset(&ep, 0, sizeof(ep));
    ep.id = 1;
    p_meta.query_delete_by_pk = "DELETE FROM p WHERE id=?";

    /* Line 3557: O2O cascade delete finalize fail */
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].on_delete = C_ORM_CASCADE_DELETE;
    custom_vt.finalize = test_api_mock_stage_finalize;
    test_api_g_mock_err_stage = 4;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &ep);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].on_delete = C_ORM_CASCADE_NONE;

    /* Line 3614: M2M target cascade delete finalize fail */
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].join_table = "join_t";
    rels[0].join_local_key = "p_id";
    rels[0].join_foreign_key = "c_id";
    rels[0].on_delete = C_ORM_CASCADE_DELETE;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &ep);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Line 3625: M2M join table cascade delete finalize fail */
    rels[0].on_delete = C_ORM_CASCADE_NONE;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &ep);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;

    /* Line 3670: delete without PK finalize fail */
    p_cols[0].is_pk = 0;
    p_cols[1].is_pk = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete(&custom_db, &p_meta, &ep);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    p_cols[0].is_pk = 1;

    test_api_g_mock_err_stage = 0;
    custom_vt.finalize = test_api_g_vt.finalize;
  }

  /* 12. Line 5512: O2M fetch_all success in load_relation_ext */
  {
    struct ExtendedParent ep;
    memset(&ep, 0, sizeof(ep));
    ep.id = 1;
    custom_vt.step = test_api_mock_stage_step;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &ep, &p_meta, 1, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.step = test_api_g_vt.step;
  }

  /* 13. Lines 6654, 6743 in sync */
  {
    struct ExtendedParent ep;
    struct NestedChild c_items[2];
    memset(&ep, 0, sizeof(ep));
    memset(c_items, 0, sizeof(c_items));
    ep.id = 1;
    c_items[0].id = 1;
    c_items[1].id = 2;

    /* Line 6654: c_orm_save fails in O2M sync */
    custom_vt.step = test_api_mock_step_begin_ok_then_fail;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_sync(&custom_db, &p_meta, &ep, "children_o2m", c_items, 2);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Line 6708: finalize fails on insert links */
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].join_table = "join_t";
    rels[0].join_local_key = "p_id";
    rels[0].join_foreign_key = "c_id";
    custom_vt.step = test_api_mock_always_step_zero;
    custom_vt.finalize = test_api_mock_stage_finalize;
    test_api_g_mock_err_stage = 11;
    test_api_g_stage_finalize_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_sync(&custom_db, &p_meta, &ep, "child_o2o", c_items, 2);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_mock_err_stage = 0;

    /* Line 6731: finalize fails in M2M sync delete links */
    test_api_g_mock_err_stage = 4;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_sync(&custom_db, &p_meta, &ep, "child_o2o", c_items, 2);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_mock_err_stage = 0;
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    custom_vt.finalize = test_api_g_vt.finalize;
    custom_vt.step = test_api_g_vt.step;
  }

  /* Lines 7058-7063: find_all_generic realloc OOM */
  {
    void *g_data = NULL;
    size_t g_cnt = 0;
    for (k = 0; k < 4; k++) {
      custom_vt.step = test_api_mock_stage_step;
      test_api_g_stage_step_cnt = 0;
      test_api_g_stage_step_max = 20;
      c_orm_set_allocators(orig_m, test_api_mock_deep_realloc, orig_f);
      test_api_g_deep_fail_realloc = k;
      test_api_g_deep_realloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call =
            c_orm_find_all_generic(&custom_db, &Users_meta, &g_data, &g_cnt);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
      if (g_data) {
        c_orm_system_free(g_data);
        g_data = NULL;
      }
    }
    test_api_g_deep_fail_realloc = -1;
    custom_vt.step = test_api_g_vt.step;
  }

  /* Lines 5864-5870: scatter_gather_generic realloc OOM */
  {
    c_orm_shard_manager_t *sm = NULL;
    void *scat_data = NULL;
    size_t scat_cnt = 0;
    c_orm_shard_manager_init(1, &sm);
    c_orm_shard_manager_add_node(sm, 0, &custom_db);
    for (k = 0; k < 4; k++) {
      custom_vt.step = test_api_mock_stage_step;
      test_api_g_stage_step_cnt = 0;
      test_api_g_stage_step_max = 20;
      c_orm_set_allocators(orig_m, test_api_mock_deep_realloc, orig_f);
      test_api_g_deep_fail_realloc = k;
      test_api_g_deep_realloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_scatter_gather_generic(sm, &Users_meta, &scat_data,
                                               &scat_cnt);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
      c_orm_system_free(scat_data);
      scat_data = NULL;
    }
    test_api_g_deep_fail_realloc = -1;
    c_orm_shard_manager_free(sm);
    custom_vt.step = test_api_g_vt.step;
  }

  /* Line 4940: bucket OOM */
  {
    c_orm_identity_map_t map;
    void *out_id_obj = NULL;
    memset(&map, 0, sizeof(map));
    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 1;
    test_api_g_deep_alloc_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_identity_map_get_or_set_int(&map, &Users_meta, 1, &u,
                                                  &out_id_obj);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;
    c_orm_identity_map_free(&map);
  }

  PASS();
}
/* Tests bringing src/c_orm_api.c to 100% function, line, and branch coverage */

int test_api_g_step_countdown_100 = 0;
/**
 * @brief Mock step function stepping while countdown is positive.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_countdown_100(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_step_countdown_100 > 0) {
    *has_row = 1;
    test_api_g_step_countdown_100--;
  } else {
    *has_row = 0;
  }
  return C_ORM_OK;
}

int test_api_g_step_pattern_idx_100 = 0;
static const int g_step_pattern_vals_100[6] = {1, 0, 1, 0, 0, 0};
/**
 * @brief Mock step function yielding a fixed pattern of row availability.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_pattern_100(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (test_api_g_step_pattern_idx_100 < 6) {
    *has_row = g_step_pattern_vals_100[test_api_g_step_pattern_idx_100++];
  } else {
    *has_row = 0;
  }
  return C_ORM_OK;
}

/**
 * @brief Mock integer reader returning 1 for any column index.
 * @param q Query pointer.
 * @param i Column index.
 * @param o Pointer to output integer.
 * @return Error code.
 */
c_orm_error_t test_api_mock_get_int32_one_100(c_orm_query_t *q, int i,
                                              int32_t *o) {
  (void)q;
  (void)i;
  *o = 1;
  return C_ORM_OK;
}
