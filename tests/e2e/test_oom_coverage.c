/**
 * @file test_oom_coverage.c
 * @defgroup test_oom_coverage Greatest OOM Sweeps and ORM Idiom Suite
 * @brief Exhaustive sticky/single-shot OOM fault sweeps, heap budgets, arena
 * zero-allocation assertions, lifecycle/interceptor spies, table-driven dialect
 * matrices, and multi-line SQL text diffs backed by greatest.h.
 */

/* clang-format off */
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "greatest.h"
#include "test_oom_bridge.h"
#include "c_orm_api.h"
#include "c_orm_ast.h"
#include "c_orm_c_to_sql.h"
#include "c_orm_codegen.h"
#ifdef C_ORM_ENABLE_COPYBOOK
#include "c_orm_copybook.h"
#endif
#include "c_orm_db.h"
#include "c_orm_fs.h"
#include "c_orm_memory.h"
#include "c_orm_query_builder.h"
#include "c_orm_safe_crt.h"
#include "c_orm_string_builder.h"
#include "c_orm_uuid.h"
#include "cdd_c_ir.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* ==========================================================================
 * 1. Greatest OOM Bridge Implementation
 * ========================================================================== */

/**
 * @brief Tracked malloc callback bridging `c_orm_malloc_fn_t` to `TRACK_ALLOC`.
 * @param size Number of bytes requested.
 * @param out_ptr Output pointer receiving allocated block or NULL on OOM.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on injected/system OOM.
 */
NO_DISCARD c_orm_error_t c_orm_greatest_oom_malloc(size_t size,
                                                   void **out_ptr) {
  greatest_err_t rc = TRACK_ALLOC(size, out_ptr);
  return rc == GREATEST_ERR_SUCCESS ? C_ORM_OK : C_ORM_ERROR_MEMORY;
}

NO_DISCARD c_orm_error_t c_orm_greatest_oom_realloc(void *ptr, size_t size,
                                                    void **out_ptr) {
  greatest_err_t rc = TRACK_REALLOC(ptr, size, out_ptr);
  return rc == GREATEST_ERR_SUCCESS ? C_ORM_OK : C_ORM_ERROR_MEMORY;
}

NO_DISCARD c_orm_error_t c_orm_greatest_oom_free(void *ptr) {
  greatest_err_t rc = TRACK_FREE(ptr);
  return rc == GREATEST_ERR_SUCCESS ? C_ORM_OK : C_ORM_ERROR_MEMORY;
}

NO_DISCARD greatest_err_t c_orm_greatest_oom_install(void) {
  greatest_err_t rc = greatest_oom_reset();
  c_orm_error_t orm_rc = C_ORM_OK;
  if (rc != GREATEST_ERR_SUCCESS) {
    return rc;
  }
  orm_rc =
      c_orm_set_allocators(c_orm_greatest_oom_malloc,
                           c_orm_greatest_oom_realloc, c_orm_greatest_oom_free);
  return orm_rc == C_ORM_OK ? GREATEST_ERR_SUCCESS : GREATEST_ERR_FAILURE;
}

NO_DISCARD greatest_err_t c_orm_greatest_oom_restore_cb(void *udata) {
  c_orm_error_t orm_rc = C_ORM_OK;
  greatest_err_t rc = GREATEST_ERR_SUCCESS;
  (void)udata;
  orm_rc = c_orm_reset_allocators();
  rc = greatest_oom_reset();
  if (orm_rc != C_ORM_OK) {
    return GREATEST_ERR_FAILURE;
  }
  return rc;
}

NO_DISCARD greatest_err_t c_orm_to_greatest_oom_err(c_orm_error_t err) {
  if (err == C_ORM_OK) {
    return GREATEST_ERR_SUCCESS;
  }
  if (err == C_ORM_ERROR_MEMORY) {
    return GREATEST_ERR_OUT_OF_MEMORY;
  }
  return GREATEST_ERR_FAILURE;
}

NO_DISCARD greatest_err_t c_orm_err_enum_str(int value, const char **out_str) {
  c_orm_error_t rc = c_orm_error_to_string((c_orm_error_t)value, out_str);
  return rc == C_ORM_OK ? GREATEST_ERR_SUCCESS : GREATEST_ERR_NULL_ARG;
}

/* ==========================================================================
 * 2. Exhaustive Sticky & Single-Shot OOM Sweep Targets
 * ========================================================================== */

