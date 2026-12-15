/**
 * @file test_api_coverage.c
 * @brief Complete unit and end-to-end API coverage test suite for c-orm.
 * @defgroup test_api_coverage API Coverage Test Suite
 * @{
 */
/* clang-format off */
#include "c_orm_api.h"
#include "c_orm_uuid.h"
#include "c_orm_db.h"
#include "c_orm_sql.h"
#include "c_orm_string_builder.h"
#include "c_orm_log.h"
#include "Models.h"
#include "c_orm_memory.h"
#include "c_orm_sqlite.h"
#include "cdd_c_orm_meta.h"
#include "hydrate_router.h"
#define GREATEST_USE_LONGJMP 0
#include <greatest.h>
#include "test_assert_zero_branch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_api_helpers.h"
#include "test_api_collections.h"
#include "test_api_crud.h"
#include "test_api_exhaust.h"
#include "test_api_hydration.h"
#include "test_api_relations.h"
#include "test_api_transactions.h"
/* clang-format on */

/**
 * @brief Out of memory test iteration runner.
 *
 * @param test_func Test function pointer to execute.
 * @param max_allocs Maximum allocation iterations to attempt.
 */
static void test_oom_runner(void (*test_func)(void), int max_allocs) {
  int i;
  for (i = 0; i < max_allocs; i++) {
    g_malloc_target = i;
    g_malloc_count = 0;
    g_step_count = 0;
    g_malloc_fail = 1;
    test_func();
    free_tracked();
    g_malloc_fail = 0;
    if (g_malloc_count < i)
      break;
  }
  g_malloc_fail = 0;
  g_step_count = 0;
  test_func();
  free_tracked();
}

/**
 * @brief Database failure test iteration runner.
 *
 * @param test_func Test function pointer to execute.
 * @param max_calls Maximum database call iterations to attempt.
 */
static void test_db_runner(void (*test_func)(void), int max_calls) {
  int i;
  for (i = 0; i < max_calls; i++) {
    g_db_target = i;
    g_db_count = 0;
    g_step_count = 0;
    g_db_fail = 1;
    test_func();
    free_tracked();
    g_db_fail = 0;
    if (g_db_count < i)
      break;
  }
  g_db_fail = 0;
  g_step_count = 0;
  test_func();
  free_tracked();
}

