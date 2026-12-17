/**
 * @file c_orm_query_fluent_internal.h
 * @brief Internal fluent AST node builders and arena query cloner helpers.
 */

#ifndef C_ORM_QUERY_FLUENT_INTERNAL_H
#define C_ORM_QUERY_FLUENT_INTERNAL_H

/* clang-format off */
#include "c_orm_ast.h"
#include "c_orm_db.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Escapes a literal value.
 *
 * @param arena Memory arena.
 * @param val Value to escape.
 * @param out_escaped Output pointer receiving escaped string.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_escape_literal(c_orm_arena_t *arena,
                                                     const char *val,
                                                     const char **out_escaped);

/**
 * @brief Creates a raw AST node.
 *
 * @param q Query structure.
 * @param sql Raw SQL string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_raw_impl(
    c_orm_ast_query_t *q, const char *sql, c_orm_ast_node_t **out_node);

/**
 * @brief Creates a column AST node.
 *
 * @param q Query structure.
 * @param name Column name.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_col_impl(
    c_orm_ast_query_t *q, const char *name, c_orm_ast_node_t **out_node);

/**
 * @brief Creates a literal AST node.
 *
 * @param q Query structure.
 * @param val Literal value.
 * @param is_string True if value is a string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t
c_orm_fluent_query_lit_impl(c_orm_ast_query_t *q, const char *val,
                            int is_string, c_orm_ast_node_t **out_node);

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
NO_DISCARD c_orm_error_t c_orm_fluent_query_op_impl(
    c_orm_ast_query_t *q, const char *op, c_orm_ast_node_t *left,
    c_orm_ast_node_t *right, c_orm_ast_node_t **out_node);

/**
 * @brief Helper for EQUALS operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_eq_impl(
    c_orm_ast_query_t *q, const char *col, const char *val, int is_string,
    c_orm_ast_node_t **out_node);

/**
 * @brief Helper for NOT EQUALS operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_neq_impl(
    c_orm_ast_query_t *q, const char *col, const char *val, int is_string,
    c_orm_ast_node_t **out_node);

/**
 * @brief Helper for GREATER THAN operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_gt_impl(
    c_orm_ast_query_t *q, const char *col, const char *val, int is_string,
    c_orm_ast_node_t **out_node);

/**
 * @brief Helper for LESS THAN operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value string.
 * @param is_string True if value is string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_lt_impl(
    c_orm_ast_query_t *q, const char *col, const char *val, int is_string,
    c_orm_ast_node_t **out_node);

/**
 * @brief Helper for LIKE operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val Value pattern.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t
c_orm_fluent_query_like_impl(c_orm_ast_query_t *q, const char *col,
                             const char *val, c_orm_ast_node_t **out_node);

/**
 * @brief Helper for IN operator.
 * @param q Query structure.
 * @param col Column name.
 * @param val_list Value list string.
 * @param out_node Output pointer receiving the AST node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t
c_orm_fluent_query_in_impl(c_orm_ast_query_t *q, const char *col,
                           const char *val_list, c_orm_ast_node_t **out_node);

/**
 * @brief Deep-clones a child `c_orm_ast_query_t` and its entire AST node list
 * into `arena` so subquery lifetimes are self-contained inside the cloned
 * parent query's arena.
 * @param arena Target arena allocator.
 * @param src Source child query pointer.
 * @param out_q Output pointer receiving arena-allocated cloned query.
 * @return C_ORM_OK on success, or error code on allocation failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_ast_clone_query_into_arena(
    c_orm_arena_t *arena, const c_orm_ast_query_t *src,
    c_orm_ast_query_t **out_q);

/**
 * @brief Clones a query.
 *
 * @param q Query to clone.
 * @param out_q Pointer to the output query.
 * @return 0 on success, non-zero on error.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_clone(c_orm_ast_query_t *q,
                                                  c_orm_ast_query_t **out_q);

/**
 * @brief Adds a SELECT clause.
 *
 * @param q Query structure.
 * @param columns Columns string.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_select_impl(c_orm_ast_query_t *q,
                                                        const char *columns);

/**
 * @brief Adds a FROM clause.
 *
 * @param q Query structure.
 * @param table Table name.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_from_impl(c_orm_ast_query_t *q,
                                                      const char *table);

/**
 * @brief Adds a WHERE clause.
 *
 * @param q Query structure.
 * @param condition Condition node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_where_impl(
    c_orm_ast_query_t *q, c_orm_ast_node_t *condition);

/**
 * @brief Adds an AND WHERE condition.
 *
 * @param q Query structure.
 * @param condition Condition node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_and_where_impl(
    c_orm_ast_query_t *q, c_orm_ast_node_t *condition);

/**
 * @brief Adds an OR WHERE condition.
 *
 * @param q Query structure.
 * @param condition Condition node.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_or_where_impl(
    c_orm_ast_query_t *q, c_orm_ast_node_t *condition);

/**
 * @brief Adds an ORDER BY clause.
 *
 * @param q Query structure.
 * @param column Column string.
 * @param is_desc Descending flag.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_order_by_impl(c_orm_ast_query_t *q,
                                                          const char *column,
                                                          int is_desc);

/**
 * @brief Adds a LIMIT clause.
 *
 * @param q Query structure.
 * @param n Limit number.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_limit_impl(c_orm_ast_query_t *q,
                                                       size_t n);

/**
 * @brief Adds an OFFSET clause.
 *
 * @param q Query structure.
 * @param n Offset number.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_fluent_query_offset_impl(c_orm_ast_query_t *q,
                                                        size_t n);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_QUERY_FLUENT_INTERNAL_H */
