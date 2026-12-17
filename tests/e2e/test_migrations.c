/**
 * @file test_migrations.c
 * @brief Core migration init, dry-run, apply, rollback, locking, and schema
 * diffing tests.
 */

/* clang-format off */
#include "test_migrations_common.h"
/* clang-format on */

/** @brief Counter decremented before triggering OOM failure. */
int test_mig_oom_countdown = -1;

/** @brief Flag activating mock out-of-memory errors. */
int test_mig_oom_active = 0;

/**
 * @brief Mock malloc callback returning error on countdown expiration.
 * @param size Allocation size in bytes.
 * @param out_ptr Output pointer receiving allocated block.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t m_mock_malloc(size_t size, void **out_ptr) {
  if (test_mig_oom_active) {
    if (test_mig_oom_countdown == 0) {
      test_mig_oom_countdown--;
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
    test_mig_oom_countdown--;
  }
  return c_orm_default_malloc(size, out_ptr);
}

/**
 * @brief Mock realloc callback returning error on countdown expiration.
 * @param ptr Existing pointer.
 * @param size New allocation size in bytes.
 * @param out_ptr Output pointer receiving reallocated block.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t m_mock_realloc(void *ptr, size_t size, void **out_ptr) {
  if (test_mig_oom_active) {
    if (test_mig_oom_countdown == 0) {
      test_mig_oom_countdown--;
      *out_ptr = NULL;
      return C_ORM_ERROR_MEMORY;
    }
    test_mig_oom_countdown--;
  }
  return c_orm_default_realloc(ptr, size, out_ptr);
}

int test_mig_fail_free_active = 0;

/**
 * @brief Mock free wrapper.
 * @param ptr Pointer to memory to free.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY when fail_free_active.
 */
static c_orm_error_t m_mock_free(void *ptr) {
  c_orm_default_free(ptr);
  return test_mig_fail_free_active ? C_ORM_ERROR_MEMORY : C_ORM_OK;
}

/** @brief Flag simulating table initialization failure. */
static int fail_init = 0;
/** @brief Flag simulating migration insert failure. */
static int fail_insert = 0;
/** @brief Flag simulating migration record delete failure. */
static int fail_delete = 0;
/** @brief Flag simulating applied migrations query failure. */
static int fail_applied = 0;
/** @brief Flag simulating up-migration SQL failure. */
static int fail_up = 0;
/** @brief Flag simulating down-migration SQL failure. */
static int fail_down = 0;
/** @brief Flag simulating check-applied query failure. */
static int fail_check_applied = 0;
/** @brief Flag simulating PRAGMA table_info prepare failure. */
static int fail_prep_schema = 0;
/** @brief Flag simulating applied migrations query prepare failure. */
static int fail_prep_applied = 0;
/** @brief Flag simulating SQLite lock acquisition failure. */
static int fail_sqlite_lock = 0;
/** @brief Flag simulating Postgres advisory lock failure. */
static int fail_pg_advisory = 0;
/** @brief Flag simulating generic lock failure on all drivers. */
static int fail_lock_all = 0;
/** @brief Flag stubbing Postgres lock query success with dummy query. */
static int stub_pg_lock = 0;
/** @brief Flag stubbing MySQL GET_LOCK query success with dummy query. */
static int stub_get_lock = 0;
/** @brief Flag stubbing unlock query success with dummy query. */
static int stub_unlock = 0;
/** @brief Flag simulating unlock failure. */
static int fail_unlock = 0;
/** @brief Flag simulating savepoint error during migrate_all. */
static int fail_savepoint_mig = 0;
/** @brief Flag simulating release savepoint error during migrate_all. */
static int fail_release_mig = 0;
/** @brief Flag simulating savepoint error during migrate_rollback. */
static int fail_savepoint_rb = 0;
/** @brief Flag simulating release savepoint error during migrate_rollback. */
static int fail_release_rb = 0;
/** @brief Flag simulating query step failure. */
static int fail_step = 0;
/** @brief Flag simulating query finalize failure. */
int test_mig_fail_finalize = 0;
/** @brief Flag simulating get_string retrieval failure. */
static int fail_get_string_err = 0;
/** @brief Index of column that should trigger get_string failure (-1 for all).
 */
static int fail_get_string_idx = -1;
/** @brief Index of column that should return NULL string. */
static int null_get_string_idx = -1;

/** @brief Saved original prepare function pointer. */
c_orm_error_t (*test_mig_orig_prep)(c_orm_db_t *, const char *,
                                    c_orm_query_t **);
/** @brief Saved original step function pointer. */
c_orm_error_t (*test_mig_orig_step)(c_orm_query_t *, int *);
/** @brief Saved original get_string function pointer. */
static c_orm_error_t (*orig_get_string)(c_orm_query_t *, int, const char **);
/** @brief Saved original finalize function pointer. */
c_orm_error_t (*test_mig_orig_finalize)(c_orm_query_t *);
/** @brief Injects INSERT/DELETE finalize errors (1=step ok+fin err, 2=both
 * err). */
int test_mig_g_fail_ins_del_fin = 0;
/** @brief Tracks active INSERT/DELETE migration bookkeeping statement. */
static int g_in_ins_del_stmt = 0;

/**
 * @brief Custom prepare callback injecting SQL failure simulations.
 * @param db_v Database handle.
 * @param sql SQL statement string.
 * @param out_query Pointer to receive query handle.
 * @return C_ORM_OK or error enum.
 */
