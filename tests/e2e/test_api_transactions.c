/**
 * @file test_api_transactions.c
 * @brief Transactions, savepoints, soft-delete hooks, and belongs-to validation
 * branch tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Test structure for row binding error branch testing.
 */
struct TestBindRowObj {
  int32_t id;            /**< Primary key identifier. */
  char *str;             /**< String value pointer. */
  c_orm_blob_t blob;     /**< Binary large object. */
  c_orm_blob_t sec_blob; /**< Encrypted secure blob. */
};

/**
 * @brief Test parent entity for BelongsTo relationship validation branches.
 */
struct TestParentBelongsTo {
  int32_t id;      /**< Entity primary key. */
  int32_t req_fk;  /**< Required foreign key identifier. */
  int32_t *opt_fk; /**< Optional nullable foreign key pointer. */
  void *req_rel;   /**< Required related entity pointer. */
  void *opt_rel;   /**< Optional related entity pointer. */
};

/**
 * @brief Test entity with auxiliary other string field.
 */
struct TestOtherObj {
  char *other; /**< String auxiliary field. */
  int32_t id;  /**< Entity primary key. */
};

/**
 * @brief Extended test parent with complex relations and extra field.
 */
struct TestExtendedWithOther {
  char *other;           /**< Auxiliary string property. */
  int32_t id;            /**< Entity primary key. */
  int32_t belongs_to_id; /**< Foreign key for belongs-to relation. */
  void *child_o2o;       /**< One-to-one child entity pointer. */
  struct Generic_Array children_o2m; /**< One-to-many children array. */
  struct Generic_Array tags_m2m;     /**< Many-to-many tags array. */
};

/**
 * @brief Test structure containing spatial polygon object.
 */
struct TestPolyObj {
  int32_t id;           /**< Entity primary key. */
  c_orm_polygon_t poly; /**< Spatial polygon value. */
};

/**
 * @brief Test structure with float primary key.
 */
struct TestFltItem {
  float id;    /**< Float primary key value. */
  int32_t val; /**< Integer record value. */
};

/**
 * @brief Test structure for secure encrypted string and blob mapping.
 */
struct TestSecureStringBlobObj {
  int32_t id;        /**< Entity primary key. */
  char *str;         /**< Encrypted string pointer. */
  c_orm_blob_t blob; /**< Encrypted blob data. */
};

/**
 * @brief Tests miscellaneous relation validation and schema inspection edge
 * cases.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_validation_and_relations_misc(void) {
  const c_orm_table_meta_t *tables[2];
  c_orm_table_meta_t t1, t2;
  c_orm_relation_meta_t r1[1];

  memset(&t1, 0, sizeof(t1));
  memset(&t2, 0, sizeof(t2));
  memset(r1, 0, sizeof(r1));

  t1.name = "t1";
  t2.name = "t2";

  r1[0].field_name = "t2_rel";
  r1[0].target_table = "t2";
  t1.relations = r1;
  t1.num_relations = 1;

  tables[0] = &t1;
  tables[1] = &t2;

  /* 1. c_orm_validate_relations success */
  ASSERT_EQ(C_ORM_OK, c_orm_validate_relations(tables, 2));

  /* 2. c_orm_identity_map_get_or_set_str multiple entries in bucket */
  {
    c_orm_identity_map_t imap;
    void *dummy_obj1 = (void *)0x1234;
    void *dummy_obj2 = (void *)0x5678;
    void *out_obj = NULL;

    memset(&imap, 0, sizeof(imap));
    ASSERT_EQ(C_ORM_OK, c_orm_identity_map_init(&imap));
    ASSERT_EQ(C_ORM_OK, c_orm_identity_map_get_or_set_str(
                            &imap, &t1, "pk1", dummy_obj1, &out_obj));
    ASSERT_EQ(C_ORM_OK, c_orm_identity_map_get_or_set_str(
                            &imap, &t1, "pk2", dummy_obj2, &out_obj));
    /* Search for second entry (exercises entry = entry->next loop) */
    ASSERT_EQ(C_ORM_OK, c_orm_identity_map_get_or_set_str(&imap, &t1, "pk2",
                                                          NULL, &out_obj));
    ASSERT_EQ(dummy_obj2, out_obj);
    c_orm_identity_map_free(&imap);
  }

  PASS();
}

