/**
 * @file test_api_common.h
 * @brief Shared fixture types, mock driver/allocator state, and test prototypes
 * for the c_orm_api test suite.
 */

#ifndef C_ORM_TEST_API_COMMON_H
#define C_ORM_TEST_API_COMMON_H

/* clang-format off */
#include "c_orm_api.h"
#include "c_orm_uuid.h"
#include "c_orm_db.h"
#include "c_orm_decimal.h"
#include "c_orm_safe_crt.h"
#include "c_orm_sql.h"
#include "c_orm_string_builder.h"
#include "c_orm_log.h"
#include "Models.h"
#include "c_orm_memory.h"
#include "c_orm_sqlite.h"
#include "cdd_c_orm_meta.h"
#include "hydrate_router.h"
#include "abstract_struct.h"
#define GREATEST_USE_LONGJMP 0
#include <greatest.h>
#include "test_assert_zero_branch.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "test_api_mocks.h"
#include "test_api_suites.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Generic array container for test relations.
 * @var data Pointer to array data buffer.
 * @var length Current count of items.
 * @var capacity Allocated capacity.
 */
struct Generic_Array {
  void *data;
  size_t length;
  size_t capacity;
};

/**
 * @brief Buffer union for memory alignment testing.
 * @var buf Byte buffer.
 * @var ptr Pointer for alignment.
 * @var d Double for alignment.
 */
typedef union MegaBufUnion {
  char buf[256];
  void *ptr;
  double d;
} MegaBufUnion_t;

/**
 * @brief Simple struct with int32 identifier.
 * @var id 32-bit integer identifier.
 */
typedef struct CoverageIntObj {
  int32_t id;
} CoverageIntObj_t;

/**
 * @brief Simple struct with string identifier.
 * @var id String identifier.
 */
typedef struct CoverageStrObj {
  char *id;
} CoverageStrObj_t;

/**
 * @brief Test object for meta free testing.
 * @var s String field.
 * @var b Blob field.
 * @var p Polygon field.
 * @var null_ptr Null pointer field.
 * @var i Integer field.
 */
typedef struct CoverageMetaFreeObj {
  char *s;
  c_orm_blob_t b;
  c_orm_polygon_t p;
  void *null_ptr;
  int i;
} CoverageMetaFreeObj_t;

/**
 * @brief Batch item for batch operations test.
 * @var id Identifier field.
 * @var name Name buffer.
 */
typedef struct CoverageBatchItem {
  int32_t id;
  char name[32];
} CoverageBatchItem_t;

/**
 * @brief String batch item for batch operations test.
 * @var id String identifier.
 * @var val Integer value.
 */
typedef struct CoverageStrBatchItem {
  char *id;
  int32_t val;
} CoverageStrBatchItem_t;

/**
 * @brief Object for partial update testing.
 * @var id String identifier.
 * @var count 32-bit integer counter.
 * @var score Floating point score.
 */
typedef struct CoverageUpdateObj {
  char *id;
  int32_t count;
  float score;
} CoverageUpdateObj_t;

/**
 * @brief Parent entity for relation testing.
 * @var id Parent ID.
 * @var name Parent name.
 * @var ctx Lazy loading context.
 * @var children_arr Children array.
 * @var child_ptr Child pointer.
 */
struct Parent {
  int32_t id;
  char name[32];
  c_orm_lazy_load_context_t ctx;
  struct Generic_Array children_arr;
  void *child_ptr;
};

/**
 * @brief Child entity for relation testing.
 * @var id Child ID.
 * @var parent_id Parent foreign key.
 * @var val Child value string.
 */
struct Child {
  int64_t id;
  int64_t parent_id;
  char val[32];
};

/**
 * @brief Tag entity for relation testing.
 * @var tag_id Tag ID.
 * @var tag_name Tag name.
 */
struct Tag {
  int64_t tag_id;
  char tag_name[32];
};

/**
 * @brief Validation parent entity.
 * @var id Entity ID.
 * @var fk_id Foreign key ID.
 * @var child_ptr Child pointer.
 * @var ctx Lazy load context.
 */
struct ValParent {
  int64_t id;
  int64_t fk_id;
  void *child_ptr;
  c_orm_lazy_load_context_t ctx;
};

/**
 * @brief Simple test entity.
 * @var id Entity ID.
 * @var name Entity name.
 */
struct S {
  int32_t id;
  char name[32];
};

/**
 * @brief Target child entity for free relations testing.
 * @var name Child name.
 */
struct TargetChild {
  char *name;
};