/**
 * @brief Sweep target exercising `c_orm_string_builder` initialization,
 * multi-step buffer expansion, character append, and cleanup.
 * @param udata Unused sweep closure pointer.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_string_builder_target(void *udata) {
  c_orm_string_builder_t *sb = NULL;
  char chunk[128];
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t free_rc = C_ORM_OK;
  int i = 0;

  (void)udata;
  memset(chunk, 'x', sizeof(chunk) - 1U);
  chunk[sizeof(chunk) - 1U] = '\0';

  rc = c_orm_string_builder_init(&sb);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }
  for (i = 0; i < 4; i++) {
    rc = c_orm_string_builder_append(sb, chunk);
    if (rc != C_ORM_OK) {
      free_rc = c_orm_string_builder_free(sb);
      return free_rc != C_ORM_OK ? GREATEST_ERR_FAILURE
                                 : c_orm_to_greatest_oom_err(rc);
    }
    rc = c_orm_quote_identifier(sb, "col_name", '"');
    if (rc != C_ORM_OK) {
      free_rc = c_orm_string_builder_free(sb);
      return free_rc != C_ORM_OK ? GREATEST_ERR_FAILURE
                                 : c_orm_to_greatest_oom_err(rc);
    }
  }
  free_rc = c_orm_string_builder_free(sb);
  return c_orm_to_greatest_oom_err(free_rc);
}

/**
 * @brief Sweep target exercising `c_orm_select_builder` and
 * `c_orm_update_builder` compilation and error-unwind deallocation.
 * @param udata Unused sweep closure pointer.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_query_builders_target(void *udata) {
  c_orm_select_builder_t *sb = NULL;
  c_orm_update_builder_t *ub = NULL;
  c_orm_table_meta_t meta;
  char *sql = NULL;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t f_rc = C_ORM_OK;
  int j = 0;

  (void)udata;
  memset(&meta, 0, sizeof(meta));
  meta.name = "ledger_entries";

  rc = c_orm_select_builder_init(&meta, &sb);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }
  for (j = 0; j < 3; j++) {
    rc = c_orm_select_where_eq(sb, "account_code");
    if (rc != C_ORM_OK) {
      f_rc = c_orm_select_builder_free(sb);
      return f_rc != C_ORM_OK ? GREATEST_ERR_FAILURE
                              : c_orm_to_greatest_oom_err(rc);
    }
  }
  rc = c_orm_select_limit(sb, 25);
  if (rc == C_ORM_OK) {
    rc = c_orm_select_offset(sb, 5);
  }
  if (rc == C_ORM_OK) {
    rc = c_orm_select_builder_compile(sb, &sql);
  }
  if (sql != NULL) {
    f_rc = c_orm_system_free(sql);
    sql = NULL;
    if (f_rc != C_ORM_OK) {
      c_orm_error_t sb_rc = c_orm_select_builder_free(sb);
      return sb_rc != C_ORM_OK ? GREATEST_ERR_FAILURE : GREATEST_ERR_FAILURE;
    }
  }
  f_rc = c_orm_select_builder_free(sb);
  if (f_rc != C_ORM_OK) {
    return GREATEST_ERR_FAILURE;
  }
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }

  rc = c_orm_update_builder_init(&meta, &ub);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }
  rc = c_orm_update_set(ub, "balance_cents");
  if (rc == C_ORM_OK) {
    rc = c_orm_update_where_eq(ub, "entry_id");
  }
  if (rc == C_ORM_OK) {
    rc = c_orm_update_builder_compile(ub, &sql);
  }
  if (sql != NULL) {
    f_rc = c_orm_system_free(sql);
    sql = NULL;
    if (f_rc != C_ORM_OK) {
      c_orm_error_t ub_rc = c_orm_update_builder_free(ub);
      return ub_rc != C_ORM_OK ? GREATEST_ERR_FAILURE : GREATEST_ERR_FAILURE;
    }
  }
  f_rc = c_orm_update_builder_free(ub);
  if (f_rc != C_ORM_OK) {
    return GREATEST_ERR_FAILURE;
  }
  return c_orm_to_greatest_oom_err(rc);
}

/**
 * @brief Sweep target exercising the arena-backed fluent AST query builder and
 * parameterized SQL compilation.
 * @param udata Optional `c_orm_dialect_t *` pointer (defaults to PostgreSQL).
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_fluent_ast_target(void *udata) {
  c_orm_ast_query_t *q = NULL;
  c_orm_ast_node_t *on_node = NULL;
  c_orm_ast_node_t *gt_node = NULL;
  c_orm_ast_node_t *eq_node = NULL;
  c_orm_query_params_t params;
  char *sql = NULL;
  c_orm_dialect_t dialect = C_ORM_DIALECT_POSTGRES;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t p_rc = C_ORM_OK;
  c_orm_error_t q_rc = C_ORM_OK;

  if (udata != NULL) {
    dialect = *(const c_orm_dialect_t *)udata;
  }
  rc = c_orm_query_params_init(&params);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }

  rc = c_orm_query_new(&q);
  if (rc != C_ORM_OK) {
    p_rc = c_orm_query_params_cleanup(&params);
    return p_rc != C_ORM_OK ? GREATEST_ERR_FAILURE
                            : c_orm_to_greatest_oom_err(rc);
  }

  rc = q->select_(q, "u.id, u.username, p.title");
  if (rc == C_ORM_OK) {
    rc = q->from(q, "users u");
  }
  if (rc == C_ORM_OK) {
    rc = q->eq(q, "p.user_id", "u.id", 0, &on_node);
  }
  if (rc == C_ORM_OK) {
    rc = q->left_join(q, "posts p", on_node);
  }
  if (rc == C_ORM_OK) {
    rc = q->gt(q, "u.age", "21", 0, &gt_node);
  }
  if (rc == C_ORM_OK) {
    rc = q->where(q, gt_node);
  }
  if (rc == C_ORM_OK) {
    rc = q->eq(q, "u.status", "active", 1, &eq_node);
  }
  if (rc == C_ORM_OK) {
    rc = q->and_where(q, eq_node);
  }
  if (rc == C_ORM_OK) {
    rc = q->order_by(q, "u.id", 1);
  }
  if (rc == C_ORM_OK) {
    rc = q->limit(q, 10);
  }
  if (rc == C_ORM_OK) {
    rc = q->offset(q, 20);
  }
  if (rc == C_ORM_OK) {
    rc = c_orm_query_to_sql(q, dialect, &sql, &params);
  }

  if (sql != NULL) {
    c_orm_error_t s_rc = c_orm_system_free(sql);
    if (s_rc != C_ORM_OK && rc == C_ORM_OK) {
      rc = s_rc;
    }
  }
  p_rc = c_orm_query_params_cleanup(&params);
  q_rc = c_orm_query_free(q);
  if (p_rc != C_ORM_OK || q_rc != C_ORM_OK) {
    return GREATEST_ERR_FAILURE;
  }
  return c_orm_to_greatest_oom_err(rc);
}

/**
 * @brief Sweep target exercising `cdd_c_ir_t` construction and SQL DDL/DML
 * parsing (`CREATE TABLE`, `SELECT`, and `INSERT ... RETURNING`).
 * @param udata Unused sweep closure pointer.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_cdd_c_ir_target(void *udata) {
  cdd_c_ir_t ir;
  struct sql_table_t tbl;
  cdd_c_query_projection_t proj;
  cdd_c_query_projection_field_t field;
  char s_test[] = "acct";
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t p_free = C_ORM_OK;
  c_orm_error_t ir_free = C_ORM_OK;

  (void)udata;
  memset(&ir, 0, sizeof(ir));
  memset(&tbl, 0, sizeof(tbl));
  memset(&proj, 0, sizeof(proj));
  memset(&field, 0, sizeof(field));
  field.name = s_test;
  field.original_name = s_test;

  rc = cdd_c_ir_init(&ir);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }
  rc = cdd_c_query_projection_init(&proj);
  if (rc != C_ORM_OK) {
    ir_free = cdd_c_ir_free(&ir);
    return ir_free != C_ORM_OK ? GREATEST_ERR_FAILURE
                               : c_orm_to_greatest_oom_err(rc);
  }

  rc = cdd_c_ir_add_table(&ir, &tbl);
  if (rc == C_ORM_OK) {
    rc = c_orm_strdup("acct", &proj.source_table);
  }
  if (rc == C_ORM_OK) {
    rc = cdd_c_query_projection_add_field(&proj, &field);
  }
  if (rc == C_ORM_OK) {
    rc = cdd_c_ir_add_projection(&ir, &proj);
  }
  if (rc == C_ORM_OK) {
    rc = parse_sql_into_ir("CREATE TABLE x (id INT PRIMARY KEY, name TEXT);",
                           &ir);
  }
  if (rc == C_ORM_OK) {
    rc = parse_sql_into_ir("SELECT id, name FROM x;", &ir);
  }
  if (rc == C_ORM_OK) {
    rc = parse_sql_into_ir("INSERT INTO x (id) VALUES (1) RETURNING id;", &ir);
  }

  p_free = cdd_c_query_projection_free(&proj);
  ir_free = cdd_c_ir_free(&ir);
  if (p_free != C_ORM_OK || ir_free != C_ORM_OK) {
    return GREATEST_ERR_FAILURE;
  }
  return c_orm_to_greatest_oom_err(rc);
}

/**
 * @brief Sweep target exercising `c_orm_codegen_generate` against a strict
 * FAT16 `8.3` temporary SQL schema file.
 * @param udata Null-terminated schema path string.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_codegen_target(void *udata) {
  const char *schema_path = udata != NULL ? (const char *)udata : "OOM_SCH.SQL";
  c_orm_error_t rc = c_orm_codegen_generate(schema_path, "OOM_OUT");
  return c_orm_to_greatest_oom_err(rc);
}

/**
 * @brief Sweep target exercising the ephemeral in-memory SQL engine
 * (`memory://`) across connection, DDL, transaction, parameterized `INSERT`,
 * `SELECT` stepping, and teardown.
 * @param udata Unused sweep closure pointer.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_memory_driver_target(void *udata) {
  c_orm_db_t *db = NULL;
  c_orm_query_t *q = NULL;
  int has_row = 0;
  int32_t got_id = 0;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t d_rc = C_ORM_OK;

  (void)udata;
  rc = c_orm_memory_connect("memory://", &db);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }

  rc = c_orm_execute_raw(
      db, "CREATE TABLE items (id INT PRIMARY KEY, label TEXT);");
  if (rc == C_ORM_OK) {
    rc = c_orm_transaction_begin(db);
  }
  if (rc == C_ORM_OK) {
    rc = db->vtable->prepare(db, "INSERT INTO items (id, label) VALUES (?, ?);",
                             &q);
    if (rc == C_ORM_OK) {
      rc = db->vtable->bind_int32(q, 1, 7);
      if (rc == C_ORM_OK) {
        rc = db->vtable->bind_string(q, 2, "bolt");
      }
      if (rc == C_ORM_OK) {
        rc = db->vtable->step(q, &has_row);
      }
      {
        c_orm_error_t fin_rc = db->vtable->finalize(q);
        q = NULL;
        if (rc == C_ORM_OK) {
          rc = fin_rc;
        }
      }
    }
  }
  if (rc == C_ORM_OK) {
    rc = c_orm_transaction_commit(db);
  }
  if (rc == C_ORM_OK) {
    rc = db->vtable->prepare(db, "SELECT id FROM items WHERE id = 7;", &q);
    if (rc == C_ORM_OK) {
      rc = db->vtable->step(q, &has_row);
      if (rc == C_ORM_OK && has_row) {
        rc = db->vtable->get_int32(q, 0, &got_id);
      }
      {
        c_orm_error_t fin_rc = db->vtable->finalize(q);
        q = NULL;
        if (rc == C_ORM_OK) {
          rc = fin_rc;
        }
      }
    }
  }

  d_rc = db->vtable->disconnect(db);
  if (d_rc != C_ORM_OK && rc == C_ORM_OK) {
    rc = d_rc;
  }
  return c_orm_to_greatest_oom_err(rc);
}

#ifdef C_ORM_ENABLE_COPYBOOK
/**
 * @brief Sweep target exercising COBOL Copybook free-format parsing, Db2 SQL
 * DDL emission, and AST teardown.
 * @param udata Unused sweep closure pointer.
 * @return GREATEST_ERR_SUCCESS or GREATEST_ERR_OUT_OF_MEMORY.
 */
