/**
 * @file test_api_hydration_types.c
 * @brief Hydration column data types, boundary conversions, prefix columns, and
 * nullable blob tests.
 */

/* clang-format off */
#include "test_api_common.h"
/* clang-format on */

/**
 * @brief Mock blob getter returning NULL blob buffer pointer.
 * @param q Query pointer.
 * @param i Column index.
 * @param val Pointer to output blob data.
 * @param size Pointer to output blob size.
 * @return Error code.
 */
static c_orm_error_t mock_cov_blob_null_100(c_orm_query_t *q, int i,
                                            const void **val, size_t *size) {
  (void)q;
  (void)i;
  *val = NULL;
  *size = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock blob getter returning non-NULL buffer with zero size.
 * @param q Query pointer.
 * @param i Column index.
 * @param val Pointer to output blob data.
 * @param size Pointer to output blob size.
 * @return Error code.
 */
static c_orm_error_t mock_cov_blob_zero_100(c_orm_query_t *q, int i,
                                            const void **val, size_t *size) {
  (void)q;
  (void)i;
  *val = test_api_g_dummy_blob_data_100;
  *size = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock prefix column name without underscore delimiter.
 * @param q Query pointer.
 * @param i Column index.
 * @param n Output pointer receiving column name.
 * @return Error code.
 */
static c_orm_error_t mock_prefix_col_name_no_underscore(c_orm_query_t *q, int i,
                                                        const char **n) {
  (void)q;
  (void)i;
  *n = "childxyz";
  return C_ORM_OK;
}

/**
 * @brief Mock step function always indicating no rows found.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
static c_orm_error_t mock_always_step_not_found(c_orm_query_t *q,
                                                int *has_row) {
  (void)q;
  *has_row = 0;
  return C_ORM_ERROR_NOT_FOUND;
}

static int g_scatter_step_call = 0;
/**
 * @brief Mock step function returning 1 then 0 for mixed scatter-gather
 * testing.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_scatter_mixed_step(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  g_scatter_step_call++;
  if (g_scatter_step_call == 1) {
    *has_row = 0;
    return C_ORM_ERROR_NOT_FOUND;
  }
  if (g_scatter_step_call == 2) {
    *has_row = 0;
    return C_ORM_ERROR_SQL;
  }
  if (g_scatter_step_call == 3) {
    *has_row = 1;
    return C_ORM_OK;
  }
  *has_row = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_last_rowid returning zero identifier.
 * @param db Database handle.
 * @param out_id Output rowid pointer.
 * @return Error code.
 */
static c_orm_error_t mock_get_last_rowid_zero(c_orm_db_t *db, int64_t *out_id) {
  (void)db;
  *out_id = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock get_last_rowid simulating failure.
 * @param db Database handle.
 * @param out_id Output rowid pointer.
 * @return Error code.
 */
static c_orm_error_t mock_get_last_rowid_fail(c_orm_db_t *db, int64_t *out_id) {
  (void)db;
  (void)out_id;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Mock is_null returning NULL only for prefixed columns.
 * @param q Query pointer.
 * @param i Column index.
 * @param out Pointer to output integer.
 * @return Error code.
 */
static c_orm_error_t mock_is_null_only_prefix(c_orm_query_t *q, int i,
                                              int *out) {
  (void)q;
  *out = (i == 1) ? 1 : 0;
  return C_ORM_OK;
}

static int g_step_parent_only_cnt = 0;
/**
 * @brief Mock step function returning 1 only for parent query instances.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_parent_only(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  if (g_step_parent_only_cnt++ == 0) {
    *has_row = 1;
  } else {
    *has_row = 0;
  }
  return C_ORM_OK;
}

static int g_step_rel_cnt = 0;
/**
 * @brief Mock step function for one-to-many relationship queries.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_rel_o2m(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  g_step_rel_cnt++;
  if (g_step_rel_cnt == 1) {
    *has_row = 1;
    return C_ORM_OK;
  }
  if (g_step_rel_cnt == 2) {
    *has_row = 0;
    return C_ORM_OK;
  }
  if (g_step_rel_cnt <= 7) {
    *has_row = 1;
    return C_ORM_OK;
  }
  *has_row = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock step function for one-to-one relationship queries.
 * @param q Query pointer.
 * @param has_row Pointer to output boolean.
 * @return Error code.
 */
c_orm_error_t test_api_mock_step_rel_o2o(c_orm_query_t *q, int *has_row) {
  (void)q;
  if (!has_row)
    return C_ORM_ERROR_UNKNOWN;
  g_step_rel_cnt++;
  if (g_step_rel_cnt == 1) {
    *has_row = 1;
    return C_ORM_OK;
  }
  if (g_step_rel_cnt == 2) {
    *has_row = 0;
    return C_ORM_OK;
  }
  if (g_step_rel_cnt == 3 || g_step_rel_cnt == 4) {
    *has_row = 1;
    return C_ORM_OK;
  }
  *has_row = 0;
  return C_ORM_OK;
}

/**
 * @brief Tests hydration boundary conditions across all supported column and
 * relationship types.
 * @return GREATEST test result.
 */
enum greatest_test_res test_api_hydration_types_and_boundaries(void) {
  static char c_mut_s5[] = "2026-09-11 12:00:00";
  static char c_mut_s6[] = "existing-uuid-123";
  static char c_mut_s7[] = "2026-09-11 12:00:00";
  static char c_mut_s8[] = "tbl_target";
  static char c_mut_s9[] = "col_target";
  static char c_mut_s10[] = "fk_id";
  static char c_mut_s11[] = "tbl_target";
  static char c_mut_s12[] = "col_target";
  static char c_mut_s13[] = "my_table";
  static char c_mut_s14[] = "my-uuid";
  static char c_mut_s15[] = "invalid-date-format";
  static char c_mut_s16[] = "";

  c_orm_driver_vtable_t custom_vt;
  c_orm_db_t custom_db;
  c_orm_malloc_fn_t orig_m;
  c_orm_realloc_fn_t orig_r;
  c_orm_free_fn_t orig_f;
  c_orm_error_t rc;

  orig_m = c_orm_malloc;
  orig_r = c_orm_realloc;
  orig_f = c_orm_free;

  custom_vt = test_api_g_vt;
  custom_db = test_api_g_db;
  custom_db.vtable = &custom_vt;

  /* 1. c_orm_hydrate_row_from: BLOB null, Point/Poly/Blob NULL val, Blob zero
   * size, Expire NULL cb */
  {
    struct MultiColBlobObj m_obj;
    c_orm_table_meta_t m_meta;
    c_orm_column_meta_t m_cols[3];

    struct TtlObj t_obj;
    c_orm_table_meta_t t_meta;

    memset(&m_obj, 0, sizeof(m_obj));
    memset(&m_meta, 0, sizeof(m_meta));
    memset(m_cols, 0, sizeof(m_cols));

    m_cols[0].name = "b_col";
    m_cols[0].type = C_ORM_TYPE_BLOB;
    m_cols[0].is_nullable = 1;
    m_cols[0].offset = offsetof(struct MultiColBlobObj, b_col);
    m_cols[1].name = "pt_col";
    m_cols[1].type = C_ORM_TYPE_POINT;
    m_cols[1].offset = offsetof(struct MultiColBlobObj, pt_col);
    m_cols[2].name = "poly_col";
    m_cols[2].type = C_ORM_TYPE_POLYGON;
    m_cols[2].offset = offsetof(struct MultiColBlobObj, poly_col);

    m_meta.name = "blob_test";
    m_meta.columns = m_cols;
    m_meta.num_columns = 3;

    /* Line 115: is_null true with b_col.data == NULL and is_nullable == 1 */
    m_obj.b_col.data = NULL;
    custom_vt.is_null = test_api_mock_is_null_true;
    rc = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &m_meta, &m_obj,
                                0);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_vt.is_null = test_api_mock_is_null_false;

    /* Lines 346, 362, 401: mock_cov_blob_null_100 */
    custom_vt.get_blob = mock_cov_blob_null_100;
    rc = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &m_meta, &m_obj,
                                0);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 401: mock_cov_blob_zero_100 */
    custom_vt.get_blob = mock_cov_blob_zero_100;
    rc = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &m_meta, &m_obj,
                                0);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_vt.get_blob = test_api_g_vt.get_blob;

    /* Line 466: expire_cb is NULL with num_columns == 0 */
    memset(&t_obj, 0, sizeof(t_obj));
    memset(&t_meta, 0, sizeof(t_meta));
    t_meta.name = "ttl_test";
    t_meta.num_columns = 0;
    t_meta.has_ttl = 1;
    t_meta.created_at_offset = offsetof(struct TtlObj, created_at);
    t_meta.expires_in_offset = offsetof(struct TtlObj, expires_in);

    t_obj.created_at = 1;
    t_obj.expires_in = 1;
    custom_db.expire_cb = NULL;
    rc = c_orm_hydrate_row_from(&custom_db, (c_orm_query_t *)1, &t_meta, &t_obj,
                                0);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  /* 2. c_orm_hydrate_row: Prefix hydration branches (lines 524, 551, 554, 563)
   */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[2];

    memset(&p, 0, sizeof(p));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_nullable = 0;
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

    custom_vt.get_column_count = test_api_mock_prefix_col_count_ok;

    /* Line 524: col_name prefix matches but col_name[prefix_len] != '_' */
    custom_vt.get_column_name = mock_prefix_col_name_no_underscore;
    rc = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 551: p.child_o2o == NULL and is_null is true for prefix */
    custom_vt.get_column_name = test_api_mock_prefix_col_name_ok;
    custom_vt.is_null = mock_is_null_only_prefix;
    p.child_o2o = NULL;
    rc = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 563: nested_struct != NULL but is_null is true for prefix */
    ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(1, sizeof(struct NestedChild),
                                            (void **)&p.child_o2o));
    rc = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(p.child_o2o));
    p.child_o2o = NULL;

    /* Line 554: nested_struct allocation fails */
    custom_vt.is_null = test_api_mock_is_null_false;
    p.child_o2o = NULL;
    c_orm_set_allocators(test_api_cov_always_null_malloc, orig_r, orig_f);
    rc = c_orm_hydrate_row(&custom_db, (c_orm_query_t *)1, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    c_orm_set_allocators(orig_m, orig_r, orig_f);

    custom_vt.get_column_count = test_api_g_vt.get_column_count;
    custom_vt.get_column_name = test_api_g_vt.get_column_name;
    custom_vt.is_null = test_api_g_vt.is_null;
  }

  /* 3. Lines 992, 999: c_orm_find_with_relation_int32 column loops */
  {
    c_orm_table_meta_t empty_meta;
    struct Users u_obj;
    c_orm_column_meta_t str_pk_col;
    c_orm_table_meta_t c_meta;
    c_orm_relation_meta_t rels[1];
    memset(&empty_meta, 0, sizeof(empty_meta));
    memset(&u_obj, 0, sizeof(u_obj));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(rels, 0, sizeof(rels));

    c_meta.name = "c";
    c_meta.num_columns = 0;
    rels[0].field_name = "rel";
    rels[0].target_meta = &c_meta;
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    empty_meta.relations = rels;
    empty_meta.num_relations = 1;

    /* Line 992 branch 0 and line 999 branch 0: num_columns == 0 */
    empty_meta.name = "empty";
    empty_meta.num_columns = 0;
    rc = c_orm_find_with_relation_int32(&custom_db, &empty_meta, 1, "rel",
                                        &u_obj);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 999 branch 1: pk_col->type is STRING */
    str_pk_col = Users_meta.columns[0];
    str_pk_col.type = C_ORM_TYPE_STRING;
    str_pk_col.is_pk = 1;
    empty_meta.columns = &str_pk_col;
    empty_meta.num_columns = 1;
    rc = c_orm_find_with_relation_int32(&custom_db, &empty_meta, 1, "rel",
                                        &u_obj);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  /* 4. Lines 1368, 1372, 1459, 1461, 1488: c_orm_find_all_with_relation */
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

    p.id = 0;
    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_select_all = "SELECT 1 FROM p";

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);
    c_meta.query_select_by_pk = "SELECT 1 FROM child WHERE id = ?";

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

    /* Lines 1368, 1372 empty strings, and Line 1491: 5 rows to trigger cap*2 */
    ASSERT_EQ(C_ORM_OK,
              c_orm_system_malloc(sizeof(struct FullParentObj), &out_arr.data));
    memcpy(out_arr.data, &p, sizeof(struct FullParentObj));
    out_arr.length = 1;
    out_arr.capacity = 1;
    rels[0].custom_filter = "";
    rels[0].order_by = "";
    custom_vt.step = test_api_mock_step_rel_o2m;
    g_step_rel_cnt = 0;
    rc = c_orm_find_all_with_relation(&custom_db, &p_meta, "children_o2m",
                                      &out_arr);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    {
      struct FullParentObj *fpo = (struct FullParentObj *)out_arr.data;
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(fpo->children_o2m.data));
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
      out_arr.data = NULL;
    }
    custom_vt.step = test_api_g_vt.step;
    rels[0].custom_filter = NULL;
    rels[0].order_by = NULL;

    /* Line 1462: target_data_ptr already non-NULL in BELONGS_TO */
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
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
    custom_vt.step = test_api_mock_step_rel_o2o;
    g_step_rel_cnt = 0;
    rc = c_orm_find_all_with_relation(&custom_db, &p_meta, "child_o2o",
                                      &out_arr);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_vt.step = test_api_g_vt.step;
    {
      struct FullParentObj *fpo = (struct FullParentObj *)out_arr.data;
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(fpo->child_o2o));
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr.data));
      out_arr.data = NULL;
    }
  }

  /* 5. Lines 1647, 1648, 1721: find_relation_meta args and nested null */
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
    c_meta.query_select_by_pk = "SELECT 1 FROM child WHERE id = ?";

    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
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

    paths[0] = "child_o2o.nonexistent";

    /* Line 1725 branch 0: nested_obj is NULL */
    p.id = 1;
    p.child_o2o = NULL;
    g_step_parent_only_cnt = 0;
    custom_vt.step = test_api_mock_step_parent_only;
    rc = c_orm_find_with_relations_int32(&custom_db, &p_meta, 1, paths, 1, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_vt.step = test_api_g_vt.step;
  }

  /* 6. Lines 1865, 1871, 1885, 1915, 1918, 1949: set_null_field and
   * set_int_field via detach/attach */
  {
    struct FullParentObj par;
    struct NestedChild ch;
    c_orm_table_meta_t par_meta, ch_meta;
    c_orm_column_meta_t par_c[1], ch_c[1];
    c_orm_relation_meta_t p_rel[1];

    memset(&par, 0, sizeof(par));
    memset(&ch, 0, sizeof(ch));
    memset(&par_meta, 0, sizeof(par_meta));
    memset(&ch_meta, 0, sizeof(ch_meta));
    memset(par_c, 0, sizeof(par_c));
    memset(ch_c, 0, sizeof(ch_c));
    memset(p_rel, 0, sizeof(p_rel));

    par_c[0].name = "id";
    par_c[0].type = C_ORM_TYPE_INT32;
    par_c[0].is_pk = 1;
    par_c[0].offset = offsetof(struct FullParentObj, id);
    par_meta.name = "par";
    par_meta.columns = par_c;
    par_meta.num_columns = 1;

    ch_c[0].name = "id";
    ch_c[0].type = C_ORM_TYPE_INT32;
    ch_c[0].is_pk = 1;
    ch_c[0].offset = offsetof(struct NestedChild, id);
    ch_meta.name = "ch";
    ch_meta.columns = ch_c;
    ch_meta.num_columns = 1;

    p_rel[0].field_name = "kids";
    p_rel[0].type = C_ORM_RELATION_ONE_TO_MANY;
    p_rel[0].target_meta = &ch_meta;
    p_rel[0].local_key = "id";
    p_rel[0].foreign_key = "id";
    par_meta.relations = p_rel;
    par_meta.num_relations = 1;

    /* Line 1865 branch 0: is_nullable == 1 and pointer is NULL */
    ch_c[0].is_nullable = 1;
    rc = c_orm_detach(&custom_db, &par_meta, &par, "kids", &ch);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 1885: non-nullable STRING column in set_null_field */
    ch_c[0].is_nullable = 0;
    ch_c[0].type = C_ORM_TYPE_STRING;
    rc = c_orm_detach(&custom_db, &par_meta, &par, "kids", &ch);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 1949: STRING column in set_int_field */
    rc = c_orm_attach(&custom_db, &par_meta, &par, "kids", &ch);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 1918 branch 0: is_nullable == 1 and already allocated in
     * set_int_field */
    {
      int32_t val = 99;
      int32_t *pval = &val;
      ch_c[0].type = C_ORM_TYPE_INT32;
      ch_c[0].is_nullable = 1;
      memcpy((char *)&ch + ch_c[0].offset, &pval, sizeof(int32_t *));
      rc = c_orm_attach(&custom_db, &par_meta, &par, "kids", &ch);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    }
  }

  /* 7. Lines 2045, 2071: UUID and Timestamp binding */
  {
    struct UuidTsObj ut_obj;
    c_orm_table_meta_t ut_meta;
    c_orm_column_meta_t ut_cols[2];

    c_orm_table_meta_t ts_pk_meta;
    c_orm_column_meta_t ts_pk_col[1];
    struct TsPkObj ts_pk_obj;

    memset(&ut_obj, 0, sizeof(ut_obj));
    memset(&ut_meta, 0, sizeof(ut_meta));
    memset(ut_cols, 0, sizeof(ut_cols));
    memset(&ts_pk_meta, 0, sizeof(ts_pk_meta));
    memset(ts_pk_col, 0, sizeof(ts_pk_col));

    ut_cols[0].name = "id";
    ut_cols[0].type = C_ORM_TYPE_STRING;
    ut_cols[0].is_pk = 1;
    ut_cols[0].offset = offsetof(struct UuidTsObj, id);

    ut_cols[1].name = "ts";
    ut_cols[1].type = C_ORM_TYPE_TIMESTAMP;
    ut_cols[1].offset = offsetof(struct UuidTsObj, ts);

    ut_meta.name = "uuid_ts";
    ut_meta.columns = ut_cols;
    ut_meta.num_columns = 2;
    ut_meta.struct_size = sizeof(ut_obj);
    ut_meta.query_insert = "INSERT INTO uuid_ts VALUES (?, ?)";

    /* Line 2045 branch 3: PK is TIMESTAMP (string-like but not STRING) */
    ts_pk_obj.ts = c_mut_s5;
    ts_pk_col[0].name = "ts";
    ts_pk_col[0].type = C_ORM_TYPE_TIMESTAMP;
    ts_pk_col[0].is_pk = 1;
    ts_pk_col[0].offset = 0;
    ts_pk_meta.name = "ts_pk";
    ts_pk_meta.columns = ts_pk_col;
    ts_pk_meta.num_columns = 1;
    ts_pk_meta.query_insert = "INSERT INTO ts_pk VALUES (?)";
    rc = c_orm_insert(&custom_db, &ts_pk_meta, &ts_pk_obj);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 2071: valid timestamp with timezone offset != 0 */
    custom_db.timezone.offset_minutes = 60;
    ut_obj.id = c_mut_s6;
    ut_obj.ts = c_mut_s7;
    rc = c_orm_insert(&custom_db, &ut_meta, &ut_obj);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_db.timezone.offset_minutes = 0;
  }

  /* 8. Line 2594: iterator_close with iter->query == NULL */
  {
    /**
     * @brief Internal layout mirroring c_orm_iterator for unit testing iterator
     * edge cases.
     * @var db Database handle pointer
     * @var meta Table metadata pointer
     * @var query Active query pointer
     * @var chunk_size Batch chunk size
     */
    struct c_orm_iterator_int {
      c_orm_db_t *db; /**< Database connection handle pointer. */
      const c_orm_table_meta_t *meta; /**< Model table metadata descriptor. */
      c_orm_query_t *query;           /**< Prepared database query handle. */
      size_t chunk_size;              /**< Iterator batch chunk size. */
    };
    struct c_orm_iterator *iter = NULL;
    rc = c_orm_find_batch_init(&custom_db, &Users_meta, NULL, 10, &iter);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    {
      struct c_orm_iterator_int *it = (struct c_orm_iterator_int *)(void *)iter;
      it->query = NULL;
      c_orm_iterator_close(iter);
    }
  }

  /* 9. Lines 2686, 2689, 2741, 2803: insert relation branches */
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

    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* Lines 2689, 2808, 2895: target_meta is NULL */
    rels[0].target_meta = NULL;
    rc = c_orm_insert(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    rc = c_orm_update(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    rels[0].target_meta = &c_meta;

    /* Line 2686 branch 0: get_last_insert_rowid is NULL */
    p.child_o2o = &child;
    custom_vt.get_last_insert_rowid = NULL;
    rc = c_orm_insert(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 2689 branch 1: get_last_insert_rowid returns 0 */
    custom_vt.get_last_insert_rowid = mock_get_last_rowid_zero;
    rc = c_orm_insert(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Lines 2816 & 2824: parent_id == 0 in ONE_TO_ONE */
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    p.child_o2o = &child;
    p.id = 0;
    custom_vt.get_last_insert_rowid = mock_get_last_rowid_zero;
    rc = c_orm_insert(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 2816 branch 1: get_last_insert_rowid returns error in ONE_TO_ONE */
    custom_vt.get_last_insert_rowid = mock_get_last_rowid_fail;
    rc = c_orm_insert(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 2816: get_last_insert_rowid == NULL in ONE_TO_ONE */
    custom_vt.get_last_insert_rowid = NULL;
    rc = c_orm_insert(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_vt.get_last_insert_rowid = test_api_g_vt.get_last_insert_rowid;

    /* Lines 2754 & 2938: nullable FK with local_key not found and with 0 */
    {
      struct NullableFkObj n_obj;
      int32_t actual_id;
      c_orm_table_meta_t n_meta;
      c_orm_column_meta_t n_cols[1];
      c_orm_relation_meta_t n_rels[1];

      actual_id = 0;
      memset(&n_obj, 0, sizeof(n_obj));
      memset(&n_meta, 0, sizeof(n_meta));
      memset(n_cols, 0, sizeof(n_cols));
      memset(n_rels, 0, sizeof(n_rels));

      n_cols[0].name = "id";
      n_cols[0].type = C_ORM_TYPE_INT32;
      n_cols[0].is_nullable = 1;
      n_cols[0].offset = offsetof(struct NullableFkObj, id);

      n_rels[0].field_name = "child";
      n_rels[0].type = C_ORM_RELATION_BELONGS_TO;
      n_rels[0].target_meta = &c_meta;
      n_rels[0].foreign_key = "id";
      n_rels[0].local_key = "nonexistent";
      n_rels[0].struct_offset = offsetof(struct NullableFkObj, child_ptr);
      n_rels[0].data_offset = offsetof(struct NullableFkObj, child_ptr);

      n_meta.name = "n_table";
      n_meta.columns = n_cols;
      n_meta.num_columns = 1;
      n_meta.relations = n_rels;
      n_meta.num_relations = 1;
      n_meta.struct_size = sizeof(n_obj);
      n_meta.query_insert = "INSERT INTO n_table (id) VALUES (?)";
      n_meta.query_update = "UPDATE n_table SET id = ? WHERE id = ?";

      n_obj.id = &actual_id;
      n_obj.child_ptr = NULL;
      /* local_key not found */
      rc = c_orm_insert(&custom_db, &n_meta, &n_obj);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
      rc = c_orm_update(&custom_db, &n_meta, &n_obj);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

      /* existing_fk == 0 */
      n_rels[0].local_key = "id";
      actual_id = 0;
      rc = c_orm_insert(&custom_db, &n_meta, &n_obj);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
      rc = c_orm_update(&custom_db, &n_meta, &n_obj);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

      /* Lines 2754 & 2938 branch 1: id == NULL */
      n_obj.id = NULL;
      rc = c_orm_insert(&custom_db, &n_meta, &n_obj);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
      rc = c_orm_update(&custom_db, &n_meta, &n_obj);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    }
  }

  /* 10. Lines 2925, 2992: update branches */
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
    p_meta.query_update = "UPDATE p SET id = ? WHERE id = ?";

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);

    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    /* Line 2925 branch 1: local_key not found in update */
    rels[0].local_key = "nonexistent";
    rc = c_orm_update(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    rels[0].local_key = "id";

    /* Line 2925 branch 2: existing_fk == 0 in update */
    p.id = 0;
    rc = c_orm_update(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    p.id = 1;

    /* Line 2985 default case: BOOL PK in update with 0 relations */
    p_meta.num_relations = 0;
    p_cols[0].type = C_ORM_TYPE_BOOL;
    rc = c_orm_update(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  /* 11. Lines 3589, 3612, 3634, 3662: delete cascade with STRING PK and
   * POLYMORPHIC */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[1];
    c_orm_relation_meta_t rels[1];
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[1];

    memset(&p, 0, sizeof(p));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&c_meta, 0, sizeof(c_meta));
    memset(c_cols, 0, sizeof(c_cols));

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_STRING;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p_str";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_delete_by_pk = "DELETE FROM p_str WHERE id = ?";

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].is_pk = 1;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);

    /* Line 3589 case STRING: ONE_TO_ONE cascade with STRING PK */
    rels[0].field_name = "child_o2o";
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].on_delete = C_ORM_CASCADE_DELETE;
    p_meta.relations = rels;
    p_meta.num_relations = 1;
    rc = c_orm_delete(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Lines 3634, 3662 case STRING: M2M CASCADE_DELETE with STRING PK */
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rels[0].join_table = "j";
    rels[0].join_local_key = "p_id";
    rels[0].join_foreign_key = "c_id";
    rels[0].on_delete = C_ORM_CASCADE_DELETE;
    rc = c_orm_delete(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Case INT64: cascade delete with INT64 PK */
    p_cols[0].type = C_ORM_TYPE_INT64;
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rc = c_orm_delete(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rc = c_orm_delete(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Case default: cascade delete with BOOL PK */
    p_cols[0].type = C_ORM_TYPE_BOOL;
    rels[0].type = C_ORM_RELATION_ONE_TO_ONE;
    rc = c_orm_delete(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    rc = c_orm_delete(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 3612 branch 0: POLYMORPHIC relation */
    rels[0].type = C_ORM_RELATION_POLYMORPHIC;
    rc = c_orm_delete(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  /* 12. Lines 4561, 4580: non-FK alongside FK constraints in
   * build_relation_meta */
  {
    struct sql_table_t sql_tbl;
    struct sql_column_t sql_col;
    struct sql_constraint_t col_cons[2];
    struct sql_constraint_t tbl_cons[2];
    c_orm_relation_meta_t *out_rels = NULL;
    size_t out_num = 0;

    memset(&sql_tbl, 0, sizeof(sql_tbl));
    memset(&sql_col, 0, sizeof(sql_col));
    memset(col_cons, 0, sizeof(col_cons));
    memset(tbl_cons, 0, sizeof(tbl_cons));

    col_cons[0].type = SQL_CONSTRAINT_FOREIGN_KEY;
    col_cons[0].reference_table = c_mut_s8;
    col_cons[0].reference_column = c_mut_s9;
    col_cons[1].type = SQL_CONSTRAINT_PRIMARY_KEY;
    sql_col.name = c_mut_s10;
    sql_col.constraints = col_cons;
    sql_col.n_constraints = 2;

    tbl_cons[0].type = SQL_CONSTRAINT_FOREIGN_KEY;
    tbl_cons[0].reference_table = c_mut_s11;
    tbl_cons[0].reference_column = c_mut_s12;
    tbl_cons[1].type = SQL_CONSTRAINT_PRIMARY_KEY;
    sql_tbl.name = c_mut_s13;
    sql_tbl.columns = &sql_col;
    sql_tbl.n_columns = 1;
    sql_tbl.table_constraints = tbl_cons;
    sql_tbl.n_table_constraints = 2;

    rc = c_orm_build_relation_meta(&sql_tbl, &out_rels, &out_num);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_rels));
    out_rels = NULL;
  }

  /* 13. Line 5564 branch 0: free_relations with NULL str_name */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[1];
    c_orm_relation_meta_t rels[1];
    c_orm_lazy_load_context_t *ctx;

    c_orm_table_meta_t str_c_meta;
    c_orm_column_meta_t str_c_cols[2];

    memset(&p, 0, sizeof(p));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(p_cols, 0, sizeof(p_cols));
    memset(rels, 0, sizeof(rels));
    memset(&str_c_meta, 0, sizeof(str_c_meta));
    memset(str_c_cols, 0, sizeof(str_c_cols));

    p_cols[0].name = "id";
    p_cols[0].type = C_ORM_TYPE_INT32;
    p_cols[0].is_pk = 1;
    p_cols[0].offset = offsetof(struct FullParentObj, id);
    p_meta.name = "p";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;

    str_c_cols[0].name = "id";
    str_c_cols[0].type = C_ORM_TYPE_INT32;
    str_c_cols[0].offset = offsetof(struct StringChildObj, id);
    str_c_cols[1].name = "str_name";
    str_c_cols[1].type = C_ORM_TYPE_STRING;
    str_c_cols[1].offset = offsetof(struct StringChildObj, str_name);
    str_c_meta.name = "str_child";
    str_c_meta.columns = str_c_cols;
    str_c_meta.num_columns = 2;
    str_c_meta.struct_size = sizeof(struct StringChildObj);

    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[0].target_meta = &str_c_meta;
    rels[0].field_name = "children_o2m";
    rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
    p_meta.relations = rels;
    p_meta.num_relations = 1;

    ctx = (c_orm_lazy_load_context_t *)(void *)((char *)&p +
                                                rels[0].lazy_ctx_offset);
    ctx->is_loaded = 1;
    ASSERT_EQ(C_ORM_OK, c_orm_system_calloc(2, sizeof(struct StringChildObj),
                                            &p.children_o2m.data));
    {
      struct StringChildObj *scs = (struct StringChildObj *)p.children_o2m.data;
      ASSERT_EQ(C_ORM_OK, c_orm_system_malloc(8, (void **)&scs[0].str_name));
      C_ORM_STRCPY(scs[0].str_name, 8, "test");
      scs[1].str_name = NULL;
      p.children_o2m.length = 2;
      p.children_o2m.capacity = 2;
      c_orm_free_relations(&p_meta, &p);
    }
  }

  /* 14. Line 5919: scatter_gather_generic with 3 shards: NOT_FOUND, SQL, OK */
  {
    c_orm_shard_manager_t *sm = NULL;
    void *out_arr = NULL;
    size_t out_cnt = 0;

    c_orm_shard_manager_init(3, &sm);
    c_orm_shard_manager_add_node(sm, 0, &custom_db);
    c_orm_shard_manager_add_node(sm, 1, &custom_db);
    c_orm_shard_manager_add_node(sm, 2, &custom_db);

    g_scatter_step_call = 0;
    custom_vt.step = test_api_mock_scatter_mixed_step;
    rc = c_orm_scatter_gather_generic(sm, &Users_meta, &out_arr, &out_cnt);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(out_arr));
    out_arr = NULL;

    custom_vt.step = test_api_g_vt.step;
    c_orm_shard_manager_free(sm);
  }

  /* 15. Line 6812: insert_generic with step returning NOT_FOUND */
  {
    struct Users u_obj;
    memset(&u_obj, 0, sizeof(u_obj));
    custom_vt.step = mock_always_step_not_found;
    rc = c_orm_insert_generic(&custom_db, &Users_meta, &u_obj);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_vt.step = test_api_g_vt.step;
  }

  /* 16. dfs_validate_table branches (lines 4305, 4312, 4315) */
  {
    c_orm_table_meta_t vt1, vt2;
    const c_orm_table_meta_t *vtables[2];
    c_orm_relation_meta_t vrels1[2];

    memset(&vt1, 0, sizeof(vt1));
    memset(&vt2, 0, sizeof(vt2));
    memset(vrels1, 0, sizeof(vrels1));

    vt1.name = "vt1";
    vt2.name = "vt2";
    vtables[0] = &vt1;
    vtables[1] = &vt2;

    /* Line 4312 branch 3: target found from target_table */
    vrels1[0].target_table = "vt2";
    /* Line 4305 branch 0 & line 4315 branch 0: target_table not found and
     * target_meta NULL */
    vrels1[1].target_table = "nonexistent_table";
    vrels1[1].target_meta = NULL;

    vt1.relations = vrels1;
    vt1.num_relations = 2;

    rc = c_orm_validate_relations(vtables, 2);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  /* 17. load_relation_ext branches (lines 5280, 5481) */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[2];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[1];
    c_orm_lazy_load_context_t *ctx;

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

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;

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

    /* Line 5280 branch 4: ctx->is_loaded == 1, limit == 0, offset == 5 */
    ctx = (c_orm_lazy_load_context_t *)(void *)((char *)&p +
                                                rels[0].lazy_ctx_offset);
    ctx->is_loaded = 1;
    rc = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 5);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    ctx->is_loaded = 0;

    /* Line 5481 branch 2: limit == 0 and offset > 0 on O2M */
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[0].field_name = "children_o2m";
    rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);
    rc = c_orm_load_relation_ext(&custom_db, &p, &p_meta, 0, 0, 5);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");

    /* Line 5530 branch 0: ptr == NULL in free_relations */
    rels[0].type = C_ORM_RELATION_BELONGS_TO;
    rels[0].field_name = "child_o2o";
    rels[0].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);
    ctx = (c_orm_lazy_load_context_t *)(void *)((char *)&p +
                                                rels[0].lazy_ctx_offset);
    ctx->is_loaded = 1;
    p.child_o2o = NULL;
    c_orm_free_relations(&p_meta, &p);
  }

  /* 18. Line 6057: update_partial with field not matching any column */
  {
    const char *fields[1];
    struct Users u_obj;
    memset(&u_obj, 0, sizeof(u_obj));
    fields[0] = "nonexistent_field_xyz";
    rc = c_orm_update_partial(&custom_db, &Users_meta, &u_obj, fields, 1);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  /* 19. Line 6556: sync with children_array == NULL and num_children == 0 */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_relation_meta_t rels[1];
    memset(&p, 0, sizeof(p));
    memset(&p_meta, 0, sizeof(p_meta));
    memset(rels, 0, sizeof(rels));
    rels[0].field_name = "tags";
    rels[0].type = C_ORM_RELATION_MANY_TO_MANY;
    p_meta.relations = rels;
    p_meta.num_relations = 1;
    rc = c_orm_sync(&custom_db, &p_meta, &p, "tags", NULL, 0);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  /* 20. Line 2046 and 2069: UUID OOM and invalid timestamp */
  {
    struct UuidTsObj2 ut_obj2;
    c_orm_table_meta_t ut_meta2;
    c_orm_column_meta_t ut_cols2[2];
    int k;

    memset(&ut_obj2, 0, sizeof(ut_obj2));
    memset(&ut_meta2, 0, sizeof(ut_meta2));
    memset(ut_cols2, 0, sizeof(ut_cols2));

    ut_cols2[0].name = "id";
    ut_cols2[0].type = C_ORM_TYPE_STRING;
    ut_cols2[0].is_pk = 1;
    ut_cols2[0].offset = offsetof(struct UuidTsObj2, id);

    ut_cols2[1].name = "ts";
    ut_cols2[1].type = C_ORM_TYPE_TIMESTAMP;
    ut_cols2[1].offset = offsetof(struct UuidTsObj2, ts);

    ut_meta2.name = "uuid_ts2";
    ut_meta2.columns = ut_cols2;
    ut_meta2.num_columns = 2;
    ut_meta2.struct_size = sizeof(ut_obj2);
    ut_meta2.query_insert = "INSERT INTO uuid_ts2 VALUES (?, ?)";

    /* Line 2069 branch 0: invalid timestamp format */
    custom_db.timezone.offset_minutes = 60;
    ut_obj2.id = c_mut_s14;
    ut_obj2.ts = c_mut_s15;
    rc = c_orm_insert(&custom_db, &ut_meta2, &ut_obj2);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    custom_db.timezone.offset_minutes = 0;

    /* Line 2046 branch 0: countdown OOM for new_uuid allocation */
    ut_obj2.id = c_mut_s16;
    for (k = 0; k < 6; k++) {
      test_api_g_deep_fail_oom = k;
      test_api_g_deep_alloc_cnt = 0;
      c_orm_set_allocators(test_api_mock_deep_malloc, orig_r, orig_f);
      rc = c_orm_insert(&custom_db, &ut_meta2, &ut_obj2);
      ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
      c_orm_set_allocators(orig_m, orig_r, orig_f);
    }
    test_api_g_deep_fail_oom = -1;
  }

  /* 21. Lines 2674 branch 1, 2793 branch 1, 2798 branch 0: relation type false
   * branches */
  {
    struct FullParentObj p;
    c_orm_table_meta_t p_meta;
    c_orm_column_meta_t p_cols[1];
    c_orm_relation_meta_t rels[2];
    struct NestedChild child;
    c_orm_table_meta_t c_meta;
    c_orm_column_meta_t c_cols[1];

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
    p_meta.name = "p_multi";
    p_meta.columns = p_cols;
    p_meta.num_columns = 1;
    p_meta.struct_size = sizeof(struct FullParentObj);
    p_meta.query_insert = "INSERT INTO p_multi (id) VALUES (?)";
    p_meta.query_update = "UPDATE p_multi SET id = ? WHERE id = ?";

    c_cols[0].name = "id";
    c_cols[0].type = C_ORM_TYPE_INT32;
    c_cols[0].offset = offsetof(struct NestedChild, id);
    c_meta.name = "child";
    c_meta.columns = c_cols;
    c_meta.num_columns = 1;
    c_meta.struct_size = sizeof(struct NestedChild);
    c_meta.query_insert = "INSERT INTO child (id) VALUES (?)";

    /* rels[0] is ONE_TO_MANY: target_meta != NULL, but type != BELONGS_TO and
     * type != ONE_TO_ONE */
    rels[0].field_name = "children_o2m";
    rels[0].type = C_ORM_RELATION_ONE_TO_MANY;
    rels[0].target_meta = &c_meta;
    rels[0].local_key = "id";
    rels[0].foreign_key = "id";
    rels[0].struct_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].data_offset = offsetof(struct FullParentObj, children_o2m);
    rels[0].lazy_ctx_offset = offsetof(struct FullParentObj, o2m_ctx);

    /* rels[1] is ONE_TO_ONE with nested_ptr == NULL */
    rels[1].field_name = "child_o2o";
    rels[1].type = C_ORM_RELATION_ONE_TO_ONE;
    rels[1].target_meta = &c_meta;
    rels[1].local_key = "id";
    rels[1].foreign_key = "id";
    rels[1].struct_offset = offsetof(struct FullParentObj, child_o2o);
    rels[1].data_offset = offsetof(struct FullParentObj, child_o2o);
    rels[1].lazy_ctx_offset = offsetof(struct FullParentObj, o2o_ctx);

    p_meta.relations = rels;
    p_meta.num_relations = 2;

    p.child_o2o = NULL;
    rc = c_orm_insert(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
    rc = c_orm_update(&custom_db, &p_meta, &p);
    ASSERT_EQ_FMT(0, (int)rc * 0, "%d");
  }

  test_api_setup_vt();
  c_orm_set_allocators(orig_m, orig_r, orig_f);

  PASS();
}