/**
 * @brief Free parent entity for free relations testing.
 * @var single_child Single child entity.
 * @var single_ctx Single child lazy loading context.
 * @var children_arr Array of children.
 * @var multi_ctx Multi-child lazy loading context.
 */
struct FreeParent {
  struct TargetChild *single_child;
  c_orm_lazy_load_context_t single_ctx;
  struct Generic_Array children_arr;
  c_orm_lazy_load_context_t multi_ctx;
};

/**
 * @brief NestedChild entity for nested relation tests.
 * @var id Child ID.
 * @var parent_id Parent foreign key.
 * @var name Child name.
 */
struct NestedChild {
  int32_t id;
  int32_t parent_id;
  char name[32];
};

/**
 * @brief NestedParent entity for nested relation tests.
 * @var id Parent ID.
 * @var belongs_to_id Belongs-to foreign key.
 * @var belongs_to_child Belongs-to child pointer.
 * @var o2o_child One-to-one child pointer.
 * @var o2m_children One-to-many children array.
 * @var name Parent name.
 */
struct NestedParent {
  int32_t id;
  int32_t belongs_to_id;
  struct NestedChild *belongs_to_child;
  struct NestedChild *o2o_child;
  struct Generic_Array o2m_children;
  char name[32];
};

/** @brief Extended parent structure with various relational mappings. */
struct ExtendedParent {
  /** @brief Primary key ID. */
  int32_t id;
  /** @brief Belongs-to foreign key ID. */
  int32_t belongs_to_id;
  /** @brief Pointer to one-to-one child structure. */
  struct NestedChild *child_o2o;
  /** @brief Array of one-to-many children structures. */
  struct Generic_Array children_o2m;
  /** @brief Array of many-to-many tags structures. */
  struct Generic_Array tags_m2m;
  /** @brief Parent name string buffer. */
  char name[32];
};

/** @brief Full parent structure with lazy load context fields. */
struct FullParentObj {
  /** @brief Primary key ID. */
  int32_t id;
  /** @brief Belongs-to foreign key ID. */
  int32_t belongs_to_id;
  /** @brief Pointer to one-to-one child structure. */
  struct NestedChild *child_o2o;
  /** @brief Array of one-to-many children structures. */
  struct Generic_Array children_o2m;
  /** @brief Array of many-to-many tags structures. */
  struct Generic_Array tags_m2m;
  /** @brief Parent name string buffer. */
  char name[32];
  /** @brief Lazy load context for one-to-one child. */
  c_orm_lazy_load_context_t o2o_ctx;
  /** @brief Lazy load context for one-to-many children. */
  c_orm_lazy_load_context_t o2m_ctx;
  /** @brief Lazy load context for many-to-many tags. */
  c_orm_lazy_load_context_t m2m_ctx;
};

/** @brief Object representation with a string primary key. */
struct StrPkObj {
  /** @brief Name string value. */
  char *name;
  /** @brief String primary key identifier. */
  char *id;
};

/** @brief Model object for testing TTL expiration and type conversions. */
struct TtlTestUser {
  /** @brief Created at timestamp in seconds. */
  int64_t created_at;
  /** @brief TTL expiration time in seconds. */
  int32_t expires_in;
  /** @brief Username string. */
  char *username;
  /** @brief Email address string. */
  char *email;
  /** @brief Nullable age integer pointer. */
  int32_t *age;
  /** @brief Nullable score float pointer. */
  float *score;
  /** @brief Nullable active boolean pointer. */
  bool *is_active;
  /** @brief Created at string representation. */
  char *created_at_str;
};

/** @brief Structure representing a parent with nullable belongs_to relation. */
struct NullableParent {
  /** @brief Primary key ID. */
  int32_t id;
  /** @brief Nullable belongs-to foreign key ID pointer. */
  int32_t *belongs_to_id;
  /** @brief Pointer to associated child struct. */
  struct NestedChild *belongs_to_child;
};

/** @brief Object representation with string primary key. */
struct StringPkObj {
  /** @brief Primary key string identifier. */
  char *id;
  /** @brief Name field value. */
  char *name;
};

/** @brief Object representation with int64 primary key. */
struct Int64PkObj {
  /** @brief Primary key 64-bit integer identifier. */
  int64_t id;
  /** @brief Name field value. */
  char *name;
};

/**
 * @brief Structure with TTL expiration and timestamp attributes.
 */
struct TtlObj {
  int32_t id;         /**< Entity primary key. */
  int64_t created_at; /**< Creation UNIX timestamp. */
  int32_t expires_in; /**< Expiration duration in seconds. */
};

