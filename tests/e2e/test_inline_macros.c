/**
 * @file test_inline_macros.c
 * @brief Unit tests for C-ORM inline macros and model/view definitions.
 */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/* clang-format off */
#include "c_orm_api.h"
#include "c_orm_inline_macros.h"
#include "c_orm_struct.h"
#include "c_orm_sqlite.h"
#define GREATEST_USE_LONGJMP 0
#include <greatest.h>
#include "test_assert_zero_branch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/** @brief Spatial test model structure. */
struct SpatialModel {
  /** @brief Primary key identifier. */
  int32_t id;
  /** @brief Point coordinate structure. */
  c_orm_point_t point;
  /** @brief Polygon spatial structure. */
  c_orm_polygon_t polygon;
  /** @brief Double precision float value. */
  double dval;
  /** @brief Single precision float value. */
  float fval;
  /** @brief Nullable double precision pointer value. */
  double *ndval;
  /** @brief Binary large object payload. */
  c_orm_blob_t data;
};

/** @brief Column metadata array for SpatialModel. */
static const c_orm_column_meta_t SpatialModel_cols[] = {
    C_ORM_DEFINE_COLUMN("id", C_ORM_TYPE_INT32,
                        offsetof(struct SpatialModel, id), true, false, NULL,
                        false, false),
    C_ORM_DEFINE_COLUMN("point", C_ORM_TYPE_POINT,
                        offsetof(struct SpatialModel, point), false, false,
                        NULL, false, false),
    C_ORM_DEFINE_COLUMN("polygon", C_ORM_TYPE_POLYGON,
                        offsetof(struct SpatialModel, polygon), false, false,
                        NULL, false, false),
    C_ORM_DEFINE_COLUMN("dval", C_ORM_TYPE_DOUBLE,
                        offsetof(struct SpatialModel, dval), false, false, NULL,
                        false, false),
    C_ORM_DEFINE_COLUMN("fval", C_ORM_TYPE_FLOAT,
                        offsetof(struct SpatialModel, fval), false, false, NULL,
                        false, false),
    C_ORM_DEFINE_COLUMN("ndval", C_ORM_TYPE_DOUBLE,
                        offsetof(struct SpatialModel, ndval), false, true, NULL,
                        false, false),
    C_ORM_DEFINE_COLUMN("data", C_ORM_TYPE_BLOB,
                        offsetof(struct SpatialModel, data), false, false, NULL,
                        false, false)};

/** @brief Table metadata for SpatialModel. */
static const c_orm_table_meta_t SpatialModel_meta = C_ORM_DEFINE_MODEL(
    "spatial_models", SpatialModel_cols, 7, sizeof(struct SpatialModel),
    "SELECT * FROM spatial_models", "SELECT * FROM spatial_models WHERE id = ?",
    "INSERT INTO spatial_models (id, point, polygon, dval, fval, ndval, data) "
    "VALUES (?, ?, ?, ?, ?, ?, ?)",
    "UPDATE spatial_models SET id = ?, point = ?, polygon = ?, dval = ?, fval "
    "= ?, ndval = ?, data = ? WHERE id = ?",
    "DELETE FROM spatial_models WHERE id = ?", NULL, false, 0, 0, NULL, 0);

/**
 * @brief Tests CRUD operations with spatial data types.
 * @return GREATEST test result.
 */
