/**
 * @file c_orm_memory_internal.h
 * @brief Internal storage structures, WHERE micro-parser, and cell comparators
 * for in-memory driver.
 */

#ifndef C_ORM_MEMORY_INTERNAL_H
#define C_ORM_MEMORY_INTERNAL_H

/* clang-format off */
#include "c_orm_memory.h"
#include "c_orm_api.h"
#include <ctype.h>
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/** @brief Convenience macro invoking `c_orm_mem_istarts_with` without dead
 * branches. */
#define MEM_ISTARTS(S, PRE, LEN)                                               \
  (c_orm_mem_istarts_with((S), (PRE), (LEN)) == C_ORM_OK)

/** @brief Advances cursor `P` past ASCII whitespace characters. */
#define MEM_SKIP_WS(P)                                                         \
  do {                                                                         \
    while (isspace((unsigned char)*(P))) {                                     \
      (P)++;                                                                   \
    }                                                                          \
  } while (0)

/** @brief Maximum columns tracked per in-memory table. */
#define MEM_MAX_COLS 32
/** @brief Maximum bound parameters per prepared statement. */
#define MEM_MAX_PARAMS 32
/** @brief Maximum WHERE predicates per statement. */
#define MEM_MAX_CONDS 16
/** @brief Maximum SET assignments per UPDATE statement. */
#define MEM_MAX_SETS 16

/** @brief Query type for memory driver. */
typedef enum {
  MEM_QUERY_SELECT_ALL,
  MEM_QUERY_SELECT_PK,
  MEM_QUERY_INSERT,
  MEM_QUERY_UPDATE,
  MEM_QUERY_DELETE,
  MEM_QUERY_CREATE_TABLE,
  MEM_QUERY_BEGIN,
  MEM_QUERY_COMMIT,
  MEM_QUERY_ROLLBACK,
  MEM_QUERY_RAW
} mem_query_type_t;

/** @brief Comparison operators for WHERE predicates. */
typedef enum {
  MEM_OP_EQ = 0,
  MEM_OP_NEQ,
  MEM_OP_LT,
  MEM_OP_GT,
  MEM_OP_LTE,
  MEM_OP_GTE,
  MEM_OP_IS_NULL,
  MEM_OP_IS_NOT_NULL
} mem_op_t;

/** @brief Value type for in-memory cell. */
typedef enum {
  MEM_VAL_NULL = 0,
  MEM_VAL_INT32,
  MEM_VAL_INT64,
  MEM_VAL_DOUBLE,
  MEM_VAL_STRING,
  MEM_VAL_BLOB,
  MEM_VAL_DECIMAL
} mem_val_type_t;

/**
 * @brief In-memory cell value structure.
 */
typedef struct {
  /** @brief Active cell value type. */
  mem_val_type_t type;
  /** @brief 32-bit integer value. */
  int32_t i32;
  /** @brief 64-bit integer value. */
  int64_t i64;
  /** @brief Double precision value. */
  double d;
  /** @brief Exact fixed-point decimal value. */
  c_orm_decimal_t dec;
  /** @brief String value. */
  char *s;
  /** @brief Blob data buffer. */
  void *blob;
  /** @brief Blob size in bytes. */
  size_t blob_size;
} mem_cell_t;

/**
 * @brief Parsed WHERE condition predicate.
 */
typedef struct {
  /** @brief Column identifier name. */
  char col_name[64];
  /** @brief Comparison operator. */
  mem_op_t op;
  /** @brief Non-zero if value comes from a 1-based bound parameter. */
  int is_param;
  /** @brief 1-based bound parameter index when `is_param != 0`. */
  size_t param_idx;
  /** @brief Inline literal type when `is_param == 0`. */
  mem_val_type_t lit_type;
  /** @brief Inline integer literal value. */
  int64_t lit_i64;
  /** @brief Inline floating-point literal value. */
  double lit_d;
  /** @brief Inline string literal value. */
  char lit_s[128];
} mem_cond_t;