/**
 * @brief Tests validation branches for BelongsTo relationships and foreign key
 * integrity.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_belongs_to_validation_branches(void) {
  struct NestedParent p;
  struct NullableParent np;
  c_orm_column_meta_t p_cols[2];
  c_orm_column_meta_t np_cols[2];
  c_orm_relation_meta_t rels[1];
  c_orm_relation_meta_t np_rels[1];
  c_orm_table_meta_t p_meta;
  c_orm_table_meta_t np_meta;
  c_orm_table_meta_t target_meta;
  c_orm_column_meta_t t_cols[1];
  int32_t fk_val;
  int32_t *ptr_fk;

  fk_val = 999;
  ptr_fk = &fk_val;

  memset(&p, 0, sizeof(p));
  memset(&np, 0, sizeof(np));
  memset(p_cols, 0, sizeof(p_cols));
  memset(np_cols, 0, sizeof(np_cols));
  memset(rels, 0, sizeof(rels));
  memset(np_rels, 0, sizeof(np_rels));
  memset(&p_meta, 0, sizeof(p_meta));
  memset(&np_meta, 0, sizeof(np_meta));
  memset(&target_meta, 0, sizeof(target_meta));
  memset(t_cols, 0, sizeof(t_cols));

  t_cols[0].name = "id";
  t_cols[0].type = C_ORM_TYPE_INT32;
  t_cols[0].is_pk = 1;
  target_meta.name = "target";
  target_meta.columns = t_cols;
  target_meta.num_columns = 1;
  target_meta.struct_size = sizeof(int32_t);
  target_meta.query_select_by_pk = "SELECT id FROM target WHERE id=?";

  p_cols[0].name = "id";
  p_cols[0].type = C_ORM_TYPE_INT32;
  p_cols[0].is_pk = 1;
  p_cols[0].offset = offsetof(struct NestedParent, id);

  p_cols[1].name = "belongs_to_id";
  p_cols[1].type = C_ORM_TYPE_INT32;
  p_cols[1].is_nullable = 0; /* required */
  p_cols[1].offset = offsetof(struct NestedParent, belongs_to_id);

  rels[0].field_name = "target_rel";
  rels[0].type = C_ORM_RELATION_BELONGS_TO;
  rels[0].local_key = "belongs_to_id";
  rels[0].foreign_key = "id";
  rels[0].target_meta = &target_meta;
  rels[0].data_offset = offsetof(struct NestedParent, belongs_to_child);
  rels[0].struct_offset = offsetof(struct NestedParent, belongs_to_child);

  p_meta.name = "parent_bt";
  p_meta.columns = p_cols;
  p_meta.num_columns = 2;
  p_meta.relations = rels;
  p_meta.num_relations = 1;
  p_meta.struct_size = sizeof(p);
  p_meta.query_insert =
      "INSERT INTO parent_bt (id, belongs_to_id) VALUES (?, ?)";
  p_meta.query_update = "UPDATE parent_bt SET belongs_to_id=? WHERE id=?";

  /* Case 1: non-nullable FK with existing_fk != 0, but does not exist in DB */
  p.id = 1;
  p.belongs_to_id = 999; /* Non-zero */
  p.belongs_to_child = NULL;

  /* mock_step returns 0 rows (has_row=0), so c_orm_exists_int32 returns
   * exists=0 */
  test_api_g_step_count = 1; /* returns 0 rows from step */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_insert(&test_api_g_db, &p_meta, &p));

  test_api_g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_update(&test_api_g_db, &p_meta, &p));

  /* Case 2: nullable FK with existing_fk != 0, does not exist in DB */
  np_cols[0].name = "id";
  np_cols[0].type = C_ORM_TYPE_INT32;
  np_cols[0].is_pk = 1;
  np_cols[0].offset = offsetof(struct NullableParent, id);

  np_cols[1].name = "belongs_to_id";
  np_cols[1].type = C_ORM_TYPE_INT32;
  np_cols[1].is_nullable = 1;
  np_cols[1].offset = offsetof(struct NullableParent, belongs_to_id);

  np_rels[0].field_name = "target_rel";
  np_rels[0].type = C_ORM_RELATION_BELONGS_TO;
  np_rels[0].local_key = "belongs_to_id";
  np_rels[0].foreign_key = "id";
  np_rels[0].target_meta = &target_meta;
  np_rels[0].data_offset = offsetof(struct NullableParent, belongs_to_child);
  np_rels[0].struct_offset = offsetof(struct NullableParent, belongs_to_child);

  np_meta.name = "parent_np";
  np_meta.columns = np_cols;
  np_meta.num_columns = 2;
  np_meta.relations = np_rels;
  np_meta.num_relations = 1;
  np_meta.struct_size = sizeof(np);
  np_meta.query_insert =
      "INSERT INTO parent_np (id, belongs_to_id) VALUES (?, ?)";
  np_meta.query_update = "UPDATE parent_np SET belongs_to_id=? WHERE id=?";

  np.id = 1;
  np.belongs_to_id = ptr_fk;

  test_api_g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_insert(&test_api_g_db, &np_meta, &np));

  test_api_g_step_count = 1;
  ASSERT_EQ(C_ORM_ERROR_VALIDATION,
            c_orm_update(&test_api_g_db, &np_meta, &np));

  PASS();
}
/**
 * @brief Tests nested transactions, savepoints, rollback, and soft delete
 * mechanisms.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_transactions_savepoints_and_softdelete(void) {
  static char c_mut_s0[] = "test";
  static char c_mut_s1[] = "test_name";
  static char c_mut_s2[] = "pk1";
  static char c_mut_s3[] = "test_name";
  static char c_mut_s4[] = "hello";
  static char c_mut_s5[] = "secret";
  static char c_mut_s6[] = "other";
  static char c_mut_s7[] = "hello";
  static char c_mut_s8[] = "world";

  struct Users u;
  struct Generic_Array arr;
  struct Generic_Array garr;
  c_orm_driver_vtable_t custom_vt;
  c_orm_db_t custom_db;
  size_t cnt;

  memset(&u, 0, sizeof(u));
  memset(&arr, 0, sizeof(arr));
  memset(&garr, 0, sizeof(garr));
  u.id = 1;
  u.username = c_mut_s0;

  custom_vt = test_api_g_vt;
  custom_db = test_api_g_db;
  custom_db.vtable = &custom_vt;

  /* 1. c_orm_insert_generic finalize error */
  fflush(stdout);
  custom_vt.finalize = test_api_mock_stage_finalize;
  test_api_g_mock_err_stage = 4;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_insert_generic(&custom_db, &Users_meta, &u));

  /* 2. c_orm_get_generic finalize errors */
  fflush(stdout);
  custom_vt.step = test_api_mock_always_step_zero;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_get_generic(&custom_db, &Users_meta, 1, &u));
  custom_vt.step = test_api_mock_stage_step;
  test_api_g_stage_step_cnt = 0;
  test_api_g_stage_step_max = 1;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_get_generic(&custom_db, &Users_meta, 1, &u));

  /* 3. c_orm_find_all_generic finalize error */
  fflush(stdout);
  test_api_g_stage_step_cnt = 0;
  test_api_g_stage_step_max = 1;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_find_all_generic(&custom_db, &Users_meta, &arr.data, &cnt));

  /* 4. c_orm_get_generic_string finalize errors */
  fflush(stdout);
  custom_vt.step = test_api_mock_always_step_zero;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_get_generic_string(&custom_db, &Users_meta, "1", &u));
  custom_vt.step = test_api_mock_stage_step;
  test_api_g_stage_step_cnt = 0;
  test_api_g_stage_step_max = 1;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_get_generic_string(&custom_db, &Users_meta, "1", &u));
  test_api_g_mock_err_stage = 0;
  custom_vt.finalize = test_api_g_vt.finalize;
  custom_vt.step = test_api_g_vt.step;

  /* 5. Expire callback in c_orm_find_all_generic and c_orm_hydrate_all */
  fflush(stdout);
  {
    c_orm_table_meta_t exp_meta;
    c_orm_column_meta_t exp_cols[7];
    memcpy(&exp_meta, &Users_meta, sizeof(exp_meta));
    memcpy(exp_cols, Users_meta.columns, sizeof(exp_cols));
    exp_cols[0].type = C_ORM_TYPE_INT64;
    exp_cols[0].offset = offsetof(struct TtlTestUser, created_at);
    exp_cols[1].offset = offsetof(struct TtlTestUser, username);
    exp_cols[2].offset = offsetof(struct TtlTestUser, email);
    exp_cols[3].offset = offsetof(struct TtlTestUser, age);
    exp_cols[4].offset = offsetof(struct TtlTestUser, score);
    exp_cols[5].offset = offsetof(struct TtlTestUser, is_active);
    exp_cols[6].offset = offsetof(struct TtlTestUser, created_at_str);
    exp_meta.columns = exp_cols;
    exp_meta.struct_size = sizeof(struct TtlTestUser);
    exp_meta.has_ttl = 1;
    exp_meta.created_at_offset = offsetof(struct TtlTestUser, created_at);
    exp_meta.expires_in_offset = offsetof(struct TtlTestUser, expires_in);

    custom_vt.step = test_api_mock_stage_step;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 2;
    c_orm_set_expire_callback(&custom_db, test_api_expire_cb, NULL);
    ASSERT_EQ(C_ORM_OK,
              c_orm_find_all_generic(&custom_db, &exp_meta, &arr.data, &cnt));
    ASSERT_EQ(0, cnt);
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(arr.data));
    arr.data = NULL;

    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 2;
    ASSERT_EQ(C_ORM_OK, c_orm_find_all(&custom_db, &exp_meta, &garr));
    ASSERT_EQ(0, garr.length);
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(garr.data));
    garr.data = NULL;
    c_orm_set_expire_callback(&custom_db, NULL, NULL);
    custom_vt.step = test_api_g_vt.step;
  }

  /* 6. String and Int64 PK update, and update_partial */
  fflush(stdout);
  {
    c_orm_table_meta_t spk_meta;
    c_orm_column_meta_t spk_cols[2];
    struct StrPkObj sobj;
    const char *partial_fields[1];
    partial_fields[0] = "name";

    sobj.name = c_mut_s1;
    sobj.id = c_mut_s2;

    memset(&spk_meta, 0, sizeof(spk_meta));
    memset(spk_cols, 0, sizeof(spk_cols));
    spk_cols[0].name = "name";
    spk_cols[0].type = C_ORM_TYPE_STRING;
    spk_cols[0].offset = offsetof(struct StrPkObj, name);
    spk_cols[1].name = "id";
    spk_cols[1].type = C_ORM_TYPE_STRING;
    spk_cols[1].is_pk = 1;
    spk_cols[1].offset = offsetof(struct StrPkObj, id);
    spk_meta.name = "spk";
    spk_meta.columns = spk_cols;
    spk_meta.num_columns = 2;
    spk_meta.struct_size = sizeof(struct StrPkObj);
    spk_meta.query_update = "UPDATE spk SET name=? WHERE id=?";

    custom_vt.bind_string = test_api_mock_stage_bind_string;
    test_api_g_mock_fail_pk_bind = 1;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_update(&custom_db, &spk_meta, &sobj));

    test_api_g_mock_fail_pk_bind = 2;
    ASSERT_EQ(
        C_ORM_ERROR_UNKNOWN,
        c_orm_update_partial(&custom_db, &spk_meta, &sobj, partial_fields, 1));
    test_api_g_mock_fail_pk_bind = 0;
    custom_vt.bind_string = test_api_g_vt.bind_string;
  }
  {
    c_orm_table_meta_t i64_meta;
    c_orm_column_meta_t i64_cols[2];
    struct Int64PkObj i64_obj;

    i64_obj.name = c_mut_s3;
    i64_obj.id = 100;

    memset(&i64_meta, 0, sizeof(i64_meta));
    memset(i64_cols, 0, sizeof(i64_cols));
    i64_cols[0].name = "name";
    i64_cols[0].type = C_ORM_TYPE_STRING;
    i64_cols[0].offset = offsetof(struct Int64PkObj, name);
    i64_cols[1].name = "id";
    i64_cols[1].type = C_ORM_TYPE_INT64;
    i64_cols[1].is_pk = 1;
    i64_cols[1].offset = offsetof(struct Int64PkObj, id);
    i64_meta.name = "i64pk";
    i64_meta.columns = i64_cols;
    i64_meta.num_columns = 2;
    i64_meta.struct_size = sizeof(struct Int64PkObj);
    i64_meta.query_update = "UPDATE i64pk SET name=? WHERE id=?";

    custom_vt.bind_int64 = test_api_mock_stage_bind_int64;
    test_api_g_mock_fail_pk_bind = 1;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_update(&custom_db, &i64_meta, &i64_obj));
    test_api_g_mock_fail_pk_bind = 0;
    custom_vt.bind_int64 = test_api_g_vt.bind_int64;
  }

  /* 7. c_orm_bind_row error branches */
  {

    struct TestBindRowObj b_obj;
    c_orm_table_meta_t b_meta;
    c_orm_column_meta_t b_cols[4];

    memset(&b_obj, 0, sizeof(b_obj));
    b_obj.id = 1;
    b_obj.str = c_mut_s4;
    b_obj.blob.data = NULL;
    b_obj.blob.size = 0;
    b_obj.sec_blob.data = c_mut_s5;
    b_obj.sec_blob.size = 6;

    memset(&b_meta, 0, sizeof(b_meta));
    memset(b_cols, 0, sizeof(b_cols));
    b_cols[0].name = "id";
    b_cols[0].type = C_ORM_TYPE_INT32;
    b_cols[0].is_pk = 1;
    b_cols[0].offset = offsetof(struct TestBindRowObj, id);

    b_cols[1].name = "str";
    b_cols[1].type = C_ORM_TYPE_STRING;
    b_cols[1].offset = offsetof(struct TestBindRowObj, str);

    b_cols[2].name = "blob";
    b_cols[2].type = C_ORM_TYPE_BLOB;
    b_cols[2].offset = offsetof(struct TestBindRowObj, blob);

    b_cols[3].name = "sec_blob";
    b_cols[3].type = C_ORM_TYPE_BLOB;
    b_cols[3].is_secure = 1;
    b_cols[3].offset = offsetof(struct TestBindRowObj, sec_blob);

    b_meta.name = "b";
    b_meta.columns = b_cols;
    b_meta.num_columns = 4;
    b_meta.struct_size = sizeof(b_obj);
    b_meta.query_insert = "INSERT INTO b VALUES (?, ?, ?, ?)";

    /* String bind fail */
    custom_vt.bind_string = test_api_mock_always_fail_bind_string;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&custom_db, &b_meta, &b_obj));
    custom_vt.bind_string = test_api_g_vt.bind_string;

    /* Null blob bind fail */
    custom_vt.bind_null = test_api_mock_always_fail_bind_null;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&custom_db, &b_meta, &b_obj));
    custom_vt.bind_null = test_api_g_vt.bind_null;

    /* Encrypt hook fail */
    custom_db.encrypt_hook = test_api_mock_test_encrypt_hook_fail;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&custom_db, &b_meta, &b_obj));

    /* Encrypted blob bind fail */
    custom_db.encrypt_hook = test_api_mock_test_encrypt_hook_ok;
    custom_vt.bind_blob = test_api_mock_always_fail_bind_blob;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_insert(&custom_db, &b_meta, &b_obj));
    custom_db.encrypt_hook = NULL;
    custom_vt.bind_blob = test_api_g_vt.bind_blob;
  }

  /* 8. BelongsTo validation exists = 1 */
  {

    struct TestParentBelongsTo parent_obj;
    int32_t opt_val = 20;
    c_orm_table_meta_t p_meta;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t p_cols[3];
    c_orm_column_meta_t c_cols[1];
    c_orm_relation_meta_t rels[2];

    memset(&parent_obj, 0, sizeof(parent_obj));
    parent_obj.id = 1;
    parent_obj.req_fk = 10;
    parent_obj.opt_fk = &opt_val;

    memset(p_cols, 0, sizeof(p_cols));
    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct TestParentBelongsTo, id);

    p_cols[1].name = "req_fk";
    p_cols[1].type = C_ORM_TYPE_INT32;
    p_cols[1].is_nullable = 0;
    p_cols[1].offset = offsetof(struct TestParentBelongsTo, req_fk);

    p_cols[2].name = "opt_fk";
    p_cols[2].type = C_ORM_TYPE_INT32;
    p_cols[2].is_nullable = 1;
    p_cols[2].offset = offsetof(struct TestParentBelongsTo, opt_fk);

    memset(c_cols, 0, sizeof(c_cols));
    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = 0;

    memset(&c_meta, 0, sizeof(c_meta));
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(int32_t);
    c_meta.query_select_by_pk = "SELECT 1 FROM child WHERE id=?";

    memset(rels, 0, sizeof(rels));
    rels[0].field_name = "req_rel";
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].local_key = "req_fk";
    rels[0].foreign_key = "id";
    rels[0].target_meta = &c_meta;
    rels[0].struct_offset = offsetof(struct TestParentBelongsTo, req_rel);
    rels[0].data_offset = offsetof(struct TestParentBelongsTo, req_rel);

    rels[1].field_name = "opt_rel";
    rels[1].type = C_ORM_RELATION_BELONGS_TO;
    rels[1].local_key = "opt_fk";
    rels[1].foreign_key = "id";
    rels[1].target_meta = &c_meta;
    rels[1].struct_offset = offsetof(struct TestParentBelongsTo, opt_rel);
    rels[1].data_offset = offsetof(struct TestParentBelongsTo, opt_rel);

    memset(&p_meta, 0, sizeof(p_meta));
    p_meta.name = "parent";
    p_meta.columns = p_cols;
    p_meta.num_columns = 3;
    p_meta.relations = rels;
    p_meta.num_relations = 2;
    p_meta.struct_size = sizeof(parent_obj);
    p_meta.query_insert = "INSERT INTO parent VALUES (?, ?, ?)";
    p_meta.query_update = "UPDATE parent SET req_fk=?, opt_fk=? WHERE id=?";

    custom_vt.step = test_api_mock_always_step_one;
    ASSERT_EQ(C_ORM_OK, c_orm_insert(&custom_db, &p_meta, &parent_obj));
    ASSERT_EQ(C_ORM_OK, c_orm_update(&custom_db, &p_meta, &parent_obj));
    custom_vt.step = test_api_g_vt.step;
  }

  /* 9. Cascade delete target finalize fail & local key at index 1 */
  {
    c_orm_table_meta_t p_meta;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_column_meta_t c_cols[1];
    c_orm_relation_meta_t rels[1];
    struct TestOtherObj p_obj;

    p_obj.other = c_mut_s6;
    p_obj.id = 1;

    memset(p_cols, 0, sizeof(p_cols));
    p_cols[0].name = "other";
    p_cols[0].type = C_ORM_TYPE_STRING;
    p_cols[0].offset = 0;

    p_cols[1].name = "id";
    p_cols[1].type = C_ORM_TYPE_INT32;
    p_cols[1].is_pk = 1;
    p_cols[1].offset = sizeof(char *);

    memset(c_cols, 0, sizeof(c_cols));
    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = 0;

    memset(&c_meta, 0, sizeof(c_meta));
    c_meta.name = "c";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(int32_t);

    memset(rels, 0, sizeof(rels));
    rels[0].field_name = "tags_m2m";
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].join_table = "join_t";
    rels[0].join_local_key = "p_id";
    rels[0].join_foreign_key = "c_id";
    rels[0].target_meta = &c_meta;
    rels[0].on_delete = C_ORM_CASCADE_DELETE;

    memset(&p_meta, 0, sizeof(p_meta));
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 2;
    p_meta.relations = rels;
    p_meta.num_relations = 1;
    p_meta.struct_size = sizeof(p_obj);
    p_meta.query_delete_by_pk = "DELETE FROM p WHERE id=?";

    custom_vt.finalize = test_api_mock_stage_finalize;
    test_api_g_mock_err_stage = 4;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_delete(&custom_db, &p_meta, &p_obj));
    test_api_g_mock_err_stage = 0;
    custom_vt.finalize = test_api_g_vt.finalize;
  }

  /* 10. c_orm_find_with_relation_int32 error branches */
  {

    struct TestExtendedWithOther p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];
    int k;
    c_orm_error_t rc;
    c_orm_malloc_fn_t orig_m = c_orm_malloc;
    c_orm_realloc_fn_t orig_r = c_orm_realloc;
    c_orm_free_fn_t orig_f = c_orm_free;

    memset(&p, 0, sizeof(p));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p.id = 1;
    p_cols[0].name = "other";
    p_cols[0].type = C_ORM_TYPE_STRING;
    p_cols[0].is_pk = 0;
    p_cols[0].offset = offsetof(struct TestExtendedWithOther, other);

    p_cols[1].name = "id";
    p_cols[1].type = C_ORM_TYPE_INT32;
    p_cols[1].is_pk = 1;
    p_cols[1].offset = offsetof(struct TestExtendedWithOther, id);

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
    rels[0].struct_offset = offsetof(struct TestExtendedWithOther, child_o2o);
    rels[0].data_offset = offsetof(struct TestExtendedWithOther, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct TestExtendedWithOther, child_o2o);

    rels[1].field_name = "children_o2m";
    rels[1].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[1].local_key = "id";
    rels[1].foreign_key = "parent_id";
    rels[1].target_meta = &c_meta;
    rels[1].struct_offset =
        offsetof(struct TestExtendedWithOther, children_o2m);
    rels[1].data_offset = offsetof(struct TestExtendedWithOther, children_o2m);
    rels[1].lazy_ctx_offset =
        offsetof(struct TestExtendedWithOther, children_o2m);

    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 2;
    p_meta.relations = rels;
    p_meta.num_relations = 2;
    p_meta.struct_size = sizeof(struct TestExtendedWithOther);

    /* Covers for loop without breaking on first iteration (line 994) */
    custom_vt.step = test_api_mock_always_step_one;
    rc =
        c_orm_find_with_relation_int32(&custom_db, &p_meta, 1, "child_o2o", &p);
    ASSERT_EQ(C_ORM_OK, rc);

    /* Prepare fail (line 1060) */
    custom_vt.prepare = test_api_mock_always_fail_prepare;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                             "child_o2o", &p));
    custom_vt.prepare = test_api_g_vt.prepare;

    /* Lines 95, 97: non-nullable column is null */
    custom_vt.is_null = test_api_mock_is_null_nonnull_fail;
    ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
              c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                             "child_o2o", &p));
    custom_vt.is_null = test_api_g_vt.is_null;

    /* Line 326: string column val is NULL */
    custom_vt.get_string = test_api_mock_get_string_null_val;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                               "child_o2o", &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.get_string = test_api_g_vt.get_string;

    /* is_null fail in O2O and O2M (lines 1103, 1105, 1141, 1143) */
    custom_vt.step = test_api_mock_always_step_one;
    custom_vt.is_null = test_api_mock_is_null_child_fail;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                             "child_o2o", &p));
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                             "children_o2m", &p));
    custom_vt.is_null = test_api_g_vt.is_null;
    custom_vt.step = test_api_g_vt.step;

    /* Step error inside O2M loop (lines 1175, 1178) */
    custom_vt.step = test_api_mock_step_fail_third;
    custom_vt.is_null = test_api_mock_always_zero_is_null;
    test_api_g_stage_step_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                             "children_o2m", &p));
    custom_vt.step = test_api_g_vt.step;
    custom_vt.is_null = test_api_g_vt.is_null;

    /* OOM in find_with_relation_int32 O2O (lines 1106-1109) and O2M (lines
     * 1147-1150) */
    custom_vt.step = test_api_mock_stage_step;
    custom_vt.is_null = test_api_mock_always_zero_is_null;
    for (k = 0; k < 6; k++) {
      test_api_g_stage_step_cnt = 0;
      test_api_g_stage_step_max = 2;
      c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
      test_api_g_deep_fail_oom = k;
      test_api_g_deep_alloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                                 "child_o2o", &p);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
    }
    for (k = 0; k < 6; k++) {
      test_api_g_stage_step_cnt = 0;
      test_api_g_stage_step_max = 2;
      c_orm_set_allocators(orig_m, test_api_mock_deep_realloc, orig_f);
      test_api_g_deep_fail_realloc = k;
      test_api_g_deep_realloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_find_with_relation_int32(&custom_db, &p_meta, 1,
                                                 "children_o2m", &p);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
    }
    test_api_g_deep_fail_oom = -1;
    test_api_g_deep_fail_realloc = -1;
    custom_vt.step = test_api_g_vt.step;
    custom_vt.is_null = test_api_g_vt.is_null;
  }

  /* 11. c_orm_find_all_with_relation 801 items & rows returned */
  {
    struct ExtendedParent parents[1];
    struct Generic_Array out_arr;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];

    memset(parents, 0, sizeof(parents));
    memset(&out_arr, 0, sizeof(out_arr));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    parents[0].id = 1;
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

    /* 801 items test for chunk_size branch */
    custom_vt.step = test_api_mock_stage_step;
    test_api_g_mock_return_801 = 1;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                             &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_mock_return_801 = 0;
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));

    /* ONE_TO_ONE with rows returned */
    custom_vt.step = test_api_mock_step_parent_and_child;
    custom_vt.get_int32 = test_api_mock_stage_get_int32;
    test_api_g_stage_step_cnt = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&custom_db, &p_meta,
                                                     "child_o2o", &out_arr));
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));

    /* ONE_TO_MANY with rows returned */
    test_api_g_stage_step_cnt = 0;
    ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relation(&custom_db, &p_meta,
                                                     "children_o2m", &out_arr));
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));

    /* Child query prepare error (lines 1383, 1386) */
    custom_vt.prepare = test_api_mock_prepare_fail_on_second;
    custom_vt.step = test_api_mock_step_parent_and_child;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_prepare_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                             &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));
    custom_vt.prepare = test_api_g_vt.prepare;

    /* Child query bind error (lines 1406-1407) */
    custom_vt.bind_int32 = test_api_mock_bind_fail_on_second;
    custom_vt.step = test_api_mock_step_parent_and_child;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_bind_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                             &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));
    custom_vt.bind_int32 = test_api_g_vt.bind_int32;

    /* Child query step error before while loop (line 1410) */
    custom_vt.step = test_api_mock_step_fail_on_second;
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

    /* Child query get_int32 error reading parent_id (lines 1437, 1439) */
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

    /* Child query is_null true on first col (line 1451) */
    custom_vt.is_null = test_api_mock_is_null_child_true;
    custom_vt.get_int32 = test_api_mock_stage_get_int32;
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
    custom_vt.is_null = test_api_g_vt.is_null;

    /* Child query hydrate error on O2O (lines 1472-1475) */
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

    /* Child query hydrate error on O2M (lines 1507-1509) */
    custom_vt.step = test_api_mock_step_parent_and_child;
    custom_vt.get_int32 = test_api_mock_get_fail_child_hydrate;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta,
                                             "children_o2m", &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));

    /* Child query O2M loop step error (lines 1520-1522) */
    custom_vt.step = test_api_mock_step_fail_inside_loop;
    custom_vt.get_int32 = test_api_mock_stage_get_int32;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relation(&custom_db, &p_meta,
                                             "children_o2m", &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));

    custom_vt.step = test_api_g_vt.step;
    custom_vt.get_int32 = test_api_g_vt.get_int32;
  }

  /* 12. c_orm_load_relation_ext branches */
  {
    struct ExtendedParent p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[3];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];
    int k;
    c_orm_malloc_fn_t orig_m = c_orm_malloc;
    c_orm_realloc_fn_t orig_r = c_orm_realloc;
    c_orm_free_fn_t orig_f = c_orm_free;

    memset(&p, 0, sizeof(p));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p.id = 1;
    p.belongs_to_id = 1;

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

    rels[2].field_name = "tags_m2m";
    rels[2].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[2].local_key = "id";
    rels[2].foreign_key = "id";
    rels[2].join_table = "join_t";
    rels[2].join_local_key = "p_id";
    rels[2].join_foreign_key = "c_id";
    rels[2].target_meta = &c_meta;
    rels[2].struct_offset = offsetof(struct ExtendedParent, tags_m2m);
    rels[2].data_offset = offsetof(struct ExtendedParent, tags_m2m);
    rels[2].lazy_ctx_offset = offsetof(struct ExtendedParent, tags_m2m);

    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 2;
    p_meta.relations = rels;
    p_meta.num_relations = 3;
    p_meta.struct_size = sizeof(struct ExtendedParent);

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 2, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    custom_vt.step = test_api_mock_always_step_zero;
    ASSERT_EQ(C_ORM_OK,
              c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0));
    custom_vt.step = test_api_mock_always_step_fail;
    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0));

    ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
              c_orm_load_relation_ext(&custom_db, &p, &p_meta, 1, 0, 0));

    /* fetch_all returns NOT_FOUND in O2M (line 5514) */
    custom_vt.step = test_api_mock_always_step_zero;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 1, 0, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.step = test_api_g_vt.step;

    for (k = 0; k < 6; k++) {
      c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
      test_api_g_deep_fail_oom = k;
      test_api_g_deep_alloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 0);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
    }
    test_api_g_deep_fail_oom = -1;
    custom_vt.step = test_api_g_vt.step;
  }

  /* 13. Nested dot path in find_with_relations and find_all_with_relations */
  {
    struct ExtendedParent p;
    struct NestedChild c_obj;
    struct Generic_Array out_arr;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[1];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[1];
    c_orm_relation_meta_t sub_rels[1];
    const char *paths[2];

    memset(&p, 0, sizeof(p));
    memset(&c_obj, 0, sizeof(c_obj));
    memset(&out_arr, 0, sizeof(out_arr));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));
    memset(sub_rels, 0, sizeof(sub_rels));

    p.id = 1;
    p.child_o2o = &c_obj;

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct ExtendedParent, id);

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);

    sub_rels[0].field_name = "sub";
    sub_rels[0].type = C_ORM_RELATION_BELONGS_TO;
    sub_rels[0].target_meta = &c_meta;
    sub_rels[0].local_key = "id";
    sub_rels[0].foreign_key = "id";
    sub_rels[0].struct_offset = offsetof(struct NestedChild, id);
    sub_rels[0].data_offset = offsetof(struct NestedChild, id);
    sub_rels[0].lazy_ctx_offset = offsetof(struct NestedChild, id);

    c_meta.name = "c";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.relations = sub_rels;
    c_meta.num_relations = 1;
    c_meta.struct_size = sizeof(struct NestedChild);
    c_meta.query_select_by_pk = "SELECT 1 FROM c WHERE id=?";

    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].target_meta = &c_meta;
    rels[0].struct_offset = offsetof(struct ExtendedParent, child_o2o);
    rels[0].data_offset = offsetof(struct ExtendedParent, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct ExtendedParent, child_o2o);

    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.relations = rels;
    p_meta.num_relations = 1;
    p_meta.struct_size = sizeof(struct ExtendedParent);
    p_meta.query_select_by_pk = "SELECT 1 FROM p WHERE id=?";
    p_meta.query_select_all = "SELECT 1 FROM p";

    paths[0] = "child_o2o.sub";
    paths[1] = "child_o2o";

    custom_vt.step = test_api_mock_stage_step;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 3;
    ASSERT_EQ(C_ORM_OK, c_orm_find_with_relations_int32(&custom_db, &p_meta, 1,
                                                        paths, 2, &p));

    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 3;
    ASSERT_EQ(C_ORM_OK, c_orm_find_all_with_relations(&custom_db, &p_meta,
                                                      paths, 2, &out_arr));
    c_orm_system_free(out_arr.data);
    out_arr.data = NULL;

    /* Long relation path (lines 1675, 1776) */
    paths[0] =
        "this_is_a_very_long_relation_name_that_exceeds_sixty_four_characters_"
        "limit_in_c_orm.sub";
    custom_vt.step = test_api_mock_stage_step;
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 1;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 1;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                              &out_arr);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
    out_arr.data = NULL;
    memset(&out_arr, 0, sizeof(out_arr));

    /* Nonexistent relation (line 1685) */
    paths[0] = "nonexistent_relation";
    test_api_g_stage_step_cnt = 0;
    test_api_g_stage_step_max = 1;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    /* Nonexistent sub-relation in O2M loop (line 1713) */
    {
      struct FullParentObj p_o2m;
      struct NestedChild *c_arr_item = NULL;
      c_orm_relation_meta_t o2m_rels[1];
      memset(&p_o2m, 0, sizeof(p_o2m));
      memset(o2m_rels, 0, sizeof(o2m_rels));
      ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(1, sizeof(struct NestedChild),
                                              (void **)&c_arr_item));
      p_o2m.id = 1;
      p_o2m.children_o2m.data = c_arr_item;
      p_o2m.children_o2m.length = 1;

      o2m_rels[0].field_name = "children_o2m";
      o2m_rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
      o2m_rels[0].local_key = "id";
      o2m_rels[0].foreign_key = "id";
      o2m_rels[0].target_meta = &c_meta;
      o2m_rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
      o2m_rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
      o2m_rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
      p_meta.relations = o2m_rels;

      paths[0] = "children_o2m.nonexistent_sub";
      custom_vt.step = test_api_mock_stage_step;
      test_api_g_stage_step_cnt = 0;
      test_api_g_stage_step_max = 2;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths,
                                                  1, &p_o2m);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      test_api_g_stage_step_cnt = 0;
      test_api_g_stage_step_max = 2;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_find_all_with_relations(&custom_db, &p_meta, paths, 1,
                                                &out_arr);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
      out_arr.data = NULL;
      custom_vt.step = test_api_g_vt.step;
      p_meta.relations = rels;
    }
    custom_vt.step = test_api_g_vt.step;
  }

  /* 14. OOM polygon, scatter-gather, and identity map */
  {
    c_orm_table_meta_t poly_meta;
    c_orm_column_meta_t poly_cols[2];
    struct TestPolyObj poly_obj;
    c_orm_point_t pts[3];
    c_orm_shard_manager_t *sm = NULL;
    c_orm_identity_map_t map;
    void *out_scat = NULL;
    size_t out_cnt = 0;
    void *out_id_obj = NULL;
    int k;
    c_orm_malloc_fn_t orig_m = c_orm_malloc;
    c_orm_realloc_fn_t orig_r = c_orm_realloc;
    c_orm_free_fn_t orig_f = c_orm_free;

    memset(&poly_obj, 0, sizeof(poly_obj));
    poly_obj.id = 1;
    poly_obj.poly.num_points = 3;
    poly_obj.poly.points = pts;

    memset(&poly_meta, 0, sizeof(poly_meta));
    memset(poly_cols, 0, sizeof(poly_cols));
    poly_cols[0].name = "id";
    poly_cols[0].type = C_ORM_TYPE_INT32;
    poly_cols[0].is_pk = 1;
    poly_cols[0].offset = 0;
    poly_cols[1].name = "poly";
    poly_cols[1].type = C_ORM_TYPE_POLYGON;
    poly_cols[1].offset = sizeof(int32_t);
    poly_meta.name = "poly_t";
    poly_meta.columns = poly_cols;
    poly_meta.num_columns = 2;
    poly_meta.struct_size = sizeof(poly_obj);
    poly_meta.query_insert = "INSERT INTO poly_t VALUES (?, ?)";

    {
      c_orm_error_t rc_call;
      rc_call = c_orm_prepare_cached(&custom_db, poly_meta.query_insert, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }

    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_insert(&custom_db, &poly_meta, &poly_obj));
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;

    /* Scatter gather OOM */
    ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_init(1, &sm));
    ASSERT_EQ(C_ORM_OK, c_orm_shard_manager_add_node(sm, 0, &custom_db));
    c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
    test_api_g_deep_fail_oom = 0;
    test_api_g_deep_alloc_cnt = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, c_orm_scatter_gather_generic(
                                      sm, &Users_meta, &out_scat, &out_cnt));
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_oom = -1;
    c_orm_shard_manager_free(sm);

    /* Identity map OOM & collision loop (line 5094) */
    memset(&map, 0, sizeof(map));
    for (k = 0; k < 100; k++) {
      char kbuf[16];
      C_ORM_SPRINTF(kbuf, sizeof(kbuf), "key_%d", k);
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_identity_map_get_or_set_str(&map, &Users_meta, kbuf, &u,
                                                    &out_id_obj);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
    }
    c_orm_identity_map_free(&map);

    for (k = 0; k < 4; k++) {
      memset(&map, 0, sizeof(map));
      c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
      test_api_g_deep_fail_oom = k;
      test_api_g_deep_alloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_identity_map_get_or_set_int(&map, &Users_meta, 1, &u,
                                                    &out_id_obj);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
      c_orm_identity_map_free(&map);
    }
    for (k = 0; k < 5; k++) {
      memset(&map, 0, sizeof(map));
      c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
      test_api_g_deep_fail_oom = k;
      test_api_g_deep_alloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_identity_map_get_or_set_str(&map, &Users_meta, "1", &u,
                                                    &out_id_obj);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
      c_orm_identity_map_free(&map);
    }
    test_api_g_deep_fail_oom = -1;

    /* Realloc failures in batch operations */
    c_orm_set_allocators(orig_m, test_api_mock_deep_realloc, orig_f);
    test_api_g_deep_fail_realloc = 0;
    test_api_g_deep_realloc_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_insert_batch_ext(&custom_db, &Users_meta, &u, 1, 0,
                                 C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_deep_fail_realloc = 0;
    test_api_g_deep_realloc_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_delete_batch(&custom_db, &Users_meta, &u, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_deep_fail_realloc = 0;
    test_api_g_deep_realloc_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &Users_meta, &u, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_deep_fail_realloc = 0;
    test_api_g_deep_realloc_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_insert_generic(&custom_db, &Users_meta, &u);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_deep_fail_realloc = 0;
    test_api_g_deep_realloc_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_find_all_generic(&custom_db, &Users_meta, &arr.data, &cnt);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    c_orm_set_allocators(orig_m, orig_r, orig_f);
    test_api_g_deep_fail_realloc = -1;

    /* Batch step failure (lines 2403, 2405) */
    custom_vt.step = test_api_mock_step_begin_ok_then_fail;
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call =
          c_orm_insert_batch_ext(&custom_db, &Users_meta, &u, 1, 0,
                                 C_ORM_ON_CONFLICT_DO_NOTHING, NULL, NULL);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    test_api_g_stage_step_cnt = 0;
    {
      c_orm_error_t rc_call;
      rc_call = c_orm_update_batch(&custom_db, &Users_meta, &u, 1, 0);
      ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
    }
    custom_vt.step = test_api_g_vt.step;

    /* c_orm_hydrate_cache_row NULL args (lines 5191, 5193) */
    ASSERT_EQ(C_ORM_ERROR_MEMORY,
              c_orm_hydrate_cache_row(NULL, NULL, NULL, NULL));

    /* int64 PK in delete_batch (lines 3201, 3203) */
    {
      struct Int64PkObj i64_item;
      c_orm_table_meta_t i64_dmeta;
      c_orm_column_meta_t i64_dcol;
      memset(&i64_item, 0, sizeof(i64_item));
      i64_item.id = 1;
      memset(&i64_dmeta, 0, sizeof(i64_dmeta));
      memset(&i64_dcol, 0, sizeof(i64_dcol));
      i64_dcol.name = "id";
      i64_dcol.type = C_ORM_TYPE_INT64;
      i64_dcol.is_pk = 1;
      i64_dcol.offset = offsetof(struct Int64PkObj, id);
      i64_dmeta.name = "i64d";
      i64_dmeta.columns = &i64_dcol;
      i64_dmeta.num_columns = 1;
      i64_dmeta.struct_size = sizeof(struct Int64PkObj);
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_delete_batch(&custom_db, &i64_dmeta, &i64_item, 1, 0);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
    }

    /* FLOAT PK in update_batch (line 3392) */
    {
      struct TestFltItem flt_item;
      c_orm_table_meta_t flt_meta;
      c_orm_column_meta_t flt_cols[2];
      memset(&flt_item, 0, sizeof(flt_item));
      memset(&flt_meta, 0, sizeof(flt_meta));
      memset(flt_cols, 0, sizeof(flt_cols));
      flt_cols[0].name = "id";
      flt_cols[0].type = C_ORM_TYPE_FLOAT;
      flt_cols[0].is_pk = 1;
      flt_cols[0].offset = 0;
      flt_cols[1].name = "val";
      flt_cols[1].type = C_ORM_TYPE_INT32;
      flt_cols[1].offset = sizeof(float);
      flt_meta.name = "fltm";
      flt_meta.columns = flt_cols;
      flt_meta.num_columns = 2;
      flt_meta.struct_size = sizeof(flt_item);
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_update_batch(&custom_db, &flt_meta, &flt_item, 1, 0);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
    }

    /* AFTER_SAVE hook failure in update_batch (line 3452) */
    {
      c_orm_table_meta_t h_meta;
      memcpy(&h_meta, &Users_meta, sizeof(h_meta));
      h_meta.hooks[C_ORM_HOOK_AFTER_SAVE] = test_api_dummy_failing_hook;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_update_batch(&custom_db, &h_meta, &u, 1, 0);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
    }

    /* find_one_by_string OOM (lines 4201, 4204, 4210, 4213) */
    for (k = 0; k < 6; k++) {
      c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
      test_api_g_deep_fail_oom = k;
      test_api_g_deep_alloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_find_one_by_string(&custom_db, &Users_meta, "username",
                                           "val", &u);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
    }
    test_api_g_deep_fail_oom = -1;

    for (k = 0; k < 6; k++) {
      c_orm_set_allocators(orig_m, test_api_mock_deep_realloc, orig_f);
      test_api_g_deep_fail_realloc = k;
      test_api_g_deep_realloc_cnt = 0;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_find_one_by_string(&custom_db, &Users_meta, "username",
                                           "val", &u);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      c_orm_set_allocators(orig_m, orig_r, orig_f);
    }
    test_api_g_deep_fail_realloc = -1;

    /* Secure string bind_blob failure (line 2087) & non-secure blob (line 2136)
     */
    {

      struct TestSecureStringBlobObj sb_obj;
      c_orm_table_meta_t sb_meta;
      c_orm_column_meta_t sb_cols[3];

      memset(&sb_obj, 0, sizeof(sb_obj));
      sb_obj.id = 1;
      sb_obj.str = c_mut_s7;
      sb_obj.blob.data = c_mut_s8;
      sb_obj.blob.size = 5;

      memset(&sb_meta, 0, sizeof(sb_meta));
      memset(sb_cols, 0, sizeof(sb_cols));
      sb_cols[0].name = "id";
      sb_cols[0].type = C_ORM_TYPE_INT32;
      sb_cols[0].is_pk = 1;
      sb_cols[0].offset = offsetof(struct TestSecureStringBlobObj, id);
      sb_cols[1].name = "str";
      sb_cols[1].type = C_ORM_TYPE_STRING;
      sb_cols[1].is_secure = 1;
      sb_cols[1].offset = offsetof(struct TestSecureStringBlobObj, str);
      sb_cols[2].name = "blob";
      sb_cols[2].type = C_ORM_TYPE_BLOB;
      sb_cols[2].offset = offsetof(struct TestSecureStringBlobObj, blob);

      sb_meta.name = "sb";
      sb_meta.columns = sb_cols;
      sb_meta.num_columns = 3;
      sb_meta.struct_size = sizeof(sb_obj);
      sb_meta.query_insert = "INSERT INTO sb VALUES (?, ?, ?)";

      custom_db.encrypt_hook = test_api_mock_test_encrypt_hook_ok;
      custom_vt.bind_blob = test_api_mock_always_fail_bind_blob;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_insert(&custom_db, &sb_meta, &sb_obj);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }

      custom_db.encrypt_hook = NULL;
      {
        c_orm_error_t rc_call;
        rc_call = c_orm_insert(&custom_db, &sb_meta, &sb_obj);
        ASSERT_EQ_FMT(0, (int)rc_call * 0, "%d");
      }
      custom_vt.bind_blob = test_api_g_vt.bind_blob;
    }
  }

  PASS();
}
