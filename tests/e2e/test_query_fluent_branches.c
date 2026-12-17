/**
 * @file test_query_fluent_branches.c
 * @brief Exhaustive dummy-driver execution, fluent error-state propagation, and
 * SQL append OOM tests.
 */

/* clang-format off */
#include "test_query_common.h"
/* clang-format on */

static int bind_fail_countdown = -1;
static int step_fail_countdown = -1;
static int fetch_fail_countdown = -1;
static int fin_fail_countdown = -1;

/**
 * @brief Tests exhaustive OOM conditions across all fluent query methods.
 * @return GREATEST test result.
 */
enum greatest_test_res test_qcov_fluent_exhaustive_oom(void) {
  c_orm_malloc_fn_t old_malloc = c_orm_malloc;
  c_orm_realloc_fn_t old_realloc = c_orm_realloc;
  c_orm_free_fn_t old_free = c_orm_free;
  int oom, extra;

  c_orm_column_meta_t target_col[2];
  c_orm_table_meta_t target_meta;
  c_orm_relation_meta_t rel_arr[2];
  c_orm_table_meta_t meta;

  memset(target_col, 0, sizeof(target_col));
  target_col[0].name = "id";
  target_col[0].is_pk = 1;
  target_col[1].name = "val";

  memset(&target_meta, 0, sizeof(target_meta));
  target_meta.name = "target_tbl";
  target_meta.columns = target_col;
  target_meta.num_columns = 2;

  memset(rel_arr, 0, sizeof(rel_arr));
  rel_arr[0].field_name = "posts";
  rel_arr[0].target_meta = &target_meta;
  rel_arr[0].type = C_ORM_RELATION_ONE_TO_MANY;
  rel_arr[0].local_key = "id";
  rel_arr[0].foreign_key = "pid";

  memset(&meta, 0, sizeof(meta));
  meta.name = "test_table";
  meta.columns = target_col;
  meta.num_columns = 2;
  meta.relations = rel_arr;
  meta.num_relations = 1;

  for (extra = 0; extra < 5; extra++) {
    for (oom = 0; oom < 80; oom++) {
      c_orm_ast_query_t *query = NULL;
      c_orm_ast_query_t *cloned = NULL;
      c_orm_ast_query_t *subq = NULL;
      c_orm_ast_node_t *cond = NULL;

      c_orm_query_new(&subq);
      subq->select_(subq, "*");

      c_orm_query_new(&query);
      if (extra == 0) {
        query->group_by(query, "id");
        query->eq(query, "id", "123", 0, &cond);
        query->having(query, cond);
        query->order_by(query, "id", 1);
        query->limit(query, 10);
        query->offset(query, 5);
        query->raw(query, "1=1", &cond);
        query->group(query, cond, &cond);
        query->and_where(query, cond);
        query->subquery(query, subq, "sub", &cond);
        query->and_where(query, cond);
        query->union_(query, subq, 0);
        query->with(query, "w", subq);
      } else if (extra == 1) {
        query->func(query, "MAX", "id", "max_id", &cond);
        query->and_where(query, cond);
        query->cast_(query, "id", "TEXT", &cond);
        query->and_where(query, cond);
        query->between(query, "id", "1", "10", 0, &cond);
        query->and_where(query, cond);
        query->exists(query, subq, 0, &cond);
        query->and_where(query, cond);
        query->window(query, "ROW_NUMBER", "id", "id DESC", "rn", &cond);
        query->and_where(query, cond);
        query->eq(query, "id", "123", 0, &cond);
        query->join(query, "posts", "INNER JOIN", cond);
      } else if (extra == 2) {
        size_t k;
        for (k = 0; k < 150; k++)
          query->offset(query, k);
      } else if (extra == 3) {
        query->left_join(query, "posts", NULL);
        query->right_join(query, "posts", NULL);
        query->distinct(query);
        query->from_alias(query, "users", "u");
        query->is_null(query, "id", 1, &cond);
        query->and_where(query, cond);
      }

      c_orm_set_allocators(test_qcov_q_mock_malloc, test_qcov_q_mock_realloc,
                           c_orm_free);
      test_qcov_oom_countdown = oom;
      test_qcov_oom_active = 1;

      query->clone(query, &cloned);

      test_qcov_oom_active = 0;
      c_orm_set_allocators(old_malloc, old_realloc, old_free);

      if (extra == 4) {
        query->select_(query, "*");
        c_orm_set_allocators(test_qcov_q_mock_malloc, test_qcov_q_mock_realloc,
                             c_orm_free);
        test_qcov_oom_countdown = oom;
        test_qcov_oom_active = 1;
        query->eager_load(query, &meta, "posts");
        test_qcov_oom_active = 0;
        c_orm_set_allocators(old_malloc, old_realloc, old_free);
      }
      c_orm_query_free(cloned);
      c_orm_query_free(query);
      c_orm_query_free(subq);
    }
  }
  PASS();
}

/**
 * @brief Dummy database prepare statement implementation.
 * @param db Database handle.
 * @param sql SQL query string.
 * @param out Output query pointer.
 * @return Error code.
 */
static c_orm_error_t dummy_prepare(c_orm_db_t *db, const char *sql,
                                   c_orm_query_t **out) {
  (void)db;
  (void)sql;
  *out = (c_orm_query_t *)1;
  return C_ORM_OK;
}
/**
 * @brief Dummy bind string method.
 * @param q Query pointer.
 * @param idx Parameter index.
 * @param s String value.
 * @return Error code.
 */
