/**
 * @file test_api_reflection_n1.c
 * @brief CRUD relation hooks, mock helper self-tests, field reflection, and N+1
 * resolver tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Unit test for test_crud_relations_and_hooks_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_crud_relations_and_hooks_coverage(void) {
  struct NestedParent p;
  struct NestedChild bt_child;
  struct NestedChild o2o_child;
  struct NestedChild o2m_items[2];
  c_orm_column_meta_t p_cols[3];
  c_orm_column_meta_t c_cols[3];
  c_orm_relation_meta_t rels[4];
  c_orm_table_meta_t p_meta;
  c_orm_table_meta_t c_meta;

  memset(&p, 0, sizeof(p));
  memset(&bt_child, 0, sizeof(bt_child));
  memset(&o2o_child, 0, sizeof(o2o_child));
  memset(o2m_items, 0, sizeof(o2m_items));

  p.id = 1;
  p.belongs_to_id = 10;
  p.belongs_to_child = &bt_child;
  p.o2o_child = &o2o_child;
  p.o2m_children.data = o2m_items;
  p.o2m_children.length = 2;
  p.o2m_children.capacity = 2;

  bt_child.id = 10;
  o2o_child.id = 20;
  o2m_items[0].id = 30;
  o2m_items[1].id = 31;

  memset(c_cols, 0, sizeof(c_cols));
  c_cols[0].name = "id";
  c_cols[0].type = C_ORM_TYPE_INT32;
  c_cols[0].offset = offsetof(struct NestedChild, id);
  c_cols[0].is_pk = 1;

  c_cols[1].name = "parent_id";
  c_cols[1].type = C_ORM_TYPE_INT32;
  c_cols[1].offset = offsetof(struct NestedChild, parent_id);

  c_cols[2].name = "name";
  c_cols[2].type = C_ORM_TYPE_STRING;
  c_cols[2].offset = offsetof(struct NestedChild, name);

  memset(&c_meta, 0, sizeof(c_meta));
  c_meta.name = "nested_children";
  c_meta.columns = c_cols;
  c_meta.num_columns = 3;
  c_meta.struct_size = sizeof(struct NestedChild);
  c_meta.query_insert = "INSERT INTO nested_children VALUES (?, ?, ?)";
  c_meta.query_update = "UPDATE nested_children SET parent_id=? WHERE id=?";
  c_meta.query_delete_by_pk = "DELETE FROM nested_children WHERE id=?";
  c_meta.query_select_by_pk = "SELECT * FROM nested_children WHERE id=?";

  memset(p_cols, 0, sizeof(p_cols));
  p_cols[0].name = "id";
  p_cols[0].type = C_ORM_TYPE_INT32;
  p_cols[0].offset = offsetof(struct NestedParent, id);
  p_cols[0].is_pk = 1;

  p_cols[1].name = "belongs_to_id";
  p_cols[1].type = C_ORM_TYPE_INT32;
  p_cols[1].offset = offsetof(struct NestedParent, belongs_to_id);
  p_cols[1].is_nullable = 0;

  p_cols[2].name = "name";
  p_cols[2].type = C_ORM_TYPE_STRING;
  p_cols[2].offset = offsetof(struct NestedParent, name);

  memset(rels, 0, sizeof(rels));
  /* 0: BELONGS_TO */
  rels[0].field_name = "belongs_to_child";
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  rels[0].local_key = "belongs_to_id";
  rels[0].foreign_key = "id";
  rels[0].data_offset = offsetof(struct NestedParent, belongs_to_child);
  rels[0].struct_offset = offsetof(struct NestedParent, belongs_to_child);
  rels[0].target_meta = &c_meta;
  rels[0].on_update = C_ORM_CASCADE_UPDATE;
  rels[0].on_delete = C_ORM_CASCADE_DELETE;

  /* 1: ONE_TO_ONE */
  rels[1].field_name = "o2o_child";
  rels[1].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[1].local_key = "id";
  rels[1].foreign_key = "parent_id";
  rels[1].data_offset = offsetof(struct NestedParent, o2o_child);
  rels[1].struct_offset = offsetof(struct NestedParent, o2o_child);
  rels[1].target_meta = &c_meta;
  rels[1].on_update = C_ORM_CASCADE_UPDATE;
  rels[1].on_delete = C_ORM_CASCADE_SET_NULL;

  /* 2: ONE_TO_MANY */
  rels[2].field_name = "o2m_children";
  rels[2].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[2].local_key = "id";
  rels[2].foreign_key = "parent_id";
  rels[2].data_offset = offsetof(struct NestedParent, o2m_children);
  rels[2].struct_offset = offsetof(struct NestedParent, o2m_children);
  rels[2].target_meta = &c_meta;
  rels[2].on_update = C_ORM_CASCADE_UPDATE;
  rels[2].on_delete = C_ORM_CASCADE_DELETE;

  /* 3: MANY_TO_MANY */
  rels[3].field_name = "m2m";
  rels[3].type = C_ORM_RELATION_MANY_TO_MANY;
  rels[3].local_key = "id";
  rels[3].foreign_key = "id";
  rels[3].join_table = "join_t";
  rels[3].join_local_key = "p_id";
  rels[3].join_foreign_key = "c_id";
  rels[3].target_meta = &c_meta;
  rels[3].on_delete = C_ORM_CASCADE_DELETE;

  memset(&p_meta, 0, sizeof(p_meta));
  p_meta.name = "nested_parents";
  p_meta.columns = p_cols;
  p_meta.num_columns = 3;
  p_meta.relations = rels;
  p_meta.num_relations = 4;
  p_meta.struct_size = sizeof(struct NestedParent);
  p_meta.query_insert = "INSERT INTO nested_parents VALUES (?, ?, ?)";
  p_meta.query_update = "UPDATE nested_parents SET belongs_to_id=? WHERE id=?";
  p_meta.query_delete_by_pk = "DELETE FROM nested_parents WHERE id=?";
  p_meta.query_select_by_pk = "SELECT * FROM nested_parents WHERE id=?";

  /* 1. Successful insert with all nested relations */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_insert(&test_api_g_db, &p_meta, &p));

  /* 2. Successful update with all nested cascading updates */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_update(&test_api_g_db, &p_meta, &p));

  /* 3. Successful delete with all cascading rules */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_delete(&test_api_g_db, &p_meta, &p));

  /* 4. Hooks failure testing in insert */
  p_meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = NULL;

  p_meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_INSERT] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_INSERT] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = NULL;

  p_meta.hooks[C_ORM_HOOK_BEFORE_UPDATE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_update(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_UPDATE] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_update(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = NULL;

  /* 5. Hooks failure testing in delete */
  p_meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_delete(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_DELETE] = test_api_dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_delete(&test_api_g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_DELETE] = NULL;

  /* 7. Required BelongsTo validation */
  p.belongs_to_child = NULL;
  p.belongs_to_id = 0;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_insert(&test_api_g_db, &p_meta, &p));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_update(&test_api_g_db, &p_meta, &p));

  PASS();
}

