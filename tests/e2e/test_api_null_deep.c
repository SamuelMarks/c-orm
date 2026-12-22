/**
 * @file test_api_null_deep.c
 * @brief NULL/invalid parameter guards, deep branch coverage,
 * attach/detach/sync, and extended row binding tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Unit test for test_api_null_and_error_params.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_null_and_error_params(void) {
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
  meta_arr[0] = &test_api_mega_meta;
  memset(&imap, 0, sizeof(imap));
  memset(buf, 0, sizeof(buf));

  /* Savepoints */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_create(NULL, "sp"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_create(&test_api_g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_rollback(NULL, "sp"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_rollback(&test_api_g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_release(NULL, "sp"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_savepoint_release(&test_api_g_db, NULL));

  /* Config & Pragmas */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_sqlite_pragma(NULL, "p"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_config_sqlite_pragma(&test_api_g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_postgres_set(NULL, "s"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_config_postgres_set(&test_api_g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_config_mysql_session(NULL, "s"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_config_mysql_session(&test_api_g_db, NULL));

  /* Raw & Delete All */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_execute_raw(NULL, "sql"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_execute_raw(&test_api_g_db, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_all(NULL, &test_api_mega_meta));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_all(&test_api_g_db, NULL));

  /* Find & Hydrate */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all(NULL, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all(&test_api_g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all(&test_api_g_db, &test_api_mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_int32(NULL, &test_api_mega_meta, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_int32(&test_api_g_db, NULL, 1, buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_find_by_id_int32(&test_api_g_db, &test_api_mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_string(NULL, &test_api_mega_meta, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_id_string(&test_api_g_db, NULL, "1", buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_find_by_id_string(&test_api_g_db, &test_api_mega_meta, NULL, buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_find_by_id_string(&test_api_g_db, &test_api_mega_meta, "1", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_for_update_by_id_int32(
                                    NULL, &test_api_mega_meta, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(&test_api_g_db, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_int32(&test_api_g_db,
                                              &test_api_mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_for_update_by_id_string(
                                    NULL, &test_api_mega_meta, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&test_api_g_db, NULL, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&test_api_g_db,
                                               &test_api_mega_meta, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_for_update_by_id_string(&test_api_g_db,
                                               &test_api_mega_meta, "1", NULL));

  /* Delete by id */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_id_int32(NULL, &test_api_mega_meta, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_id_int32(&test_api_g_db, NULL, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_id_string(NULL, &test_api_mega_meta, "1"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_id_string(&test_api_g_db, NULL, "1"));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete_by_id_string(
                                    &test_api_g_db, &test_api_mega_meta, NULL));

  /* Find One By String */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_one_by_string(
                                    NULL, &test_api_mega_meta, "id", "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&test_api_g_db, NULL, "id", "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&test_api_g_db, &test_api_mega_meta, NULL,
                                     "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&test_api_g_db, &test_api_mega_meta, "id",
                                     NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_one_by_string(&test_api_g_db, &test_api_mega_meta, "id",
                                     "1", NULL));

  /* Exists */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_int32(NULL, &test_api_mega_meta, 1, &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_int32(&test_api_g_db, NULL, 1, &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_int32(&test_api_g_db, &test_api_mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_string(NULL, &test_api_mega_meta, "1", &exists));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_exists_string(&test_api_g_db, NULL, "1", &exists));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_exists_string(&test_api_g_db, &test_api_mega_meta, NULL, &exists));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_exists_string(&test_api_g_db, &test_api_mega_meta, "1", NULL));

  /* Paginated */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_paginated(NULL, &test_api_mega_meta, buf, 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_paginated(&test_api_g_db, NULL, buf, 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_paginated(&test_api_g_db, &test_api_mega_meta, NULL,
                                     10, 0));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_lazy_load_paginated(NULL, &test_api_mega_meta, buf, "rel", 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_lazy_load_paginated(&test_api_g_db, NULL, buf, "rel", 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_lazy_load_paginated(&test_api_g_db, &test_api_mega_meta, NULL,
                                      "rel", 10, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_lazy_load_paginated(&test_api_g_db, &test_api_mega_meta, buf,
                                      NULL, 10, 0));

  /* Attach, Detach, Sync */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(NULL, &test_api_mega_meta, buf, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(&test_api_g_db, NULL, buf, "rel", buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_attach(&test_api_g_db, &test_api_mega_meta, NULL, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_attach(&test_api_g_db, &test_api_mega_meta, buf, NULL, buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_attach(&test_api_g_db, &test_api_mega_meta, buf, "rel", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(NULL, &test_api_mega_meta, buf, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(&test_api_g_db, NULL, buf, "rel", buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_detach(&test_api_g_db, &test_api_mega_meta, NULL, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_detach(&test_api_g_db, &test_api_mega_meta, buf, NULL, buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_detach(&test_api_g_db, &test_api_mega_meta, buf, "rel", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(NULL, &test_api_mega_meta, buf, "rel", buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(&test_api_g_db, NULL, buf, "rel", buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_sync(&test_api_g_db, &test_api_mega_meta,
                                           NULL, "rel", buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_sync(&test_api_g_db, &test_api_mega_meta, buf, NULL, buf, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_sync(&test_api_g_db, &test_api_mega_meta,
                                           buf, "rel", NULL, 1));

  /* Generic CRUD */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_generic(NULL, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_generic(&test_api_g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_generic(&test_api_g_db, &test_api_mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic(NULL, &test_api_mega_meta, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic(&test_api_g_db, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic(&test_api_g_db, &test_api_mega_meta, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic_string(NULL, &test_api_mega_meta, "1", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_get_generic_string(&test_api_g_db, NULL, "1", buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_get_generic_string(&test_api_g_db, &test_api_mega_meta, NULL, buf));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_get_generic_string(&test_api_g_db, &test_api_mega_meta, "1", NULL));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_find_all_generic(NULL, &test_api_mega_meta, &void_out, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_generic(&test_api_g_db, NULL, &void_out, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_generic(&test_api_g_db, &test_api_mega_meta, NULL,
                                   &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_generic(&test_api_g_db, &test_api_mega_meta,
                                   &void_out, NULL));

  /* Update Partial */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_partial(NULL, &test_api_mega_meta, buf, str_arr, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_partial(&test_api_g_db, NULL, buf, str_arr, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_partial(&test_api_g_db, &test_api_mega_meta, NULL,
                                 str_arr, 1));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_update_partial(&test_api_g_db, &test_api_mega_meta, buf, NULL, 1));

  /* Deep copy & Shard & Relations */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_deep_copy(NULL, buf, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_identity_map_get_or_set_int(NULL, &test_api_mega_meta, 1, buf,
                                              &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_identity_map_get_or_set_int(&imap, NULL, 1, buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_get_or_set_int(
                                    &imap, &test_api_mega_meta, 1, buf, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_identity_map_get_or_set_str(NULL, &test_api_mega_meta, "1",
                                              buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_identity_map_get_or_set_str(
                                    &imap, NULL, "1", buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_identity_map_get_or_set_str(&imap, &test_api_mega_meta, NULL,
                                              buf, &void_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_identity_map_get_or_set_str(&imap, &test_api_mega_meta, "1",
                                              buf, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(NULL, "key", &db_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(sm, NULL, &db_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_shard_route_hash(sm, "key", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_scatter_gather_generic(NULL, &test_api_mega_meta, &void_out,
                                         &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_scatter_gather_generic(sm, NULL, &void_out, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_scatter_gather_generic(
                                    sm, &test_api_mega_meta, NULL, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_scatter_gather_generic(
                                    sm, &test_api_mega_meta, &void_out, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_validate_relations(NULL, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_validate_relations(meta_arr, 0));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_build_relation_meta(NULL, (c_orm_relation_meta_t **)&void_out,
                                      &sz_out));

  /* Iterator & Batch */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(NULL, &test_api_mega_meta, "s", 1, &it));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_batch_init(&test_api_g_db, NULL, "s", 1, &it));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_find_batch_init(&test_api_g_db, &test_api_mega_meta, "s", 0, &it));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_find_batch_init(&test_api_g_db, &test_api_mega_meta, "s", 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(NULL, buf, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(it, NULL, &sz_out));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_next(it, buf, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_iterator_close(NULL));

  /* Composite keys */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_by_composite_key(
                                    NULL, &test_api_mega_meta, 1, var, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_composite_key(&test_api_g_db, NULL, 1, var, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_composite_key(&test_api_g_db, &test_api_mega_meta, 1,
                                        NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_by_composite_key(&test_api_g_db, &test_api_mega_meta, 1,
                                        var, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_composite_key(NULL, &test_api_mega_meta, 1, var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_composite_key(&test_api_g_db, NULL, 1, var));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_by_composite_key(&test_api_g_db, &test_api_mega_meta,
                                          1, NULL));

  /* Hydrate All / Row */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_hydrate_all(NULL, q, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_hydrate_all(&test_api_g_db, NULL, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_hydrate_all(&test_api_g_db, q, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_hydrate_all(&test_api_g_db, q, &test_api_mega_meta, NULL));

  /* Relations */
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relations_int32(NULL, &test_api_mega_meta, 1,
                                            str_arr, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_with_relations_int32(
                                    &test_api_g_db, NULL, 1, str_arr, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relations_int32(&test_api_g_db, &test_api_mega_meta,
                                            1, NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relations_int32(&test_api_g_db, &test_api_mega_meta,
                                            1, str_arr, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(NULL, &test_api_mega_meta, str_arr, 1,
                                          buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all_with_relations(
                                    &test_api_g_db, NULL, str_arr, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(&test_api_g_db, &test_api_mega_meta,
                                          NULL, 1, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relations(&test_api_g_db, &test_api_mega_meta,
                                          str_arr, 1, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_with_relation_int32(
                                    NULL, &test_api_mega_meta, 1, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_with_relation_int32(
                                    &test_api_g_db, NULL, 1, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relation_int32(&test_api_g_db, &test_api_mega_meta,
                                           1, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_with_relation_int32(&test_api_g_db, &test_api_mega_meta,
                                           1, "rel", NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_find_all_with_relation(
                                    NULL, &test_api_mega_meta, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relation(&test_api_g_db, NULL, "rel", buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relation(&test_api_g_db, &test_api_mega_meta,
                                         NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_find_all_with_relation(&test_api_g_db, &test_api_mega_meta,
                                         "rel", NULL));

  /* Insert, Update, Delete, Save */
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(NULL, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(&test_api_g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert(&test_api_g_db, &test_api_mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update(NULL, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_update(&test_api_g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update(&test_api_g_db, &test_api_mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(NULL, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_delete(&test_api_g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete(&test_api_g_db, &test_api_mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_save(NULL, &test_api_mega_meta, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_save(&test_api_g_db, NULL, buf));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_save(&test_api_g_db, &test_api_mega_meta, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch(NULL, &test_api_mega_meta, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch(&test_api_g_db, NULL, buf, 1, 1));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_insert_batch(&test_api_g_db, &test_api_mega_meta, NULL, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch_ext(NULL, &test_api_mega_meta, buf, 1, 1, 0,
                                   NULL, NULL));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_insert_batch_ext(&test_api_g_db, NULL, buf, 1, 1, 0, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_insert_batch_ext(&test_api_g_db, &test_api_mega_meta, NULL, 1,
                                   1, 0, NULL, NULL));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_batch(NULL, &test_api_mega_meta, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_update_batch(&test_api_g_db, NULL, buf, 1, 1));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_update_batch(&test_api_g_db, &test_api_mega_meta, NULL, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_batch(NULL, &test_api_mega_meta, buf, 1, 1));
  ASSERT_EQ(C_ORM_ERROR_MEMORY,
            c_orm_delete_batch(&test_api_g_db, NULL, buf, 1, 1));
  ASSERT_EQ(
      C_ORM_ERROR_MEMORY,
      c_orm_delete_batch(&test_api_g_db, &test_api_mega_meta, NULL, 1, 1));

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
enum greatest_test_res test_api_deep_branches(void) {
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

  local_vt = test_api_g_vt;
  local_vt.is_null = test_api_mock_is_null_true;
  local_db = test_api_g_db;
  local_db.vtable = &local_vt;

  ASSERT_EQ(C_ORM_OK,
            c_orm_hydrate_row_from(&local_db, dummy_q, &np_meta, &thnp, 0));
  ASSERT_EQ(NULL, thnp.str_val);
  ASSERT_EQ(NULL, thnp.json_val);
  ASSERT_EQ(NULL, thnp.blob_val.data);
  ASSERT_EQ(NULL, thnp.i32_val);

  /* 3. Query interceptor in c_orm_execute_raw */
  test_api_g_db.query_interceptor = dummy_query_interceptor;
  test_api_g_db.query_interceptor_ctx = &interceptor_called;
  ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(&test_api_g_db, "SELECT 1"));
  ASSERT_EQ(1, interceptor_called);
  interceptor_called = -1;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_execute_raw(&test_api_g_db, "SELECT 1"));
  test_api_g_db.query_interceptor = NULL;
  test_api_g_db.query_interceptor_ctx = NULL;

  /* 4. Missing query_delete_by_pk / query_select_by_pk */
  no_pk_meta = test_api_mega_meta;
  no_pk_meta.query_delete_by_pk = NULL;
  no_pk_meta.query_select_by_pk = NULL;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_by_id_string(&test_api_g_db, &no_pk_meta, "1"));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_by_id_int32(&test_api_g_db, &no_pk_meta, 1));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_exists_int32(&test_api_g_db, &no_pk_meta, 1, &exists));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_exists_string(&test_api_g_db, &no_pk_meta, "1", &exists));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_find_by_composite_key(
                                     &test_api_g_db, &no_pk_meta, 1, var, buf));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_delete_by_composite_key(&test_api_g_db, &no_pk_meta, 1, var));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_by_id_int32(&test_api_g_db, &no_pk_meta, 1, buf));

  /* View read-only checks */
  view_meta = test_api_mega_meta;
  view_meta.is_view = 1;
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_delete_by_id_int32(&test_api_g_db, &view_meta, 1));
  ASSERT_EQ(C_ORM_ERROR_READ_ONLY,
            c_orm_delete_by_composite_key(&test_api_g_db, &view_meta, 1, var));

  /* Composite key unknown variant */
  unk_var[0].type = 999;
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_find_by_composite_key(&test_api_g_db, &test_api_mega_meta, 1,
                                        unk_var, buf));
  ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED,
            c_orm_delete_by_composite_key(&test_api_g_db, &test_api_mega_meta,
                                          1, unk_var));

  /* Exists string without PK column */
  memset(&dummy_col, 0, sizeof(dummy_col));
  dummy_col.name = "dummy";
  dummy_col.is_pk = 0;
  no_pk_col_meta = test_api_mega_meta;
  no_pk_col_meta.columns = &dummy_col;
  no_pk_col_meta.num_columns = 1;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_exists_string(&test_api_g_db, &no_pk_col_meta, "1", &exists));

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
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_lazy_load_paginated(&test_api_g_db, &test_api_mega_meta, buf,
                                      "nonexistent", 10, 0));

  /* 9. find_for_update not found */
  test_api_g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_for_update_by_id_int32(&test_api_g_db,
                                              &test_api_mega_meta, 1, buf));
  test_api_g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_find_for_update_by_id_string(&test_api_g_db,
                                               &test_api_mega_meta, "1", buf));

  /* 10. Save with string PK and fallback */
  {
    c_orm_table_meta_t str_pk_meta;
    c_orm_column_meta_t str_pk_col;
    CoverageStrObj_t str_obj;
    str_pk_meta = test_api_mega_meta;
    str_pk_col = test_api_my_cols[1];
    str_pk_col.is_pk = 1;
    str_pk_col.type = C_ORM_TYPE_STRING;
    str_pk_col.offset = 0;
    str_pk_meta.columns = &str_pk_col;
    str_pk_meta.num_columns = 1;
    str_pk_meta.query_insert = "INSERT INTO t (id) VALUES (?)";
    str_pk_meta.query_update = "UPDATE t SET id = ? WHERE id = ?";

    str_obj.id = c_mut_s16;
    ASSERT_EQ(C_ORM_OK, c_orm_save(&test_api_g_db, &str_pk_meta, &str_obj));

    str_obj.id = c_mut_s17;
    ASSERT_EQ(C_ORM_OK, c_orm_save(&test_api_g_db, &str_pk_meta, &str_obj));

    str_pk_col.type = C_ORM_TYPE_INT64;
    ASSERT_EQ(C_ORM_OK, c_orm_save(&test_api_g_db, &str_pk_meta, &str_obj));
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
    test_api_g_step_count = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_update_partial(&test_api_g_db, &up_meta, &up_obj,
                                             up_fields, 1));

    /* Update float field -> now supported */
    test_api_g_step_count = 0;
    up_fields[0] = "score";
    ASSERT_EQ(C_ORM_OK, c_orm_update_partial(&test_api_g_db, &up_meta, &up_obj,
                                             up_fields, 1));

    /* Missing PK column */
    up_cols[0].is_pk = 0;
    ASSERT_EQ(
        C_ORM_ERROR_UNKNOWN,
        c_orm_update_partial(&test_api_g_db, &up_meta, &up_obj, up_fields, 1));
    up_cols[0].is_pk = 1;

    /* PK type neither int32 nor string */
    up_cols[0].type = C_ORM_TYPE_FLOAT;
    up_fields[0] = "count";
    ASSERT_EQ(
        C_ORM_ERROR_UNKNOWN,
        c_orm_update_partial(&test_api_g_db, &up_meta, &up_obj, up_fields, 1));
    c_orm_mock_finalize_cached_fail = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_update_partial(&test_api_g_db, &up_meta, &up_obj,
                                              up_fields, 1));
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
enum greatest_test_res test_attach_detach_sync_coverage(void) {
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
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&test_api_g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(1, child.parent_id);

  /* 2. Test c_orm_attach with on_attach returning error and OK */
  rels[0].on_attach = mock_attach_fail;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_attach(&test_api_g_db, &p_meta, &parent, "children", &child));
  rels[0].on_attach = mock_attach_ok;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&test_api_g_db, &p_meta, &parent, "children", &child));
  rels[0].on_attach = NULL;

  /* 3. Test c_orm_attach MANY_TO_MANY */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_attach(&test_api_g_db, &p_meta, &parent,
                                   "m2m_children", &child));

  /* 4. Test c_orm_detach ONE_TO_MANY (sets parent_id to 0) */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&test_api_g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(0, child.parent_id);

  /* 5. Test c_orm_detach with on_detach */
  rels[0].on_detach = mock_detach_fail;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_detach(&test_api_g_db, &p_meta, &parent, "children", &child));
  rels[0].on_detach = NULL;

  /* 6. Test c_orm_detach MANY_TO_MANY */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_detach(&test_api_g_db, &p_meta, &parent,
                                   "m2m_children", &child));

  /* 7. Test c_orm_sync ONE_TO_MANY */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_sync(&test_api_g_db, &p_meta, &parent, "children",
                                 children, 2));

  /* 8. Test c_orm_sync MANY_TO_MANY */
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_sync(&test_api_g_db, &p_meta, &parent,
                                 "m2m_children", children, 2));

  /* 9. Test set_null_field with all types: fk64 (nullable), f_val, d_val */
  rels[0].foreign_key = "fk64";
  ASSERT_EQ(C_ORM_OK,
            c_orm_default_malloc(sizeof(int64_t), (void **)&child.fk64));
  *child.fk64 = 99;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&test_api_g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(NULL, child.fk64);

  rels[0].foreign_key = "f_val";
  child.f_val = 5.0f;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&test_api_g_db, &p_meta, &parent, "children", &child));
  ASSERT_IN_RANGE(0.0, (double)child.f_val, 1e-6);

  rels[0].foreign_key = "d_val";
  child.d_val = 10.0;
  ASSERT_EQ(C_ORM_OK,
            c_orm_detach(&test_api_g_db, &p_meta, &parent, "children", &child));
  ASSERT_IN_RANGE(0.0, child.d_val, 1e-6);

  /* 10. Test set_int_field with fk64 (INT64 nullable allocating and non-null)
   */
  rels[0].foreign_key = "fk64";
  child.fk64 = NULL;
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&test_api_g_db, &p_meta, &parent, "children", &child));
  ASSERT(child.fk64 != NULL);
  ASSERT_EQ(1, *child.fk64);
  /* attach again when already allocated */
  ASSERT_EQ(C_ORM_OK,
            c_orm_attach(&test_api_g_db, &p_meta, &parent, "children", &child));
  ASSERT_EQ(1, *child.fk64);
  c_orm_system_free(child.fk64);
  child.fk64 = NULL;

  /* 11. Relation not found in attach/detach/sync */
  ASSERT_EQ(
      C_ORM_ERROR_NOT_FOUND,
      c_orm_attach(&test_api_g_db, &p_meta, &parent, "unknown_rel", &child));
  ASSERT_EQ(
      C_ORM_ERROR_NOT_FOUND,
      c_orm_detach(&test_api_g_db, &p_meta, &parent, "unknown_rel", &child));
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, c_orm_sync(&test_api_g_db, &p_meta, &parent,
                                              "unknown_rel", children, 2));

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
c_orm_error_t test_api_mock_encrypt_ok(const void *in_data, size_t in_size,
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
enum greatest_test_res test_bind_row_extended_coverage(void) {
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
  test_api_g_db.timezone.offset_minutes = 60;
  test_api_g_db.encrypt_hook = test_api_mock_encrypt_ok;
  test_api_g_step_count = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_insert(&test_api_g_db, &meta, &obj));
  ASSERT(obj.id != NULL);
  ASSERT(strlen(obj.id) > 0);
  c_orm_system_free(obj.id);
  obj.id = c_mut_s23;
  {
    void *enc_out = NULL;
    size_t enc_sz = 0;
    c_orm_malloc_fn_t orig_m = c_orm_malloc;
    c_orm_set_allocators(test_api_cov_always_null_malloc, c_orm_realloc,
                         c_orm_free);
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              test_api_mock_encrypt_ok("abc", 3, NULL, &enc_out, &enc_sz));
    ASSERT_EQ(C_ORM_ERROR_MEMORY, test_api_mock_test_encrypt_hook_ok(
                                      "abc", 3, NULL, &enc_out, &enc_sz));
    c_orm_set_allocators(orig_m, c_orm_realloc, c_orm_free);
    {
      int ok_ctx = 0;
      ASSERT_EQ(C_ORM_OK, test_api_dummy_batch_progress(0, 0, NULL));
      ASSERT_EQ(C_ORM_OK, test_api_dummy_batch_progress(0, 0, &ok_ctx));
    }
  }

  /* 2. Encrypt hook failure on string */
  test_api_g_db.encrypt_hook = mock_encrypt_fail;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&test_api_g_db, &meta, &obj));

  /* 3. Encrypt hook failure on blob */
  cols[2].is_secure = 0;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&test_api_g_db, &meta, &obj));

  /* 4. Type mismatch default */
  cols[2].is_secure = 1;
  test_api_g_db.encrypt_hook = NULL;
  test_api_g_db.timezone.offset_minutes = 0;
  cols[5].name = "unk";
  cols[5].type = (c_orm_type_t)99;
  cols[5].offset = offsetof(struct BindRowTestObj, unk_field);
  meta.num_columns = 6;
  ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
            c_orm_insert(&test_api_g_db, &meta, &obj));

  PASS();
}