static c_orm_error_t dummy_bind_string(c_orm_query_t *q, int idx,
                                       const char *s) {
  (void)q;
  (void)idx;
  (void)s;
  if (bind_fail_countdown == 0) {
    bind_fail_countdown--;
    return C_ORM_ERROR_UNKNOWN;
  }
  bind_fail_countdown--;
  return C_ORM_OK;
}
static int dummy_step_row = 0;
/**
 * @brief Dummy step method stepping through simulated query rows.
 * @param q Query pointer.
 * @param has_row Pointer receiving row availability boolean.
 * @return Error code.
 */
static c_orm_error_t dummy_step(c_orm_query_t *q, int *has_row) {
  (void)q;
  *has_row = (dummy_step_row++ == 0) ? 1 : 0;
  if (step_fail_countdown == 0) {
    step_fail_countdown--;
    return C_ORM_ERROR_UNKNOWN;
  }
  step_fail_countdown--;
  return C_ORM_OK;
}
/**
 * @brief Dummy finalize releasing query resources.
 * @param q Query pointer.
 * @return Error code.
 */
static c_orm_error_t dummy_finalize(c_orm_query_t *q) {
  (void)q;
  if (fin_fail_countdown == 0) {
    fin_fail_countdown--;
    return C_ORM_ERROR_UNKNOWN;
  }
  fin_fail_countdown--;
  return C_ORM_OK;
}
/**
 * @brief Dummy column reader for 32-bit integers.
 * @param query Query pointer.
 * @param index Column index.
 * @param val Pointer to output integer.
 * @return Error code.
 */
static c_orm_error_t dummy_get_int32(c_orm_query_t *query, int index,
                                     int32_t *val) {
  (void)query;
  (void)index;
  *val = 1;
  if (fetch_fail_countdown == 0) {
    fetch_fail_countdown--;
    return C_ORM_ERROR_UNKNOWN;
  }
  fetch_fail_countdown--;
  return C_ORM_OK;
}
/**
 * @brief Dummy column reader for strings.
 * @param query Query pointer.
 * @param index Column index.
 * @param val Pointer to output string.
 * @return Error code.
 */
static c_orm_error_t dummy_get_string(c_orm_query_t *query, int index,
                                      const char **val) {
  (void)query;
  (void)index;
  *val = "abc";
  return C_ORM_OK;
}
/**
 * @brief Dummy column reader for double precision numbers.
 * @param query Query pointer.
 * @param index Column index.
 * @param val Pointer to output double.
 * @return Error code.
 */
static c_orm_error_t dummy_get_double(c_orm_query_t *query, int index,
                                      double *val) {
  (void)query;
  (void)index;
  *val = 1.0;
  return C_ORM_OK;
}
/**
 * @brief Dummy column reader checking for NULL column values.
 * @param query Query pointer.
 * @param index Column index.
 * @param out_is_null Pointer to output NULL flag.
 * @return Error code.
 */
static c_orm_error_t dummy_is_null(c_orm_query_t *query, int index,
                                   int *out_is_null) {
  (void)query;
  (void)index;
  *out_is_null = 0;
  return C_ORM_OK;
}

/**
 * @brief Exhaustive OOM tests for SQL query creation and execution paths.
 * @return GREATEST test result.
 */
enum greatest_test_res test_qcov_query_sql_exhaustive_oom(void) {
  c_orm_malloc_fn_t old_malloc = c_orm_malloc;
  c_orm_realloc_fn_t old_realloc = c_orm_realloc;
  c_orm_free_fn_t old_free = c_orm_free;
  int oom, extra, i;
  c_orm_ast_query_t *query = NULL;
  c_orm_ast_node_t *cond = NULL;
  char *sql = NULL;
  c_orm_query_params_t params;
  c_orm_column_meta_t target_col[3];
  c_orm_table_meta_t meta;
  c_orm_db_t db;
  c_orm_driver_vtable_t vt;
  struct DummyRecord dummy_rec;
  struct Generic_Array arr;

  memset(&params, 0, sizeof(params));

  memset(target_col, 0, sizeof(target_col));
  target_col[0].name = "id";
  target_col[0].type = C_ORM_TYPE_INT32;
  target_col[0].offset = (size_t)((char *)&dummy_rec.id - (char *)&dummy_rec);
  target_col[0].is_pk = 1;

  target_col[1].name = "val";
  target_col[1].type = C_ORM_TYPE_STRING;
  target_col[1].offset = (size_t)((char *)&dummy_rec.val - (char *)&dummy_rec);

  target_col[2].name = "score";
  target_col[2].type = C_ORM_TYPE_FLOAT;
  target_col[2].offset =
      (size_t)((char *)&dummy_rec.score - (char *)&dummy_rec);

  memset(&meta, 0, sizeof(meta));
  meta.name = "test_table";
  meta.columns = target_col;
  meta.num_columns = 3;
  meta.struct_size = sizeof(dummy_rec);

  memset(&db, 0, sizeof(db));
  memset(&vt, 0, sizeof(vt));
  vt.prepare = dummy_prepare;
  vt.bind_string = dummy_bind_string;
  vt.step = dummy_step;
  vt.finalize = dummy_finalize;
  vt.get_int32 = dummy_get_int32;
  vt.get_string = dummy_get_string;
  vt.get_double = dummy_get_double;
  vt.is_null = dummy_is_null;
  db.vtable = &vt;