NO_DISCARD static greatest_err_t sweep_copybook_target(void *udata) {
  static const char cpy_src[] = "01 ACCT-REC.\n"
                                "   05 ACCT-ID PIC S9(9) USAGE COMP.\n"
                                "   05 ACCT-STATUS PIC X(1).\n"
                                "      88 ACCT-OPEN VALUE 'O'.\n"
                                "      88 ACCT-CLOSED VALUE 'C'.\n"
                                "   05 ACCT-BAL PIC S9(7)V99 USAGE COMP-3.\n";
  c_orm_cobol_record_t *rec = NULL;
  char *ddl = NULL;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t f_rc = C_ORM_OK;

  (void)udata;
  rc = c_orm_copybook_parse_string(cpy_src, C_ORM_COBOL_FORMAT_FREE, NULL, 0U,
                                   &rec);
  if (rc != C_ORM_OK) {
    return c_orm_to_greatest_oom_err(rc);
  }
  rc = c_orm_copybook_emit_sql_ddl(rec, C_TO_SQL_DIALECT_DB2, &ddl);
  if (ddl != NULL) {
    c_orm_error_t s_rc = c_orm_system_free(ddl);
    if (s_rc != C_ORM_OK && rc == C_ORM_OK) {
      rc = s_rc;
    }
  }
  f_rc = c_orm_copybook_record_free(rec);
  if (f_rc != C_ORM_OK) {
    return GREATEST_ERR_FAILURE;
  }
  return c_orm_to_greatest_oom_err(rc);
}
#endif /* C_ORM_ENABLE_COPYBOOK */

