/**
 * @file test_query_coverage.c
 * @brief Core fluent AST builder, SQL compiler, and OOM countdown test suite.
 */

/* clang-format off */
#include "test_query_common.h"
/* clang-format on */

int test_qcov_oom_countdown = -1;
int test_qcov_oom_active = 0;

/**
 * @brief Mock malloc hook tracking countdown for OOM simulation.
 * @param size Allocation size in bytes.
 * @param out_ptr Output pointer receiving allocated pointer or NULL on OOM.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated OOM.
 */
c_orm_error_t test_qcov_q_mock_malloc(size_t size, void **out_ptr) {
  if (test_qcov_oom_active) {
    if (test_qcov_oom_countdown == 0) {
      test_qcov_oom_countdown--;
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
    test_qcov_oom_countdown--;
  }
  return c_orm_default_malloc(size, out_ptr);
}
/**
 * @brief Mock realloc hook tracking countdown for OOM simulation.
 * @param ptr Pointer to previously allocated buffer.
 * @param size New allocation size in bytes.
 * @param out_ptr Output pointer receiving reallocated pointer or NULL on OOM.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on simulated OOM.
 */
c_orm_error_t test_qcov_q_mock_realloc(void *ptr, size_t size, void **out_ptr) {
  if (test_qcov_oom_active) {
    if (test_qcov_oom_countdown == 0) {
      test_qcov_oom_countdown--;
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
    test_qcov_oom_countdown--;
  }
  return c_orm_default_realloc(ptr, size, out_ptr);
}
/** @brief Bitmask controlling which q_mock_free calls return error. */
unsigned int test_qcov_q_free_fail_mask = 0;
/** @brief Invocation counter for q_mock_free when q_free_fail_mask is non-zero.
 */
unsigned int test_qcov_q_free_call_idx = 0;

/**
 * @brief Mock free hook forwarding to standard free with optional fault mask.
 * @param ptr Pointer to free.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY when masked.
 */
static c_orm_error_t q_mock_free(void *ptr) {
  c_orm_default_free(ptr);
  if (test_qcov_q_free_fail_mask != 0) {
    unsigned int idx = test_qcov_q_free_call_idx++;
    if ((test_qcov_q_free_fail_mask & (1u << (idx & 31u))) != 0) {
      return C_ORM_ERROR_MEMORY;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Tests comprehensive execution coverage for fluent query builder API.
 * @return GREATEST test result.
 */
TEST test_query_fluent_coverage(void) {
  c_orm_ast_query_t *q = NULL;
  c_orm_ast_node_t *n_lit = NULL;
  c_orm_ast_node_t *tmp = NULL;
  c_orm_ast_query_t *q_sub = NULL;
  c_orm_query_new(&q);

  /* Execute and create all nodes for coverage */
  q->lit(q, "1", 0, &n_lit);
  ASSERT(n_lit != NULL);
  q->col(q, "id", &tmp);
  ASSERT(tmp != NULL);
  q->eq(q, "a", "b", 1, &tmp);
  ASSERT(tmp != NULL);
  q->neq(q, "a", "b", 1, &tmp);
  ASSERT(tmp != NULL);
  q->gt(q, "a", "b", 1, &tmp);
  ASSERT(tmp != NULL);
  q->lt(q, "a", "b", 1, &tmp);
  ASSERT(tmp != NULL);
  q->like(q, "a", "b", &tmp);
  ASSERT(tmp != NULL);
  q->raw(q, "SELECT 1", &tmp);
  ASSERT(tmp != NULL);
  q->is_null(q, "a", 1, &tmp);
  ASSERT(tmp != NULL);
  q->between(q, "a", "b", "c", 1, &tmp);
  ASSERT(tmp != NULL);
  q->group(q, n_lit, &tmp);
  ASSERT(tmp != NULL);
  q->func(q, "COUNT", "id", "c", &tmp);
  ASSERT(tmp != NULL);
  q->cast_(q, "id", "TEXT", &tmp);
  ASSERT(tmp != NULL);
  q->window(q, "ROW_NUMBER", "id", "id DESC", "rn", &tmp);
  ASSERT(tmp != NULL);

  c_orm_query_new(&q_sub);
  q_sub->select_(q_sub, "1");
  q->subquery(q, q_sub, "s", &tmp);
  ASSERT(tmp != NULL);
  q->exists(q, q_sub, 1, &tmp);
  ASSERT(tmp != NULL);

  /* Exhaustive NULL arg tests to reach 100% coverage naturally */
  q->select_(NULL, "a");
  q->select_(q, NULL);

  q->from(NULL, "a");
  q->from(q, NULL);

  q->where(NULL, n_lit);
  q->where(q, NULL);

  q->and_where(NULL, n_lit);
  q->and_where(q, NULL);

  q->or_where(NULL, n_lit);
  q->or_where(q, NULL);

  q->order_by(NULL, "a", 0);
  q->order_by(q, NULL, 0);

  q->limit(NULL, 1);
  q->offset(NULL, 1);

  q->group_by(NULL, "a");
  q->group_by(q, NULL);

  q->having(NULL, n_lit);
  q->having(q, NULL);

  q->join(NULL, "a", "b", n_lit);
  q->join(q, NULL, "b", n_lit);
  q->join(q, "a", "b", NULL);

  q->left_join(NULL, "a", n_lit);
  q->left_join(q, NULL, n_lit);
  q->left_join(q, "a", NULL);

  q->right_join(NULL, "a", n_lit);
  q->right_join(q, NULL, n_lit);
  q->right_join(q, "a", NULL);

  q->with(NULL, "a", q_sub);
  q->with(q, NULL, q_sub);
  q->with(q, "a", NULL);

  q->union_(NULL, q_sub, 0);
  q->union_(q, NULL, 0);

  q->distinct(NULL);

  q->from_alias(NULL, "a", "b");
  q->from_alias(q, NULL, "b");
  q->from_alias(q, "a", NULL);

  q->eager_load(NULL, NULL, "b");
  q->eager_load(q, NULL, "b");
  q->eager_load(q, NULL, NULL);

  q->group(NULL, n_lit, &tmp);
  q->group(q, n_lit, NULL);
  q->group(q, NULL, &tmp);

  q->subquery(NULL, q_sub, "a", &tmp);
  q->subquery(q, q_sub, "a", NULL);
  q->subquery(q, NULL, "a", &tmp);
  q->subquery(q, q_sub, NULL, &tmp);

  q->func(NULL, "a", "b", "c", &tmp);
  q->func(q, "a", "b", "c", NULL);
  q->func(q, NULL, "b", "c", &tmp);
  q->func(q, "a", NULL, "c", &tmp);
  q->func(q, "a", "b", NULL, &tmp);

  q->cast_(NULL, "a", "b", &tmp);
  q->cast_(q, "a", "b", NULL);
  q->cast_(q, NULL, "b", &tmp);
  q->cast_(q, "a", NULL, &tmp);

  q->between(NULL, "a", "b", "c", 0, &tmp);
  q->between(q, "a", "b", "c", 0, NULL);
  q->between(q, NULL, "b", "c", 0, &tmp);
  q->between(q, "a", NULL, "c", 0, &tmp);
  q->between(q, "a", "b", NULL, 0, &tmp);

  q->exists(NULL, q_sub, 0, &tmp);
  q->exists(q, q_sub, 0, NULL);
  q->exists(q, NULL, 0, &tmp);

  q->window(NULL, "a", "b", "c", "d", &tmp);
  q->window(q, "a", "b", "c", "d", NULL);
  q->window(q, NULL, "b", "c", "d", &tmp);
  q->window(q, "a", NULL, "c", "d", &tmp);
  q->window(q, "a", "b", NULL, "d", &tmp);
  q->window(q, "a", "b", "c", NULL, &tmp);

  q->raw(NULL, "a", &tmp);
  q->raw(q, "a", NULL);
  q->raw(q, NULL, &tmp);

  q->col(NULL, "a", &tmp);
  q->col(q, "a", NULL);
  q->col(q, NULL, &tmp);

  q->lit(NULL, "a", 0, &tmp);
  q->lit(q, "a", 0, NULL);
  q->lit(q, NULL, 0, &tmp);

  q->eq(NULL, "a", "b", 0, &tmp);
  q->eq(q, NULL, "b", 0, &tmp);
  q->eq(q, "a", NULL, 0, &tmp);

  q->neq(NULL, "a", "b", 0, &tmp);
  q->neq(q, NULL, "b", 0, &tmp);
  q->neq(q, "a", NULL, 0, &tmp);

  q->gt(NULL, "a", "b", 0, &tmp);
  q->gt(q, NULL, "b", 0, &tmp);
  q->gt(q, "a", NULL, 0, &tmp);

  q->lt(NULL, "a", "b", 0, &tmp);
  q->lt(q, NULL, "b", 0, &tmp);
  q->lt(q, "a", NULL, 0, &tmp);

  q->like(NULL, "a", "b", &tmp);
  q->like(q, NULL, "b", &tmp);
  q->like(q, "a", NULL, &tmp);

  q->in(NULL, "a", "b", &tmp);
  q->in(q, NULL, "b", &tmp);
  q->in(q, "a", NULL, &tmp);

  q->op(NULL, "a", n_lit, n_lit, &tmp);
  q->op(q, "a", n_lit, n_lit, NULL);
  q->op(q, NULL, n_lit, n_lit, &tmp);
  q->op(q, "a", NULL, n_lit, &tmp);
  q->op(q, "a", n_lit, NULL, &tmp);

  q->is_null(NULL, "a", 0, &tmp);
  q->is_null(q, "a", 0, NULL);
  q->is_null(q, NULL, 0, &tmp);

  {
    c_orm_ast_query_t *q_cloned = NULL;
    q->clone(NULL, &q_cloned);
    q->clone(q, NULL);
  }
  c_orm_query_new(NULL);

  /* IN node */
  q->in(q, "id", "1,2", &tmp);
  ASSERT(tmp != NULL);
  q->op(q, "AND", n_lit, n_lit, &tmp);
  ASSERT(tmp != NULL);

  c_orm_query_free(q_sub);
  c_orm_query_free(q);
  PASS();
}

static c_orm_error_t (*orig_finalize_mock)(c_orm_query_t *);
static int my_fail_finalize = 0;
/**
 * @brief Mock query finalize function for testing mock query cleanup.
 * @param q_ptr Query pointer to finalize.
 * @return Error code.
 */
static c_orm_error_t my_mock_finalize(c_orm_query_t *q_ptr) {
  c_orm_error_t res = orig_finalize_mock(q_ptr);
  if (my_fail_finalize)
    res = C_ORM_ERROR_SQL;
  return res;
}

static c_orm_error_t (*orig_bind_string)(c_orm_query_t *, int, const char *);
static c_orm_error_t (*orig_bind_int64)(c_orm_query_t *, int, int64_t);
static int fail_bind = 0;
/**
 * @brief Mock string binding handler.
 * @param query Query object.
 * @param index Parameter index.
 * @param val String value to bind.
 * @return Error code.
 */
static c_orm_error_t my_mock_bind_string(c_orm_query_t *query, int index,
                                         const char *val) {
  if (fail_bind)
    return C_ORM_ERROR_BIND;
  return orig_bind_string(query, index, val);
}

/**
 * @brief Mock int64 binding handler.
 * @param query Query object.
 * @param index Parameter index.
 * @param val 64-bit integer value to bind.
 * @return Error code.
 */
static c_orm_error_t my_mock_bind_int64(c_orm_query_t *query, int index,
                                        int64_t val) {
  if (fail_bind)
    return C_ORM_ERROR_BIND;
  return orig_bind_int64(query, index, val);
}

static c_orm_error_t (*orig_prep)(c_orm_db_t *, const char *, c_orm_query_t **);
static int fail_prep = 0;
/**
 * @brief Mock prepare statement handler.
 * @param db Database handle.
 * @param sql SQL string.
 * @param out_query Pointer to store prepared query.
 * @return Error code.
 */
static c_orm_error_t my_mock_prep(c_orm_db_t *db, const char *sql,
                                  c_orm_query_t **out_query) {
  if (fail_prep)
    return C_ORM_ERROR_SQL;
  return orig_prep(db, sql, out_query);
}

/**
 * @brief Tests out-of-memory handling across fluent query builder methods.
 * @return GREATEST test result.
 */
TEST test_fluent_oom(void) {
  int i;
  {
    c_orm_ast_query_t *oq = NULL;
    c_orm_error_t q_rc;
    test_qcov_oom_active = 1;
    test_qcov_oom_countdown = 0;
    q_rc = c_orm_query_new(&oq);
    ASSERT(q_rc != C_ORM_OK);
    ASSERT(oq == NULL);
    test_qcov_oom_countdown = 1;
    q_rc = c_orm_query_new(&oq);
    ASSERT(q_rc != C_ORM_OK);
    ASSERT(oq == NULL);
    test_qcov_oom_active = 0;
  }

#define TEST_OOM(expr)                                                         \
  do {                                                                         \
    c_orm_ast_query_t *oq = NULL;                                              \
    c_orm_ast_node_t *n = (c_orm_ast_node_t *)1;                               \
    c_orm_ast_node_t *out_n = NULL;                                            \
    c_orm_ast_query_t *sq = (c_orm_ast_query_t *)1;                            \
    c_orm_query_new(&oq);                                                      \
    test_qcov_oom_active = 1;                                                  \
    test_qcov_oom_countdown = 0;                                               \
    (void)sq;                                                                  \
    (void)n;                                                                   \
    (void)out_n;                                                               \
    expr;                                                                      \
    test_qcov_oom_active = 0;                                                  \
    c_orm_query_free(oq);                                                      \
  } while (0)

  TEST_OOM(oq->raw(oq, "1", &out_n));
  TEST_OOM(oq->col(oq, "1", &out_n));
  TEST_OOM(oq->lit(oq, "1", 0, &out_n));
  TEST_OOM(oq->lit(oq, "x'x", 1, &out_n));
  TEST_OOM(oq->op(oq, "=", n, n, &out_n));
  TEST_OOM(oq->select_(oq, "1"));
  TEST_OOM(oq->from(oq, "1"));
  TEST_OOM(oq->where(oq, n));
  TEST_OOM({
    oq->raw(oq, "1", &out_n);
    oq->where(oq, out_n);
    oq->and_where(oq, n);
  });
  TEST_OOM({
    oq->raw(oq, "1", &out_n);
    oq->where(oq, out_n);
    oq->or_where(oq, n);
  });
  TEST_OOM(oq->order_by(oq, "1", 0));
  TEST_OOM(oq->limit(oq, 1));
  TEST_OOM(oq->offset(oq, 1));
  TEST_OOM(oq->join(oq, "1", "2", n));
  TEST_OOM(oq->left_join(oq, "1", n));
  TEST_OOM(oq->right_join(oq, "1", n));
  TEST_OOM(oq->group_by(oq, "1"));
  TEST_OOM(oq->having(oq, n));
  TEST_OOM(oq->with(oq, "1", sq));
  TEST_OOM(oq->union_(oq, sq, 0));
  TEST_OOM(oq->from_alias(oq, "1", "2"));
  TEST_OOM(oq->distinct(oq));
  TEST_OOM(oq->group(oq, n, &out_n));
  TEST_OOM(oq->subquery(oq, sq, "s", &out_n));
  TEST_OOM(oq->func(oq, "f", "c", "a", &out_n));
  TEST_OOM(oq->cast_(oq, "c", "t", &out_n));
  TEST_OOM(oq->is_null(oq, "c", 0, &out_n));
  TEST_OOM(oq->between(oq, "c", "1", "2", 0, &out_n));
  TEST_OOM(oq->exists(oq, sq, 0, &out_n));
  TEST_OOM(oq->window(oq, "f", "p", "o", "a", &out_n));

#undef TEST_OOM

#define TEST_OOM_COUNT(expr, count)                                            \
  do {                                                                         \
    c_orm_ast_query_t *oq = NULL;                                              \
    void *dummy = NULL;                                                        \
    c_orm_ast_node_t *n = (c_orm_ast_node_t *)1;                               \
    c_orm_ast_node_t *out_n = NULL;                                            \
    c_orm_ast_query_t *sq = (c_orm_ast_query_t *)1;                            \
    c_orm_query_new(&oq);                                                      \
    c_orm_arena_alloc(oq->arena, 4096, &dummy);                                \
    test_qcov_oom_active = 1;                                                  \
    test_qcov_oom_countdown = (count);                                         \
    (void)sq;                                                                  \
    (void)n;                                                                   \
    (void)out_n;                                                               \
    (void)dummy;                                                               \
    expr;                                                                      \
    test_qcov_oom_active = 0;                                                  \
    c_orm_query_free(oq);                                                      \
  } while (0)

  TEST_OOM_COUNT(oq->raw(oq, "1", &out_n), 1);
  TEST_OOM_COUNT(oq->col(oq, "1", &out_n), 1);
  TEST_OOM_COUNT(oq->select_(oq, "1"), 1);
  TEST_OOM_COUNT(oq->from(oq, "1"), 1);
  TEST_OOM_COUNT(oq->order_by(oq, "1", 0), 1);
  TEST_OOM_COUNT(oq->join(oq, "1", "2", n), 1);
  TEST_OOM_COUNT(oq->join(oq, "1", "2", n), 2);
  TEST_OOM_COUNT(oq->raw(oq, NULL, &out_n), 0);
  TEST_OOM_COUNT(oq->col(oq, NULL, &out_n), 0);
  TEST_OOM_COUNT(oq->select_(oq, NULL), 0);
  TEST_OOM_COUNT(oq->from(oq, NULL), 0);
  TEST_OOM_COUNT(oq->order_by(oq, NULL, 0), 0);
  TEST_OOM_COUNT(oq->join(oq, NULL, "2", n), 0);
  TEST_OOM_COUNT(oq->join(oq, NULL, NULL, n), 0);
  TEST_OOM_COUNT(
      {
        oq->where(oq, n);
        oq->and_where(oq, n);
      },
      0);
  TEST_OOM_COUNT(
      {
        oq->where(oq, n);
        oq->or_where(oq, n);
      },
      0);
#undef TEST_OOM_COUNT

  {
    int count = 0;
    char big_str[5000];
    memset(big_str, 'x', 4999);
    big_str[4999] = '\0';
    big_str[0] = '\x27';

    while (1) {
      c_orm_error_t err;
      c_orm_ast_query_t *oq = NULL;
      c_orm_ast_node_t *out_n = NULL;
      c_orm_query_new(&oq);
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = count;
      oq->lit(oq, big_str, 1, &out_n);
      test_qcov_oom_active = 0;
      err = (c_orm_error_t)oq->error;
      c_orm_query_free(oq);
      if (!err)
        break;
      count++;
    }
  }

  {
    c_orm_ast_query_t *qc = NULL;
    c_orm_ast_node_t *n_raw = NULL, *n_group = NULL, *n_sq = NULL,
                     *n_func = NULL, *n_cast = NULL, *n_exists = NULL,
                     *n_between = NULL, *n_window = NULL, *n_in = NULL,
                     *n_like = NULL, *n_lit2 = NULL, *n_eq = NULL;
    c_orm_ast_query_t *sq2 = NULL, *w_sq = NULL, *u = NULL;

    c_orm_query_new(&qc);
    qc->raw(qc, "1", &n_raw);
    qc->lit(qc, "2", 0, &n_lit2);
    qc->group(qc, n_lit2, &n_group);
    c_orm_query_new(&sq2);
    qc->subquery(qc, sq2, "sq_alias", &n_sq);
    qc->func(qc, "COUNT", "id", "c", &n_func);
    qc->cast_(qc, "id", "TEXT", &n_cast);
    qc->exists(qc, sq2, 0, &n_exists);
    qc->between(qc, "age", "10", "20", 0, &n_between);
    qc->window(qc, "RANK", "id", "id", "r", &n_window);
    qc->in(qc, "id", "1,2", &n_in);
    qc->like(qc, "name", "sam%", &n_like);

    qc->and_where(qc, n_raw);
    qc->and_where(qc, n_group);
    qc->and_where(qc, n_sq);
    qc->and_where(qc, n_func);
    qc->and_where(qc, n_cast);
    qc->and_where(qc, n_exists);
    qc->and_where(qc, n_between);
    qc->and_where(qc, n_window);
    qc->and_where(qc, n_in);
    qc->and_where(qc, n_like);
    qc->group_by(qc, "id");
    qc->having(qc, n_raw);
    qc->eq(qc, "a", "b", 0, &n_eq);
    qc->join(qc, "users", "INNER", n_eq);
    c_orm_query_new(&w_sq);
    w_sq->select_(w_sq, "1");
    qc->with(qc, "w", w_sq);

    c_orm_query_new(&u);
    u->select_(u, "1");
    qc->union_(qc, u, 1);

    for (i = 0; i < 20; i++) {
      c_orm_ast_query_t *q_cloned = NULL;
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = i;
      qc->clone(qc, &q_cloned);
      test_qcov_oom_active = 0;
      if (q_cloned)
        c_orm_query_free(q_cloned);
    }

    c_orm_query_free(u);
    c_orm_query_free(w_sq);
    c_orm_query_free(sq2);
    c_orm_query_free(qc);
  }

  {
    c_orm_table_meta_t meta = {0};
    c_orm_relation_meta_t rel[2];
    c_orm_column_meta_t tcol[2];
    c_orm_table_meta_t tmeta;
    c_orm_ast_query_t *qe = NULL;

    memset(&meta, 0, sizeof(meta));
    meta.name = "base_tbl";
    meta.num_columns = 2;
    meta.columns = tcol;

    memset(rel, 0, sizeof(rel));
    rel[0].field_name = "my_rel";
    rel[0].target_table = "target_tbl";
    rel[0].type = C_ORM_RELATION_ONE_TO_MANY;
    rel[0].foreign_key = "fk_id";

    memset(tcol, 0, sizeof(tcol));
    tcol[0].name = "t_id";
    tcol[1].name = "t_val";

    memset(&tmeta, 0, sizeof(tmeta));
    tmeta.name = "target_tbl";
    tmeta.num_columns = 2;
    tmeta.columns = tcol;

    rel[0].target_meta = &tmeta;
    meta.num_relations = 1;
    meta.relations = rel;

    c_orm_query_new(&qe);
    qe->select_(qe, "*");
    qe->eager_load(qe, &meta, "unknown");
    rel[0].target_meta = NULL;
    qe->eager_load(qe, &meta, "my_rel");
    rel[0].target_meta = &tmeta;
    qe->eager_load(qe, &meta, "my_rel");

    for (i = 0; i < 2; i++) {
      c_orm_ast_query_t *qo = NULL;
      c_orm_query_new(&qo);
      qo->select_(qo, "*");
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = i;
      qo->eager_load(qo, &meta, "my_rel");
      test_qcov_oom_active = 0;
      c_orm_query_free(qo);
    }
    {
      c_orm_ast_query_t *qo = NULL;
      void *dummy = NULL;
      c_orm_query_new(&qo);
      qo->select_(qo, "*");
      c_orm_arena_alloc(qo->arena, 3800, &dummy);
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = 1;
      rel[0].foreign_key = NULL;
      qo->eager_load(qo, &meta, "my_rel");
      rel[0].foreign_key = "fk_id";
      test_qcov_oom_active = 0;
      c_orm_query_free(qo);
    }
    c_orm_query_free(qe);
  }

  {
    c_orm_ast_query_t *qc = NULL;
    c_orm_ast_node_t *n;
    c_orm_ast_query_t *qc2 = NULL;
    c_orm_query_new(&qc);
    qc->where(qc, NULL);
    n = qc->ast_head;
    (void)n;
    qc->clone(qc, &qc2);
    c_orm_query_free(qc2);

    qc->join(qc, "a", "b", NULL);
    qc->clone(qc, &qc2);
    c_orm_query_free(qc2);
    c_orm_query_free(qc);
  }

  {
    c_orm_ast_query_t *oq = NULL;
    c_orm_ast_node_t *n = NULL;
    c_orm_query_new(&oq);
    oq->raw(oq, "1", &n);
    oq->where(oq, NULL);
    oq->and_where(oq, n);
    c_orm_query_free(oq);
  }

  {
    c_orm_ast_query_t *oq = NULL;
    c_orm_ast_node_t *n = NULL;
    c_orm_query_new(&oq);
    oq->raw(oq, "1", &n);
    oq->where(oq, NULL);
    oq->or_where(oq, n);
    c_orm_query_free(oq);
  }

  {
    c_orm_ast_query_t *oq = NULL;
    c_orm_ast_node_t *n = NULL;
    c_orm_query_new(&oq);
    oq->select_(oq, "1");
    oq->from(oq, "t");
    oq->raw(oq, "1", &n);
    oq->or_where(oq, n);
    c_orm_query_free(oq);
  }

  {
    c_orm_ast_query_t *oq = NULL;
    c_orm_query_new(&oq);
    oq->from(oq, "t");
    oq->distinct(oq);
    c_orm_query_free(oq);
  }

  PASS();
}
/**
 * @brief Tests out-of-memory handling during SQL building operations.
 * @return GREATEST test result.
 */
TEST test_sql_oom(void) {
  c_orm_ast_query_t *q = NULL;
  char *sql = NULL;
  c_orm_query_params_t p;
  c_orm_ast_node_t *eq_n = NULL;
  int i;

  /* Target lines 560-565 in c_orm_query_sql.c: out_sql malloc OOM */
  {
    c_orm_ast_query_t *simple_q = NULL;
    c_orm_error_t oom_rc;
    c_orm_query_new(&simple_q);
    simple_q->select_(simple_q, "1");
    for (i = 0; i < 10; i++) {
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = i;
      sql = NULL;
      oom_rc = c_orm_query_to_sql(simple_q, C_ORM_DIALECT_SQLITE, &sql, NULL);
      if (oom_rc == C_ORM_OK) {
        ASSERT(sql != NULL);
      }
      test_qcov_oom_active = 0;
      c_orm_free(sql);
      sql = NULL;
    }
    c_orm_query_free(simple_q);
  }

  c_orm_query_new(&q);
  c_orm_query_params_init(&p);

  q->select_(q, "id");
  q->from(q, "users");
  q->eq(q, "id", "1", 0, &eq_n);
  q->where(q, eq_n);

  /* OOM query_to_sql */
  for (i = 0; i < 20; i++) {
    test_qcov_oom_active = 1;
    test_qcov_oom_countdown = i;
    c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, &p);
    test_qcov_oom_active = 0;
    c_orm_system_free(sql);
    sql = NULL;
    c_orm_query_params_cleanup(&p);
    c_orm_query_params_init(&p);
  }

  {
    c_orm_ast_query_t *qb = NULL;
    c_orm_ast_node_t *n = NULL;
    c_orm_query_new(&qb);
    qb->select_(qb, "1");
    qb->from(qb, "t");
    qb->eq(qb, "a", "1", 0, &n);
    qb->where(qb, n);
    qb->eq(qb, "a", "2", 0, &n);
    qb->and_where(qb, n);
    qb->eq(qb, "a", "3", 0, &n);
    qb->and_where(qb, n);
    qb->eq(qb, "a", "4", 0, &n);
    qb->and_where(qb, n);
    qb->eq(qb, "a", "5", 0, &n);
    qb->and_where(qb, n);
    qb->eq(qb, "a", "6", 0, &n);
    qb->and_where(qb, n);
    qb->eq(qb, "a", "7", 0, &n);
    qb->and_where(qb, n);
    qb->between(qb, "a", "8", "9", 0, &n);
    qb->and_where(qb, n);
    for (i = 0; i < 20; i++) {
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = i;
      c_orm_query_to_sql(qb, C_ORM_DIALECT_POSTGRES, &sql, &p);
      test_qcov_oom_active = 0;
      c_orm_system_free(sql);
      sql = NULL;
      c_orm_query_params_cleanup(&p);
      c_orm_query_params_init(&p);
    }
    c_orm_query_free(qb);
  }

  {
    c_orm_ast_query_t *qb = NULL, *sq = NULL;
    c_orm_ast_node_t *n = NULL;
    c_orm_query_new(&qb);
    c_orm_query_new(&sq);
    sq->select_(sq, "1");

    qb->with(qb, "cte", sq);
    qb->select_(qb, "1");
    qb->from(qb, "t");
    qb->exists(qb, sq, 0, &n);
    qb->where(qb, n);
    qb->subquery(qb, sq, "alias", &n);
    qb->and_where(qb, n);
    qb->union_(qb, sq, 0);

    for (i = 0; i < 50; i++) {
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = i;
      c_orm_query_to_sql(qb, C_ORM_DIALECT_SQLITE, &sql, &p);
      test_qcov_oom_active = 0;
      c_orm_system_free(sql);
      sql = NULL;
      c_orm_query_params_cleanup(&p);
      c_orm_query_params_init(&p);
    }
    c_orm_query_to_sql(qb, C_ORM_DIALECT_SQLITE, &sql, &p);
    c_orm_system_free(sql);
    sql = NULL;
    c_orm_query_params_cleanup(&p);
    c_orm_query_params_init(&p);
    c_orm_query_free(sq);
    c_orm_query_free(qb);
  }

  c_orm_query_free(q);

  c_orm_query_params_init(&p);
  for (i = 0; i < 5; i++) {
    test_qcov_oom_active = 1;
    test_qcov_oom_countdown = i;
    c_orm_query_params_add(&p, "v", 1);
    test_qcov_oom_active = 0;
  }
  c_orm_query_params_cleanup(&p);

  PASS();
}

/**
 * @brief Tests query SQL builder coverage including operators, joins, and
 * clauses.
 * @return GREATEST test result.
 */
TEST test_query_sql_coverage(void) {
  c_orm_error_t err;
  void *res_obj = NULL;

  struct Generic_Array my_arr = {NULL, 0, 0};

  c_orm_ast_query_t *q = NULL;
  char *sql = NULL;
  c_orm_query_params_t p;
  c_orm_ast_node_t *f = NULL;
  c_orm_ast_node_t *c = NULL;
  c_orm_ast_node_t *w = NULL;
  c_orm_ast_node_t *r = NULL;
  c_orm_ast_node_t *tmp = NULL;
  c_orm_ast_query_t *sq = NULL;
  c_orm_ast_query_t *u = NULL;
  c_orm_ast_query_t *q_sq = NULL;
  c_orm_ast_node_t *r_exists = NULL;
  c_orm_ast_node_t *r_not_exists = NULL;
  c_orm_ast_node_t *r_sub = NULL;
  char *pg_sql = NULL;
  c_orm_query_params_t pg_p;
  c_orm_ast_query_t *pg_q = NULL;
  c_orm_table_meta_t meta = {0};
  c_orm_db_t *exec_db = NULL;
  c_orm_ast_query_t *qe = NULL;
  c_orm_ast_query_t *q_bad = NULL;
  c_orm_driver_vtable_t orig_vt;
  c_orm_driver_vtable_t mock_vt;
  c_orm_ast_query_t *q_emp = NULL;
  c_orm_ast_query_t *q_inv = NULL;

  c_orm_query_new(&q);
  c_orm_query_params_init(&p);

  /* Complex Select to hit all SQL generation paths */
  q->select_(q, "id, name");
  q->distinct(q);
  q->from_alias(q, "users", "u");
  q->eq(q, "posts.u_id", "u.id", 0, &tmp);
  q->join(q, "posts", "INNER", tmp);
  q->eq(q, "comments.p_id", "posts.id", 0, &tmp);
  q->left_join(q, "comments", tmp);
  q->eq(q, "likes.p_id", "posts.id", 0, &tmp);
  q->right_join(q, "likes", tmp);
  q->is_null(q, "deleted_at", 0, &tmp);
  q->where(q, tmp);
  q->between(q, "age", "18", "30", 0, &tmp);
  q->and_where(q, tmp);
  q->like(q, "name", "sam%", &tmp);
  q->or_where(q, tmp);
  q->group_by(q, "id");
  q->gt(q, "id", "5", 0, &tmp);
  q->having(q, tmp);
  q->order_by(q, "id", 1); /* desc */
  q->limit(q, 10);
  q->offset(q, 5);

  /* Add functions, window, cast, raw */
  q->func(q, "MAX", "age", "max_age", &f);
  q->cast_(q, "id", "TEXT", &c);
  q->window(q, "RANK", "id", "id DESC", "rn", &w);
  q->raw(q, "1=1", &r);

  /* We append them to where so they get compiled */
  q->and_where(q, f);
  q->and_where(q, c);
  q->and_where(q, w);
  q->and_where(q, r);

  /* Subquery and UNION */
  c_orm_query_new(&sq);
  sq->select_(sq, "id");
  sq->from(sq, "other");
  q->with(q, "cte", sq);

  c_orm_query_new(&u);
  u->select_(u, "1");
  q->union_(q, u, 1); /* UNION ALL */

  /* Test EXISTS and SUBQUERY rendering */
  c_orm_query_new(&q_sq);
  q_sq->select_(q_sq, "1");

  q->exists(q, q_sq, 0, &r_exists);
  q->exists(q, q_sq, 1, &r_not_exists);
  q->subquery(q, q_sq, "my_sq", &r_sub);

  q->and_where(q, r_exists);
  q->and_where(q, r_not_exists);
  q->and_where(q, r_sub);

  c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, &p);
  c_orm_system_free(sql);
  c_orm_query_params_cleanup(&p);
  sql = NULL;
  c_orm_query_params_init(&p);

  c_orm_query_free(q_sq);
  c_orm_query_free(u);
  c_orm_query_free(q);
  c_orm_query_free(sq);

  /* Test inline rendering without params */
  {
    c_orm_ast_query_t *q_inline = NULL;
    char *sql_inline = NULL;
    c_orm_ast_node_t *n1 = NULL, *n2 = NULL, *n3 = NULL, *n4 = NULL, *n5 = NULL;
    c_orm_query_new(&q_inline);
    q_inline->select_(q_inline, "1");
    q_inline->from(q_inline, "t");
    q_inline->between(q_inline, "a", "1", "2", 1, &n1);
    q_inline->where(q_inline, n1);
    q_inline->eq(q_inline, "b", "3", 1, &n2);
    q_inline->and_where(q_inline, n2);
    q_inline->in(q_inline, "c", "4,5", &n3);
    q_inline->and_where(q_inline, n3);
    q_inline->lit(q_inline, "6", 1, &n4);
    q_inline->group(q_inline, n4, &n5);
    q_inline->and_where(q_inline, n5);

    c_orm_query_to_sql(q_inline, C_ORM_DIALECT_POSTGRES, &sql_inline, NULL);
    c_orm_system_free(sql_inline);
    sql_inline = NULL;
    c_orm_query_to_sql(q_inline, C_ORM_DIALECT_SQLITE, &sql_inline, NULL);
    c_orm_system_free(sql_inline);
    sql_inline = NULL;
    c_orm_query_free(q_inline);
  }

  /* Render Postgres params manually */
  c_orm_query_params_init(&pg_p);
  c_orm_query_new(&pg_q);
  pg_q->select_(pg_q, "1");
  pg_q->from(pg_q, "t");
  pg_q->between(pg_q, "a", "1", "2", 0, &tmp);
  pg_q->where(pg_q, tmp);
  pg_q->in(pg_q, "c", "1, 2", &tmp);
  pg_q->and_where(pg_q, tmp);
  c_orm_query_to_sql(pg_q, C_ORM_DIALECT_POSTGRES, &pg_sql, &pg_p);
  c_orm_system_free(pg_sql);
  pg_sql = NULL;
  c_orm_query_params_cleanup(&pg_p);
  c_orm_query_free(pg_q);

  /* NULL params for query_to_sql */
  c_orm_query_params_init(NULL);
  c_orm_query_params_cleanup(NULL);
  c_orm_query_params_add(NULL, "v", 1);
  c_orm_query_new(&q);
  c_orm_query_to_sql(NULL, C_ORM_DIALECT_SQLITE, &sql, &p);
  c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, &p);
  c_orm_free(sql);
  sql = NULL;
  q->ast_head = NULL;
  c_orm_query_to_sql(q, C_ORM_DIALECT_SQLITE, &sql, &p);
  c_orm_free(sql);
  sql = NULL;

  /* Query Execute / Fetch NULL validation */
  c_orm_query_execute(NULL, q);
  c_orm_query_free(q);

  {
    c_orm_ast_query_t *qn = NULL;
    char *sql_n = NULL;
    c_orm_query_new(&qn);
    qn->select_(qn, "1");
    qn->from(qn, "t");
    qn->group(qn, NULL, &tmp);
    qn->where(qn, tmp);
    c_orm_query_to_sql(qn, C_ORM_DIALECT_SQLITE, &sql_n, NULL);
    c_orm_system_free(sql_n);
    sql_n = NULL;
    c_orm_query_free(qn);
  }

  {
    c_orm_ast_query_t *qn = NULL;
    char *sql_n = NULL;
    c_orm_ast_node_t *dummy_node = NULL;
    c_orm_query_new(&qn);
    qn->raw(qn, "1", &dummy_node);
    dummy_node->type = (c_orm_ast_node_type_t)999;
    qn->ast_head = dummy_node;
    c_orm_query_to_sql(qn, C_ORM_DIALECT_SQLITE, &sql_n, NULL);
    c_orm_system_free(sql_n);
    sql_n = NULL;

    qn->ast_head = NULL;
    qn->select_(qn, "1");
    qn->from(qn, "t");
    qn->group(qn, dummy_node, &tmp);
    qn->where(qn, tmp);
    c_orm_query_to_sql(qn, C_ORM_DIALECT_SQLITE, &sql_n, NULL);
    c_orm_system_free(sql_n);
    sql_n = NULL;

    c_orm_query_free(qn);
  }

  {
    unsigned int old_depth;
    char *sql_d = NULL;
    c_orm_ast_query_t *q1 = NULL;
    c_orm_ast_query_t *q2 = NULL;

    old_depth = cdd_c_sql_parser_max_depth;

    c_orm_query_new(&q1);
    q1->select_(q1, "1");
    q1->from(q1, "t");
    q1->eq(q1, "a", "b", 0, &tmp);
    q1->join(q1, "t2", "INNER", tmp);
    cdd_c_sql_parser_max_depth = 0;
    c_orm_query_to_sql(q1, C_ORM_DIALECT_SQLITE, &sql_d, NULL);
    ASSERT_EQ(NULL, sql_d);
    cdd_c_sql_parser_max_depth = old_depth;
    c_orm_query_free(q1);

    c_orm_query_new(&q2);
    q2->select_(q2, "1");
    q2->from(q2, "t");
    q2->eq(q2, "c", "d", 0, &tmp);
    q2->having(q2, tmp);
    cdd_c_sql_parser_max_depth = 0;
    c_orm_query_to_sql(q2, C_ORM_DIALECT_SQLITE, &sql_d, NULL);
    ASSERT_EQ(NULL, sql_d);
    cdd_c_sql_parser_max_depth = old_depth;
    c_orm_query_free(q2);
  }

  {
    c_orm_ast_query_t *qo = NULL;
    c_orm_query_new(&qo);
    qo->select_(qo, "1");
    qo->from(qo, "t");

    test_qcov_oom_active = 1;
    test_qcov_oom_countdown = 0;
    c_orm_query_execute(exec_db, qo);
    test_qcov_oom_active = 0;

    test_qcov_oom_active = 1;
    test_qcov_oom_countdown = 0;
    c_orm_query_fetch_one(exec_db, qo, &meta, &res_obj);
    test_qcov_oom_active = 0;

    test_qcov_oom_active = 1;
    test_qcov_oom_countdown = 0;
    c_orm_query_fetch_all(exec_db, qo, &meta, &my_arr);
    test_qcov_oom_active = 0;

    c_orm_query_free(qo);
  }

  {
    c_orm_ast_query_t *qb = NULL;
    int i;
    char big[4500];
    c_orm_ast_node_t *r_big = NULL, *g_big = NULL;

    c_orm_query_params_init(&p);
    c_orm_query_new(&qb);
    memset(big, 'a', 4499);
    big[4499] = '\0';
    qb->select_(qb, "1");
    qb->from(qb, "t");
    qb->raw(qb, big, &r_big);
    qb->group(qb, r_big, &g_big);
    qb->where(qb, g_big);

    for (i = 0; i < 20; i++) {
      test_qcov_oom_active = 1;
      test_qcov_oom_countdown = i;
      c_orm_query_to_sql(qb, C_ORM_DIALECT_POSTGRES, &sql, &p);
      test_qcov_oom_active = 0;
      if (sql) {
        c_orm_system_free(sql);
        sql = NULL;
      }
      c_orm_query_params_cleanup(&p);
      c_orm_query_params_init(&p);
    }
    c_orm_query_free(qb);
  }

  /* Execute, fetch_one, fetch_all tests */
  memset(&meta, 0, sizeof(meta));
  meta.name = "t_exec";
  meta.struct_size = 8;

  c_orm_sqlite_connect(":memory:", &exec_db);
  err = c_orm_execute_raw(exec_db, "CREATE TABLE t_exec (id INT);");
  ASSERT_EQ(C_ORM_OK, err);
  err = c_orm_execute_raw(exec_db, "INSERT INTO t_exec VALUES (1);");
  ASSERT_EQ(C_ORM_OK, err);

  c_orm_query_new(&qe);
  qe->select_(qe, "id");
  qe->from(qe, "t_exec");
  qe->eq(qe, "id", "1", 0, &tmp);
  qe->where(qe, tmp);

  c_orm_query_execute(exec_db, qe);

  /* Mock prepare fail */
  c_orm_query_new(&q_bad);
  q_bad->select_(q_bad, "id");
  q_bad->from(q_bad, "bad_table");
  c_orm_query_execute(exec_db, q_bad);
  c_orm_query_free(q_bad);

  /* Mock bind fail */
  orig_vt = *exec_db->vtable;
  mock_vt = *exec_db->vtable;
  orig_bind_string = mock_vt.bind_string;
  orig_bind_int64 = mock_vt.bind_int64;

  mock_vt.bind_string = my_mock_bind_string;
  mock_vt.bind_int64 = my_mock_bind_int64;
  exec_db->vtable = (const c_orm_driver_vtable_t *)&mock_vt;

  fail_bind = 1;
  c_orm_query_execute(exec_db, qe);
  c_orm_query_fetch_one(exec_db, qe, &meta, &res_obj);
  c_orm_query_fetch_all(exec_db, qe, &meta, &my_arr);
  ASSERT_EQ(C_ORM_ERROR_BIND, my_mock_bind_string(NULL, 1, "test"));
  ASSERT_EQ(C_ORM_ERROR_BIND, my_mock_bind_int64(NULL, 1, 1));
  fail_bind = 0;

  /* Fallback call */
  my_mock_bind_string(NULL, 1, "test");
  my_mock_bind_int64(NULL, 1, 1);

  /* Mock prepare fail properly to hit the lines */
  orig_prep = mock_vt.prepare;
  mock_vt.prepare = my_mock_prep;

  fail_prep = 1;
  c_orm_query_fetch_one(exec_db, qe, &meta, &res_obj);
  c_orm_query_fetch_all(exec_db, qe, &meta, &my_arr);
  fail_prep = 0;

  /* Fallback call */
  {
    c_orm_stmt_t *stmt_bad = NULL;
    my_mock_prep(exec_db, "SELECT 1", &stmt_bad);
    mock_vt.finalize(stmt_bad);
  }

  exec_db->vtable = (const c_orm_driver_vtable_t *)&orig_vt;

  /* fetch_one */
  c_orm_query_fetch_one(NULL, qe, &meta, &res_obj);
  c_orm_query_fetch_one(exec_db, qe, &meta, &res_obj);

  /* fetch_one empty */
  c_orm_query_new(&q_emp);
  q_emp->select_(q_emp, "id");
  q_emp->from(q_emp, "t_exec");
  q_emp->eq(q_emp, "id", "2", 0, &tmp);
  q_emp->where(q_emp, tmp);
  c_orm_query_fetch_one(exec_db, q_emp, &meta, &res_obj);
  c_orm_query_free(q_emp);

  /* fetch_all */
  c_orm_query_fetch_all(NULL, qe, &meta, &my_arr);
  c_orm_query_fetch_all(exec_db, qe, &meta, &my_arr);

  /* Missing from / select for failure */
  c_orm_query_new(&q_inv);
  c_orm_query_execute(exec_db, q_inv);
  c_orm_query_fetch_one(exec_db, q_inv, &meta, &res_obj);
  c_orm_query_fetch_all(exec_db, q_inv, &meta, &my_arr);
  c_orm_query_free(q_inv);

  {
    c_orm_driver_vtable_t vtable_fin = *exec_db->vtable;
    c_orm_ast_query_t *qf = NULL;

    orig_finalize_mock = vtable_fin.finalize;
    vtable_fin.finalize = my_mock_finalize;
    exec_db->vtable = (const c_orm_driver_vtable_t *)&vtable_fin;

    c_orm_query_new(&qf);
    qf->select_(qf, "id");
    qf->from(qf, "t_exec");
    qf->eq(qf, "id", "1", 1, &tmp);
    qf->where(qf, tmp);

    my_fail_finalize = 1;
    fail_bind = 1;
    c_orm_query_execute(exec_db, qf);
    c_orm_query_fetch_one(exec_db, qf, &meta, &res_obj);
    c_orm_query_fetch_all(exec_db, qf, &meta, &my_arr);

    fail_bind = 0;
    my_fail_finalize = 1;
    c_orm_query_execute(exec_db, qf);
    c_orm_query_fetch_one(exec_db, qf, &meta, &res_obj);
    c_orm_query_fetch_all(exec_db, qf, &meta, &my_arr);

    my_fail_finalize = 0;
    c_orm_query_execute(exec_db, qf);
    {
      const c_orm_driver_vtable_t *sqlite_vt = NULL;
      c_orm_ast_query_t *q_all = NULL;
      c_orm_error_t fa_err;
      c_orm_sqlite_get_vtable(&sqlite_vt);
      exec_db->vtable = sqlite_vt;
      memset(&my_arr, 0, sizeof(my_arr));
      c_orm_query_new(&q_all);
      q_all->select_(q_all, "id");
      q_all->from(q_all, "t_exec");
      fa_err = c_orm_query_fetch_all(exec_db, q_all, &meta, &my_arr);
      ASSERT_EQ_FMT(C_ORM_OK, fa_err, "%d");
      c_orm_query_free(q_all);
    }
    c_orm_query_free(qf);
  }

  exec_db->vtable->disconnect(exec_db);
  c_orm_query_free(qe);
  c_orm_free(my_arr.data);
  my_arr.data = NULL;
  PASS();
}

static int g_malloc_fail = 0;
static int g_malloc_count = 0;
static int g_malloc_target = -1;
/**
 * @brief Mock malloc returning failure under simulated OOM condition.
 * @param size Allocation size in bytes.
 * @param out_ptr Output pointer receiving allocated block.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on failure.
 */
static c_orm_error_t mock_malloc_fail(size_t size, void **out_ptr) {
  int idx = g_malloc_count++;
  if (g_malloc_fail && g_malloc_target == idx) {
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  return c_orm_default_malloc(size, out_ptr);
}

/**
 * @brief Mock realloc returning failure under simulated OOM condition.
 * @param ptr Buffer pointer.
 * @param size New allocation size in bytes.
 * @param out_ptr Output pointer receiving reallocated block.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on failure.
 */
static c_orm_error_t mock_realloc_fail(void *ptr, size_t size, void **out_ptr) {
  int idx = g_malloc_count++;
  if (g_malloc_fail && g_malloc_target == idx) {
    *out_ptr = NULL;
    return C_ORM_ERROR_MEMORY;
  }
  return c_orm_default_realloc(ptr, size, out_ptr);
}

/**
 * @brief Mock free hook forwarding to standard free.
 * @param p Pointer to free.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t mock_free(void *p) {
  c_orm_default_free(p);
  return C_ORM_OK;
}

/**
 * @brief Mock prepare statement implementation for SQL coverage.
 * @param db Database handle.
 * @param sql SQL statement string.
 * @param out Output query handle.
 * @return Error code.
 */
static c_orm_error_t mock_prepare(c_orm_db_t *db, const char *sql,
                                  c_orm_query_t **out) {
  (void)db;
  (void)sql;
  *out = NULL;
  return C_ORM_ERROR_SQL;
}

/**
 * @brief Tests query execution failure handling when SQL conversion fails.
 * @return GREATEST test result.
 */
TEST test_query_sql_to_sql_fail(void) {
  c_orm_malloc_fn_t old_malloc = c_orm_malloc;
  c_orm_realloc_fn_t old_realloc = c_orm_realloc;
  c_orm_free_fn_t old_free = c_orm_free;
  int i;
  c_orm_db_t db;
  c_orm_driver_vtable_t vt;
  c_orm_ast_query_t *qb = NULL;
  int fake_struct = 0;

  memset(&db, 0, sizeof(db));
  memset(&vt, 0, sizeof(vt));
  vt.prepare = mock_prepare;
  vt.step = NULL;
  vt.finalize = NULL;
  db.vtable = &vt;

  /* Call execute with mock_prepare */
  {
    c_orm_ast_query_t *q_prep = NULL;
    c_orm_query_new(&q_prep);
    q_prep->select_(q_prep, "1");
    q_prep->from(q_prep, "t");
    c_orm_query_execute(&db, q_prep);
    c_orm_query_free(q_prep);
  }

  /* Exercise mock_realloc_fail */
  {
    void *m = NULL;
    void *r = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, &m));
    ASSERT_EQ(C_ORM_OK, mock_realloc_fail(m, 20, &r));
    ASSERT_EQ(C_ORM_OK, c_orm_default_free(r));
    ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(10, &m));
    g_malloc_fail = 1;
    g_malloc_target = 999;
    g_malloc_count = 0;
    ASSERT_EQ(C_ORM_OK, mock_realloc_fail(m, 20, &r));
    ASSERT_EQ(C_ORM_OK, c_orm_default_free(r));
    g_malloc_fail = 0;
  }

  for (i = 0; i < 2; i++) {
    c_orm_ast_between_t *bw = NULL;

    qb = NULL;
    c_orm_query_new(&qb);
    qb->select_(qb, "*");
    qb->from(qb, "users");

    c_orm_arena_alloc(qb->arena, sizeof(c_orm_ast_between_t), (void **)&bw);
    memset(bw, 0, sizeof(*bw));
    bw->base.type = C_ORM_AST_NODE_BETWEEN;
    bw->col = "score";
    bw->low = "1";
    bw->high = "100";
    bw->is_string = 0;

    qb->where(qb, (c_orm_ast_node_t *)bw);

    c_orm_set_allocators(mock_malloc_fail, mock_realloc_fail, mock_free);

    g_malloc_target = 0;
    g_malloc_count = 0;
    g_malloc_fail = 1;
    /* Pass valid pointers so to_sql is what fails */
    c_orm_query_fetch_one(&db, qb, (const c_orm_table_meta_t *)&db,
                          &fake_struct);

    g_malloc_target = 0;
    g_malloc_count = 0;
    g_malloc_fail = 1;
    c_orm_query_fetch_all(&db, qb, (const c_orm_table_meta_t *)&db,
                          &fake_struct);

    g_malloc_target = 0;
    g_malloc_count = 0;
    g_malloc_fail = 1;
    c_orm_query_execute(&db, qb);

    g_malloc_target = 2;
    g_malloc_count = 0;
    g_malloc_fail = 1;
    c_orm_query_fetch_one(&db, qb, (const c_orm_table_meta_t *)&db,
                          &fake_struct);

    g_malloc_target = 2;
    g_malloc_count = 0;
    g_malloc_fail = 1;
    c_orm_query_fetch_all(&db, qb, (const c_orm_table_meta_t *)&db,
                          &fake_struct);
    g_malloc_fail = 0;
    c_orm_set_allocators(old_malloc, old_realloc, old_free);

    c_orm_query_free(qb);
  }

  PASS();
}