  for (extra = 0; extra < 9; extra++) {
    c_orm_ast_query_t *subq = NULL;
    c_orm_query_new(&subq);
    subq->select_(subq, "*");

    c_orm_query_new(&query);
    query->select_(query, "*");
    query->from(query, "t");

    if (extra == 0) {
      query->between(query, "id", "1", "10", 0, &cond);
      query->where(query, cond);
    } else if (extra == 1) {
      static char bufs1[7][16];
      for (i = 0; i < 7; i++) {
        C_ORM_SPRINTF(bufs1[i], sizeof(bufs1[i]), "c%d", i);
        query->eq(query, bufs1[i], "1", 0, &cond);
        query->and_where(query, cond);
      }
      query->between(query, "id", "1", "10", 0, &cond);
      query->and_where(query, cond);
    } else if (extra == 2) {
      static char bufs2[8][16];
      for (i = 0; i < 8; i++) {
        C_ORM_SPRINTF(bufs2[i], sizeof(bufs2[i]), "c%d", i);
        query->eq(query, bufs2[i], "1", 0, &cond);
        query->and_where(query, cond);
      }
      query->eq(query, "id", "1", 0, &cond);
      query->group(query, cond, &cond);
      query->and_where(query, cond);
    } else if (extra == 3) {
      query->eq(query, "a", "1", 0, &cond);
      query->where(query, cond);
    } else if (extra == 4) {
      query->limit(query, 10);
    } else if (extra == 5) {
      query->order_by(query, "id", 0);
    } else if (extra == 6) {
      query->exists(query, subq, 0, &cond);
      query->where(query, cond);
      query->exists(query, subq, 1, &cond);
      query->and_where(query, cond);
    } else if (extra == 7) {
      query->subquery(query, subq, "alias", &cond);
      query->where(query, cond);
    } else {
      query->union_(query, subq, 0);
      query->with(query, "alias", subq);
    }

    for (oom = 0; oom < 250; oom++) {
      c_orm_set_allocators(test_qcov_q_mock_malloc, test_qcov_q_mock_realloc,
                           c_orm_free);
      test_qcov_oom_countdown = oom;
      test_qcov_oom_active = 1;
      fin_fail_countdown = -1;
      bind_fail_countdown = -1;
      step_fail_countdown = -1;
      fetch_fail_countdown = -1;

      if (extra == 3) {
        c_orm_query_execute(&db, query);
        fin_fail_countdown = oom % 2;
        c_orm_query_execute(&db, query);
        fin_fail_countdown = -1;
        bind_fail_countdown = oom % 2;
        c_orm_query_execute(&db, query);
        bind_fail_countdown = -1;
        step_fail_countdown = oom % 2;
        c_orm_query_execute(&db, query);
        step_fail_countdown = -1;
      } else if (extra == 4) {
        dummy_step_row = 0;
        memset(&dummy_rec, 0, sizeof(dummy_rec));
        fetch_fail_countdown = oom % 2;
        c_orm_query_fetch_one(&db, query, &meta, &dummy_rec);
        fetch_fail_countdown = -1;
        if (dummy_rec.val) {
          c_orm_free(dummy_rec.val);
        }
      } else if (extra == 5) {
        dummy_step_row = 0;
        memset(&arr, 0, sizeof(arr));
        fetch_fail_countdown = oom % 2;
        c_orm_query_fetch_all(&db, query, &meta, &arr);
        fetch_fail_countdown = -1;
        if (arr.data) {
          c_orm_free(arr.data);
        }
      } else {
        c_orm_query_params_init(&params);
        c_orm_query_to_sql(query, C_ORM_DIALECT_SQLITE, &sql, &params);
        if (sql) {
          c_orm_free(sql);
          sql = NULL;
        }
        c_orm_query_params_cleanup(&params);
      }

      test_qcov_oom_active = 0;
      c_orm_set_allocators(old_malloc, old_realloc, old_free);
    }
    c_orm_query_free(query);
    c_orm_query_free(subq);
  }
  PASS();
}

/**
 * @brief Tests error state propagation across chained fluent builder
 * invocations.
 * @return GREATEST test result.
 */
enum greatest_test_res test_fluent_error_state_branches(void) {
  c_orm_ast_query_t *q = NULL;
  c_orm_ast_query_t *subq = NULL;
  c_orm_ast_query_t *cloned = NULL;
  c_orm_ast_query_t *q_no_select = NULL;
  c_orm_table_meta_t bad_meta;
  c_orm_relation_meta_t bad_rel;
  c_orm_table_meta_t empty_cols_meta;
  c_orm_relation_meta_t empty_rel;
  c_orm_table_meta_t target_meta;
  c_orm_column_meta_t target_col;
  c_orm_ast_node_t bad_node;
  c_orm_ast_node_t *tmp = NULL;
  c_orm_error_t rc;

  rc = c_orm_query_new(&q);
  ASSERT_EQ(C_ORM_OK, rc);
  rc = c_orm_query_new(&subq);
  ASSERT_EQ(C_ORM_OK, rc);

  /* Clone with invalid node type */
  bad_node.type = (c_orm_ast_node_type_t)999;
  bad_node.next = NULL;
  q->ast_head = &bad_node;
  q->clone(q, &cloned);
  q->ast_head = NULL;