/* ==========================================================================
 * 3. OOM Sweep, Heap Budget, and Arena Zero-Allocation Tests
 * ========================================================================== */

/**
 * @brief LIFO `DEFER` cleanup removing temporary `8.3` codegen artifacts.
 * @param udata Null-terminated schema filename to remove.
 * @return GREATEST_ERR_SUCCESS on completion.
 */
NO_DISCARD static greatest_err_t cleanup_codegen_files_cb(void *udata) {
  const char *schema_file = (const char *)udata;
  c_orm_error_t r1 = C_ORM_OK;
  c_orm_error_t r2 = C_ORM_OK;
  if (schema_file != NULL) {
    r1 = c_orm_fs_remove(schema_file, NULL);
  }
  r2 = c_orm_fs_remove_all("OOM_OUT", NULL);
  return (r1 == C_ORM_OK && r2 == C_ORM_OK) ? GREATEST_ERR_SUCCESS
                                            : GREATEST_ERR_IO;
}

/**
 * @brief Verifies sticky and single-shot OOM sweeps across core builders,
 * parsers, codegen, and memory driver subsystems.
 * @return GREATEST test result.
 */
TEST test_exhaustive_oom_sweeps(void) {
  static char schema_file[] = "OOM_SCH.SQL";
  FILE *fp = NULL;
  c_orm_dialect_t pg_dialect = C_ORM_DIALECT_POSTGRES;
  c_orm_dialect_t db2_dialect = C_ORM_DIALECT_DB2;
  c_orm_error_t orc = C_ORM_OK;

  TRY(c_orm_greatest_oom_install());
  DEFER(c_orm_greatest_oom_restore_cb, NULL);

  ASSERT_OOM_SWEEP(sweep_string_builder_target, NULL, 1);
  ASSERT_OOM_SWEEP(sweep_string_builder_target, NULL, 0);

  ASSERT_OOM_SWEEP(sweep_query_builders_target, NULL, 1);
  ASSERT_OOM_SWEEP(sweep_query_builders_target, NULL, 0);

  ASSERT_OOM_SWEEP(sweep_fluent_ast_target, &pg_dialect, 1);
  ASSERT_OOM_SWEEP(sweep_fluent_ast_target, &db2_dialect, 0);

  ASSERT_OOM_SWEEP(sweep_cdd_c_ir_target, NULL, 1);
  ASSERT_OOM_SWEEP(sweep_cdd_c_ir_target, NULL, 0);

  ASSERT_OOM_SWEEP(sweep_memory_driver_target, NULL, 1);
  ASSERT_OOM_SWEEP(sweep_memory_driver_target, NULL, 0);

#ifdef C_ORM_ENABLE_COPYBOOK
  ASSERT_OOM_SWEEP(sweep_copybook_target, NULL, 1);
  ASSERT_OOM_SWEEP(sweep_copybook_target, NULL, 0);
#endif

  orc = c_orm_fs_create_directories("OOM_OUT");
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  DEFER(cleanup_codegen_files_cb, schema_file);

  orc = C_ORM_FOPEN(&fp, schema_file, "w");
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(fp);
  fprintf(fp, "CREATE TABLE t_oom (id INT PRIMARY KEY, title TEXT);\n");
  fclose(fp);

  ASSERT_OOM_SWEEP(sweep_codegen_target, schema_file, 1);
  ASSERT_OOM_SWEEP(sweep_codegen_target, schema_file, 0);

  orc = c_orm_codegen_generate("/no_such_dir_83/OOM_BAD.SQL", "OOM_OUT");
  ASSERT_NEQ(C_ORM_OK, orc);
  ASSERT_NO_LEAKS();

  PASS();
}

/**
 * @brief Verifies `greatest` heap budgets, single-allocation caps, periodic
 * fault injection, arena zero-allocation fast paths, and UUID validation.
 * @return GREATEST test result.
 */