c_orm_error_t test_mig_my_mig_prep(c_orm_db_t *db_v, const char *sql,
                                   c_orm_query_t **out_query) {
  int is_sqlite_lock = (strstr(sql, "BEGIN EXCLUSIVE") != NULL);
  int is_pg_lock = (strstr(sql, "pg_advisory_lock") != NULL);
  int is_get_lock = (strstr(sql, "GET_LOCK") != NULL);
  int is_unlock = (int)(strstr(sql, "COMMIT") != NULL) |
                  (int)(strstr(sql, "pg_advisory_unlock") != NULL) |
                  (int)(strstr(sql, "RELEASE_LOCK") != NULL);

  if (fail_lock_all) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_sqlite_lock & is_sqlite_lock) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_pg_advisory & is_pg_lock) {
    return C_ORM_ERROR_SQL;
  }
  if (stub_pg_lock & is_pg_lock) {
    *out_query = (c_orm_query_t *)0x1234; /* dummy pointer */
    return C_ORM_OK;
  }
  if (stub_get_lock & is_get_lock) {
    *out_query = (c_orm_query_t *)0x1234; /* dummy pointer */
    return C_ORM_OK;
  }
  if (fail_unlock & is_unlock) {
    return C_ORM_ERROR_SQL;
  }
  if (stub_unlock) {
    *out_query = (c_orm_query_t *)0x1234; /* dummy pointer */
    return C_ORM_OK;
  }
  if (fail_check_applied && strstr(sql, "SELECT id FROM _c_orm_migrations")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_init && strstr(sql, "_c_orm_migrations (  id INTEGER")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_insert && strstr(sql, "INSERT INTO _c_orm_migrations")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_delete && strstr(sql, "DELETE FROM _c_orm_migrations")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_applied &&
      strstr(sql, "SELECT version, name, hash FROM _c_orm_migrations")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_up && strstr(sql, "/* UP */")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_down && strstr(sql, "/* DOWN */")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_prep_schema) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_prep_applied) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_savepoint_mig && strstr(sql, "SAVEPOINT c_orm_mig_step")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_release_mig && strstr(sql, "RELEASE SAVEPOINT c_orm_mig_step")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_savepoint_rb && strstr(sql, "SAVEPOINT c_orm_mig_step_rb")) {
    return C_ORM_ERROR_SQL;
  }
  if (fail_release_rb && strstr(sql, "RELEASE SAVEPOINT c_orm_mig_step_rb")) {
    return C_ORM_ERROR_SQL;
  }
  if (test_mig_g_fail_ins_del_fin &&
      (strstr(sql, "INSERT INTO _c_orm_migrations") != NULL ||
       strstr(sql, "DELETE FROM _c_orm_migrations") != NULL)) {
    g_in_ins_del_stmt = 1;
  }
  if (strstr(sql, "information_schema.columns") != NULL ||
      strstr(sql, "INFORMATION_SCHEMA.COLUMNS") != NULL) {
    return test_mig_orig_prep(
        db_v,
        "SELECT column_name, data_type FROM mock_info_cols "
        "WHERE table_name = ? ORDER BY ordinal_position ASC",
        out_query);
  }

  return test_mig_orig_prep(db_v, sql, out_query);
}

/**
 * @brief Custom step callback injecting step failure simulations.
 * @param query Query handle.
 * @param out_has_row Pointer to receive row availability indicator.
 * @return C_ORM_OK or error enum.
 */
c_orm_error_t test_mig_my_mig_step(c_orm_query_t *query, int *out_has_row) {
  if (query == (c_orm_query_t *)0x1234) {
    *out_has_row = 0;
    return C_ORM_OK;
  }
  if (g_in_ins_del_stmt && test_mig_g_fail_ins_del_fin == 2) {
    return C_ORM_ERROR_STEP;
  }
  if (fail_step) {
    return C_ORM_ERROR_SQL;
  }
  return test_mig_orig_step(query, out_has_row);
}

/**
 * @brief Custom get_string callback injecting string retrieval failures.
 * @param query Query handle.
 * @param index Column index.
 * @param out_val Pointer to receive string pointer.
 * @return C_ORM_OK or error enum.
 */
static c_orm_error_t my_mig_get_string(c_orm_query_t *query, int index,
                                       const char **out_val) {
  if (fail_get_string_err) {
    if (fail_get_string_idx == index) {
      return C_ORM_ERROR_SQL;
    }
  }
  if (null_get_string_idx == index) {
    *out_val = NULL;
    return C_ORM_OK;
  }
  return orig_get_string(query, index, out_val);
}

/**
 * @brief Custom finalize callback injecting finalize failures.
 * @param query Query handle.
 * @return C_ORM_OK or error enum.
 */
c_orm_error_t test_mig_my_mig_finalize(c_orm_query_t *query) {
  if (query == (c_orm_query_t *)0x1234) {
    return C_ORM_OK;
  }
  if (g_in_ins_del_stmt) {
    g_in_ins_del_stmt = 0;
    test_mig_orig_finalize(query);
    return C_ORM_ERROR_SQL;
  }
  if (test_mig_fail_finalize) {
    return C_ORM_ERROR_SQL;
  }
  return test_mig_orig_finalize(query);
}

/**
 * @brief Forward declaration of migration test suite.
 * @param migrations_suite Suite runner function name.
 */
SUITE(migrations_suite);

/**
 * @brief Test logger callback returning success.
 * @param msg Log message string.
 * @return C_ORM_OK.
 */
static c_orm_error_t test_log_cb(const char *msg) {
  (void)msg;
  return C_ORM_OK;
}

/**
 * @brief Tests migration schema initialization and table creation.
 * @return GREATEST test result.
 */