  /* Clone with exists node */
  q->exists(q, subq, 0, &tmp);
  q->where(q, tmp);
  rc = q->clone(q, &cloned);
  ASSERT_EQ(C_ORM_OK, rc);
  c_orm_query_free(cloned);
  cloned = NULL;

  /* Eager load branches */
  memset(&bad_meta, 0, sizeof(bad_meta));
  memset(&bad_rel, 0, sizeof(bad_rel));
  bad_rel.field_name = "test";
  bad_rel.target_meta = NULL;
  bad_meta.relations = &bad_rel;
  bad_meta.num_relations = 1;
  q->eager_load(q, &bad_meta, NULL);
  q->eager_load(q, &bad_meta, "test");

  memset(&empty_cols_meta, 0, sizeof(empty_cols_meta));
  memset(&empty_rel, 0, sizeof(empty_rel));
  memset(&target_meta, 0, sizeof(target_meta));
  memset(&target_col, 0, sizeof(target_col));
  target_col.name = "id";
  target_meta.name = "target";
  target_meta.columns = &target_col;
  target_meta.num_columns = 1;
  empty_rel.field_name = "target";
  empty_rel.target_meta = &target_meta;
  empty_cols_meta.name = "empty";
  empty_cols_meta.relations = &empty_rel;
  empty_cols_meta.num_relations = 1;
  empty_cols_meta.num_columns = 0;

  rc = c_orm_query_new(&q_no_select);
  ASSERT_EQ(C_ORM_OK, rc);
  q_no_select->from(q_no_select, "empty");
  q_no_select->eager_load(q_no_select, &empty_cols_meta, "target");
  c_orm_query_free(q_no_select);

  /* NULL checks */
  c_orm_query_free(NULL);
  ASSERT_NEQ(C_ORM_OK, c_orm_query_new(NULL));
  ASSERT_NEQ(C_ORM_OK, q->clone(NULL, &cloned));
  ASSERT_NEQ(C_ORM_OK, q->clone(q, NULL));
  q->with(q, "cte", NULL);
  q->union_(q, NULL, 1);
  q->subquery(q, NULL, "s", &tmp);
  q->exists(q, NULL, 0, &tmp);

  /* Error state branches */
  q->error = 1;

  q->raw(q, "SELECT 1", &tmp);
  q->col(q, "id", &tmp);
  q->lit(q, "123", 0, &tmp);
  q->lit(q, "str", 1, &tmp);
  q->op(q, "+", NULL, NULL, &tmp);
  q->eq(q, "id", "1", 0, &tmp);
  q->neq(q, "id", "1", 0, &tmp);
  q->gt(q, "id", "1", 0, &tmp);
  q->lt(q, "id", "1", 0, &tmp);
  q->like(q, "name", "%test%", &tmp);
  q->in(q, "id", 0, &tmp);
  q->select_(q, "id");
  q->from(q, "users");
  q->from_alias(q, "users", "u");
  q->where(q, NULL);
  q->and_where(q, NULL);
  q->or_where(q, NULL);
  q->order_by(q, "id", 1);
  q->limit(q, 10);
  q->offset(q, 5);
  q->join(q, "posts", "INNER", NULL);
  q->left_join(q, "posts", NULL);
  q->right_join(q, "posts", NULL);
  q->group_by(q, "users.id");
  q->having(q, NULL);
  q->with(q, "cte", subq);
  q->union_(q, subq, 1);
  q->distinct(q);
  q->group(q, NULL, &tmp);
  q->subquery(q, subq, "s", &tmp);
  q->func(q, "COUNT", "*", "cnt", &tmp);
  q->cast_(q, "id", "TEXT", &tmp);
  q->is_null(q, "deleted_at", 0, &tmp);
  q->between(q, "age", "18", "65", 0, &tmp);
  q->exists(q, subq, 0, &tmp);
  q->window(q, "ROW_NUMBER()", "dept", "salary DESC", "rn", &tmp);

  c_orm_query_free(q);
  c_orm_query_free(subq);
  PASS();
}

/**
 * @brief Comprehensive branch coverage for SQL clause generation logic.
 * @return GREATEST test result.
 */
enum greatest_test_res test_query_sql_all_branches(void) {
  c_orm_ast_query_t *q1 = NULL;
  c_orm_ast_query_t *subq = NULL;
  char *sql = NULL;
  c_orm_query_params_t p;
  c_orm_db_t *db = NULL;
  c_orm_table_meta_t meta;
  c_orm_ast_node_t *n = NULL;
  c_orm_ast_operator_t *op = NULL;
  int i;
  int dummy_out = 0;
  struct Generic_Array arr;

  memset(&p, 0, sizeof(p));
  memset(&meta, 0, sizeof(meta));
  memset(&arr, 0, sizeof(arr));
  meta.name = "users";
  meta.struct_size = 4;