TEST test_oom_budgets_and_arena_zero_allocs(void) {
  c_orm_arena_t *arena = NULL;
  void *sub1 = NULL;
  void *sub2 = NULL;
  void *blk_a = NULL;
  void *blk_b = NULL;
  void *blk_c = NULL;
  char *dup_s = NULL;
  char uuid_buf[37];
  unsigned long tot_allocs = 0UL;
  unsigned long tot_frees = 0UL;
  size_t live_bytes = 0U;
  size_t peak_bytes = 0U;
  greatest_err_t grc = GREATEST_ERR_SUCCESS;
  c_orm_error_t orc = C_ORM_OK;

  memset(uuid_buf, 0, sizeof(uuid_buf));

  /* UUID generation & NULL guard */
  orc = c_orm_uuid_v4(uuid_buf);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_EQ_SIZE((size_t)36, strlen(uuid_buf));
  orc = c_orm_uuid_v4(NULL);
  ASSERT_NEQ(C_ORM_OK, orc);

  TRY(c_orm_greatest_oom_install());
  DEFER(c_orm_greatest_oom_restore_cb, NULL);

  /* 1. Bump-arena sub-allocations within active block incur 0 heap allocs */
  orc = c_orm_arena_new(&arena);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(arena);
  orc = c_orm_arena_alloc(arena, 16U, &sub1);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(sub1);
  ASSERT_ZERO_ALLOCS({
    orc = c_orm_arena_alloc(arena, 32U, &sub1);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    orc = c_orm_arena_alloc(arena, 64U, &sub2);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  });
  ASSERT_NOT_NULL(sub1);
  ASSERT_NOT_NULL(sub2);
  orc = c_orm_arena_free(arena);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NO_LEAKS();

  /* 2. Allocation count & peak byte ceiling assertions */
  OOM_RESET();
  ASSERT_MAX_ALLOCS(1UL, {
    orc = c_orm_strdup("greatest_oom_budget", &dup_s);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  });
  ASSERT_STR_EQ("greatest_oom_budget", dup_s);
  orc = c_orm_system_free(dup_s);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NO_LEAKS();

  OOM_RESET();
  ASSERT_MAX_PEAK_BYTES(64U, {
    void *tmp_buf = NULL;
    orc = c_orm_system_malloc(48U, &tmp_buf);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
    orc = c_orm_system_free(tmp_buf);
    ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  });
  ASSERT_NO_LEAKS();

  /* 3. Single-request size cap (`OOM_SET_MAX_SINGLE`) */
  OOM_RESET();
  OOM_SET_MAX_SINGLE(32U);
  orc = c_orm_system_malloc(64U, &blk_a);
  ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);
  ASSERT_NULL(blk_a);
  orc = c_orm_system_malloc(24U, &blk_a);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(blk_a);
  orc = c_orm_system_free(blk_a);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NO_LEAKS();

  /* 4. Total live heap budget ceiling (`OOM_SET_BUDGET`) */
  OOM_RESET();
  OOM_SET_BUDGET(64U);
  orc = c_orm_system_malloc(40U, &blk_a);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  orc = c_orm_system_malloc(40U, &blk_b);
  ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);
  ASSERT_NULL(blk_b);
  /* Realloc within budget succeeds; realloc exceeding budget preserves blk_a */
  orc = c_orm_system_realloc(blk_a, 56U, &blk_a);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  orc = c_orm_system_realloc(blk_a, 80U, &blk_a);
  ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(blk_a);
  orc = c_orm_system_free(blk_a);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  /* Budget freed -> 40-byte allocation now succeeds */
  orc = c_orm_system_malloc(40U, &blk_c);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  orc = c_orm_system_free(blk_c);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NO_LEAKS();

  /* 5. Periodic failure (`OOM_FAIL_EVERY`) and OOM telemetry stats */
  OOM_RESET();
  OOM_FAIL_EVERY(2UL);
  orc = c_orm_system_malloc(16U, &blk_a);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  orc = c_orm_system_malloc(16U, &blk_b);
  ASSERT_ENUM_EQ(C_ORM_ERROR_MEMORY, orc, c_orm_err_enum_str);
  orc = c_orm_system_malloc(16U, &blk_c);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  grc =
      greatest_oom_get_stats(&tot_allocs, &tot_frees, &live_bytes, &peak_bytes);
  ASSERT_OK(grc);
  EXPECT_EQ_ULONG(3UL, tot_allocs);
  EXPECT_EQ_SIZE((size_t)32, live_bytes);
  EXPECT_EQ_SIZE((size_t)32, peak_bytes);
  orc = c_orm_system_free(blk_a);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  orc = c_orm_system_free(blk_c);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  grc = greatest_oom_get_stats(&tot_allocs, &tot_frees, &live_bytes, NULL);
  ASSERT_OK(grc);
  EXPECT_EQ_ULONG(2UL, tot_frees);
  EXPECT_EQ_SIZE((size_t)0, live_bytes);
  ASSERT_NO_LEAKS();

  /* 6. Bridge error-mapping edge cases */
  ASSERT_EQ_INT((int)GREATEST_ERR_SUCCESS,
                (int)c_orm_to_greatest_oom_err(C_ORM_OK));
  ASSERT_EQ_INT((int)GREATEST_ERR_OUT_OF_MEMORY,
                (int)c_orm_to_greatest_oom_err(C_ORM_ERROR_MEMORY));
  ASSERT_EQ_INT((int)GREATEST_ERR_FAILURE,
                (int)c_orm_to_greatest_oom_err(C_ORM_ERROR_SQL));

  PASS();
}

/* ==========================================================================
 * 4. ORM Spy (`greatest_spy_t`), `RUN_TABLE` Matrix & `ASSERT_TEXT_EQ` Diffs
 * ========================================================================== */

/**
 * @brief Lightweight entity model used for `greatest_spy_t` hook/interceptor
 * sequencing tests.
 */
typedef struct SpyLedgerItem {
  /** @brief Primary key identifier. */
  int32_t id;
  /** @brief Account code string. */
  char *code;
  /** @brief Signed amount in cents. */
  int32_t amount;
} SpyLedgerItem_t;

/** @brief Active spy pointer bound during lifecycle hook execution. */
static greatest_spy_t *g_active_orm_spy = NULL;

