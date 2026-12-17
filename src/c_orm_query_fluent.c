/**
 * @file c_orm_query_fluent.c
 * @brief Core fluent AST expression constructors, query cloner, and
 * SELECT/WHERE/ORDER/LIMIT builders.
 */

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_query_fluent_internal.h"
#include "c_orm_log.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Escapes a literal value.
 *
 * @param arena Memory arena.
 * @param val Value to escape.
 * @param out_escaped Output pointer receiving escaped string.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_escape_literal(c_orm_arena_t *arena, const char *val,
                                          const char **out_escaped) {
  size_t len;
  size_t count = 0;
  size_t i, j;
  char *escaped;

  LOG_DEBUG("c_orm_escape_literal: entry");
  if (!val) {
    LOG_DEBUG("c_orm_escape_literal: val is null");
    *out_escaped = NULL;
    return C_ORM_OK;
  }
  len = strlen(val);

  for (i = 0; i < len; i++) {
    if (val[i] == '\x27')
      count++;
  }

  if (count == 0) {
    LOG_DEBUG("c_orm_escape_literal: exit without escaping");
    return c_orm_arena_strdup(arena, val, out_escaped);
  }

  {
    c_orm_error_t rc =
        c_orm_arena_alloc(arena, len + count + 1, (void **)&escaped);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_escape_literal: OOM");
      *out_escaped = NULL;
      return rc;
    }
  }

  j = 0;
  for (i = 0; i < len; i++) {
    if (val[i] == '\x27') {
      escaped[j++] = '\x27';
      escaped[j++] = '\x27';
    } else {
      escaped[j++] = val[i];
    }
  }
  escaped[j] = '\0';

  LOG_DEBUG("c_orm_escape_literal: exit");
  *out_escaped = escaped;
  return C_ORM_OK;
}

