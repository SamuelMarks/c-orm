/**
 * @file test_api_oom_sweep.c
 * @brief Automated OOM and DB countdown sweep tests for core CRUD, hydration,
 * transaction, and JSON APIs.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Unit test for test_mock_vt.
 * @return GREATEST test result.
 */
void test_mock_vt(void) {
  int i = 0;
  int64_t i64 = 0;
  double d = 0;
  const void *blob = NULL;
  size_t sz = 0;
  void *out = NULL;
  size_t outs = 0;
  test_api_mock_bind_int64(NULL, 0, 0);
  test_api_mock_bind_double(NULL, 0, 0.0);
  test_api_mock_bind_string(NULL, 0, NULL);
  test_api_mock_bind_blob(NULL, 0, NULL, 0);
  test_api_mock_bind_null(NULL, 0);
  test_api_mock_get_int32(NULL, 0, &i);
  test_api_mock_get_int64(NULL, 0, &i64);
  test_api_mock_get_double(NULL, 0, &d);
  test_api_mock_get_blob(NULL, 0, &blob, &sz);
  test_api_mock_finalize(NULL);
  test_api_mock_reset(NULL);
  test_api_g_malloc_fail = 1;
  test_api_g_malloc_target = 0;
  test_api_g_malloc_count = 0;
  test_api_mock_decrypt("a", 1, NULL, &out, &outs);
  test_api_g_malloc_fail = 1;
  test_api_g_malloc_target = 0;
  test_api_g_malloc_count = 0;
  test_api_mock_encrypt("a", 1, NULL, &out, &outs);
  test_api_g_malloc_fail = 0;
  test_api_mock_decrypt("a", 1, NULL, &out, &outs);
  c_orm_free(out);
  test_api_mock_encrypt("a", 1, NULL, &out, &outs);
  c_orm_free(out);
}

/**
 * @brief Unit test for test_c_orm_validate.
 * @return GREATEST test result.
 */