TEST test_spatial_crud(void) {
  c_orm_db_t *db = NULL;
  c_orm_error_t err;
  struct SpatialModel sm;
  struct SpatialModel fetched;
  c_orm_table_meta_t bad_meta;

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  err = c_orm_execute_raw(db, "CREATE TABLE spatial_models (id INTEGER PRIMARY "
                              "KEY, point BLOB, polygon BLOB, dval REAL, fval "
                              "REAL, ndval REAL, data BLOB);");
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  memset(&sm, 0, sizeof(sm));
  sm.id = 1;
  sm.point.x = 42.5;
  sm.point.y = -71.2;
  sm.dval = 3.14159;
  sm.fval = 1.234f;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(sizeof(double), (void **)&sm.ndval));
  *sm.ndval = 5.5;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(5, &sm.data.data));
  memcpy(sm.data.data, "abcd", 5);
  sm.data.size = 5;

  sm.polygon.num_points = 3;
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(3 * sizeof(c_orm_point_t),
                                           (void **)&sm.polygon.points));
  sm.polygon.points[0].x = 0.0;
  sm.polygon.points[0].y = 0.0;
  sm.polygon.points[1].x = 1.0;
  sm.polygon.points[1].y = 0.0;
  sm.polygon.points[2].x = 0.0;
  sm.polygon.points[2].y = 1.0;

  err = c_orm_insert(db, &SpatialModel_meta, &sm);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  memset(&fetched, 0, sizeof(fetched));
  err = c_orm_find_by_id_int32(db, &SpatialModel_meta, 1, &fetched);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  ASSERT_EQ_FMT(42.5, fetched.point.x, "%f");
  ASSERT_EQ_FMT(-71.2, fetched.point.y, "%f");
  ASSERT_EQ_FMT(3.14159, fetched.dval, "%f");
  ASSERT(fetched.data.data != NULL);
  ASSERT_EQ_FMT((unsigned long)5, (unsigned long)fetched.data.size, "%lu");
  ASSERT_STR_EQ("abcd", (char *)fetched.data.data);

  ASSERT_EQ_FMT((unsigned long)3, (unsigned long)fetched.polygon.num_points,
                "%lu");
  ASSERT(fetched.polygon.points != NULL);
  ASSERT_EQ_FMT(1.0, fetched.polygon.points[1].x, "%f");

  ASSERT(fetched.fval > 1.233f);
  ASSERT(fetched.fval < 1.235f);
  ASSERT(fetched.ndval != NULL);
  ASSERT_EQ_FMT(5.5, *fetched.ndval, "%f");

  sm.point.x = 99.9;
  err = c_orm_update(db, &SpatialModel_meta, &sm);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  bad_meta = SpatialModel_meta;
  bad_meta.query_update = "UPDATE non_existent_table SET id = ?";
  err = c_orm_update(db, &bad_meta, &sm);
  ASSERT_EQ_FMT(C_ORM_ERROR_SQL, err, "%d");

  ASSERT_EQ(C_ORM_OK, c_orm_system_free(fetched.polygon.points));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(fetched.data.data));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(fetched.ndval));
  memset(&fetched, 0, sizeof(fetched));
  err = c_orm_find_by_id_int32(db, &SpatialModel_meta, 1, &fetched);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");
  ASSERT_EQ_FMT(99.9, fetched.point.x, "%f");

  ASSERT_EQ(C_ORM_OK, c_orm_system_free(sm.polygon.points));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(fetched.polygon.points));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(sm.data.data));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(fetched.data.data));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(sm.ndval));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(fetched.ndval));

  ASSERT_EQ(C_ORM_OK, db->vtable->disconnect(db));
  PASS();
}

/** @brief Inline user test structure. */
struct InlineUser {
  /** @brief Primary key identifier. */
  int32_t id;
  /** @brief User name string. */
  char *username;
  /** @brief Inline parent user pointer. */
  C_ORM_INLINE_BELONGS_TO(struct InlineUser, manager);
};

#define DECL_TAG_FIELDS(X, S)                                                  \
  X(S, C_ORM_TYPE_INT32, int32_t, id)                                          \
  X(S, C_ORM_TYPE_STRING, char *, label)

/**
 * @brief Test struct exercising split C_ORM_STRUCT_DECL and C_ORM_STRUCT_IMPL.
 * @var id Primary key tag identifier.
 * @var label Tag display label.
 */
C_ORM_STRUCT_DECL(DeclTag, DECL_TAG_FIELDS)
C_ORM_STRUCT_IMPL(DeclTag, DECL_TAG_FIELDS)

/** @brief Column metadata array for InlineUser. */
static const c_orm_column_meta_t InlineUser_cols[] = {
    C_ORM_DEFINE_COLUMN("id", C_ORM_TYPE_INT32, offsetof(struct InlineUser, id),
                        true, false, NULL, false, false),
    C_ORM_DEFINE_COLUMN("username", C_ORM_TYPE_STRING,
                        offsetof(struct InlineUser, username), false, false,
                        NULL, false, false)};

/** @brief Relation metadata array for InlineUser. */
static const c_orm_relation_meta_t InlineUser_rels[] = {C_ORM_DEFINE_RELATION(
    "manager", C_ORM_RELATION_BELONGS_TO, "inline_users", "manager_id", "id",
    offsetof(struct InlineUser, manager), 0, &DeclTag_meta)};

