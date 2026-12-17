/**
 * @file c_orm_memory_stmt.c
 * @brief In-memory prepared statement execution, parameter binding, column
 * accessors, and vtable.
 */

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_memory_internal.h"
#include "c_orm_log.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(__DOS__) || defined(MSDOS) || defined(_DOS)
#include <time.h>
#elif !defined(_WIN32) && !defined(_WIN64)
#include <sys/time.h>
#endif
/* clang-format on */

#if defined(_WIN32) || defined(_WIN64)
/**
 * @brief Win32 64-bit performance counter union without including windows.h.
 * @var u Split 32-bit low/high halves.
 * @var QuadPart Signed 64-bit counter value.
 */
typedef union _MEM_LARGE_INTEGER {
  /** @brief Split 32-bit low and high halves. */
  struct {
    /** @brief Low-order 32 bits. */
    unsigned long LowPart;
    /** @brief High-order 32 bits. */
    long HighPart;
  } u; /**< @brief Split 32-bit low and high halves. */
#if defined(_MSC_VER)
  /** @brief Signed 64-bit integer tick value. */
  __int64 QuadPart;
#else
  /** @brief Signed 64-bit integer tick value. */
  c_orm_int64_t QuadPart;
#endif
} MEM_LARGE_INTEGER;

/**
 * @brief Retrieves the current value of the Win32 performance counter.
 * @param lpPerformanceCount Output pointer receiving the counter value.
 * @return Non-zero on success, or 0 on failure.
 */
__declspec(dllimport) int __stdcall QueryPerformanceCounter(
    MEM_LARGE_INTEGER *lpPerformanceCount);

/**
 * @brief Retrieves the frequency of the Win32 performance counter.
 * @param lpFrequency Output pointer receiving ticks per second.
 * @return Non-zero on success, or 0 on failure.
 */
__declspec(dllimport) int __stdcall QueryPerformanceFrequency(
    MEM_LARGE_INTEGER *lpFrequency);
#endif

#ifdef C_ORM_TEST_ALLOCATOR
/** @brief Optional simulated step duration in ms for slow-query telemetry
 * tests. */