/**
 * @brief Parsed SET assignment clause for UPDATE statements.
 */
typedef struct {
  /** @brief Target column identifier name. */
  char col_name[64];
  /** @brief Non-zero if assigned value comes from a bound parameter. */
  int is_param;
  /** @brief 1-based bound parameter index when `is_param != 0`. */
  size_t param_idx;
  /** @brief Inline literal type when `is_param == 0`. */
  mem_val_type_t lit_type;
  /** @brief Inline integer literal value. */
  int64_t lit_i64;
  /** @brief Inline floating-point literal value. */
  double lit_d;
  /** @brief Inline string literal value. */
  char lit_s[128];
} mem_set_t;

/**
 * @brief Row structure.
 * @var columns Array of column value pointers.
 * @var num_cols Number of columns in this row.
 * @var next Pointer to next row in table.
 */
typedef struct mem_row {
  /** @brief Array of column value pointers. */
  void **columns;
  /** @brief Number of columns in this row. */
  size_t num_cols;
  /** @brief Pointer to next row in table. */
  struct mem_row *next;
} mem_row_t;

/**
 * @brief Table structure.
 * @var name Table name string.
 * @var col_names Column identifier names for schema-aware queries.
 * @var num_col_names Number of known column names.
 * @var head Pointer to first row in table.
 * @var next Pointer to next table in database.
 */
typedef struct mem_table {
  /** @brief Table name string. */
  char *name;
  /** @brief Column identifier names. */
  char col_names[MEM_MAX_COLS][64];
  /** @brief Number of known column names. */
  size_t num_col_names;
  /** @brief Pointer to first row in table. */
  mem_row_t *head;
  /** @brief Pointer to next table in database. */
  struct mem_table *next;
} mem_table_t;

/**
 * @brief In-memory database handle state.
 * @var tables Linked list head of active database tables.
 * @var tx_snapshot Deep-copied table list saved at `BEGIN` for `ROLLBACK`.
 * @var in_tx Non-zero while an explicit transaction is active.
 * @var last_rowid Last inserted integer primary key / rowid.
 * @var last_error Buffer storing last error message string.
 * @var last_trace Buffer storing last diagnostic trace string.
 */
typedef struct {
  /** @brief Back-pointer to owning public database handle. */
  c_orm_db_t *owner_db;
  /** @brief Linked list head of active database tables. */
  mem_table_t *tables;
  /** @brief Deep-copied table list saved at `BEGIN` for `ROLLBACK`. */
  mem_table_t *tx_snapshot;
  /** @brief Non-zero while an explicit transaction is active. */
  int in_tx;
  /** @brief Last inserted integer rowid. */
  int64_t last_rowid;
  /** @brief Buffer storing last error message string. */
  char last_error[256];
  /** @brief Buffer storing last diagnostic trace string. */
  char last_trace[320];
} c_orm_memory_db_t;

/**
 * @brief Prepared query context for the in-memory driver.
 */