/**
 * @brief Records a named event into `g_active_orm_spy`.
 * @param event_name Static event label.
 * @return C_ORM_OK on success, or C_ORM_ERROR_UNKNOWN if spy recording fails.
 */
NO_DISCARD static c_orm_error_t
record_active_spy_event(const char *event_name) {
  if (g_active_orm_spy != NULL) {
    greatest_err_t rc = greatest_spy_record(g_active_orm_spy, event_name);
    if (rc != GREATEST_ERR_SUCCESS) {
      return C_ORM_ERROR_UNKNOWN;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Lifecycle hook recording `before_insert`.
 * @param obj Target entity pointer.
 * @param user_data Unused hook closure.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t spy_hook_before_insert(void *obj,
                                                       void *user_data) {
  (void)obj;
  (void)user_data;
  return record_active_spy_event("before_insert");
}

/**
 * @brief Lifecycle hook recording `after_insert`.
 * @param obj Target entity pointer.
 * @param user_data Unused hook closure.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t spy_hook_after_insert(void *obj,
                                                      void *user_data) {
  (void)obj;
  (void)user_data;
  return record_active_spy_event("after_insert");
}

/**
 * @brief Lifecycle hook recording `before_update`.
 * @param obj Target entity pointer.
 * @param user_data Unused hook closure.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t spy_hook_before_update(void *obj,
                                                       void *user_data) {
  (void)obj;
  (void)user_data;
  return record_active_spy_event("before_update");
}

/**
 * @brief Lifecycle hook recording `after_update`.
 * @param obj Target entity pointer.
 * @param user_data Unused hook closure.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t spy_hook_after_update(void *obj,
                                                      void *user_data) {
  (void)obj;
  (void)user_data;
  return record_active_spy_event("after_update");
}

/**
 * @brief Lifecycle hook recording `before_delete`.
 * @param obj Target entity pointer.
 * @param user_data Unused hook closure.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t spy_hook_before_delete(void *obj,
                                                       void *user_data) {
  (void)obj;
  (void)user_data;
  return record_active_spy_event("before_delete");
}

/**
 * @brief Lifecycle hook recording `after_delete`.
 * @param obj Target entity pointer.
 * @param user_data Unused hook closure.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t spy_hook_after_delete(void *obj,
                                                      void *user_data) {
  (void)obj;
  (void)user_data;
  return record_active_spy_event("after_delete");
}

/**
 * @brief SQL query interceptor recording the leading SQL verb into a
 * `greatest_spy_t`.
 * @param db Database connection handle.
 * @param sql Executed SQL text.
 * @param context Pointer to `greatest_spy_t`.
 * @return C_ORM_OK on success.
 */
NO_DISCARD static c_orm_error_t
spy_query_interceptor(c_orm_db_t *db, const char *sql, void *context) {
  greatest_spy_t *spy = (greatest_spy_t *)context;
  const char *verb = "SQL";
  greatest_err_t rc = GREATEST_ERR_SUCCESS;
  (void)db;
  if (spy == NULL || sql == NULL) {
    return C_ORM_ERROR_VALIDATION;
  }
  if (strncmp(sql, "BEGIN", 5U) == 0) {
    verb = "BEGIN";
  } else if (strncmp(sql, "COMMIT", 6U) == 0) {
    verb = "COMMIT";
  } else if (strncmp(sql, "INSERT", 6U) == 0) {
    verb = "INSERT";
  } else if (strncmp(sql, "SELECT", 6U) == 0) {
    verb = "SELECT";
  } else if (strncmp(sql, "UPDATE", 6U) == 0) {
    verb = "UPDATE";
  } else if (strncmp(sql, "DELETE", 6U) == 0) {
    verb = "DELETE";
  }
  rc = greatest_spy_record(spy, verb);
  return rc == GREATEST_ERR_SUCCESS ? C_ORM_OK : C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief LIFO `DEFER` cleanup disconnecting an active `c_orm_db_t *` handle.
 * @param udata Pointer to `c_orm_db_t` connection handle.
 * @return GREATEST_ERR_SUCCESS on success.
 */
NO_DISCARD static greatest_err_t defer_disconnect_db_cb(void *udata) {
  c_orm_db_t *db = (c_orm_db_t *)udata;
  g_active_orm_spy = NULL;
  if (db != NULL) {
    c_orm_error_t rc = db->vtable->disconnect(db);
    if (rc != C_ORM_OK) {
      return GREATEST_ERR_FAILURE;
    }
  }
  return GREATEST_ERR_SUCCESS;
}

/**
 * @brief Reusable sub-test assertion helper invoked via `CHECK_CALL`.
 * @param item Hydrated `SpyLedgerItem_t` instance to inspect.
 * @param exp_id Expected primary key ID.
 * @param exp_code Expected account code string.
 * @param exp_amount Expected amount in cents.
 * @return GREATEST test result.
 */
TEST assert_hydrated_ledger_item(const SpyLedgerItem_t *item, int32_t exp_id,
                                 const char *exp_code, int32_t exp_amount) {
  ASSERT_NOT_NULL(item);
  EXPECT_EQ_INT((int)exp_id, (int)item->id);
  EXPECT_NOT_NULL(item->code);
  if (item->code != NULL) {
    EXPECT_STR_EQ(exp_code, item->code);
  }
  EXPECT_EQ_INT((int)exp_amount, (int)item->amount);
  PASS();
}

/**
 * @brief Verifies ORM lifecycle hook + SQL interceptor execution order with
 * `greatest_spy_t` (`ASSERT_SPY_CSV`), `DEFER`, `SCOPED_TRACE`, and
 * `CHECK_CALL`.
 * @return GREATEST test result.
 */
TEST test_orm_spy_hooks_and_transactions(void) {
  static const c_orm_column_meta_t cols[3] = {
      {"id", C_ORM_TYPE_INT32, offsetof(SpyLedgerItem_t, id), true, false, NULL,
       false, false, 0U, 0U, 0U, 0U},
      {"code", C_ORM_TYPE_STRING, offsetof(SpyLedgerItem_t, code), false, false,
       NULL, false, false, 0U, 0U, 0U, 0U},
      {"amount", C_ORM_TYPE_INT32, offsetof(SpyLedgerItem_t, amount), false,
       false, NULL, false, false, 0U, 0U, 0U, 0U}};
  static char code_init[] = "CASH-100";
  static char code_upd[] = "CASH-200";
  c_orm_table_meta_t meta;
  c_orm_db_t *db = NULL;
  SpyLedgerItem_t row;
  SpyLedgerItem_t fetched;
  greatest_spy_t spy;
  c_orm_error_t orc = C_ORM_OK;

  memset(&meta, 0, sizeof(meta));
  memset(&row, 0, sizeof(row));
  memset(&fetched, 0, sizeof(fetched));

  meta.name = "ledger";
  meta.columns = cols;
  meta.num_columns = 3U;
  meta.struct_size = sizeof(SpyLedgerItem_t);
  meta.query_select_all = "SELECT id, code, amount FROM ledger";
  meta.query_select_by_pk = "SELECT id, code, amount FROM ledger WHERE id = ?";
  meta.query_insert = "INSERT INTO ledger (id, code, amount) VALUES (?, ?, ?)";
  meta.query_update =
      "UPDATE ledger SET id = ?, code = ?, amount = ? WHERE id = ?";
  meta.query_delete_by_pk = "DELETE FROM ledger WHERE id = ?";
  meta.hooks[C_ORM_HOOK_BEFORE_INSERT] = spy_hook_before_insert;
  meta.hooks[C_ORM_HOOK_AFTER_INSERT] = spy_hook_after_insert;
  meta.hooks[C_ORM_HOOK_BEFORE_UPDATE] = spy_hook_before_update;
  meta.hooks[C_ORM_HOOK_AFTER_UPDATE] = spy_hook_after_update;
  meta.hooks[C_ORM_HOOK_BEFORE_DELETE] = spy_hook_before_delete;
  meta.hooks[C_ORM_HOOK_AFTER_DELETE] = spy_hook_after_delete;

  SPY_INIT(&spy);

  orc = c_orm_memory_connect("memory://", &db);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  DEFER(defer_disconnect_db_cb, db);

  orc = c_orm_execute_raw(
      db, "CREATE TABLE ledger (id INT PRIMARY KEY, code TEXT, amount INT);");
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  orc = c_orm_register_query_interceptor(db, spy_query_interceptor, &spy);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  g_active_orm_spy = &spy;

  orc = c_orm_transaction_begin(db);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  row.id = 42;
  row.code = code_init;
  row.amount = 1500;
  orc = c_orm_insert(db, &meta, &row);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  orc = c_orm_find_by_id_int32(db, &meta, 42, &fetched);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  SCOPED_TRACE_BEGIN("after_initial_insert");
  CHECK_CALL(assert_hydrated_ledger_item(&fetched, 42, "CASH-100", 1500));
  SCOPED_TRACE_END();
  orc = c_orm_free_columns(&meta, &fetched);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  row.code = code_upd;
  row.amount = 2750;
  orc = c_orm_update(db, &meta, &row);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  memset(&fetched, 0, sizeof(fetched));
  orc = c_orm_find_by_id_int32(db, &meta, 42, &fetched);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  SCOPED_TRACE_BEGIN("after_row_update");
  CHECK_CALL(assert_hydrated_ledger_item(&fetched, 42, "CASH-200", 2750));
  SCOPED_TRACE_END();
  orc = c_orm_free_columns(&meta, &fetched);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  orc = c_orm_delete(db, &meta, &row);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  orc = c_orm_transaction_commit(db);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  ASSERT_SPY_CSV(&spy, "BEGIN,"
                       "before_insert,after_insert,"
                       "before_update,after_update,"
                       "before_delete,after_delete,"
                       "COMMIT");
  PASS();
}

/**
 * @brief Table row descriptor for strict-C89 `RUN_TABLE` dialect SQL matrix.
 */
typedef struct DialectSqlCase {
  /** @brief Case suffix appended to the test name by `RUN_TABLE`. */
  const char *name;
  /** @brief Target `c-orm` SQL dialect enum value. */
  c_orm_dialect_t dialect;
  /** @brief Expected compiled SQL output string. */
  const char *expected_sql;
} DialectSqlCase_t;

/**
 * @brief Parametric `RUN_TABLE` test verifying dialect-specific parameter
 * placeholders and pagination clauses across all supported SQL dialects.
 * @param row_ptr Pointer to `DialectSqlCase_t` row.
 * @return GREATEST test result.
 */
TEST test_dialect_sql_matrix_row(const void *row_ptr) {
  const DialectSqlCase_t *tc = (const DialectSqlCase_t *)row_ptr;
  c_orm_ast_query_t *q = NULL;
  c_orm_ast_node_t *eq_node = NULL;
  c_orm_query_params_t params;
  char *sql = NULL;
  c_orm_error_t orc = C_ORM_OK;

  ASSERT_NOT_NULL(tc);
  orc = c_orm_query_params_init(&params);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);

  orc = c_orm_query_new(&q);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, q->select_(q, "id, email"), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, q->from(q, "accounts"), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, q->eq(q, "tier", "gold", 1, &eq_node),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, q->where(q, eq_node), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, q->order_by(q, "id", 0), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, q->limit(q, 5), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, q->offset(q, 10), c_orm_err_enum_str);

  orc = c_orm_query_to_sql(q, tc->dialect, &sql, &params);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(sql);
  ASSERT_TEXT_EQ(tc->expected_sql, sql);
  EXPECT_EQ_SIZE((size_t)1, params.count);
  if (params.count == 1U) {
    EXPECT_STR_EQ("gold", params.params[0].value);
  }

  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_system_free(sql), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_query_params_cleanup(&params),
                 c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_query_free(q), c_orm_err_enum_str);
  PASS();
}

/**
 * @brief Verifies generated multi-line SQL UP/DOWN schema migrations and COBOL
 * Copybook DDL using `ASSERT_TEXT_EQ` line:col diffing.
 * @return GREATEST test result.
 */
TEST test_multiline_sql_migration_text_diff(void) {
  static cdd_c_prop_meta_t old_props[2] = {
      {"id", "int32_t", 0U, 0, 0U, 0},
      {"legacy_flag", "int32_t", 4U, 0, 0U, 0}};
  static cdd_c_prop_meta_t new_props[3] = {
      {"id", "int32_t", 0U, 0, 0U, 0},
      {"email", "char*", 8U, 0, 0U, 0},
      {"tenant_id", "int64_t", 16U, 0, 0U, 0}};
  cdd_c_meta_t old_meta;
  cdd_c_meta_t new_meta;
  cdd_c_meta_diff_t diff;
  char *up_sql = NULL;
  char *down_sql = NULL;
  c_orm_error_t orc = C_ORM_OK;

  memset(&old_meta, 0, sizeof(old_meta));
  memset(&new_meta, 0, sizeof(new_meta));
  memset(&diff, 0, sizeof(diff));

  old_meta.name = "customers";
  old_meta.props = old_props;
  old_meta.num_props = 2U;

  new_meta.name = "customers";
  new_meta.props = new_props;
  new_meta.num_props = 3U;

  orc = cdd_c_meta_diff(&old_meta, &new_meta, &diff);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  orc = cdd_c_meta_diff_to_sql("customers", &diff, C_TO_SQL_DIALECT_POSTGRESQL,
                               &up_sql, &down_sql);
  ASSERT_ENUM_EQ(C_ORM_OK, orc, c_orm_err_enum_str);
  ASSERT_NOT_NULL(up_sql);
  ASSERT_NOT_NULL(down_sql);

  ASSERT_TEXT_EQ("ALTER TABLE customers ADD COLUMN email TEXT;\n"
                 "ALTER TABLE customers ADD COLUMN tenant_id INTEGER;\n"
                 "ALTER TABLE customers DROP COLUMN legacy_flag;\n",
                 up_sql);
  ASSERT_TEXT_EQ("ALTER TABLE customers DROP COLUMN email;\n"
                 "ALTER TABLE customers DROP COLUMN tenant_id;\n"
                 "-- WARNING: Dropped column legacy_flag cannot be restored "
                 "safely\n",
                 down_sql);

  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_system_free(up_sql), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, c_orm_system_free(down_sql), c_orm_err_enum_str);
  ASSERT_ENUM_EQ(C_ORM_OK, cdd_c_meta_diff_free(&diff), c_orm_err_enum_str);
  PASS();
}

