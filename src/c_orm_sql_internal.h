/**
 * @file c_orm_sql_internal.h
 * @brief Internal SQL tokenizer cursor state and shared parser helpers.
 */

#ifndef C_ORM_SQL_INTERNAL_H
#define C_ORM_SQL_INTERNAL_H

/* clang-format off */
#include "c_orm_sql.h"
#include "c_orm_meta.h"
#include "query_projection.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief SqlParserState struct
 * @var list Pointer to token list being parsed.
 * @var cursor Current token index.
 * @var out_error Optional output error information.
 */
struct SqlParserState {
  /** @brief Pointer to token list being parsed. */
  const struct sql_token_list_t *list;
  /** @brief Current token index. */
  size_t cursor;
  /** @brief Optional output error information. */
  struct sql_parse_error_t *out_error;
};

/**
 * @brief Compares an ASCII slice of known length against an uppercase literal
 * case-insensitively.
 * @param str Input string slice.
 * @param upper_lit Uppercase literal string of length `len`.
 * @param len Number of characters to compare.
 * @return 1 if equal ignoring ASCII case, 0 otherwise.
 */
int c_orm_sql_cmp_strncaseeq(const char *str, const char *upper_lit,
                             size_t len);

/**
 * @brief Frees allocated members within a sql_constraint_t structure.
 * @param c Constraint structure to clean up.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_sql_constraint_free(struct sql_constraint_t *c);

/**
 * @brief Peeks at the current non-whitespace token without advancing.
 * @param state Parser state.
 * @param _out_val Pointer to receive token pointer.
 * @return 0 on success, non-zero on error.
 */
NO_DISCARD c_orm_error_t c_orm_sql_parser_peek(struct SqlParserState *state,
                                               struct sql_token_t **_out_val);

/**
 * @brief Consumes the current non-whitespace token and advances cursor.
 * @param state Parser state.
 * @return 0 on success, non-zero on error.
 */
NO_DISCARD c_orm_error_t c_orm_sql_parser_consume(struct SqlParserState *state);

/**
 * @brief Checks if current token matches keyword and consumes it if true.
 * @param state Parser state.
 * @param kw Keyword string to match against.
 * @param out_match Pointer to receive 1 if matched, 0 otherwise.
 * @return 0 on success, non-zero on error.
 */
NO_DISCARD c_orm_error_t c_orm_sql_parser_match_keyword(
    struct SqlParserState *state, const char *kw, int *out_match);

/**
 * @brief Checks if current token matches kind and consumes it if true.
 * @param state Parser state.
 * @param kind Token kind to match against.
 * @param out_tok Optional pointer to receive matched token.
 * @param out_match Pointer to receive 1 if matched, 0 otherwise.
 * @return 0 on success, non-zero on error.
 */
NO_DISCARD c_orm_error_t c_orm_sql_parser_match_kind(
    struct SqlParserState *state, enum SqlTokenKind kind,
    const struct sql_token_t **out_tok, int *out_match);

/**
 * @brief Records a parser error message and captures current token.
 * @param state Parser state.
 * @param msg Error message string.
 * @return Error code.
 */
NO_DISCARD c_orm_error_t
c_orm_sql_parser_set_error(struct SqlParserState *state, const char *msg);

/**
 * @brief Checks if current token matches a word (keyword or identifier,
 * case-insensitively) and consumes it if matched.
 * @param state Parser state.
 * @param word Target word string.
 * @param out_match Pointer to receive 1 if matched, 0 otherwise.
 * @return C_ORM_OK on success, or error code on failure.
 */
NO_DISCARD c_orm_error_t c_orm_sql_parser_match_word(
    struct SqlParserState *state, const char *word, int *out_match);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_SQL_INTERNAL_H */