  /* 1. Params init, cleanup, add */
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_params_init(NULL));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_params_cleanup(NULL));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_params_add(NULL, "val", 1));

  ASSERT_EQ(C_ORM_OK, c_orm_query_params_init(&p));
  ASSERT_EQ(C_ORM_OK, c_orm_query_params_cleanup(
                          &p)); /* cleanup when params->params is NULL */

  ASSERT_EQ(C_ORM_OK, c_orm_query_params_init(&p));
  for (i = 0; i < 10; i++) {
    ASSERT_EQ(C_ORM_OK, c_orm_query_params_add(&p, "test", 1));
  }
  ASSERT_EQ(C_ORM_OK, c_orm_query_params_cleanup(
                          &p)); /* cleanup when params->params is non-NULL */

  /* 2. query_to_sql NULL checks */
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_query_to_sql(NULL, C_ORM_DIALECT_SQLITE, &sql, NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, NULL, NULL));
  c_orm_query_free(q1);
  q1 = NULL;

  /* 3. SQL generation variations with params == NULL (inlined literals &
   * between) */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->select_(q1, "id");
  q1->from(q1, "users");
  q1->eq(q1, "name", "alice", 1, &n); /* string literal */
  q1->where(q1, n);
  q1->eq(q1, "age", "25", 0, &n); /* non-string literal */
  q1->and_where(q1, n);
  q1->between(q1, "created_at", "2020", "2025", 1, &n); /* string between */
  q1->and_where(q1, n);
  q1->between(q1, "score", "10", "100", 0, &n); /* non-string between */
  q1->and_where(q1, n);
  q1->order_by(q1, "id", 0); /* ASC (ord->is_desc = 0) */
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  ASSERT(strstr(sql, "ASC") != NULL);
  ASSERT(strstr(sql, "'alice'") != NULL);
  ASSERT(strstr(sql, "25") != NULL);
  ASSERT(strstr(sql, "'2020' AND '2025'") != NULL);
  ASSERT(strstr(sql, "10 AND 100") != NULL);
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* 4. Union without all (is_all = 0), Distinct, Table without alias */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&subq));
  subq->select_(subq, "id");
  subq->from(subq, "other_users");

  q1->select_(q1, "id");
  q1->from(q1, "users");   /* no alias */
  q1->union_(q1, subq, 0); /* UNION (is_all = 0) */
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  ASSERT(strstr(sql, " UNION ") != NULL);
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* 5. Window variations, Exists variations, Function without alias, Subquery
   * without alias */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&subq));
  subq->select_(subq, "1");
  subq->from(subq, "logs");

  /* Exists NOT */
  q1->select_(q1, "id");
  q1->from(q1, "users");
  q1->exists(q1, subq, 1, &n);
  q1->where(q1, n);
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  ASSERT(strstr(sql, "NOT EXISTS") != NULL);
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* Window without order_by, Window without partition_by */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->window(q1, "AVG(val)", "dept", NULL, NULL,
             &n); /* no order_by, no alias */
  q1->select_(q1, "id");
  q1->from(q1, "t");
  q1->where(q1, n);
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  ASSERT(strstr(sql, "PARTITION BY dept") != NULL);
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->window(q1, "COUNT(*)", NULL, "salary ASC", "cnt",
             &n); /* no partition_by */
  q1->select_(q1, "id");
  q1->from(q1, "t");
  q1->where(q1, n);
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  ASSERT(strstr(sql, "ORDER BY salary ASC") != NULL);
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* Subquery without alias */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&subq));
  subq->select_(subq, "MAX(id)");
  subq->from(subq, "t");
  q1->select_(q1, "id");
  q1->from(q1, "users");
  q1->subquery(q1, subq, NULL, &n);
  q1->where(q1, n);
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* Function without alias */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->select_(q1, "id");
  q1->from(q1, "t");
  q1->func(q1, "LOWER", "name", NULL, &n);
  q1->where(q1, n);
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* Empty string alias variations: func, subquery, window, from */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&subq));
  subq->select_(subq, "1");

  q1->select_(q1, "id");
  q1->from_alias(q1, "users", "");
  q1->func(q1, "LOWER", "name", "", &n);
  q1->where(q1, n);
  q1->subquery(q1, subq, "", &n);
  q1->and_where(q1, n);
  q1->window(q1, "AVG(x)", "", "", "", &n);
  q1->and_where(q1, n);
  q1->window(q1, "AVG(x)", "dept", "", "alias", &n);
  q1->and_where(q1, n);
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* >32 joins to take the FALSE branch of join_count < 32 */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->select_(q1, "id");
  q1->from(q1, "t");
  for (i = 0; i < 35; i++) {
    q1->col(q1, "id", &n);
    q1->join(q1, "t2", "id", n);
  }
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* where with NULL condition and having with NULL condition */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->select_(q1, "id");
  q1->from(q1, "t");
  q1->where(q1, NULL);
  q1->having(q1, NULL);
  ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
  c_orm_free(sql);
  sql = NULL;
  c_orm_query_free(q1);
  q1 = NULL;

  /* Unary / Right-null operator */
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->col(q1, "status", (c_orm_ast_node_t **)&op);
  {
    c_orm_ast_operator_t n_op;
    memset(&n_op, 0, sizeof(n_op));
    n_op.base.type = C_ORM_AST_NODE_OPERATOR;
    n_op.left = (c_orm_ast_node_t *)op;
    n_op.op = "IS NULL";
    n_op.right = NULL;
    q1->select_(q1, "id");
    q1->from(q1, "t");
    q1->where(q1, (c_orm_ast_node_t *)&n_op);
    ASSERT_EQ(C_ORM_OK,
              c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql, NULL));
    ASSERT(strstr(sql, "IS NULL") != NULL);
    c_orm_free(sql);
    sql = NULL;
  }
  c_orm_query_free(q1);
  q1 = NULL;

  /* 6. Execute, fetch_one, fetch_all NULL variations */
  ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &db));
  ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q1));
  q1->select_(q1, "1");

  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_execute(NULL, q1));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_execute(db, NULL));

  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_query_fetch_one(NULL, q1, &meta, &dummy_out));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_query_fetch_one(db, NULL, &meta, &dummy_out));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN,
            c_orm_query_fetch_one(db, q1, NULL, &dummy_out));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_fetch_one(db, q1, &meta, NULL));

  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_fetch_all(NULL, q1, &meta, &arr));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_fetch_all(db, NULL, &meta, &arr));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_fetch_all(db, q1, NULL, &arr));
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_query_fetch_all(db, q1, &meta, NULL));

  /* Fetch one returning NOT_FOUND (!has_row) */
  c_orm_execute_raw(db, "CREATE TABLE empty_t (id INT);");
  q1->ast_head = NULL;
  q1->select_(q1, "id");
  q1->from(q1, "empty_t");
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
            c_orm_query_fetch_one(db, q1, &meta, &dummy_out));

  /* Fetch one and fetch all returning error from hydration */
  {
    c_orm_column_meta_t blob_col;
    c_orm_table_meta_t blob_meta;
    char blob_out[64];
    memset(blob_out, 0, sizeof(blob_out));

    memset(&blob_col, 0, sizeof(blob_col));
    blob_col.name = "id";
    blob_col.type = C_ORM_TYPE_BLOB;
    blob_col.offset = 0;

    memset(&blob_meta, 0, sizeof(blob_meta));
    blob_meta.name = "empty_t";
    blob_meta.struct_size = 64;
    blob_meta.num_columns = 1;
    blob_meta.columns = &blob_col;

    c_orm_execute_raw(db, "INSERT INTO empty_t VALUES (42);");

    q1->ast_head = NULL;
    q1->select_(q1, "id");
    q1->from(q1, "empty_t");
    ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
              c_orm_query_fetch_one(db, q1, &blob_meta, blob_out));
    ASSERT_EQ(C_ORM_ERROR_TYPE_MISMATCH,
              c_orm_query_fetch_all(db, q1, &blob_meta, &arr));
  }

  c_orm_query_free(q1);
  db->vtable->disconnect(db);

  PASS();
}