/**
 * @brief Creates a raw AST node.
 *
 * @param q Query structure.
 * @param sql Raw SQL string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_raw_impl(c_orm_ast_query_t *q, const char *sql,
                                          c_orm_ast_node_t **out_node) {
  c_orm_ast_raw_t *node;
  const char *sql_copy = NULL;
  c_orm_error_t err;
  LOG_DEBUG("c_orm_query_raw_impl: entry");
  if (!q || q->error || !out_node) {
    LOG_DEBUG("c_orm_query_raw_impl: invalid state");
    if (out_node)
      *out_node = NULL;
    return C_ORM_ERROR_UNKNOWN;
  }
  err = c_orm_arena_strdup(q->arena, sql, &sql_copy);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_raw_impl: OOM for sql string");
    q->error = 1;
    *out_node = NULL;
    return err;
  }
  err = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_raw_t), (void **)&node);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_raw_impl: OOM");
    q->error = 1;
    *out_node = NULL;
    return err;
  }
  node->base.type = C_ORM_AST_NODE_RAW;
  node->base.next = NULL;
  node->sql = sql_copy;
  *out_node = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_raw_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Creates a column AST node.
 *
 * @param q Query structure.
 * @param name Column name.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_col_impl(c_orm_ast_query_t *q,
                                          const char *name,
                                          c_orm_ast_node_t **out_node) {
  c_orm_ast_column_t *node;
  const char *name_copy = NULL;
  c_orm_error_t err;
  LOG_DEBUG("c_orm_query_col_impl: entry");
  if (!q || q->error || !out_node) {
    LOG_DEBUG("c_orm_query_col_impl: invalid state");
    if (out_node)
      *out_node = NULL;
    return C_ORM_ERROR_UNKNOWN;
  }
  err = c_orm_arena_strdup(q->arena, name, &name_copy);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_col_impl: OOM for name string");
    q->error = 1;
    *out_node = NULL;
    return err;
  }
  err = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_column_t), (void **)&node);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_col_impl: OOM");
    q->error = 1;
    *out_node = NULL;
    return err;
  }
  node->base.type = C_ORM_AST_NODE_COLUMN;
  node->base.next = NULL;
  node->name = name_copy;
  *out_node = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_col_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Creates a literal AST node.
 *
 * @param q Query structure.
 * @param val Literal value.
 * @param is_string True if value is a string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_lit_impl(c_orm_ast_query_t *q, const char *val,
                                          int is_string,
                                          c_orm_ast_node_t **out_node) {
  c_orm_ast_literal_t *node;
  c_orm_error_t rc;
  LOG_DEBUG("c_orm_query_lit_impl: entry");
  if (!q || q->error || !out_node) {
    LOG_DEBUG("c_orm_query_lit_impl: invalid state");
    if (out_node)
      *out_node = NULL;
    return C_ORM_ERROR_UNKNOWN;
  }
  rc = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_literal_t), (void **)&node);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_lit_impl: OOM");
    q->error = 1;
    *out_node = NULL;
    return rc;
  }
  node->base.type = C_ORM_AST_NODE_LITERAL;
  node->base.next = NULL;
  node->is_string = is_string;
  node->is_decimal = 0;
  memset(&node->decimal_val, 0, sizeof(node->decimal_val));
  if (is_string) {
    rc = c_orm_fluent_escape_literal(q->arena, val, &node->value);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_query_lit_impl: escape failed");
      q->error = 1;
      *out_node = NULL;
      return rc;
    }
  } else {
    rc = c_orm_arena_strdup(q->arena, val, &node->value);
    if (rc != C_ORM_OK) {
      q->error = 1;
      *out_node = NULL;
      return rc;
    }
  }
  *out_node = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_lit_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Creates an operator AST node.
 *
 * @param q Query structure.
 * @param op Operator string.
 * @param left Left operand.
 * @param right Right operand.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_op_impl(c_orm_ast_query_t *q, const char *op,
                                         c_orm_ast_node_t *left,
                                         c_orm_ast_node_t *right,
                                         c_orm_ast_node_t **out_node) {
  c_orm_ast_operator_t *node;
  const char *op_copy = NULL;
  c_orm_error_t rc;
  LOG_DEBUG("c_orm_query_op_impl: entry");
  if (!q || q->error || !out_node) {
    LOG_DEBUG("c_orm_query_op_impl: invalid state");
    if (out_node)
      *out_node = NULL;
    return C_ORM_ERROR_UNKNOWN;
  }
  rc = c_orm_arena_strdup(q->arena, op, &op_copy);
  if (rc != C_ORM_OK) {
    q->error = 1;
    *out_node = NULL;
    return rc;
  }
  rc =
      c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_operator_t), (void **)&node);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_op_impl: OOM");
    q->error = 1;
    *out_node = NULL;
    return rc;
  }
  node->base.type = C_ORM_AST_NODE_OPERATOR;
  node->base.next = NULL;
  node->op = op_copy;
  node->left = left;
  node->right = right;
  *out_node = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_op_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Shared helper constructing `<col> <op_str> <lit_or_raw>` AST nodes.
 * @param q Query structure.
 * @param op_str SQL binary operator string.
 * @param col Column name.
 * @param val Right-hand value string.
 * @param is_string String flag (or -1 for raw expression list).
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t c_orm_query_bin_cmp_impl(c_orm_ast_query_t *q,
                                              const char *op_str,
                                              const char *col, const char *val,
                                              int is_string,
                                              c_orm_ast_node_t **out_node) {
  c_orm_ast_node_t *l = NULL;
  c_orm_ast_node_t *r = NULL;
  c_orm_error_t rc;
  if (!out_node) {
    if (q)
      q->error = 1;
    return C_ORM_ERROR_UNKNOWN;
  }
  *out_node = NULL;
  rc = c_orm_fluent_query_col_impl(q, col, &l);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = (is_string == -1) ? c_orm_fluent_query_raw_impl(q, val, &r)
                         : c_orm_fluent_query_lit_impl(q, val, is_string, &r);
  if (rc != C_ORM_OK) {
    return rc;
  }
  return c_orm_fluent_query_op_impl(q, op_str, l, r, out_node);
}

/**
 * @brief Helper for EQUALS operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_eq_impl(c_orm_ast_query_t *q, const char *col,
                                         const char *val, int is_string,
                                         c_orm_ast_node_t **out_node) {
  return c_orm_query_bin_cmp_impl(q, "=", col, val, is_string, out_node);
}

/**
 * @brief Helper for NOT EQUALS operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_neq_impl(c_orm_ast_query_t *q, const char *col,
                                          const char *val, int is_string,
                                          c_orm_ast_node_t **out_node) {
  return c_orm_query_bin_cmp_impl(q, "!=", col, val, is_string, out_node);
}

/**
 * @brief Helper for GREATER THAN operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_gt_impl(c_orm_ast_query_t *q, const char *col,
                                         const char *val, int is_string,
                                         c_orm_ast_node_t **out_node) {
  return c_orm_query_bin_cmp_impl(q, ">", col, val, is_string, out_node);
}

/**
 * @brief Helper for LESS THAN operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_lt_impl(c_orm_ast_query_t *q, const char *col,
                                         const char *val, int is_string,
                                         c_orm_ast_node_t **out_node) {
  return c_orm_query_bin_cmp_impl(q, "<", col, val, is_string, out_node);
}

/**
 * @brief Helper for LIKE operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value pattern.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_like_impl(c_orm_ast_query_t *q,
                                           const char *col, const char *val,
                                           c_orm_ast_node_t **out_node) {
  return c_orm_query_bin_cmp_impl(q, "LIKE", col, val, 1, out_node);
}

/**
 * @brief Helper for IN operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val_list Value list string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_in_impl(c_orm_ast_query_t *q, const char *col,
                                         const char *val_list,
                                         c_orm_ast_node_t **out_node) {
  return c_orm_query_bin_cmp_impl(q, "IN", col, val_list, -1, out_node);
}

static c_orm_error_t c_orm_ast_clone_node(c_orm_arena_t *arena,
                                          c_orm_ast_node_t *node,
                                          c_orm_ast_node_t **out_node);

/**
 * @brief Deep-clones a child `c_orm_ast_query_t` and its entire AST node list
 * into `arena` so subquery lifetimes are self-contained inside the cloned
 * parent query's arena.
 * @param arena Target arena allocator.
 * @param src Source child query pointer.
 * @param out_q Output pointer receiving arena-allocated cloned query.
 * @return C_ORM_OK on success, or error code on allocation failure.
 */