/** @brief Table metadata for InlineUser model. */
static const c_orm_table_meta_t InlineUser_meta = C_ORM_DEFINE_MODEL(
    "inline_users", InlineUser_cols, 2, sizeof(struct InlineUser),
    "SELECT * FROM inline_users", "SELECT * FROM inline_users WHERE id = ?",
    "INSERT INTO inline_users (id, username) VALUES (?, ?)",
    "UPDATE inline_users SET id = ?, username = ? WHERE id = ?",
    "DELETE FROM inline_users WHERE id = ?", NULL, false, 0, 0, NULL, 0);

/** @brief View metadata for InlineUserView. */
static const c_orm_table_meta_t InlineUserView_meta = C_ORM_DEFINE_VIEW(
    "inline_users_view", InlineUser_cols, 2, sizeof(struct InlineUser),
    "SELECT * FROM inline_users_view");

/**
 * @brief Tests CRUD and view read-only semantics with inline macro definitions.
 * @return GREATEST test result.
 */
TEST test_inline_macros_crud(void) {
  c_orm_db_t *db = NULL;
  c_orm_error_t err;
  struct InlineUser u;
  struct InlineUser fetched;
  char s_inline[] = "inline_test";

  err = c_orm_sqlite_connect(":memory:", &db);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  err = c_orm_execute_raw(db, "CREATE TABLE inline_users (id INTEGER PRIMARY "
                              "KEY, username VARCHAR(255) NOT NULL);");
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  err = c_orm_execute_raw(
      db, "CREATE VIEW inline_users_view AS SELECT * FROM inline_users;");
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  u.id = 1;
  u.username = s_inline;

  err = c_orm_insert(db, &InlineUserView_meta, &u);
  ASSERT_EQ_FMT(C_ORM_ERROR_READ_ONLY, err, "%d");

  err = c_orm_update(db, &InlineUserView_meta, &u);
  ASSERT_EQ_FMT(C_ORM_ERROR_READ_ONLY, err, "%d");

  err = c_orm_insert(db, &InlineUser_meta, &u);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");

  memset(&fetched, 0, sizeof(fetched));
  err = c_orm_find_by_id_int32(db, &InlineUser_meta, 1, &fetched);
  ASSERT_EQ_FMT(C_ORM_OK, err, "%d");
  ASSERT_STR_EQ("inline_test", fetched.username);
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(fetched.username));

  ASSERT_STR_EQ("manager", InlineUser_rels[0].field_name);
  ASSERT(InlineUser_rels[0].target_meta == &DeclTag_meta);
  ASSERT_STR_EQ("DeclTag", DeclTag_meta.name);
  ASSERT_EQ((size_t)2, DeclTag_meta.num_columns);

  ASSERT_EQ_FMT(C_ORM_OK, db->vtable->disconnect(db), "%d");
  PASS();
}

/** @brief Inline child tag model with foreign key to InlineTeam. */
struct InlineChildTag {
  /** @brief Primary key identifier. */
  int32_t id;
  /** @brief Owning team foreign key. */
  int32_t team_id;
  /** @brief Tag label string. */
  char *label;
};

/** @brief Inline team model exercising C_ORM_INLINE_BELONGS_TO and HAS_MANY. */
struct InlineTeam {
  /** @brief Primary key identifier. */
  int32_t id;
  /** @brief Lead tag foreign key. */
  int32_t lead_id;
  /** @brief Team name string. */
  char *name;
  /** @brief Inline belongs-to lead tag pointer. */
  C_ORM_INLINE_BELONGS_TO(struct InlineChildTag, lead);
  /** @brief Inline one-to-one badge tag pointer. */
  C_ORM_INLINE_HAS_ONE(struct InlineChildTag, badge);
  /** @brief Inline one-to-many child tags array + length. */
  C_ORM_INLINE_HAS_MANY(struct InlineChildTag, tags);
};

/** @brief Generic array container for InlineTeam rows. */
struct InlineTeam_Array {
  /** @brief Heap array of InlineTeam elements. */
  struct InlineTeam *data;
  /** @brief Populated element count. */
  size_t length;
  /** @brief Allocated element capacity. */
  size_t capacity;
};