/**
 * @brief Unit test for test_api_helpers_full_coverage.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_helpers_full_coverage(void) {
  int32_t val32;
  volatile size_t volatile_huge_size = (size_t)-1;
  double vald;
  const char *str_val;
  void *out_data;
  size_t out_size;
  int has_row;
  int is_n;
  c_orm_error_t rc;

  val32 = 0;
  vald = 0.0;
  str_val = NULL;
  out_data = NULL;
  out_size = 0;
  has_row = 0;
  is_n = 0;

  /* 1. test_api_coverage.c mock helpers */
  rc = test_api_mock_get_int32_zero(NULL, 0, &val32);
  ASSERT_EQ(C_ORM_OK, rc);
  rc = test_api_mock_get_double_zero(NULL, 0, &vald);
  ASSERT_EQ(C_ORM_OK, rc);

  rc = test_api_mock_prefix_get_column_count(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
  rc = test_api_mock_prefix_get_column_name(NULL, 1, NULL);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
  str_val = NULL;
  rc = test_api_mock_prefix_get_column_name(NULL, 0, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT(str_val != NULL);
  ASSERT_STR_EQ("id", str_val);
  str_val = NULL;
  rc = test_api_mock_prefix_get_column_name(NULL, 999, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);

  rc = test_api_mock_encrypt_ok(NULL, volatile_huge_size, NULL, &out_data,
                                &out_size);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);

  test_api_g_step_pattern_len = 1;
  test_api_g_step_pattern_idx = 1;
  has_row = 1;
  test_api_mock_step(NULL, &has_row);
  ASSERT_EQ(0, has_row);
  test_api_g_step_pattern_len = 0;
  test_api_g_step_pattern_idx = 0;

  test_api_g_step_pattern_len = 1;
  test_api_g_step_pattern_idx = 1;
  has_row = 1;
  test_api_mock_step(NULL, &has_row);
  ASSERT_EQ(0, has_row);
  test_api_g_step_pattern_len = 0;
  test_api_g_step_pattern_idx = 0;

  /* 2. test_api_helpers.h mock callbacks */
  rc = test_api_mock_step_sequence(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_stage_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_parent2_and_child2(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_parent_and_child(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_fail_third(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_fail_on_second(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_fail_inside_loop(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_begin_ok_then_fail(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);

  test_api_g_stage_bind_cnt = 2;
  rc = test_api_mock_bind_fail_on_second(NULL, 1, 0);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_bind_fail_on_second(NULL, 0, 0);
  ASSERT_EQ(C_ORM_OK, rc);
  test_api_g_stage_bind_cnt = 0;

  /* Exercise mock_stage_bind_int64 without fail */
  test_api_g_mock_fail_pk_bind = 0;
  rc = test_api_mock_stage_bind_int64(NULL, 0, 0);
  ASSERT_EQ(C_ORM_OK, rc);

  /* Exercise mock_stage_get_int32 with g_mock_err_stage == 8 and i != 0 */
  test_api_g_mock_err_stage = 8;
  rc = test_api_mock_stage_get_int32(NULL, 1, &val32);
  ASSERT_EQ(C_ORM_OK, rc);
  test_api_g_mock_err_stage = 0;

  /* Exercise mock_deep_get_blob with g_deep_fail_get == 3 and i != 11 */
  {
    const void *const_out_data = NULL;
    test_api_g_deep_fail_get = 3;
    rc = test_api_mock_deep_get_blob(NULL, 10, &const_out_data, &out_size);
    ASSERT_EQ(C_ORM_OK, rc);
    test_api_g_deep_fail_get = -1;
  }

  out_data = NULL;
  out_size = 0;
  rc = test_api_mock_test_encrypt_hook_ok(NULL, volatile_huge_size, NULL,
                                          &out_data, &out_size);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
  rc = test_api_mock_test_encrypt_hook_ok("a", 1, NULL, &out_data, &out_size);
  ASSERT_EQ(C_ORM_OK, rc);
  c_orm_system_free(out_data);

  rc = test_api_mock_is_null_child_true(NULL, 2, &is_n);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_EQ(1, is_n);
  rc = test_api_mock_is_null_child_true(NULL, 0, &is_n);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_EQ(0, is_n);

  test_api_dummy_cov_expire_callback_100(NULL, NULL, NULL, NULL);
  out_data = (void *)1;
  ASSERT_EQ(C_ORM_ERROR_MEMORY, test_api_cov_always_null_malloc(10, &out_data));
  ASSERT_EQ(NULL, out_data);

  /* 3. test_api_hydration.h mock callbacks */
  rc = test_api_mock_prefix_col_name_ok(NULL, 1, NULL);
  ASSERT_EQ(C_ORM_OK, rc);
  str_val = NULL;
  rc = test_api_mock_prefix_col_name_ok(NULL, 0, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_STR_EQ("id", str_val);
  str_val = NULL;
  rc = test_api_mock_prefix_col_name_ok(NULL, 4, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_STR_EQ("child_is_flag", str_val);

  rc = test_api_mock_scatter_mixed_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_parent_only(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_rel_o2m(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_rel_o2o(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);

  /* 4. test_api_relations.h mock callbacks */
  rc = test_api_mock_is_null_child_check(NULL, 0, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  test_api_g_eager_fail_bind = 1;
  rc = test_api_mock_eager_bind_int32(NULL, 0, 0);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  test_api_g_eager_fail_bind = 0;
  rc = test_api_mock_eager_bind_int32(NULL, 0, 0);
  ASSERT_EQ(C_ORM_OK, rc);
  rc = test_api_mock_eager_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_sync_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  test_api_g_sync_fail_step = 1;
  has_row = 0;
  rc = test_api_mock_sync_step(NULL, &has_row);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  test_api_g_sync_fail_step = 0;
  has_row = 0;
  rc = test_api_mock_sync_step(NULL, &has_row);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_EQ(1, has_row);

  /* 5. test_api_transactions.h mock callbacks */
  rc = test_api_mock_step_countdown_100(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = test_api_mock_step_pattern_100(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  test_api_g_step_pattern_idx_100 = 6;
  has_row = 1;
  rc = test_api_mock_step_pattern_100(NULL, &has_row);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_EQ(0, has_row);

  PASS();
}

/**
 * @brief Custom hydrator callback used to verify `c_orm_hydrate_routed`.
 * @param out_struct Output `int32_t *` receiving hydrated `id`.
 * @param row Hydrated abstract row dictionary.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t mock_routed_hydrator(void *out_struct,
                                          const cdd_c_abstract_struct_t *row) {
  cdd_c_variant_t *v = NULL;
  c_orm_error_t rc = cdd_c_abstract_get(row, "id", &v);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *(int32_t *)out_struct = (int32_t)v->value.i_val;
  return C_ORM_OK;
}

/**
 * @brief After-delete hook counter callback for soft-delete verification.
 * @param obj Target object pointer.
 * @param user_data Database handle pointer.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_soft_after_delete_hook(void *obj, void *user_data) {
  (void)obj;
  (void)user_data;
  return C_ORM_OK;
}

/**
 * @brief Comprehensive branch and OOM test suite for reflection, JSON/dict
 * serialization, routed hydration, N+1 batch resolution, timestamp &
 * soft-delete hooks, and MySQL string escaping.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_reflection_hooks_and_n_plus_one(void) {
  static char c_mut_s24[] = "first";
  static char c_mut_s25[] = "second";
  static char c_mut_s26[] = "FIXVAL";
  static char c_mut_s27[] = "123.45";
  static char c_mut_s28[] = "not_num";
  static char c_mut_s29[] = "dyn_fixed";
  static char c_mut_s30[] = "oom";
  static char c_mut_s31[] = "item1";
  static char c_mut_s32[] = "P10";
  static char c_mut_s33[] = "P20";
  static char c_mut_s34[] = "P10";
  static char c_mut_s35[] = "P20";

  /** @brief Reflection test struct covering all column types. */
  struct ReflFull {
    /** @brief INT32 PK. */
    int32_t id;
    /** @brief INT64 value. */
    int64_t i64;
    /** @brief BOOL value. */
    unsigned char flag;
    /** @brief FLOAT value. */
    float flt;
    /** @brief DOUBLE value. */
    double dbl;
    /** @brief Heap string value. */
    char *str;
    /** @brief Fixed CHAR(7) buffer. */
    char fixed_ch[8];
    /** @brief Variable BLOB value. */
    c_orm_blob_t blob;
    /** @brief Exact DECIMAL value. */
    c_orm_decimal_t dec;
    /** @brief Nullable INT32 pointer. */
    int32_t *null_i32;
    /** @brief Unknown type placeholder. */
    int32_t unk;
  };
  /** @brief Lifecycle hook test row with timestamps and soft-delete columns. */
  struct LifecycleRow {
    /** @brief Primary key. */
    int32_t id;
    /** @brief Row name. */
    char *name;
    /** @brief Created timestamp string. */
    char *created_at;
    /** @brief Updated epoch timestamp. */
    int64_t updated_at;
    /** @brief Soft-delete timestamp string. */
    char *deleted_at;
    /** @brief Soft-delete epoch column alternative. */
    int64_t deleted_epoch;
    /** @brief Soft-delete boolean flag. */
    int32_t is_deleted;
  };
  /** @brief Child struct for N+1 batch resolution. */
  struct N1Child {
    /** @brief Child PK. */
    int32_t id;
    /** @brief Foreign key to parent. */
    int32_t parent_id;
    /** @brief String foreign key to parent. */
    char *parent_code;
    /** @brief Child title. */
    char *title;
  };
  /** @brief Child array container for N+1 batch resolution. */
  struct N1ChildArr {
    /** @brief Data pointer. */
    struct N1Child *data;
    /** @brief Length. */
    size_t length;
    /** @brief Capacity. */
    size_t capacity;
  };
  /** @brief ONE_TO_MANY children wrapper for N+1 batch resolution. */
  struct N1ChildrenWrap {
    /** @brief Children array container. */
    struct N1ChildArr data;
    /** @brief Lazy load context. */
    c_orm_lazy_load_context_t lazy_ctx;
  };
  /** @brief ONE_TO_ONE child wrapper for N+1 batch resolution. */
  struct N1SingleWrap {
    /** @brief Single child pointer. */
    struct N1Child *data;
    /** @brief Lazy load context. */
    c_orm_lazy_load_context_t lazy_ctx;
  };
  /** @brief Parent struct for N+1 batch resolution. */
  struct N1Parent {
    /** @brief Parent PK. */
    int32_t id;
    /** @brief Parent string key. */
    char *code;
    /** @brief ONE_TO_MANY children wrapper. */
    struct N1ChildrenWrap children;
    /** @brief ONE_TO_ONE child wrapper. */
    struct N1SingleWrap primary_child;
  };

  struct ReflFull obj;
  struct ReflFull out_obj;
  c_orm_column_meta_t rcols[11];
  c_orm_table_meta_t rmeta;
  cdd_c_variant_t var;
  cdd_c_abstract_struct_t dict;
  char *json_str = NULL;
  unsigned char raw_bytes[3] = {0xAA, 0xBB, 0xCC};
  int step;
  c_orm_malloc_fn_t orig_m = c_orm_malloc;
  c_orm_realloc_fn_t orig_r = c_orm_realloc;
  c_orm_free_fn_t orig_f = c_orm_free;

  memset(&obj, 0, sizeof(obj));
  memset(&out_obj, 0, sizeof(out_obj));
  memset(rcols, 0, sizeof(rcols));
  memset(&rmeta, 0, sizeof(rmeta));

  rcols[0].name = "id";
  rcols[0].type = C_ORM_TYPE_INT32;
  rcols[0].offset = offsetof(struct ReflFull, id);
  rcols[0].is_pk = 1;
  rcols[1].name = "i64";
  rcols[1].type = C_ORM_TYPE_INT64;
  rcols[1].offset = offsetof(struct ReflFull, i64);
  rcols[2].name = "flag";
  rcols[2].type = C_ORM_TYPE_BOOL;
  rcols[2].offset = offsetof(struct ReflFull, flag);
  rcols[3].name = "flt";
  rcols[3].type = C_ORM_TYPE_FLOAT;
  rcols[3].offset = offsetof(struct ReflFull, flt);
  rcols[4].name = "dbl";
  rcols[4].type = C_ORM_TYPE_DOUBLE;
  rcols[4].offset = offsetof(struct ReflFull, dbl);
  rcols[5].name = "str";
  rcols[5].type = C_ORM_TYPE_STRING;
  rcols[5].offset = offsetof(struct ReflFull, str);
  rcols[6].name = "fixed_ch";
  rcols[6].type = C_ORM_TYPE_CHAR_FIXED;
  rcols[6].offset = offsetof(struct ReflFull, fixed_ch);
  rcols[6].fixed_length = 7;
  rcols[7].name = "blob";
  rcols[7].type = C_ORM_TYPE_BLOB;
  rcols[7].offset = offsetof(struct ReflFull, blob);
  rcols[8].name = "dec";
  rcols[8].type = C_ORM_TYPE_DECIMAL;
  rcols[8].offset = offsetof(struct ReflFull, dec);
  rcols[9].name = "null_i32";
  rcols[9].type = C_ORM_TYPE_INT32;
  rcols[9].offset = offsetof(struct ReflFull, null_i32);
  rcols[9].is_nullable = 1;
  rcols[10].name = "unk";
  rcols[10].type = C_ORM_TYPE_UNKNOWN;
  rcols[10].offset = offsetof(struct ReflFull, unk);

  rmeta.name = "refl_full";
  rmeta.columns = rcols;
  rmeta.num_columns = 11;
  rmeta.struct_size = sizeof(struct ReflFull);

  /* 1. Field reflection get/set across all types, nulls, overwrites, errors */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_get_field_value(NULL, &obj, "id", &var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_field_value(&rmeta, NULL, "id", &var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_field_value(&rmeta, &obj, NULL, &var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_field_value(&rmeta, &obj, "id", NULL));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_get_field_value(&rmeta, &obj, "missing", &var));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_set_field_value(NULL, &obj, "id", &var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_set_field_value(&rmeta, NULL, "id", &var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_set_field_value(&rmeta, &obj, NULL, &var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_set_field_value(&rmeta, &obj, "id", NULL));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_set_field_value(&rmeta, &obj, "missing", &var));

  /* Null initial states for string, blob, nullable scalar, unknown */
  ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&rmeta, &obj, "str", &var));
  ASSERT_EQ(CDD_C_VARIANT_TYPE_NULL, var.type);
  ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&rmeta, &obj, "blob", &var));
  ASSERT_EQ(CDD_C_VARIANT_TYPE_NULL, var.type);
  ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&rmeta, &obj, "null_i32", &var));
  ASSERT_EQ(CDD_C_VARIANT_TYPE_NULL, var.type);
  ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&rmeta, &obj, "unk", &var));
  ASSERT_EQ(CDD_C_VARIANT_TYPE_NULL, var.type);

  /* Set non-nullable to NULL is a safe no-op */
  memset(&var, 0, sizeof(var));
  var.type = CDD_C_VARIANT_TYPE_NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "id", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "fixed_ch", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "str", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "blob", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "null_i32", &var));

  /* Populate all fields via set_field_value */
  var.type = CDD_C_VARIANT_TYPE_INT;
  var.value.i_val = 77;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "id", &var));
  var.value.i_val = 9001;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "i64", &var));
  var.value.i_val = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "flag", &var));
  var.value.i_val = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "flag", &var));
  var.value.i_val = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "flag", &var));
  var.value.i_val = 12;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "flt", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "dbl", &var));
  var.value.i_val = 55;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "null_i32", &var));
  var.value.i_val = 56;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "null_i32", &var));

  var.type = CDD_C_VARIANT_TYPE_FLOAT;
  var.value.f_val = 3.5;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "flt", &var));
  var.value.f_val = 6.25;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "dbl", &var));

  var.type = CDD_C_VARIANT_TYPE_STRING;
  var.value.s_val = c_mut_s24;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "str", &var));
  var.value.s_val = c_mut_s25;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "str", &var));
  var.value.s_val = c_mut_s26;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "fixed_ch", &var));
  var.value.s_val = c_mut_s27;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "dec", &var));

  var.type = CDD_C_VARIANT_TYPE_DECIMAL;
  ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("987.65", &var.value.d_val));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "dec", &var));

  var.type = CDD_C_VARIANT_TYPE_BLOB;
  var.value.b_val.data = raw_bytes;
  var.value.b_val.size = 3;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "blob", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "blob", &var));
  var.value.b_val.size = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "blob", &var));
  var.value.b_val.size = 3;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "blob", &var));

  /* Type mismatches across all setters */
  var.type = CDD_C_VARIANT_TYPE_INT;
  var.value.i_val = 1;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "fixed_ch", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "str", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "blob", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "dec", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "unk", &var));

  var.type = CDD_C_VARIANT_TYPE_STRING;
  var.value.s_val = NULL;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "fixed_ch", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "str", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "dec", &var));
  var.value.s_val = c_mut_s28;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "id", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "i64", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "flag", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "flt", &var));
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_set_field_value(&rmeta, &obj, "dbl", &var));

  /* 2. to_dict / from_dict / to_json / from_json round-trip + OOM */
  rmeta.num_columns = 10; /* exclude unk so from_dict round-trips all fields */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_to_dict(NULL, &obj, &dict));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_to_dict(&rmeta, NULL, &dict));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_to_dict(&rmeta, &obj, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_to_dict(&rmeta, &obj, &dict));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_from_dict(NULL, &dict, &out_obj));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_from_dict(&rmeta, NULL, &out_obj));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_from_dict(&rmeta, &dict, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_from_dict(&rmeta, &dict, &out_obj));
  ASSERT_EQ(77, out_obj.id);
  ASSERT_STR_EQ("second", out_obj.str);
  ASSERT_STR_EQ("FIXVAL", out_obj.fixed_ch);
  ASSERT_EQ(56, *out_obj.null_i32);
  c_orm_free_columns(&rmeta, &out_obj);

  /* Abstract JSON & typed JSON round-trip */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_abstract_to_json(&dict, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_abstract_to_json(&dict, &json_str));
  c_orm_system_free(json_str);
  json_str = NULL;
  /* Corrupt decimal precision to trigger cdd_c_abstract_struct_to_json error */
  dict.kvs[8].value.value.d_val.precision = 99;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_abstract_to_json(&dict, &json_str));
  cdd_c_abstract_struct_free(&dict);

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_abstract_from_json(NULL, &dict));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_abstract_from_json("NOT JSON", &dict));
  ASSERT_EQ(C_ORM_OK, c_orm_abstract_from_json("{\"id\":42}", &dict));
  cdd_c_abstract_struct_free(&dict);

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_to_json(NULL, &obj, &json_str));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_to_json(&rmeta, NULL, &json_str));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_to_json(&rmeta, &obj, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_to_json(&rmeta, &obj, &json_str));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_from_json(NULL, json_str, &out_obj));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_from_json(&rmeta, NULL, &out_obj));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_from_json(&rmeta, json_str, NULL));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_from_json(&rmeta, "INVALID_JSON", &out_obj));
  /* Note: JSON serializes decimal as string, blob as base64/null; test clean
   * subset */
  rmeta.num_columns = 7;
  ASSERT_EQ(C_ORM_OK, c_orm_from_json(&rmeta, json_str, &out_obj));
  ASSERT_EQ(77, out_obj.id);
  ASSERT_STR_EQ("second", out_obj.str);
  c_orm_free_columns(&rmeta, &out_obj);
  c_orm_system_free(json_str);
  json_str = NULL;

  /* Trigger from_dict error cleanup when a later column fails type check, plus
   * partial JSON missing keys */
  ASSERT_EQ(C_ORM_OK, c_orm_from_json(&rmeta, "{\"id\":11}", &out_obj));
  ASSERT_EQ(11, out_obj.id);
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_from_json(&rmeta, "{\"str\":\"alloc_first\",\"id\":\"bad\"}",
                            &out_obj));

  /* CHAR_FIXED with fixed_length == 0 fallthrough + blob data != NULL, size ==
   * 0 */
  rmeta.num_columns = 10;
  rcols[6].fixed_length = 0;
  rcols[6].offset = offsetof(struct ReflFull, str);
  ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&rmeta, &obj, "fixed_ch", &var));
  cdd_c_variant_free(&var);
  var.type = CDD_C_VARIANT_TYPE_STRING;
  var.value.s_val = c_mut_s29;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "fixed_ch", &var));
  rcols[6].fixed_length = 7;
  rcols[6].offset = offsetof(struct ReflFull, fixed_ch);
  {
    void *saved_bdata = obj.blob.data;
    size_t saved_bsz = obj.blob.size;
    obj.blob.data = raw_bytes;
    obj.blob.size = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&rmeta, &obj, "blob", &var));
    ASSERT_EQ(CDD_C_VARIANT_TYPE_NULL, var.type);
    obj.blob.data = saved_bdata;
    obj.blob.size = saved_bsz;
  }

  /* OOM sweep across to_json / get_field_value / set_field_value */
  rmeta.num_columns = 10;
  c_orm_set_allocators(test_api_mock_deep_malloc, test_api_mock_deep_realloc,
                       orig_f);
  for (step = 0; step < 25; ++step) {
    test_api_g_deep_fail_oom = step;
    test_api_g_deep_alloc_cnt = 0;
    if (c_orm_to_json(&rmeta, &obj, &json_str) == C_ORM_OK) {
      c_orm_system_free(json_str);
      json_str = NULL;
    }
  }
  {
    struct ReflFull oom_obj;
    memset(&oom_obj, 0, sizeof(oom_obj));
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    var.type = CDD_C_VARIANT_TYPE_STRING;
    var.value.s_val = c_mut_s30;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_set_field_value(&rmeta, &oom_obj, "str", &var));
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    var.type = CDD_C_VARIANT_TYPE_BLOB;
    var.value.b_val.data = raw_bytes;
    var.value.b_val.size = 3;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_set_field_value(&rmeta, &oom_obj, "blob", &var));
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    var.type = CDD_C_VARIANT_TYPE_INT;
    var.value.i_val = 9;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_set_field_value(&rmeta, &oom_obj, "null_i32", &var));
  }
  test_api_g_deep_fail_oom = -1;
  c_orm_set_allocators(orig_m, orig_r, orig_f);

  /* Set string, blob, and nullable back to NULL when non-NULL */
  var.type = CDD_C_VARIANT_TYPE_NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "str", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "blob", &var));
  ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&rmeta, &obj, "null_i32", &var));
  /* Also cover zero-value bool in get_field_value */
  obj.flag = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&rmeta, &obj, "flag", &var));
  ASSERT_EQ(0, (int)var.value.i_val);

  /* 3. c_orm_hydrate_routed, timestamp/soft-delete hooks, N+1, MySQL escape */
  {
    c_orm_db_t *sdb = NULL;
    c_orm_query_t *sq = NULL;
    int has_r = 0;
    int32_t routed_id = 0;
    cdd_c_hydrate_router_t router;
    cdd_c_abstract_struct_t fallback_row;

    ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &sdb));
    ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(
                            sdb, "CREATE TABLE rt (id INTEGER PRIMARY KEY)"));
    ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(sdb, "INSERT INTO rt VALUES (99)"));
    ASSERT_EQ(C_ORM_OK, sdb->vtable->prepare(sdb, "SELECT id FROM rt", &sq));
    ASSERT_EQ(C_ORM_OK, sdb->vtable->step(sq, &has_r));

    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_hydrate_routed(NULL, sq, 0, &routed_id));
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_hydrate_routed(sdb, NULL, 0, &routed_id));
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_hydrate_routed(sdb, sq, 0, NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_hydrate_routed(sdb, sq, 0, &fallback_row));
    cdd_c_abstract_struct_free(&fallback_row);

    ASSERT_EQ(C_ORM_OK, cdd_c_hydrate_router_init(&router));
    ASSERT_EQ(C_ORM_OK,
              cdd_c_hydrate_router_register(&router, (c_orm_uint64_t)0xBEEFUL,
                                            NULL, mock_routed_hydrator));
    sdb->hydrate_router = (struct CddCHydrateRouter *)&router;
    ASSERT_EQ(C_ORM_OK, c_orm_hydrate_routed(sdb, sq, (c_orm_uint64_t)0xBEEFUL,
                                             &routed_id));
    ASSERT_EQ(99, routed_id);
    {
      cdd_c_abstract_struct_t empty_row;
      ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_init(&empty_row));
      ASSERT_NEQ(C_ORM_OK, mock_routed_hydrator(&routed_id, &empty_row));
      ASSERT_EQ(C_ORM_OK, cdd_c_abstract_struct_free(&empty_row));
    }

    /* Simulate hydration error path in c_orm_hydrate_routed */
    c_orm_set_allocators(test_api_mock_deep_malloc, test_api_mock_deep_realloc,
                         orig_f);
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    ASSERT_EQ(
        C_ORM_ERROR_MEMORY,
        c_orm_hydrate_routed(sdb, sq, (c_orm_uint64_t)0xBEEFUL, &routed_id));
    test_api_g_deep_fail_oom = -1;
    c_orm_set_allocators(orig_m, orig_r, orig_f);

    cdd_c_hydrate_router_free(&router);
    ASSERT_EQ(C_ORM_OK, sdb->vtable->finalize(sq));

    /* Lifecycle timestamp & soft-delete hooks on live SQLite */
    {
      c_orm_column_meta_t lcols[7];
      c_orm_table_meta_t lmeta;
      struct LifecycleRow lrow;
      memset(lcols, 0, sizeof(lcols));
      memset(&lmeta, 0, sizeof(lmeta));
      memset(&lrow, 0, sizeof(lrow));

      lcols[0].name = "id";
      lcols[0].type = C_ORM_TYPE_INT32;
      lcols[0].offset = offsetof(struct LifecycleRow, id);
      lcols[0].is_pk = 1;
      lcols[1].name = "name";
      lcols[1].type = C_ORM_TYPE_STRING;
      lcols[1].offset = offsetof(struct LifecycleRow, name);
      lcols[2].name = "created_at";
      lcols[2].type = C_ORM_TYPE_STRING;
      lcols[2].offset = offsetof(struct LifecycleRow, created_at);
      lcols[3].name = "updated_at";
      lcols[3].type = C_ORM_TYPE_INT64;
      lcols[3].offset = offsetof(struct LifecycleRow, updated_at);
      lcols[4].name = "deleted_at";
      lcols[4].type = C_ORM_TYPE_STRING;
      lcols[4].offset = offsetof(struct LifecycleRow, deleted_at);
      lcols[5].name = "is_deleted";
      lcols[5].type = C_ORM_TYPE_INT32;
      lcols[5].offset = offsetof(struct LifecycleRow, is_deleted);

      lmeta.name = "lc_tbl";
      lmeta.columns = lcols;
      lmeta.num_columns = 6;
      lmeta.struct_size = sizeof(lrow);
      lmeta.query_insert =
          "INSERT INTO lc_tbl (id, name, created_at, updated_at, deleted_at, "
          "is_deleted) VALUES (?, ?, ?, ?, ?, ?)";
      lmeta.query_update =
          "UPDATE lc_tbl SET id=?, name=?, created_at=?, updated_at=?, "
          "deleted_at=?, is_deleted=? WHERE id=?";
      lmeta.query_delete_by_pk = "DELETE FROM lc_tbl WHERE id=?";

      ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(
                              sdb, "CREATE TABLE lc_tbl (id INTEGER PRIMARY "
                                   "KEY, name TEXT, created_at TEXT, "
                                   "updated_at INTEGER, deleted_at TEXT, "
                                   "is_deleted INTEGER)"));
      ASSERT_EQ(C_ORM_OK, c_orm_register_timestamp_hooks(&lmeta));
      ASSERT_EQ(C_ORM_OK, c_orm_register_soft_delete_hook(&lmeta));

      /* Validate hook error guards when invoked without active_hook_meta or obj
       */
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_INSERT](NULL, sdb));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_INSERT](&lrow, NULL));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_INSERT](&lrow, sdb));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_UPDATE](NULL, sdb));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_UPDATE](&lrow, NULL));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_UPDATE](&lrow, sdb));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_DELETE](NULL, sdb));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_DELETE](&lrow, NULL));
      ASSERT_EQ(C_ORM_ERROR_MEMORY,
                lmeta.hooks[C_ORM_HOOK_BEFORE_DELETE](&lrow, sdb));

      lrow.id = 1;
      lrow.name = c_mut_s31;
      ASSERT_EQ(C_ORM_OK, c_orm_insert(sdb, &lmeta, &lrow));
      ASSERT(lrow.created_at != NULL);
      ASSERT(lrow.updated_at > 0);
      ASSERT_EQ(C_ORM_OK, c_orm_update(sdb, &lmeta, &lrow));

      /* Soft delete without AFTER_DELETE, then with AFTER_DELETE, plus INT64
       * deleted_at */
      ASSERT_EQ(C_ORM_OK, c_orm_delete(sdb, &lmeta, &lrow));
      ASSERT(lrow.deleted_at != NULL);
      ASSERT_EQ(1, lrow.is_deleted);

      lmeta.hooks[C_ORM_HOOK_AFTER_DELETE] = mock_soft_after_delete_hook;
      ASSERT_EQ(C_ORM_OK, c_orm_delete(sdb, &lmeta, &lrow));

      /* OOM on timestamp / soft-delete string allocation */
      c_orm_set_allocators(test_api_mock_deep_malloc,
                           test_api_mock_deep_realloc, orig_f);
      test_api_g_deep_fail_oom = 0;
      test_api_g_deep_alloc_cnt = 0;
      ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(sdb, &lmeta, &lrow));
      test_api_g_deep_fail_oom = 0;
      test_api_g_deep_alloc_cnt = 0;
      ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(sdb, &lmeta, &lrow));
      test_api_g_deep_fail_oom = -1;
      c_orm_set_allocators(orig_m, orig_r, orig_f);

      c_orm_system_free(lrow.created_at);
      c_orm_system_free(lrow.deleted_at);

      /* Also cover INT64 deleted_at branch & updated_at-only register */
      lcols[2].name = "other_col";
      ASSERT_EQ(C_ORM_OK, c_orm_register_timestamp_hooks(&lmeta));
      lcols[4].name = "other_del";
      ASSERT_EQ(C_ORM_OK, c_orm_register_soft_delete_hook(&lmeta));
      lcols[4].name = "deleted_at";
      lcols[4].type = C_ORM_TYPE_INT64;
      lcols[4].offset = offsetof(struct LifecycleRow, deleted_epoch);
      lmeta.hooks[C_ORM_HOOK_AFTER_DELETE] = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_delete(sdb, &lmeta, &lrow));
      /* is_deleted error branch when is_deleted is STRING receiving INT */
      lcols[5].type = C_ORM_TYPE_STRING;
      lcols[5].offset = offsetof(struct LifecycleRow, name);
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, c_orm_delete(sdb, &lmeta, &lrow));
    }

    /* N+1 batch resolution: ONE_TO_MANY, ONE_TO_ONE, BELONGS_TO, string keys,
     * Postgres $N, and error paths */
    {
      c_orm_column_meta_t ccols[4];
      c_orm_column_meta_t pcols[2];
      c_orm_relation_meta_t prels[3];
      c_orm_table_meta_t cmeta;
      c_orm_table_meta_t pmeta;
      struct N1Parent parents[2];
      /** @brief Generic parent array container for N+1 resolution test. */
      struct N1ParentArr {
        /** @brief Parent array buffer. */
        void *data;
        /** @brief Parent count. */
        size_t length;
        /** @brief Parent capacity. */
        size_t capacity;
      } parr;

      memset(ccols, 0, sizeof(ccols));
      memset(pcols, 0, sizeof(pcols));
      memset(prels, 0, sizeof(prels));
      memset(&cmeta, 0, sizeof(cmeta));
      memset(&pmeta, 0, sizeof(pmeta));
      memset(parents, 0, sizeof(parents));

      ccols[0].name = "id";
      ccols[0].type = C_ORM_TYPE_INT32;
      ccols[0].offset = offsetof(struct N1Child, id);
      ccols[0].is_pk = 1;
      ccols[1].name = "parent_id";
      ccols[1].type = C_ORM_TYPE_INT32;
      ccols[1].offset = offsetof(struct N1Child, parent_id);
      ccols[2].name = "parent_code";
      ccols[2].type = C_ORM_TYPE_STRING;
      ccols[2].offset = offsetof(struct N1Child, parent_code);
      ccols[2].is_nullable = 1;
      ccols[3].name = "title";
      ccols[3].type = C_ORM_TYPE_STRING;
      ccols[3].offset = offsetof(struct N1Child, title);
      cmeta.name = "n1_child";
      cmeta.columns = ccols;
      cmeta.num_columns = 4;
      cmeta.struct_size = sizeof(struct N1Child);

      pcols[0].name = "id";
      pcols[0].type = C_ORM_TYPE_INT32;
      pcols[0].offset = offsetof(struct N1Parent, id);
      pcols[0].is_pk = 1;
      pcols[1].name = "code";
      pcols[1].type = C_ORM_TYPE_STRING;
      pcols[1].offset = offsetof(struct N1Parent, code);

      prels[0].field_name = "children";
      prels[0].type = C_ORM_RELATION_ONE_TO_MANY;
      prels[0].target_meta = &cmeta;
      prels[0].local_key = "id";
      prels[0].foreign_key = "parent_id";
      prels[0].struct_offset = offsetof(struct N1Parent, children);
      prels[0].data_offset = offsetof(struct N1Parent, children.data);
      prels[0].lazy_ctx_offset = offsetof(struct N1Parent, children.lazy_ctx);

      prels[1].field_name = "primary_child";
      prels[1].type = C_ORM_RELATION_ONE_TO_ONE;
      prels[1].target_meta = &cmeta;
      prels[1].local_key = "code";
      prels[1].foreign_key = "parent_code";
      prels[1].struct_offset = offsetof(struct N1Parent, primary_child);
      prels[1].data_offset = offsetof(struct N1Parent, primary_child.data);
      prels[1].lazy_ctx_offset =
          offsetof(struct N1Parent, primary_child.lazy_ctx);

      prels[2].field_name = "bt";
      prels[2].type = C_ORM_RELATION_BELONGS_TO;
      prels[2].target_meta = &cmeta;
      prels[2].local_key = "id";
      prels[2].foreign_key = "id";
      prels[2].struct_offset = offsetof(struct N1Parent, primary_child);
      prels[2].data_offset = offsetof(struct N1Parent, primary_child.data);
      prels[2].lazy_ctx_offset =
          offsetof(struct N1Parent, primary_child.lazy_ctx);

      pmeta.name = "n1_parent";
      pmeta.columns = pcols;
      pmeta.num_columns = 2;
      pmeta.struct_size = sizeof(struct N1Parent);
      pmeta.relations = prels;
      pmeta.num_relations = 3;

      ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(
                              sdb, "CREATE TABLE n1_child (id INTEGER PRIMARY "
                                   "KEY, parent_id INTEGER, parent_code TEXT, "
                                   "title TEXT)"));
      ASSERT_EQ(C_ORM_OK,
                c_orm_execute_raw(
                    sdb, "INSERT INTO n1_child VALUES (1, 10, 'P10', 'c1'), "
                         "(2, 10, 'P10', 'c2'), (3, 99, 'P99', 'unmatched'), "
                         "(4, 10, 'P10', 'c3'), (5, 10, '10', 'str10')"));

      parents[0].id = 10;
      parents[0].code = c_mut_s32;
      parents[1].id = 20;
      parents[1].code = NULL;

      /* Empty array & NULL data array return C_ORM_OK */
      parr.data = NULL;
      parr.length = 0;
      parr.capacity = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      parr.length = 1;
      ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));

      parr.data = parents;
      parr.length = 2;
      parr.capacity = 2;

      /* Missing target_meta, NULL local_key, missing local_key, NULL
       * foreign_key, oversized prefix */
      prels[0].target_meta = NULL;
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      prels[0].target_meta = &cmeta;
      prels[0].local_key = NULL;
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      prels[0].local_key = "no_such_key";
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      prels[0].local_key = "id";
      prels[0].foreign_key = NULL;
      ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
                c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      prels[0].foreign_key = "parent_id";

      /* ONE_TO_MANY resolution (4 children on parent[0] -> cap 0->2->4 &
       * in-cap append) */
      ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      ASSERT_EQ(4, (int)parents[0].children.data.length);
      ASSERT_EQ(0, (int)parents[1].children.data.length);

      /* Variant type mismatch branch (parent id INT vs child parent_code
       * STRING) */
      prels[1].local_key = "id";
      ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 1));
      prels[1].local_key = "code";

      /* ONE_TO_ONE resolution (with string key, NULL parent[1].code, &
       * duplicate child row) */
      parents[1].code = c_mut_s33;
      ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 1));
      ASSERT(parents[0].primary_child.data != NULL);
      /* Run again when primary_child.data is already populated */
      ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 1));
      c_orm_free_columns(&cmeta, parents[0].primary_child.data);
      c_orm_system_free(parents[0].primary_child.data);
      parents[0].primary_child.data = NULL;

      /* BELONGS_TO fallback loop (both error and success) */
      parents[0].primary_child.lazy_ctx.is_loaded = 0;
      parents[1].primary_child.lazy_ctx.is_loaded = 0;
      cmeta.name = "missing_n1_tbl";
      ASSERT_NEQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 2));
      cmeta.name = "n1_child";
      parents[0].primary_child.lazy_ctx.is_loaded = 0;
      parents[1].primary_child.lazy_ctx.is_loaded = 0;
      parents[0].id = 1;
      ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 2));
      ASSERT(parents[0].primary_child.data != NULL);
      c_orm_free_columns(&cmeta, parents[0].primary_child.data);
      c_orm_system_free(parents[0].primary_child.data);
      parents[0].primary_child.data = NULL;
      parents[0].id = 10;

      /* Bind error, step/hydrate error, and foreign_key missing on child meta
       */
      pcols[0].type = C_ORM_TYPE_UNKNOWN;
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
                c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      pcols[0].type = C_ORM_TYPE_INT32;

      ccols[1].name = "renamed_fk";
      c_orm_execute_raw(sdb,
                        "ALTER TABLE n1_child ADD COLUMN parent_id2 INTEGER");
      prels[0].foreign_key = "parent_id";
      ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
                c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      ccols[1].name = "parent_id";

      ccols[0].type = C_ORM_TYPE_UNKNOWN;
      ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
                c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0));
      ccols[0].type = C_ORM_TYPE_INT32;

      /* OOM sweep on c_orm_resolve_n_plus_one (ONE_TO_MANY, ONE_TO_ONE,
       * string_builder realloc, and array realloc) */
      c_orm_free_relations(&pmeta, &parents[0]);
      c_orm_free_relations(&pmeta, &parents[1]);
      memset(parents, 0, sizeof(parents));
      parents[0].id = 10;
      parents[0].code = c_mut_s34;
      parents[1].id = 20;
      parents[1].code = c_mut_s35;
      c_orm_set_allocators(test_api_mock_deep_malloc,
                           test_api_mock_deep_realloc, orig_f);
      for (step = 0; step < 18; ++step) {
        test_api_g_deep_fail_oom = step;
        test_api_g_deep_alloc_cnt = 0;
        c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0);
        c_orm_free_relations(&pmeta, &parents[0]);
        c_orm_free_relations(&pmeta, &parents[1]);
      }
      for (step = 0; step < 18; ++step) {
        test_api_g_deep_fail_oom = step;
        test_api_g_deep_alloc_cnt = 0;
        c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 1);
        c_orm_free_relations(&pmeta, &parents[0]);
        c_orm_free_relations(&pmeta, &parents[1]);
      }
      test_api_g_deep_fail_oom = -1;
      for (step = 0; step < 6; ++step) {
        test_api_g_deep_fail_realloc = step;
        test_api_g_deep_realloc_cnt = 0;
        c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0);
        c_orm_free_relations(&pmeta, &parents[0]);
        c_orm_free_relations(&pmeta, &parents[1]);
      }
      /* Force string_builder realloc failure at hdr, ", ", placeholder, and ")"
       */
      {
        char long_tbl[260];
        size_t lt;
        for (lt = 0; lt < 252; ++lt) {
          long_tbl[lt] = 't';
        }
        long_tbl[252] = '\0';
        for (lt = 215; lt <= 252; ++lt) {
          long_tbl[lt] = '\0';
          cmeta.name = long_tbl;
          for (step = 0; step < 4; ++step) {
            test_api_g_deep_fail_realloc = step;
            test_api_g_deep_realloc_cnt = 0;
            c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0);
          }
          long_tbl[lt] = 't';
        }
        cmeta.name = "n1_child";
      }
      test_api_g_deep_fail_realloc = -1;
      c_orm_set_allocators(orig_m, orig_r, orig_f);

      /* Non-INT/non-STRING key comparison (FLOAT) + step error + NULL
       * driver_name */
      {
        c_orm_db_t mdb = *sdb;
        c_orm_driver_vtable_t mvt = *sdb->vtable;
        float ten_f = 10.0f;
        pcols[0].type = C_ORM_TYPE_FLOAT;
        ccols[1].type = C_ORM_TYPE_FLOAT;
        memcpy(&parents[0].id, &ten_f, sizeof(float));
        c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0);
        c_orm_free_relations(&pmeta, &parents[0]);
        c_orm_free_relations(&pmeta, &parents[1]);
        parents[0].id = 10;
        pcols[0].type = C_ORM_TYPE_INT32;
        ccols[1].type = C_ORM_TYPE_INT32;

        mvt.step = test_api_mock_always_step_fail;
        mdb.vtable = &mvt;
        mdb.driver_name = NULL;
        ASSERT_NEQ(C_ORM_OK, c_orm_resolve_n_plus_one(&mdb, &parr, &pmeta, 0));
      }

      /* PostgreSQL dialect branch on resolve_n_plus_one & update_partial, plus
       * MySQL backslash escaping */
      {
        const char *saved_drv = sdb->driver_name;
        char esc[16];
        const char *pfields[1] = {"code"};
        sdb->driver_name = "mysql";
        ASSERT_EQ(C_ORM_OK,
                  c_orm_escape_string(sdb, "a\\b'c", esc, sizeof(esc)));
        ASSERT_STR_EQ("a\\\\b''c", esc);
        sdb->driver_name = "postgres";
        c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0);
        c_orm_free_relations(&pmeta, &parents[0]);
        c_orm_free_relations(&pmeta, &parents[1]);
        c_orm_update_partial(sdb, &pmeta, &parents[0], pfields, 1);
        sdb->driver_name = saved_drv;
      }
    }

    /* Extra cleanup & reflection coverage: nullable POINT/POLYGON NULL
     * hydration/bind/get/set, bad DECIMAL string set, identity_map JOIN nested
     * cache hit, finalize_cached error on find_by_id_decimal &
     * find_all_paginated, UUID crypto fail, iterator batch cleanup, and
     * load_relation_ext replacing existing struct */
    {
      /** @brief Local row struct exercising nullable spatial and decimal cols.
       */
      struct SpatialNullRow {
        /** @brief Primary key ID. */
        int32_t id;
        /** @brief Nullable spatial point. */
        c_orm_point_t pt;
        /** @brief Nullable spatial polygon. */
        c_orm_polygon_t poly;
        /** @brief Decimal column. */
        c_orm_decimal_t dec;
      } srow;
      /** @brief Local array container for SpatialNullRow pagination test. */
      struct SpatialNullArr {
        /** @brief Heap array pointer. */
        struct SpatialNullRow *data;
        /** @brief Populated element count. */
        size_t length;
        /** @brief Allocated element capacity. */
        size_t capacity;
      };
      c_orm_column_meta_t scols[4];
      c_orm_table_meta_t smeta;
      cdd_c_variant_t svar;
      char bad_dec_lit[] = "NOT_A_DEC";

      memset(scols, 0, sizeof(scols));
      memset(&smeta, 0, sizeof(smeta));
      scols[0].name = "id";
      scols[0].type = C_ORM_TYPE_INT32;
      scols[0].offset = offsetof(struct SpatialNullRow, id);
      scols[0].is_pk = true;
      scols[1].name = "pt";
      scols[1].type = C_ORM_TYPE_POINT;
      scols[1].offset = offsetof(struct SpatialNullRow, pt);
      scols[1].is_nullable = true;
      scols[2].name = "poly";
      scols[2].type = C_ORM_TYPE_POLYGON;
      scols[2].offset = offsetof(struct SpatialNullRow, poly);
      scols[2].is_nullable = true;
      scols[3].name = "dec";
      scols[3].type = C_ORM_TYPE_DECIMAL;
      scols[3].offset = offsetof(struct SpatialNullRow, dec);
      smeta.name = "sp_null_tbl";
      smeta.columns = scols;
      smeta.num_columns = 4;
      smeta.struct_size = sizeof(srow);
      smeta.query_select_all = "SELECT id, pt, poly, dec FROM sp_null_tbl";
      smeta.query_select_by_pk =
          "SELECT id, pt, poly, dec FROM sp_null_tbl WHERE id = ?";
      smeta.query_insert =
          "INSERT INTO sp_null_tbl (id, pt, poly, dec) VALUES (?, ?, ?, ?)";

      ASSERT_EQ(C_ORM_OK,
                c_orm_execute_raw(sdb, "CREATE TABLE sp_null_tbl (id INT "
                                       "PRIMARY KEY, pt BLOB, poly BLOB, dec "
                                       "TEXT);"));
      ASSERT_EQ(C_ORM_OK,
                c_orm_execute_raw(
                    sdb, "INSERT INTO sp_null_tbl VALUES (1, NULL, NULL, "
                         "'1.25');"));
      ASSERT_EQ(C_ORM_OK,
                c_orm_execute_raw(
                    sdb, "INSERT INTO sp_null_tbl VALUES (2, NULL, NULL, "
                         "'2.50');"));
      memset(&srow, 0, sizeof(srow));
      ASSERT_EQ(C_ORM_OK, c_orm_find_by_id_int32(sdb, &smeta, 1, &srow));
      ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(sizeof(c_orm_point_t),
                                               (void **)&srow.poly.points));
      srow.poly.num_points = 1;
      ASSERT_EQ(C_ORM_OK, c_orm_find_by_id_int32(sdb, &smeta, 1, &srow));
      ASSERT_EQ(NULL, srow.poly.points);

      srow.id = 3;
      ASSERT_EQ(C_ORM_OK, c_orm_insert(sdb, &smeta, &srow));
      ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&smeta, &srow, "pt", &svar));
      cdd_c_variant_free(&svar);
      ASSERT_EQ(C_ORM_OK, c_orm_get_field_value(&smeta, &srow, "poly", &svar));
      cdd_c_variant_free(&svar);
      svar.type = CDD_C_VARIANT_TYPE_NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&smeta, &srow, "pt", &svar));
      ASSERT_EQ(C_ORM_OK, c_orm_set_field_value(&smeta, &srow, "poly", &svar));
      svar.type = CDD_C_VARIANT_TYPE_STRING;
      svar.value.s_val = bad_dec_lit;
      ASSERT_NEQ(C_ORM_OK, c_orm_set_field_value(&smeta, &srow, "dec", &svar));

      /* find_by_id_decimal & find_all_paginated when finalize_cached fails */
      {
        c_orm_decimal_t dpk;
        struct SpatialNullArr sarr;
        c_orm_column_meta_t dcols[1];
        c_orm_table_meta_t dmeta;
        memset(dcols, 0, sizeof(dcols));
        memset(&dmeta, 0, sizeof(dmeta));
        dcols[0].name = "id";
        dcols[0].type = C_ORM_TYPE_INT32;
        dcols[0].offset = offsetof(struct SpatialNullRow, id);
        dcols[0].is_pk = true;
        dmeta.name = "sp_null_tbl";
        dmeta.columns = dcols;
        dmeta.num_columns = 1;
        dmeta.struct_size = sizeof(srow);
        dmeta.query_select_all = "SELECT id FROM sp_null_tbl";
        dmeta.query_select_by_pk = "SELECT id FROM sp_null_tbl WHERE dec = ?";
        ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("1.25", &dpk));
        test_api_g_mock_finalize_fail = 1;
        test_api_g_step_count = 0;
        test_api_g_step_max = 1;
        memset(&srow, 0, sizeof(srow));
        ASSERT_NEQ(C_ORM_OK, c_orm_find_by_id_decimal(&test_api_g_db, &dmeta,
                                                      &dpk, &srow));
        test_api_g_step_count = 0;
        test_api_g_step_max = 1;
        memset(&sarr, 0, sizeof(sarr));
        ASSERT_NEQ(C_ORM_OK, c_orm_find_all_paginated(&test_api_g_db, &dmeta,
                                                      &sarr, 5, 0));
        ASSERT_EQ(NULL, sarr.data);
        test_api_g_mock_finalize_fail = 0;
      }