c_orm_error_t
c_orm_fluent_ast_clone_query_into_arena(c_orm_arena_t *arena,
                                        const c_orm_ast_query_t *src,
                                        c_orm_ast_query_t **out_q) {
  c_orm_ast_query_t *dst = NULL;
  c_orm_ast_node_t *curr;
  c_orm_ast_node_t *tail = NULL;
  c_orm_error_t rc;

  rc = c_orm_arena_alloc(arena, sizeof(c_orm_ast_query_t), (void **)&dst);
  if (rc != C_ORM_OK) {
    *out_q = NULL;
    return rc;
  }

  memcpy(dst, src, sizeof(c_orm_ast_query_t));
  dst->arena = arena;
  dst->ast_head = NULL;

  curr = src->ast_head;
  while (curr) {
    c_orm_ast_node_t *cloned_child = NULL;
    rc = c_orm_ast_clone_node(arena, curr, &cloned_child);
    if (rc != C_ORM_OK) {
      *out_q = NULL;
      return rc;
    }
    if (!tail) {
      dst->ast_head = cloned_child;
      tail = cloned_child;
    } else {
      tail->next = cloned_child;
      tail = cloned_child;
    }
    curr = curr->next;
  }

  *out_q = dst;
  return C_ORM_OK;
}

/**
 * @brief Clones an AST node.
 *
 * @param arena Arena for allocation.
 * @param node Node to clone.
 * @param out_node Output pointer receiving cloned node.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t c_orm_ast_clone_node(c_orm_arena_t *arena,
                                          c_orm_ast_node_t *node,
                                          c_orm_ast_node_t **out_node) {
  c_orm_ast_node_t *new_node = NULL;
  size_t size = 0;
  c_orm_error_t rc;
  LOG_DEBUG("c_orm_ast_clone_node: entry");
  if (!node) {
    LOG_DEBUG("c_orm_ast_clone_node: node is null");
    *out_node = NULL;
    return C_ORM_OK;
  }

  switch (node->type) {
  case C_ORM_AST_NODE_SELECT:
    size = sizeof(c_orm_ast_select_t);
    break;
  case C_ORM_AST_NODE_FROM:
    size = sizeof(c_orm_ast_from_t);
    break;
  case C_ORM_AST_NODE_WHERE:
    size = sizeof(c_orm_ast_where_t);
    break;
  case C_ORM_AST_NODE_JOIN:
    size = sizeof(c_orm_ast_join_t);
    break;
  case C_ORM_AST_NODE_GROUP_BY:
    size = sizeof(c_orm_ast_group_by_t);
    break;
  case C_ORM_AST_NODE_HAVING:
    size = sizeof(c_orm_ast_having_t);
    break;
  case C_ORM_AST_NODE_ORDER_BY:
    size = sizeof(c_orm_ast_order_by_t);
    break;
  case C_ORM_AST_NODE_LIMIT:
    size = sizeof(c_orm_ast_limit_t);
    break;
  case C_ORM_AST_NODE_OFFSET:
    size = sizeof(c_orm_ast_offset_t);
    break;
  case C_ORM_AST_NODE_LITERAL:
    size = sizeof(c_orm_ast_literal_t);
    break;
  case C_ORM_AST_NODE_OPERATOR:
    size = sizeof(c_orm_ast_operator_t);
    break;
  case C_ORM_AST_NODE_RAW:
    size = sizeof(c_orm_ast_raw_t);
    break;
  case C_ORM_AST_NODE_COLUMN:
    size = sizeof(c_orm_ast_column_t);
    break;
  case C_ORM_AST_NODE_GROUP:
    size = sizeof(c_orm_ast_group_t);
    break;
  case C_ORM_AST_NODE_SUBQUERY:
    size = sizeof(c_orm_ast_subquery_t);
    break;
  case C_ORM_AST_NODE_UNION:
    size = sizeof(c_orm_ast_union_t);
    break;
  case C_ORM_AST_NODE_WITH:
    size = sizeof(c_orm_ast_with_t);
    break;
  case C_ORM_AST_NODE_FUNCTION:
    size = sizeof(c_orm_ast_function_t);
    break;
  case C_ORM_AST_NODE_CAST:
    size = sizeof(c_orm_ast_cast_t);
    break;
  case C_ORM_AST_NODE_BETWEEN:
    size = sizeof(c_orm_ast_between_t);
    break;
  case C_ORM_AST_NODE_EXISTS:
    size = sizeof(c_orm_ast_exists_t);
    break;
  case C_ORM_AST_NODE_WINDOW:
    size = sizeof(c_orm_ast_window_t);
    break;
  case C_ORM_AST_NODE_INSERT:
    size = sizeof(c_orm_ast_insert_t);
    break;
  case C_ORM_AST_NODE_UPDATE:
    size = sizeof(c_orm_ast_update_t);
    break;
  case C_ORM_AST_NODE_DELETE:
    size = sizeof(c_orm_ast_delete_t);
    break;
  case C_ORM_AST_NODE_ASSIGN:
    size = sizeof(c_orm_ast_assign_t);
    break;
  case C_ORM_AST_NODE_RETURNING:
    size = sizeof(c_orm_ast_returning_t);
    break;
  case C_ORM_AST_NODE_LOCK:
    size = sizeof(c_orm_ast_lock_t);
    break;
  }

  rc = c_orm_arena_alloc(arena, size, (void **)&new_node);
  if (rc != C_ORM_OK) {
    *out_node = NULL;
    return rc;
  }

  memcpy(new_node, node, size);
  new_node->next = NULL;

  if (node->type == C_ORM_AST_NODE_SELECT) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_select_t *)node)->columns,
                            &((c_orm_ast_select_t *)new_node)->columns);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_FROM) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_from_t *)node)->table,
                            &((c_orm_ast_from_t *)new_node)->table);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_from_t *)node)->alias,
                            &((c_orm_ast_from_t *)new_node)->alias);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_COLUMN) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_column_t *)node)->name,
                            &((c_orm_ast_column_t *)new_node)->name);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_RAW) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_raw_t *)node)->sql,
                            &((c_orm_ast_raw_t *)new_node)->sql);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_LITERAL) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_literal_t *)node)->value,
                            &((c_orm_ast_literal_t *)new_node)->value);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_GROUP_BY) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_group_by_t *)node)->columns,
                            &((c_orm_ast_group_by_t *)new_node)->columns);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_ORDER_BY) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_order_by_t *)node)->column,
                            &((c_orm_ast_order_by_t *)new_node)->column);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_WHERE) {
    rc = c_orm_ast_clone_node(arena, ((c_orm_ast_where_t *)node)->condition,
                              &((c_orm_ast_where_t *)new_node)->condition);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_JOIN) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_join_t *)node)->table,
                            &((c_orm_ast_join_t *)new_node)->table);
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_join_t *)node)->type_str,
                              &((c_orm_ast_join_t *)new_node)->type_str);
    }
    if (rc == C_ORM_OK) {
      rc = c_orm_ast_clone_node(arena, ((c_orm_ast_join_t *)node)->on_condition,
                                &((c_orm_ast_join_t *)new_node)->on_condition);
    }
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_HAVING) {
    rc = c_orm_ast_clone_node(arena, ((c_orm_ast_having_t *)node)->condition,
                              &((c_orm_ast_having_t *)new_node)->condition);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_OPERATOR) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_operator_t *)node)->op,
                            &((c_orm_ast_operator_t *)new_node)->op);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
    rc = c_orm_ast_clone_node(arena, ((c_orm_ast_operator_t *)node)->left,
                              &((c_orm_ast_operator_t *)new_node)->left);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
    rc = c_orm_ast_clone_node(arena, ((c_orm_ast_operator_t *)node)->right,
                              &((c_orm_ast_operator_t *)new_node)->right);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_GROUP) {
    rc = c_orm_ast_clone_node(arena, ((c_orm_ast_group_t *)node)->expr,
                              &((c_orm_ast_group_t *)new_node)->expr);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_ASSIGN) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_assign_t *)node)->column,
                            &((c_orm_ast_assign_t *)new_node)->column);
    if (rc == C_ORM_OK) {
      rc = c_orm_ast_clone_node(arena, ((c_orm_ast_assign_t *)node)->value_expr,
                                &((c_orm_ast_assign_t *)new_node)->value_expr);
    }
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_BETWEEN) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_between_t *)node)->col,
                            &((c_orm_ast_between_t *)new_node)->col);
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_between_t *)node)->low,
                              &((c_orm_ast_between_t *)new_node)->low);
    }
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_between_t *)node)->high,
                              &((c_orm_ast_between_t *)new_node)->high);
    }
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_INSERT) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_insert_t *)node)->table,
                            &((c_orm_ast_insert_t *)new_node)->table);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_UPDATE) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_update_t *)node)->table,
                            &((c_orm_ast_update_t *)new_node)->table);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_DELETE) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_delete_t *)node)->table,
                            &((c_orm_ast_delete_t *)new_node)->table);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_RETURNING) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_returning_t *)node)->columns,
                            &((c_orm_ast_returning_t *)new_node)->columns);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_FUNCTION) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_function_t *)node)->name,
                            &((c_orm_ast_function_t *)new_node)->name);
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_function_t *)node)->args,
                              &((c_orm_ast_function_t *)new_node)->args);
    }
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_function_t *)node)->alias,
                              &((c_orm_ast_function_t *)new_node)->alias);
    }
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_CAST) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_cast_t *)node)->col,
                            &((c_orm_ast_cast_t *)new_node)->col);
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_cast_t *)node)->type,
                              &((c_orm_ast_cast_t *)new_node)->type);
    }
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_WINDOW) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_window_t *)node)->func_name,
                            &((c_orm_ast_window_t *)new_node)->func_name);
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_window_t *)node)->partition_by,
                              &((c_orm_ast_window_t *)new_node)->partition_by);
    }
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_window_t *)node)->order_by,
                              &((c_orm_ast_window_t *)new_node)->order_by);
    }
    if (rc == C_ORM_OK) {
      rc = c_orm_arena_strdup(arena, ((c_orm_ast_window_t *)node)->alias,
                              &((c_orm_ast_window_t *)new_node)->alias);
    }
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_SUBQUERY) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_subquery_t *)node)->alias,
                            &((c_orm_ast_subquery_t *)new_node)->alias);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
    if (((c_orm_ast_subquery_t *)node)->query) {
      rc = c_orm_fluent_ast_clone_query_into_arena(
          arena, ((c_orm_ast_subquery_t *)node)->query,
          &((c_orm_ast_subquery_t *)new_node)->query);
      if (rc != C_ORM_OK) {
        *out_node = NULL;
        return rc;
      }
    }
  } else if (node->type == C_ORM_AST_NODE_UNION &&
             ((c_orm_ast_union_t *)node)->query) {
    rc = c_orm_fluent_ast_clone_query_into_arena(
        arena, ((c_orm_ast_union_t *)node)->query,
        &((c_orm_ast_union_t *)new_node)->query);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  } else if (node->type == C_ORM_AST_NODE_WITH) {
    rc = c_orm_arena_strdup(arena, ((c_orm_ast_with_t *)node)->alias,
                            &((c_orm_ast_with_t *)new_node)->alias);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
    if (((c_orm_ast_with_t *)node)->query) {
      rc = c_orm_fluent_ast_clone_query_into_arena(
          arena, ((c_orm_ast_with_t *)node)->query,
          &((c_orm_ast_with_t *)new_node)->query);
      if (rc != C_ORM_OK) {
        *out_node = NULL;
        return rc;
      }
    }
  } else if (node->type == C_ORM_AST_NODE_EXISTS &&
             ((c_orm_ast_exists_t *)node)->query) {
    rc = c_orm_fluent_ast_clone_query_into_arena(
        arena, ((c_orm_ast_exists_t *)node)->query,
        &((c_orm_ast_exists_t *)new_node)->query);
    if (rc != C_ORM_OK) {
      *out_node = NULL;
      return rc;
    }
  }

  LOG_DEBUG("c_orm_ast_clone_node: exit");
  *out_node = new_node;
  return C_ORM_OK;
}

/**
 * @brief Clones a query.
 *
 * @param q Query to clone.
 * @param out_q Pointer to the output query.
 * @return 0 on success, non-zero on error.
 */