/**
 * @brief Helper to exercise string builder append countdown across query SQL
 * generation.
 * @param q The query to convert.
 * @param dialect The SQL dialect.
 * @param params_ptr Pointer to query parameters, or NULL.
 * @param max_countdown The maximum countdown value to sweep.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t run_query_countdown(c_orm_ast_query_t *q,
                                         c_orm_dialect_t dialect,
                                         c_orm_query_params_t *params_ptr,
                                         int max_countdown) {
  int i;
  char *sql;
  c_orm_error_t rc;

  for (i = 0; i <= max_countdown; i++) {
    sql = NULL;
    c_orm_mock_string_builder_append_countdown = i;
    rc = c_orm_query_to_sql(q, dialect, &sql, params_ptr);
    if (rc != C_ORM_OK) {
      /* Expected OOM from mock append countdown */
    }
    if (sql) {
      c_orm_free(sql);
      sql = NULL;
    }
  }
  c_orm_mock_string_builder_append_countdown = -1;
  return C_ORM_OK;
}

/**
 * @brief Tests all append error branches and mock get failure in
 * c_orm_query_to_sql.
 * @return GREATEST test result.
 */
enum greatest_test_res test_query_sql_append_oom_branches(void) {
  c_orm_ast_query_t *q = NULL;
  c_orm_ast_query_t *subq = NULL;
  c_orm_ast_query_t *cte_q = NULL;
  c_orm_ast_query_t *uni_q = NULL;
  c_orm_query_params_t params;
  c_orm_ast_select_t *sel_node;
  c_orm_ast_node_t *raw_left = NULL;
  c_orm_ast_node_t *tmp = NULL;
  c_orm_ast_operator_t u_op;
  char *sql = NULL;
  c_orm_error_t err;

  c_orm_query_params_init(&params);

  /* Build subqueries */
  err = c_orm_query_new(&subq);
  ASSERT_EQ(C_ORM_OK, err);
  subq->select_(subq, "1");
  subq->from(subq, "sub_table");

  err = c_orm_query_new(&cte_q);
  ASSERT_EQ(C_ORM_OK, err);
  cte_q->select_(cte_q, "id, val");
  cte_q->from(cte_q, "cte_source");

  err = c_orm_query_new(&uni_q);
  ASSERT_EQ(C_ORM_OK, err);
  uni_q->select_(uni_q, "id, name");
  uni_q->from(uni_q, "archive_users");

  /* Build comprehensive main query */
  err = c_orm_query_new(&q);
  ASSERT_EQ(C_ORM_OK, err);

  q->with(q, "my_cte", cte_q);
  q->select_(q, "u.id, u.name");
  sel_node = (c_orm_ast_select_t *)q->ast_head;
  sel_node->is_distinct = 1;

  q->from_alias(q, "users", "u");
  q->eq(q, "u.role_id", "roles.id", 0, &tmp);
  q->join(q, "roles", "INNER", tmp);
  q->eq(q, "u.dept_id", "departments.id", 0, &tmp);
  q->join(q, "departments", "LEFT", tmp);

