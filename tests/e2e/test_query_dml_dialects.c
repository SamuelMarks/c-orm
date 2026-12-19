/**
 * @file test_query_dml_dialects.c
 * @brief Fluent DML, row locking, fixed-point decimal literals, and
 * Db2/ODBC/Postgres/MySQL dialect tests.
 */

/* clang-format off */
#include "test_query_common.h"
/* clang-format on */

/** @brief Return code configured for mock_ok_finalize. */
static c_orm_error_t g_mock_fin_rc = C_ORM_OK;

/**
 * @brief Mock prepare callback returning a non-NULL dummy statement handle.
 * @param db Database connection handle.
 * @param sql SQL statement text.
 * @param out Output statement handle pointer.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_ok_prepare(c_orm_db_t *db, const char *sql,
                                     c_orm_query_t **out) {
  static int dummy_stmt = 1;
  (void)db;
  (void)sql;
  *out = (c_orm_query_t *)&dummy_stmt;
  return C_ORM_OK;
}

/**
 * @brief Mock step callback reporting zero rows.
 * @param query Statement handle.
 * @param out_has_row Output row indicator.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_ok_step(c_orm_query_t *query, int *out_has_row) {
  (void)query;
  *out_has_row = 0;
  return C_ORM_OK;
}

/**
 * @brief Mock finalize callback returning configurable status.
 * @param query Statement handle.
 * @return Configured g_mock_fin_rc.
 */
static c_orm_error_t mock_ok_finalize(c_orm_query_t *query) {
  (void)query;
  return g_mock_fin_rc;
}

/**
 * @brief Mock bind_string callback succeeding unconditionally.
 * @param query Statement handle.
 * @param index 1-based parameter index.
 * @param val Bound string value.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_ok_bind_string(c_orm_query_t *query, int index,
                                         const char *val) {
  (void)query;
  (void)index;
  (void)val;
  return C_ORM_OK;
}

/**
 * @brief Mock bind_int64 callback succeeding unconditionally.
 * @param query Statement handle.
 * @param index 1-based parameter index.
 * @param val Bound 64-bit integer value.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_ok_bind_int64(c_orm_query_t *query, int index,
                                        int64_t val) {
  (void)query;
  (void)index;
  (void)val;
  return C_ORM_OK;
}

/**
 * @brief Mock bind_double callback succeeding unconditionally.
 * @param query Statement handle.
 * @param index 1-based parameter index.
 * @param val Bound double value.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_ok_bind_double(c_orm_query_t *query, int index,
                                         double val) {
  (void)query;
  (void)index;
  (void)val;
  return C_ORM_OK;
}

/**
 * @brief Mock bind_null callback succeeding unconditionally.
 * @param query Statement handle.
 * @param index 1-based parameter index.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_ok_bind_null(c_orm_query_t *query, int index) {
  (void)query;
  (void)index;
  return C_ORM_OK;
}

/**
 * @brief Mock bind_decimal callback succeeding unconditionally.
 * @param query Statement handle.
 * @param index 1-based parameter index.
 * @param val Bound decimal value.
 * @return C_ORM_OK.
 */
static c_orm_error_t mock_ok_bind_decimal(c_orm_query_t *query, int index,
                                          const c_orm_decimal_t *val) {
  (void)query;
  (void)index;
  (void)val;
  return C_ORM_OK;
}

/**
 * @brief Sweeps string builder append countdown across a query conversion.
 * @param q Fluent query to render.
 * @param dialect Target SQL dialect.
 * @param use_params Non-zero to pass a params struct.
 * @param max_steps Maximum countdown steps to probe.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t sweep_dml_sql_countdown(c_orm_ast_query_t *q,
                                             c_orm_dialect_t dialect,
                                             int use_params, int max_steps) {
  int step;
  for (step = 0;; step++) {
    char *s = NULL;
    c_orm_query_params_t p;
    c_orm_error_t rc;
    p.params = NULL;
    p.count = 0;
    p.capacity = 0;
    c_orm_mock_string_builder_append_countdown = step;
    rc = c_orm_query_to_sql(q, dialect, &s, use_params ? &p : NULL);
    c_orm_mock_string_builder_append_countdown = -1;
    if (c_orm_query_params_cleanup(&p) != C_ORM_OK) {
      return C_ORM_ERROR_MEMORY;
    }
    if (rc == C_ORM_OK) {
      c_orm_system_free(s);
      break;
    }
    if (step >= max_steps + 50) {
      return C_ORM_ERROR_OVERFLOW;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Tests DML fluent nodes, Db2/ODBC SQL dialects, decimal parameter
 * binding, lock clauses, AST cloning, and free error percolation.
 * @return GREATEST test result.
 */