c_orm_error_t c_orm_fluent_query_clone(c_orm_ast_query_t *q,
                                       c_orm_ast_query_t **out_q) {
  c_orm_error_t rc;
  c_orm_ast_node_t *curr;
  c_orm_ast_node_t *tail = NULL;
  c_orm_ast_node_t *cloned;

  LOG_DEBUG("c_orm_query_clone: entry");
  if (!q || !out_q) {
    LOG_DEBUG("c_orm_query_clone: null argument");
    rc = C_ORM_ERROR_UNKNOWN;
    return rc;
  }

  rc = c_orm_query_new(out_q);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_clone: c_orm_query_new failed");
    return rc;
  }
  (*out_q)->error = q->error;

  curr = q->ast_head;
  while (curr) {
    rc = c_orm_ast_clone_node((*out_q)->arena, curr, &cloned);
    if (rc != C_ORM_OK) {
      c_orm_query_free(*out_q);
      *out_q = NULL;
      LOG_DEBUG("c_orm_query_clone: clone node failed");
      return rc;
    }
    if (!tail) {
      (*out_q)->ast_head = cloned;
      tail = cloned;
    } else {
      tail->next = cloned;
      tail = cloned;
    }
    curr = curr->next;
  }
  LOG_DEBUG("c_orm_query_clone: exit");
  return C_ORM_OK;
}