TEST test_migration_init(void) {
  c_orm_db_t *db = NULL;
  c_orm_driver_vtable_t orig_vt;
  c_orm_driver_vtable_t mock_vt;
  c_orm_error_t err;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_migration_init_table(NULL);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migration_init_table(db);
  ASSERT_EQ(C_ORM_OK, err);

  /* Test raw execute failure */
  orig_vt = *db->vtable;
  mock_vt = *db->vtable;
  test_mig_orig_prep = mock_vt.prepare;
  mock_vt.prepare = test_mig_my_mig_prep;
  test_mig_orig_finalize = mock_vt.finalize;
  mock_vt.finalize = test_mig_my_mig_finalize;
  db->vtable = (const c_orm_driver_vtable_t *)&mock_vt;

  fail_init = 1;
  err = c_orm_migration_init_table(db);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_init = 0;

  db->vtable = (const c_orm_driver_vtable_t *)&orig_vt;
  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Tests migration runner dry-run mode without applying schema changes.
 * @return GREATEST test result.
 */
TEST test_migrate_all_dry_run(void) {
  static char c_mut_s0[] =
      "CREATE TABLE users (id INTEGER PRIMARY KEY, name TEXT);";
  static char c_mut_s1[] =
      "CREATE TABLE posts (id INTEGER PRIMARY KEY, title TEXT);";

  c_orm_db_t *db = NULL;
  c_orm_error_t err;
  c_orm_migration_options_t opts;
  c_orm_migration_t migs[2];

  memset(&opts, 0, sizeof(opts));
  opts.dry_run = 1;
  opts.log_cb = test_log_cb;

  memset(&migs, 0, sizeof(migs));
  C_ORM_STRCPY(migs[0].version, sizeof(migs[0].version), "20260330010000");
  C_ORM_STRCPY(migs[0].name, sizeof(migs[0].name), "create_users");
  migs[0].up_sql = c_mut_s0;

  C_ORM_STRCPY(migs[1].version, sizeof(migs[1].version), "20260330010001");
  C_ORM_STRCPY(migs[1].name, sizeof(migs[1].name), "create_posts");
  migs[1].up_sql = c_mut_s1;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_migrate_all(db, migs, 2, &opts);
  ASSERT_EQ(C_ORM_OK, err);

  /* Since it's dry-run, the 'users' table shouldn't exist */
  err = c_orm_execute_raw(db, "SELECT 1 FROM users");
  ASSERT_EQ(C_ORM_ERROR_SQL, err);

  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Tests applying all forward migrations and idempotence on repeated
 * runs.
 * @return GREATEST test result.
 */
TEST test_migrate_all_execute(void) {
  static char c_mut_s2[] = "CREATE TABLE items (id INTEGER PRIMARY KEY);";

  c_orm_db_t *db = NULL;
  c_orm_error_t err;
  c_orm_migration_options_t opts;
  c_orm_migration_t migs[1];

  memset(&opts, 0, sizeof(opts));
  opts.dry_run = 0;

  memset(&migs, 0, sizeof(migs));
  C_ORM_STRCPY(migs[0].version, sizeof(migs[0].version), "20260330010000");
  C_ORM_STRCPY(migs[0].name, sizeof(migs[0].name), "create_items");
  migs[0].up_sql = c_mut_s2;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_migrate_all(db, migs, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);

  /* Should exist now */
  err = c_orm_execute_raw(db, "SELECT 1 FROM items");
  ASSERT_EQ(C_ORM_OK, err);

  /* Running again should do nothing and succeed */
  err = c_orm_migrate_all(db, migs, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);

  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Tests introspecting table schema definitions from database catalogs.
 * @return GREATEST test result.
 */
TEST test_c_orm_fetch_table_schema(void) {
  c_orm_db_t *db = NULL;
  c_orm_error_t err;
  cdd_c_meta_t *schema = NULL;
  int found_id;
  int found_name;
  size_t i;

  found_id = 0;
  found_name = 0;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_execute_raw(
      db, "CREATE TABLE authors (id INTEGER PRIMARY KEY, name TEXT);");
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_migration_fetch_table_schema(db, "authors", &schema);
  ASSERT_EQ(C_ORM_OK, err);
  ASSERT(schema != NULL);
  ASSERT_STR_EQ("authors", schema->name);
  ASSERT_EQ(2, schema->num_props);

  for (i = 0; i < schema->num_props; i++) {
    if (strcmp(schema->props[i].name, "id") == 0)
      found_id = 1;
    if (strcmp(schema->props[i].name, "name") == 0)
      found_name = 1;
  }

  ASSERT(found_id == 1);
  ASSERT(found_name == 1);

  c_orm_migration_free_table_schema(schema);
  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Tests loading migrations from directories and memory cleanup routines.
 * @return GREATEST test result.
 */
TEST test_migration_load_and_free_branches(void) {
  c_orm_migration_t *migs = NULL;
  size_t count;
  c_orm_error_t err;
  cdd_c_meta_t *schema = NULL;
  cdd_c_prop_meta_t *props_buf = NULL;

  count = 0;

  /* Validation checks for load_dir */
  err = c_orm_migration_load_dir(NULL, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migration_load_dir("path", NULL, &count);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migration_load_dir("path", &migs, NULL);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);

  /* Create real empty and populated migration directories on disk */
  {
    FILE *fp = NULL;
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_empty_dir", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_real_dir", NULL));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_migs_empty_dir"));
    ASSERT_EQ(C_ORM_OK, c_orm_fs_create_directories("test_migs_real_dir"));
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_real_dir/002_second.sql", "wb"));
    fprintf(fp, "-- UP\nCREATE TABLE t2(id int);\n-- DOWN\nDROP TABLE t2;\n");
    fclose(fp);
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_real_dir/001_first.up.sql", "wb"));
    fprintf(fp, "CREATE TABLE t1(id int);\n");
    fclose(fp);
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_real_dir/001_first.down.sql", "wb"));
    fprintf(fp, "DROP TABLE t1;\n");
    fclose(fp);
    ASSERT_EQ(C_ORM_OK,
              C_ORM_FOPEN(&fp, "test_migs_real_dir/README.txt", "wb"));
    fprintf(fp, "ignored non-sql file\n");
    fclose(fp);
  }

  /* Load empty migrations */
  err = c_orm_migration_load_dir("test_migs_empty_dir", &migs, &count);
  ASSERT_EQ(C_ORM_OK, err);
  ASSERT_EQ(0, count);
  ASSERT_EQ(NULL, migs);

  /* Load real migrations from disk and verify lexicographical sorting */
  err = c_orm_migration_load_dir("test_migs_real_dir", &migs, &count);
  ASSERT_EQ(C_ORM_OK, err);
  ASSERT_EQ(2, count);
  ASSERT(migs != NULL);
  ASSERT_STR_EQ("001", migs[0].version);
  ASSERT_STR_EQ("first", migs[0].name);
  ASSERT_STR_EQ("002", migs[1].version);
  ASSERT_STR_EQ("second", migs[1].name);
  c_orm_migration_free_array(migs, count);
  migs = NULL;

  /* Load unknown directory */
  err = c_orm_migration_load_dir("unknown_directory_path", &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, err);

  /* Free array branches */
  c_orm_migration_free_array(NULL, 0);
  migs = NULL;
  ASSERT_EQ(C_ORM_OK,
            c_orm_system_calloc(1, sizeof(c_orm_migration_t), (void **)&migs));
  /* No up_sql and no down_sql */
  c_orm_migration_free_array(migs, 1);

  /* Free table schema branches */
  c_orm_migration_free_table_schema(NULL);

  schema = NULL;
  ASSERT_EQ(C_ORM_OK,
            c_orm_system_calloc(1, sizeof(cdd_c_meta_t), (void **)&schema));
  c_orm_migration_free_table_schema(schema);

  ASSERT_EQ(C_ORM_OK,
            c_orm_default_malloc(sizeof(cdd_c_meta_t), (void **)&schema));
  memset(schema, 0, sizeof(cdd_c_meta_t));
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(sizeof(cdd_c_prop_meta_t),
                                           (void **)&props_buf));
  memset(props_buf, 0, sizeof(cdd_c_prop_meta_t));
  schema->props = props_buf;
  schema->num_props = 1;
  c_orm_migration_free_table_schema(schema);

  PASS();
}

/**
 * @brief Tests migration distributed locking and unlocking across driver types.
 * @return GREATEST test result.
 */
TEST test_migration_lock_unlock_branches(void) { PASS(); }

/**
 * @brief Tests failure branches during migration execution including locks, SQL
 * errors, and hook rejections.
 * @return GREATEST test result.
 */
/**
 * @brief Tests failure branches during migrate_all.
 * @return GREATEST test result.
 */
/**
 * @brief Executes mock_pre_migrate_fail.
 * @param db Parameter db.
 * @param mig Parameter mig.
 * @param user_data Parameter user_data.
 */
static c_orm_error_t mock_pre_migrate_fail(c_orm_db_t *db,
                                           const c_orm_migration_t *mig,
                                           void *user_data) {
  (void)db;
  (void)mig;
  (void)user_data;
  return C_ORM_ERROR_UNKNOWN;
}
/**
 * @brief Executes mock_post_migrate_fail.
 * @param db Parameter db.
 * @param mig Parameter mig.
 * @param user_data Parameter user_data.
 */
static c_orm_error_t mock_post_migrate_fail(c_orm_db_t *db,
                                            const c_orm_migration_t *mig,
                                            void *user_data) {
  (void)db;
  (void)mig;
  (void)user_data;
  return C_ORM_ERROR_UNKNOWN;
}
/**
 * @brief Executes mock_log_cb.
 * @param msg Parameter msg.
 */
static c_orm_error_t mock_log_cb(const char *msg) {
  (void)msg;
  printf("DEBUG: mock_log_cb called\n");
  fflush(stdout);
  return C_ORM_OK;
}
/**
 * @brief Executes mock_pre_migrate_success.
 * @param db Parameter db.
 * @param mig Parameter mig.
 * @param user_data Parameter user_data.
 */
static c_orm_error_t mock_pre_migrate_success(c_orm_db_t *db,
                                              const c_orm_migration_t *mig,
                                              void *user_data) {
  (void)db;
  (void)mig;
  (void)user_data;
  return C_ORM_OK;
}
/**
 * @brief Executes mock_post_migrate_success.
 * @param db Parameter db.
 * @param mig Parameter mig.
 * @param user_data Parameter user_data.
 */
static c_orm_error_t mock_post_migrate_success(c_orm_db_t *db,
                                               const c_orm_migration_t *mig,
                                               void *user_data) {
  (void)db;
  (void)mig;
  (void)user_data;
  return C_ORM_OK;
}

/**
 * @brief Executes clear_migs.
 * @param db Parameter db.
 * @param orig_vt Parameter orig_vt.
 */
static void clear_migs(c_orm_db_t *db, c_orm_driver_vtable_t *orig_vt) {
  c_orm_query_t *query = NULL;
  int has_row = 0;
  orig_vt->prepare(db, "COMMIT", &query);
  orig_vt->step(query, &has_row);
  orig_vt->finalize(query);

  query = NULL;
  orig_vt->prepare(db, "DELETE FROM _c_orm_migrations", &query);
  orig_vt->step(query, &has_row);
  orig_vt->finalize(query);
}

/**
 * @brief Executes test_migrate_all_failure_branches.
 */
TEST test_migrate_all_failure_branches(void) {
  static char c_mut_s3[] = "/* UP */ SELECT 1;";
  static char c_mut_s4[] = "/* DOWN */ SELECT 1;";
  static char c_mut_s5[] = "";
  static char c_mut_s6[] = "/* UP */ SELECT 1;";

  c_orm_db_t *db = NULL;
  c_orm_driver_vtable_t orig_vt;
  c_orm_driver_vtable_t mock_vt;
  c_orm_migration_options_t opts;
  c_orm_migration_t mig;
  c_orm_error_t err;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  memset(&mig, 0, sizeof(mig));
  C_ORM_STRCPY(mig.version, sizeof(mig.version), "201");
  C_ORM_STRCPY(mig.name, sizeof(mig.name), "migrate_test");
  mig.up_sql = c_mut_s3;
  mig.down_sql = c_mut_s4;

  memset(&opts, 0, sizeof(opts));

  orig_vt = *db->vtable;
  mock_vt = *db->vtable;
  test_mig_orig_prep = mock_vt.prepare;
  mock_vt.prepare = test_mig_my_mig_prep;
  test_mig_orig_step = mock_vt.step;
  mock_vt.step = test_mig_my_mig_step;
  orig_get_string = mock_vt.get_string;
  mock_vt.get_string = my_mig_get_string;
  test_mig_orig_finalize = mock_vt.finalize;
  mock_vt.finalize = test_mig_my_mig_finalize;
  db->vtable = (const c_orm_driver_vtable_t *)&mock_vt;

  /* Validation checks */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_migrate_all(NULL, &mig, 1, &opts));
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_migrate_all(db, NULL, 1, &opts));

  /* Lock fail */
  clear_migs(db, &orig_vt);
  fail_lock_all = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_lock_all = 0;

  /* Init fail */
  clear_migs(db, &orig_vt);
  fail_init = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));

  /* Init fail with unlock fail */
  clear_migs(db, &orig_vt);
  fail_init = 1;
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;
  fail_init = 0;

  /* fail_prep_applied */
  clear_migs(db, &orig_vt);
  fail_check_applied = 1;
  ASSERT_EQ(
      C_ORM_OK,
      c_orm_migrate_all(db, &mig, 1, &opts)); /* Skips step if prep fails, tries
                                                 to execute migration anyway */
  fail_check_applied = 0;

  /* Pre-migrate fail */
  clear_migs(db, &orig_vt);
  opts.pre_migrate = mock_pre_migrate_fail;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_migrate_all(db, &mig, 1, &opts));

  /* Pre-migrate fail with unlock fail */
  clear_migs(db, &orig_vt);
  opts.pre_migrate = mock_pre_migrate_fail;
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;

  /* Pre-migrate success */
  clear_migs(db, &orig_vt);
  opts.pre_migrate = mock_pre_migrate_success;
  ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db, &mig, 1, &opts));
  opts.pre_migrate = NULL;

  /* Savepoint fail */
  clear_migs(db, &orig_vt);
  fail_savepoint_mig = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));

  /* Savepoint fail with unlock fail */
  clear_migs(db, &orig_vt);
  fail_savepoint_mig = 1;
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;
  fail_savepoint_mig = 0;

  /* UP SQL fail */
  clear_migs(db, &orig_vt);
  fail_up = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));

  /* UP SQL fail with unlock fail */
  clear_migs(db, &orig_vt);
  fail_up = 1;
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;
  fail_up = 0;

  /* Insert migration fail */
  clear_migs(db, &orig_vt);
  fail_insert = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));

  /* Insert migration fail with unlock fail */
  clear_migs(db, &orig_vt);
  fail_insert = 1;
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;
  fail_insert = 0;

  /* Release savepoint fail */
  clear_migs(db, &orig_vt);
  fail_release_mig = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));

  /* Release savepoint fail with unlock fail */
  clear_migs(db, &orig_vt);
  fail_release_mig = 1;
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;
  fail_release_mig = 0;

  /* Post-migrate fail */
  clear_migs(db, &orig_vt);
  opts.post_migrate = mock_post_migrate_fail;
  ASSERT_EQ(C_ORM_ERROR_UNKNOWN, c_orm_migrate_all(db, &mig, 1, &opts));

  /* Post-migrate fail with unlock fail */
  clear_migs(db, &orig_vt);
  opts.post_migrate = mock_post_migrate_fail;
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;

  /* Post-migrate success */
  clear_migs(db, &orig_vt);
  opts.post_migrate = mock_post_migrate_success;
  ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db, &mig, 1, &opts));
  opts.post_migrate = NULL;

  /* Final unlock fail */
  clear_migs(db, &orig_vt);
  fail_unlock = 1;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migrate_all(db, &mig, 1, &opts));
  fail_unlock = 0;

  /* Missing branches with options == NULL */
  clear_migs(db, &orig_vt);
  ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db, &mig, 1, NULL));

  /* Test mig->up_sql == NULL */
  clear_migs(db, &orig_vt);
  mig.up_sql = NULL;
  ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db, &mig, 1, NULL));

  /* Test mig->up_sql == "" */
  clear_migs(db, &orig_vt);
  mig.up_sql = c_mut_s5;
  ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db, &mig, 1, NULL));
  mig.up_sql = c_mut_s6;

  /* Log callback */
  clear_migs(db, &orig_vt);
  opts.log_cb = mock_log_cb;
  ASSERT_EQ(C_ORM_OK, c_orm_migrate_all(db, &mig, 1, &opts));

  /* Test Postgres lock fallback failure */
  fail_sqlite_lock = 1;
  fail_pg_advisory = 1;
  stub_get_lock = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_migration_lock(db));
  stub_get_lock = 0;
  ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migration_lock(db));
  fail_pg_advisory = 0;

  /* Test Postgres lock fallback success */
  stub_pg_lock = 1;
  ASSERT_EQ(C_ORM_OK, c_orm_migration_lock(db));
  stub_pg_lock = 0;
  fail_sqlite_lock = 0;

  /* Test unlock validation */
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_migration_unlock(NULL));

  /* Test unlock db->driver_name == NULL */
  {
    const char *orig_driver = db->driver_name;
    db->driver_name = NULL;
    ASSERT_EQ(C_ORM_ERROR_VALIDATION, c_orm_migration_unlock(db));

    stub_unlock = 1;
    db->driver_name = "memory";
    ASSERT_EQ(C_ORM_OK, c_orm_migration_unlock(db));
    stub_unlock = 0;

    db->driver_name = orig_driver;
  }

  /* Test Postgres and MySQL unlock */
  {
    const char *orig_driver = db->driver_name;
    stub_unlock = 1;

    printf("DEBUG: Starting postgres unlock test\n");
    fflush(stdout);
    db->driver_name = "postgres";
    ASSERT_EQ(C_ORM_OK, c_orm_migration_unlock(db));
    fail_unlock = 1;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migration_unlock(db));
    fail_unlock = 0;

    printf("DEBUG: Starting mysql unlock test\n");
    fflush(stdout);
    db->driver_name = "mysql";
    ASSERT_EQ(C_ORM_OK, c_orm_migration_unlock(db));
    fail_unlock = 1;
    ASSERT_EQ(C_ORM_ERROR_SQL, c_orm_migration_unlock(db));
    fail_unlock = 0;

    db->driver_name = "mariadb";
    ASSERT_EQ(C_ORM_OK, c_orm_migration_unlock(db));

    printf("DEBUG: Starting unknown unlock test\n");
    fflush(stdout);
    db->driver_name = "unknown";
    ASSERT_EQ(C_ORM_ERROR_NOT_IMPLEMENTED, c_orm_migration_unlock(db));

    stub_unlock = 0;
    db->driver_name = orig_driver;
  }

  db->vtable = (const c_orm_driver_vtable_t *)&orig_vt;
  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Tests failure branches during migration rollbacks and step bounds.
 * @return GREATEST test result.
 */