void test_c_orm_validate(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_validate(&test_api_mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_find_by_id_int32.
 * @return GREATEST test result.
 */
void test_c_orm_find_by_id_int32(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_find_by_id_int32(&test_api_g_db, &test_api_mega_meta, 1, buf);
}
/**
 * @brief Unit test for test_c_orm_find_by_composite_key.
 * @return GREATEST test result.
 */
void test_c_orm_find_by_composite_key(void) {
  static char c_mut_s0[] = "test";

  char buf[1024];
  struct CddCVariant keys[2];
  memset(buf, 0, sizeof(buf));
  memset(keys, 0, sizeof(keys));
  keys[0].type = CDD_C_VARIANT_TYPE_INT;
  keys[0].value.i_val = 1;
  keys[1].type = CDD_C_VARIANT_TYPE_STRING;
  keys[1].value.s_val = c_mut_s0;
  c_orm_find_by_composite_key(&test_api_g_db, &test_api_mega_meta, 2, keys,
                              buf);
}
/**
 * @brief Unit test for test_c_orm_update_by_composite_key.
 * @return GREATEST test result.
 */
void test_c_orm_update_by_composite_key(void) {
  static char c_mut_s1[] = "test";
  static unsigned char c_mut_s2[] = "b";

  char buf[1024];
  struct CddCVariant keys[5];
  c_orm_table_meta_t m = test_api_mega_meta;
  c_orm_column_meta_t cols[10];
  int i;
  memset(buf, 0, sizeof(buf));
  memset(keys, 0, sizeof(keys));
  memset(cols, 0, sizeof(cols));

  for (i = 0; i < 10; i++) {
    cols[i].name = "col";
    cols[i].offset = 0;
  }
  cols[0].type = C_ORM_TYPE_INT32;
  cols[1].type = C_ORM_TYPE_BOOL;
  cols[2].type = C_ORM_TYPE_INT64;
  cols[3].type = C_ORM_TYPE_DOUBLE;
  cols[4].type = C_ORM_TYPE_FLOAT;
  cols[5].type = C_ORM_TYPE_STRING;
  cols[6].type = C_ORM_TYPE_TIMESTAMP;
  cols[7].type = 999; /* Unknown */

  m.columns = cols;
  m.num_columns = 8;
  m.query_update = "UPDATE t SET col = ?";

  keys[0].type = CDD_C_VARIANT_TYPE_INT;
  keys[0].value.i_val = 1;
  keys[1].type = CDD_C_VARIANT_TYPE_STRING;
  keys[1].value.s_val = c_mut_s1;
  keys[2].type = CDD_C_VARIANT_TYPE_FLOAT;
  keys[2].value.f_val = 1.0;
  keys[3].type = CDD_C_VARIANT_TYPE_BLOB;
  keys[3].value.b_val.data = c_mut_s2;
  keys[3].value.b_val.size = 1;
  keys[4].type = 999; /* Unknown */

  /* First pass: let it fail on col 7 */
  c_orm_update_by_composite_key(&test_api_g_db, &m, 5, keys, buf);

  /* Second pass: let it pass the cols loop */
  cols[7].type = C_ORM_TYPE_STRING;
  c_orm_update_by_composite_key(&test_api_g_db, &m, 5, keys, buf);

  /* Test NULL validation */
  c_orm_update_by_composite_key(NULL, &m, 5, keys, buf);
  c_orm_update_by_composite_key(&test_api_g_db, NULL, 5, keys, buf);
  c_orm_update_by_composite_key(&test_api_g_db, &m, 5, keys, NULL);
  c_orm_update_by_composite_key(&test_api_g_db, &m, 5, NULL, buf);

  /* Test step failure */
  {
    const c_orm_driver_vtable_t *orig_vt = test_api_g_db.vtable;
    keys[4].type = CDD_C_VARIANT_TYPE_INT; /* Fix early return */
    test_api_g_db.vtable = &test_api_g_vt;
    test_api_g_mock_step_fail_countdown = 0;
    c_orm_update_by_composite_key(&test_api_g_db, &m, 5, keys, buf);
    test_api_g_mock_step_fail_countdown = -1;
    test_api_g_db.vtable = orig_vt;
  }

  m.query_update = NULL;
  c_orm_update_by_composite_key(&test_api_g_db, &m, 5, keys, buf);

  m.is_view = 1;
  c_orm_update_by_composite_key(&test_api_g_db, &m, 5, keys, buf);

  /* Also test string NULL branch */
  m.is_view = 0;
  m.query_update = "UPDATE t SET col = ?";
  m.num_columns = 1;
  cols[0].type = C_ORM_TYPE_STRING;
  {
    char *null_str = NULL;
    memcpy(buf, &null_str, sizeof(char *));
    c_orm_update_by_composite_key(&test_api_g_db, &m, 0, keys, buf);
  }
}
/**
 * @brief Unit test for test_c_orm_delete_by_composite_key.
 * @return GREATEST test result.
 */
void test_c_orm_delete_by_composite_key(void) {
  static char c_mut_s3[] = "test";

  struct CddCVariant keys[2];
  memset(keys, 0, sizeof(keys));
  keys[0].type = CDD_C_VARIANT_TYPE_INT;
  keys[0].value.i_val = 1;
  keys[1].type = CDD_C_VARIANT_TYPE_STRING;
  keys[1].value.s_val = c_mut_s3;
  c_orm_delete_by_composite_key(&test_api_g_db, &test_api_mega_meta, 2, keys);
}
/**
 * @brief Unit test for test_c_orm_find_all.
 * @return GREATEST test result.
 */
void test_c_orm_find_all(void) {
  struct Generic_Array arr;
  memset(&arr, 0, sizeof(arr));
  c_orm_find_all(&test_api_g_db, &test_api_mega_meta, &arr);
  if (arr.data) {
    c_orm_free(arr.data);
    arr.data = NULL;
  }
}
/**
 * @brief Unit test for test_c_orm_insert.
 * @return GREATEST test result.
 */
void test_c_orm_insert(void) {
  static char c_mut_s4[] = "Alice";
  static char c_mut_s5[] = "2024-05-15 14:30:00";

  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  {
    struct Users *u = (struct Users *)(void *)buf;
    u->username = c_mut_s4;
    u->created_at = c_mut_s5;
  }
  c_orm_insert(&test_api_g_db, &test_api_mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_save.
 * @return GREATEST test result.
 */
void test_c_orm_save(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_save(&test_api_g_db, &test_api_mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_update.
 * @return GREATEST test result.
 */
void test_c_orm_update(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_update(&test_api_g_db, &test_api_mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_delete.
 * @return GREATEST test result.
 */
void test_c_orm_delete(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_delete(&test_api_g_db, &test_api_mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_delete_by_id_int32.
 * @return GREATEST test result.
 */
void test_c_orm_delete_by_id_int32(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_delete_by_id_int32(&test_api_g_db, &test_api_mega_meta, 1);
}
/**
 * @brief Unit test for test_c_orm_delete_by_id_string.
 * @return GREATEST test result.
 */
void test_c_orm_delete_by_id_string(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_delete_by_id_string(&test_api_g_db, &test_api_mega_meta, "test");
}
/**
 * @brief Unit test for test_c_orm_update_partial.
 * @return GREATEST test result.
 */
void test_c_orm_update_partial(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  str_arr[0] = "username";
  c_orm_update_partial(&test_api_g_db, &test_api_mega_meta, buf, str_arr, 1);
  str_arr[0] = "age";
  c_orm_update_partial(&test_api_g_db, &test_api_mega_meta, buf, str_arr, 1);
}
/**
 * @brief Unit test for test_c_orm_exists_int32.
 * @return GREATEST test result.
 */
void test_c_orm_exists_int32(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_exists_int32(&test_api_g_db, &test_api_mega_meta, 1, &int_out);
}
/**
 * @brief Unit test for test_c_orm_exists_string.
 * @return GREATEST test result.
 */
void test_c_orm_exists_string(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_exists_string(&test_api_g_db, &test_api_mega_meta, "test", &int_out);
}
/**
 * @brief Unit test for test_c_orm_find_all_paginated.
 * @return GREATEST test result.
 */
void test_c_orm_find_all_paginated(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_find_all_paginated(&test_api_g_db, &test_api_mega_meta, buf, 1, 1);
}
/**
 * @brief Unit test for test_c_orm_delete_all.
 * @return GREATEST test result.
 */
void test_c_orm_delete_all(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_delete_all(&test_api_g_db, &test_api_mega_meta);
}
/**
 * @brief Unit test for test_c_orm_find_by_id_string.
 * @return GREATEST test result.
 */
void test_c_orm_find_by_id_string(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_find_by_id_string(&test_api_g_db, &test_api_mega_meta, "test", buf);
}
/**
 * @brief Unit test for test_c_orm_find_for_update_by_id_string.
 * @return GREATEST test result.
 */
void test_c_orm_find_for_update_by_id_string(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_find_for_update_by_id_string(&test_api_g_db, &test_api_mega_meta,
                                     "test", buf);
}
/**
 * @brief Unit test for test_c_orm_find_for_update_by_id_int32.
 * @return GREATEST test result.
 */
void test_c_orm_find_for_update_by_id_int32(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_find_for_update_by_id_int32(&test_api_g_db, &test_api_mega_meta, 1,
                                    buf);
}
/**
 * @brief Unit test for test_c_orm_find_one_by_string.
 * @return GREATEST test result.
 */
void test_c_orm_find_one_by_string(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_find_one_by_string(&test_api_g_db, &test_api_mega_meta, "test", "test",
                           buf);
}
/**
 * @brief Unit test for test_c_orm_hydrate_all.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_all(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_hydrate_all(&test_api_g_db, (c_orm_query_t *)1, &test_api_mega_meta,
                    buf);
}
/**
 * @brief Unit test for test_c_orm_hydrate_row_from.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_row_from(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_hydrate_row_from(&test_api_g_db, (c_orm_query_t *)1,
                         &test_api_mega_meta, buf, 1);
}
/**
 * @brief Unit test for test_c_orm_hydrate_row.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_row(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_hydrate_row(&test_api_g_db, (c_orm_query_t *)1, &test_api_mega_meta,
                    buf);
}
/**
 * @brief Unit test for test_c_orm_hydrate_cache_row.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_cache_row(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_hydrate_cache_row(&test_api_g_db, &test_api_mega_meta, buf, &void_ptr);
}
/**
 * @brief Unit test for test_c_orm_execute_raw.
 * @return GREATEST test result.
 */
void test_c_orm_execute_raw(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_execute_raw(&test_api_g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_transaction_begin.
 * @return GREATEST test result.
 */
void test_c_orm_transaction_begin(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_transaction_begin(&test_api_g_db);
}
/**
 * @brief Unit test for test_c_orm_transaction_commit.
 * @return GREATEST test result.
 */
void test_c_orm_transaction_commit(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_transaction_commit(&test_api_g_db);
}
/**
 * @brief Unit test for test_c_orm_transaction_rollback.
 * @return GREATEST test result.
 */
void test_c_orm_transaction_rollback(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_transaction_rollback(&test_api_g_db);
}
/**
 * @brief Unit test for test_c_orm_savepoint_create.
 * @return GREATEST test result.
 */
void test_c_orm_savepoint_create(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_savepoint_create(&test_api_g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_savepoint_rollback.
 * @return GREATEST test result.
 */
void test_c_orm_savepoint_rollback(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_savepoint_rollback(&test_api_g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_savepoint_release.
 * @return GREATEST test result.
 */
void test_c_orm_savepoint_release(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_savepoint_release(&test_api_g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_get_field_value.
 * @return GREATEST test result.
 */
void test_c_orm_get_field_value(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_get_field_value(&test_api_mega_meta, buf, "test", NULL);
}
/**
 * @brief Unit test for test_c_orm_set_field_value.
 * @return GREATEST test result.
 */
void test_c_orm_set_field_value(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_set_field_value(&test_api_mega_meta, buf, "test", NULL);
}
/**
 * @brief Unit test for test_c_orm_hydrate_abstract_all.
 * @return GREATEST test result.
 */
void test_c_orm_hydrate_abstract_all(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_hydrate_abstract_all(&test_api_g_db, (c_orm_query_t *)1, NULL);
}
/**
 * @brief Unit test for test_c_orm_find_all_abstract.
 * @return GREATEST test result.
 */
void test_c_orm_find_all_abstract(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_find_all_abstract(&test_api_g_db, "test", NULL);
}
/**
 * @brief Unit test for test_c_orm_abstract_free.
 * @return GREATEST test result.
 */
void test_c_orm_abstract_free(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_abstract_free(NULL);
}
/**
 * @brief Unit test for test_c_orm_to_json.
 * @return GREATEST test result.
 */
void test_c_orm_to_json(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  if (c_orm_to_json(&test_api_mega_meta, buf, &str_ptr) == C_ORM_OK) {
    c_orm_system_free(str_ptr);
  }
}
/**
 * @brief Unit test for test_c_orm_from_json.
 * @return GREATEST test result.
 */
void test_c_orm_from_json(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_from_json(&test_api_mega_meta, "test", buf);
}
/**
 * @brief Unit test for test_c_orm_to_dict.
 * @return GREATEST test result.
 */
void test_c_orm_to_dict(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_to_dict(&test_api_mega_meta, buf, NULL);
}
/**
 * @brief Unit test for test_c_orm_from_dict.
 * @return GREATEST test result.
 */
void test_c_orm_from_dict(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_from_dict(&test_api_mega_meta, NULL, buf);
}
/**
 * @brief Unit test for test_c_orm_abstract_to_json.
 * @return GREATEST test result.
 */
void test_c_orm_abstract_to_json(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_abstract_to_json(NULL, &str_ptr);
}
/**
 * @brief Unit test for test_c_orm_abstract_from_json.
 * @return GREATEST test result.
 */
void test_c_orm_abstract_from_json(void) {
  char buf[1024] = {0};
  void *void_ptr = NULL;
  char *str_ptr = NULL;
  const char *str_arr[2] = {"a", "b"};
  c_orm_query_t *q_ptr = NULL;
  c_orm_db_t *db_ptr = NULL;
  c_orm_pool_t *pool_ptr = NULL;
  c_orm_shard_manager_t *sm_ptr = NULL;
  c_orm_relation_meta_t *rel_ptr = NULL;
  size_t sz_ptr = 0;
  const c_orm_table_meta_t *m_arr[1] = {&test_api_mega_meta};
  int int_out = 0;
  (void)m_arr;
  (void)str_ptr;
  (void)void_ptr;
  (void)q_ptr;
  (void)db_ptr;
  (void)pool_ptr;
  (void)sm_ptr;
  (void)rel_ptr;
  (void)sz_ptr;
  (void)int_out;
  (void)str_arr;
  (void)buf;
  c_orm_abstract_from_json("test", NULL);
}
/**
 * @brief Unit test for test_c_orm_deep_free.
 * @return GREATEST test result.
 */
void test_c_orm_deep_free(void) {
  char buf[1024] = {0};
  struct cdd_c_meta m;
  struct cdd_c_prop_meta props[4];
  char *ptr = NULL;
  char *ptr2 = NULL;
  c_orm_error_t mrc;

  mrc = c_orm_system_malloc(10, (void **)&ptr);
  if (mrc == (c_orm_error_t)-999) {
    return;
  }

  memset(&m, 0, sizeof(m));
  memset(props, 0, sizeof(props));
  props[0].name = "ptr";
  props[0].type = "char *";
  props[0].offset = 0;
  props[1].name = "null_type";
  props[1].type = NULL;
  props[1].offset = 0;
  props[2].name = "null_ptr";
  props[2].type = "char *";
  props[2].offset = sizeof(void *);
  props[3].name = "no_star";
  props[3].type = "int";
  props[3].offset = 0;

  m.num_props = 4;
  m.props = props;

  memcpy(buf, &ptr, sizeof(char *));
  memcpy(buf + sizeof(void *), &ptr2, sizeof(void *));
  c_orm_deep_free(&m, buf);
  c_orm_deep_free(NULL, buf);
  c_orm_deep_free(&m, NULL);
}