  /* WHERE conditions covering all node types */
  q->col(q, "u.id", &tmp);
  q->where(q, tmp);
  q->lit(q, "alice", 1, &tmp);
  q->and_where(q, tmp);
  q->lit(q, "42", 0, &tmp);
  q->and_where(q, tmp);
  q->raw(q, "1 = 1", &tmp);
  q->and_where(q, tmp);
  q->eq(q, "u.status", "active", 1, &tmp);
  q->and_where(q, tmp);

  /* Unary operator without right operand */
  q->col(q, "u.deleted_at", &raw_left);
  memset(&u_op, 0, sizeof(u_op));
  u_op.base.type = C_ORM_AST_NODE_OPERATOR;
  u_op.left = raw_left;
  u_op.op = "IS NULL";
  u_op.right = NULL;
  q->and_where(q, (c_orm_ast_node_t *)&u_op);

  q->eq(q, "u.verified", "1", 0, &tmp);
  q->group(q, tmp, &tmp);
  q->and_where(q, tmp);
  q->cast_(q, "u.age", "INTEGER", &tmp);
  q->and_where(q, tmp);
  q->func(q, "UPPER", "u.name", "upper_name", &tmp);
  q->and_where(q, tmp);
  q->func(q, "LOWER", "u.name", "", &tmp);
  q->and_where(q, tmp);
  q->func(q, "COUNT", "*", NULL, &tmp);
  q->and_where(q, tmp);

  q->between(q, "u.created_at", "2020-01-01", "2025-01-01", 1, &tmp);
  q->and_where(q, tmp);
  q->between(q, "u.age", "18", "65", 0, &tmp);
  q->and_where(q, tmp);

  q->exists(q, subq, 0, &tmp);
  q->and_where(q, tmp);
  q->exists(q, subq, 1, &tmp);
  q->and_where(q, tmp);
  q->subquery(q, subq, "sq_alias", &tmp);
  q->and_where(q, tmp);
  q->subquery(q, subq, "", &tmp);
  q->and_where(q, tmp);
  q->subquery(q, subq, NULL, &tmp);
  q->and_where(q, tmp);

  q->window(q, "ROW_NUMBER()", "dept", "salary DESC", "rn", &tmp);
  q->and_where(q, tmp);
  q->window(q, "ROW_NUMBER()", "dept", "", "", &tmp);
  q->and_where(q, tmp);
  q->window(q, "ROW_NUMBER()", "", "salary DESC", "rn", &tmp);
  q->and_where(q, tmp);
  q->window(q, "ROW_NUMBER()", NULL, NULL, NULL, &tmp);
  q->and_where(q, tmp);

  q->group_by(q, "u.id, u.name");
  q->gt(q, "COUNT(*)", "5", 0, &tmp);
  q->having(q, tmp);
  q->union_(q, uni_q, 1);    /* UNION ALL */
  q->order_by(q, "u.id", 1); /* DESC */
  q->limit(q, 50);
  q->offset(q, 10);

  /* 1. Sweep append countdown for SQLite with params */
  err = run_query_countdown(q, C_ORM_DIALECT_SQLITE, &params, 120);
  ASSERT_EQ(C_ORM_OK, err);

  /* 2. Sweep append countdown for Postgres with params */
  err = run_query_countdown(q, C_ORM_DIALECT_POSTGRES, &params, 120);
  ASSERT_EQ(C_ORM_OK, err);

  /* 3. Sweep append countdown for SQLite without params */
  err = run_query_countdown(q, C_ORM_DIALECT_SQLITE, NULL, 120);
  ASSERT_EQ(C_ORM_OK, err);

  /* 4. Sweep append countdown for Postgres without params */
  err = run_query_countdown(q, C_ORM_DIALECT_POSTGRES, NULL, 120);
  ASSERT_EQ(C_ORM_OK, err);

  /* 5. Variations: UNION without ALL, ORDER BY ASC, table without alias */
  {
    c_orm_ast_query_t *q2 = NULL;
    c_orm_ast_from_t *from_node;
    err = c_orm_query_new(&q2);
    ASSERT_EQ(C_ORM_OK, err);
    q2->select_(q2, "x");
    q2->from(q2, "simple_tbl");
    from_node = (c_orm_ast_from_t *)q2->ast_head;
    from_node->alias = "";
    q2->union_(q2, uni_q, 0); /* UNION (is_all = 0) */
    q2->order_by(q2, "x", 0); /* ASC (is_desc = 0) */
    err = run_query_countdown(q2, C_ORM_DIALECT_SQLITE, NULL, 40);
    ASSERT_EQ(C_ORM_OK, err);
    c_orm_query_free(q2);
  }

  /* 6. Targeted EXISTS sweep */
  {
    c_orm_ast_query_t *qe = NULL;
    err = c_orm_query_new(&qe);
    ASSERT_EQ(C_ORM_OK, err);
    qe->select_(qe, "1");
    qe->from(qe, "t");
    qe->exists(qe, subq, 0, &tmp);
    qe->where(qe, tmp);
    qe->exists(qe, subq, 1, &tmp);
    qe->and_where(qe, tmp);
    err = run_query_countdown(qe, C_ORM_DIALECT_SQLITE, &params, 40);
    ASSERT_EQ(C_ORM_OK, err);
    err = run_query_countdown(qe, C_ORM_DIALECT_SQLITE, NULL, 40);
    ASSERT_EQ(C_ORM_OK, err);
    c_orm_query_free(qe);
  }