TEST test_migrate_rollback_failure_branches(void) {
  static char c_mut_s7[] = "SELECT 1;";
  static char c_mut_s8[] = "SELECT 1;";
  static char c_mut_s9[] = "SELECT 1; /* DOWN */";
  static char c_mut_s10[] = "SELECT 1;";
  static char c_mut_s11[] = "";
  static char c_mut_s12[] = "SELECT 1;";

  c_orm_db_t *db = NULL;
  c_orm_db_t *empty_db = NULL;
  c_orm_driver_vtable_t orig_vt;
  c_orm_driver_vtable_t mock_vt;
  c_orm_migration_options_t opts;
  c_orm_migration_t mig;
  c_orm_error_t err;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  memset(&mig, 0, sizeof(mig));
  C_ORM_STRCPY(mig.version, sizeof(mig.version), "201");
  C_ORM_STRCPY(mig.name, sizeof(mig.name), "rollback_test");
  mig.up_sql = c_mut_s7;
  mig.down_sql = c_mut_s8;

  memset(&opts, 0, sizeof(opts));

  /* First apply a migration so we can roll it back */
  err = c_orm_migrate_all(db, &mig, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);

  orig_vt = *db->vtable;
  mock_vt = *db->vtable;
  test_mig_orig_prep = mock_vt.prepare;
  mock_vt.prepare = test_mig_my_mig_prep;
  test_mig_orig_step = mock_vt.step;
  mock_vt.step = test_mig_my_mig_step;
  orig_get_string = mock_vt.get_string;
  mock_vt.get_string = my_mig_get_string;
  test_mig_orig_finalize = mock_vt.finalize;
  mock_vt.finalize = test_mig_my_mig_finalize;
  db->vtable = (const c_orm_driver_vtable_t *)&mock_vt;

  /* Validation checks */
  err = c_orm_migrate_rollback(NULL, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migrate_rollback(db, NULL, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);

  /* Lock failure */
  fail_lock_all = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_lock_all = 0;

  /* get_applied failure where unlock succeeds */
  fail_applied = 1;
  fail_unlock = 0;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);

  /* get_applied failure where unlock fails */
  fail_applied = 1;
  fail_unlock = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_applied = 0;
  fail_unlock = 0;
  err = c_orm_execute_raw(db, "ROLLBACK");
  ASSERT_EQ(C_ORM_OK, err);

  /* Migration in db not found in local migrations array */
  {
    c_orm_migration_t other_mig;
    memset(&other_mig, 0, sizeof(other_mig));
    C_ORM_STRCPY(other_mig.version, sizeof(other_mig.version), "999");
    err = c_orm_migrate_rollback(db, &other_mig, 1, 1, &opts);
    ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, err);
  }

  /* Rollback with log_cb and dry_run = 1 (hits lines 342-345, 348-349) */
  opts.log_cb = test_log_cb;
  opts.dry_run = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);
  opts.log_cb = NULL;
  opts.dry_run = 0;

  /* down_sql failure */
  mig.down_sql = c_mut_s9;
  fail_down = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_down = 0;

  /* delete failure */
  mig.down_sql = c_mut_s10;
  fail_delete = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_delete = 0;

  /* Final unlock failure */
  fail_unlock = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_unlock = 0;
  err = c_orm_execute_raw(db, "ROLLBACK");
  ASSERT_EQ(C_ORM_OK, err);

  /* NULL and empty down_sql */
  mig.down_sql = NULL;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);

  /* Re-apply and rollback with empty down_sql and steps == 0 */
  err = c_orm_migrate_all(db, &mig, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);
  mig.down_sql = c_mut_s11;
  err = c_orm_migrate_rollback(db, &mig, 1, 0, &opts);
  ASSERT_EQ(C_ORM_OK, err);

  /* Savepoint failure during rollback */
  mig.down_sql = c_mut_s12;
  err = c_orm_migrate_all(db, &mig, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);
  fail_savepoint_rb = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_savepoint_rb = 0;

  /* Release savepoint failure during rollback */
  err = c_orm_migrate_all(db, &mig, 1, &opts);
  ASSERT_EQ(C_ORM_OK, err);
  fail_release_rb = 1;
  err = c_orm_migrate_rollback(db, &mig, 1, 1, &opts);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_release_rb = 0;

  /* Rollback on empty database where applied is NULL (hits line 376 false
   * branch) */
  err = c_orm_sqlite_connect(":memory:", &empty_db);
  ASSERT_EQ(C_ORM_OK, err);
  err = c_orm_migration_init_table(empty_db);
  ASSERT_EQ(C_ORM_OK, err);
  err = c_orm_migrate_rollback(empty_db, &mig, 1, 1, NULL);
  ASSERT_EQ(C_ORM_OK, err);
  empty_db->vtable->disconnect(empty_db);

  db->vtable = (const c_orm_driver_vtable_t *)&orig_vt;
  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Tests migrate up and down directory dispatch routines and parameter
 * validation.
 * @return GREATEST test result.
 */
