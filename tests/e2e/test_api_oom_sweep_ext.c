/**
 * @file test_api_oom_sweep_ext.c
 * @brief Automated OOM and DB countdown sweep tests for deep copy, async,
 * sharding, cache, lazy load, and generic APIs.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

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
  c_orm_insert_async(&test_api_g_db, &test_api_mega_meta, buf, test_dummy_cb,
                     NULL);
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
  c_orm_find_all_async(&test_api_g_db, &test_api_mega_meta, buf, test_dummy_cb,
                       NULL);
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
  c_orm_hydrate_routed(&test_api_g_db, (c_orm_query_t *)1, 1, buf);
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
  c_orm_config_sqlite_pragma(&test_api_g_db, "test");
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
  c_orm_config_postgres_set(&test_api_g_db, "test");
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
  c_orm_config_mysql_session(&test_api_g_db, "test");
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
  c_orm_escape_string(&test_api_g_db, "test", buf, 1);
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
  c_orm_enable_statement_caching(&test_api_g_db, 1);
  test_api_g_db.stmt_cache = NULL;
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
  c_orm_enable_statement_caching(&test_api_g_db, 10);
  c_orm_disable_statement_caching(&test_api_g_db);
  test_api_g_db.stmt_cache = NULL;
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
  c_orm_lazy_load(&test_api_g_db, &test_api_mega_meta, buf, "test");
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
  c_orm_lazy_load_paginated(&test_api_g_db, &test_api_mega_meta, buf, "test", 1,
                            1);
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
  c_orm_prepare_cached(&test_api_g_db, "test", &q_ptr);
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
  c_orm_finalize_cached(&test_api_g_db, (c_orm_query_t *)1);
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
  c_orm_insert_generic(&test_api_g_db, &test_api_mega_meta, buf);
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
  c_orm_get_generic(&test_api_g_db, &test_api_mega_meta, 1, buf);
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
  c_orm_find_all_generic(&test_api_g_db, &test_api_mega_meta, &void_ptr,
                         &sz_ptr);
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
  c_orm_get_generic_string(&test_api_g_db, &test_api_mega_meta, "test", buf);
}

/**
 * @brief Helper to execute full API test suite across mock runner cycles.
 */
enum greatest_test_res run_all_api(void) {
  printf("OMG RUN_ALL_API IS RUNNING\n");
  fflush(stdout);
  test_api_setup_vt();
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
      test_api_g_malloc_target = i;
      test_api_g_malloc_count = 0;
      test_api_g_malloc_fail = 1;
      c_orm_sqlite_connect(":memory:", &sqlite_db);
      test_api_g_malloc_fail = 0;
      if (sqlite_db) {
        sqlite_db->vtable->disconnect(sqlite_db);
        sqlite_db = NULL;
      }
    }
  }

  /* Cover NULL branches in mocks */
  test_api_mock_is_null(NULL, 0, NULL);
  test_api_mock_prepare(NULL, NULL, NULL);
  test_api_mock_step(NULL, NULL);
  test_api_mock_get_string(NULL, 0, NULL);
  test_api_mock_get_blob(NULL, 0, NULL, NULL);

  {
    const void *tmp_o;
    size_t tmp_s;
    test_api_mock_get_blob(NULL, 0, &tmp_o, NULL);
    test_api_mock_get_blob(NULL, 0, NULL, &tmp_s);

    test_api_g_mock_blob_null = 1;
    test_api_mock_get_blob(NULL, 0, NULL, NULL);
    test_api_mock_get_blob(NULL, 0, &tmp_o, NULL);
    test_api_mock_get_blob(NULL, 0, NULL, &tmp_s);
    test_api_g_mock_blob_null = 0;

    test_api_g_custom_blob_data = "x";
    test_api_g_custom_blob_size = 1;
    test_api_mock_get_blob(NULL, 0, NULL, NULL);
    test_api_mock_get_blob(NULL, 0, &tmp_o, NULL);
    test_api_mock_get_blob(NULL, 0, NULL, &tmp_s);
    test_api_g_custom_blob_data = NULL;
    test_api_g_custom_blob_size = 0;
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
c_orm_error_t test_api_mock_get_int32_zero(c_orm_query_t *q, int index,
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
c_orm_error_t test_api_mock_get_double_zero(c_orm_query_t *q, int index,
                                            double *val) {
  (void)q;
  (void)index;
  *val = 0.0;
  return C_ORM_OK;
}