#if defined(C_ORM_TEST_ALLOCATOR) && !defined(_WIN32) && !defined(_WIN64)
      /* api_calc_try_alloc_uuid when c_orm_uuid_v4 fails */
      {
        /** @brief Local string-PK row struct for UUID failure testing. */
        struct UuidFailRow {
          /** @brief Nullable UUID primary key string. */
          char *id;
        } urow;
        c_orm_column_meta_t ucol;
        c_orm_table_meta_t umeta;
        memset(&urow, 0, sizeof(urow));
        memset(&ucol, 0, sizeof(ucol));
        memset(&umeta, 0, sizeof(umeta));
        ucol.name = "id";
        ucol.type = C_ORM_TYPE_STRING;
        ucol.is_pk = true;
        umeta.name = "u_tbl";
        umeta.columns = &ucol;
        umeta.num_columns = 1;
        umeta.struct_size = sizeof(urow);
        umeta.query_insert = "INSERT INTO sp_null_tbl (dec) VALUES (?)";
        c_orm_mock_urandom_path = "/dev/null";
        ASSERT_EQ(C_ORM_OK, c_orm_insert(sdb, &umeta, &urow));
        c_orm_mock_urandom_path = NULL;
        ASSERT_EQ(NULL, urow.id);
      }
#endif

      /* Iterator batch partial rollback when 2nd row step fails */
      {
        struct c_orm_iterator *it = NULL;
        struct SpatialNullRow ibatch[2];
        size_t nf = 0;
        c_orm_column_meta_t icol;
        c_orm_table_meta_t imeta;
        memset(&icol, 0, sizeof(icol));
        memset(&imeta, 0, sizeof(imeta));
        icol.name = "id";
        icol.type = C_ORM_TYPE_INT32;
        icol.offset = offsetof(struct SpatialNullRow, id);
        icol.is_pk = true;
        imeta.name = "sp_null_tbl";
        imeta.columns = &icol;
        imeta.num_columns = 1;
        imeta.struct_size = sizeof(struct SpatialNullRow);
        imeta.query_select_all = "SELECT id FROM sp_null_tbl";
        test_api_g_step_count = 0;
        test_api_g_step_max = 2;
        ASSERT_EQ(C_ORM_OK,
                  c_orm_find_batch_init(&test_api_g_db, &imeta, NULL, 2, &it));
        test_api_g_mock_step_fail_countdown = 1;
        memset(ibatch, 0, sizeof(ibatch));
        ASSERT_NEQ(C_ORM_OK, c_orm_iterator_next(it, ibatch, &nf));
        test_api_g_mock_step_fail_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_iterator_close(it));
      }

      /* JOIN nested hydration identity_map cache hit (1041:b0) &
       * c_orm_load_relation_ext replacing existing old_struct (9410 & 9422) */
      {
        /** @brief Local joined child struct for identity-map deduplication. */
        struct JChild {
          /** @brief Primary key ID. */
          int32_t id;
          /** @brief Child title string. */
          char *title;
        };
        /** @brief Local parent struct referencing JChild. */
        struct JParent {
          /** @brief Primary key ID. */
          int32_t id;
          /** @brief Foreign key ID to JChild. */
          int32_t cid;
          /** @brief Hydrated child pointer. */
          struct JChild *child;
          /** @brief Lazy load tracking context. */
          c_orm_lazy_load_context_t ctx;
        } jp1, jp2;
        /** @brief Local array container for JParent relation tests. */
        struct JParentArr {
          /** @brief Heap array pointer. */
          struct JParent *data;
          /** @brief Populated element count. */
          size_t length;
          /** @brief Allocated element capacity. */
          size_t capacity;
        };
        c_orm_column_meta_t jccols[2];
        c_orm_column_meta_t jpcols[2];
        c_orm_relation_meta_t jrel;
        c_orm_table_meta_t jcmeta;
        c_orm_table_meta_t jpmeta;
        c_orm_identity_map_t jmap;
        c_orm_query_t *jq = NULL;
        int hr = 0;
        struct JChild *shared_child = NULL;

        memset(jccols, 0, sizeof(jccols));
        memset(jpcols, 0, sizeof(jpcols));
        memset(&jrel, 0, sizeof(jrel));
        memset(&jcmeta, 0, sizeof(jcmeta));
        memset(&jpmeta, 0, sizeof(jpmeta));

        jccols[0].name = "id";
        jccols[0].type = C_ORM_TYPE_INT32;
        jccols[0].offset = offsetof(struct JChild, id);
        jccols[0].is_pk = true;
        jccols[1].name = "title";
        jccols[1].type = C_ORM_TYPE_STRING;
        jccols[1].offset = offsetof(struct JChild, title);
        jcmeta.name = "jchild";
        jcmeta.columns = jccols;
        jcmeta.num_columns = 2;
        jcmeta.struct_size = sizeof(struct JChild);

        jpcols[0].name = "id";
        jpcols[0].type = C_ORM_TYPE_INT32;
        jpcols[0].offset = offsetof(struct JParent, id);
        jpcols[0].is_pk = true;
        jpcols[1].name = "cid";
        jpcols[1].type = C_ORM_TYPE_INT32;
        jpcols[1].offset = offsetof(struct JParent, cid);

        jrel.field_name = "child";
        jrel.type = C_ORM_RELATION_BELONGS_TO;
        jrel.target_table = "jchild";
        jrel.foreign_key = "id";
        jrel.local_key = "cid";
        jrel.data_offset = offsetof(struct JParent, child);
        jrel.lazy_ctx_offset = offsetof(struct JParent, ctx);
        jrel.target_meta = &jcmeta;

        jpmeta.name = "jparent";
        jpmeta.columns = jpcols;
        jpmeta.num_columns = 2;
        jpmeta.struct_size = sizeof(struct JParent);
        jpmeta.query_select_all = "SELECT id, cid FROM jparent";
        jpmeta.relations = &jrel;
        jpmeta.num_relations = 1;

        ASSERT_EQ(C_ORM_OK,
                  c_orm_execute_raw(
                      sdb, "CREATE TABLE jchild (id INT PRIMARY KEY, title "
                           "TEXT);"));
        ASSERT_EQ(C_ORM_OK,
                  c_orm_execute_raw(
                      sdb, "CREATE TABLE jparent (id INT PRIMARY KEY, cid "
                           "INT);"));
        {
          struct JParentArr empty_jarr;
          const char *jpaths[1] = {"child"};
          memset(&empty_jarr, 0, sizeof(empty_jarr));
          ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relations(
                                  sdb, &jpmeta, jpaths, 1, &empty_jarr));
          ASSERT_EQ(0U, empty_jarr.length);
        }
        ASSERT_EQ(C_ORM_OK,
                  c_orm_execute_raw(
                      sdb, "INSERT INTO jchild VALUES (10, 'shared');"));
        ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(
                                sdb, "INSERT INTO jparent VALUES (1, 10);"));
        ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(
                                sdb, "INSERT INTO jparent VALUES (2, 10);"));
        {
          struct JParentArr err_jarr;
          const char *bad_jpaths[1] = {"nonexistent"};
          memset(&err_jarr, 0, sizeof(err_jarr));
          ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
                    c_orm_find_all_with_relations(sdb, &jpmeta, bad_jpaths, 1,
                                                  &err_jarr));
          ASSERT_EQ(NULL, err_jarr.data);
        }

        ASSERT_EQ(C_ORM_OK, c_orm_identity_map_init(&jmap));
        sdb->identity_map = &jmap;
        ASSERT_EQ(
            C_ORM_OK,
            sdb->vtable->prepare(
                sdb,
                "SELECT p.id, p.cid, c.id AS child_id, c.title AS child_title "
                "FROM jparent p JOIN jchild c ON p.cid = c.id ORDER BY p.id",
                &jq));
        memset(&jp1, 0, sizeof(jp1));
        memset(&jp2, 0, sizeof(jp2));
        ASSERT_EQ(C_ORM_OK, sdb->vtable->step(jq, &hr));
        ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(sdb, jq, &jpmeta, &jp1));
        ASSERT_EQ(C_ORM_OK, sdb->vtable->step(jq, &hr));
        ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(sdb, jq, &jpmeta, &jp2));
        ASSERT_EQ(C_ORM_OK, sdb->vtable->finalize(jq));
        ASSERT(jp1.child != NULL);
        ASSERT(jp1.child == jp2.child);
        shared_child = jp1.child;
        sdb->identity_map = NULL;
        ASSERT_EQ(C_ORM_OK, c_orm_identity_map_free(&jmap));
        c_orm_free_columns(&jcmeta, shared_child);
        c_orm_system_free(shared_child);

        /* c_orm_load_relation_ext twice: found->found (9422) & found->missing
         * (9410) */
        memset(&jp1, 0, sizeof(jp1));
        jp1.id = 1;
        jp1.cid = 10;
        ASSERT_EQ(C_ORM_OK,
                  c_orm_load_relation_ext(sdb, &jp1, &jpmeta, 0, 0, 0));
        ASSERT(jp1.child != NULL);
        ASSERT_EQ(C_ORM_OK,
                  c_orm_load_relation_ext(sdb, &jp1, &jpmeta, 0, 1, 0));
        ASSERT(jp1.child != NULL);
        jp1.cid = 999;
        ASSERT_EQ(C_ORM_OK,
                  c_orm_load_relation_ext(sdb, &jp1, &jpmeta, 0, 1, 0));
        ASSERT_EQ(NULL, jp1.child);
      }
    }

    ASSERT_EQ(C_ORM_OK, sdb->vtable->disconnect(sdb));
  }

  PASS();
}