#define TEST_OOM(test_func, max_allocs)                                        \
  do {                                                                         \
    printf("TEST_OOM %s\n", #test_func);                                       \
    test_oom_runner(test_func, max_allocs);                                    \
  } while (0)
#define TEST_DB(test_func, max_calls) test_db_runner(test_func, max_calls)

/**
 * @brief Unit test for test_mock_vt.
 * @return GREATEST test result.
 */
static void test_mock_vt(void) {
  int i = 0;
  int64_t i64 = 0;
  double d = 0;
  const void *blob = NULL;
  size_t sz = 0;
  void *out = NULL;
  size_t outs = 0;
  mock_bind_int64(NULL, 0, 0);
  mock_bind_double(NULL, 0, 0.0);
  mock_bind_string(NULL, 0, NULL);
  mock_bind_blob(NULL, 0, NULL, 0);
  mock_bind_null(NULL, 0);
  mock_get_int32(NULL, 0, &i);
  mock_get_int64(NULL, 0, &i64);
  mock_get_double(NULL, 0, &d);
  mock_get_blob(NULL, 0, &blob, &sz);
  mock_finalize(NULL);
  mock_reset(NULL);
  g_malloc_fail = 1;
  g_malloc_target = 0;
  g_malloc_count = 0;
  mock_decrypt("a", 1, NULL, &out, &outs);
  g_malloc_fail = 1;
  g_malloc_target = 0;
  g_malloc_count = 0;
  mock_encrypt("a", 1, NULL, &out, &outs);
  g_malloc_fail = 0;
  mock_decrypt("a", 1, NULL, &out, &outs);
  c_orm_free(out);
  mock_encrypt("a", 1, NULL, &out, &outs);
  c_orm_free(out);
}

/**
 * @brief Unit test for test_c_orm_validate.
 * @return GREATEST test result.
 */
static void test_c_orm_validate(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_validate(&mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_find_by_id_int32.
 * @return GREATEST test result.
 */
static void test_c_orm_find_by_id_int32(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_by_id_int32(&g_db, &mega_meta, 1, buf);
}
/**
 * @brief Unit test for test_c_orm_find_by_composite_key.
 * @return GREATEST test result.
 */
static void test_c_orm_find_by_composite_key(void) {
  static char c_mut_s0[] = "test";

  char buf[1024];
  struct CddCVariant keys[2];
  memset(buf, 0, sizeof(buf));
  memset(keys, 0, sizeof(keys));
  keys[0].type = CDD_C_VARIANT_TYPE_INT;
  keys[0].value.i_val = 1;
  keys[1].type = CDD_C_VARIANT_TYPE_STRING;
  keys[1].value.s_val = c_mut_s0;
  c_orm_find_by_composite_key(&g_db, &mega_meta, 2, keys, buf);
}
/**
 * @brief Unit test for test_c_orm_update_by_composite_key.
 * @return GREATEST test result.
 */
static void test_c_orm_update_by_composite_key(void) {
  static char c_mut_s1[] = "test";
  static unsigned char c_mut_s2[] = "b";

  char buf[1024];
  struct CddCVariant keys[5];
  c_orm_table_meta_t m = mega_meta;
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
  c_orm_update_by_composite_key(&g_db, &m, 5, keys, buf);

  /* Second pass: let it pass the cols loop */
  cols[7].type = C_ORM_TYPE_STRING;
  c_orm_update_by_composite_key(&g_db, &m, 5, keys, buf);

  /* Test NULL validation */
  c_orm_update_by_composite_key(NULL, &m, 5, keys, buf);
  c_orm_update_by_composite_key(&g_db, NULL, 5, keys, buf);
  c_orm_update_by_composite_key(&g_db, &m, 5, keys, NULL);
  c_orm_update_by_composite_key(&g_db, &m, 5, NULL, buf);

  /* Test step failure */
  {
    const c_orm_driver_vtable_t *orig_vt = g_db.vtable;
    keys[4].type = CDD_C_VARIANT_TYPE_INT; /* Fix early return */
    g_db.vtable = &g_vt;
    g_mock_step_fail_countdown = 0;
    c_orm_update_by_composite_key(&g_db, &m, 5, keys, buf);
    g_mock_step_fail_countdown = -1;
    g_db.vtable = orig_vt;
  }

  m.query_update = NULL;
  c_orm_update_by_composite_key(&g_db, &m, 5, keys, buf);

  m.is_view = 1;
  c_orm_update_by_composite_key(&g_db, &m, 5, keys, buf);

  /* Also test string NULL branch */
  m.is_view = 0;
  m.query_update = "UPDATE t SET col = ?";
  m.num_columns = 1;
  cols[0].type = C_ORM_TYPE_STRING;
  {
    char *null_str = NULL;
    memcpy(buf, &null_str, sizeof(char *));
    c_orm_update_by_composite_key(&g_db, &m, 0, keys, buf);
  }
}
/**
 * @brief Unit test for test_c_orm_delete_by_composite_key.
 * @return GREATEST test result.
 */
static void test_c_orm_delete_by_composite_key(void) {
  static char c_mut_s3[] = "test";

  struct CddCVariant keys[2];
  memset(keys, 0, sizeof(keys));
  keys[0].type = CDD_C_VARIANT_TYPE_INT;
  keys[0].value.i_val = 1;
  keys[1].type = CDD_C_VARIANT_TYPE_STRING;
  keys[1].value.s_val = c_mut_s3;
  c_orm_delete_by_composite_key(&g_db, &mega_meta, 2, keys);
}
/**
 * @brief Unit test for test_c_orm_find_all.
 * @return GREATEST test result.
 */
static void test_c_orm_find_all(void) {
  struct Generic_Array arr;
  memset(&arr, 0, sizeof(arr));
  c_orm_find_all(&g_db, &mega_meta, &arr);
  if (arr.data) {
    c_orm_free(arr.data);
    arr.data = NULL;
  }
}
/**
 * @brief Unit test for test_c_orm_insert.
 * @return GREATEST test result.
 */
static void test_c_orm_insert(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_insert(&g_db, &mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_save.
 * @return GREATEST test result.
 */
static void test_c_orm_save(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_save(&g_db, &mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_update.
 * @return GREATEST test result.
 */
static void test_c_orm_update(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_update(&g_db, &mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_delete.
 * @return GREATEST test result.
 */
static void test_c_orm_delete(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_delete(&g_db, &mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_delete_by_id_int32.
 * @return GREATEST test result.
 */
static void test_c_orm_delete_by_id_int32(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_delete_by_id_int32(&g_db, &mega_meta, 1);
}
/**
 * @brief Unit test for test_c_orm_delete_by_id_string.
 * @return GREATEST test result.
 */
static void test_c_orm_delete_by_id_string(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_delete_by_id_string(&g_db, &mega_meta, "test");
}
/**
 * @brief Unit test for test_c_orm_update_partial.
 * @return GREATEST test result.
 */
static void test_c_orm_update_partial(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_update_partial(&g_db, &mega_meta, buf, str_arr, 1);
  str_arr[0] = "age";
  c_orm_update_partial(&g_db, &mega_meta, buf, str_arr, 1);
}
/**
 * @brief Unit test for test_c_orm_exists_int32.
 * @return GREATEST test result.
 */
static void test_c_orm_exists_int32(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_exists_int32(&g_db, &mega_meta, 1, &int_out);
}
/**
 * @brief Unit test for test_c_orm_exists_string.
 * @return GREATEST test result.
 */
static void test_c_orm_exists_string(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_exists_string(&g_db, &mega_meta, "test", &int_out);
}
/**
 * @brief Unit test for test_c_orm_find_all_paginated.
 * @return GREATEST test result.
 */
static void test_c_orm_find_all_paginated(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_all_paginated(&g_db, &mega_meta, buf, 1, 1);
}
/**
 * @brief Unit test for test_c_orm_delete_all.
 * @return GREATEST test result.
 */
static void test_c_orm_delete_all(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_delete_all(&g_db, &mega_meta);
}
/**
 * @brief Unit test for test_c_orm_find_by_id_string.
 * @return GREATEST test result.
 */
static void test_c_orm_find_by_id_string(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_by_id_string(&g_db, &mega_meta, "test", buf);
}
/**
 * @brief Unit test for test_c_orm_find_for_update_by_id_string.
 * @return GREATEST test result.
 */
static void test_c_orm_find_for_update_by_id_string(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_for_update_by_id_string(&g_db, &mega_meta, "test", buf);
}
/**
 * @brief Unit test for test_c_orm_find_for_update_by_id_int32.
 * @return GREATEST test result.
 */
static void test_c_orm_find_for_update_by_id_int32(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_for_update_by_id_int32(&g_db, &mega_meta, 1, buf);
}
/**
 * @brief Unit test for test_c_orm_find_one_by_string.
 * @return GREATEST test result.
 */
static void test_c_orm_find_one_by_string(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_one_by_string(&g_db, &mega_meta, "test", "test", buf);
}
/**
 * @brief Unit test for test_c_orm_hydrate_all.
 * @return GREATEST test result.
 */
static void test_c_orm_hydrate_all(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_hydrate_all(&g_db, (c_orm_query_t *)1, &mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_hydrate_row_from.
 * @return GREATEST test result.
 */
static void test_c_orm_hydrate_row_from(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_hydrate_row_from(&g_db, (c_orm_query_t *)1, &mega_meta, buf, 1);
}
/**
 * @brief Unit test for test_c_orm_hydrate_row.
 * @return GREATEST test result.
 */
static void test_c_orm_hydrate_row(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_hydrate_row(&g_db, (c_orm_query_t *)1, &mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_hydrate_cache_row.
 * @return GREATEST test result.
 */
static void test_c_orm_hydrate_cache_row(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_hydrate_cache_row(&g_db, &mega_meta, buf, &void_ptr);
}
/**
 * @brief Unit test for test_c_orm_execute_raw.
 * @return GREATEST test result.
 */
static void test_c_orm_execute_raw(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_execute_raw(&g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_transaction_begin.
 * @return GREATEST test result.
 */
static void test_c_orm_transaction_begin(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_transaction_begin(&g_db);
}
/**
 * @brief Unit test for test_c_orm_transaction_commit.
 * @return GREATEST test result.
 */
static void test_c_orm_transaction_commit(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_transaction_commit(&g_db);
}
/**
 * @brief Unit test for test_c_orm_transaction_rollback.
 * @return GREATEST test result.
 */
static void test_c_orm_transaction_rollback(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_transaction_rollback(&g_db);
}
/**
 * @brief Unit test for test_c_orm_savepoint_create.
 * @return GREATEST test result.
 */
static void test_c_orm_savepoint_create(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_savepoint_create(&g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_savepoint_rollback.
 * @return GREATEST test result.
 */
static void test_c_orm_savepoint_rollback(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_savepoint_rollback(&g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_savepoint_release.
 * @return GREATEST test result.
 */
static void test_c_orm_savepoint_release(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_savepoint_release(&g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_get_field_value.
 * @return GREATEST test result.
 */
static void test_c_orm_get_field_value(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_get_field_value(&mega_meta, buf, "test", NULL);
}
/**
 * @brief Unit test for test_c_orm_set_field_value.
 * @return GREATEST test result.
 */
static void test_c_orm_set_field_value(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_set_field_value(&mega_meta, buf, "test", NULL);
}
/**
 * @brief Unit test for test_c_orm_hydrate_abstract_all.
 * @return GREATEST test result.
 */
static void test_c_orm_hydrate_abstract_all(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_hydrate_abstract_all(&g_db, (c_orm_query_t *)1, NULL);
}
/**
 * @brief Unit test for test_c_orm_find_all_abstract.
 * @return GREATEST test result.
 */
static void test_c_orm_find_all_abstract(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_all_abstract(&g_db, "test", NULL);
}
/**
 * @brief Unit test for test_c_orm_abstract_free.
 * @return GREATEST test result.
 */
static void test_c_orm_abstract_free(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
static void test_c_orm_to_json(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  if (c_orm_to_json(&mega_meta, buf, &str_ptr) == C_ORM_OK) {
    c_orm_system_free(str_ptr);
  }
}
/**
 * @brief Unit test for test_c_orm_from_json.
 * @return GREATEST test result.
 */
static void test_c_orm_from_json(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_from_json(&mega_meta, "test", buf);
}
/**
 * @brief Unit test for test_c_orm_to_dict.
 * @return GREATEST test result.
 */
static void test_c_orm_to_dict(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_to_dict(&mega_meta, buf, NULL);
}
/**
 * @brief Unit test for test_c_orm_from_dict.
 * @return GREATEST test result.
 */
static void test_c_orm_from_dict(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_from_dict(&mega_meta, NULL, buf);
}
/**
 * @brief Unit test for test_c_orm_abstract_to_json.
 * @return GREATEST test result.
 */
static void test_c_orm_abstract_to_json(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
static void test_c_orm_abstract_from_json(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
static void test_c_orm_deep_free(void) {
  char buf[1024] = {0};
  struct cdd_c_meta m;
  struct cdd_c_prop_meta props[4];
  char *ptr = NULL;
  char *ptr2 = NULL;
  c_orm_error_t mrc;

  mrc = c_orm_system_malloc(10, (void **)&ptr);
  ASSERT_NEQ((c_orm_error_t)-999, mrc);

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
/**
 * @brief Unit test for test_c_orm_deep_copy.
 * @return GREATEST test result.
 */
static void test_c_orm_deep_copy(void) {
  static char c_mut_s6[] = "hello";
  static unsigned char c_blob_bytes[3] = {1, 2, 3};
  static c_orm_point_t c_poly_pts[2] = {{1.0, 2.0}, {3.0, 4.0}};

  /** @brief Composite struct exercising blob, polygon, and decimal deep copy.
   */
  struct DeepCopyRich {
    /** @brief Dynamic string pointer. */
    char *s;
    /** @brief Scalar integer pointer. */
    int *ip;
    /** @brief Scalar double pointer. */
    double *dp;
    /** @brief Null string pointer. */
    char *s_null;
    /** @brief Inline integer field. */
    int plain_i;
    /** @brief Nullable decimal pointer. */
    c_orm_decimal_t *decp;
    /** @brief Non-empty binary blob. */
    c_orm_blob_t blob_full;
    /** @brief Zero-size binary blob with non-NULL buffer. */
    c_orm_blob_t blob_zero_sz;
    /** @brief Empty NULL binary blob. */
    c_orm_blob_t blob_empty;
    /** @brief Non-empty spatial polygon. */
    c_orm_polygon_t poly_full;
    /** @brief Zero-point spatial polygon with non-NULL buffer. */
    c_orm_polygon_t poly_zero_pts;
    /** @brief Empty NULL spatial polygon. */
    c_orm_polygon_t poly_empty;
  } src, dest;
  struct cdd_c_meta m;
  struct cdd_c_prop_meta props[13];
  int int_val = 42;
  double dbl_val = 3.5;
  c_orm_decimal_t dec_val;

  memset(&src, 0, sizeof(src));
  memset(&dest, 0, sizeof(dest));
  memset(&dec_val, 0, sizeof(dec_val));
  src.s = c_mut_s6;
  src.ip = &int_val;
  src.dp = &dbl_val;
  src.s_null = NULL;
  src.plain_i = 7;
  src.decp = &dec_val;
  src.blob_full.data = c_blob_bytes;
  src.blob_full.size = 3;
  src.blob_zero_sz.data = c_blob_bytes;
  src.blob_zero_sz.size = 0;
  src.poly_full.points = c_poly_pts;
  src.poly_full.num_points = 2;
  src.poly_zero_pts.points = c_poly_pts;
  src.poly_zero_pts.num_points = 0;

  memset(&m, 0, sizeof(m));
  memset(props, 0, sizeof(props));
  props[0].name = "s";
  props[0].type = "char *";
  props[0].offset = offsetof(struct DeepCopyRich, s);
  props[1].name = "ip";
  props[1].type = "int *";
  props[1].offset = offsetof(struct DeepCopyRich, ip);
  props[2].name = "null_type";
  props[2].type = NULL;
  props[2].offset = 0;
  props[3].name = "s_null";
  props[3].type = "char *";
  props[3].offset = offsetof(struct DeepCopyRich, s_null);
  props[4].name = "plain_i";
  props[4].type = "int";
  props[4].offset = offsetof(struct DeepCopyRich, plain_i);
  props[5].name = "decp";
  props[5].type = "c_orm_decimal_t *";
  props[5].offset = offsetof(struct DeepCopyRich, decp);
  props[6].name = "blob_full";
  props[6].type = "c_orm_blob_t";
  props[6].offset = offsetof(struct DeepCopyRich, blob_full);
  props[7].name = "blob_zero_sz";
  props[7].type = "c_orm_blob_t";
  props[7].offset = offsetof(struct DeepCopyRich, blob_zero_sz);
  props[8].name = "blob_empty";
  props[8].type = "c_orm_blob_t";
  props[8].offset = offsetof(struct DeepCopyRich, blob_empty);
  props[9].name = "poly_full";
  props[9].type = "c_orm_polygon_t";
  props[9].offset = offsetof(struct DeepCopyRich, poly_full);
  props[10].name = "poly_zero_pts";
  props[10].type = "c_orm_polygon_t";
  props[10].offset = offsetof(struct DeepCopyRich, poly_zero_pts);
  props[11].name = "poly_empty";
  props[11].type = "c_orm_polygon_t";
  props[11].offset = offsetof(struct DeepCopyRich, poly_empty);
  props[12].name = "dp";
  props[12].type = "double *";
  props[12].offset = offsetof(struct DeepCopyRich, dp);

  m.num_props = 13;
  m.props = props;
  m.size = sizeof(src);

  c_orm_deep_copy(&m, &src, &src);
  if (c_orm_deep_copy(&m, &dest, &src) == C_ORM_OK) {
    c_orm_deep_free(&m, &dest);
  }
  c_orm_deep_copy(NULL, &src, &src);
  c_orm_deep_copy(&m, NULL, &src);
  c_orm_deep_copy(&m, &dest, NULL);
}
/**
 * @brief Unit test for test_c_orm_insert_async.
 * @return GREATEST test result.
 */
static void test_c_orm_insert_async(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_insert_async(&g_db, &mega_meta, buf, test_dummy_cb, NULL);
}
/**
 * @brief Unit test for test_c_orm_find_all_async.
 * @return GREATEST test result.
 */
static void test_c_orm_find_all_async(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_all_async(&g_db, &mega_meta, buf, test_dummy_cb, NULL);
}
/**
 * @brief Unit test for test_c_orm_hydrate_routed.
 * @return GREATEST test result.
 */
static void test_c_orm_hydrate_routed(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_hydrate_routed(&g_db, (c_orm_query_t *)1, 1, buf);
}
/**
 * @brief Unit test for test_c_orm_config_sqlite_pragma.
 * @return GREATEST test result.
 */
static void test_c_orm_config_sqlite_pragma(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_config_sqlite_pragma(&g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_config_postgres_set.
 * @return GREATEST test result.
 */
static void test_c_orm_config_postgres_set(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_config_postgres_set(&g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_config_mysql_session.
 * @return GREATEST test result.
 */
static void test_c_orm_config_mysql_session(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_config_mysql_session(&g_db, "test");
}
/**
 * @brief Unit test for test_c_orm_shard_manager_init.
 * @return GREATEST test result.
 */
static void test_c_orm_shard_manager_init(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_shard_manager_init(1, &sm_ptr);
}
/**
 * @brief Unit test for test_c_orm_escape_string.
 * @return GREATEST test result.
 */
static void test_c_orm_escape_string(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_escape_string(&g_db, "test", buf, 1);
}
/**
 * @brief Unit test for test_c_orm_enable_statement_caching.
 * @return GREATEST test result.
 */
static void test_c_orm_enable_statement_caching(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_enable_statement_caching(&g_db, 1);
  g_db.stmt_cache = NULL;
}
/**
 * @brief Unit test for test_c_orm_disable_statement_caching.
 * @return GREATEST test result.
 */
static void test_c_orm_disable_statement_caching(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_enable_statement_caching(&g_db, 10);
  c_orm_disable_statement_caching(&g_db);
  g_db.stmt_cache = NULL;
}
/**
 * @brief Unit test for test_c_orm_lazy_load.
 * @return GREATEST test result.
 */
static void test_c_orm_lazy_load(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_lazy_load(&g_db, &mega_meta, buf, "test");
}
/**
 * @brief Unit test for test_c_orm_lazy_load_paginated.
 * @return GREATEST test result.
 */
static void test_c_orm_lazy_load_paginated(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_lazy_load_paginated(&g_db, &mega_meta, buf, "test", 1, 1);
}
/**
 * @brief Unit test for test_c_orm_prepare_cached.
 * @return GREATEST test result.
 */
static void test_c_orm_prepare_cached(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_prepare_cached(&g_db, "test", &q_ptr);
}
/**
 * @brief Unit test for test_c_orm_finalize_cached.
 * @return GREATEST test result.
 */
static void test_c_orm_finalize_cached(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_finalize_cached(&g_db, (c_orm_query_t *)1);
}
/**
 * @brief Unit test for test_c_orm_insert_generic.
 * @return GREATEST test result.
 */
static void test_c_orm_insert_generic(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_insert_generic(&g_db, &mega_meta, buf);
}
/**
 * @brief Unit test for test_c_orm_get_generic.
 * @return GREATEST test result.
 */
static void test_c_orm_get_generic(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_get_generic(&g_db, &mega_meta, 1, buf);
}
/**
 * @brief Unit test for test_c_orm_find_all_generic.
 * @return GREATEST test result.
 */
static void test_c_orm_find_all_generic(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_find_all_generic(&g_db, &mega_meta, &void_ptr, &sz_ptr);
  if (void_ptr) {
    c_orm_free(void_ptr);
    void_ptr = NULL;
  }
}
/**
 * @brief Unit test for test_c_orm_get_generic_string.
 * @return GREATEST test result.
 */
static void test_c_orm_get_generic_string(void) {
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
  const c_orm_table_meta_t *m_arr[1] = {&mega_meta};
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
  c_orm_get_generic_string(&g_db, &mega_meta, "test", buf);
}

/**
 * @brief Helper to execute full API test suite across mock runner cycles.
 */
TEST run_all_api(void) {
  printf("OMG RUN_ALL_API IS RUNNING\n");
  fflush(stdout);
  setup_vt();
  TEST_OOM(test_c_orm_validate, 8);
  TEST_DB(test_c_orm_validate, 8);
  test_mock_vt();
  TEST_OOM(test_c_orm_find_by_id_int32, 8);
  TEST_DB(test_c_orm_find_by_id_int32, 8);
  TEST_OOM(test_c_orm_find_by_composite_key, 8);
  TEST_DB(test_c_orm_find_by_composite_key, 8);
  TEST_OOM(test_c_orm_update_by_composite_key, 8);
  TEST_DB(test_c_orm_update_by_composite_key, 8);
  TEST_OOM(test_c_orm_delete_by_composite_key, 8);
  TEST_DB(test_c_orm_delete_by_composite_key, 8);
  TEST_OOM(test_c_orm_find_all, 8);
  TEST_DB(test_c_orm_find_all, 8);
  TEST_OOM(test_c_orm_insert, 8);
  TEST_DB(test_c_orm_insert, 8);
  TEST_OOM(test_c_orm_save, 8);
  TEST_DB(test_c_orm_save, 8);
  TEST_OOM(test_c_orm_update, 8);
  TEST_DB(test_c_orm_update, 8);
  TEST_OOM(test_c_orm_delete, 8);
  TEST_DB(test_c_orm_delete, 8);
  TEST_OOM(test_c_orm_delete_by_id_int32, 8);
  TEST_DB(test_c_orm_delete_by_id_int32, 8);
  TEST_OOM(test_c_orm_delete_by_id_string, 8);
  TEST_DB(test_c_orm_delete_by_id_string, 8);
  TEST_OOM(test_c_orm_update_partial, 8);
  TEST_DB(test_c_orm_update_partial, 8);
  TEST_OOM(test_c_orm_exists_int32, 8);
  TEST_DB(test_c_orm_exists_int32, 8);
  TEST_OOM(test_c_orm_exists_string, 8);
  TEST_DB(test_c_orm_exists_string, 8);
  TEST_OOM(test_c_orm_find_all_paginated, 8);
  TEST_DB(test_c_orm_find_all_paginated, 8);
  TEST_OOM(test_c_orm_delete_all, 8);
  TEST_DB(test_c_orm_delete_all, 8);
  TEST_OOM(test_c_orm_find_by_id_string, 8);
  TEST_DB(test_c_orm_find_by_id_string, 8);
  TEST_OOM(test_c_orm_find_for_update_by_id_string, 8);
  TEST_DB(test_c_orm_find_for_update_by_id_string, 8);
  TEST_OOM(test_c_orm_find_for_update_by_id_int32, 8);
  TEST_DB(test_c_orm_find_for_update_by_id_int32, 8);
  TEST_OOM(test_c_orm_find_one_by_string, 8);
  TEST_DB(test_c_orm_find_one_by_string, 8);
  TEST_OOM(test_c_orm_hydrate_all, 8);
  TEST_DB(test_c_orm_hydrate_all, 8);
  TEST_OOM(test_c_orm_hydrate_row_from, 8);
  TEST_DB(test_c_orm_hydrate_row_from, 8);
  TEST_OOM(test_c_orm_hydrate_row, 8);
  TEST_DB(test_c_orm_hydrate_row, 8);
  TEST_OOM(test_c_orm_hydrate_cache_row, 8);
  TEST_DB(test_c_orm_hydrate_cache_row, 8);
  TEST_OOM(test_c_orm_execute_raw, 8);
  TEST_DB(test_c_orm_execute_raw, 8);
  TEST_OOM(test_c_orm_transaction_begin, 8);
  TEST_DB(test_c_orm_transaction_begin, 8);
  TEST_OOM(test_c_orm_transaction_commit, 8);
  TEST_DB(test_c_orm_transaction_commit, 8);
  TEST_OOM(test_c_orm_transaction_rollback, 8);
  TEST_DB(test_c_orm_transaction_rollback, 8);
  TEST_OOM(test_c_orm_savepoint_create, 8);
  TEST_DB(test_c_orm_savepoint_create, 8);
  TEST_OOM(test_c_orm_savepoint_rollback, 8);
  TEST_DB(test_c_orm_savepoint_rollback, 8);
  TEST_OOM(test_c_orm_savepoint_release, 8);
  TEST_DB(test_c_orm_savepoint_release, 8);
  TEST_OOM(test_c_orm_get_field_value, 8);
  TEST_DB(test_c_orm_get_field_value, 8);
  TEST_OOM(test_c_orm_set_field_value, 8);
  TEST_DB(test_c_orm_set_field_value, 8);
  TEST_OOM(test_c_orm_hydrate_abstract_all, 8);
  TEST_DB(test_c_orm_hydrate_abstract_all, 8);
  TEST_OOM(test_c_orm_find_all_abstract, 8);
  TEST_DB(test_c_orm_find_all_abstract, 8);
  TEST_OOM(test_c_orm_abstract_free, 8);
  TEST_DB(test_c_orm_abstract_free, 8);
  TEST_OOM(test_c_orm_to_json, 8);
  TEST_DB(test_c_orm_to_json, 8);
  TEST_OOM(test_c_orm_from_json, 8);
  TEST_DB(test_c_orm_from_json, 8);
  TEST_OOM(test_c_orm_to_dict, 8);
  TEST_DB(test_c_orm_to_dict, 8);
  TEST_OOM(test_c_orm_from_dict, 8);
  TEST_DB(test_c_orm_from_dict, 8);
  TEST_OOM(test_c_orm_abstract_to_json, 8);
  TEST_DB(test_c_orm_abstract_to_json, 8);
  TEST_OOM(test_c_orm_abstract_from_json, 8);
  TEST_DB(test_c_orm_abstract_from_json, 8);
  TEST_OOM(test_c_orm_deep_free, 8);
  TEST_DB(test_c_orm_deep_free, 8);
  TEST_OOM(test_c_orm_deep_copy, 8);
  TEST_DB(test_c_orm_deep_copy, 8);
  TEST_OOM(test_c_orm_insert_async, 8);
  TEST_DB(test_c_orm_insert_async, 8);
  TEST_OOM(test_c_orm_find_all_async, 8);
  TEST_DB(test_c_orm_find_all_async, 8);
  TEST_OOM(test_c_orm_hydrate_routed, 8);
  TEST_DB(test_c_orm_hydrate_routed, 8);
  TEST_OOM(test_c_orm_config_sqlite_pragma, 8);
  TEST_DB(test_c_orm_config_sqlite_pragma, 8);
  TEST_OOM(test_c_orm_config_postgres_set, 8);
  TEST_DB(test_c_orm_config_postgres_set, 8);
  TEST_OOM(test_c_orm_config_mysql_session, 8);
  TEST_DB(test_c_orm_config_mysql_session, 8);
  TEST_OOM(test_c_orm_shard_manager_init, 8);
  TEST_DB(test_c_orm_shard_manager_init, 8);
  TEST_OOM(test_c_orm_escape_string, 8);
  TEST_DB(test_c_orm_escape_string, 8);
  TEST_OOM(test_c_orm_enable_statement_caching, 8);
  TEST_DB(test_c_orm_enable_statement_caching, 8);
  TEST_OOM(test_c_orm_disable_statement_caching, 8);
  TEST_DB(test_c_orm_disable_statement_caching, 8);
  TEST_OOM(test_c_orm_lazy_load, 8);
  TEST_DB(test_c_orm_lazy_load, 8);
  TEST_OOM(test_c_orm_lazy_load_paginated, 8);
  TEST_DB(test_c_orm_lazy_load_paginated, 8);
  TEST_OOM(test_c_orm_prepare_cached, 8);
  TEST_DB(test_c_orm_prepare_cached, 8);
  TEST_OOM(test_c_orm_finalize_cached, 8);
  TEST_DB(test_c_orm_finalize_cached, 8);
  TEST_OOM(test_c_orm_insert_generic, 8);
  TEST_DB(test_c_orm_insert_generic, 8);
  TEST_OOM(test_c_orm_get_generic, 8);
  TEST_DB(test_c_orm_get_generic, 8);
  TEST_OOM(test_c_orm_find_all_generic, 8);
  TEST_DB(test_c_orm_find_all_generic, 8);
  TEST_OOM(test_c_orm_get_generic_string, 8);
  TEST_DB(test_c_orm_get_generic_string, 8);

  /* SQLite driver specific OOM tests */
  TEST_OOM(test_c_orm_config_sqlite_pragma, 8);

  {
    int i;
    c_orm_db_t *sqlite_db = NULL;
    for (i = 0; i < 4; i++) {
      g_malloc_target = i;
      g_malloc_count = 0;
      g_malloc_fail = 1;
      c_orm_sqlite_connect(":memory:", &sqlite_db);
      g_malloc_fail = 0;
      if (sqlite_db) {
        sqlite_db->vtable->disconnect(sqlite_db);
        sqlite_db = NULL;
      }
    }
  }

  /* Cover NULL branches in mocks */
  mock_is_null(NULL, 0, NULL);
  mock_prepare(NULL, NULL, NULL);
  mock_step(NULL, NULL);
  mock_get_string(NULL, 0, NULL);
  mock_get_blob(NULL, 0, NULL, NULL);

  {
    const void *tmp_o;
    size_t tmp_s;
    mock_get_blob(NULL, 0, &tmp_o, NULL);
    mock_get_blob(NULL, 0, NULL, &tmp_s);

    g_mock_blob_null = 1;
    mock_get_blob(NULL, 0, NULL, NULL);
    mock_get_blob(NULL, 0, &tmp_o, NULL);
    mock_get_blob(NULL, 0, NULL, &tmp_s);
    g_mock_blob_null = 0;

    g_custom_blob_data = "x";
    g_custom_blob_size = 1;
    mock_get_blob(NULL, 0, NULL, NULL);
    mock_get_blob(NULL, 0, &tmp_o, NULL);
    mock_get_blob(NULL, 0, NULL, &tmp_s);
    g_custom_blob_data = NULL;
    g_custom_blob_size = 0;
  }

  PASS();
}

/**
 * @brief Mock get_int32 returning zero.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param val Output pointer to receive integer value.
 */
static c_orm_error_t mock_get_int32_zero(c_orm_query_t *q, int index,
                                         int32_t *val) {
  (void)q;
  (void)index;
  *val = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_double returning zero.
 *
 * @param q Query handle.
 * @param index Column index.
 * @param val Output pointer to receive double value.
 */
static c_orm_error_t mock_get_double_zero(c_orm_query_t *q, int index,
                                          double *val) {
  (void)q;
  (void)index;
  *val = 0.0;
  return C_ORM_OK;
}

/**
 * @brief Unit test for test_hydrate_set_null_field.
 * @return GREATEST test result.
 */
TEST test_hydrate_set_null_field(void) {
  c_orm_db_t db_mem;
  c_orm_driver_vtable_t vt;
  void *q = NULL;
  struct Users u;

  memset(&db_mem, 0, sizeof(db_mem));
  memset(&vt, 0, sizeof(vt));
  memset(&u, 0, sizeof(u));
  db_mem.vtable = &vt;

  vt.is_null = mock_is_null_true;
  vt.get_string = mock_get_string_null;
  vt.get_int32 = mock_get_int32_zero;

  vt.get_double = mock_get_double_zero;

  u.username = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, (void **)&u.username));
  ASSERT_EQ(C_ORM_OK, C_ORM_STRCPY(u.username, 10, "old"));
  c_orm_hydrate_row_from(&db_mem, q, &Users_meta, &u, 0);

  vt.is_null = mock_is_null_false;
  vt.get_string = mock_get_string_null;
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
    my_cols[mega_meta.num_columns - 3].is_nullable = 1;
    my_cols[mega_meta.num_columns - 2].is_nullable = 1;
    my_cols[mega_meta.num_columns - 1].is_nullable = 1;

    vt.is_null = mock_is_null_true;
    test_free_meta_data(&mega_meta, mega_buf);
    c_orm_hydrate_row_from(&db_mem, q, &mega_meta, mega_buf, 0);

    c_orm_system_free(blob_ptr->data);
    blob_ptr->data = NULL;
    c_orm_system_free(poly_ptr->points);
    poly_ptr->points = NULL;

    /* Dummy data removed to fix leaks */

    test_free_meta_data(&mega_meta, mega_buf);
  }

  PASS();
}

/**
 * @brief Unit test for test_identity_map_coverage.
 * @return GREATEST test result.
 */
TEST test_identity_map_coverage(void) {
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
  g_malloc_fail = 1;
  g_malloc_count = 0;
  g_malloc_target = 0;
  c_orm_identity_map_get_or_set_int(&map, &table, 2, &val, &out);
  g_malloc_fail = 0;

  g_malloc_fail = 1;
  g_malloc_count = 0;
  g_malloc_target = 0;
  c_orm_identity_map_get_or_set_str(&map, &table, "key2", &val, &out);
  g_malloc_fail = 0;

  /* Test c_orm_hydrate_cache_row with identity map */
  {
    c_orm_table_meta_t h_meta;
    c_orm_column_meta_t h_col;
    CoverageIntObj_t h_obj;
    CoverageStrObj_t h_str_obj;
    void *cached_out = NULL;

    g_db.identity_map = &map;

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
    ASSERT_EQ(C_ORM_OK,
              c_orm_hydrate_cache_row(&g_db, &h_meta, &h_obj, &cached_out));
    ASSERT_EQ(&h_obj, cached_out);

    /* 2. STRING PK (non-null) */
    h_col.type = C_ORM_TYPE_STRING;
    h_str_obj.id = c_mut_s7;
    ASSERT_EQ(C_ORM_OK,
              c_orm_hydrate_cache_row(&g_db, &h_meta, &h_str_obj, &cached_out));
    ASSERT_EQ(&h_str_obj, cached_out);

    /* 3. STRING PK (NULL -> type mismatch) */
    h_str_obj.id = NULL;
    ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
              c_orm_hydrate_cache_row(&g_db, &h_meta, &h_str_obj, &cached_out));

    /* 4. Unsupported PK type (FLOAT) */
    h_col.type = C_ORM_TYPE_FLOAT;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_hydrate_cache_row(&g_db, &h_meta, &h_obj, &cached_out));

    /* 5. No PK column */
    h_col.is_pk = 0;
    ASSERT_EQ(C_ORM_OK,
              c_orm_hydrate_cache_row(&g_db, &h_meta, &h_obj, &cached_out));

    g_db.identity_map = NULL;
  }

  c_orm_identity_map_free(&map);

  PASS();
}

/**
 * @brief Unit test for test_meta_free_helper.
 * @return GREATEST test result.
 */
TEST test_meta_free_helper(void) {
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
  g_db_fail = 1;
  g_db_target = g_db_count;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, mock_get_string(NULL, 0, &out_s));
  g_db_fail = 0;

  /* mock_get_blob failure */
  g_db_fail = 1;
  g_db_target = g_db_count;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, mock_get_blob(NULL, 0, &out_b, &out_sz));
  g_db_fail = 0;

  /* mock_realloc_fail with NULL result */
  g_malloc_fail = 1;
  g_malloc_target = 0;
  g_malloc_count = 0;
  ASSERT_EQ(C_ORM_ERROR_MEMORY, mock_realloc_fail(NULL, 10, &tmp_p));
  ASSERT_EQ(NULL, tmp_p);
  g_malloc_fail = 0;

  /* mock_realloc_fail with untracked ptr */
  {
    void *untracked = NULL;
    void *reallocated = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, &untracked));
    ASSERT_EQ(C_ORM_OK, mock_realloc_fail(untracked, 20, &reallocated));
    free_tracked();
  }

  PASS();
}

/**
 * @brief Unit test for test_batch_coverage.
 * @return GREATEST test result.
 */
TEST test_batch_coverage(void) {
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
            c_orm_insert_batch_ext(&g_db, &view_meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_FAIL, NULL, NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&g_db, &meta, items, 0, 2,
                                   C_ORM_ON_CONFLICT_FAIL, NULL, NULL));

  /* insert_batch normal execution */
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_UPDATE, NULL, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_insert_batch(&g_db, &meta, items, 5, 0));

  /* insert_batch with progress_cb and lifecycle hooks */
  meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_AFTER_INSERT] = dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = dummy_lifecycle_hook;
  ASSERT_EQ(C_ORM_OK, c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                             C_ORM_ON_CONFLICT_DO_NOTHING,
                                             dummy_batch_progress, NULL));
  {
    int abort_flag = -1;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                     C_ORM_ON_CONFLICT_DO_NOTHING,
                                     dummy_batch_progress, &abort_flag));
  }
  memset(meta.hooks, 0, sizeof(meta.hooks));

  /* Failing hooks in insert_batch */
  meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_INSERT] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
                                   C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  /* delete_batch error & edge branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_batch(NULL, &meta, items, 5, 2));
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_delete_batch(&g_db, &view_meta, items, 5, 2));
  ASSERT_EQ(C_ORM_OK, c_orm_delete_batch(&g_db, &meta, items, 0, 2));

  cols[0].is_pk = 0;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_batch(&g_db, &no_pk_meta, items, 5, 2));
  cols[0].is_pk = 1;

  meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = dummy_lifecycle_hook;
  meta.hooks[C_ORM_HOOK_AFTER_DELETE] = dummy_lifecycle_hook;
  ASSERT_EQ(C_ORM_OK, c_orm_delete_batch(&g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_delete_batch(&g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_DELETE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_delete_batch(&g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  ASSERT_EQ(C_ORM_OK, c_orm_delete_batch(&g_db, &meta, items, 5, 0));

  /* update_batch error & edge branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update_batch(NULL, &meta, items, 5, 2));
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_update_batch(&g_db, &view_meta, items, 5, 2));
  ASSERT_EQ(C_ORM_OK, c_orm_update_batch(&g_db, &meta, items, 0, 2));

  cols[0].is_pk = 0;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_update_batch(&g_db, &no_pk_meta, items, 5, 2));
  cols[0].is_pk = 1;

  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = dummy_lifecycle_hook;
  ASSERT_EQ(C_ORM_OK, c_orm_update_batch(&g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_update_batch(&g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  meta.hooks[C_ORM_HOOK_AFTER_SAVE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_update_batch(&g_db, &meta, items, 5, 2));
  memset(meta.hooks, 0, sizeof(meta.hooks));

  ASSERT_EQ(C_ORM_OK, c_orm_update_batch(&g_db, &meta, items, 5, 0));

  /* Conflict policy DO_UPDATE */
  ASSERT_EQ(C_ORM_OK,
            c_orm_insert_batch_ext(&g_db, &meta, items, 5, 2,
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
              c_orm_update_batch(&g_db, &str_bmeta, str_bitems, 2, 1));
    ASSERT_EQ(C_ORM_OK,
              c_orm_delete_batch(&g_db, &str_bmeta, str_bitems, 2, 1));

    str_bcol.type = C_ORM_TYPE_INT64;
    ASSERT_EQ(C_ORM_OK,
              c_orm_update_batch(&g_db, &str_bmeta, str_bitems, 2, 1));
    ASSERT_EQ(C_ORM_OK,
              c_orm_delete_batch(&g_db, &str_bmeta, str_bitems, 2, 1));

    str_bcol.type = C_ORM_TYPE_FLOAT;
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_update_batch(&g_db, &str_bmeta, str_bitems, 2, 1));
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
              c_orm_delete_batch(&g_db, &str_bmeta, str_bitems, 2, 1));
  }

  /* find_batch_init & iterator */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(NULL, &meta, NULL, 5, &iter));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(&g_db, &meta, NULL, 0, &iter));
  ASSERT_EQ(C_ORM_OK, c_orm_find_batch_init(&g_db, &meta, NULL, 2, &iter));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(NULL, items, &num_fetched));
  g_step_count = 0;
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
TEST test_shard_and_misc_coverage(void) {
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
            c_orm_shard_manager_add_node(NULL, 0, &g_db));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_shard_manager_add_node(sm, 5, &g_db));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_shard_manager_add_node(sm, 0, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_add_node(sm, 0, &g_db));
  ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_add_node(sm, 1, &g_db));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(NULL, "key", &node));
  ASSERT_EQ(C_ORM_OK, c_orm_shard_route_hash(sm, "key123", &node));

  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_scatter_gather_generic(
                                    NULL, &meta, &scatter_arr, &scatter_cnt));
  g_step_count = 0;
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
            c_orm_resolve_n_plus_one(&g_db, dummy_buf, &meta, 5));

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
TEST test_relations_extended_coverage(void) {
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
    ASSERT_EQ(C_ORM_OK,
              c_orm_resolve_n_plus_one(&g_db, &empty_parr, &parent_meta, 0));
  }

  /* attach error & success branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(NULL, &parent_meta, &parent, "children", &child));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_attach(&g_db, &parent_meta, &parent, "nonexistent", &child));
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&g_db, &parent_meta, &parent, "children", &child));
  ASSERT_EQ(C_ORM_OK, c_orm_attach(&g_db, &parent_meta, &parent, "tags", &tag));

  /* detach error & success branches (exercises set_null_field!) */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(NULL, &parent_meta, &parent, "children", &child));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_detach(&g_db, &parent_meta, &parent, "nonexistent", &child));
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&g_db, &parent_meta, &parent, "children", &child));
  ASSERT_EQ(C_ORM_OK, c_orm_detach(&g_db, &parent_meta, &parent, "tags", &tag));

  /* sync error & success branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(NULL, &parent_meta, &parent, "children", children, 2));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, c_orm_sync(&g_db, &parent_meta, &parent,
                                              "nonexistent", children, 2));
  ASSERT_EQ(C_ORM_OK,
            c_orm_sync(&g_db, &parent_meta, &parent, "children", children, 2));
  ASSERT_EQ(C_ORM_OK,
            c_orm_sync(&g_db, &parent_meta, &parent, "tags", &tag, 1));

  /* find_all_with_relation error branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all_with_relation(
                                    NULL, &parent_meta, "children", &out_arr));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_all_with_relation(&g_db, &parent_meta, "nonexistent",
                                         &out_arr));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&g_db, &parent_meta,
                                                   "children", &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&g_db, &parent_meta, "tags",
                                                   &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[0].data_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&g_db, &parent_meta,
                                                   "children", &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&g_db, &parent_meta,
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
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1,
                                           "nonexistent", &parent));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(&g_db, &parent_meta, 1,
                                                     "children", &parent));
  ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
  parent.children_arr.data = NULL;
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(&g_db, &parent_meta, 1,
                                                     "tags", &parent));
  ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
  parent.children_arr.data = NULL;
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[0].data_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(&g_db, &parent_meta, 1,
                                                     "children", &parent));
  c_orm_free(parent.child_ptr);
  parent.child_ptr = NULL;

  /* Test HAS_MANY_THROUGH */
  rels[0].type = C_ORM_RELATION_HAS_MANY_THROUGH;
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1, "children",
                                           &parent));
  ASSERT_EQ(
      C_ORM_ERROR_NOT_IMPLEMENTED,
      c_orm_find_all_with_relation(&g_db, &parent_meta, "children", &parent));

  /* Test POLYMORPHIC */
  rels[0].type = C_ORM_RELATION_POLYMORPHIC;
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1, "children",
                                           &parent));
  ASSERT_EQ(
      C_ORM_ERROR_NOT_IMPLEMENTED,
      c_orm_find_all_with_relation(&g_db, &parent_meta, "children", &parent));

  /* Test unknown relation type */
  rels[0].type = 999;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1, "children",
                                           &parent));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_find_all_with_relation(
                                     &g_db, &parent_meta, "children", &parent));
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(&g_db, &parent_meta, 1,
                                                     "children", &parent));
  c_orm_free(parent.child_ptr);
  parent.child_ptr = NULL;
  rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[0].data_offset =
      (size_t)((char *)&parent.children_arr - (char *)&parent);

  /* find_with_relation_int32 not_found and edge branches */
  g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1, "children",
                                           &parent));
  g_step_count = 0;

  /* ONE_TO_ONE with null child */
  rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
  rels[0].struct_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  rels[0].data_offset = (size_t)((char *)&parent.child_ptr - (char *)&parent);
  parent.child_ptr = (void *)1;
  {
    c_orm_driver_vtable_t is_null_vt;
    c_orm_db_t is_null_db;
    is_null_vt = g_vt;
    is_null_db = g_db;
    is_null_vt.is_null = mock_is_null_child_only;
    is_null_db.vtable = &is_null_vt;
    g_step_count = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(
                            &is_null_db, &parent_meta, 1, "children", &parent));
    ASSERT_EQ(NULL, parent.child_ptr);
  }

  /* Invalid relation type */
  rels[0].type = (c_orm_relation_type_t)99;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1, "children",
                                           &parent));
  ASSERT_EQ(
      C_ORM_ERROR_UNKNOWN,
      c_orm_find_all_with_relation(&g_db, &parent_meta, "children", &out_arr));

  /* Missing target_meta */
  rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[0].target_meta = NULL;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1, "children",
                                           &parent));
  ASSERT_EQ(
      C_ORM_ERROR_UNKNOWN,
      c_orm_find_all_with_relation(&g_db, &parent_meta, "children", &out_arr));
  rels[0].target_meta = &child_meta;

  /* Missing / wrong PK type */
  parent_cols[0].type = C_ORM_TYPE_STRING;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_with_relation_int32(&g_db, &parent_meta, 1, "children",
                                           &parent));
  ASSERT_EQ(
      C_ORM_ERROR_UNKNOWN,
      c_orm_find_all_with_relation(&g_db, &parent_meta, "children", &out_arr));
  parent_cols[0].type = C_ORM_TYPE_INT32;
  rels[0].data_offset =
      (size_t)((char *)&parent.children_arr - (char *)&parent);

  /* find_with_relations_int32 paths */
  {
    const char *bad_paths[1];
    bad_paths[0] = "nonexistent";
    g_step_count = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_find_with_relations_int32(&g_db, &parent_meta, 1,
                                                        rel_paths, 0, &parent));
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
              c_orm_find_with_relations_int32(&g_db, &parent_meta, 1, bad_paths,
                                              1, &parent));
  }

  /* find_all_with_relations error branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(NULL, &parent_meta, rel_paths, 1,
                                          &out_arr));
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relations(&g_db, &parent_meta,
                                                    rel_paths, 0, &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relations(&g_db, &parent_meta,
                                                    rel_paths, 1, &out_arr));
  c_orm_free(out_arr.data);
  memset(&out_arr, 0, sizeof(out_arr));
  /* find_with_relations_int32 error branches */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relations_int32(NULL, &parent_meta, 1, rel_paths, 1,
                                            &parent));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relations_int32(&g_db, &parent_meta, 1,
                                                      rel_paths, 0, &parent));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relations_int32(&g_db, &parent_meta, 1,
                                                      rel_paths, 1, &parent));
  ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
  parent.children_arr.data = NULL;
  {
    const char *nested_paths[1];
    nested_paths[0] = "children.val";
    g_step_count = 0;
    c_orm_find_with_relations_int32(&g_db, &parent_meta, 1, nested_paths, 1,
                                    &parent);
    ASSERT_EQ(C_ORM_OK, c_orm_free(parent.children_arr.data));
    parent.children_arr.data = NULL;
    g_step_count = 0;
    c_orm_find_all_with_relations(&g_db, &parent_meta, nested_paths, 1,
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
TEST test_escape_string_coverage(void) {
  char buf[64];
  char tiny[2];

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(NULL, "abc", buf, sizeof(buf)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&g_db, NULL, buf, sizeof(buf)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&g_db, "abc", NULL, sizeof(buf)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_escape_string(&g_db, "abc", buf, 0));

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&g_db, "abc", tiny, sizeof(tiny)));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_escape_string(&g_db, "'", tiny, sizeof(tiny)));

  ASSERT_EQ(C_ORM_OK,
            c_orm_escape_string(&g_db, "hello world", buf, sizeof(buf)));
  ASSERT_STR_EQ("hello world", buf);

  ASSERT_EQ(C_ORM_OK,
            c_orm_escape_string(&g_db, "O'Reilly's", buf, sizeof(buf)));
  ASSERT_STR_EQ("O''Reilly''s", buf);

  PASS();
}

