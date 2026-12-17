/**
 * @file test_api_coverage.c
 * @brief Cleanup regression tests and master api_coverage_suite orchestrator.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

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
    fail_vt.bind_string = test_api_mock_uuid_fail_bind_string;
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

    mdb->query_interceptor = test_api_mock_tx_keyword_interceptor;
    mdb->query_interceptor_ctx = (void *)(size_t) "BEGIN";
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_upsert_batch(mdb, &mmeta, mrows, 2, 10));

    mdb->query_interceptor_ctx = (void *)(size_t) "COMMIT";
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_upsert_batch(mdb, &mmeta, mrows, 2, 10));
    mdb->query_interceptor = NULL;
    mdb->query_interceptor_ctx = NULL;

    mmeta.hooks[C_ORM_HOOK_BEFORE_SAVE] = test_api_mock_upsert_fail_id2_hook;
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
    c_orm_set_allocators(test_api_mock_deep_malloc, test_api_mock_deep_realloc,
                         orig_f);
    test_api_g_deep_fail_oom = 1;
    test_api_g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(sdb, &tmeta, &trow));
    ASSERT_EQ(NULL, trow.created_at);
    ASSERT_EQ(NULL, trow.updated_at);

    /* Fail updated_at strdup when created_at was non-NULL (first_slot == NULL)
     */
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    ASSERT_EQ(C_ORM_OK, c_orm_strdup(preset_ts, &trow.created_at));
    c_orm_set_allocators(test_api_mock_deep_malloc, test_api_mock_deep_realloc,
                         orig_f);
    test_api_g_deep_fail_oom = 1;
    test_api_g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_insert(sdb, &tmeta, &trow));
    c_orm_system_free(trow.created_at);
    trow.created_at = NULL;
    test_api_g_deep_fail_oom = -1;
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
    c_orm_set_allocators(test_api_mock_deep_malloc, test_api_mock_deep_realloc,
                         orig_f);
    /* Find exact OOM step where parent[0] succeeds and parent[1] fails */
    {
      int st;
      for (st = 1;; ++st) {
        memset(p_arr_items, 0, sizeof(p_arr_items));
        p_arr_items[0].id = 1;
        p_arr_items[1].id = 2;
        test_api_g_deep_fail_oom = st;
        test_api_g_deep_alloc_cnt = 0;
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
        test_api_g_deep_fail_oom = st;
        test_api_g_deep_alloc_cnt = 0;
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
    test_api_g_deep_fail_oom = -1;

    /* ONE_TO_MANY resolve_n_plus_one failing realloc on 3rd child while
     * parent[1] is preloaded (!pre_loaded[1] False at line 8697) */
    {
      int st;
      for (st = 0;; ++st) {
        memset(p_arr_items, 0, sizeof(p_arr_items));
        p_arr_items[0].id = 1;
        p_arr_items[1].id = 2;
        p_arr_items[1].lazy_ctx.is_loaded = 1;
        test_api_g_deep_fail_realloc = st;
        test_api_g_deep_realloc_cnt = 0;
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
    test_api_g_deep_fail_realloc = -1;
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

  test_api_setup_vt();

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

  c_orm_set_allocators(test_api_mock_malloc_fail, test_api_mock_realloc_fail,
                       test_api_mock_free);
  test_api_mock_free(NULL);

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