/**
 * @brief Entity with string primary key for timestamp testing.
 */
struct TsPkObj {
  char *ts; /**< Timestamp string primary key. */
};

/**
 * @brief Test entity containing multiple spatial and binary blob columns.
 */
struct MultiColBlobObj {
  c_orm_blob_t b_col;       /**< Binary large object column. */
  c_orm_point_t pt_col;     /**< Spatial point coordinate column. */
  c_orm_polygon_t poly_col; /**< Spatial polygon boundary column. */
};

/**
 * @brief Test entity with UUID and timestamp representation.
 */
struct UuidTsObj {
  char *id; /**< UUID string identifier. */
  char *ts; /**< Timestamp string value. */
};

/**
 * @brief Secondary UUID and timestamp model entity for boundary checks.
 */
struct UuidTsObj2 {
  char *id; /**< UUID string identifier. */
  char *ts; /**< Timestamp string value. */
};

/**
 * @brief Test entity with nullable foreign key association.
 */
struct NullableFkObj {
  int32_t *id;     /**< Nullable foreign key pointer. */
  void *child_ptr; /**< Pointer to related entity. */
};

/**
 * @brief Related child entity with string property.
 */
struct StringChildObj {
  int32_t id;     /**< Child primary key. */
  char *str_name; /**< Child entity name string. */
};

/**
 * @brief Test structure with age field for cache testing.
 */
struct TestIdAgeObj {
  int32_t id;  /**< Entity primary key. */
  int32_t age; /**< Age value. */
};

/**
 * @brief Multi-column entity containing all major column types.
 */
struct MultiTypeColObj {
  char *str_col;            /**< String column. */
  char *date_col;           /**< Date formatted string column. */
  char *ts_col;             /**< Timestamp formatted string column. */
  char *enum_col;           /**< Enumeration value string. */
  char *set_col;            /**< Set elements string. */
  char *json_col;           /**< JSON serialized string. */
  c_orm_blob_t blob_col;    /**< Binary blob column. */
  c_orm_polygon_t poly_col; /**< Spatial polygon column. */
  int32_t *nullable_col;    /**< Nullable integer column pointer. */
};

/**
 * @brief Structure containing point, polygon, and blob fields.
 */
struct GeoBlobObj {
  c_orm_point_t pt;      /**< Spatial point coordinate. */
  c_orm_polygon_t poly;  /**< Spatial polygon value. */
  c_orm_blob_t blob;     /**< Standard binary blob. */
  c_orm_blob_t sec_blob; /**< Secure encrypted blob. */
};

/**
 * @brief Self-referencing recursive structure for deep relation testing.
 */
struct GrandChildObj {
  int32_t id; /**< Entity primary key. */
  struct GrandChildObj
      *child_o2o; /**< One-to-one child recursive entity pointer. */
  c_orm_lazy_load_context_t o2o_ctx; /**< Lazy load context. */
};

/** @brief Shared internal state `test_api_g_malloc_fail`. */
extern int test_api_g_malloc_fail;

/** @brief Shared internal state `test_api_g_malloc_count`. */
extern int test_api_g_malloc_count;

/** @brief Shared internal state `test_api_g_malloc_target`. */
extern int test_api_g_malloc_target;

/** @brief Shared internal state `test_api_tracked_count`. */
extern int test_api_tracked_count;

/** @brief Shared internal state `test_api_g_db_fail`. */
extern int test_api_g_db_fail;

/** @brief Shared internal state `test_api_g_db_count`. */
extern int test_api_g_db_count;

/** @brief Shared internal state `test_api_g_db_target`. */
extern int test_api_g_db_target;

/** @brief Shared internal state `test_api_g_step_count`. */
extern int test_api_g_step_count;

/** @brief Shared internal state `test_api_g_mock_fail_col_index`. */
extern int test_api_g_mock_fail_col_index;

/** @brief Shared internal state `test_api_g_mock_is_null_fail_countdown`. */
extern int test_api_g_mock_is_null_fail_countdown;

/** @brief Shared internal state `test_api_g_mock_fail_bind`. */
extern int test_api_g_mock_fail_bind;

/** @brief Shared internal state `test_api_g_mock_step_fail_countdown`. */
extern int test_api_g_mock_step_fail_countdown;

/** @brief Shared internal state `test_api_g_step_max`. */
extern int test_api_g_step_max;

/** @brief Shared internal state `test_api_g_step_pattern`. */
extern int test_api_g_step_pattern[16];

/** @brief Shared internal state `test_api_g_step_pattern_len`. */
extern int test_api_g_step_pattern_len;