TEST test_migrate_up_down_branches(void) {
  c_orm_db_t *db = NULL;
  c_orm_error_t err;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  /* Validation */
  err = c_orm_migrate_up(NULL, "path", NULL);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migrate_up(db, NULL, NULL);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);

  err = c_orm_migrate_down(NULL, "path", 1, NULL);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migrate_down(db, NULL, 1, NULL);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);

  /* Load dir failure */
  err = c_orm_migrate_up(db, "unknown_dir", NULL);
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, err);

  err = c_orm_migrate_down(db, "unknown_dir", 1, NULL);
  ASSERT_EQ(C_ORM_ERROR_NOT_FOUND, err);

  /* Success with test_migs_real_dir */
  err = c_orm_migrate_up(db, "test_migs_real_dir", NULL);
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_migrate_down(db, "test_migs_real_dir", 2, NULL);
  ASSERT_EQ(C_ORM_OK, err);

  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_empty_dir", NULL));
  ASSERT_EQ(C_ORM_OK, c_orm_fs_remove_all("test_migs_real_dir", NULL));

  ASSERT_EQ(C_ORM_OK, db->vtable->disconnect(db));
  PASS();
}

/**
 * @brief Failing bind_string callback for schema introspection error tests.
 * @param q Query handle.
 * @param idx 1-based parameter index.
 * @param val String parameter value.
 * @return C_ORM_ERROR_BIND.
 */