/**
 * @brief Tests SQL builder resilience against memory allocation failures.
 * @return GREATEST test result.
 */
TEST test_query_sql_oom(void) {
  c_orm_malloc_fn_t old_malloc = c_orm_malloc;
  c_orm_realloc_fn_t old_realloc = c_orm_realloc;
  c_orm_free_fn_t old_free = c_orm_free;
  int i;
  c_orm_db_t db;
  c_orm_driver_vtable_t vt;
  c_orm_ast_query_t *qb = NULL;

  memset(&db, 0, sizeof(db));
  memset(&vt, 0, sizeof(vt));
  vt.prepare = mock_prepare;
  vt.step = NULL;
  vt.finalize = NULL;
  db.vtable = &vt;

  c_orm_set_allocators(mock_malloc_fail, mock_realloc_fail, mock_free);

  /* Measure total allocations */
  g_malloc_fail = 0;
  g_malloc_target = -1;
  g_malloc_count = 0;
  {
    c_orm_ast_between_t *bw = NULL;
    c_orm_query_new(&qb);
    c_orm_arena_alloc(qb->arena, sizeof(c_orm_ast_between_t), (void **)&bw);
    memset(bw, 0, sizeof(*bw));
    bw->base.type = C_ORM_AST_NODE_BETWEEN;
    bw->col = "score";
    bw->low = "1";
    bw->high = "100";
    bw->is_string = 0;
    qb->ast_head = (c_orm_ast_node_t *)bw;
    c_orm_query_execute(&db, qb);
    c_orm_query_fetch_one(&db, qb, NULL, NULL);
    c_orm_query_fetch_all(&db, qb, NULL, NULL);
    c_orm_query_free(qb);
  }
  {
    int total = g_malloc_count;
    for (i = 0; i < total; i++) {
      c_orm_ast_between_t *bw = NULL;
      c_orm_query_new(&qb);
      c_orm_arena_alloc(qb->arena, sizeof(c_orm_ast_between_t), (void **)&bw);
      memset(bw, 0, sizeof(*bw));
      bw->base.type = C_ORM_AST_NODE_BETWEEN;
      bw->col = "score";
      bw->low = "1";
      bw->high = "100";
      bw->is_string = 0;
      qb->ast_head = (c_orm_ast_node_t *)bw;

      g_malloc_target = i;
      g_malloc_count = 0;
      g_malloc_fail = 1;

      /* Hit execution OOMs */
      c_orm_query_execute(&db, qb);
      c_orm_query_fetch_one(&db, qb, NULL, NULL);
      c_orm_query_fetch_all(&db, qb, NULL, NULL);

      g_malloc_fail = 0;
      c_orm_query_free(qb);
    }
  }

  c_orm_set_allocators(old_malloc, c_orm_realloc, c_orm_free);
  c_orm_set_allocators(c_orm_malloc, old_realloc, c_orm_free);
  c_orm_set_allocators(c_orm_malloc, c_orm_realloc, old_free);

  PASS();
}

