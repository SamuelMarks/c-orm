/**
 * @file c_orm_copybook_codegen_internal.h
 * @brief Internal flattened column descriptors and field collectors for COBOL
 * copybook codegen.
 */

#ifndef C_ORM_COPYBOOK_CODEGEN_INTERNAL_H
#define C_ORM_COPYBOOK_CODEGEN_INTERNAL_H

/* clang-format off */
#include "c_orm_copybook.h"
#include "c_orm_db.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Flattened column entry collected from a `c_orm_cobol_record_t` for ORM
 * metadata and SQL DDL emission.
 */
typedef struct cpy_flat_col {
  /** @brief Source AST field node. */
  const c_orm_cobol_field_t *field;
  /** @brief Effective C member path relative to `struct <Struct>` (e.g.
   * `"acct_bal"` or `"redef_u.acct_bal"`). */
  char c_member_path[128];
  /** @brief Effective C type string (e.g. `"c_orm_decimal_t"`, `"int32_t"`,
   * `"char"`). */
  const char *c_type_str;
  /** @brief Effective `c_orm_type_t` enum literal name. */
  const char *orm_type_name;
  /** @brief Non-zero when C field is a heap `char *` string pointer. */
  int is_heap_str;
  /** @brief Non-zero when C field is `c_orm_cobol_odo_array_t`. */
  int is_odo_array;
  /** @brief Inline fixed array capacity (`>0` for `char name[N+1]` or `unsigned
   * char name[N]`), else `0`. */
  size_t inline_fixed_len;
} cpy_flat_col_t;

/**
 * @brief Growable list of flattened columns for C/SQL codegen.
 */
typedef struct cpy_flat_vec {
  /** @brief Heap array of flattened columns. */
  cpy_flat_col_t *items;
  /** @brief Active item count. */
  size_t count;
  /** @brief Allocated item capacity. */
  size_t cap;
} cpy_flat_vec_t;

#define CPY_IS_DECIMAL_FIELD(f)                                                \
  (((f)->frac_digits > 0 || (f)->total_digits > 18 ||                          \
    (f)->usage == C_ORM_COBOL_USAGE_COMP_3)                                    \
       ? 1                                                                     \
       : 0)

#define CPY_IS_NATIONAL_FIELD(f)                                               \
  (((f)->pic_category == C_ORM_COBOL_PIC_NATIONAL ||                           \
    (f)->usage == C_ORM_COBOL_USAGE_DISPLAY_1)                                 \
       ? 1                                                                     \
       : 0)

/**
 * @brief Collects flattened primary ORM/SQL columns (excluding `FILLER`, level
 * `66`, and secondary `REDEFINES` overlays) while recording exact C struct
 * member paths (`<base>_u.<member>` when inside a `REDEFINES` union).
 * @param fields Array of sibling fields.
 * @param count Number of sibling fields.
 * @param prefix Current C member path prefix (empty `""` at root).
 * @param vec Output flattened column vector.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
NO_DISCARD c_orm_error_t
c_orm_cpy_collect_flat_cols(const c_orm_cobol_field_t *fields, size_t count,
                            const char *prefix, cpy_flat_vec_t *vec);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_COPYBOOK_CODEGEN_INTERNAL_H */
