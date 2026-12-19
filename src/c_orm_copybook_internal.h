/**
 * @file c_orm_copybook_internal.h
 * @brief Internal COBOL Copybook lexical token types, normalizers, and PIC
 * analyzer helpers.
 */

#ifndef C_ORM_COPYBOOK_INTERNAL_H
#define C_ORM_COPYBOOK_INTERNAL_H

/* clang-format off */
#include "c_orm_copybook.h"
#include "c_orm_db.h"
#include "c_orm_sql.h"
#include "c_orm_string_builder.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Lexical token classifications for COBOL Copybook parsing.
 */
typedef enum cpy_tok_kind {
  /** @brief Identifier, level number, or COBOL keyword. */
  CPY_TOK_WORD = 0,
  /** @brief Raw `PIC` / `PICTURE` descriptor string. */
  CPY_TOK_PIC_STR = 1,
  /** @brief Quoted character or `X'...'` hex literal. */
  CPY_TOK_STRING = 2,
  /** @brief Statement-terminating separator period (`.`). */
  CPY_TOK_DOT = 3
} cpy_tok_kind_t;

/**
 * @brief Single COBOL Copybook lexical token.
 */
typedef struct cpy_token {
  /** @brief Lexical token category. */
  cpy_tok_kind_t kind;
  /** @brief Null-terminated token text (unquoted for strings, uppercase for
   * words). */
  char *text;
  /** @brief Non-zero when a `CPY_TOK_STRING` originated from `X'...'` hex. */
  int is_hex_lit;
} cpy_token_t;

/**
 * @brief Growable array of COBOL Copybook lexical tokens.
 */
typedef struct cpy_tok_vec {
  /** @brief Heap array of tokens. */
  cpy_token_t *items;
  /** @brief Active token count. */
  size_t count;
  /** @brief Allocated token capacity. */
  size_t cap;
} cpy_tok_vec_t;

/**
 * @brief Temporary entry on the hierarchical group nesting stack.
 */
typedef struct cpy_group_frame {
  /** @brief COBOL level number (`1..49`). */
  int level;
  /** @brief Index into parent's children array (`(size_t)-1` for `01` root). */
  size_t field_idx;
  /** @brief Parent frame index (`(size_t)-1` for `01` root). */
  size_t parent_frame;
} cpy_group_frame_t;

/**
 * @brief Converts an ASCII lowercase letter to uppercase.
 * @param c Input byte.
 * @return Uppercase ASCII byte, or `c` unchanged.
 */
unsigned char c_orm_cpy_calc_to_upper(unsigned char c);

/**
 * @brief Case-insensitive word-boundary prefix match at `pos` within `src`.
 * @param src Source buffer.
 * @param src_len Total length of `src`.
 * @param pos Starting offset in `src`.
 * @param kw Uppercase ASCII keyword to match.
 * @return 1 if matched at word boundary, else 0.
 */
int c_orm_cpy_calc_match_kw_at(const char *src, size_t src_len, size_t pos,
                               const char *kw);

/**
 * @brief Appends a bounded byte slice to a `c_orm_string_builder_t`.
 * @param sb Target string builder.
 * @param data Pointer to characters to append.
 * @param len Number of bytes to append.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t c_orm_cpy_sb_append_n(c_orm_string_builder_t *sb,
                                               const char *data, size_t len);

/**
 * @brief Normalizes fixed/free COBOL lines (handling cols 1-6, col 7 `*`/`/`/
 * `D`/`-` continuation, cols 73+, `*>` comments, `>>SOURCE FORMAT` directives,
 * inline `REPLACING ==from== BY ==to==`, and caller `replacements`) into a
 * clean character stream.
 * @param cpy_source Raw copybook source string.
 * @param format Requested format (`AUTO`, `FIXED`, or `FREE`).
 * @param replacements Optional caller-supplied `REPLACING` pairs.
 * @param num_replacements Count of caller-supplied `REPLACING` pairs.
 * @param out_clean Output heap-allocated normalized source string.
 * @return C_ORM_OK on success, C_ORM_ERROR_COPYBOOK_SYNTAX on invalid indicator
 * or directive, or C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t
c_orm_cpy_normalize_source(const char *cpy_source, c_orm_cobol_format_t format,
                           const c_orm_cobol_replace_pair_t *replacements,
                           size_t num_replacements, char **out_clean);

/**
 * @brief Extracts any embedded `EXEC SQL DECLARE [<schema>.]<table> TABLE (...)
 * END-EXEC` block into a parsed `sql_table_t` and strips `EXEC SQL ...
 * END-EXEC[.]` blocks from the COBOL stream.
 * @param src Normalized copybook source string.
 * @param out_cobol_only Output heap-allocated COBOL-only source string.
 * @param out_schema Optional output heap-allocated SQL schema name (or NULL).
 * @param out_sql_tbl Output pointer receiving parsed `sql_table_t` (caller
 * frees via `sql_table_free` + `c_orm_system_free`), or NULL if none.
 * @return C_ORM_OK on success, C_ORM_ERROR_COPYBOOK_SYNTAX on unclosed EXEC
 * SQL, or C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t
c_orm_cpy_extract_exec_sql(const char *src, char **out_cobol_only,
                           char **out_schema, struct sql_table_t **out_sql_tbl);

/**
 * @brief Frees all tokens inside a `cpy_tok_vec_t`.
 * @param vec Token vector to release.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_cpy_tok_vec_free(cpy_tok_vec_t *vec);

/**
 * @brief Tokenizes normalized COBOL Copybook text, handling `PIC` / `PICTURE`
 * character-strings, quoted/hex literals, signed decimal numbers, and separator
 * periods.
 * @param src Normalized COBOL text without `EXEC SQL`.
 * @param out_vec Output populated token vector.
 * @return C_ORM_OK on success, C_ORM_ERROR_COPYBOOK_SYNTAX on malformed
 * literal, or C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t c_orm_cpy_lex_source(const char *src,
                                              cpy_tok_vec_t *out_vec);

/**
 * @brief Analyzes an uppercase COBOL `PIC` character-string and populates
 * numeric precision/scale, display length, sign flag, and `pic_category` on
 * `field`.
 * @param pic Uppercase `PIC` descriptor string.
 * @param field Target field node to populate.
 * @return C_ORM_OK on success, or C_ORM_ERROR_COPYBOOK_SYNTAX on invalid `PIC`.
 */
NO_DISCARD c_orm_error_t c_orm_cpy_analyze_pic(const char *pic,
                                               c_orm_cobol_field_t *field);

/**
 * @brief Determines whether an elementary COBOL field maps to a fixed-point
 * decimal (`c_orm_decimal_t`).
 * @param f COBOL field descriptor.
 * @return 1 if decimal representation is required, else 0.
 */
int c_orm_cpy_calc_is_decimal(const c_orm_cobol_field_t *f);

/**
 * @brief Determines whether an elementary COBOL field maps to national/DBCS
 * graphic storage (`PIC G`/`N` or `USAGE DISPLAY-1`).
 * @param f COBOL field descriptor.
 * @return 1 if national/graphic representation, else 0.
 */
int c_orm_cpy_calc_is_national(const c_orm_cobol_field_t *f);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_COPYBOOK_INTERNAL_H */