typedef struct {
  /** @brief Type of query being executed. */
  mem_query_type_t type;
  /** @brief Name of target table. */
  char table_name[64];
  /** @brief Explicit column list parsed from CREATE TABLE or INSERT. */
  char stmt_cols[MEM_MAX_COLS][64];
  /** @brief Number of explicit statement columns. */
  size_t num_stmt_cols;
  /** @brief Parsed SET assignments for UPDATE. */
  mem_set_t sets[MEM_MAX_SETS];
  /** @brief Number of parsed SET assignments. */
  size_t num_sets;
  /** @brief Parsed WHERE predicates (conjunctive AND). */
  mem_cond_t conds[MEM_MAX_CONDS];
  /** @brief Number of parsed WHERE predicates. */
  size_t num_conds;
  /** @brief Non-zero if ORDER BY clause is present. */
  int has_order;
  /** @brief Column name in ORDER BY clause. */
  char order_col[64];
  /** @brief Non-zero for DESC ordering, 0 for ASC. */
  int order_desc;
  /** @brief Non-zero if LIMIT clause is present. */
  int has_limit;
  /** @brief Maximum rows to return when `has_limit != 0`. */
  size_t limit_val;
  /** @brief Non-zero if OFFSET clause is present. */
  int has_offset;
  /** @brief Row offset to skip when `has_offset != 0`. */
  size_t offset_val;
  /** @brief Array of bound parameter pointers. */
  void **bound_params;
  /** @brief Highest 1-based bound parameter index populated. */
  size_t num_bound;
  /** @brief Current row pointer for simple un-ordered iteration. */
  mem_row_t *current_row;
  /** @brief Materialized result row array for filtered/sorted/paginated SELECT.
   */
  mem_row_t **result_rows;
  /** @brief Number of materialized result rows. */
  size_t result_count;
  /** @brief Current cursor position inside `result_rows`. */
  size_t result_idx;
  /** @brief Non-zero when iterating via `result_rows`. */
  int use_result_array;
  /** @brief Pointer to parent memory database instance. */
  c_orm_memory_db_t *db;
  /** @brief Flag indicating whether iteration has started. */
  int step_started;
} c_orm_memory_query_t;

/**
 * @brief Frees a single `mem_cell_t` and its owned buffers.
 * @param cell Cell pointer to free.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_mem_mem_cell_free(mem_cell_t *cell);

/**
 * @brief Deep-clones a `mem_cell_t` instance.
 * @param src Source cell pointer (may be NULL).
 * @param out_clone Output pointer receiving allocated copy.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t c_orm_mem_clone_mem_cell(const mem_cell_t *src,
                                                  mem_cell_t **out_clone);

/**
 * @brief Frees an entire linked list of `mem_table_t` structures.
 * @param head First table in list.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_mem_mem_table_list_free(mem_table_t *head);

/**
 * @brief Deep-clones an entire linked list of `mem_table_t` structures for
 * transaction rollback snapshots.
 * @param src Head of table list to clone.
 * @param out_head Output pointer receiving cloned list head.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t c_orm_mem_clone_table_list(const mem_table_t *src,
                                                    mem_table_t **out_head);

/**
 * @brief Case-insensitive ASCII prefix match helper.
 * @param s Input string.
 * @param prefix Prefix to match.
 * @param n Length of prefix.
 * @return C_ORM_OK if `s` starts with `prefix`, C_ORM_ERROR_NOT_FOUND
 * otherwise.
 */
NO_DISCARD c_orm_error_t c_orm_mem_istarts_with(const char *s,
                                                const char *prefix, size_t n);

/**
 * @brief Finds a standalone SQL keyword outside single-quoted string literals.
 * @param sql Input SQL string.
 * @param kw Uppercase ASCII keyword to search for.
 * @param out_pos Output pointer receiving the start of the keyword, or NULL.
 * @return 1 if found, or 0 otherwise.
 */
int c_orm_mem_mem_calc_find_sql_keyword(const char *sql, const char *kw,
                                        const char **out_pos);

/**
 * @brief Reads a single SQL identifier (optionally quoted or `table.col`
 * qualified, keeping the column base name).
 * @param p Cursor positioned at identifier start.
 * @param out Destination buffer.
 * @param out_sz Destination buffer capacity.
 * @param out_next Output cursor following identifier.
 * @return 1 if a non-empty identifier was read, 0 otherwise.
 */
int c_orm_mem_mem_calc_parse_sql_ident(const char *p, char *out, size_t out_sz,
                                       const char **out_next);

/**
 * @brief Parses an optional-sign base-10 integer prefix from `s`.
 * @param s Input character cursor.
 * @param out_end Output pointer receiving the first unconsumed character.
 * @param out_val Output signed 64-bit integer value.
 * @return 1 if at least one digit was parsed without overflow, or 0 otherwise.
 */