/** @brief Column metadata for InlineChildTag. */
static const c_orm_column_meta_t InlineChildTag_cols[] = {
    C_ORM_DEFINE_COLUMN("id", C_ORM_TYPE_INT32,
                        offsetof(struct InlineChildTag, id), true, false, NULL,
                        false, false),
    C_ORM_DEFINE_COLUMN("team_id", C_ORM_TYPE_INT32,
                        offsetof(struct InlineChildTag, team_id), false, false,
                        "inline_teams", false, false),
    C_ORM_DEFINE_COLUMN("label", C_ORM_TYPE_STRING,
                        offsetof(struct InlineChildTag, label), false, false,
                        NULL, false, false)};

/** @brief Table metadata for InlineChildTag. */
static const c_orm_table_meta_t InlineChildTag_meta = C_ORM_DEFINE_MODEL(
    "inline_child_tags", InlineChildTag_cols, 3, sizeof(struct InlineChildTag),
    "SELECT * FROM inline_child_tags",
    "SELECT * FROM inline_child_tags WHERE id = ?",
    "INSERT INTO inline_child_tags (id, team_id, label) VALUES (?, ?, ?)",
    "UPDATE inline_child_tags SET id = ?, team_id = ?, label = ? WHERE id = ?",
    "DELETE FROM inline_child_tags WHERE id = ?", NULL, false, 0, 0, NULL, 0);

/** @brief Column metadata for InlineTeam. */
static const c_orm_column_meta_t InlineTeam_cols[] = {
    C_ORM_DEFINE_COLUMN("id", C_ORM_TYPE_INT32, offsetof(struct InlineTeam, id),
                        true, false, NULL, false, false),
    C_ORM_DEFINE_COLUMN("lead_id", C_ORM_TYPE_INT32,
                        offsetof(struct InlineTeam, lead_id), false, false,
                        "inline_child_tags", false, false),
    C_ORM_DEFINE_COLUMN("name", C_ORM_TYPE_STRING,
                        offsetof(struct InlineTeam, name), false, false, NULL,
                        false, false)};

/** @brief Relation metadata for InlineTeam (`lazy_ctx_offset == (size_t)-1`).
 */
static const c_orm_relation_meta_t InlineTeam_rels[] = {
    C_ORM_DEFINE_RELATION(
        "lead", C_ORM_RELATION_BELONGS_TO, "inline_child_tags", "id", "lead_id",
        offsetof(struct InlineTeam, lead), 0, &InlineChildTag_meta),
    C_ORM_DEFINE_RELATION(
        "badge", C_ORM_RELATION_ONE_TO_ONE, "inline_child_tags", "team_id",
        "id", offsetof(struct InlineTeam, badge), 0, &InlineChildTag_meta),
    C_ORM_DEFINE_RELATION(
        "tags", C_ORM_RELATION_ONE_TO_MANY, "inline_child_tags", "team_id",
        "id", offsetof(struct InlineTeam, tags),
        offsetof(struct InlineTeam, num_tags), &InlineChildTag_meta)};

/** @brief Table metadata for InlineTeam. */
static const c_orm_table_meta_t InlineTeam_meta = C_ORM_DEFINE_MODEL(
    "inline_teams", InlineTeam_cols, 3, sizeof(struct InlineTeam),
    "SELECT * FROM inline_teams", "SELECT * FROM inline_teams WHERE id = ?",
    "INSERT INTO inline_teams (id, lead_id, name) VALUES (?, ?, ?)",
    "UPDATE inline_teams SET id = ?, lead_id = ?, name = ? WHERE id = ?",
    "DELETE FROM inline_teams WHERE id = ?", NULL, false, 0, 0, InlineTeam_rels,
    3);

#ifdef C_ORM_TEST_ALLOCATOR
/** @brief Saved real realloc callback for inline relation fault tests. */
static c_orm_realloc_fn_t g_inl_orig_realloc = NULL;
/** @brief Countdown for simulated realloc failure (`-1` = disabled). */
static int g_inl_realloc_cd = -1;

/**
 * @brief Fault-injecting realloc callback for inline relation tests.
 * @param ptr Existing allocation pointer.
 * @param sz Requested byte size.
 * @param out_ptr Output reallocated pointer.
 * @return C_ORM_OK or C_ORM_ERROR_MEMORY.
 */
static c_orm_error_t inl_fail_realloc(void *ptr, size_t sz, void **out_ptr) {
  if (g_inl_realloc_cd-- == 0) {
    return C_ORM_ERROR_MEMORY;
  }
  return g_inl_orig_realloc(ptr, sz, out_ptr);
}
#endif