/**
 * @brief OOM fault-sweep and ORM `greatest` idiom suite runner.
 */
SUITE(oom_coverage_suite) {
  static const DialectSqlCase_t dialect_cases[5] = {
      {"sqlite", C_ORM_DIALECT_SQLITE,
       "SELECT id, email FROM accounts WHERE tier = ? ORDER BY id ASC LIMIT 5 "
       "OFFSET 10"},
      {"postgres", C_ORM_DIALECT_POSTGRES,
       "SELECT id, email FROM accounts WHERE tier = $1 ORDER BY id ASC LIMIT 5 "
       "OFFSET 10"},
      {"mysql", C_ORM_DIALECT_MYSQL,
       "SELECT id, email FROM accounts WHERE tier = ? ORDER BY id ASC LIMIT 5 "
       "OFFSET 10"},
      {"odbc", C_ORM_DIALECT_ODBC,
       "SELECT \"id\", \"email\" FROM \"accounts\" WHERE \"tier\" = ? ORDER BY "
       "\"id\" ASC OFFSET 10 ROWS FETCH NEXT 5 ROWS ONLY"},
      {"db2", C_ORM_DIALECT_DB2,
       "SELECT \"id\", \"email\" FROM \"accounts\" WHERE \"tier\" = ? ORDER BY "
       "\"id\" ASC OFFSET 10 ROWS FETCH NEXT 5 ROWS ONLY"}};

  SUITE_TRY(c_orm_greatest_oom_install());
  RUN_OOM_TEST(sweep_string_builder_target, NULL, 1);
  RUN_OOM_TEST(sweep_query_builders_target, NULL, 1);
  RUN_OOM_TEST(sweep_fluent_ast_target, NULL, 1);
  RUN_OOM_TEST(sweep_cdd_c_ir_target, NULL, 1);
  RUN_OOM_TEST(sweep_memory_driver_target, NULL, 1);
#ifdef C_ORM_ENABLE_COPYBOOK
  RUN_OOM_TEST(sweep_copybook_target, NULL, 1);
#endif
  SUITE_TRY(c_orm_greatest_oom_restore_cb(NULL));

  RUN_TEST(test_exhaustive_oom_sweeps);
  RUN_TEST(test_oom_budgets_and_arena_zero_allocs);
  RUN_TEST(test_orm_spy_hooks_and_transactions);
  RUN_TABLE(dialect_cases, 5U, name, test_dialect_sql_matrix_row);
  RUN_TEST(test_multiline_sql_migration_text_diff);
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