/**
 * @brief Adds a SELECT clause.
 *
 * @param q Query structure.
 * @param columns Columns string.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_select_impl(c_orm_ast_query_t *q,
                                             const char *columns) {
  c_orm_ast_select_t *node;
  const char *cols_copy = NULL;
  c_orm_error_t err;
  LOG_DEBUG("c_orm_query_select_impl: entry");
  if (!q || q->error) {
    LOG_DEBUG("c_orm_query_select_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  err = c_orm_arena_strdup(q->arena, columns, &cols_copy);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_select_impl: OOM for columns string");
    q->error = 1;
    return err;
  }
  err = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_select_t), (void **)&node);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_select_impl: OOM");
    q->error = 1;
    return err;
  }
  node->base.type = C_ORM_AST_NODE_SELECT;
  node->base.next = q->ast_head;
  node->columns = cols_copy;
  node->is_distinct = 0;
  q->ast_head = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_select_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Adds a FROM clause.
 *
 * @param q Query structure.
 * @param table Table name.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_from_impl(c_orm_ast_query_t *q,
                                           const char *table) {
  c_orm_ast_from_t *node;
  const char *tbl_copy = NULL;
  c_orm_error_t err;
  LOG_DEBUG("c_orm_query_from_impl: entry");
  if (!q || q->error) {
    LOG_DEBUG("c_orm_query_from_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  err = c_orm_arena_strdup(q->arena, table, &tbl_copy);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_from_impl: OOM for table string");
    q->error = 1;
    return err;
  }
  err = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_from_t), (void **)&node);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_from_impl: OOM");
    q->error = 1;
    return err;
  }
  node->base.type = C_ORM_AST_NODE_FROM;
  node->base.next = q->ast_head;
  node->table = tbl_copy;
  node->alias = NULL;
  q->ast_head = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_from_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Adds a WHERE clause.
 *
 * @param q Query structure.
 * @param condition Condition node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_where_impl(c_orm_ast_query_t *q,
                                            c_orm_ast_node_t *condition) {
  c_orm_ast_where_t *node;
  c_orm_error_t rc;
  LOG_DEBUG("c_orm_query_where_impl: entry");
  if (!q || q->error) {
    LOG_DEBUG("c_orm_query_where_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  rc = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_where_t), (void **)&node);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_where_impl: OOM");
    q->error = 1;
    return rc;
  }
  node->base.type = C_ORM_AST_NODE_WHERE;
  node->base.next = q->ast_head;
  node->condition = condition;
  q->ast_head = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_where_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Adds an AND WHERE condition.
 *
 * @param q Query structure.
 * @param condition Condition node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_and_where_impl(c_orm_ast_query_t *q,
                                                c_orm_ast_node_t *condition) {
  c_orm_ast_node_t *curr;
  c_orm_error_t ret;
  c_orm_ast_where_t *w;
  LOG_DEBUG("c_orm_query_and_where_impl: entry");
  if (!q || q->error || !condition) {
    LOG_DEBUG("c_orm_query_and_where_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  curr = q->ast_head;
  while (curr) {
    if (curr->type == C_ORM_AST_NODE_WHERE) {
      w = (c_orm_ast_where_t *)curr;
      if (w->condition) {
        ret = c_orm_fluent_query_op_impl(q, "AND", w->condition, condition,
                                         &w->condition);
        if (ret != C_ORM_OK) {
          return ret;
        }
      } else {
        w->condition = condition;
      }
      LOG_DEBUG("c_orm_query_and_where_impl: exit updated");
      return C_ORM_OK;
    }
    curr = curr->next;
  }
  ret = q->where(q, condition);
  if (ret != C_ORM_OK) {
    return ret;
  }
  LOG_DEBUG("c_orm_query_and_where_impl: exit created");
  return C_ORM_OK;
}

/**
 * @brief Adds an OR WHERE condition.
 *
 * @param q Query structure.
 * @param condition Condition node.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_or_where_impl(c_orm_ast_query_t *q,
                                               c_orm_ast_node_t *condition) {
  c_orm_ast_node_t *curr;
  c_orm_error_t ret;
  c_orm_ast_where_t *w;
  LOG_DEBUG("c_orm_query_or_where_impl: entry");
  if (!q || q->error || !condition) {
    LOG_DEBUG("c_orm_query_or_where_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  curr = q->ast_head;
  while (curr) {
    if (curr->type == C_ORM_AST_NODE_WHERE) {
      w = (c_orm_ast_where_t *)curr;
      if (w->condition) {
        ret = c_orm_fluent_query_op_impl(q, "OR", w->condition, condition,
                                         &w->condition);
        if (ret != C_ORM_OK) {
          return ret;
        }
      } else {
        w->condition = condition;
      }
      LOG_DEBUG("c_orm_query_or_where_impl: exit updated");
      return C_ORM_OK;
    }
    curr = curr->next;
  }
  ret = q->where(q, condition);
  if (ret != C_ORM_OK) {
    return ret;
  }
  LOG_DEBUG("c_orm_query_or_where_impl: exit created");
  return C_ORM_OK;
}

/**
 * @brief Adds an ORDER BY clause.
 *
 * @param q Query structure.
 * @param column Column string.
 * @param is_desc Descending flag.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_order_by_impl(c_orm_ast_query_t *q,
                                               const char *column,
                                               int is_desc) {
  c_orm_ast_order_by_t *node;
  const char *col_copy = NULL;
  c_orm_error_t err;
  LOG_DEBUG("c_orm_query_order_by_impl: entry");
  if (!q || q->error) {
    LOG_DEBUG("c_orm_query_order_by_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  err = c_orm_arena_strdup(q->arena, column, &col_copy);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_order_by_impl: OOM for column string");
    q->error = 1;
    return err;
  }
  err =
      c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_order_by_t), (void **)&node);
  if (err != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_order_by_impl: OOM");
    q->error = 1;
    return err;
  }
  node->base.type = C_ORM_AST_NODE_ORDER_BY;
  node->base.next = q->ast_head;
  node->column = col_copy;
  node->is_desc = is_desc;
  q->ast_head = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_order_by_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Adds a LIMIT clause.
 *
 * @param q Query structure.
 * @param n Limit number.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_limit_impl(c_orm_ast_query_t *q, size_t n) {
  c_orm_ast_limit_t *node;
  c_orm_error_t rc;
  LOG_DEBUG("c_orm_query_limit_impl: entry");
  if (!q || q->error) {
    LOG_DEBUG("c_orm_query_limit_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  rc = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_limit_t), (void **)&node);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_limit_impl: OOM");
    q->error = 1;
    return rc;
  }
  node->base.type = C_ORM_AST_NODE_LIMIT;
  node->base.next = q->ast_head;
  node->limit = n;
  q->ast_head = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_limit_impl: exit");
  return C_ORM_OK;
}

/**
 * @brief Adds an OFFSET clause.
 *
 * @param q Query structure.
 * @param n Offset number.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_fluent_query_offset_impl(c_orm_ast_query_t *q, size_t n) {
  c_orm_ast_offset_t *node;
  c_orm_error_t rc;
  LOG_DEBUG("c_orm_query_offset_impl: entry");
  if (!q || q->error) {
    LOG_DEBUG("c_orm_query_offset_impl: invalid state");
    return C_ORM_ERROR_UNKNOWN;
  }
  rc = c_orm_arena_alloc(q->arena, sizeof(c_orm_ast_offset_t), (void **)&node);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_query_offset_impl: OOM");
    q->error = 1;
    return rc;
  }
  node->base.type = C_ORM_AST_NODE_OFFSET;
  node->base.next = q->ast_head;
  node->offset = n;
  q->ast_head = (c_orm_ast_node_t *)node;
  LOG_DEBUG("c_orm_query_offset_impl: exit");
  return C_ORM_OK;
}