int c_orm_mem_mem_calc_parse_int64(const char *s, const char **out_end,
                                   int64_t *out_val);

/**
 * @brief Parses a scalar RHS value (`?`, `$N`, `'str'`, `NULL`, integer, or
 * float) and increments `*io_param_seq` when consuming `?`.
 * @param p Cursor positioned at value start.
 * @param io_param_seq Running 1-based positional `?` counter.
 * @param out_is_param Output flag set to 1 for bound parameter.
 * @param out_param_idx Output 1-based parameter index.
 * @param out_lit_type Output inline literal type.
 * @param out_i64 Output integer literal.
 * @param out_d Output float literal.
 * @param out_s Output string literal buffer (128 bytes).
 * @param out_next Output cursor after value token.
 * @return C_ORM_OK on success.
 */
NO_DISCARD c_orm_error_t c_orm_mem_parse_rhs_value(
    const char *p, size_t *io_param_seq, int *out_is_param,
    size_t *out_param_idx, mem_val_type_t *out_lit_type, int64_t *out_i64,
    double *out_d, char *out_s, const char **out_next);

/**
 * @brief Parses conjunctive `WHERE col op val [AND ...]` clauses until
 * `ORDER BY`, `LIMIT`, `OFFSET`, `;`, or end-of-string.
 * @param where_start Pointer right after `WHERE`.
 * @param io_param_seq Running 1-based `?` parameter sequence counter.
 * @param q Target query structure to populate.
 * @return C_ORM_OK on success.
 */
NO_DISCARD c_orm_error_t c_orm_mem_parse_where_clause(const char *where_start,
                                                      size_t *io_param_seq,
                                                      c_orm_memory_query_t *q);

/**
 * @brief Resolves a column name to its 0-based index on `t`, falling back to
 * index 0 for `"id"` when column names were not declared via DDL/INSERT.
 * @param t Table structure.
 * @param col_name Column name to look up.
 * @param out_idx Output 0-based index.
 * @return 1 if resolved, 0 otherwise.
 */
int c_orm_mem_mem_calc_resolve_col_index(const mem_table_t *t,
                                         const char *col_name, size_t *out_idx);

/**
 * @brief Orders two `mem_cell_t` values (`< 0`, `0`, `> 0`), treating NULL
 * as ordering first.
 * @param a Left cell (may be NULL).
 * @param b Right cell (may be NULL).
 * @param out_ord Output ordering sign (`< 0`, `0`, `> 0`).
 * @return 1 if comparable, or 0 otherwise.
 */
int c_orm_mem_mem_cmp_cells(const mem_cell_t *a, const mem_cell_t *b,
                            int *out_ord);

/**
 * @brief Evaluates all conjunctive WHERE conditions in `q` against `row`.
 * @param q Prepared query with bound parameters.
 * @param t Table containing `row`.
 * @param row Candidate row.
 * @return 1 if `row` matches, or 0 otherwise.
 */
int c_orm_mem_mem_calc_eval_where_row(const c_orm_memory_query_t *q,
                                      const mem_table_t *t,
                                      const mem_row_t *row);

/**
 * @brief Helper to retrieve a cell from the current row.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_cell Output pointer receiving the cell.
 * @return C_ORM_OK if found, or C_ORM_ERROR_NOT_FOUND otherwise.
 */
NO_DISCARD c_orm_error_t c_orm_mem_mem_get_row_cell(c_orm_query_t *query,
                                                    int index,
                                                    mem_cell_t **out_cell);

/**
 * @brief Disconnects and frees an in-memory database instance.
 * @param db Database handle to close.
 * @return 0 on success.
 */
NO_DISCARD c_orm_error_t c_orm_mem_mem_disconnect(c_orm_db_t *db);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_MEMORY_INTERNAL_H */