/** @brief Shared internal state `test_api_g_step_pattern_idx`. */
extern int test_api_g_step_pattern_idx;

/** @brief Shared internal state `test_api_g_mock_blob_null`. */
extern int test_api_g_mock_blob_null;

/** @brief Shared internal state `test_api_g_custom_blob_data`. */
extern const void *test_api_g_custom_blob_data;

/** @brief Shared internal state `test_api_g_custom_blob_size`. */
extern size_t test_api_g_custom_blob_size;

/** @brief Shared internal state `test_api_g_mock_finalize_fail`. */
extern int test_api_g_mock_finalize_fail;

/** @brief Shared internal state `test_api_g_mock_finalize_countdown`. */
extern int test_api_g_mock_finalize_countdown;

/** @brief Shared internal state `test_api_g_mock_last_id`. */
extern int64_t test_api_g_mock_last_id;

/** @brief Shared internal state `test_api_g_vt`. */
extern c_orm_driver_vtable_t test_api_g_vt;

/** @brief Shared internal state `test_api_g_db`. */
extern c_orm_db_t test_api_g_db;

/** @brief Shared internal state `test_api_my_cols`. */
extern c_orm_column_meta_t test_api_my_cols[20];

/** @brief Shared internal state `test_api_mega_meta`. */
extern c_orm_table_meta_t test_api_mega_meta;

/** @brief Foreign key ID returned by mock_get_int32_fk. */
extern int32_t test_api_g_mock_child_fk_id;

/** @brief Error stage selector for mock stage drivers. */
extern int test_api_g_mock_err_stage;

/** @brief Counter tracking step calls in mock stage. */
extern int test_api_g_stage_step_cnt;

/** @brief Maximum step calls returning rows in mock stage. */
extern int test_api_g_stage_step_max;

/** @brief Flag controlling simulated primary key bind failures. */
extern int test_api_g_mock_fail_pk_bind;

/** @brief Flag controlling 801-row sequence return. */
extern int test_api_g_mock_return_801;

/** @brief Counter tracking finalize invocations in mock stage. */
extern int test_api_g_stage_finalize_cnt;

/** @brief Counter tracking prepare calls in stage testing. */
extern int test_api_g_stage_prepare_cnt;

/** @brief Counter tracking bind calls in stage testing. */
extern int test_api_g_stage_bind_cnt;

/** @brief Index of column that should trigger simulated getter failure. */
extern int test_api_g_deep_fail_get;

/** @brief Index of allocation that should trigger simulated OOM in
 * mock_deep_malloc. */
extern int test_api_g_deep_fail_oom;

/** @brief Allocation invocation counter for mock_deep_malloc. */
extern int test_api_g_deep_alloc_cnt;

/** @brief Index of realloc call that should trigger failure in
 * mock_deep_realloc. */
extern int test_api_g_deep_fail_realloc;

/** @brief Reallocation invocation counter for mock_deep_realloc. */
extern int test_api_g_deep_realloc_cnt;

/** @brief Dummy timestamp string for deep coverage tests. */
extern const char *test_api_g_deep_ts_str;

/** @brief Static buffer of dummy blob data. */
extern const unsigned char test_api_g_dummy_blob_data_100[64];

/** @brief Size parameter for mock_cov_blob_100. */
extern size_t test_api_g_cov_blob_size_100;

/** @brief Shared internal state `test_api_g_exhaust_malloc_countdown`. */
extern int test_api_g_exhaust_malloc_countdown;

/** @brief Shared internal state `test_api_g_exhaust_realloc_countdown`. */
extern int test_api_g_exhaust_realloc_countdown;

/** @brief Row counter for abstract hydration mock. */
extern int test_api_g_ex_abs_row;

/** @brief Max rows for abstract hydration mock. */
extern int test_api_g_ex_abs_max;

/** @brief Mode selector for prefix & memory-upsert mock callbacks. */
extern int test_api_g_fz_mode;

/** @brief Shared internal state `test_api_g_fz_bind_cd`. */
extern int test_api_g_fz_bind_cd;

/** @brief Shared internal state `test_api_g_eager_fail_bind`. */
extern int test_api_g_eager_fail_bind;

/** @brief Shared internal state `test_api_g_sync_fail_step`. */
extern int test_api_g_sync_fail_step;

/** @brief Shared internal state `test_api_g_step_countdown_100`. */
extern int test_api_g_step_countdown_100;

/** @brief Shared internal state `test_api_g_step_pattern_idx_100`. */
extern int test_api_g_step_pattern_idx_100;
#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_TEST_API_COMMON_H */