/** @brief Saved real step callback for inline relation step-fault tests. */
static c_orm_error_t (*g_inl_orig_step)(c_orm_query_t *, int *) = NULL;
/** @brief Countdown for simulated step failure (`-1` = disabled). */
static int g_inl_step_cd = -1;

/**
 * @brief Fault-injecting step callback for inline relation error rollbacks.
 * @param q Query handle.
 * @param out_has_row Output row flag.
 * @return C_ORM_OK or C_ORM_ERROR_STEP.
 */
static c_orm_error_t inl_fail_step(c_orm_query_t *q, int *out_has_row) {
  if (g_inl_step_cd == 0) {
    g_inl_step_cd = -1;
    return C_ORM_ERROR_STEP;
  }
  if (g_inl_step_cd > 0) {
    g_inl_step_cd--;
  }
  return g_inl_orig_step(q, out_has_row);
}

/**
 * @brief Saved real get_string callback for inline hydrate failure tests.
 */
static c_orm_error_t (*g_inl_orig_get_str)(c_orm_query_t *, int,
                                           const char **) = NULL;
/** @brief Countdown for simulated get_string failure (`-1` = disabled). */
static int g_inl_get_str_cd = -1;

/**
 * @brief Fault-injecting get_string callback for inline child hydrate errors.
 * @param q Query handle.
 * @param idx Column index.
 * @param out_val Output string pointer.
 * @return C_ORM_OK or C_ORM_ERROR_SQL.
 */
static c_orm_error_t inl_fail_get_str(c_orm_query_t *q, int idx,
                                      const char **out_val) {
  if (g_inl_get_str_cd == 0) {
    g_inl_get_str_cd = -1;
    return C_ORM_ERROR_SQL;
  }
  if (g_inl_get_str_cd > 0) {
    g_inl_get_str_cd--;
  }
  return g_inl_orig_get_str(q, idx, out_val);
}

/**
 * @brief Tests hydration, eager loading, N+1 resolution, and error rollbacks
 * for `C_ORM_INLINE_BELONGS_TO`, `C_ORM_INLINE_HAS_ONE`, and
 * `C_ORM_INLINE_HAS_MANY` relations (`lazy_ctx_offset == (size_t)-1`).
 * @return GREATEST test result.
 */