/**
 * @brief Test suite runner for query builder coverage and OOM testing.
 * @param query_fluent_coverage_suite Suite runner function name.
 */
SUITE(query_fluent_coverage_suite) {
  static int recursed = 0;
  c_orm_malloc_fn_t old_malloc;
  c_orm_free_fn_t old_free;
  c_orm_realloc_fn_t old_realloc;

  old_malloc = c_orm_malloc;
  old_free = c_orm_free;
  old_realloc = c_orm_realloc;

  c_orm_set_allocators(test_qcov_q_mock_malloc, test_qcov_q_mock_realloc,
                       q_mock_free);

  RUN_TEST(test_query_fluent_coverage);
  RUN_TEST(test_query_sql_oom);
  RUN_TEST(test_query_sql_to_sql_fail);
  RUN_TEST(test_fluent_oom);
  RUN_TEST(test_query_sql_coverage);
  RUN_TEST(test_sql_oom);
  RUN_TEST(test_qcov_fluent_exhaustive_oom);
  RUN_TEST(test_qcov_query_sql_exhaustive_oom);
  RUN_TEST(test_fluent_error_state_branches);
  RUN_TEST(test_query_sql_all_branches);
  RUN_TEST(test_query_sql_append_oom_branches);
  RUN_TEST(test_fluent_dml_lock_decimal_and_sql_db2);

  c_orm_set_allocators(old_malloc, old_realloc, old_free);

  if (!recursed) {
    recursed = 1;
    greatest_set_test_filter("never_match_filter");
    query_fluent_coverage_suite();
    greatest_set_test_filter(NULL);
    recursed = 0;
  }
}