C_ORM_EXPORT double c_orm_mock_mem_step_elapsed_ms = -1.0;
#endif
/**
 * @brief Parses parenthesized column list `(col1 [TYPE], col2 [TYPE], ...)`
 * into `q->stmt_cols`.
 * @param paren_open Pointer to `'('`.
 * @param q Target query structure.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t parse_column_list(const char *paren_open,
                                       c_orm_memory_query_t *q) {
  const char *p = paren_open + 1;
  int depth = 1;
  c_orm_error_t rc;
  while (*p && q->num_stmt_cols < MEM_MAX_COLS) {
    char col[64];
    MEM_SKIP_WS(p);
    if (*p == ')') {
      break;
    }
    /* Skip table-level constraints in CREATE TABLE */
    if (MEM_ISTARTS(p, "PRIMARY", 7) || MEM_ISTARTS(p, "FOREIGN", 7) ||
        MEM_ISTARTS(p, "UNIQUE", 6) || MEM_ISTARTS(p, "CONSTRAINT", 10) ||
        MEM_ISTARTS(p, "CHECK", 5)) {
      while (*p && !(depth == 1 && (*p == ',' || *p == ')'))) {
        if (*p == '(')
          depth++;
        else if (*p == ')')
          depth--;
        p++;
      }
      if (*p == ',')
        p++;
      continue;
    }
    if (c_orm_mem_mem_calc_parse_sql_ident(p, col, sizeof(col), &p)) {
      rc = C_ORM_STRCPY(q->stmt_cols[q->num_stmt_cols], 64, col);
      if (rc != C_ORM_OK)
        return rc;
      q->num_stmt_cols++;
    }
    while (*p && !(depth == 1 && (*p == ',' || *p == ')'))) {
      if (*p == '(')
        depth++;
      else if (*p == ')')
        depth--;
      p++;
    }
    if (*p == ',') {
      p++;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Prepares an in-memory query statement.
 * @param db Database handle.
 * @param sql SQL statement string.
 * @param out_query Pointer to receive allocated query handle.
 * @return 0 on success, non-zero on error.
 */
static c_orm_error_t mem_prepare(c_orm_db_t *db, const char *sql,
                                 c_orm_query_t **out_query) {
  c_orm_memory_query_t *q;
  c_orm_memory_db_t *ctx;
  const char *p;
  const char *kw_pos = NULL;
  size_t param_seq = 0;
  c_orm_error_t rc = C_ORM_OK;

  LOG_DEBUG("mem_prepare: entry");
  if (!db || !db->driver_data) {
    return C_ORM_ERROR_SQL;
  }
  ctx = (c_orm_memory_db_t *)db->driver_data;
  if (!sql || !out_query) {
    rc = C_ORM_STRCPY(ctx->last_error, sizeof(ctx->last_error),
                      "Invalid SQL statement");
    if (rc != C_ORM_OK) {
      return rc;
    }
    return C_ORM_ERROR_SQL;
  }
  *out_query = NULL;
  q = NULL;
  rc = c_orm_system_malloc(sizeof(c_orm_memory_query_t), (void **)&q);
  if (rc != C_ORM_OK) {
    return rc;
  }
  memset(q, 0, sizeof(*q));

  rc = c_orm_system_calloc(MEM_MAX_PARAMS, sizeof(void *),
                           (void **)&q->bound_params);
  if (rc != C_ORM_OK) {
    goto prepare_err;
  }
  q->db = ctx;

  p = sql;
  MEM_SKIP_WS(p);
  if (MEM_ISTARTS(p, "BEGIN", 5)) {
    q->type = MEM_QUERY_BEGIN;
  } else if (MEM_ISTARTS(p, "COMMIT", 6)) {
    q->type = MEM_QUERY_COMMIT;
  } else if (MEM_ISTARTS(p, "ROLLBACK", 8)) {
    q->type = MEM_QUERY_ROLLBACK;
  } else if (MEM_ISTARTS(p, "CREATE TABLE", 12)) {
    const char *tp = p + 12;
    MEM_SKIP_WS(tp);
    if (MEM_ISTARTS(tp, "IF NOT EXISTS", 13)) {
      tp += 13;
      MEM_SKIP_WS(tp);
    }
    if (c_orm_mem_mem_calc_parse_sql_ident(tp, q->table_name,
                                           sizeof(q->table_name), &tp)) {
      MEM_SKIP_WS(tp);
      if (*tp == '(') {
        q->type = MEM_QUERY_CREATE_TABLE;
        rc = parse_column_list(tp, q);
        if (rc != C_ORM_OK) {
          goto prepare_err;
        }
      } else {
        q->type = MEM_QUERY_RAW;
      }
    } else {
      q->type = MEM_QUERY_RAW;
    }
  } else if (MEM_ISTARTS(p, "SELECT", 6)) {
    int has_from = c_orm_mem_mem_calc_find_sql_keyword(p, "FROM", &kw_pos);
    int id_ok = 0;
    if (has_from) {
      id_ok = c_orm_mem_mem_calc_parse_sql_ident(kw_pos + 4, q->table_name,
                                                 sizeof(q->table_name), &p);
    }
    if (has_from && id_ok) {
      const char *after_tbl = p;
      q->type = MEM_QUERY_SELECT_ALL;
      if (c_orm_mem_mem_calc_find_sql_keyword(after_tbl, "WHERE", &kw_pos)) {
        q->type = MEM_QUERY_SELECT_PK;
        rc = c_orm_mem_parse_where_clause(kw_pos + 5, &param_seq, q);
        if (rc != C_ORM_OK) {
          goto prepare_err;
        }
      }
      if (c_orm_mem_mem_calc_find_sql_keyword(after_tbl, "ORDER", &kw_pos)) {
        const char *op = kw_pos + 5;
        MEM_SKIP_WS(op);
        if (MEM_ISTARTS(op, "BY", 2)) {
          op += 2;
          if (c_orm_mem_mem_calc_parse_sql_ident(op, q->order_col,
                                                 sizeof(q->order_col), &op)) {
            MEM_SKIP_WS(op);
            if (MEM_ISTARTS(op, "DESC", 4)) {
              q->order_desc = 1;
            }
            q->has_order = 1;
          }
        }
      }
      if (c_orm_mem_mem_calc_find_sql_keyword(after_tbl, "LIMIT", &kw_pos)) {
        int64_t lv = 0;
        const char *ep = NULL;
        const char *lp = kw_pos + 5;
        MEM_SKIP_WS(lp);
        if (c_orm_mem_mem_calc_parse_int64(lp, &ep, &lv) && lv >= 0) {
          q->has_limit = 1;
          q->limit_val = (size_t)lv;
        }
      }
      if (c_orm_mem_mem_calc_find_sql_keyword(after_tbl, "OFFSET", &kw_pos)) {
        int64_t ov = 0;
        const char *ep = NULL;
        const char *op2 = kw_pos + 6;
        MEM_SKIP_WS(op2);
        if (c_orm_mem_mem_calc_parse_int64(op2, &ep, &ov) && ov >= 0) {
          q->has_offset = 1;
          q->offset_val = (size_t)ov;
        }
      }
    } else {
      q->type = MEM_QUERY_RAW;
    }
  } else if (MEM_ISTARTS(p, "INSERT INTO", 11)) {
    const char *tp = p + 11;
    q->type = MEM_QUERY_INSERT;
    if (c_orm_mem_mem_calc_parse_sql_ident(tp, q->table_name,
                                           sizeof(q->table_name), &tp)) {
      MEM_SKIP_WS(tp);
      if (*tp == '(') {
        rc = parse_column_list(tp, q);
        if (rc != C_ORM_OK) {
          goto prepare_err;
        }
      }
    }
  } else if (MEM_ISTARTS(p, "UPDATE", 6)) {
    const char *tp = p + 6;
    q->type = MEM_QUERY_UPDATE;
    if (c_orm_mem_mem_calc_parse_sql_ident(tp, q->table_name,
                                           sizeof(q->table_name), &tp)) {
      if (c_orm_mem_mem_calc_find_sql_keyword(tp, "SET", &kw_pos)) {
        const char *sp = kw_pos + 3;
        while (*sp && q->num_sets < MEM_MAX_SETS) {
          mem_set_t *s;
          MEM_SKIP_WS(sp);
          if (!*sp || *sp == ';' || MEM_ISTARTS(sp, "WHERE", 5)) {
            break;
          }
          s = &q->sets[q->num_sets];
          memset(s, 0, sizeof(*s));
          if (!c_orm_mem_mem_calc_parse_sql_ident(sp, s->col_name,
                                                  sizeof(s->col_name), &sp)) {
            break;
          }
          MEM_SKIP_WS(sp);
          if (*sp != '=') {
            break;
          }
          sp++;
          rc = c_orm_mem_parse_rhs_value(sp, &param_seq, &s->is_param,
                                         &s->param_idx, &s->lit_type,
                                         &s->lit_i64, &s->lit_d, s->lit_s, &sp);
          if (rc != C_ORM_OK) {
            goto prepare_err;
          }
          q->num_sets++;
          MEM_SKIP_WS(sp);
          if (*sp == ',') {
            sp++;
          }
        }
      }
      if (c_orm_mem_mem_calc_find_sql_keyword(tp, "WHERE", &kw_pos)) {
        rc = c_orm_mem_parse_where_clause(kw_pos + 5, &param_seq, q);
        if (rc != C_ORM_OK) {
          goto prepare_err;
        }
      }
    }
  } else if (MEM_ISTARTS(p, "DELETE FROM", 11)) {
    const char *tp = p + 11;
    q->type = MEM_QUERY_DELETE;
    if (c_orm_mem_mem_calc_parse_sql_ident(tp, q->table_name,
                                           sizeof(q->table_name), &tp)) {
      if (c_orm_mem_mem_calc_find_sql_keyword(tp, "WHERE", &kw_pos)) {
        rc = c_orm_mem_parse_where_clause(kw_pos + 5, &param_seq, q);
        if (rc != C_ORM_OK) {
          goto prepare_err;
        }
      }
    }
  } else {
    q->type = MEM_QUERY_RAW;
  }

  *out_query = (c_orm_query_t *)q;
  LOG_DEBUG("mem_prepare: exit");
  return C_ORM_OK;

prepare_err:;
  c_orm_system_free(q->bound_params);
  c_orm_system_free(q);
  return rc;
}

/**
 * @brief Helper to allocate or replace a bound cell at a 1-based parameter
 * index.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @param out_cell Output pointer receiving the allocated cell.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t get_or_alloc_bound_cell(c_orm_query_t *query, int index,
                                             mem_cell_t **out_cell) {
  c_orm_memory_query_t *q = (c_orm_memory_query_t *)query;
  mem_cell_t *cell;
  c_orm_error_t rc;
  if (!q || index < 1 || index > MEM_MAX_PARAMS) {
    return C_ORM_ERROR_BIND;
  }
  if (q->bound_params[index - 1]) {
    rc = c_orm_mem_mem_cell_free((mem_cell_t *)q->bound_params[index - 1]);
    q->bound_params[index - 1] = NULL;
    if (rc != C_ORM_OK) {
      return rc;
    }
  }
  cell = NULL;
  rc = c_orm_system_calloc(1, sizeof(mem_cell_t), (void **)&cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  q->bound_params[index - 1] = cell;
  if ((size_t)index > q->num_bound) {
    q->num_bound = (size_t)index;
  }
  *out_cell = cell;
  return C_ORM_OK;
}

/**
 * @brief Binds a 32-bit integer parameter.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @param val Value to bind.
 * @return 0 on success.
 */
static c_orm_error_t mem_bind_int32(c_orm_query_t *query, int index,
                                    int32_t val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  rc = get_or_alloc_bound_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cell->type = MEM_VAL_INT32;
  cell->i32 = val;
  cell->i64 = (int64_t)val;
  return C_ORM_OK;
}

/**
 * @brief Binds a 64-bit integer parameter.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @param val Value to bind.
 * @return 0 on success.
 */
static c_orm_error_t mem_bind_int64(c_orm_query_t *query, int index,
                                    int64_t val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  rc = get_or_alloc_bound_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cell->type = MEM_VAL_INT64;
  cell->i64 = val;
  cell->i32 = (int32_t)val;
  return C_ORM_OK;
}

/**
 * @brief Binds a double floating-point parameter.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @param val Value to bind.
 * @return 0 on success.
 */
static c_orm_error_t mem_bind_double(c_orm_query_t *query, int index,
                                     double val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  rc = get_or_alloc_bound_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cell->type = MEM_VAL_DOUBLE;
  cell->d = val;
  return C_ORM_OK;
}

/**
 * @brief Releases and clears a bound parameter slot after a failed bind copy.
 * @param query In-memory query handle.
 * @param index 1-based parameter ordinal.
 * @return C_ORM_OK on success, or cell free error code.
 */
static c_orm_error_t mem_drop_bound_cell_cleanup_free(c_orm_query_t *query,
                                                      int index) {
  c_orm_memory_query_t *q = (c_orm_memory_query_t *)query;
  mem_cell_t *c = (mem_cell_t *)q->bound_params[index - 1];
  q->bound_params[index - 1] = NULL;
  return c_orm_mem_mem_cell_free(c);
}

/**
 * @brief Binds a string parameter.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @param val Value string to bind.
 * @return 0 on success.
 */
static c_orm_error_t mem_bind_string(c_orm_query_t *query, int index,
                                     const char *val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  rc = get_or_alloc_bound_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cell->type = MEM_VAL_STRING;
  if (val) {
    rc = C_ORM_STRDUP(val, &cell->s);
    if (rc != C_ORM_OK) {
      mem_drop_bound_cell_cleanup_free(query, index);
      return rc;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Binds a binary blob parameter.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @param val Pointer to blob buffer.
 * @param size Size in bytes.
 * @return 0 on success.
 */
static c_orm_error_t mem_bind_blob(c_orm_query_t *query, int index,
                                   const void *val, size_t size) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  rc = get_or_alloc_bound_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cell->type = MEM_VAL_BLOB;
  if (val) {
    cell->blob = NULL;
    rc = c_orm_system_malloc(size, &cell->blob);
    if (rc != C_ORM_OK) {
      mem_drop_bound_cell_cleanup_free(query, index);
      return rc;
    }
    memcpy(cell->blob, val, size);
    cell->blob_size = size;
  }
  return C_ORM_OK;
}

/**
 * @brief Binds a NULL parameter.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @return 0 on success.
 */
static c_orm_error_t mem_bind_null(c_orm_query_t *query, int index) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  rc = get_or_alloc_bound_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cell->type = MEM_VAL_NULL;
  return C_ORM_OK;
}

/**
 * @brief Finds or creates a `mem_table_t` in `db->tables` and records any new
 * statement column names.
 * @param q Query handle containing table name and optional `stmt_cols`.
 * @param out_table Output table pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t find_or_create_table(c_orm_memory_query_t *q,
                                          mem_table_t **out_table) {
  mem_table_t *t = q->db->tables;
  int is_new = 0;
  size_t i;
  c_orm_error_t rc;

  while (t && strcmp(t->name, q->table_name) != 0) {
    t = t->next;
  }
  if (!t) {
    rc = c_orm_system_malloc(sizeof(mem_table_t), (void **)&t);
    if (rc != C_ORM_OK) {
      return rc;
    }
    memset(t, 0, sizeof(*t));
    rc = C_ORM_STRDUP(q->table_name, &t->name);
    if (rc != C_ORM_OK) {
      c_orm_system_free(t);
      return rc;
    }
    is_new = 1;
  }
  if (t->num_col_names == 0 && q->num_stmt_cols > 0) {
    for (i = 0; i < q->num_stmt_cols; ++i) {
      rc = C_ORM_STRCPY(t->col_names[i], 64, q->stmt_cols[i]);
      if (rc != C_ORM_OK) {
        goto cleanup_err;
      }
    }
    t->num_col_names = q->num_stmt_cols;
  }
  if (is_new) {
    t->next = q->db->tables;
    q->db->tables = t;
  }
  *out_table = t;
  return C_ORM_OK;

cleanup_err:
  if (is_new) {
    c_orm_system_free(t->name);
    c_orm_system_free(t);
  }
  return rc;
}

/**
 * @brief Materializes filtered, sorted, and paginated `SELECT` result rows
 * into `q->result_rows`.
 * @param q Query context.
 * @param t Source table (may be NULL).
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t materialize_select_rows(c_orm_memory_query_t *q,
                                             const mem_table_t *t) {
  size_t count = 0;
  size_t cap = 0;
  mem_row_t **arr = NULL;
  mem_row_t *r;

  c_orm_system_free(q->result_rows);
  q->result_rows = NULL;
  q->result_count = 0;
  q->result_idx = 0;
  q->use_result_array = 0;
  if (!t) {
    q->use_result_array = 1;
    return C_ORM_OK;
  }

  for (r = t->head; r != NULL; r = r->next) {
    if (c_orm_mem_mem_calc_eval_where_row(q, t, r)) {
      if (count >= cap) {
        size_t ncap = (cap == 0) ? 8 : cap * 2;
        mem_row_t **narr = NULL;
        c_orm_error_t rc;
        if (!arr) {
          rc = c_orm_system_malloc(ncap * sizeof(mem_row_t *), (void **)&narr);
          if (rc != C_ORM_OK) {
            c_orm_system_free(arr);
            return rc;
          }
        } else {
          rc = c_orm_system_realloc(arr, ncap * sizeof(mem_row_t *),
                                    (void **)&narr);
          if (rc != C_ORM_OK) {
            c_orm_system_free(arr);
            return rc;
          }
        }
        arr = narr;
        cap = ncap;
      }
      arr[count++] = r;
    }
  }

  if (q->has_order && count > 1) {
    size_t order_idx = 0;
    if (c_orm_mem_mem_calc_resolve_col_index(t, q->order_col, &order_idx)) {
      size_t i, j;
      for (i = 1; i < count; ++i) {
        mem_row_t *key_row = arr[i];
        const mem_cell_t *kc =
            (order_idx < key_row->num_cols)
                ? (const mem_cell_t *)key_row->columns[order_idx]
                : NULL;
        j = i;
        while (j > 0) {
          const mem_cell_t *jc =
              (order_idx < arr[j - 1]->num_cols)
                  ? (const mem_cell_t *)arr[j - 1]->columns[order_idx]
                  : NULL;
          int ord = 0;
          if (!c_orm_mem_mem_cmp_cells(jc, kc, &ord)) {
            ord = 0;
          }
          if ((!q->order_desc && ord > 0) || (q->order_desc && ord < 0)) {
            arr[j] = arr[j - 1];
            j--;
          } else {
            break;
          }
        }
        arr[j] = key_row;
      }
    }
  }

  {
    size_t start = q->has_offset ? q->offset_val : 0;
    size_t avail = (start < count) ? (count - start) : 0;
    if (q->has_limit && q->limit_val < avail) {
      avail = q->limit_val;
    }
    if (start > 0 && avail > 0) {
      memmove(arr, arr + start, avail * sizeof(mem_row_t *));
    }
    q->result_rows = arr;
    q->result_count = avail;
    q->result_idx = 0;
    q->use_result_array = 1;
  }
  return C_ORM_OK;
}

/**
 * @brief Builds a new `mem_cell_t` for a SET assignment clause.
 * @param q Query context with bound parameters.
 * @param s Assignment descriptor.
 * @param out_cell Output allocated cell.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t build_set_cell(const c_orm_memory_query_t *q,
                                    const mem_set_t *s, mem_cell_t **out_cell) {
  if (s->is_param) {
    const mem_cell_t *bound =
        (s->param_idx >= 1 && s->param_idx <= MEM_MAX_PARAMS)
            ? (const mem_cell_t *)q->bound_params[s->param_idx - 1]
            : NULL;
    if (!bound) {
      mem_cell_t *nc = NULL;
      c_orm_error_t rc;
      rc = c_orm_system_calloc(1, sizeof(mem_cell_t), (void **)&nc);
      if (rc != C_ORM_OK) {
        return rc;
      }
      nc->type = MEM_VAL_NULL;
      *out_cell = nc;
      return C_ORM_OK;
    }
    return c_orm_mem_clone_mem_cell(bound, out_cell);
  } else {
    mem_cell_t tmp;
    memset(&tmp, 0, sizeof(tmp));
    tmp.type = s->lit_type;
    tmp.i64 = s->lit_i64;
    tmp.i32 = (int32_t)s->lit_i64;
    tmp.d = s->lit_d;
    tmp.s = (char *)(size_t)s->lit_s;
    return c_orm_mem_clone_mem_cell(&tmp, out_cell);
  }
}

/**
 * @brief Executes core in-memory statement stepping logic.
 * @param q In-memory query structure.
 * @param out_has_row Pointer to receive 1 if row available, 0 if done.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t mem_step_core(c_orm_memory_query_t *q, int *out_has_row) {
  mem_table_t *t;
  c_orm_error_t rc;

  *out_has_row = 0;
  if (!q) {
    return C_ORM_OK;
  }

  if (q->type == MEM_QUERY_BEGIN) {
    if (!q->db->in_tx) {
      rc = c_orm_mem_clone_table_list(q->db->tables, &q->db->tx_snapshot);
      if (rc != C_ORM_OK) {
        return rc;
      }
      q->db->in_tx = 1;
    }
    return C_ORM_OK;
  }

  if (q->type == MEM_QUERY_COMMIT) {
    if (q->db->in_tx) {
      rc = c_orm_mem_mem_table_list_free(q->db->tx_snapshot);
      q->db->tx_snapshot = NULL;
      q->db->in_tx = 0;
      return rc;
    }
    return C_ORM_OK;
  }

  if (q->type == MEM_QUERY_ROLLBACK) {
    if (q->db->in_tx) {
      rc = c_orm_mem_mem_table_list_free(q->db->tables);
      q->db->tables = q->db->tx_snapshot;
      q->db->tx_snapshot = NULL;
      q->db->in_tx = 0;
      return rc;
    }
    return C_ORM_OK;
  }

  if (q->type == MEM_QUERY_CREATE_TABLE) {
    return find_or_create_table(q, &t);
  }

  if (q->type == MEM_QUERY_INSERT) {
    mem_row_t *row = NULL;
    void **cols = NULL;
    size_t i;
    rc = c_orm_system_malloc(sizeof(mem_row_t), (void **)&row);
    if (rc != C_ORM_OK) {
      goto cleanup_insert;
    }
    if (q->num_bound > 0) {
      rc = c_orm_system_malloc(q->num_bound * sizeof(void *), (void **)&cols);
      if (rc != C_ORM_OK) {
        goto cleanup_insert;
      }
    }
    rc = find_or_create_table(q, &t);
    if (rc != C_ORM_OK) {
      goto cleanup_insert;
    }
    row->num_cols = q->num_bound;
    row->columns = cols;
    for (i = 0; i < q->num_bound; i++) {
      row->columns[i] = q->bound_params[i];
      q->bound_params[i] = NULL;
    }
    if (row->num_cols > 0 && row->columns[0]) {
      const mem_cell_t *pk = (const mem_cell_t *)row->columns[0];
      if (pk->type == MEM_VAL_INT32 || pk->type == MEM_VAL_INT64) {
        q->db->last_rowid = pk->i64;
      }
    }
    q->num_bound = 0;
    row->next = t->head;
    t->head = row;
    LOG_DEBUG("mem_step: exit insert");
    return C_ORM_OK;

  cleanup_insert:
    c_orm_system_free(cols);
    c_orm_system_free(row);
    return rc;
  }

  if (q->type == MEM_QUERY_UPDATE) {
    mem_row_t *r;
    t = q->db->tables;
    while (t && strcmp(t->name, q->table_name) != 0) {
      t = t->next;
    }
    if (!t) {
      return C_ORM_OK;
    }
    for (r = t->head; r != NULL; r = r->next) {
      size_t si;
      if (!c_orm_mem_mem_calc_eval_where_row(q, t, r)) {
        continue;
      }
      for (si = 0; si < q->num_sets; ++si) {
        size_t col_idx = 0;
        mem_cell_t *new_cell = NULL;
        if (!c_orm_mem_mem_calc_resolve_col_index(t, q->sets[si].col_name,
                                                  &col_idx)) {
          continue;
        }
        if (col_idx >= r->num_cols) {
          void **new_cols = NULL;
          size_t k;
          if (r->columns) {
            rc = c_orm_system_realloc(
                r->columns, (col_idx + 1) * sizeof(void *), (void **)&new_cols);
            if (rc != C_ORM_OK) {
              return rc;
            }
          } else {
            rc = c_orm_system_calloc(col_idx + 1, sizeof(void *),
                                     (void **)&new_cols);
            if (rc != C_ORM_OK) {
              return rc;
            }
          }
          for (k = r->num_cols; k <= col_idx; ++k) {
            new_cols[k] = NULL;
          }
          r->columns = new_cols;
          r->num_cols = col_idx + 1;
        }
        rc = build_set_cell(q, &q->sets[si], &new_cell);
        if (rc != C_ORM_OK) {
          return rc;
        }
        rc = c_orm_mem_mem_cell_free((mem_cell_t *)r->columns[col_idx]);
        r->columns[col_idx] = new_cell;
        if (rc != C_ORM_OK) {
          return rc;
        }
      }
    }
    return C_ORM_OK;
  }

  if (q->type == MEM_QUERY_DELETE) {
    mem_row_t **prev;
    t = q->db->tables;
    while (t && strcmp(t->name, q->table_name) != 0) {
      t = t->next;
    }
    if (!t) {
      return C_ORM_OK;
    }
    prev = &t->head;
    while (*prev) {
      mem_row_t *cur = *prev;
      if (c_orm_mem_mem_calc_eval_where_row(q, t, cur)) {
        size_t ci;
        c_orm_error_t row_rc = C_ORM_OK;
        c_orm_error_t frc;
        *prev = cur->next;
        for (ci = 0; ci < cur->num_cols; ++ci) {
          frc = c_orm_mem_mem_cell_free((mem_cell_t *)cur->columns[ci]);
          if (frc != C_ORM_OK && row_rc == C_ORM_OK) {
            row_rc = frc;
          }
        }
        frc = c_orm_system_free(cur->columns);
        if (frc != C_ORM_OK && row_rc == C_ORM_OK) {
          row_rc = frc;
        }
        frc = c_orm_system_free(cur);
        if (frc != C_ORM_OK && row_rc == C_ORM_OK) {
          row_rc = frc;
        }
        if (row_rc != C_ORM_OK) {
          return row_rc;
        }
      } else {
        prev = &cur->next;
      }
    }
    return C_ORM_OK;
  }

  if (q->type == MEM_QUERY_SELECT_ALL || q->type == MEM_QUERY_SELECT_PK) {
    if (!q->step_started) {
      t = q->db->tables;
      while (t && strcmp(t->name, q->table_name) != 0) {
        t = t->next;
      }
      if (q->num_conds > 0 || q->has_order || q->has_limit || q->has_offset) {
        rc = materialize_select_rows(q, t);
        if (rc != C_ORM_OK) {
          return rc;
        }
      } else {
        q->current_row = t ? t->head : NULL;
      }
      q->step_started = 1;
    } else if (!q->use_result_array && q->current_row) {
      q->current_row = q->current_row->next;
    }

    if (q->use_result_array) {
      if (q->result_idx < q->result_count) {
        q->current_row = q->result_rows[q->result_idx++];
        *out_has_row = 1;
      } else {
        q->current_row = NULL;
        *out_has_row = 0;
      }
    } else if (q->current_row) {
      *out_has_row = 1;
    }
  }

  LOG_DEBUG("mem_step: exit");
  return C_ORM_OK;
}

/**
 * @brief Steps execution of an in-memory statement with slow-query telemetry.
 * @param query Query handle.
 * @param out_has_row Pointer to receive 1 if row available, 0 if done.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t mem_step(c_orm_query_t *query, int *out_has_row) {
  c_orm_memory_query_t *q = (c_orm_memory_query_t *)query;
  c_orm_db_t *owner_db = q ? q->db->owner_db : NULL;
  c_orm_error_t rc;
  double elapsed = 0.0;
#if defined(_WIN32) || defined(_WIN64)
  MEM_LARGE_INTEGER start_t;
  MEM_LARGE_INTEGER end_t;
  MEM_LARGE_INTEGER freq;
  start_t.QuadPart = 0;
  end_t.QuadPart = 0;
  freq.QuadPart = 0;
#elif defined(__DOS__) || defined(MSDOS) || defined(_DOS)
  clock_t start_t = 0;
  clock_t end_t = 0;
#else
  struct timeval start_t;
  struct timeval end_t;
  start_t.tv_sec = 0;
  start_t.tv_usec = 0;
  end_t.tv_sec = 0;
  end_t.tv_usec = 0;
#endif

  if (!out_has_row) {
    return C_ORM_ERROR_STEP;
  }

  if (owner_db && owner_db->slow_query_threshold_ms > 0) {
#if defined(_WIN32) || defined(_WIN64)
    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&start_t);
#elif defined(__DOS__) || defined(MSDOS) || defined(_DOS)
    start_t = clock();
#else
    gettimeofday(&start_t, NULL);
#endif
  }

  rc = mem_step_core(q, out_has_row);
  if (rc != C_ORM_OK) {
    return rc;
  }

  if (owner_db && owner_db->slow_query_threshold_ms > 0) {
#if defined(_WIN32) || defined(_WIN64)
    QueryPerformanceCounter(&end_t);
    elapsed = (double)(end_t.QuadPart - start_t.QuadPart) * 1000.0 /
              (double)freq.QuadPart;
#elif defined(__DOS__) || defined(MSDOS) || defined(_DOS)
    end_t = clock();
    elapsed = (double)(end_t - start_t) * 1000.0 / (double)CLOCKS_PER_SEC;
#else
    gettimeofday(&end_t, NULL);
    elapsed = (double)(end_t.tv_sec - start_t.tv_sec) * 1000.0 +
              (double)(end_t.tv_usec - start_t.tv_usec) / 1000.0;
#endif
#ifdef C_ORM_TEST_ALLOCATOR
    if (c_orm_mock_mem_step_elapsed_ms >= 0.0) {
      elapsed = c_orm_mock_mem_step_elapsed_ms;
    }
#endif
    if (elapsed >= (double)owner_db->slow_query_threshold_ms) {
      owner_db->telemetry.slow_queries_logged++;
      if (owner_db->log_cb) {
        char log_msg[96];
        size_t tlen = strlen(q->table_name);
        c_orm_error_t lrc;
        memcpy(log_msg, "SLOW QUERY: ", 12);
        memcpy(log_msg + 12, q->table_name, tlen + 1);
        lrc = owner_db->log_cb(log_msg, owner_db->log_user_data);
        if (lrc != C_ORM_OK) {
          *out_has_row = 0;
          c_orm_system_free(q->result_rows);
          q->result_rows = NULL;
          q->result_count = 0;
          q->result_idx = 0;
          q->use_result_array = 0;
          q->current_row = NULL;
          q->step_started = 0;
          return lrc;
        }
      }
    }
  }

  return C_ORM_OK;
}

/**
 * @brief Retrieves a 32-bit integer column value.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_val Pointer to receive integer value.
 * @return Error code.
 */
static c_orm_error_t mem_get_int32(c_orm_query_t *query, int index,
                                   int32_t *out_val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  if (!out_val) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  rc = c_orm_mem_mem_get_row_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_val = cell->i32;
  return C_ORM_OK;
}

/**
 * @brief Retrieves a 64-bit integer column value.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_val Pointer to receive 64-bit integer value.
 * @return Error code.
 */
static c_orm_error_t mem_get_int64(c_orm_query_t *query, int index,
                                   int64_t *out_val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  if (!out_val) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  rc = c_orm_mem_mem_get_row_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_val = cell->i64;
  return C_ORM_OK;
}

/**
 * @brief Retrieves a double floating-point column value.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_val Pointer to receive double value.
 * @return Error code.
 */
static c_orm_error_t mem_get_double(c_orm_query_t *query, int index,
                                    double *out_val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  if (!out_val) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  rc = c_orm_mem_mem_get_row_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_val = cell->d;
  return C_ORM_OK;
}

/**
 * @brief Retrieves a string column value.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_val Pointer to receive string pointer.
 * @return Error code.
 */
static c_orm_error_t mem_get_string(c_orm_query_t *query, int index,
                                    const char **out_val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  if (!out_val) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  rc = c_orm_mem_mem_get_row_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_val = cell->s;
  return C_ORM_OK;
}

/**
 * @brief Retrieves a binary blob column value.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_val Pointer to receive blob buffer pointer.
 * @param out_size Pointer to receive blob size in bytes.
 * @return Error code.
 */
static c_orm_error_t mem_get_blob(c_orm_query_t *query, int index,
                                  const void **out_val, size_t *out_size) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  if (!out_val || !out_size) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  rc = c_orm_mem_mem_get_row_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_val = cell->blob;
  *out_size = cell->blob_size;
  return C_ORM_OK;
}

/**
 * @brief Checks if a column value is NULL.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_is_null Pointer to receive 1 if NULL, 0 otherwise.
 * @return 0 on success.
 */
static c_orm_error_t mem_is_null(c_orm_query_t *query, int index,
                                 int *out_is_null) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  if (out_is_null) {
    rc = c_orm_mem_mem_get_row_cell(query, index, &cell);
    if (rc == C_ORM_OK) {
      *out_is_null = (cell->type == MEM_VAL_NULL) ? 1 : 0;
    } else {
      *out_is_null = 1;
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Finalizes and frees a query handle.
 * @param query Query handle to destroy.
 * @return 0 on success.
 */
static c_orm_error_t mem_finalize(c_orm_query_t *query) {
  c_orm_memory_query_t *q;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc;
  size_t i;
  if (!query) {
    return C_ORM_OK;
  }
  q = (c_orm_memory_query_t *)query;
  for (i = 0; i < MEM_MAX_PARAMS; i++) {
    if (q->bound_params[i]) {
      frc = c_orm_mem_mem_cell_free((mem_cell_t *)q->bound_params[i]);
      if (frc != C_ORM_OK && rc == C_ORM_OK)
        rc = frc;
    }
  }
  frc = c_orm_system_free(q->result_rows);
  if (frc != C_ORM_OK && rc == C_ORM_OK)
    rc = frc;
  frc = c_orm_system_free(q->bound_params);
  if (frc != C_ORM_OK && rc == C_ORM_OK)
    rc = frc;
  frc = c_orm_system_free(q);
  if (frc != C_ORM_OK && rc == C_ORM_OK)
    rc = frc;
  return rc;
}

/**
 * @brief Resets a prepared statement for re-execution.
 * @param query Query handle to reset.
 * @return 0 on success.
 */
static c_orm_error_t mem_reset(c_orm_query_t *query) {
  c_orm_memory_query_t *q = (c_orm_memory_query_t *)query;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc;
  size_t i;
  if (q) {
    for (i = 0; i < MEM_MAX_PARAMS; ++i) {
      if (q->bound_params[i]) {
        frc = c_orm_mem_mem_cell_free((mem_cell_t *)q->bound_params[i]);
        q->bound_params[i] = NULL;
        if (frc != C_ORM_OK && rc == C_ORM_OK) {
          rc = frc;
        }
      }
    }
    q->num_bound = 0;
    frc = c_orm_system_free(q->result_rows);
    if (frc != C_ORM_OK && rc == C_ORM_OK) {
      rc = frc;
    }
    q->result_rows = NULL;
    q->result_count = 0;
    q->result_idx = 0;
    q->use_result_array = 0;
    q->current_row = NULL;
    q->step_started = 0;
  }
  return rc;
}

/**
 * @brief Retrieves the last error message string.
 * @param db Database handle.
 * @param out_message Pointer to receive error message pointer.
 * @return Error code.
 */
static c_orm_error_t mem_get_last_error(c_orm_db_t *db,
                                        const char **out_message) {
  c_orm_memory_db_t *ctx;
  if (!db || !db->driver_data || !out_message) {
    return C_ORM_ERROR_UNKNOWN;
  }
  ctx = (c_orm_memory_db_t *)db->driver_data;
  *out_message = ctx->last_error;
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Retrieves a formatted diagnostic trace string for the in-memory
 * driver.
 * @param db Database handle.
 * @param out_trace Pointer to receive trace string pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_NULL_POINTER on invalid
 * arguments.
 */
static c_orm_error_t mem_get_last_trace(c_orm_db_t *db,
                                        const char **out_trace) {
  c_orm_memory_db_t *ctx;
  c_orm_error_t rc;
  if (!db || !db->driver_data || !out_trace) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  ctx = (c_orm_memory_db_t *)db->driver_data;
  memcpy(ctx->last_trace, "[MemoryDriver] ", 15);
  rc = C_ORM_STRCPY(ctx->last_trace + 15, sizeof(ctx->last_trace) - 15,
                    ctx->last_error[0] ? ctx->last_error : "OK");
  if (rc != C_ORM_OK) {
    return rc;
  }
  *out_trace = ctx->last_trace;
  return C_ORM_OK;
}

/**
 * @brief Retrieves the last inserted rowid.
 * @param db Database handle.
 * @param out_id Pointer to receive row ID.
 * @return Error code.
 */
static c_orm_error_t mem_get_last_insert_rowid(c_orm_db_t *db,
                                               int64_t *out_id) {
  c_orm_memory_db_t *ctx;
  if (!db || !out_id) {
    if (out_id) {
      *out_id = 0;
    }
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }
  ctx = (c_orm_memory_db_t *)db->driver_data;
  if (ctx && ctx->last_rowid > 0) {
    *out_id = ctx->last_rowid;
    return C_ORM_OK;
  }
  *out_id = 0;
  return C_ORM_ERROR_NOT_IMPLEMENTED;
}

/**
 * @brief Retrieves the number of columns in the result set.
 * @param query Query handle.
 * @param out_count Pointer to receive column count.
 * @return Error code.
 */
static c_orm_error_t mem_get_column_count(c_orm_query_t *query,
                                          int *out_count) {
  c_orm_memory_query_t *q = (c_orm_memory_query_t *)query;
  mem_table_t *t;
  if (out_count) {
    *out_count = 0;
  }
  if (!q || !out_count ||
      (q->type != MEM_QUERY_SELECT_ALL && q->type != MEM_QUERY_SELECT_PK)) {
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }
  t = q->db->tables;
  while (t && strcmp(t->name, q->table_name) != 0) {
    t = t->next;
  }
  if (t && t->num_col_names > 0) {
    *out_count = (int)t->num_col_names;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_NOT_IMPLEMENTED;
}

/**
 * @brief Retrieves the name of a result column.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_name Pointer to receive column name string.
 * @return Error code.
 */
static c_orm_error_t mem_get_column_name(c_orm_query_t *query, int index,
                                         const char **out_name) {
  c_orm_memory_query_t *q = (c_orm_memory_query_t *)query;
  mem_table_t *t;
  if (out_name) {
    *out_name = NULL;
  }
  if (!q || !out_name || index < 0 ||
      (q->type != MEM_QUERY_SELECT_ALL && q->type != MEM_QUERY_SELECT_PK)) {
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  }
  t = q->db->tables;
  while (t && strcmp(t->name, q->table_name) != 0) {
    t = t->next;
  }
  if (t && (size_t)index < t->num_col_names) {
    *out_name = t->col_names[index];
    return C_ORM_OK;
  }
  return C_ORM_ERROR_NOT_IMPLEMENTED;
}

/**
 * @brief Binds an exact fixed-point decimal parameter in the memory driver.
 * @param query Query handle.
 * @param index 1-based parameter index.
 * @param val Decimal value pointer.
 * @return C_ORM_OK on success, or an error code.
 */
static c_orm_error_t mem_bind_decimal(c_orm_query_t *query, int index,
                                      const c_orm_decimal_t *val) {
  mem_cell_t *cell = NULL;
  char sbuf[64];
  c_orm_error_t rc;
  if (!val) {
    return mem_bind_null(query, index);
  }
  rc = c_orm_decimal_to_str(val, sbuf, sizeof(sbuf), NULL);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = get_or_alloc_bound_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  cell->type = MEM_VAL_DECIMAL;
  cell->dec = *val;
  rc = C_ORM_STRDUP(sbuf, &cell->s);
  if (rc != C_ORM_OK) {
    mem_drop_bound_cell_cleanup_free(query, index);
    return rc;
  }
  return C_ORM_OK;
}

/**
 * @brief Retrieves an exact fixed-point decimal column value from the memory
 * driver.
 * @param query Query handle.
 * @param index 0-based column index.
 * @param out_val Output pointer receiving decimal value.
 * @return C_ORM_OK on success, or an error code.
 */
static c_orm_error_t mem_get_decimal(c_orm_query_t *query, int index,
                                     c_orm_decimal_t *out_val) {
  mem_cell_t *cell = NULL;
  c_orm_error_t rc;
  if (!out_val) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = c_orm_mem_mem_get_row_cell(query, index, &cell);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (cell->type == MEM_VAL_DECIMAL) {
    *out_val = cell->dec;
    return C_ORM_OK;
  }
  if (cell->type == MEM_VAL_INT32) {
    return c_orm_decimal_from_int64((c_orm_int64_t)cell->i32, out_val);
  }
  if (cell->type == MEM_VAL_INT64) {
    return c_orm_decimal_from_int64((c_orm_int64_t)cell->i64, out_val);
  }
  if (cell->type == MEM_VAL_STRING && cell->s) {
    return c_orm_decimal_from_str(cell->s, out_val);
  }
  return c_orm_decimal_zero(0, out_val);
}

/** @brief Driver virtual table for in-memory database. */
static const c_orm_driver_vtable_t memory_vtable = {c_orm_memory_connect,
                                                    c_orm_mem_mem_disconnect,
                                                    mem_prepare,
                                                    mem_bind_int32,
                                                    mem_bind_int64,
                                                    mem_bind_double,
                                                    mem_bind_string,
                                                    mem_bind_blob,
                                                    mem_bind_null,
                                                    mem_step,
                                                    mem_get_int32,
                                                    mem_get_int64,
                                                    mem_get_double,
                                                    mem_get_string,
                                                    mem_get_blob,
                                                    mem_is_null,
                                                    mem_finalize,
                                                    mem_reset,
                                                    mem_get_last_error,
                                                    mem_get_last_trace,
                                                    mem_get_last_insert_rowid,
                                                    mem_get_column_count,
                                                    mem_get_column_name,
                                                    mem_bind_decimal,
                                                    mem_get_decimal};

/**
 * @brief Retrieves the driver virtual table for the memory driver.
 * @param out_vtable Pointer to receive driver vtable pointer.
 * @return 0 on success, non-zero on error.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_memory_get_vtable(const c_orm_driver_vtable_t **out_vtable) {
  if (out_vtable) {
    *out_vtable = &memory_vtable;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_UNKNOWN;
}

/**
 * @brief Connects to an in-memory database instance.
 * @param url Connection string URL (e.g. `memory://`, `:memory:`, or NULL).
 * @param out_db Pointer to receive allocated database handle.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_memory_connect(const char *url,
                                                c_orm_db_t **out_db) {
  c_orm_memory_db_t *ctx = NULL;
  c_orm_db_t *db = NULL;
  c_orm_error_t rc;
  c_orm_error_t frc;

  LOG_DEBUG("c_orm_memory_connect: entry");

  if (!out_db) {
    LOG_DEBUG("c_orm_memory_connect: validation error");
    return C_ORM_ERROR_MEMORY;
  }
  *out_db = NULL;

  rc = c_orm_system_malloc(sizeof(c_orm_memory_db_t), (void **)&ctx);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_memory_connect: OOM");
    return rc;
  }
  memset(ctx, 0, sizeof(*ctx));
  if (url && url[0] != '\0') {
    rc = C_ORM_STRCPY(ctx->last_trace, sizeof(ctx->last_trace),
                      "[MemoryDriver] OK");
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  rc = c_orm_system_malloc(sizeof(c_orm_db_t), (void **)&db);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_memory_connect: OOM");
    goto cleanup;
  }
  memset(db, 0, sizeof(*db));

  ctx->owner_db = db;
  db->vtable = &memory_vtable;
  db->driver_data = ctx;
  db->driver_name = "memory";

  *out_db = db;
  LOG_DEBUG("c_orm_memory_connect: exit");
  return C_ORM_OK;

cleanup:
  frc = c_orm_system_free(ctx);
  return (frc != C_ORM_OK) ? frc : rc;
}