/**
 * @brief Mock bind_string callback that unconditionally fails with
 * C_ORM_ERROR_BIND.
 * @param q Query handle (unused).
 * @param idx Parameter index (unused).
 * @param val String value (unused).
 * @return C_ORM_ERROR_BIND.
 */
c_orm_error_t test_api_mock_uuid_fail_bind_string(c_orm_query_t *q, int idx,
                                                  const char *val) {
  (void)q;
  (void)idx;
  (void)val;
  return C_ORM_ERROR_BIND;
}

/**
 * @brief Query interceptor failing SQL statements matching the target keyword
 * passed via `user_data`.
 * @param db Database handle (unused).
 * @param sql Executed SQL string.
 * @param user_data Target SQL string to reject.
 * @return C_ORM_ERROR_SQL on match, or C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_tx_keyword_interceptor(c_orm_db_t *db,
                                                   const char *sql,
                                                   void *user_data) {
  int match = (strcmp(sql, (const char *)user_data) == 0);
  (void)db;
  return (c_orm_error_t)(match * (int)C_ORM_ERROR_SQL);
}

/**
 * @brief Before-save hook failing when leading `int32_t` ID equals 2 to test
 * batch upsert rollback on the second item.
 * @param obj Pointer to row struct starting with `int32_t id`.
 * @param user_data Active database handle (unused).
 * @return C_ORM_ERROR_SQL when `id == 2`, or C_ORM_OK otherwise.
 */
c_orm_error_t test_api_mock_upsert_fail_id2_hook(void *obj, void *user_data) {
  int fail = (*(const int32_t *)obj == 2);
  (void)user_data;
  return (c_orm_error_t)(fail * (int)C_ORM_ERROR_VALIDATION);
}