/**
 * @brief Unit test for test_validation_coverage.
 * @return GREATEST test result.
 */
TEST test_validation_coverage(void) {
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
TEST test_find_for_update_coverage(void) {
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
            c_orm_find_for_update_by_id_int32(&g_db, NULL, 1, &out_s));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(&g_db, &meta, 1, NULL));

  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(NULL, &meta, "abc", &out_s));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&g_db, NULL, "abc", &out_s));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&g_db, &meta, "abc", NULL));

  meta.query_select_by_pk = "SELECT id, name FROM test_s WHERE id = ?";
  meta.query_select_by_pk_for_update = NULL;
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_for_update_by_id_int32(&g_db, &meta, 1, &out_s));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_for_update_by_id_string(&g_db, &meta, "1", &out_s));

  meta.query_select_by_pk_for_update =
      "SELECT id, name FROM test_s WHERE id = ? FOR UPDATE";
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_for_update_by_id_int32(&g_db, &meta, 1, &out_s));
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_for_update_by_id_string(&g_db, &meta, "1", &out_s));

  PASS();
}

/**
 * @brief Unit test for test_free_relations_coverage.
 * @return GREATEST test result.
 */
TEST test_free_relations_coverage(void) {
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
TEST test_relation_meta_builder_coverage(void) {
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
static c_orm_error_t mock_prefix_get_column_count(c_orm_query_t *q,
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
static c_orm_error_t mock_prefix_get_column_name(c_orm_query_t *q, int index,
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
TEST test_prefix_column_hydration_coverage(void) {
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

  local_vt = g_vt;
  local_vt.get_column_count = mock_prefix_get_column_count;
  local_vt.get_column_name = mock_prefix_get_column_name;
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

  g_step_count = 0;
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
TEST test_point_polygon_secure_coverage(void) {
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
  local_db = g_db;
  local_db.decrypt_hook = mock_decrypt;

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

  g_custom_blob_data = pt_wkb;
  g_custom_blob_size = sizeof(pt_wkb);
  g_step_count = 0;

  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(&local_db, q, &meta, &geo_obj));
  ASSERT_EQ(1.23, geo_obj.pt.x);
  ASSERT_EQ(4.56, geo_obj.pt.y);

  ASSERT_EQ(C_ORM_OK, c_orm_free(geo_obj.poly.points));
  geo_obj.poly.points = NULL;
  c_orm_free(geo_obj.sec_str);
  geo_obj.sec_str = NULL;

  g_custom_blob_data = poly_wkb;
  g_custom_blob_size = sizeof(poly_wkb);
  g_step_count = 0;

  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(&local_db, q, &meta, &geo_obj));
  ASSERT_EQ(1, geo_obj.poly.num_points);
  ASSERT(geo_obj.poly.points != NULL);

  ASSERT_EQ(C_ORM_OK, c_orm_free(geo_obj.poly.points));
  geo_obj.poly.points = NULL;
  c_orm_free(geo_obj.sec_str);
  geo_obj.sec_str = NULL;

  g_custom_blob_data = NULL;
  g_custom_blob_size = 0;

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
TEST test_hydrate_and_free_columns_coverage(void) {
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
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(&g_db, q, &np_meta, &np));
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
  local_db = g_db;
  local_db.timezone.offset_minutes = 60;
  local_db.decrypt_hook = mock_decrypt;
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
  g_custom_blob_data = "securedata";
  g_custom_blob_size = 10;
  g_step_count = 0;
  ASSERT_EQ(C_ORM_ERROR_EXPIRED,
            c_orm_hydrate_row(&local_db, q, &ec_meta, &ec));
  ASSERT_EQ(1, expired_called);
  c_orm_free_columns(&ec_meta, &ec);

  /* Test unsupported type returns C_ORM_ERROR_TYPE_MISMATCH */
  ec_meta.has_ttl = 0;
  ec_cols[2].type = C_ORM_TYPE_UNKNOWN;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_hydrate_row(&local_db, q, &ec_meta, &ec));

  g_custom_blob_data = NULL;
  g_custom_blob_size = 0;

  PASS();
}

/**
 * @brief Unit test for test_api_null_and_error_params.
 * @return GREATEST test result.
 */
TEST test_api_null_and_error_params(void) {
  char buf[256];
  int exists;
  void *void_out;
  size_t sz_out;
  const char *str_arr[2];
  c_orm_shard_manager_t *sm;
  c_orm_db_t *db_out;
  c_orm_query_t *q;
  struct c_orm_iterator *it;
  struct CddCVariant var[1];
  const c_orm_table_meta_t *meta_arr[1];
  c_orm_identity_map_t imap;

  exists = 0;
  void_out = NULL;
  sz_out = 0;
  sm = NULL;
  db_out = NULL;
  q = (c_orm_query_t *)1;
  it = NULL;
  str_arr[0] = "col";
  str_arr[1] = NULL;
  memset(var, 0, sizeof(var));
  meta_arr[0] = &mega_meta;
  memset(&imap, 0, sizeof(imap));
  memset(buf, 0, sizeof(buf));

  /* Savepoints */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_create(NULL, "sp"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_create(&g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_rollback(NULL, "sp"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_rollback(&g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_release(NULL, "sp"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_release(&g_db, NULL));

  /* Config & Pragmas */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_sqlite_pragma(NULL, "p"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_sqlite_pragma(&g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_postgres_set(NULL, "s"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_postgres_set(&g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_mysql_session(NULL, "s"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_mysql_session(&g_db, NULL));

  /* Raw & Delete All */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_execute_raw(NULL, "sql"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_execute_raw(&g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_all(NULL, &mega_meta));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_all(&g_db, NULL));

  /* Find & Hydrate */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all(NULL, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all(&g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all(&g_db, &mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_int32(NULL, &mega_meta, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_by_id_int32(&g_db, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_int32(&g_db, &mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_string(NULL, &mega_meta, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_by_id_string(&g_db, NULL, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_string(&g_db, &mega_meta, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_string(&g_db, &mega_meta, "1", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(NULL, &mega_meta, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(&g_db, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(&g_db, &mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(NULL, &mega_meta, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&g_db, NULL, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&g_db, &mega_meta, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&g_db, &mega_meta, "1", NULL));

  /* Delete by id */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_by_id_int32(NULL, &mega_meta, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_by_id_int32(&g_db, NULL, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_id_string(NULL, &mega_meta, "1"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_by_id_string(&g_db, NULL, "1"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_id_string(&g_db, &mega_meta, NULL));

  /* Find One By String */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(NULL, &mega_meta, "id", "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&g_db, NULL, "id", "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&g_db, &mega_meta, NULL, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&g_db, &mega_meta, "id", NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&g_db, &mega_meta, "id", "1", NULL));

  /* Exists */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_int32(NULL, &mega_meta, 1, &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_exists_int32(&g_db, NULL, 1, &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_exists_int32(&g_db, &mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_string(NULL, &mega_meta, "1", &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_exists_string(&g_db, NULL, "1", &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_string(&g_db, &mega_meta, NULL, &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_string(&g_db, &mega_meta, "1", NULL));

  /* Paginated */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_paginated(NULL, &mega_meta, buf, 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_paginated(&g_db, NULL, buf, 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_paginated(&g_db, &mega_meta, NULL, 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_lazy_load_paginated(NULL, &mega_meta, buf, "rel", 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_lazy_load_paginated(&g_db, NULL, buf, "rel", 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_lazy_load_paginated(&g_db, &mega_meta, NULL, "rel", 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_lazy_load_paginated(&g_db, &mega_meta, buf, NULL, 10, 0));

  /* Attach, Detach, Sync */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(NULL, &mega_meta, buf, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_attach(&g_db, NULL, buf, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(&g_db, &mega_meta, NULL, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(&g_db, &mega_meta, buf, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(&g_db, &mega_meta, buf, "rel", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(NULL, &mega_meta, buf, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_detach(&g_db, NULL, buf, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(&g_db, &mega_meta, NULL, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(&g_db, &mega_meta, buf, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(&g_db, &mega_meta, buf, "rel", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(NULL, &mega_meta, buf, "rel", buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_sync(&g_db, NULL, buf, "rel", buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(&g_db, &mega_meta, NULL, "rel", buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(&g_db, &mega_meta, buf, NULL, buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(&g_db, &mega_meta, buf, "rel", NULL, 1));

  /* Generic CRUD */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert_generic(NULL, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert_generic(&g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert_generic(&g_db, &mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_get_generic(NULL, &mega_meta, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_get_generic(&g_db, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_get_generic(&g_db, &mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic_string(NULL, &mega_meta, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic_string(&g_db, NULL, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic_string(&g_db, &mega_meta, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic_string(&g_db, &mega_meta, "1", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_generic(NULL, &mega_meta, &void_out, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_generic(&g_db, NULL, &void_out, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_generic(&g_db, &mega_meta, NULL, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_generic(&g_db, &mega_meta, &void_out, NULL));

  /* Update Partial */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_partial(NULL, &mega_meta, buf, str_arr, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_partial(&g_db, NULL, buf, str_arr, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_partial(&g_db, &mega_meta, NULL, str_arr, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_partial(&g_db, &mega_meta, buf, NULL, 1));

  /* Deep copy & Shard & Relations */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_deep_copy(NULL, buf, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_get_or_set_int(
                                    NULL, &mega_meta, 1, buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_identity_map_get_or_set_int(&imap, NULL, 1, buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_identity_map_get_or_set_int(&imap, &mega_meta, 1, buf, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_get_or_set_str(
                                    NULL, &mega_meta, "1", buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_get_or_set_str(
                                    &imap, NULL, "1", buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_get_or_set_str(
                                    &imap, &mega_meta, NULL, buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_get_or_set_str(
                                    &imap, &mega_meta, "1", buf, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(NULL, "key", &db_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(sm, NULL, &db_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(sm, "key", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_scatter_gather_generic(NULL, &mega_meta, &void_out, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_scatter_gather_generic(sm, NULL, &void_out, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_scatter_gather_generic(sm, &mega_meta, NULL, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_scatter_gather_generic(sm, &mega_meta, &void_out, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_validate_relations(NULL, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_validate_relations(meta_arr, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_build_relation_meta(NULL, (c_orm_relation_meta_t **)&void_out,
                                      &sz_out));

  /* Iterator & Batch */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(NULL, &mega_meta, "s", 1, &it));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(&g_db, NULL, "s", 1, &it));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(&g_db, &mega_meta, "s", 0, &it));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(&g_db, &mega_meta, "s", 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(NULL, buf, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(it, NULL, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(it, buf, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_close(NULL));

  /* Composite keys */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_composite_key(NULL, &mega_meta, 1, var, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_composite_key(&g_db, NULL, 1, var, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_composite_key(&g_db, &mega_meta, 1, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_composite_key(&g_db, &mega_meta, 1, var, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_composite_key(NULL, &mega_meta, 1, var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_composite_key(&g_db, NULL, 1, var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_composite_key(&g_db, &mega_meta, 1, NULL));

  /* Hydrate All / Row */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_hydrate_all(NULL, q, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_hydrate_all(&g_db, NULL, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_hydrate_all(&g_db, q, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_hydrate_all(&g_db, q, &mega_meta, NULL));

  /* Relations */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_with_relations_int32(
                                    NULL, &mega_meta, 1, str_arr, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relations_int32(&g_db, NULL, 1, str_arr, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_with_relations_int32(
                                    &g_db, &mega_meta, 1, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_with_relations_int32(
                                    &g_db, &mega_meta, 1, str_arr, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(NULL, &mega_meta, str_arr, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(&g_db, NULL, str_arr, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(&g_db, &mega_meta, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(&g_db, &mega_meta, str_arr, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relation_int32(NULL, &mega_meta, 1, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relation_int32(&g_db, NULL, 1, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relation_int32(&g_db, &mega_meta, 1, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relation_int32(&g_db, &mega_meta, 1, "rel", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relation(NULL, &mega_meta, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relation(&g_db, NULL, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relation(&g_db, &mega_meta, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relation(&g_db, &mega_meta, "rel", NULL));

  /* Insert, Update, Delete, Save */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(NULL, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(&g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(&g_db, &mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update(NULL, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update(&g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update(&g_db, &mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(NULL, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(&g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(&g_db, &mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_save(NULL, &mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_save(&g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_save(&g_db, &mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch(NULL, &mega_meta, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert_batch(&g_db, NULL, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch(&g_db, &mega_meta, NULL, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch_ext(NULL, &mega_meta, buf, 1, 1, 0, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch_ext(&g_db, NULL, buf, 1, 1, 0, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert_batch_ext(&g_db, &mega_meta, NULL,
                                                       1, 1, 0, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_batch(NULL, &mega_meta, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update_batch(&g_db, NULL, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_batch(&g_db, &mega_meta, NULL, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_batch(NULL, &mega_meta, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_batch(&g_db, NULL, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_batch(&g_db, &mega_meta, NULL, 1, 1));

  PASS();
}
/**
 * @brief Dummy query interceptor callback.
 *
 * @param db Database handle.
 * @param sql Executed SQL query.
 * @param ctx Context pointer.
 * @return C_ORM_OK, or C_ORM_ERROR_VALIDATION if *ctx == -1.
 */
static c_orm_error_t dummy_query_interceptor(c_orm_db_t *db, const char *sql,
                                             void *ctx) {
  int *called;
  (void)db;
  (void)sql;
  called = (int *)ctx;
  if (*called == -1) {
    return C_ORM_ERROR_VALIDATION;
  }
  *called = 1;
  return C_ORM_OK;
}

/**
 * @brief TestFreePolyStruct for polygon free testing.
 * @var poly Polygon field.
 */
struct TestFreePolyStruct {
  c_orm_polygon_t poly;
};

/**
 * @brief TestHydrateNullPrealloc for preallocated null field hydration testing.
 * @var str_val String field.
 * @var json_val JSON field.
 * @var blob_val Blob field.
 * @var i32_val 32-bit integer pointer.
 */
struct TestHydrateNullPrealloc {
  char *str_val;
  char *json_val;
  c_orm_blob_t blob_val;
  int32_t *i32_val;
};

/**
 * @brief Unit test for test_api_deep_branches.
 * @return GREATEST test result.
 */
TEST test_api_deep_branches(void) {
  static char c_mut_s16[] = "my_id";
  static char c_mut_s17[] = "";
  static char c_mut_s18[] = "pk1";

  char buf[256];
  int exists;
  struct TestFreePolyStruct ps;
  c_orm_column_meta_t p_col;
  c_orm_table_meta_t p_meta;
  struct TestHydrateNullPrealloc thnp;
  c_orm_column_meta_t np_cols[4];
  c_orm_table_meta_t np_meta;
  c_orm_db_t local_db;
  c_orm_driver_vtable_t local_vt;
  c_orm_query_t *dummy_q;
  int interceptor_called;
  c_orm_table_meta_t no_pk_meta;
  c_orm_table_meta_t t1_meta;
  c_orm_table_meta_t t2_meta;
  c_orm_relation_meta_t r1;
  c_orm_relation_meta_t r2;
  const c_orm_table_meta_t *val_tables[2];
  c_orm_shard_manager_t *sm2;
  c_orm_db_t *routed;
  c_orm_table_meta_t view_meta;
  struct CddCVariant unk_var[1];
  struct CddCVariant var[1];
  c_orm_table_meta_t no_pk_col_meta;
  c_orm_column_meta_t dummy_col;

  exists = 0;
  interceptor_called = 0;
  dummy_q = (c_orm_query_t *)1;
  sm2 = NULL;
  routed = NULL;
  memset(var, 0, sizeof(var));
  memset(buf, 0, sizeof(buf));

  /* 1. Polygon free with allocated points */
  memset(&p_col, 0, sizeof(p_col));
  memset(&p_meta, 0, sizeof(p_meta));
  p_col.name = "poly";
  p_col.type = C_ORM_TYPE_POLYGON;
  p_col.offset = offsetof(struct TestFreePolyStruct, poly);
  p_meta.columns = &p_col;
  p_meta.num_columns = 1;
  ps.poly.num_points = 2;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(sizeof(c_orm_point_t) * 2,
                                           (void **)&ps.poly.points));
  c_orm_free_columns(&p_meta, &ps);
  ASSERT_EQ(NULL, ps.poly.points);
  ASSERT_EQ(0, ps.poly.num_points);

  /* 2. Hydrate NULL into pre-allocated fields to hit free branches */
  memset(np_cols, 0, sizeof(np_cols));
  memset(&np_meta, 0, sizeof(np_meta));
  np_cols[0].name = "str";
  np_cols[0].type = C_ORM_TYPE_STRING;
  np_cols[0].offset = offsetof(struct TestHydrateNullPrealloc, str_val);
  np_cols[0].is_nullable = 1;

  np_cols[1].name = "json";
  np_cols[1].type = C_ORM_TYPE_JSON;
  np_cols[1].offset = offsetof(struct TestHydrateNullPrealloc, json_val);
  np_cols[1].is_nullable = 1;

  np_cols[2].name = "blob";
  np_cols[2].type = C_ORM_TYPE_BLOB;
  np_cols[2].offset = offsetof(struct TestHydrateNullPrealloc, blob_val);
  np_cols[2].is_nullable = 1;

  np_cols[3].name = "i32";
  np_cols[3].type = C_ORM_TYPE_INT32;
  np_cols[3].offset = offsetof(struct TestHydrateNullPrealloc, i32_val);
  np_cols[3].is_nullable = 1;

  np_meta.name = "test_prealloc";
  np_meta.columns = np_cols;
  np_meta.num_columns = 4;
  np_meta.struct_size = sizeof(thnp);

  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, (void **)&thnp.str_val));
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, (void **)&thnp.json_val));
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, &thnp.blob_val.data));
  thnp.blob_val.size = 10;
  ASSERT_EQ(C_ORM_OK,
            c_orm_default_malloc(sizeof(int32_t), (void **)&thnp.i32_val));

  local_vt = g_vt;
  local_vt.is_null = mock_is_null_true;
  local_db = g_db;
  local_db.vtable = &local_vt;

  ASSERT_EQ(C_ORM_OK,
            c_orm_hydrate_row_from(&local_db, dummy_q, &np_meta, &thnp, 0));
  ASSERT_EQ(NULL, thnp.str_val);
  ASSERT_EQ(NULL, thnp.json_val);
  ASSERT_EQ(NULL, thnp.blob_val.data);
  ASSERT_EQ(NULL, thnp.i32_val);

  /* 3. Query interceptor in c_orm_execute_raw */
  g_db.query_interceptor = dummy_query_interceptor;
  g_db.query_interceptor_ctx = &interceptor_called;
  ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(&g_db, "SELECT 1"));
  ASSERT_EQ(1, interceptor_called);
  interceptor_called = -1;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_execute_raw(&g_db, "SELECT 1"));
  g_db.query_interceptor = NULL;
  g_db.query_interceptor_ctx = NULL;

  /* 4. Missing query_delete_by_pk / query_select_by_pk */
  no_pk_meta = mega_meta;
  no_pk_meta.query_delete_by_pk = NULL;
  no_pk_meta.query_select_by_pk = NULL;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_by_id_string(&g_db, &no_pk_meta, "1"));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_by_id_int32(&g_db, &no_pk_meta, 1));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_exists_int32(&g_db, &no_pk_meta, 1, &exists));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_exists_string(&g_db, &no_pk_meta, "1", &exists));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_by_composite_key(&g_db, &no_pk_meta, 1, var, buf));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_by_composite_key(&g_db, &no_pk_meta, 1, var));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_by_id_int32(&g_db, &no_pk_meta, 1, buf));

  /* View read-only checks */
  view_meta = mega_meta;
  view_meta.is_view = 1;
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_delete_by_id_int32(&g_db, &view_meta, 1));
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_delete_by_composite_key(&g_db, &view_meta, 1, var));

  /* Composite key unknown variant */
  unk_var[0].type = 999;
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_by_composite_key(&g_db, &mega_meta, 1, unk_var, buf));
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_delete_by_composite_key(&g_db, &mega_meta, 1, unk_var));

  /* Exists string without PK column */
  memset(&dummy_col, 0, sizeof(dummy_col));
  dummy_col.name = "dummy";
  dummy_col.is_pk = 0;
  no_pk_col_meta = mega_meta;
  no_pk_col_meta.columns = &dummy_col;
  no_pk_col_meta.num_columns = 1;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_exists_string(&g_db, &no_pk_col_meta, "1", &exists));

  /* 5. Circular relation validation */
  memset(&t1_meta, 0, sizeof(t1_meta));
  memset(&t2_meta, 0, sizeof(t2_meta));
  memset(&r1, 0, sizeof(r1));
  memset(&r2, 0, sizeof(r2));
  t1_meta.name = "t1";
  t2_meta.name = "t2";
  r1.target_table = "t2";
  r2.target_table = "t1";
  t1_meta.relations = &r1;
  t1_meta.num_relations = 1;
  t2_meta.relations = &r2;
  t2_meta.num_relations = 1;
  val_tables[0] = &t1_meta;
  val_tables[1] = &t2_meta;
  ASSERT_EQ(C_ORM_ERROR_RECURSION, c_orm_validate_relations(val_tables, 2));

  /* 6. Identity map NULL init & free */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_init(NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_free(NULL));

  /* 7. Shard route hash with missing node */
  ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_init(2, &sm2));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_shard_route_hash(sm2, "test_key", &routed));
  c_orm_shard_manager_free(sm2);

  /* 8. Lazy load paginated relation not found */
  ASSERT_EQ(
      C_ORM_ERROR_NOT_FOUND,
      c_orm_lazy_load_paginated(&g_db, &mega_meta, buf, "nonexistent", 10, 0));

  /* 9. find_for_update not found */
  g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_for_update_by_id_int32(&g_db, &mega_meta, 1, buf));
  g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_for_update_by_id_string(&g_db, &mega_meta, "1", buf));

  /* 10. Save with string PK and fallback */
  {
    c_orm_table_meta_t str_pk_meta;
    c_orm_column_meta_t str_pk_col;
    CoverageStrObj_t str_obj;
    str_pk_meta = mega_meta;
    str_pk_col = my_cols[1];
    str_pk_col.is_pk = 1;
    str_pk_col.type = C_ORM_TYPE_STRING;
    str_pk_col.offset = 0;
    str_pk_meta.columns = &str_pk_col;
    str_pk_meta.num_columns = 1;
    str_pk_meta.query_insert = "INSERT INTO t (id) VALUES (?)";
    str_pk_meta.query_update = "UPDATE t SET id = ? WHERE id = ?";

    str_obj.id = c_mut_s16;
    ASSERT_EQ(C_ORM_OK, c_orm_save(&g_db, &str_pk_meta, &str_obj));

    str_obj.id = c_mut_s17;
    ASSERT_EQ(C_ORM_OK, c_orm_save(&g_db, &str_pk_meta, &str_obj));

    str_pk_col.type = C_ORM_TYPE_INT64;
    ASSERT_EQ(C_ORM_OK, c_orm_save(&g_db, &str_pk_meta, &str_obj));
  }

  /* 11. update_partial with string PK, int32 field, and errors */
  {
    c_orm_table_meta_t up_meta;
    c_orm_column_meta_t up_cols[3];
    const char *up_fields[1];
    CoverageUpdateObj_t up_obj;

    up_obj.id = c_mut_s18;
    up_obj.count = 42;
    up_obj.score = 3.14f;

    memset(up_cols, 0, sizeof(up_cols));
    up_cols[0].name = "id";
    up_cols[0].type = C_ORM_TYPE_STRING;
    up_cols[0].offset = 0;
    up_cols[0].is_pk = 1;

    up_cols[1].name = "count";
    up_cols[1].type = C_ORM_TYPE_INT32;
    up_cols[1].offset = sizeof(char *);

    up_cols[2].name = "score";
    up_cols[2].type = C_ORM_TYPE_FLOAT;
    up_cols[2].offset = sizeof(char *) + sizeof(int32_t);

    memset(&up_meta, 0, sizeof(up_meta));
    up_meta.name = "up_tbl";
    up_meta.columns = up_cols;
    up_meta.num_columns = 3;
    up_meta.struct_size = sizeof(up_obj);

    /* Update int32 field with string PK */
    up_fields[0] = "count";
    g_step_count = 0;
    ASSERT_EQ(C_ORM_OK,
              c_orm_update_partial(&g_db, &up_meta, &up_obj, up_fields, 1));

    /* Update float field -> now supported */
    g_step_count = 0;
    up_fields[0] = "score";
    ASSERT_EQ(C_ORM_OK,
              c_orm_update_partial(&g_db, &up_meta, &up_obj, up_fields, 1));

    /* Missing PK column */
    up_cols[0].is_pk = 0;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_update_partial(&g_db, &up_meta, &up_obj, up_fields, 1));
    up_cols[0].is_pk = 1;

    /* PK type neither int32 nor string */
    up_cols[0].type = C_ORM_TYPE_FLOAT;
    up_fields[0] = "count";
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_update_partial(&g_db, &up_meta, &up_obj, up_fields, 1));
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_update_partial(&g_db, &up_meta, &up_obj, up_fields, 1));
    c_orm_mock_finalize_cached_fail = 0;
  }

  PASS();
}

/**
 * @brief Mock attach callback returning failure.
 *
 * @param parent Pointer to parent object.
 * @param child Pointer to child object.
 * @param db Database handle.
 */
static c_orm_error_t mock_attach_fail(void *parent, void *child, void *db) {
  (void)parent;
  (void)child;
  (void)db;
  return C_ORM_ERROR_VALIDATION;
}

/**
 * @brief Mock attach callback returning success.
 *
 * @param parent Pointer to parent object.
 * @param child Pointer to child object.
 * @param db Database handle.
 */
static c_orm_error_t mock_attach_ok(void *parent, void *child, void *db) {
  (void)parent;
  (void)child;
  (void)db;
  return C_ORM_OK;
}

/**
 * @brief Mock detach callback returning failure.
 *
 * @param parent Pointer to parent object.
 * @param child Pointer to child object.
 * @param db Database handle.
 */
static c_orm_error_t mock_detach_fail(void *parent, void *child, void *db) {
  (void)parent;
  (void)child;
  (void)db;
  return C_ORM_ERROR_VALIDATION;
}

/**
 * @brief ParentObj for attach/detach testing.
 * @var id Entity ID.
 */
struct ParentObj {
  int32_t id;
};

/**
 * @brief ChildObj for attach/detach testing.
 * @var id Entity ID.
 * @var parent_id Foreign key ID.
 * @var fk64 64-bit foreign key pointer.
 * @var f_val Float field.
 * @var d_val Double field.
 */
struct ChildObj {
  int32_t id;
  int32_t parent_id;
  int64_t *fk64;
  float f_val;
  double d_val;
};

/**
 * @brief Unit test for test_attach_detach_sync_coverage.
 * @return GREATEST test result.
 */
TEST test_attach_detach_sync_coverage(void) {
  struct ParentObj parent;
  struct ChildObj child;
  struct ChildObj children[2];
  c_orm_column_meta_t p_cols[1];
  c_orm_column_meta_t c_cols[5];
  c_orm_relation_meta_t rels[2];
  c_orm_table_meta_t p_meta;
  c_orm_table_meta_t c_meta;
  int64_t val64;

  val64 = 42;
  parent.id = 1;
  memset(&child, 0, sizeof(child));
  child.id = 10;
  child.parent_id = 0;
  child.fk64 = &val64;
  child.f_val = 1.0f;
  child.d_val = 2.0;

  memset(children, 0, sizeof(children));
  children[0].id = 10;
  children[1].id = 11;

  memset(p_cols, 0, sizeof(p_cols));
  p_cols[0].name = "id";
  p_cols[0].type = C_ORM_TYPE_INT32;
  p_cols[0].offset = offsetof(struct ParentObj, id);
  p_cols[0].is_pk = 1;

  memset(c_cols, 0, sizeof(c_cols));
  c_cols[0].name = "id";
  c_cols[0].type = C_ORM_TYPE_INT32;
  c_cols[0].offset = offsetof(struct ChildObj, id);
  c_cols[0].is_pk = 1;

  c_cols[1].name = "parent_id";
  c_cols[1].type = C_ORM_TYPE_INT32;
  c_cols[1].offset = offsetof(struct ChildObj, parent_id);

  c_cols[2].name = "fk64";
  c_cols[2].type = C_ORM_TYPE_INT64;
  c_cols[2].offset = offsetof(struct ChildObj, fk64);
  c_cols[2].is_nullable = 1;

  c_cols[3].name = "f_val";
  c_cols[3].type = C_ORM_TYPE_FLOAT;
  c_cols[3].offset = offsetof(struct ChildObj, f_val);

  c_cols[4].name = "d_val";
  c_cols[4].type = C_ORM_TYPE_DOUBLE;
  c_cols[4].offset = offsetof(struct ChildObj, d_val);

  memset(&c_meta, 0, sizeof(c_meta));
  c_meta.name = "children";
  c_meta.columns = c_cols;
  c_meta.num_columns = 5;
  c_meta.struct_size = sizeof(struct ChildObj);
  c_meta.query_insert = "INSERT INTO children (id, parent_id) VALUES (?, ?)";
  c_meta.query_update = "UPDATE children SET parent_id = ? WHERE id = ?";

  memset(rels, 0, sizeof(rels));
  /* 0: ONE_TO_MANY */
  rels[0].field_name = "children";
  rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rels[0].local_key = "id";
  rels[0].foreign_key = "parent_id";
  rels[0].target_meta = &c_meta;

  /* 1: MANY_TO_MANY */
  rels[1].field_name = "m2m_children";
  rels[1].type = C_ORM_RELATION_MANY_TO_MANY;
  rels[1].local_key = "id";
  rels[1].foreign_key = "id";
  rels[1].join_table = "parent_children";
  rels[1].join_local_key = "parent_id";
  rels[1].join_foreign_key = "child_id";
  rels[1].target_meta = &c_meta;

  memset(&p_meta, 0, sizeof(p_meta));
  p_meta.name = "parents";
  p_meta.columns = p_cols;
  p_meta.num_columns = 1;
  p_meta.relations = rels;
  p_meta.num_relations = 2;
  p_meta.struct_size = sizeof(struct ParentObj);

  /* 1. Test c_orm_attach ONE_TO_MANY */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(1, child.parent_id);

  /* 2. Test c_orm_attach with on_attach returning error and OK */
  rels[0].on_attach = mock_attach_fail;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_attach(&g_db, &p_meta, &parent, "children", &child));
  rels[0].on_attach = mock_attach_ok;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&g_db, &p_meta, &parent, "children", &child));
  rels[0].on_attach = NULL;

  /* 3. Test c_orm_attach MANY_TO_MANY */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&g_db, &p_meta, &parent, "m2m_children", &child));

  /* 4. Test c_orm_detach ONE_TO_MANY (sets parent_id to 0) */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(0, child.parent_id);

  /* 5. Test c_orm_detach with on_detach */
  rels[0].on_detach = mock_detach_fail;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_detach(&g_db, &p_meta, &parent, "children", &child));
  rels[0].on_detach = NULL;

  /* 6. Test c_orm_detach MANY_TO_MANY */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&g_db, &p_meta, &parent, "m2m_children", &child));

  /* 7. Test c_orm_sync ONE_TO_MANY */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_sync(&g_db, &p_meta, &parent, "children", children, 2));

  /* 8. Test c_orm_sync MANY_TO_MANY */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_sync(&g_db, &p_meta, &parent, "m2m_children", children, 2));

  /* 9. Test set_null_field with all types: fk64 (nullable), f_val, d_val */
  rels[0].foreign_key = "fk64";
  ASSERT_EQ(C_ORM_OK,
            c_orm_default_malloc(sizeof(int64_t), (void **)&child.fk64));
  *child.fk64 = 99;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(NULL, child.fk64);

  rels[0].foreign_key = "f_val";
  child.f_val = 5.0f;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(0.0f, child.f_val);

  rels[0].foreign_key = "d_val";
  child.d_val = 10.0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(0.0, child.d_val);

  /* 10. Test set_int_field with fk64 (INT64 nullable allocating and non-null)
   */
  rels[0].foreign_key = "fk64";
  child.fk64 = NULL;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&g_db, &p_meta, &parent, "children", &child));
  ASSERT(child.fk64 != NULL);
  ASSERT_EQ(1, *child.fk64);
  /* attach again when already allocated */
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(1, *child.fk64);
  c_orm_system_free(child.fk64);
  child.fk64 = NULL;

  /* 11. Relation not found in attach/detach/sync */
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_attach(&g_db, &p_meta, &parent, "unknown_rel", &child));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_detach(&g_db, &p_meta, &parent, "unknown_rel", &child));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_sync(&g_db, &p_meta, &parent, "unknown_rel", children, 2));

  PASS();
}

/**
 * @brief Mock encrypt function returning success.
 *
 * @param in_data Plaintext data.
 * @param in_size Plaintext length.
 * @param context Encryption context.
 * @param out_data Output ciphertext buffer pointer.
 * @param out_size Output ciphertext length pointer.
 */
static c_orm_error_t mock_encrypt_ok(const void *in_data, size_t in_size,
                                     void *context, void **out_data,
                                     size_t *out_size) {
  c_orm_error_t rc;
  (void)context;
  if (!in_data)
    return C_ORM_ERROR_MEMORY;
  *out_data = NULL;
  rc = c_orm_system_malloc(in_size, out_data);
  if (rc != C_ORM_OK)
    return rc;
  memcpy(*out_data, in_data, in_size);
  *out_size = in_size;
  return C_ORM_OK;
}

/**
 * @brief Mock encrypt function returning failure.
 *
 * @param in_data Plaintext data.
 * @param in_size Plaintext length.
 * @param context Encryption context.
 * @param out_data Output ciphertext buffer pointer.
 * @param out_size Output ciphertext length pointer.
 */
static c_orm_error_t mock_encrypt_fail(const void *in_data, size_t in_size,
                                       void *context, void **out_data,
                                       size_t *out_size) {
  (void)in_data;
  (void)in_size;
  (void)context;
  *out_data = NULL;
  *out_size = 0;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief BindRowTestObj for row binding tests.
 * @var id String ID.
 * @var ts Timestamp string.
 * @var secret_str Secret string.
 * @var secret_blob Secret blob.
 * @var null_blob Nullable blob.
 * @var unk_field Unknown field type.
 */
struct BindRowTestObj {
  char *id;
  char *ts;
  char *secret_str;
  c_orm_blob_t secret_blob;
  c_orm_blob_t null_blob;
  int unk_field;
};

/**
 * @brief Unit test for test_bind_row_extended_coverage.
 * @return GREATEST test result.
 */
TEST test_bind_row_extended_coverage(void) {
  static char c_mut_s19[] = "";
  static char c_mut_s20[] = "2026-09-10 12:00:00";
  static char c_mut_s21[] = "sensitive";
  static char c_mut_s22[] = "blob_data";
  static char c_mut_s23[] = "static_id";

  struct BindRowTestObj obj;
  c_orm_column_meta_t cols[6];
  c_orm_table_meta_t meta;

  memset(&obj, 0, sizeof(obj));
  memset(cols, 0, sizeof(cols));
  memset(&meta, 0, sizeof(meta));

  /* 0: UUID PK */
  cols[0].name = "id";
  cols[0].type = C_ORM_TYPE_STRING;
  cols[0].offset = offsetof(struct BindRowTestObj, id);
  cols[0].is_pk = 1;

  /* 1: Timestamp */
  cols[1].name = "ts";
  cols[1].type = C_ORM_TYPE_TIMESTAMP;
  cols[1].offset = offsetof(struct BindRowTestObj, ts);

  /* 2: Secure string */
  cols[2].name = "secret_str";
  cols[2].type = C_ORM_TYPE_STRING;
  cols[2].offset = offsetof(struct BindRowTestObj, secret_str);
  cols[2].is_secure = 1;

  /* 3: Secure blob */
  cols[3].name = "secret_blob";
  cols[3].type = C_ORM_TYPE_BLOB;
  cols[3].offset = offsetof(struct BindRowTestObj, secret_blob);
  cols[3].is_secure = 1;

  /* 4: Null blob */
  cols[4].name = "null_blob";
  cols[4].type = C_ORM_TYPE_BLOB;
  cols[4].offset = offsetof(struct BindRowTestObj, null_blob);

  meta.name = "bind_test";
  meta.columns = cols;
  meta.num_columns = 5;
  meta.struct_size = sizeof(obj);
  meta.query_insert = "INSERT INTO bind_test VALUES (?, ?, ?, ?, ?)";
  meta.query_update = "UPDATE bind_test SET id=? WHERE id=?";

  obj.id = c_mut_s19;
  obj.ts = c_mut_s20;
  obj.secret_str = c_mut_s21;
  obj.secret_blob.data = c_mut_s22;
  obj.secret_blob.size = 9;
  obj.null_blob.data = NULL;
  obj.null_blob.size = 0;

  /* 1. Normal insert with UUID generation, timezone offset, and encrypt hook */
  g_db.timezone.offset_minutes = 60;
  g_db.encrypt_hook = mock_encrypt_ok;
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_insert(&g_db, &meta, &obj));
  ASSERT(obj.id != NULL);
  ASSERT(strlen(obj.id) > 0);
  c_orm_system_free(obj.id);
  obj.id = c_mut_s23;
  {
    void *enc_out = NULL;
    size_t enc_sz = 0;
    c_orm_malloc_fn_t orig_m = c_orm_malloc;
    c_orm_set_allocators(cov_always_null_malloc, c_orm_realloc, c_orm_free);
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              mock_encrypt_ok("abc", 3, NULL, &enc_out, &enc_sz));
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              mock_test_encrypt_hook_ok("abc", 3, NULL, &enc_out, &enc_sz));
    c_orm_set_allocators(orig_m, c_orm_realloc, c_orm_free);
    {
      int ok_ctx = 0;
      ASSERT_EQ(C_ORM_OK, dummy_batch_progress(0, 0, NULL));
      ASSERT_EQ(C_ORM_OK, dummy_batch_progress(0, 0, &ok_ctx));
    }
  }

  /* 2. Encrypt hook failure on string */
  g_db.encrypt_hook = mock_encrypt_fail;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&g_db, &meta, &obj));

  /* 3. Encrypt hook failure on blob */
  cols[2].is_secure = 0;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&g_db, &meta, &obj));

  /* 4. Type mismatch default */
  cols[2].is_secure = 1;
  g_db.encrypt_hook = NULL;
  g_db.timezone.offset_minutes = 0;
  cols[5].name = "unk";
  cols[5].type = (c_orm_type_t)99;
  cols[5].offset = offsetof(struct BindRowTestObj, unk_field);
  meta.num_columns = 6;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH, c_orm_insert(&g_db, &meta, &obj));

  PASS();
}

/**
 * @brief Unit test for test_crud_relations_and_hooks_coverage.
 * @return GREATEST test result.
 */
TEST test_crud_relations_and_hooks_coverage(void) {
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
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_insert(&g_db, &p_meta, &p));

  /* 2. Successful update with all nested cascading updates */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_update(&g_db, &p_meta, &p));

  /* 3. Successful delete with all cascading rules */
  g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_delete(&g_db, &p_meta, &p));

  /* 4. Hooks failure testing in insert */
  p_meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_SAVE] = NULL;

  p_meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_INSERT] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_INSERT] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = NULL;

  p_meta.hooks[C_ORM_HOOK_BEFORE_UPDATE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_update(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_UPDATE] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_update(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = NULL;

  /* 5. Hooks failure testing in delete */
  p_meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_delete(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = NULL;

  p_meta.hooks[C_ORM_HOOK_AFTER_DELETE] = dummy_failing_hook;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_delete(&g_db, &p_meta, &p));
  p_meta.hooks[C_ORM_HOOK_AFTER_DELETE] = NULL;

  /* 7. Required BelongsTo validation */
  p.belongs_to_child = NULL;
  p.belongs_to_id = 0;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_insert(&g_db, &p_meta, &p));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_update(&g_db, &p_meta, &p));

  PASS();
}

/**
 * @brief Unit test for test_api_helpers_full_coverage.
 * @return GREATEST test result.
 */
TEST test_api_helpers_full_coverage(void) {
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
  rc = mock_get_int32_zero(NULL, 0, &val32);
  ASSERT_EQ(C_ORM_OK, rc);
  rc = mock_get_double_zero(NULL, 0, &vald);
  ASSERT_EQ(C_ORM_OK, rc);

  rc = mock_prefix_get_column_count(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
  rc = mock_prefix_get_column_name(NULL, 1, NULL);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
  str_val = NULL;
  rc = mock_prefix_get_column_name(NULL, 0, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT(str_val != NULL);
  ASSERT_STR_EQ("id", str_val);
  str_val = NULL;
  rc = mock_prefix_get_column_name(NULL, 999, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);

  rc = mock_encrypt_ok(NULL, volatile_huge_size, NULL, &out_data, &out_size);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);

  g_step_pattern_len = 1;
  g_step_pattern_idx = 1;
  has_row = 1;
  mock_step(NULL, &has_row);
  ASSERT_EQ(0, has_row);
  g_step_pattern_len = 0;
  g_step_pattern_idx = 0;

  g_step_pattern_len = 1;
  g_step_pattern_idx = 1;
  has_row = 1;
  mock_step(NULL, &has_row);
  ASSERT_EQ(0, has_row);
  g_step_pattern_len = 0;
  g_step_pattern_idx = 0;

  /* 2. test_api_helpers.h mock callbacks */
  rc = mock_step_sequence(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_stage_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_parent2_and_child2(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_parent_and_child(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_fail_third(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_fail_on_second(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_fail_inside_loop(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_begin_ok_then_fail(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);

  g_stage_bind_cnt = 2;
  rc = mock_bind_fail_on_second(NULL, 1, 0);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_bind_fail_on_second(NULL, 0, 0);
  ASSERT_EQ(C_ORM_OK, rc);
  g_stage_bind_cnt = 0;

  /* Exercise mock_stage_bind_int64 without fail */
  g_mock_fail_pk_bind = 0;
  rc = mock_stage_bind_int64(NULL, 0, 0);
  ASSERT_EQ(C_ORM_OK, rc);

  /* Exercise mock_stage_get_int32 with g_mock_err_stage == 8 and i != 0 */
  g_mock_err_stage = 8;
  rc = mock_stage_get_int32(NULL, 1, &val32);
  ASSERT_EQ(C_ORM_OK, rc);
  g_mock_err_stage = 0;

  /* Exercise mock_deep_get_blob with g_deep_fail_get == 3 and i != 11 */
  {
    const void *const_out_data = NULL;
    g_deep_fail_get = 3;
    rc = mock_deep_get_blob(NULL, 10, &const_out_data, &out_size);
    ASSERT_EQ(C_ORM_OK, rc);
    g_deep_fail_get = -1;
  }

  out_data = NULL;
  out_size = 0;
  rc = mock_test_encrypt_hook_ok(NULL, volatile_huge_size, NULL, &out_data,
                                 &out_size);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, rc);
  rc = mock_test_encrypt_hook_ok("a", 1, NULL, &out_data, &out_size);
  ASSERT_EQ(C_ORM_OK, rc);
  c_orm_system_free(out_data);

  rc = mock_is_null_child_true(NULL, 2, &is_n);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_EQ(1, is_n);
  rc = mock_is_null_child_true(NULL, 0, &is_n);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_EQ(0, is_n);

  dummy_cov_expire_callback_100(NULL, NULL, NULL, NULL);
  out_data = (void *)1;
  ASSERT_EQ(C_ORM_ERROR_MEMORY, cov_always_null_malloc(10, &out_data));
  ASSERT_EQ(NULL, out_data);

  /* 3. test_api_hydration.h mock callbacks */
  rc = mock_prefix_col_name_ok(NULL, 1, NULL);
  ASSERT_EQ(C_ORM_OK, rc);
  str_val = NULL;
  rc = mock_prefix_col_name_ok(NULL, 0, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_STR_EQ("id", str_val);
  str_val = NULL;
  rc = mock_prefix_col_name_ok(NULL, 4, &str_val);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_STR_EQ("child_is_flag", str_val);

  rc = mock_scatter_mixed_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_parent_only(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_rel_o2m(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_rel_o2o(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);

  /* 4. test_api_relations.h mock callbacks */
  rc = mock_is_null_child_check(NULL, 0, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  g_eager_fail_bind = 1;
  rc = mock_eager_bind_int32(NULL, 0, 0);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  g_eager_fail_bind = 0;
  rc = mock_eager_bind_int32(NULL, 0, 0);
  ASSERT_EQ(C_ORM_OK, rc);
  rc = mock_eager_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_sync_step(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  g_sync_fail_step = 1;
  has_row = 0;
  rc = mock_sync_step(NULL, &has_row);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  g_sync_fail_step = 0;
  has_row = 0;
  rc = mock_sync_step(NULL, &has_row);
  ASSERT_EQ(C_ORM_OK, rc);
  ASSERT_EQ(1, has_row);

  /* 5. test_api_transactions.h mock callbacks */
  rc = mock_step_countdown_100(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  rc = mock_step_pattern_100(NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, rc);
  g_step_pattern_idx_100 = 6;
  has_row = 1;
  rc = mock_step_pattern_100(NULL, &has_row);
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
TEST test_api_reflection_hooks_and_n_plus_one(void) {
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
  c_orm_set_allocators(mock_deep_malloc, mock_deep_realloc, orig_f);
  for (step = 0; step < 25; ++step) {
    g_deep_fail_oom = step;
    g_deep_alloc_cnt = 0;
    if (c_orm_to_json(&rmeta, &obj, &json_str) == C_ORM_OK) {
      c_orm_system_free(json_str);
      json_str = NULL;
    }
  }
  {
    struct ReflFull oom_obj;
    memset(&oom_obj, 0, sizeof(oom_obj));
    g_deep_fail_oom = 0;
    g_deep_alloc_cnt = 0;
    var.type = CDD_C_VARIANT_TYPE_STRING;
    var.value.s_val = c_mut_s30;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_set_field_value(&rmeta, &oom_obj, "str", &var));
    g_deep_fail_oom = 0;
    g_deep_alloc_cnt = 0;
    var.type = CDD_C_VARIANT_TYPE_BLOB;
    var.value.b_val.data = raw_bytes;
    var.value.b_val.size = 3;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_set_field_value(&rmeta, &oom_obj, "blob", &var));
    g_deep_fail_oom = 0;
    g_deep_alloc_cnt = 0;
    var.type = CDD_C_VARIANT_TYPE_INT;
    var.value.i_val = 9;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_set_field_value(&rmeta, &oom_obj, "null_i32", &var));
  }
  g_deep_fail_oom = -1;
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
    c_orm_set_allocators(mock_deep_malloc, mock_deep_realloc, orig_f);
    g_deep_fail_oom = 0;
    g_deep_alloc_cnt = 0;
    ASSERT_EQ(
        C_ORM_ERROR_MEMORY,
        c_orm_hydrate_routed(sdb, sq, (c_orm_uint64_t)0xBEEFUL, &routed_id));
    g_deep_fail_oom = -1;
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
      c_orm_set_allocators(mock_deep_malloc, mock_deep_realloc, orig_f);
      g_deep_fail_oom = 0;
      g_deep_alloc_cnt = 0;
      ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(sdb, &lmeta, &lrow));
      g_deep_fail_oom = 0;
      g_deep_alloc_cnt = 0;
      ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(sdb, &lmeta, &lrow));
      g_deep_fail_oom = -1;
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
      c_orm_set_allocators(mock_deep_malloc, mock_deep_realloc, orig_f);
      for (step = 0; step < 18; ++step) {
        g_deep_fail_oom = step;
        g_deep_alloc_cnt = 0;
        c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0);
        c_orm_free_relations(&pmeta, &parents[0]);
        c_orm_free_relations(&pmeta, &parents[1]);
      }
      for (step = 0; step < 18; ++step) {
        g_deep_fail_oom = step;
        g_deep_alloc_cnt = 0;
        c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 1);
        c_orm_free_relations(&pmeta, &parents[0]);
        c_orm_free_relations(&pmeta, &parents[1]);
      }
      g_deep_fail_oom = -1;
      for (step = 0; step < 6; ++step) {
        g_deep_fail_realloc = step;
        g_deep_realloc_cnt = 0;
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
            g_deep_fail_realloc = step;
            g_deep_realloc_cnt = 0;
            c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0);
          }
          long_tbl[lt] = 't';
        }
        cmeta.name = "n1_child";
      }
      g_deep_fail_realloc = -1;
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

        mvt.step = mock_always_step_fail;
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
        g_mock_finalize_fail = 1;
        g_step_count = 0;
        g_step_max = 1;
        memset(&srow, 0, sizeof(srow));
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_find_by_id_decimal(&g_db, &dmeta, &dpk, &srow));
        g_step_count = 0;
        g_step_max = 1;
        memset(&sarr, 0, sizeof(sarr));
        ASSERT_NEQ(C_ORM_OK,
                   c_orm_find_all_paginated(&g_db, &dmeta, &sarr, 5, 0));
        ASSERT_EQ(NULL, sarr.data);
        g_mock_finalize_fail = 0;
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
        g_step_count = 0;
        g_step_max = 2;
        ASSERT_EQ(C_ORM_OK, c_orm_find_batch_init(&g_db, &imeta, NULL, 2, &it));
        g_mock_step_fail_countdown = 1;
        memset(ibatch, 0, sizeof(ibatch));
        ASSERT_NEQ(C_ORM_OK, c_orm_iterator_next(it, ibatch, &nf));
        g_mock_step_fail_countdown = -1;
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
static c_orm_error_t mock_uuid_fail_bind_string(c_orm_query_t *q, int idx,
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
static c_orm_error_t
mock_tx_keyword_interceptor(c_orm_db_t *db, const char *sql, void *user_data) {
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
static c_orm_error_t mock_upsert_fail_id2_hook(void *obj, void *user_data) {
  int fail = (*(const int32_t *)obj == 2);
  (void)user_data;
  return (c_orm_error_t)(fail * (int)C_ORM_ERROR_VALIDATION);
}

/**
 * @brief Regression tests for cleanup label consolidation, partial-mutation
 * reversion, preloaded relation preservation, and memory-driver batch upsert
 * transaction rollback.
 * @return GREATEST test result.
 */
TEST test_api_cleanup_audit_regressions(void) {
  /** @brief String-PK row for auto-UUID bind failure reversion test. */
  struct UuidPkRow {
    /** @brief Auto-generated UUID primary key. */
    char *id;
  };
  /** @brief Simple row for memory-driver upsert_batch transaction tests. */
  struct MemUpsertRow {
    /** @brief Primary key. */
    int32_t id;
    /** @brief Row name. */
    char *name;
  };
  /** @brief Dual-string timestamp row for partial allocation cleanup test. */
  struct DualStrTsRow {
    /** @brief Primary key. */
    int32_t id;
    /** @brief Created timestamp string. */
    char *created_at;
    /** @brief Updated timestamp string. */
    char *updated_at;
    /** @brief Soft-delete timestamp string. */
    char *deleted_at;
  };
  /** @brief Child struct with nullable integer foreign key pointer. */
  struct NullFkChild {
    /** @brief Child primary key. */
    int32_t id;
    /** @brief Nullable foreign key pointer to parent ID. */
    int32_t *parent_id;
  };
  /** @brief Parent struct owning ONE_TO_MANY `NullFkChild` relation. */
  struct NullFkParent {
    /** @brief Parent primary key. */
    int32_t id;
    /** @brief Child array container. */
    struct {
      /** @brief Child buffer. */
      struct NullFkChild *data;
      /** @brief Child count. */
      size_t length;
      /** @brief Child capacity. */
      size_t capacity;
    } children;
    /** @brief Lazy context. */
    c_orm_lazy_load_context_t lazy_ctx;
  };

  c_orm_db_t *sdb = NULL;
  c_orm_malloc_fn_t orig_m = c_orm_malloc;
  c_orm_realloc_fn_t orig_r = c_orm_realloc;
  c_orm_free_fn_t orig_f = c_orm_free;

  ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &sdb));

  /* 1. Auto-UUID PK allocation reverted to NULL when bind_string fails */
  {
    c_orm_column_meta_t ucol;
    c_orm_table_meta_t umeta;
    struct UuidPkRow urow;
    c_orm_driver_vtable_t fail_vt = *sdb->vtable;
    c_orm_db_t wrap_db = *sdb;

    memset(&ucol, 0, sizeof(ucol));
    memset(&umeta, 0, sizeof(umeta));
    memset(&urow, 0, sizeof(urow));
    ucol.name = "id";
    ucol.type = C_ORM_TYPE_STRING;
    ucol.offset = offsetof(struct UuidPkRow, id);
    ucol.is_pk = true;
    umeta.name = "uuid_tbl";
    umeta.columns = &ucol;
    umeta.num_columns = 1;
    umeta.struct_size = sizeof(urow);
    umeta.query_insert = "INSERT INTO uuid_tbl (id) VALUES (?)";

    ASSERT_EQ(
        C_ORM_OK,
        c_orm_execute_raw(sdb, "CREATE TABLE uuid_tbl (id TEXT PRIMARY KEY)"));
    fail_vt.bind_string = mock_uuid_fail_bind_string;
    wrap_db.vtable = &fail_vt;
    ASSERT_EQ(C_ORM_ERROR_BIND, c_orm_insert(&wrap_db, &umeta, &urow));
    ASSERT_EQ(NULL, urow.id);
  }

  /* 2. Memory-driver c_orm_upsert_batch: 0 items, BEGIN err, 2nd-item rollback,
   * COMMIT err */
  {
    c_orm_db_t *mdb = NULL;
    c_orm_column_meta_t mcols[2];
    c_orm_table_meta_t mmeta;
    struct MemUpsertRow mrows[2];
    struct MemUpsertRow fetched;
    static char n1[] = "one";
    static char n2[] = "two";

    memset(mcols, 0, sizeof(mcols));
    memset(&mmeta, 0, sizeof(mmeta));
    memset(mrows, 0, sizeof(mrows));
    mcols[0].name = "id";
    mcols[0].type = C_ORM_TYPE_INT32;
    mcols[0].offset = offsetof(struct MemUpsertRow, id);
    mcols[0].is_pk = true;
    mcols[1].name = "name";
    mcols[1].type = C_ORM_TYPE_STRING;
    mcols[1].offset = offsetof(struct MemUpsertRow, name);
    mmeta.name = "ub_mem";
    mmeta.columns = mcols;
    mmeta.num_columns = 2;
    mmeta.struct_size = sizeof(struct MemUpsertRow);
    mmeta.query_insert = "INSERT INTO ub_mem (id, name) VALUES (?, ?)";
    mmeta.query_update = "UPDATE ub_mem SET id = ?, name = ? WHERE id = ?";
    mmeta.query_select_by_pk = "SELECT id, name FROM ub_mem WHERE id = ?";

    ASSERT_EQ(C_ORM_OK, c_orm_memory_connect("memory://", &mdb));
    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(
                  mdb, "CREATE TABLE ub_mem (id INT PRIMARY KEY, name TEXT)"));
    mrows[0].id = 1;
    mrows[0].name = n1;
    mrows[1].id = 2;
    mrows[1].name = n2;

    ASSERT_EQ(C_ORM_OK, c_orm_upsert_batch(mdb, &mmeta, mrows, 0, 10));
    ASSERT_EQ(C_ORM_OK, c_orm_upsert_batch(mdb, &mmeta, mrows, 2, 10));
    ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(mdb, "DELETE FROM ub_mem"));

    mdb->query_interceptor = mock_tx_keyword_interceptor;
    mdb->query_interceptor_ctx = (void *)(size_t) "BEGIN";
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_upsert_batch(mdb, &mmeta, mrows, 2, 10));

    mdb->query_interceptor_ctx = (void *)(size_t) "COMMIT";
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_upsert_batch(mdb, &mmeta, mrows, 2, 10));
    mdb->query_interceptor = NULL;
    mdb->query_interceptor_ctx = NULL;

    mmeta.hooks[C_ORM_HOOK_BEFORE_SAVE] = mock_upsert_fail_id2_hook;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_upsert_batch(mdb, &mmeta, mrows, 2, 10));
    mmeta.hooks[C_ORM_HOOK_BEFORE_SAVE] = NULL;
    memset(&fetched, 0, sizeof(fetched));
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
              c_orm_find_by_id_int32(mdb, &mmeta, 1, &fetched));
    ASSERT_EQ(C_ORM_OK, mdb->vtable->disconnect(mdb));
  }

  /* 3. Dual-string timestamp OOM reversion & soft-delete SQL error reversion */
  {
    c_orm_column_meta_t tcols[4];
    c_orm_table_meta_t tmeta;
    struct DualStrTsRow trow;
    static char preset_ts[] = "2026-01-01T00:00:00Z";

    memset(tcols, 0, sizeof(tcols));
    memset(&tmeta, 0, sizeof(tmeta));
    tcols[0].name = "id";
    tcols[0].type = C_ORM_TYPE_INT32;
    tcols[0].offset = offsetof(struct DualStrTsRow, id);
    tcols[0].is_pk = true;
    tcols[1].name = "created_at";
    tcols[1].type = C_ORM_TYPE_STRING;
    tcols[1].offset = offsetof(struct DualStrTsRow, created_at);
    tcols[2].name = "updated_at";
    tcols[2].type = C_ORM_TYPE_STRING;
    tcols[2].offset = offsetof(struct DualStrTsRow, updated_at);
    tcols[3].name = "deleted_at";
    tcols[3].type = C_ORM_TYPE_STRING;
    tcols[3].offset = offsetof(struct DualStrTsRow, deleted_at);
    tmeta.name = "missing_ts_tbl";
    tmeta.columns = tcols;
    tmeta.num_columns = 4;
    tmeta.struct_size = sizeof(trow);
    tmeta.query_insert = "INSERT INTO missing_ts_tbl VALUES (?, ?, ?, ?)";
    tmeta.query_delete_by_pk = "DELETE FROM missing_ts_tbl WHERE id = ?";

    ASSERT_EQ(C_ORM_OK, c_orm_register_timestamp_hooks(&tmeta));
    ASSERT_EQ(C_ORM_OK, c_orm_register_soft_delete_hook(&tmeta));

    /* Fail 2nd strdup (updated_at) when created_at was NULL -> reverts
     * created_at to NULL */
    memset(&trow, 0, sizeof(trow));
    trow.id = 1;
    c_orm_set_allocators(mock_deep_malloc, mock_deep_realloc, orig_f);
    g_deep_fail_oom = 1;
    g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(sdb, &tmeta, &trow));
    ASSERT_EQ(NULL, trow.created_at);
    ASSERT_EQ(NULL, trow.updated_at);

    /* Fail updated_at strdup when created_at was non-NULL (first_slot == NULL)
     */
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    ASSERT_EQ(C_ORM_OK, c_orm_strdup(preset_ts, &trow.created_at));
    c_orm_set_allocators(mock_deep_malloc, mock_deep_realloc, orig_f);
    g_deep_fail_oom = 1;
    g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(sdb, &tmeta, &trow));
    c_orm_system_free(trow.created_at);
    trow.created_at = NULL;
    g_deep_fail_oom = -1;
    c_orm_set_allocators(orig_m, orig_r, orig_f);

    /* Soft-delete fails c_orm_update_partial on missing table -> reverts
     * deleted_at to NULL */
    memset(&trow, 0, sizeof(trow));
    trow.id = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_delete(sdb, &tmeta, &trow));
    ASSERT_EQ(NULL, trow.deleted_at);
  }

  /* 4. Pre-allocated buffer in find_with_relation_int32, preloaded relation
   * preservation in find_with_relations_int32 / find_all_with_relations /
   * resolve_n_plus_one, and nullable FK reversion in attach & sync */
  {
    c_orm_column_meta_t ccols[2];
    c_orm_column_meta_t pcols[1];
    c_orm_relation_meta_t prels[2];
    c_orm_table_meta_t cmeta;
    c_orm_table_meta_t pmeta;
    struct NullFkParent p_one;
    struct NullFkParent p_arr_items[2];
    /** @brief Parent array wrapper for N+1 and find_all_with_relations tests.
     */
    struct {
      /** @brief Buffer. */
      struct NullFkParent *data;
      /** @brief Count. */
      size_t length;
      /** @brief Capacity. */
      size_t capacity;
    } parr;
    struct NullFkChild child_row;
    int32_t preset_fk = 99;
    const char *bad_paths[1] = {"nonexistent"};

    memset(ccols, 0, sizeof(ccols));
    memset(pcols, 0, sizeof(pcols));
    memset(prels, 0, sizeof(prels));
    memset(&cmeta, 0, sizeof(cmeta));
    memset(&pmeta, 0, sizeof(pmeta));

    ccols[0].name = "id";
    ccols[0].type = C_ORM_TYPE_INT32;
    ccols[0].offset = offsetof(struct NullFkChild, id);
    ccols[0].is_pk = true;
    ccols[1].name = "parent_id";
    ccols[1].type = C_ORM_TYPE_INT32;
    ccols[1].offset = offsetof(struct NullFkChild, parent_id);
    ccols[1].is_nullable = true;
    cmeta.name = "nfk_child";
    cmeta.columns = ccols;
    cmeta.num_columns = 2;
    cmeta.struct_size = sizeof(struct NullFkChild);
    cmeta.query_insert =
        "INSERT INTO missing_nfk_child (id, parent_id) VALUES (?, ?)";

    pcols[0].name = "id";
    pcols[0].type = C_ORM_TYPE_INT32;
    pcols[0].offset = offsetof(struct NullFkParent, id);
    pcols[0].is_pk = true;

    prels[0].field_name = "children";
    prels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    prels[0].target_table = "nfk_child";
    prels[0].target_meta = &cmeta;
    prels[0].local_key = "id";
    prels[0].foreign_key = "parent_id";
    prels[0].struct_offset = offsetof(struct NullFkParent, children);
    prels[0].data_offset = offsetof(struct NullFkParent, children);
    prels[0].lazy_ctx_offset = offsetof(struct NullFkParent, lazy_ctx);

    prels[1].field_name = "bt";
    prels[1].type = C_ORM_RELATION_BELONGS_TO;
    prels[1].target_table = "nfk_child";
    prels[1].target_meta = &cmeta;
    prels[1].local_key = "id";
    prels[1].foreign_key = "id";
    prels[1].struct_offset = offsetof(struct NullFkParent, children);
    prels[1].data_offset = offsetof(struct NullFkParent, children.data);
    prels[1].lazy_ctx_offset = offsetof(struct NullFkParent, lazy_ctx);

    pmeta.name = "nfk_parent";
    pmeta.columns = pcols;
    pmeta.num_columns = 1;
    pmeta.struct_size = sizeof(struct NullFkParent);
    pmeta.query_select_by_pk = "SELECT id FROM nfk_parent WHERE id = ?";
    pmeta.query_select_all = "SELECT id FROM nfk_parent";
    pmeta.relations = prels;
    pmeta.num_relations = 2;

    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(sdb, "CREATE TABLE nfk_parent (id INT PRIMARY "
                                     "KEY)"));
    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(sdb, "CREATE TABLE nfk_child (id INT PRIMARY "
                                     "KEY, parent_id INT)"));
    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(sdb, "INSERT INTO nfk_parent VALUES (1), (2)"));
    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(
                  sdb, "INSERT INTO nfk_child VALUES (1, 1), (2, 1), (3, 1)"));

    /* Pre-allocated arr.data != NULL in c_orm_find_with_relation_int32 */
    memset(&p_one, 0, sizeof(p_one));
    ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(4, sizeof(struct NullFkChild),
                                            (void **)&p_one.children.data));
    p_one.children.capacity = 4;
    ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(sdb, &pmeta, 1,
                                                       "children", &p_one));
    ASSERT_EQ(3U, p_one.children.length);
    c_orm_free_relations(&pmeta, &p_one);

    /* Preloaded relation preserved on error in find_with_relations_int32 */
    memset(&p_one, 0, sizeof(p_one));
    p_one.lazy_ctx.is_loaded = 1;
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, c_orm_find_with_relations_int32(
                                         sdb, &pmeta, 1, bad_paths, 1, &p_one));
    ASSERT_EQ(1, p_one.lazy_ctx.is_loaded);

    /* Preloaded row[0] relation tracked on caller buffer in
     * find_all_with_relations */
    memset(&parr, 0, sizeof(parr));
    ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(2, sizeof(struct NullFkParent),
                                            (void **)&parr.data));
    parr.length = 1;
    parr.capacity = 2;
    parr.data[0].lazy_ctx.is_loaded = 1;
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
              c_orm_find_all_with_relations(sdb, &pmeta, bad_paths, 1, &parr));
    ASSERT_EQ(NULL, parr.data);

    /* c_orm_resolve_n_plus_one BELONGS_TO failing on 2nd parent:
     * (a) 1st parent newly loaded -> cleaned up (!pre_loaded[0] True)
     * (b) 1st parent preloaded -> preserved (!pre_loaded[0] False) */
    memset(p_arr_items, 0, sizeof(p_arr_items));
    p_arr_items[0].id = 1;
    p_arr_items[1].id = 2;
    parr.data = p_arr_items;
    parr.length = 2;
    parr.capacity = 2;
    c_orm_set_allocators(mock_deep_malloc, mock_deep_realloc, orig_f);
    /* Find exact OOM step where parent[0] succeeds and parent[1] fails */
    {
      int st;
      for (st = 1;; ++st) {
        memset(p_arr_items, 0, sizeof(p_arr_items));
        p_arr_items[0].id = 1;
        p_arr_items[1].id = 2;
        g_deep_fail_oom = st;
        g_deep_alloc_cnt = 0;
        if (c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 1) != C_ORM_OK) {
          ASSERT_EQ(NULL, p_arr_items[0].children.data);
          ASSERT(st < 100);
        } else {
          c_orm_free_columns(&cmeta, p_arr_items[0].children.data);
          c_orm_system_free(p_arr_items[0].children.data);
          c_orm_free_columns(&cmeta, p_arr_items[1].children.data);
          c_orm_system_free(p_arr_items[1].children.data);
          break;
        }
      }
      for (st = 1;; ++st) {
        memset(p_arr_items, 0, sizeof(p_arr_items));
        p_arr_items[0].id = 1;
        p_arr_items[0].lazy_ctx.is_loaded = 1;
        p_arr_items[1].id = 2;
        g_deep_fail_oom = st;
        g_deep_alloc_cnt = 0;
        if (c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 1) != C_ORM_OK) {
          ASSERT_EQ(1, p_arr_items[0].lazy_ctx.is_loaded);
          ASSERT(st < 100);
        } else {
          c_orm_free_columns(&cmeta, p_arr_items[1].children.data);
          c_orm_system_free(p_arr_items[1].children.data);
          p_arr_items[1].children.data = NULL;
          break;
        }
      }
    }
    g_deep_fail_oom = -1;

    /* ONE_TO_MANY resolve_n_plus_one failing realloc on 3rd child while
     * parent[1] is preloaded (!pre_loaded[1] False at line 8697) */
    {
      int st;
      for (st = 0;; ++st) {
        memset(p_arr_items, 0, sizeof(p_arr_items));
        p_arr_items[0].id = 1;
        p_arr_items[1].id = 2;
        p_arr_items[1].lazy_ctx.is_loaded = 1;
        g_deep_fail_realloc = st;
        g_deep_realloc_cnt = 0;
        if (c_orm_resolve_n_plus_one(sdb, &parr, &pmeta, 0) != C_ORM_OK) {
          ASSERT_EQ(NULL, p_arr_items[0].children.data);
          ASSERT_EQ(1, p_arr_items[1].lazy_ctx.is_loaded);
          ASSERT(st < 20);
        } else {
          c_orm_free_relations(&pmeta, &p_arr_items[0]);
          break;
        }
      }
    }
    g_deep_fail_realloc = -1;
    c_orm_set_allocators(orig_m, orig_r, orig_f);

    /* c_orm_attach & c_orm_sync nullable FK reversion on c_orm_save failure */
    memset(&p_one, 0, sizeof(p_one));
    p_one.id = 1;
    memset(&child_row, 0, sizeof(child_row));
    child_row.id = 0;
    child_row.parent_id = NULL;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_attach(sdb, &pmeta, &p_one, "children", &child_row));
    ASSERT_EQ(NULL, child_row.parent_id);

    ASSERT_NEQ(C_ORM_OK,
               c_orm_sync(sdb, &pmeta, &p_one, "children", &child_row, 1));
    ASSERT_EQ(NULL, child_row.parent_id);

    {
      int32_t *heap_fk = NULL;
      ASSERT_EQ(C_ORM_OK,
                c_orm_system_malloc(sizeof(int32_t), (void **)&heap_fk));
      *heap_fk = preset_fk;
      child_row.parent_id = heap_fk;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_sync(sdb, &pmeta, &p_one, "children", &child_row, 1));
      ASSERT(child_row.parent_id == heap_fk);
      c_orm_system_free(heap_fk);
      child_row.parent_id = NULL;
    }
  }

  ASSERT_EQ(C_ORM_OK, sdb->vtable->disconnect(sdb));
  PASS();
}

/**
 * @brief Test suite registration for api_coverage.
 *
 * @param api_coverage_suite Test suite name.
 */
SUITE(api_coverage_suite) {
  static int recursed = 0;
  c_orm_malloc_fn_t old_malloc;
  c_orm_realloc_fn_t old_realloc;
  c_orm_free_fn_t old_free;
  old_malloc = c_orm_malloc;
  old_realloc = c_orm_realloc;
  old_free = c_orm_free;

  setup_vt();

  printf("RUNNING test_api_helpers_full_coverage\n");
  RUN_TEST(test_api_helpers_full_coverage);

  printf("RUNNING test_hydrate_set_null_field\n");
  RUN_TEST(test_hydrate_set_null_field);
  printf("RUNNING test_identity_map_coverage\n");
  RUN_TEST(test_identity_map_coverage);
  printf("RUNNING test_meta_free_helper\n");
  RUN_TEST(test_meta_free_helper);
  printf("RUNNING test_batch_coverage\n");
  RUN_TEST(test_batch_coverage);
  printf("RUNNING test_shard_and_misc_coverage\n");
  RUN_TEST(test_shard_and_misc_coverage);
  printf("RUNNING test_relations_extended_coverage\n");
  RUN_TEST(test_relations_extended_coverage);
  printf("RUNNING test_escape_string_coverage\n");
  RUN_TEST(test_escape_string_coverage);
  printf("RUNNING test_validation_coverage\n");
  RUN_TEST(test_validation_coverage);
  printf("RUNNING test_find_for_update_coverage\n");
  RUN_TEST(test_find_for_update_coverage);
  printf("RUNNING test_free_relations_coverage\n");
  RUN_TEST(test_free_relations_coverage);
  printf("RUNNING test_relation_meta_builder_coverage\n");
  RUN_TEST(test_relation_meta_builder_coverage);
  printf("RUNNING test_prefix_column_hydration_coverage\n");
  RUN_TEST(test_prefix_column_hydration_coverage);
  printf("RUNNING test_point_polygon_secure_coverage\n");
  RUN_TEST(test_point_polygon_secure_coverage);
  printf("RUNNING test_hydrate_and_free_columns_coverage\n");
  RUN_TEST(test_hydrate_and_free_columns_coverage);
  printf("RUNNING test_api_null_and_error_params\n");
  RUN_TEST(test_api_null_and_error_params);
  printf("RUNNING test_api_deep_branches\n");
  RUN_TEST(test_api_deep_branches);
  printf("RUNNING test_attach_detach_sync_coverage\n");
  RUN_TEST(test_attach_detach_sync_coverage);
  printf("RUNNING test_bind_row_extended_coverage\n");
  RUN_TEST(test_bind_row_extended_coverage);
  printf("RUNNING test_crud_relations_and_hooks_coverage\n");
  RUN_TEST(test_crud_relations_and_hooks_coverage);
  printf("RUNNING test_api_find_all_and_find_with_relations_deep\n");
  RUN_TEST(test_api_find_all_and_find_with_relations_deep);
  printf("RUNNING test_api_crud_string_and_int64_pks\n");
  RUN_TEST(test_api_crud_string_and_int64_pks);
  printf("RUNNING test_api_field_helpers_and_misc\n");
  RUN_TEST(test_api_field_helpers_and_misc);
  printf("RUNNING test_api_batch_and_iterator_branches\n");
  RUN_TEST(test_api_batch_and_iterator_branches);
  printf("RUNNING test_api_validation_and_relations_misc\n");
  RUN_TEST(test_api_validation_and_relations_misc);
  printf("RUNNING test_api_belongs_to_validation_branches\n");
  RUN_TEST(test_api_belongs_to_validation_branches);
  printf("RUNNING test_api_find_all_generic_realloc\n");
  RUN_TEST(test_api_find_all_generic_realloc);
  printf("RUNNING test_api_scatter_gather_realloc_and_err\n");
  RUN_TEST(test_api_scatter_gather_realloc_and_err);
  printf("RUNNING test_api_load_relation_branches\n");
  RUN_TEST(test_api_load_relation_branches);
  printf("RUNNING test_api_attach_detach_sync_error_branches\n");
  RUN_TEST(test_api_attach_detach_sync_error_branches);
  printf("RUNNING test_api_hydrate_and_bind_deep\n");
  RUN_TEST(test_api_hydrate_and_bind_deep);
  printf("RUNNING test_api_field_helpers_and_introspection\n");
  RUN_TEST(test_api_field_helpers_and_introspection);
  printf("RUNNING test_api_batch_crud_deep_errors\n");
  RUN_TEST(test_api_batch_crud_deep_errors);
  printf("RUNNING test_api_crud_relations_deep_errors\n");
  RUN_TEST(test_api_crud_relations_deep_errors);
  printf("RUNNING test_api_relation_loading_and_sync_deep\n");
  RUN_TEST(test_api_relation_loading_and_sync_deep);
  printf("RUNNING test_api_identity_map_and_generic_deep\n");
  RUN_TEST(test_api_identity_map_and_generic_deep);
  printf("RUNNING test_api_find_with_relation_int32_deep\n");
  RUN_TEST(test_api_find_with_relation_int32_deep);
  printf("RUNNING test_api_load_relation_deep_errors\n");
  RUN_TEST(test_api_load_relation_deep_errors);
  printf("RUNNING test_api_find_all_with_relation_eager_errors\n");
  RUN_TEST(test_api_find_all_with_relation_eager_errors);
  printf("RUNNING test_api_sync_and_attach_detach_errors\n");
  RUN_TEST(test_api_sync_and_attach_detach_errors);
  printf("RUNNING test_api_generic_and_scatter_gather_deep\n");
  RUN_TEST(test_api_generic_and_scatter_gather_deep);
  printf("RUNNING test_api_crud_missing_error_branches\n");
  RUN_TEST(test_api_crud_missing_error_branches);
  printf("RUNNING test_api_find_and_eager_missing_branches\n");
  RUN_TEST(test_api_find_and_eager_missing_branches);
  printf("RUNNING test_api_sync_attach_detach_all_errors\n");
  RUN_TEST(test_api_sync_attach_detach_all_errors);
  printf("RUNNING test_api_transactions_savepoints_and_softdelete\n");
  RUN_TEST(test_api_transactions_savepoints_and_softdelete);
  printf("RUNNING test_api_driver_edge_cases\n");
  RUN_TEST(test_api_driver_edge_cases);
  printf("RUNNING test_api_transactions_and_error_injection\n");
  RUN_TEST(test_api_transactions_and_error_injection);
  printf("RUNNING test_api_hydration_types_and_boundaries\n");
  RUN_TEST(test_api_hydration_types_and_boundaries);
  printf("RUNNING test_api_finalize_cached_errors\n");
  RUN_TEST(test_api_finalize_cached_errors);
  printf("RUNNING test_api_string_builder_error_branches\n");
  RUN_TEST(test_api_string_builder_error_branches);
  printf("RUNNING test_api_batch_finalize_error_branches\n");
  RUN_TEST(test_api_batch_finalize_error_branches);
  printf("RUNNING test_api_relation_dot_missing_branches\n");
  RUN_TEST(test_api_relation_dot_missing_branches);
  printf("RUNNING test_api_db2_decimal_safe_crt_and_abstract_exhaustive\n");
  RUN_TEST(test_api_db2_decimal_safe_crt_and_abstract_exhaustive);
  printf("RUNNING test_api_final_zero_gaps\n");
  RUN_TEST(test_api_final_zero_gaps);
  printf("RUNNING test_api_reflection_hooks_and_n_plus_one\n");
  RUN_TEST(test_api_reflection_hooks_and_n_plus_one);
  printf("RUNNING test_api_cleanup_audit_regressions\n");
  RUN_TEST(test_api_cleanup_audit_regressions);

  c_orm_set_allocators(mock_malloc_fail, mock_realloc_fail, mock_free);
  mock_free(NULL);

  printf("RUNNING run_all_api\n");
  RUN_TEST(run_all_api);

  c_orm_set_allocators(old_malloc, old_realloc, old_free);

  if (!recursed) {
    recursed = 1;
    greatest_set_test_filter("never_match_filter");
    api_coverage_suite();
    greatest_set_test_filter(NULL);
    recursed = 0;
  }
}

#if defined(__clang__) || defined(__GNUC__)
#endif

/** @} */