enum greatest_test_res test_fluent_dml_lock_decimal_and_sql_db2(void) {
  c_orm_error_t err;
  c_orm_decimal_t dec;
  c_orm_decimal_t bad_dec;

  ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("123.45", &dec));
  memset(&bad_dec, 0, sizeof(bad_dec));
  bad_dec.precision = 0;

  /* 1. Fluent DML, lock, and lit_decimal invalid args, error state & OOM */
  {
    c_orm_ast_query_t *q = NULL;
    c_orm_ast_node_t *v1 = NULL;
    c_orm_ast_node_t *v2 = NULL;
    c_orm_ast_node_t *dnode = NULL;
    int k;

    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->lit(q, "10", 0, &v1));
    ASSERT_EQ(C_ORM_OK, q->lit_decimal(q, &dec, &dnode));
    ASSERT(dnode != NULL);

    /* Invalid / NULL / empty arguments */
    ASSERT_NEQ(C_ORM_OK, q->insert_into(NULL, "t"));
    ASSERT_NEQ(C_ORM_OK, q->insert_into(q, NULL));
    ASSERT_NEQ(C_ORM_OK, q->insert_into(q, ""));

    q->error = 0;
    ASSERT_NEQ(C_ORM_OK, q->update_table(NULL, "t"));
    ASSERT_NEQ(C_ORM_OK, q->update_table(q, NULL));
    ASSERT_NEQ(C_ORM_OK, q->update_table(q, ""));

    q->error = 0;
    ASSERT_NEQ(C_ORM_OK, q->delete_from(NULL, "t"));
    ASSERT_NEQ(C_ORM_OK, q->delete_from(q, NULL));
    ASSERT_NEQ(C_ORM_OK, q->delete_from(q, ""));

    q->error = 0;
    ASSERT_NEQ(C_ORM_OK, q->set_col(NULL, "c", v1));
    ASSERT_NEQ(C_ORM_OK, q->set_col(q, NULL, v1));
    ASSERT_NEQ(C_ORM_OK, q->set_col(q, "", v1));
    ASSERT_NEQ(C_ORM_OK, q->set_col(q, "c", NULL));

    q->error = 0;
    ASSERT_NEQ(C_ORM_OK, q->returning(NULL, "id"));
    ASSERT_NEQ(C_ORM_OK, q->returning(q, NULL));
    ASSERT_NEQ(C_ORM_OK, q->returning(q, ""));

    q->error = 0;
    ASSERT_NEQ(C_ORM_OK, q->with_lock(NULL, C_ORM_AST_LOCK_WITH_UR));

    q->error = 0;
    ASSERT_NEQ(C_ORM_OK, q->lit_decimal(NULL, &dec, &v2));
    ASSERT_NEQ(C_ORM_OK, q->lit_decimal(q, NULL, &v2));
    ASSERT_NEQ(C_ORM_OK, q->lit_decimal(q, &dec, NULL));
    q->error = 0;
    ASSERT_NEQ(C_ORM_OK, q->lit_decimal(q, &bad_dec, &v2));

    /* Pre-existing q->error == 1 branches */
    q->error = 1;
    ASSERT_NEQ(C_ORM_OK, q->insert_into(q, "t"));
    ASSERT_NEQ(C_ORM_OK, q->update_table(q, "t"));
    ASSERT_NEQ(C_ORM_OK, q->delete_from(q, "t"));
    ASSERT_NEQ(C_ORM_OK, q->set_col(q, "c", v1));
    ASSERT_NEQ(C_ORM_OK, q->returning(q, "id"));
    ASSERT_NEQ(C_ORM_OK, q->with_lock(q, C_ORM_AST_LOCK_WITH_UR));
    ASSERT_NEQ(C_ORM_OK, q->lit_decimal(q, &dec, &v2));
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(q));

    /* OOM on fresh arena (0 = strdup block alloc, 1 = node alloc when large) */
    for (k = 0; k < 2; k++) {
      char big_name[4090];
      memset(big_name, 'a', sizeof(big_name) - 1);
      big_name[sizeof(big_name) - 1] = '\0';

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      test_qcov_oom_countdown = k;
      test_qcov_oom_active = 1;
      q->insert_into(q, big_name);
      test_qcov_oom_active = 0;
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      test_qcov_oom_countdown = k;
      test_qcov_oom_active = 1;
      q->update_table(q, big_name);
      test_qcov_oom_active = 0;
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      test_qcov_oom_countdown = k;
      test_qcov_oom_active = 1;
      q->delete_from(q, big_name);
      test_qcov_oom_active = 0;
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->lit(q, "1", 0, &v1));
      test_qcov_oom_countdown = k;
      test_qcov_oom_active = 1;
      q->set_col(q, big_name, v1);
      test_qcov_oom_active = 0;
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      test_qcov_oom_countdown = k;
      test_qcov_oom_active = 1;
      q->returning(q, big_name);
      test_qcov_oom_active = 0;
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      if (k == 0) {
        test_qcov_oom_countdown = 0;
        test_qcov_oom_active = 1;
        q->with_lock(q, C_ORM_AST_LOCK_WITH_CS);
        test_qcov_oom_active = 0;
      }
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      if (k == 0) {
        test_qcov_oom_countdown = 0;
        test_qcov_oom_active = 1;
        q->lit_decimal(q, &dec, &v2);
        test_qcov_oom_active = 0;
      } else {
        void *pad = NULL;
        ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(q->arena, 4072, &pad));
        test_qcov_oom_countdown = 0;
        test_qcov_oom_active = 1;
        ASSERT_NEQ(C_ORM_OK, q->lit_decimal(q, &dec, &v2));
        test_qcov_oom_active = 0;
      }
      c_orm_query_free(q);
    }
  }

  /* 2. Clone UPDATE, DELETE, INSERT, ASSIGN, RETURNING, LOCK, and free errors
   */
  {
    c_orm_ast_query_t *q = NULL;
    c_orm_ast_query_t *cloned = NULL;
    c_orm_ast_node_t *v = NULL;

    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->lit_decimal(q, &dec, &v));
    ASSERT_EQ(C_ORM_OK, q->update_table(q, "accounts"));
    ASSERT_EQ(C_ORM_OK, q->set_col(q, "balance", v));
    ASSERT_EQ(C_ORM_OK, q->delete_from(q, "accounts"));
    ASSERT_EQ(C_ORM_OK, q->insert_into(q, "accounts"));
    ASSERT_EQ(C_ORM_OK, q->returning(q, "id, balance"));
    ASSERT_EQ(C_ORM_OK, q->with_lock(q, C_ORM_AST_LOCK_WITH_RS));
    ASSERT_EQ(C_ORM_OK, q->clone(q, &cloned));
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(cloned));
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(q));

    {
      char big_expr[4200];
      c_orm_ast_node_t *big_v = NULL;
      int assign_step;

      memset(big_expr, '1', sizeof(big_expr) - 1);
      big_expr[sizeof(big_expr) - 1] = '\0';
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->raw(q, big_expr, &big_v));
      ASSERT_EQ(C_ORM_OK, q->update_table(q, "accounts"));
      ASSERT_EQ(C_ORM_OK, q->set_col(q, "balance", big_v));
      for (assign_step = 0;; ++assign_step) {
        cloned = NULL;
        test_qcov_oom_countdown = assign_step;
        test_qcov_oom_active = 1;
        err = q->clone(q, &cloned);
        test_qcov_oom_active = 0;
        if (err == C_ORM_OK) {
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(cloned));
          break;
        }
        ASSERT(assign_step < 20);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(q));
    }

    /* Simulated free failures in c_orm_query_new, c_orm_query_free, eager_load
     */
    test_qcov_oom_countdown = 1;
    test_qcov_oom_active = 1;
    test_qcov_q_free_call_idx = 0;
    test_qcov_q_free_fail_mask = 1u;
    err = c_orm_query_new(&q);
    test_qcov_oom_active = 0;
    test_qcov_q_free_fail_mask = 0;
    ASSERT_NEQ(C_ORM_OK, err);

    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    test_qcov_q_free_call_idx = 0;
    test_qcov_q_free_fail_mask =
        2u; /* 0 = arena struct free, 1 = q struct free */
    err = c_orm_query_free(q);
    test_qcov_q_free_fail_mask = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, err);

    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    test_qcov_q_free_call_idx = 0;
    test_qcov_q_free_fail_mask =
        3u; /* both arena struct free and q struct free fail */
    err = c_orm_query_free(q);
    test_qcov_q_free_fail_mask = 0;
    ASSERT_EQ(C_ORM_ERROR_MEMORY, err);

    {
      c_orm_column_meta_t ccols[1];
      c_orm_table_meta_t child_m;
      c_orm_relation_meta_t rel;
      c_orm_table_meta_t parent_m;
      memset(ccols, 0, sizeof(ccols));
      memset(&child_m, 0, sizeof(child_m));
      memset(&rel, 0, sizeof(rel));
      memset(&parent_m, 0, sizeof(parent_m));
      ccols[0].name = "id";
      child_m.name = "posts";
      child_m.columns = ccols;
      child_m.num_columns = 1;
      rel.field_name = "posts";
      rel.type = C_ORM_RELATION_ONE_TO_MANY;
      rel.target_table = "posts";
      rel.local_key = "id";
      rel.foreign_key = "user_id";
      rel.target_meta = &child_m;
      parent_m.name = "users";
      parent_m.columns = ccols;
      parent_m.num_columns = 1;
      parent_m.relations = &rel;
      parent_m.num_relations = 1;

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      test_qcov_q_free_call_idx = 0;
      test_qcov_q_free_fail_mask = 1u;
      err = q->eager_load(q, &parent_m, "posts");
      test_qcov_q_free_fail_mask = 0;
      ASSERT_EQ(C_ORM_ERROR_MEMORY, err);
      c_orm_query_free(q);
    }
  }

  /* 3. Db2 & ODBC SQL generation: DML, RETURNING, LOCK, pagination, >64 nodes
   */
  {
    c_orm_ast_query_t *q = NULL;
    c_orm_ast_node_t *n1 = NULL;
    c_orm_ast_node_t *n2 = NULL;
    c_orm_ast_node_t *w = NULL;
    char *sql = NULL;
    c_orm_query_params_t params;
    int idx;

    /* c_orm_query_params_add_decimal edge cases */
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_query_params_add_decimal(NULL, &dec, "1"));
    c_orm_query_params_init(&params);
    ASSERT_EQ(C_ORM_ERROR_VALIDATION,
              c_orm_query_params_add_decimal(&params, NULL, "1"));
    test_qcov_oom_countdown = 0;
    test_qcov_oom_active = 1;
    ASSERT_NEQ(C_ORM_OK, c_orm_query_params_add_decimal(&params, &dec, "1"));
    test_qcov_oom_active = 0;
    c_orm_query_params_cleanup(&params);

    /* INSERT DEFAULT VALUES + RETURNING on DB2 and Postgres */
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->insert_into(q, "S.T"));
    ASSERT_EQ(
        C_ORM_OK,
        q->returning(q, " id , \tCOALESCE(a, b)\t , ), , \"Q\", \"unclosed "));
    ASSERT_EQ(C_ORM_OK, sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 1, 35));
    ASSERT_EQ(C_ORM_OK,
              sweep_dml_sql_countdown(q, C_ORM_DIALECT_POSTGRES, 1, 20));
    /* OOM on item_buf inside append_dialect_ident_csv */
    test_qcov_oom_countdown = 3;
    test_qcov_oom_active = 1;
    sql = NULL;
    ASSERT_NEQ(C_ORM_OK, c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
    test_qcov_oom_active = 0;
    ASSERT(sql == NULL);
    c_orm_query_free(q);

    /* INSERT with 2 columns + decimal literal (params & non-params) */
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->insert_into(q, "S.T"));
    ASSERT_EQ(C_ORM_OK, q->lit_decimal(q, &dec, &n1));
    ASSERT_EQ(C_ORM_OK, q->lit(q, "abc", 1, &n2));
    ASSERT_EQ(C_ORM_OK, q->set_col(q, "amt", n1));
    ASSERT_EQ(C_ORM_OK, q->set_col(q, "note", n2));
    ASSERT_EQ(C_ORM_OK, q->returning(q, "*"));
    ASSERT_EQ(C_ORM_OK, sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 1, 40));
    ASSERT_EQ(C_ORM_OK, sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 0, 40));
    c_orm_query_free(q);

    /* UPDATE with 2 columns + WHERE + RETURNING on DB2 & SQLite, and no WHERE
     */
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->update_table(q, "S.T"));
    ASSERT_EQ(C_ORM_OK, q->lit(q, "1", 0, &n1));
    ASSERT_EQ(C_ORM_OK, q->lit(q, "2", 0, &n2));
    ASSERT_EQ(C_ORM_OK, q->set_col(q, "c1", n1));
    ASSERT_EQ(C_ORM_OK, q->set_col(q, "c2", n2));
    ASSERT_EQ(C_ORM_OK, sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 1, 30));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "id", "5", 0, &w));
    ASSERT_EQ(C_ORM_OK, q->where(q, w));
    ASSERT_EQ(C_ORM_OK, q->returning(q, "id"));
    ASSERT_EQ(C_ORM_OK, sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 1, 40));
    ASSERT_EQ(C_ORM_OK,
              sweep_dml_sql_countdown(q, C_ORM_DIALECT_SQLITE, 1, 40));
    c_orm_query_free(q);

    /* DELETE without WHERE and with WHERE + OLD TABLE RETURNING on DB2 */
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->delete_from(q, "S.T"));
    ASSERT_EQ(C_ORM_OK, sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 1, 20));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "id", "5", 0, &w));
    ASSERT_EQ(C_ORM_OK, q->where(q, w));
    ASSERT_EQ(C_ORM_OK, q->returning(q, "id"));
    ASSERT_EQ(C_ORM_OK, sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 1, 30));
    c_orm_query_free(q);

    /* Db2 SELECT without FROM (SYSIBM.SYSDUMMY1), locks, pagination, Safe CRT
     */
    {
      c_orm_ast_lock_mode_t modes[6];
      modes[0] = C_ORM_AST_LOCK_WITH_UR;
      modes[1] = C_ORM_AST_LOCK_WITH_CS;
      modes[2] = C_ORM_AST_LOCK_WITH_RS;
      modes[3] = C_ORM_AST_LOCK_WITH_RR;
      modes[4] = C_ORM_AST_LOCK_NONE;
      modes[5] = (c_orm_ast_lock_mode_t)99;
      for (idx = 0; idx < 6; idx++) {
        ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
        ASSERT_EQ(C_ORM_OK, q->select_(q, "1 + 1"));
        ASSERT_EQ(C_ORM_OK, q->with_lock(q, C_ORM_AST_LOCK_WITH_UR));
        ASSERT_EQ(C_ORM_OK, q->with_lock(q, modes[idx]));
        ASSERT_EQ(C_ORM_OK, q->with_lock(q, C_ORM_AST_LOCK_FOR_FETCH_ONLY));
        ASSERT_EQ(C_ORM_OK,
                  sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 0, 15));
        ASSERT_EQ(C_ORM_OK,
                  sweep_dml_sql_countdown(q, C_ORM_DIALECT_SQLITE, 0, 15));
        c_orm_query_free(q);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
      ASSERT_EQ(C_ORM_OK, q->from(q, "t"));
      ASSERT_EQ(C_ORM_OK, q->between(q, "dt", "2020", "2025", 1, &w));
      ASSERT_EQ(C_ORM_OK, q->where(q, w));
      ASSERT_EQ(C_ORM_OK,
                sweep_dml_sql_countdown(q, C_ORM_DIALECT_SQLITE, 0, 25));
      c_orm_query_free(q);
    }

    /* Db2 & ODBC LIMIT/OFFSET combinations + Safe CRT sprintf/strcpy failures
     */
    {
      int mode;
      for (mode = 0; mode < 4; mode++) {
        int sc;
        ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
        ASSERT_EQ(C_ORM_OK, q->select_(q, "a, b"));
        ASSERT_EQ(C_ORM_OK, q->from_alias(q, "S.T", "u"));
        if (mode == 0 || mode == 1) {
          ASSERT_EQ(C_ORM_OK, q->limit(q, 10));
        }
        if (mode == 0 || mode == 2) {
          ASSERT_EQ(C_ORM_OK, q->offset(q, 5));
        }
        ASSERT_EQ(C_ORM_OK,
                  sweep_dml_sql_countdown(q, C_ORM_DIALECT_DB2, 0, 25));
        ASSERT_EQ(C_ORM_OK,
                  sweep_dml_sql_countdown(q, C_ORM_DIALECT_ODBC, 0, 25));
        for (sc = 0; sc < 4; sc++) {
          c_orm_error_t qrc;
          c_orm_mock_safe_crt_countdown = sc;
          sql = NULL;
          qrc = c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL);
          ASSERT_NEQ((c_orm_error_t)-999, qrc);
          c_orm_mock_safe_crt_countdown = -1;
          if (sql) {
            c_orm_system_free(sql);
          }
          c_orm_mock_safe_crt_countdown = sc;
          sql = NULL;
          qrc = c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, NULL);
          ASSERT_NEQ((c_orm_error_t)-999, qrc);
          c_orm_mock_safe_crt_countdown = -1;
          if (sql) {
            c_orm_system_free(sql);
          }
        }
        c_orm_query_free(q);
      }
    }

    /* > 64 AST nodes (heap_nodes allocation, builder init OOM, fail_to_sql, ok)
     */
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->select_(q, "id"));
    ASSERT_EQ(C_ORM_OK, q->from(q, "users"));
    for (idx = 0; idx < 65; idx++) {
      ASSERT_EQ(C_ORM_OK, q->order_by(q, "id", 0));
    }
    for (idx = 0;; idx++) {
      c_orm_error_t qrc;
      test_qcov_oom_countdown = idx;
      test_qcov_oom_active = 1;
      sql = NULL;
      qrc = c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, NULL);
      test_qcov_oom_active = 0;
      if (sql) {
        ASSERT_EQ(C_ORM_OK, c_orm_system_free(sql));
      }
      if (qrc == C_ORM_OK) {
        break;
      }
      ASSERT(idx < 20);
    }
    c_orm_mock_string_builder_append_countdown = 2;
    sql = NULL;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, NULL));
    c_orm_mock_string_builder_append_countdown = -1;
    sql = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, NULL));
    c_orm_system_free(sql);
    c_orm_query_free(q);

    /* Corrupted NULL identifiers on DB2 AST nodes to exercise error branches */
    {
      c_orm_ast_column_t bad_col;
      c_orm_ast_cast_t bad_cast;
      c_orm_ast_function_t bad_fn;
      c_orm_ast_between_t bad_bw;
      c_orm_ast_literal_t null_lit;
      c_orm_ast_insert_t bad_ins;
      c_orm_ast_update_t bad_upd;
      c_orm_ast_delete_t bad_del;
      c_orm_ast_assign_t bad_asgn;
      c_orm_ast_returning_t bad_ret;
      c_orm_ast_with_t bad_wth;
      c_orm_ast_from_t bad_frm;
      c_orm_ast_join_t bad_jn;

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));

      memset(&bad_col, 0, sizeof(bad_col));
      bad_col.base.type = C_ORM_AST_NODE_COLUMN;
      bad_col.name = NULL;
      q->where(q, &bad_col.base);
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
      memset(&bad_cast, 0, sizeof(bad_cast));
      bad_cast.base.type = C_ORM_AST_NODE_CAST;
      bad_cast.col = NULL;
      bad_cast.type = "INT";
      q->where(q, &bad_cast.base);
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
      memset(&bad_fn, 0, sizeof(bad_fn));
      bad_fn.base.type = C_ORM_AST_NODE_FUNCTION;
      bad_fn.name = "COUNT";
      bad_fn.args = "*";
      bad_fn.alias = "\x01";
      q->where(q, &bad_fn.base);
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
      memset(&bad_bw, 0, sizeof(bad_bw));
      bad_bw.base.type = C_ORM_AST_NODE_BETWEEN;
      bad_bw.col = NULL;
      q->where(q, &bad_bw.base);
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
      memset(&null_lit, 0, sizeof(null_lit));
      null_lit.base.type = C_ORM_AST_NODE_LITERAL;
      null_lit.value = NULL;
      null_lit.is_string = 1;
      q->where(q, &null_lit.base);
      sql = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      c_orm_system_free(sql);
      null_lit.is_string = 0;
      sql = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      c_orm_system_free(sql);
      c_orm_query_free(q);

      /* NULL/invalid ident on INSERT, ASSIGN, UPDATE, DELETE, RETURNING, WITH,
       * FROM, JOIN */
      memset(&bad_ins, 0, sizeof(bad_ins));
      bad_ins.base.type = C_ORM_AST_NODE_INSERT;
      bad_ins.table = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      q->ast_head = &bad_ins.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      q->ast_head = NULL;
      c_orm_query_free(q);

      bad_ins.table = "T";
      memset(&bad_asgn, 0, sizeof(bad_asgn));
      bad_asgn.base.type = C_ORM_AST_NODE_ASSIGN;
      bad_asgn.column = NULL;
      bad_asgn.base.next = &bad_ins.base;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      q->ast_head = &bad_asgn.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      q->ast_head = NULL;
      c_orm_query_free(q);

      memset(&bad_upd, 0, sizeof(bad_upd));
      bad_upd.base.type = C_ORM_AST_NODE_UPDATE;
      bad_upd.table = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      q->ast_head = &bad_upd.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      bad_upd.table = "T";
      bad_asgn.base.next = &bad_upd.base;
      q->ast_head = &bad_asgn.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      q->ast_head = NULL;
      c_orm_query_free(q);

      memset(&bad_del, 0, sizeof(bad_del));
      bad_del.base.type = C_ORM_AST_NODE_DELETE;
      bad_del.table = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      q->ast_head = &bad_del.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      bad_del.table = "T";
      memset(&bad_ret, 0, sizeof(bad_ret));
      bad_ret.base.type = C_ORM_AST_NODE_RETURNING;
      bad_ret.columns = NULL;
      bad_ret.base.next = &bad_del.base;
      q->ast_head = &bad_ret.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_POSTGRES, &sql, NULL));
      bad_ret.columns = "\x01";
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      q->ast_head = NULL;
      c_orm_query_free(q);

      memset(&bad_wth, 0, sizeof(bad_wth));
      bad_wth.base.type = C_ORM_AST_NODE_WITH;
      bad_wth.alias = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      q->ast_head = &bad_wth.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      q->ast_head = NULL;
      c_orm_query_free(q);

      memset(&bad_frm, 0, sizeof(bad_frm));
      bad_frm.base.type = C_ORM_AST_NODE_FROM;
      bad_frm.table = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "\x01"));
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      c_orm_query_free(q);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
      bad_frm.base.next = q->ast_head;
      q->ast_head = &bad_frm.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      bad_frm.table = "T";
      bad_frm.alias = "\x01";
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      q->ast_head = bad_frm.base.next;
      c_orm_query_free(q);

      memset(&bad_jn, 0, sizeof(bad_jn));
      bad_jn.base.type = C_ORM_AST_NODE_JOIN;
      bad_jn.type_str = "INNER";
      bad_jn.table = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
      ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
      bad_jn.base.next = q->ast_head;
      q->ast_head = &bad_jn.base;
      sql = NULL;
      ASSERT_NEQ(C_ORM_OK,
                 c_orm_query_to_sql(q, C_ORM_DIALECT_DB2, &sql, NULL));
      q->ast_head = bad_jn.base.next;
      c_orm_query_free(q);
    }
  }

  /* 4. resolve_db_dialect, bind_ast_param matrix, and fetch_all fin_rc != OK */
  {
    const char *drivers[6];
    c_orm_db_t db;
    c_orm_driver_vtable_t vt;
    c_orm_ast_query_t *q = NULL;
    c_orm_ast_node_t *tmp = NULL;
    c_orm_ast_literal_t bad_dec_lit;
    c_orm_column_meta_t col;
    c_orm_table_meta_t meta;
    struct Generic_Array arr;
    int idx;

    drivers[0] = "postgres";
    drivers[1] = "mysql";
    drivers[2] = "db2";
    drivers[3] = "odbc";
    drivers[4] = "sqlite";
    drivers[5] = NULL;

    memset(&col, 0, sizeof(col));
    col.name = "id";
    col.type = C_ORM_TYPE_INT32;
    memset(&meta, 0, sizeof(meta));
    meta.name = "t";
    meta.struct_size = sizeof(struct DummyRecord);
    meta.columns = &col;
    meta.num_columns = 1;

    memset(&db, 0, sizeof(db));
    memset(&vt, 0, sizeof(vt));
    vt.prepare = mock_ok_prepare;
    vt.step = mock_ok_step;
    vt.finalize = mock_ok_finalize;
    vt.bind_string = mock_ok_bind_string;
    vt.bind_int64 = mock_ok_bind_int64;
    vt.bind_double = mock_ok_bind_double;
    vt.bind_null = mock_ok_bind_null;
    vt.bind_decimal = mock_ok_bind_decimal;
    db.vtable = &vt;

    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->select_(q, "id"));
    ASSERT_EQ(C_ORM_OK, q->from(q, "t"));
    ASSERT_EQ(C_ORM_OK, q->lit_decimal(q, &dec, &tmp));
    ASSERT_EQ(C_ORM_OK, q->where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", NULL, 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "NULL", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "null", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "TRUE", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "true", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "FALSE", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "false", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "42", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "99.75", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "1.5e2", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "1.5E2", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "ident_tok", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));
    ASSERT_EQ(C_ORM_OK, q->eq(q, "a", "xyz", 0, &tmp));
    ASSERT_EQ(C_ORM_OK, q->and_where(q, tmp));

    for (idx = 0; idx < 6; idx++) {
      db.driver_name = drivers[idx];
      g_mock_fin_rc = C_ORM_OK;
      ASSERT_EQ(C_ORM_OK, c_orm_query_execute(&db, q));
    }

    /* Repeat without optional bind_decimal / bind_null / bind_int64 /
     * bind_double hooks */
    vt.bind_decimal = NULL;
    vt.bind_null = NULL;
    vt.bind_int64 = NULL;
    vt.bind_double = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_query_execute(&db, q));

    /* fetch_all when finalize returns error after hydrate_all succeeds */
    memset(&arr, 0, sizeof(arr));
    g_mock_fin_rc = C_ORM_ERROR_SQL;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_query_fetch_all(&db, q, &meta, &arr));
    g_mock_fin_rc = C_ORM_OK;
    c_orm_query_free(q);

    /* Invalid decimal precision in bind_ast_param when bind_decimal == NULL */
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&q));
    ASSERT_EQ(C_ORM_OK, q->select_(q, "1"));
    ASSERT_EQ(C_ORM_OK, q->from(q, "t"));
    memset(&bad_dec_lit, 0, sizeof(bad_dec_lit));
    bad_dec_lit.base.type = C_ORM_AST_NODE_LITERAL;
    bad_dec_lit.is_decimal = 1;
    bad_dec_lit.decimal_val.precision = 0;
    q->where(q, &bad_dec_lit.base);
    ASSERT_NEQ(C_ORM_OK, c_orm_query_execute(&db, q));
    q->ast_head = bad_dec_lit.base.next;
    c_orm_query_free(q);
  }

  /* Deep subquery AST clone independence + OOM & MANY_TO_MANY eager_load */
  {
    c_orm_ast_query_t *parent_q = NULL;
    c_orm_ast_query_t *sub_q = NULL;
    c_orm_ast_query_t *cte_q = NULL;
    c_orm_ast_query_t *uni_q = NULL;
    c_orm_ast_query_t *ex_q = NULL;
    c_orm_ast_query_t *cloned_q = NULL;
    c_orm_ast_node_t *sub_node = NULL;
    c_orm_ast_node_t *ex_node = NULL;
    char *sql_out = NULL;
    int cd;

    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&parent_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sub_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&cte_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&uni_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_new(&ex_q));

    ASSERT_EQ(C_ORM_OK, sub_q->select_(sub_q, "sid"));
    ASSERT_EQ(C_ORM_OK, sub_q->from(sub_q, "sub_tbl"));
    ASSERT_EQ(C_ORM_OK, cte_q->select_(cte_q, "cid"));
    ASSERT_EQ(C_ORM_OK, cte_q->from(cte_q, "cte_tbl"));
    ASSERT_EQ(C_ORM_OK, uni_q->select_(uni_q, "uid"));
    ASSERT_EQ(C_ORM_OK, uni_q->from(uni_q, "uni_tbl"));
    ASSERT_EQ(C_ORM_OK, ex_q->select_(ex_q, "1"));
    ASSERT_EQ(C_ORM_OK, ex_q->from(ex_q, "ex_tbl"));

    ASSERT_EQ(C_ORM_OK, parent_q->with(parent_q, "my_cte", cte_q));
    ASSERT_EQ(C_ORM_OK, parent_q->select_(parent_q, "u.id"));
    ASSERT_EQ(C_ORM_OK, parent_q->from_alias(parent_q, "users", "u"));
    ASSERT_EQ(C_ORM_OK, parent_q->subquery(parent_q, sub_q, NULL, &sub_node));
    ASSERT_EQ(C_ORM_OK, parent_q->where(parent_q, sub_node));
    ASSERT_EQ(C_ORM_OK, parent_q->exists(parent_q, ex_q, 0, &ex_node));
    ASSERT_EQ(C_ORM_OK, parent_q->and_where(parent_q, ex_node));
    ASSERT_EQ(C_ORM_OK, parent_q->union_(parent_q, uni_q, 1));

    ASSERT_EQ(C_ORM_OK, parent_q->clone(parent_q, &cloned_q));
    /* Free all original child subqueries BEFORE rendering cloned_q */
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(sub_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(cte_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(uni_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(ex_q));
    ASSERT_EQ(C_ORM_OK, c_orm_query_free(parent_q));

    ASSERT_EQ(C_ORM_OK, c_orm_query_to_sql(cloned_q, C_ORM_DIALECT_SQLITE,
                                           &sql_out, NULL));
    ASSERT(strstr(sql_out, "sub_tbl") != NULL);
    ASSERT(strstr(sql_out, "cte_tbl") != NULL);
    ASSERT(strstr(sql_out, "uni_tbl") != NULL);
    ASSERT(strstr(sql_out, "ex_tbl") != NULL);
    ASSERT_EQ(C_ORM_OK, c_orm_system_free(sql_out));

    /* Exhaustive arena OOM sweep during deep clone with large >4KB strings */
    {
      char big_str[4200];
      c_orm_ast_query_t *big_p = NULL;
      c_orm_ast_query_t *big_s1 = NULL;
      c_orm_ast_query_t *big_s2 = NULL;
      c_orm_ast_query_t *big_s3 = NULL;
      c_orm_ast_node_t *op_l = NULL, *op_r = NULL, *op_n = NULL, *sq_n = NULL;
      memset(big_str, 'x', sizeof(big_str) - 1);
      big_str[sizeof(big_str) - 1] = '\0';

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&big_p));
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&big_s1));
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&big_s2));
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&big_s3));
      ASSERT_EQ(C_ORM_OK, big_s1->select_(big_s1, big_str));
      ASSERT_EQ(C_ORM_OK, big_s2->select_(big_s2, big_str));
      ASSERT_EQ(C_ORM_OK, big_s3->select_(big_s3, big_str));
      ASSERT_EQ(C_ORM_OK, big_p->select_(big_p, big_str));
      ASSERT_EQ(C_ORM_OK, big_p->from_alias(big_p, big_str, big_str));
      ASSERT_EQ(C_ORM_OK, big_p->col(big_p, big_str, &op_l));
      ASSERT_EQ(C_ORM_OK, big_p->raw(big_p, big_str, &op_r));
      ASSERT_EQ(C_ORM_OK, big_p->op(big_p, "=", op_l, op_r, &op_n));
      ASSERT_EQ(C_ORM_OK, big_p->where(big_p, op_n));
      ASSERT_EQ(C_ORM_OK, big_p->subquery(big_p, big_s1, big_str, &sq_n));
      ASSERT_EQ(C_ORM_OK, big_p->having(big_p, sq_n));
      ASSERT_EQ(C_ORM_OK, big_p->with(big_p, big_str, big_s2));
      ASSERT_EQ(C_ORM_OK, big_p->union_(big_p, big_s3, 0));

      for (cd = 0; cd < 35; ++cd) {
        c_orm_ast_query_t *tmp_clone = NULL;
        test_qcov_oom_active = 1;
        test_qcov_oom_countdown = cd;
        if (big_p->clone(big_p, &tmp_clone) == C_ORM_OK) {
          c_orm_query_free(tmp_clone);
        }
        test_qcov_oom_active = 0;
      }

      /* Also cover NULL query pointers on SUBQUERY/UNION/WITH/EXISTS nodes */
      ((c_orm_ast_subquery_t *)sq_n)->query = NULL;
      {
        c_orm_ast_node_t *it = big_p->ast_head;
        while (it) {
          if (it->type == C_ORM_AST_NODE_UNION)
            ((c_orm_ast_union_t *)it)->query = NULL;
          if (it->type == C_ORM_AST_NODE_WITH)
            ((c_orm_ast_with_t *)it)->query = NULL;
          it = it->next;
        }
      }
      {
        c_orm_ast_exists_t dummy_ex;
        c_orm_ast_query_t *tmp_clone = NULL;
        memset(&dummy_ex, 0, sizeof(dummy_ex));
        dummy_ex.base.type = C_ORM_AST_NODE_EXISTS;
        dummy_ex.query = NULL;
        dummy_ex.base.next = big_p->ast_head;
        big_p->ast_head = &dummy_ex.base;
        ASSERT_EQ(C_ORM_OK, big_p->clone(big_p, &tmp_clone));
        ASSERT_EQ(C_ORM_OK, c_orm_query_free(tmp_clone));
        big_p->ast_head = dummy_ex.base.next;
      }

      ASSERT_EQ(C_ORM_OK, c_orm_query_free(big_s1));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(big_s2));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(big_s3));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(big_p));
    }

    ASSERT_EQ(C_ORM_OK, c_orm_query_free(cloned_q));

    /* MANY_TO_MANY eager_load double-LEFT JOIN + validation + OOM */
    {
      c_orm_column_meta_t p_cols[2];
      c_orm_column_meta_t t_cols[2];
      c_orm_relation_meta_t m2m_rel;
      c_orm_table_meta_t p_meta;
      c_orm_table_meta_t t_meta;
      c_orm_ast_query_t *mq = NULL;

      memset(p_cols, 0, sizeof(p_cols));
      memset(t_cols, 0, sizeof(t_cols));
      memset(&m2m_rel, 0, sizeof(m2m_rel));
      memset(&p_meta, 0, sizeof(p_meta));
      memset(&t_meta, 0, sizeof(t_meta));

      p_cols[0].name = "other";
      p_cols[1].name = "id";
      p_cols[1].is_pk = 1;
      t_cols[0].name = "label";
      t_cols[1].name = "tid";
      t_cols[1].is_pk = 1;

      t_meta.name = "tags";
      t_meta.columns = t_cols;
      t_meta.num_columns = 2;

      m2m_rel.field_name = "tags";
      m2m_rel.type = C_ORM_RELATION_MANY_TO_MANY;
      m2m_rel.target_meta = &t_meta;
      m2m_rel.join_table = "post_tags";
      m2m_rel.join_local_key = "post_id";
      m2m_rel.join_foreign_key = "tag_id";

      p_meta.name = "posts";
      p_meta.columns = p_cols;
      p_meta.num_columns = 2;
      p_meta.relations = &m2m_rel;
      p_meta.num_relations = 1;

      /* PK-inferred local_key/foreign_key */
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&mq));
      ASSERT_EQ(C_ORM_OK, mq->select_(mq, "*"));
      ASSERT_EQ(C_ORM_OK, mq->from(mq, "posts"));
      ASSERT_EQ(C_ORM_OK, mq->eager_load(mq, &p_meta, "tags"));
      sql_out = NULL;
      ASSERT_EQ(C_ORM_OK,
                c_orm_query_to_sql(mq, C_ORM_DIALECT_SQLITE, &sql_out, NULL));
      ASSERT(strstr(sql_out,
                    "LEFT JOIN post_tags ON posts.id = post_tags.post_id") !=
             NULL);
      ASSERT(strstr(sql_out, "LEFT JOIN tags ON post_tags.tag_id = tags.tid") !=
             NULL);
      ASSERT_EQ(C_ORM_OK, c_orm_system_free(sql_out));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(mq));

      /* Explicit local_key/foreign_key + OOM on 1st and 2nd join */
      m2m_rel.local_key = "id";
      m2m_rel.foreign_key = "tid";
      for (cd = 0; cd < 4; ++cd) {
        ASSERT_EQ(C_ORM_OK, c_orm_query_new(&mq));
        ASSERT_EQ(C_ORM_OK, mq->select_(mq, "*"));
        test_qcov_oom_active = 1;
        test_qcov_oom_countdown = cd;
        mq->eager_load(mq, &p_meta, "tags");
        test_qcov_oom_active = 0;
        ASSERT_EQ(C_ORM_OK, c_orm_query_free(mq));
      }

      /* Missing join metadata / missing PK validation branches */
      m2m_rel.local_key = NULL;
      m2m_rel.foreign_key = NULL;
      p_cols[1].is_pk = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&mq));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION, mq->eager_load(mq, &p_meta, "tags"));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(mq));
      p_cols[1].is_pk = 1;

      t_cols[1].is_pk = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&mq));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION, mq->eager_load(mq, &p_meta, "tags"));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(mq));
      t_cols[1].is_pk = 1;

      m2m_rel.join_foreign_key = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&mq));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION, mq->eager_load(mq, &p_meta, "tags"));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(mq));

      m2m_rel.join_local_key = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&mq));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION, mq->eager_load(mq, &p_meta, "tags"));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(mq));

      m2m_rel.join_table = NULL;
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&mq));
      ASSERT_EQ(C_ORM_ERROR_VALIDATION, mq->eager_load(mq, &p_meta, "tags"));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(mq));
    }

    /* Decimal literal params OOM, Postgres IN/BETWEEN SPRINTF fail, and
     * finalize_cached failure on query_execute / query_fetch_one */
    {
      c_orm_ast_query_t *dq = NULL;
      c_orm_ast_node_t *dn = NULL;
      c_orm_decimal_t dval;
      c_orm_query_params_t dparams;
      char *dsql = NULL;
      int step;
      c_orm_db_t *fdb = NULL;
      c_orm_column_meta_t fcol;
      c_orm_table_meta_t fmeta;
      int32_t frow = 0;

      ASSERT_EQ(C_ORM_OK, c_orm_decimal_from_str("42.50", &dval));
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&dq));
      ASSERT_EQ(C_ORM_OK, dq->select_(dq, "id"));
      ASSERT_EQ(C_ORM_OK, dq->from(dq, "t"));
      ASSERT_EQ(C_ORM_OK, dq->lit_decimal(dq, &dval, &dn));
      ASSERT_EQ(C_ORM_OK, dq->where(dq, dn));
      for (step = 0;; ++step) {
        ASSERT_EQ(C_ORM_OK, c_orm_query_params_init(&dparams));
        test_qcov_oom_active = 1;
        test_qcov_oom_countdown = step;
        dsql = NULL;
        if (c_orm_query_to_sql(dq, C_ORM_DIALECT_SQLITE, &dsql, &dparams) ==
            C_ORM_OK) {
          test_qcov_oom_active = 0;
          c_orm_free(dsql);
          ASSERT_EQ(C_ORM_OK, c_orm_query_params_cleanup(&dparams));
          break;
        }
        test_qcov_oom_active = 0;
        ASSERT_EQ(C_ORM_OK, c_orm_query_params_cleanup(&dparams));
        ASSERT(step < 30);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(dq));

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&dq));
      ASSERT_EQ(C_ORM_OK, dq->select_(dq, "id"));
      ASSERT_EQ(C_ORM_OK, dq->from(dq, "t"));
      ASSERT_EQ(C_ORM_OK, dq->in(dq, "id", "1, 2", &dn));
      ASSERT_EQ(C_ORM_OK, dq->where(dq, dn));
      ASSERT_EQ(C_ORM_OK, dq->between(dq, "id", "1", "9", 0, &dn));
      ASSERT_EQ(C_ORM_OK, dq->and_where(dq, dn));
      for (step = 0;; ++step) {
        ASSERT_EQ(C_ORM_OK, c_orm_query_params_init(&dparams));
        c_orm_mock_safe_crt_countdown = step;
        dsql = NULL;
        if (c_orm_query_to_sql(dq, C_ORM_DIALECT_POSTGRES, &dsql, &dparams) ==
            C_ORM_OK) {
          c_orm_mock_safe_crt_countdown = -1;
          c_orm_free(dsql);
          ASSERT_EQ(C_ORM_OK, c_orm_query_params_cleanup(&dparams));
          break;
        }
        c_orm_mock_safe_crt_countdown = -1;
        ASSERT_EQ(C_ORM_OK, c_orm_query_params_cleanup(&dparams));
        ASSERT(step < 20);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(dq));

      ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &fdb));
      ASSERT_EQ(C_ORM_OK,
                c_orm_execute_raw(fdb, "CREATE TABLE ft (id INTEGER); "
                                       "INSERT INTO ft VALUES (7);"));
      memset(&fcol, 0, sizeof(fcol));
      memset(&fmeta, 0, sizeof(fmeta));
      fcol.name = "id";
      fcol.type = C_ORM_TYPE_INT32;
      fmeta.name = "ft";
      fmeta.columns = &fcol;
      fmeta.num_columns = 1;
      fmeta.struct_size = sizeof(int32_t);

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&dq));
      ASSERT_EQ(C_ORM_OK, dq->select_(dq, "id"));
      ASSERT_EQ(C_ORM_OK, dq->from(dq, "ft"));

      c_orm_mock_finalize_cached_fail = 1;
      ASSERT_NEQ(C_ORM_OK, c_orm_query_execute(fdb, dq));
      ASSERT_NEQ(C_ORM_OK, c_orm_query_fetch_one(fdb, dq, &fmeta, &frow));
      c_orm_mock_finalize_cached_fail = 0;

      ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(fdb, "DELETE FROM ft;"));
      c_orm_mock_finalize_cached_fail = 1;
      ASSERT_EQ(C_ORM_ERROR_NOT_FOUND,
                c_orm_query_fetch_one(fdb, dq, &fmeta, &frow));
      c_orm_mock_finalize_cached_fail = 0;

      ASSERT_EQ(C_ORM_OK, c_orm_query_free(dq));

      ASSERT_EQ(C_ORM_OK, c_orm_execute_raw(
                              fdb, "CREATE TABLE uq_ft (id INT PRIMARY KEY);"));
      ASSERT_EQ(C_ORM_OK,
                c_orm_execute_raw(fdb, "INSERT INTO uq_ft VALUES (1);"));
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&dq));
      ASSERT_EQ(C_ORM_OK, dq->insert_into(dq, "uq_ft"));
      ASSERT_EQ(C_ORM_OK, dq->lit(dq, "1", 0, &dn));
      ASSERT_EQ(C_ORM_OK, dq->set_col(dq, "id", dn));
      c_orm_mock_finalize_cached_fail = 1;
      {
        c_orm_error_t erc = c_orm_query_execute(fdb, dq);
        c_orm_mock_finalize_cached_fail = 0;
        ASSERT_NEQ(C_ORM_OK, erc);
      }
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(dq));

      ASSERT_EQ(C_ORM_OK, fdb->vtable->disconnect(fdb));
    }

    /* Arena-spill OOM branches in c_orm_query_fluent.c */
    {
      c_orm_ast_query_t *sp_aq = NULL;
      c_orm_ast_query_t *sp_inner = NULL;
      c_orm_ast_query_t *sp_cloned = NULL;
      c_orm_ast_node_t *sp_an = NULL;
      c_orm_ast_node_t *sp_an2 = NULL;
      char *sp_big = NULL;
      void *sp_pad = NULL;
      int sp_step;
      c_orm_column_meta_t sp_col;
      c_orm_table_meta_t sp_child;
      c_orm_table_meta_t sp_parent;
      c_orm_relation_meta_t sp_rel;

      ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(5000, (void **)&sp_big));
      memset(sp_big, 'x', 4999);
      sp_big[0] = '\'';
      sp_big[4999] = '\0';

      /* 1. bin_cmp out_node == NULL + op_impl/and_where/or_where arena-spill
       * OOM across 32/64-bit struct sizes */
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
      ASSERT_NEQ(C_ORM_OK, sp_aq->eq(sp_aq, "id", "1", 0, NULL));
      ASSERT_NEQ(C_ORM_OK, sp_aq->eq(NULL, "id", "1", 0, NULL));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

      {
        size_t fill;
        for (fill = 3968; fill <= 4088; fill += 8) {
          c_orm_error_t eq_rc;
          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          eq_rc = sp_aq->eq(sp_aq, "id", "1", 0, &sp_an);
          ASSERT_NEQ((c_orm_error_t)-999, eq_rc);
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, sp_aq->raw(sp_aq, "1=1", &sp_an));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          if (sp_aq->and_where(sp_aq, sp_an) == C_ORM_OK) {
            test_qcov_oom_active = 0;
          }
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, sp_aq->raw(sp_aq, "1=1", &sp_an));
          ASSERT_EQ(C_ORM_OK, sp_aq->where(sp_aq, sp_an));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          if (sp_aq->and_where(sp_aq, sp_an) == C_ORM_OK) {
            test_qcov_oom_active = 0;
          }
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, sp_aq->raw(sp_aq, "1=1", &sp_an));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          if (sp_aq->or_where(sp_aq, sp_an) == C_ORM_OK) {
            test_qcov_oom_active = 0;
          }
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, sp_aq->raw(sp_aq, "1=1", &sp_an));
          ASSERT_EQ(C_ORM_OK, sp_aq->where(sp_aq, sp_an));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          if (sp_aq->or_where(sp_aq, sp_an) == C_ORM_OK) {
            test_qcov_oom_active = 0;
          }
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));
        }
      }

      /* 2. is_null col OOM & between low/high OOM via >4096 strings */
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = 1;
      ASSERT_EQ(C_ORM_ERROR_MEMORY, sp_aq->is_null(sp_aq, sp_big, 0, &sp_an));
      test_qcov_oom_active = 0;
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

      for (sp_step = 1;; ++sp_step) {
        ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
        test_qcov_oom_active = 1;
        test_qcov_oom_countdown = sp_step;
        (void)sp_pad;
        if (sp_aq->between(sp_aq, "id", sp_big, sp_big, 1, &sp_an) ==
            C_ORM_OK) {
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));
          break;
        }
        test_qcov_oom_active = 0;
        ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));
        ASSERT(sp_step < 10);
      }

      /* 3. emit_eager_left_join raw/left_join arena-spill OOM */
      memset(&sp_col, 0, sizeof(sp_col));
      memset(&sp_child, 0, sizeof(sp_child));
      memset(&sp_parent, 0, sizeof(sp_parent));
      memset(&sp_rel, 0, sizeof(sp_rel));
      sp_col.name = "id";
      sp_col.type = C_ORM_TYPE_INT32;
      sp_child.name = "posts";
      sp_child.columns = &sp_col;
      sp_child.num_columns = 1;
      sp_rel.field_name = "posts";
      sp_rel.type = C_ORM_RELATION_ONE_TO_MANY;
      sp_rel.local_key = "id";
      sp_rel.foreign_key = "user_id";
      sp_rel.target_meta = &sp_child;
      sp_parent.name = "users";
      sp_parent.columns = &sp_col;
      sp_parent.num_columns = 1;
      sp_parent.relations = &sp_rel;
      sp_parent.num_relations = 1;
      for (sp_step = 0; sp_step < 8; ++sp_step) {
        size_t fill;
        for (fill = 4040; fill <= 4088; fill += 16) {
          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = sp_step;
          if (sp_aq->eager_load(sp_aq, &sp_parent, "posts") == C_ORM_OK) {
            test_qcov_oom_active = 0;
          }
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));
        }
      }

      /* 4. c_orm_ast_clone_node child OOMs with >4096 payloads + arena-spill
       * OOMs on group_by, with, from_alias, and between */
      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_inner));
      ASSERT_EQ(C_ORM_OK, sp_inner->select_(sp_inner, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_inner->from(sp_inner, sp_big));
      {
        size_t fill;
        for (fill = 4032; fill <= 4088; fill += 8) {
          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          sp_aq->group_by(sp_aq, "g");
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          sp_aq->with(sp_aq, "w", sp_inner);
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          sp_aq->from_alias(sp_aq, "t", "a");
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          ASSERT_EQ(C_ORM_OK, c_orm_arena_alloc(sp_aq->arena, fill, &sp_pad));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = 0;
          sp_aq->between(sp_aq, "c", "1", "9", 0, &sp_an);
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));
        }
        for (sp_step = 0; sp_step < 4; ++sp_step) {
          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = sp_step;
          sp_aq->between(sp_aq, "c", sp_big, sp_big, 0, &sp_an);
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));

          ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
          test_qcov_oom_active = 1;
          test_qcov_oom_countdown = sp_step;
          sp_aq->with(sp_aq, "w", sp_inner);
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));
        }
      }

      ASSERT_EQ(C_ORM_OK, c_orm_query_new(&sp_aq));
      ASSERT_EQ(C_ORM_OK, sp_aq->select_(sp_aq, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_aq->from(sp_aq, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_aq->group_by(sp_aq, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_aq->order_by(sp_aq, sp_big, 0));
      ASSERT_EQ(C_ORM_OK, sp_aq->insert_into(sp_aq, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_aq->update_table(sp_aq, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_aq->delete_from(sp_aq, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_aq->returning(sp_aq, sp_big));
      ASSERT_EQ(C_ORM_OK, sp_aq->raw(sp_aq, sp_big, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->group(sp_aq, sp_an, &sp_an2));
      ASSERT_EQ(C_ORM_OK, sp_aq->where(sp_aq, sp_an2));
      ASSERT_EQ(C_ORM_OK, sp_aq->eq(sp_aq, sp_big, sp_big, 1, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->left_join(sp_aq, sp_big, sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->eq(sp_aq, sp_big, sp_big, 1, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->having(sp_aq, sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->subquery(sp_aq, sp_inner, sp_big, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->and_where(sp_aq, sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->exists(sp_aq, sp_inner, 0, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->and_where(sp_aq, sp_an));
      ASSERT_EQ(C_ORM_OK,
                sp_aq->between(sp_aq, sp_big, sp_big, sp_big, 0, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->and_where(sp_aq, sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->func(sp_aq, sp_big, sp_big, sp_big, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->and_where(sp_aq, sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->cast_(sp_aq, sp_big, sp_big, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->and_where(sp_aq, sp_an));
      ASSERT_EQ(C_ORM_OK,
                sp_aq->window(sp_aq, sp_big, sp_big, sp_big, sp_big, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->and_where(sp_aq, sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->lit(sp_aq, sp_big, 1, &sp_an));
      ASSERT_EQ(C_ORM_OK, sp_aq->set_col(sp_aq, sp_big, sp_an));
      /* Also ensure operator op > 4096 clone failure branch is covered */
      {
        c_orm_ast_node_t *cur_n = sp_aq->ast_head;
        while (cur_n) {
          if (cur_n->type == C_ORM_AST_NODE_WHERE) {
            c_orm_ast_where_t *wn = (c_orm_ast_where_t *)cur_n;
            ((c_orm_ast_operator_t *)wn->condition)->op = sp_big;
          }
          cur_n = cur_n->next;
        }
      }

      for (sp_step = 0;; ++sp_step) {
        test_qcov_oom_active = 1;
        test_qcov_oom_countdown = sp_step;
        sp_cloned = NULL;
        if (sp_aq->clone(sp_aq, &sp_cloned) == C_ORM_OK) {
          test_qcov_oom_active = 0;
          ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_cloned));
          break;
        }
        test_qcov_oom_active = 0;
        ASSERT(sp_step < 250);
      }

      ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_inner));
      ASSERT_EQ(C_ORM_OK, c_orm_query_free(sp_aq));
      c_orm_default_free(sp_big);
    }
  }

  PASS();
}