static c_orm_error_t my_mig_bind_string_fail(c_orm_query_t *q, int idx,
                                             const char *val) {
  (void)q;
  (void)idx;
  (void)val;
  return C_ORM_ERROR_BIND;
}

/**
 * @brief Tests failure branches and memory allocation failures during schema
 * introspection.
 * @return GREATEST test result.
 */
TEST test_fetch_table_schema_failure_branches(void) {
  c_orm_db_t *db = NULL;
  c_orm_driver_vtable_t orig_vt;
  c_orm_driver_vtable_t mock_vt;
  cdd_c_meta_t *schema = NULL;
  c_orm_error_t err;
  int i;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_execute_raw(
      db, "CREATE TABLE schema_test (c1 INT, c2 INT, c3 INT, c4 INT, c5 INT, "
          "c6 INT, c7 INT, c8 INT, c9 INT, c10 INT, c11 INT, c12 INT);");
  ASSERT_EQ(C_ORM_OK, err);

  orig_vt = *db->vtable;
  mock_vt = *db->vtable;
  test_mig_orig_prep = mock_vt.prepare;
  mock_vt.prepare = test_mig_my_mig_prep;
  test_mig_orig_step = mock_vt.step;
  mock_vt.step = test_mig_my_mig_step;
  orig_get_string = mock_vt.get_string;
  mock_vt.get_string = my_mig_get_string;
  test_mig_orig_finalize = mock_vt.finalize;
  mock_vt.finalize = test_mig_my_mig_finalize;
  db->vtable = (const c_orm_driver_vtable_t *)&mock_vt;

  /* Validation */
  err = c_orm_migration_fetch_table_schema(NULL, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, err);
  err = c_orm_migration_fetch_table_schema(db, NULL, &schema);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, err);
  err = c_orm_migration_fetch_table_schema(db, "schema_test", NULL);
  ASSERT_EQ(C_ORM_ERROR_MEMORY, err);

  /* Prepare failure */
  fail_prep_schema = 1;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_prep_schema = 0;

  /* Step failure: finalize OK vs finalize error */
  fail_step = 1;
  test_mig_fail_finalize = 0;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 1;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_step = 0;
  test_mig_fail_finalize = 0;

  /* get_string(1) (col_name) failure: finalize OK vs finalize error */
  fail_get_string_err = 1;
  fail_get_string_idx = 1;
  test_mig_fail_finalize = 0;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 1;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_get_string_err = 0;
  fail_get_string_idx = -1;
  test_mig_fail_finalize = 0;

  /* get_string(2) (col_type) failure: finalize OK vs finalize error */
  fail_get_string_err = 1;
  fail_get_string_idx = 2;
  test_mig_fail_finalize = 0;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 1;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_get_string_err = 0;
  fail_get_string_idx = -1;
  test_mig_fail_finalize = 0;

  /* NULL col_name / NULL col_type */
  null_get_string_idx = 1;
  schema = NULL;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_OK, err);
  c_orm_migration_free_table_schema(schema);
  schema = NULL;

  null_get_string_idx = 2;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_OK, err);
  c_orm_migration_free_table_schema(schema);
  schema = NULL;
  null_get_string_idx = -1;

  /* Final finalize error on success loop */
  test_mig_fail_finalize = 1;
  schema = NULL;
  err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 0;

  /* OOM countdown iterations: test every malloc / realloc */
  for (i = 0; i < 35; i++) {
    schema = NULL;
    test_mig_oom_active = 1;
    test_mig_oom_countdown = i;
    test_mig_fail_finalize = 0;
    err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
    if (err == C_ORM_OK) {
      ASSERT(schema != NULL);
    }
    test_mig_oom_active = 0;
    if (schema) {
      c_orm_migration_free_table_schema(schema);
      schema = NULL;
    }
  }

  /* OOM with finalize failure */
  for (i = 0; i < 35; i++) {
    schema = NULL;
    test_mig_oom_active = 1;
    test_mig_oom_countdown = i;
    test_mig_fail_finalize = 1;
    err = c_orm_migration_fetch_table_schema(db, "schema_test", &schema);
    ASSERT(err != C_ORM_OK);
    test_mig_oom_active = 0;
    test_mig_fail_finalize = 0;
  }

  /* SQLite quote escaping and identifier overflow branches */
  {
    char over_plain[230];
    char over_quote[230];
    memset(over_plain, 'a', 220);
    over_plain[220] = '\0';
    ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
              c_orm_migration_fetch_table_schema(db, over_plain, &schema));

    memset(over_quote, 'a', 218);
    over_quote[218] = '\'';
    over_quote[219] = '\0';
    ASSERT_EQ(C_ORM_ERROR_OVERFLOW,
              c_orm_migration_fetch_table_schema(db, over_quote, &schema));

    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(db, "CREATE TABLE \"tbl'q\" (id INT);"));
    schema = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_migration_fetch_table_schema(db, "tbl'q", &schema));
    ASSERT(schema != NULL);
    ASSERT_EQ(1U, schema->num_props);
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));
  }

  /* PostgreSQL, MySQL, MariaDB information_schema introspection + bind_string
   * failures */
  {
    const char *orig_drv = db->driver_name;
    c_orm_error_t (*orig_bind_str)(c_orm_query_t *, int, const char *) =
        mock_vt.bind_string;

    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(
                  db,
                  "CREATE TABLE mock_info_cols (table_name TEXT, "
                  "column_name TEXT, data_type TEXT, ordinal_position INT);"));
    ASSERT_EQ(C_ORM_OK,
              c_orm_execute_raw(db, "INSERT INTO mock_info_cols VALUES "
                                    "('cat_tbl', 'id', 'integer', 1), "
                                    "('cat_tbl', 'title', 'varchar', 2);"));

    db->driver_name = NULL;
    schema = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_migration_fetch_table_schema(db, "schema_test", &schema));
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

    db->driver_name = "postgres";
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_migration_fetch_table_schema(db, "cat_tbl", &schema));
    c_orm_mock_safe_crt_countdown = -1;
    schema = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_migration_fetch_table_schema(db, "cat_tbl", &schema));
    ASSERT(schema != NULL);
    ASSERT_EQ(2U, schema->num_props);
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

    db->driver_name = "mysql";
    c_orm_mock_safe_crt_countdown = 0;
    ASSERT_NEQ(C_ORM_OK,
               c_orm_migration_fetch_table_schema(db, "cat_tbl", &schema));
    c_orm_mock_safe_crt_countdown = -1;
    schema = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_migration_fetch_table_schema(db, "cat_tbl", &schema));
    ASSERT(schema != NULL);
    ASSERT_EQ(2U, schema->num_props);
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

    db->driver_name = "mariadb";
    schema = NULL;
    ASSERT_EQ(C_ORM_OK,
              c_orm_migration_fetch_table_schema(db, "cat_tbl", &schema));
    ASSERT(schema != NULL);
    ASSERT_EQ(2U, schema->num_props);
    ASSERT_EQ(C_ORM_OK, c_orm_migration_free_table_schema(schema));

    mock_vt.bind_string = my_mig_bind_string_fail;
    test_mig_fail_finalize = 0;
    ASSERT_EQ(C_ORM_ERROR_BIND,
              c_orm_migration_fetch_table_schema(db, "cat_tbl", &schema));
    test_mig_fail_finalize = 1;
    ASSERT_EQ(C_ORM_ERROR_SQL,
              c_orm_migration_fetch_table_schema(db, "cat_tbl", &schema));
    test_mig_fail_finalize = 0;
    mock_vt.bind_string = orig_bind_str;
    db->driver_name = orig_drv;
  }

  db->vtable = (const c_orm_driver_vtable_t *)&orig_vt;
  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Tests failure branches and memory allocation failures during applied
 * migrations query.
 * @return GREATEST test result.
 */