TEST test_inline_relations_hydration_and_cleanup(void) {
  c_orm_db_t *db = NULL;
  struct InlineTeam team;
  struct InlineTeam_Array tarr;
  c_orm_query_t *jq = NULL;
  int has_row = 0;
  c_orm_driver_vtable_t fvt;
  const c_orm_driver_vtable_t *orig_vt;

  ASSERT_EQ(C_ORM_OK, c_orm_sqlite_connect(":memory:", &db));
  ASSERT_EQ(C_ORM_OK,
            c_orm_execute_raw(db, "CREATE TABLE inline_teams (id INT PRIMARY "
                                  "KEY, lead_id INT, name TEXT);"));
  ASSERT_EQ(C_ORM_OK,
            c_orm_execute_raw(db, "CREATE TABLE inline_child_tags (id INT "
                                  "PRIMARY KEY, team_id INT, label TEXT);"));
  ASSERT_EQ(C_ORM_OK,
            c_orm_execute_raw(
                db, "INSERT INTO inline_teams VALUES (1, 10, 'core');"));
  ASSERT_EQ(C_ORM_OK,
            c_orm_execute_raw(
                db, "INSERT INTO inline_teams VALUES (2, 999, 'empty');"));
  ASSERT_EQ(C_ORM_OK,
            c_orm_execute_raw(
                db, "INSERT INTO inline_child_tags VALUES (10, 1, 'alpha');"));
  ASSERT_EQ(C_ORM_OK,
            c_orm_execute_raw(
                db, "INSERT INTO inline_child_tags VALUES (11, 1, 'beta');"));

  /* 1. Prefixed JOIN hydration on inline BELONGS_TO (has_ctx == 0) */
  memset(&team, 0, sizeof(team));
  ASSERT_EQ(C_ORM_OK,
            db->vtable->prepare(
                db,
                "SELECT t.id, t.lead_id, t.name, c.id AS lead_id, c.team_id AS "
                "lead_team_id, c.label AS lead_label FROM inline_teams t LEFT "
                "JOIN inline_child_tags c ON t.lead_id = c.id WHERE t.id = 1",
                &jq));
  ASSERT_EQ(C_ORM_OK, db->vtable->step(jq, &has_row));
  ASSERT_EQ(1, has_row);
  ASSERT_EQ(C_ORM_OK, c_orm_hydrate_row(db, jq, &InlineTeam_meta, &team));
  ASSERT_EQ(C_ORM_OK, db->vtable->finalize(jq));
  ASSERT(team.lead != NULL);
  ASSERT_STR_EQ("alpha", team.lead->label);
  ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&InlineTeam_meta, &team));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&InlineTeam_meta, &team));

  /* 2. c_orm_find_with_relation_int32 on inline BELONGS_TO (found & missing)
   * and inline ONE_TO_MANY */
  memset(&team, 0, sizeof(team));
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(db, &InlineTeam_meta, 2,
                                                     "lead", &team));
  ASSERT_EQ(NULL, team.lead);
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&InlineTeam_meta, &team));

  memset(&team, 0, sizeof(team));
  ASSERT_EQ(C_ORM_OK, c_orm_find_with_relation_int32(db, &InlineTeam_meta, 1,
                                                     "tags", &team));
  ASSERT_EQ(2U, team.num_tags);
  ASSERT(team.tags != NULL);
  ASSERT_STR_EQ("alpha", team.tags[0].label);
  ASSERT_STR_EQ("beta", team.tags[1].label);
  ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&InlineTeam_meta, &team));
  ASSERT_EQ(NULL, team.tags);
  ASSERT_EQ(0U, team.num_tags);
  /* Also cover inline free_relations when data != NULL and num_tags == 0 */
  ASSERT_EQ(C_ORM_OK, c_orm_default_malloc(sizeof(struct InlineChildTag),
                                           (void **)&team.tags));
  team.num_tags = 0;
  ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&InlineTeam_meta, &team));
  ASSERT_EQ(NULL, team.tags);
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&InlineTeam_meta, &team));

  /* 3. c_orm_find_all_with_relation on inline ONE_TO_MANY */
  memset(&tarr, 0, sizeof(tarr));
  ASSERT_EQ(C_ORM_OK,
            c_orm_find_all_with_relation(db, &InlineTeam_meta, "tags", &tarr));
  ASSERT_EQ(2U, tarr.length);
  ASSERT_EQ(2U, tarr.data[0].num_tags);
  ASSERT_EQ(0U, tarr.data[1].num_tags);
  ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&InlineTeam_meta, &tarr.data[0]));
  ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&InlineTeam_meta, &tarr.data[1]));

  /* 4. c_orm_resolve_n_plus_one on inline ONE_TO_ONE (success & step error) */
  ASSERT_EQ(C_ORM_OK, c_orm_resolve_n_plus_one(db, &tarr, &InlineTeam_meta, 1));
  ASSERT(tarr.data[0].badge != NULL);
  ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&InlineTeam_meta, &tarr.data[0]));

  orig_vt = db->vtable;
  fvt = *orig_vt;
  g_inl_orig_step = orig_vt->step;
  g_inl_orig_get_str = orig_vt->get_string;
  fvt.step = inl_fail_step;
  fvt.get_string = inl_fail_get_str;
  db->vtable = &fvt;

  /* resolve_n_plus_one step failure after attaching row 1 (has_lctx == 0) */
  g_inl_step_cd = 1;
  ASSERT_EQ(C_ORM_ERROR_STEP,
            c_orm_resolve_n_plus_one(db, &tarr, &InlineTeam_meta, 1));
  ASSERT_EQ(NULL, tarr.data[0].badge);

  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&InlineTeam_meta, &tarr.data[0]));
  ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&InlineTeam_meta, &tarr.data[1]));
  ASSERT_EQ(C_ORM_OK, c_orm_system_free(tarr.data));

  /* find_with_relation_int32 inline ONE_TO_MANY o2m_loop_err rollback */
  memset(&team, 0, sizeof(team));
  g_inl_step_cd = 1;
  ASSERT_EQ(C_ORM_ERROR_STEP, c_orm_find_with_relation_int32(
                                  db, &InlineTeam_meta, 1, "tags", &team));
  ASSERT_EQ(NULL, team.tags);
  ASSERT_EQ(0U, team.num_tags);

  /* find_all_with_relation inline ONE_TO_MANY hydrate failure at 2480 */
  memset(&tarr, 0, sizeof(tarr));
  g_inl_get_str_cd = 2; /* 0,1 = 2 parent names; 2 = 1st child label fails */
  ASSERT_EQ(C_ORM_ERROR_SQL,
            c_orm_find_all_with_relation(db, &InlineTeam_meta, "tags", &tarr));
  ASSERT_EQ(NULL, tarr.data);