  /* 7. Targeted SUBQUERY sweep */
  {
    c_orm_ast_query_t *qs = NULL;
    err = c_orm_query_new(&qs);
    ASSERT_EQ(C_ORM_OK, err);
    qs->select_(qs, "1");
    qs->from(qs, "t");
    qs->subquery(qs, subq, "sub_alias", &tmp);
    qs->where(qs, tmp);
    qs->subquery(qs, subq, "", &tmp);
    qs->and_where(qs, tmp);
    qs->subquery(qs, subq, NULL, &tmp);
    qs->and_where(qs, tmp);
    err = run_query_countdown(qs, C_ORM_DIALECT_SQLITE, &params, 50);
    ASSERT_EQ(C_ORM_OK, err);
    err = run_query_countdown(qs, C_ORM_DIALECT_SQLITE, NULL, 50);
    ASSERT_EQ(C_ORM_OK, err);
    c_orm_query_free(qs);
  }

  /* 8. Targeted WINDOW sweep */
  {
    c_orm_ast_query_t *qw = NULL;
    err = c_orm_query_new(&qw);
    ASSERT_EQ(C_ORM_OK, err);
    qw->select_(qw, "1");
    qw->from(qw, "t");
    qw->window(qw, "ROW_NUMBER()", "dept", "salary DESC", "rn", &tmp);
    qw->where(qw, tmp);
    qw->window(qw, "ROW_NUMBER()", "dept", "", "", &tmp);
    qw->and_where(qw, tmp);
    qw->window(qw, "ROW_NUMBER()", "", "salary DESC", "rn", &tmp);
    qw->and_where(qw, tmp);
    qw->window(qw, "ROW_NUMBER()", NULL, NULL, NULL, &tmp);
    qw->and_where(qw, tmp);
    qw->window(qw, "ROW_NUMBER()", "dept", "salary", NULL, &tmp);
    qw->and_where(qw, tmp);
    err = run_query_countdown(qw, C_ORM_DIALECT_SQLITE, &params, 50);
    ASSERT_EQ(C_ORM_OK, err);
    err = run_query_countdown(qw, C_ORM_DIALECT_SQLITE, NULL, 50);
    ASSERT_EQ(C_ORM_OK, err);
    c_orm_query_free(qw);
  }

  /* 9. Targeted HAVING sweep */
  {
    c_orm_ast_query_t *qh = NULL;
    err = c_orm_query_new(&qh);
    ASSERT_EQ(C_ORM_OK, err);
    qh->select_(qh, "dept, COUNT(*)");
    qh->from(qh, "t");
    qh->group_by(qh, "dept");
    qh->gt(qh, "COUNT(*)", "5", 0, &tmp);
    qh->having(qh, tmp);
    err = run_query_countdown(qh, C_ORM_DIALECT_SQLITE, &params, 30);
    ASSERT_EQ(C_ORM_OK, err);
    err = run_query_countdown(qh, C_ORM_DIALECT_SQLITE, NULL, 30);
    ASSERT_EQ(C_ORM_OK, err);
    c_orm_query_free(qh);
  }

  /* 10. Targeted UNION sweep */
  {
    c_orm_ast_query_t *qu = NULL;
    err = c_orm_query_new(&qu);
    ASSERT_EQ(C_ORM_OK, err);
    qu->select_(qu, "1");
    qu->from(qu, "t");
    qu->union_(qu, subq, 0);
    qu->union_(qu, subq, 1);
    err = run_query_countdown(qu, C_ORM_DIALECT_SQLITE, &params, 30);
    ASSERT_EQ(C_ORM_OK, err);
    err = run_query_countdown(qu, C_ORM_DIALECT_SQLITE, NULL, 30);
    ASSERT_EQ(C_ORM_OK, err);
    c_orm_query_free(qu);
  }

  /* 11. Targeted LIMIT and OFFSET sweep */
  {
    c_orm_ast_query_t *q_lim = NULL;
    err = c_orm_query_new(&q_lim);
    ASSERT_EQ(C_ORM_OK, err);
    q_lim->select_(q_lim, "1");
    q_lim->from(q_lim, "t");
    q_lim->limit(q_lim, 5);
    q_lim->offset(q_lim, 10);
    err = run_query_countdown(q_lim, C_ORM_DIALECT_SQLITE, NULL, 15);
    ASSERT_EQ(C_ORM_OK, err);
    c_orm_query_free(q_lim);
  }

  /* 12. Mock string builder get failure on simple query */
  {
    c_orm_ast_query_t *q_simple = NULL;
    err = c_orm_query_new(&q_simple);
    ASSERT_EQ(C_ORM_OK, err);
    q_simple->select_(q_simple, "1");
    q_simple->from(q_simple, "t");

    c_orm_mock_string_builder_get_fail = 1;
    sql = NULL;
    err = c_orm_query_to_sql(q_simple, C_ORM_DIALECT_SQLITE, &sql, NULL);
    ASSERT_EQ(C_ORM_ERROR_MEMORY, err);
    ASSERT_EQ(NULL, sql);
    c_orm_mock_string_builder_get_fail = 0;

    c_orm_query_free(q_simple);
  }

  /* Cleanup */
  c_orm_query_free(q);
  c_orm_query_free(subq);
  c_orm_query_free(cte_q);
  c_orm_query_free(uni_q);
  c_orm_query_params_cleanup(&params);

  PASS();
}