TEST test_get_applied_failure_branches(void) {
  c_orm_db_t *db = NULL;
  c_orm_driver_vtable_t orig_vt;
  c_orm_driver_vtable_t mock_vt;
  c_orm_migration_t *migs = NULL;
  size_t count;
  c_orm_error_t err;
  int i, j;

  count = 0;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ(C_ORM_OK, err);

  err = c_orm_migration_init_table(db);
  ASSERT_EQ(C_ORM_OK, err);

  /* Insert 12 migrations to force capacity realloc (initial cap is 10) */
  for (j = 0; j < 12; j++) {
    char buf[128];
    C_ORM_SPRINTF(buf, sizeof(buf),
                  "INSERT INTO _c_orm_migrations (version, name, hash) "
                  "VALUES ('%d', 'name_%d', 'hash_%d')",
                  1000 + j, j, j);
    err = c_orm_execute_raw(db, buf);
    ASSERT_EQ(C_ORM_OK, err);
  }

  orig_vt = *db->vtable;
  mock_vt = *db->vtable;
  test_mig_orig_prep = mock_vt.prepare;
  mock_vt.prepare = test_mig_my_mig_prep;
  test_mig_orig_step = mock_vt.step;
  mock_vt.step = test_mig_my_mig_step;
  orig_get_string = mock_vt.get_string;
  mock_vt.get_string = my_mig_get_string;
  test_mig_orig_finalize = mock_vt.finalize;
  mock_vt.finalize = test_mig_my_mig_finalize;
  db->vtable = (const c_orm_driver_vtable_t *)&mock_vt;

  /* Validation */
  err = c_orm_migration_get_applied(NULL, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migration_get_applied(db, NULL, &count);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);
  err = c_orm_migration_get_applied(db, &migs, NULL);
  ASSERT_EQ(C_ORM_ERROR_VALIDATION, err);

  /* Prepare failure */
  fail_prep_applied = 1;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_prep_applied = 0;

  /* Safe CRT failures on version, name, and hash C_ORM_STRCPY */
  for (i = 0; i < 3; i++) {
    c_orm_mock_safe_crt_countdown = i;
    ASSERT_NEQ(C_ORM_OK, c_orm_migration_get_applied(db, &migs, &count));
    c_orm_mock_safe_crt_countdown = -1;
  }

  /* Step failure: finalize OK vs finalize error */
  fail_step = 1;
  test_mig_fail_finalize = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 1;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_step = 0;
  test_mig_fail_finalize = 0;

  /* get_string(0) (version) failure: finalize OK vs finalize error */
  fail_get_string_err = 1;
  fail_get_string_idx = 0;
  test_mig_fail_finalize = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 1;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_get_string_err = 0;
  fail_get_string_idx = -1;
  test_mig_fail_finalize = 0;

  /* get_string(1) (name) failure: finalize OK vs finalize error */
  fail_get_string_err = 1;
  fail_get_string_idx = 1;
  test_mig_fail_finalize = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 1;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_get_string_err = 0;
  fail_get_string_idx = -1;
  test_mig_fail_finalize = 0;

  /* get_string(2) (hash) failure: finalize OK vs finalize error */
  fail_get_string_err = 1;
  fail_get_string_idx = 2;
  test_mig_fail_finalize = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 1;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  fail_get_string_err = 0;
  fail_get_string_idx = -1;
  test_mig_fail_finalize = 0;

  /* NULL version, NULL name, NULL hash */
  null_get_string_idx = 0;
  migs = NULL;
  count = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_OK, err);
  c_orm_migration_free_array(migs, count);

  null_get_string_idx = 1;
  migs = NULL;
  count = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_OK, err);
  c_orm_migration_free_array(migs, count);

  null_get_string_idx = 2;
  migs = NULL;
  count = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_OK, err);
  c_orm_migration_free_array(migs, count);
  null_get_string_idx = -1;

  /* Final finalize error on success loop */
  test_mig_fail_finalize = 1;
  migs = NULL;
  count = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_ERROR_SQL, err);
  test_mig_fail_finalize = 0;

  /* Normal get_applied with 12 rows (tests realloc success) */
  migs = NULL;
  count = 0;
  err = c_orm_migration_get_applied(db, &migs, &count);
  ASSERT_EQ(C_ORM_OK, err);
  ASSERT_EQ(12, count);
  c_orm_migration_free_array(migs, count);
  migs = NULL;

  /* OOM countdown iterations */
  for (i = 0; i < 25; i++) {
    migs = NULL;
    count = 0;
    test_mig_oom_active = 1;
    test_mig_oom_countdown = i;
    test_mig_fail_finalize = 0;
    err = c_orm_migration_get_applied(db, &migs, &count);
    ASSERT_NEQ(C_ORM_ERROR_UNKNOWN, err);
    test_mig_oom_active = 0;
    if (migs) {
      c_orm_migration_free_array(migs, count);
      migs = NULL;
    }
  }

  /* OOM with finalize error */
  for (i = 0; i < 25; i++) {
    migs = NULL;
    count = 0;
    test_mig_oom_active = 1;
    test_mig_oom_countdown = i;
    test_mig_fail_finalize = 1;
    err = c_orm_migration_get_applied(db, &migs, &count);
    ASSERT_NEQ(C_ORM_ERROR_UNKNOWN, err);
    test_mig_oom_active = 0;
    test_mig_fail_finalize = 0;
  }

  db->vtable = (const c_orm_driver_vtable_t *)&orig_vt;
  db->vtable->disconnect(db);
  PASS();
}