#ifdef C_ORM_TEST_ALLOCATOR
  /* find_all_with_relation inline ONE_TO_MANY realloc failure at 2471 */
  g_inl_orig_realloc = c_orm_realloc;
  ASSERT_EQ(C_ORM_OK,
            c_orm_set_allocators(c_orm_malloc, inl_fail_realloc, c_orm_free));
  memset(&tarr, 0, sizeof(tarr));
  /* realloc 0 = parents array, 1..N = string builder, then inline child arr */
  {
    int rstep;
    for (rstep = 0;; ++rstep) {
      g_inl_realloc_cd = rstep;
      memset(&tarr, 0, sizeof(tarr));
      if (c_orm_find_all_with_relation(db, &InlineTeam_meta, "tags", &tarr) ==
          C_ORM_OK) {
        c_orm_free_relations(&InlineTeam_meta, &tarr.data[0]);
        c_orm_free_relations(&InlineTeam_meta, &tarr.data[1]);
        c_orm_free_columns(&InlineTeam_meta, &tarr.data[0]);
        c_orm_free_columns(&InlineTeam_meta, &tarr.data[1]);
        c_orm_system_free(tarr.data);
        break;
      }
      ASSERT(rstep < 10);
    }
  }
  ASSERT_EQ(C_ORM_OK,
            c_orm_set_allocators(c_orm_malloc, g_inl_orig_realloc, c_orm_free));
#endif

  /* Non-inline ONE_TO_MANY with lazy_ctx_offset == data_offset (ctx == NULL) */
  {
    /** @brief Local child array container for aliased lazy-ctx test. */
    struct AliasedTagArr {
      /** @brief Heap child array pointer. */
      struct InlineChildTag *data;
      /** @brief Populated element count. */
      size_t length;
      /** @brief Allocated element capacity. */
      size_t capacity;
    };
    /** @brief Local parent struct with `lazy_ctx_offset == data_offset`. */
    struct AliasedTeam {
      /** @brief Primary key ID. */
      int32_t id;
      /** @brief Foreign key ID. */
      int32_t lead_id;
      /** @brief Team name string. */
      char *name;
      /** @brief Child tags array container. */
      struct AliasedTagArr tags;
    } ateam;
    c_orm_relation_meta_t arel;
    c_orm_table_meta_t ameta = InlineTeam_meta;
    memset(&arel, 0, sizeof(arel));
    arel.field_name = "tags";
    arel.type = C_ORM_RELATION_ONE_TO_MANY;
    arel.target_table = "inline_child_tags";
    arel.foreign_key = "team_id";
    arel.local_key = "id";
    arel.data_offset = offsetof(struct AliasedTeam, tags);
    arel.lazy_ctx_offset = offsetof(struct AliasedTeam, tags);
    arel.target_meta = &InlineChildTag_meta;
    ameta.struct_size = sizeof(ateam);
    ameta.relations = &arel;
    ameta.num_relations = 1;
    db->vtable = orig_vt;
    memset(&ateam, 0, sizeof(ateam));
    ASSERT_EQ(C_ORM_OK,
              c_orm_find_with_relation_int32(db, &ameta, 1, "tags", &ateam));
    ASSERT_EQ(2U, ateam.tags.length);
    ASSERT_EQ(C_ORM_OK, c_orm_free_relations(&ameta, &ateam));
    ASSERT_EQ(C_ORM_OK, c_orm_free_columns(&ameta, &ateam));
  }

  db->vtable = orig_vt;
  ASSERT_EQ(C_ORM_OK, db->vtable->disconnect(db));
  PASS();
}

/**
 * @brief Inline macros test suite runner.
 * @param inline_macros_suite Suite runner function name.
 */
SUITE(inline_macros_suite) {
  RUN_TEST(test_inline_macros_crud);
  RUN_TEST(test_spatial_crud);
  RUN_TEST(test_inline_relations_hydration_and_cleanup);
}

#ifdef __cplusplus
}
#endif /* __cplusplus */