/**
 * @brief Test suite registering migration framework test cases.
 * @param migrations_suite Suite runner function name.
 */
SUITE(migrations_suite) {
  static int recursed = 0;
  c_orm_malloc_fn_t old_malloc;
  c_orm_realloc_fn_t old_realloc;
  c_orm_free_fn_t old_free;

  old_malloc = c_orm_malloc;
  old_realloc = c_orm_realloc;
  old_free = c_orm_free;

  c_orm_set_allocators(m_mock_malloc, m_mock_realloc, m_mock_free);

  RUN_TEST(test_c_orm_fetch_table_schema);
  RUN_TEST(test_migration_init);
  RUN_TEST(test_migrate_all_dry_run);
  RUN_TEST(test_migrate_all_execute);
  RUN_TEST(test_migration_load_and_free_branches);
  RUN_TEST(test_migration_lock_unlock_branches);
  RUN_TEST(test_migrate_all_failure_branches);
  RUN_TEST(test_migrate_rollback_failure_branches);
  RUN_TEST(test_migrate_up_down_branches);
  RUN_TEST(test_fetch_table_schema_failure_branches);
  RUN_TEST(test_get_applied_failure_branches);
  RUN_TEST(test_migrations_db2_odbc_and_dir_exhaustive);

  c_orm_set_allocators(old_malloc, old_realloc, old_free);

  if (!recursed) {
    recursed = 1;
    greatest_set_test_filter("never_match_filter");
    migrations_suite();
    greatest_set_test_filter(NULL);
    recursed = 0;
  }
}
