/**
 * @file c_orm_copybook_wire_internal.h
 * @brief Internal neutral value carrier and shared COBOL wire marshaling
 * helpers.
 */

#ifndef C_ORM_COPYBOOK_WIRE_INTERNAL_H
#define C_ORM_COPYBOOK_WIRE_INTERNAL_H

/* clang-format off */
#include "c_orm_copybook.h"
#include "c_orm_db.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/**
 * @brief Internal neutral value carrier used while marshaling fields between
 * C89 structs / `cdd_c_abstract_struct_t` and COBOL wire buffers.
 */
typedef enum cpy_val_tag {
  /** @brief Unspecified / SQL NULL / use COBOL default. */
  CPY_VAL_EMPTY = 0,
  /** @brief Signed 64-bit integer. */
  CPY_VAL_INT64 = 1,
  /** @brief Double-precision floating point. */
  CPY_VAL_DOUBLE = 2,
  /** @brief Exact base-10 fixed-point decimal. */
  CPY_VAL_DECIMAL = 3,
  /** @brief UTF-8 string view. */
  CPY_VAL_STRING = 4,
  /** @brief Raw byte slice view. */
  CPY_VAL_BYTES = 5
} cpy_val_tag_t;

/**
 * @brief Neutral value payload for wire encoding.
 */
typedef struct cpy_wire_val {
  /** @brief Active tag discriminator. */
  cpy_val_tag_t tag;
  /** @brief Integer payload. */
  c_orm_int64_t i64;
  /** @brief Floating-point payload. */
  double dbl;
  /** @brief Fixed-point decimal payload. */
  c_orm_decimal_t dec;
  /** @brief Null-terminated UTF-8 string pointer. */
  const char *str;
  /** @brief Raw binary pointer. */
  const unsigned char *bytes;
  /** @brief Byte length for `CPY_VAL_BYTES`. */
  size_t bytes_len;
} cpy_wire_val_t;

#define WIRE_TO_UPPER(c)                                                       \
  (((c) >= 'a' && (c) <= 'z') ? (unsigned char)((c) - ('a' - 'A')) : (c))

#define WIRE_IS_DECIMAL_ELEM(f)                                                \
  (((f)->frac_digits > 0 || (f)->total_digits > 18 ||                          \
    (f)->usage == C_ORM_COBOL_USAGE_COMP_3)                                    \
       ? 1                                                                     \
       : 0)

/**
 * @brief Case-insensitive identifier match treating `-` and `_` identically.
 * @param a First identifier (may be NULL).
 * @param b Second identifier (non-NULL).
 * @return 1 if matched, else 0.
 */
int c_orm_wire_calc_ident_eq(const char *a, const char *b);

/**
 * @brief Locates a matching `c_orm_column_meta_t` in `meta` for COBOL field
 * `f`.
 * @param meta Table metadata.
 * @param f COBOL field node.
 * @param out_col Output matched column descriptor, or NULL if unmapped.
 * @return C_ORM_OK if matched, else C_ORM_ERROR_NOT_FOUND.
 */
NO_DISCARD c_orm_error_t c_orm_wire_find_col_meta(
    const c_orm_table_meta_t *meta, const c_orm_cobol_field_t *f,
    const c_orm_column_meta_t **out_col);

/**
 * @brief Checks whether `f` or any child inside `f` is actively mapped by the
 * caller's `meta` or `abs_struct`.
 * @param f Subtree root field.
 * @param meta Optional C struct metadata.
 * @param abs_struct Optional abstract struct.
 * @return 1 if any field in subtree is mapped, else 0.
 */
int c_orm_wire_calc_subtree_is_mapped(
    const c_orm_cobol_field_t *f, const c_orm_table_meta_t *meta,
    const cdd_c_abstract_struct_t *abs_struct);

/**
 * @brief Reads a neutral `cpy_wire_val_t` from a C89 struct slot described by
 * `col`.
 * @param c_struct Source C struct pointer.
 * @param col Column metadata descriptor.
 * @param out_val Output populated neutral value.
 * @return C_ORM_OK on completion.
 */
NO_DISCARD c_orm_error_t
c_orm_wire_read_struct_col(const void *c_struct, const c_orm_column_meta_t *col,
                           cpy_wire_val_t *out_val);

/**
 * @brief Coerces a `cpy_wire_val_t` (or field `VALUE` default) into a
 * `c_orm_decimal_t`.
 * @param f COBOL field descriptor.
 * @param val Neutral input value.
 * @param out_dec Output decimal value.
 * @return C_ORM_OK on success, or decimal error code.
 */
NO_DISCARD c_orm_error_t c_orm_wire_val_to_decimal(const c_orm_cobol_field_t *f,
                                                   const cpy_wire_val_t *val,
                                                   c_orm_decimal_t *out_dec);

/**
 * @brief Determines whether host byte order differs from requested wire
 * endianness `big_endian_comp`.
 * @param big_endian_comp Non-zero when wire format is big-endian.
 * @return 1 when bytes must be reversed, else 0.
 */
int c_orm_wire_calc_need_byte_swap(int big_endian_comp);

/**
 * @brief Resolves the active count of an `OCCURS` field from `c_struct` or
 * `abs_struct` when `odo_field_name` is set.
 * @param rec Enclosing record.
 * @param f Field with `has_occurs != 0`.
 * @param meta Optional C struct metadata.
 * @param c_struct Optional C struct pointer.
 * @param abs_struct Optional abstract struct pointer.
 * @param out_count Output validated occurrence count
 * (`min_occurs..max_occurs`).
 * @return C_ORM_OK on success, or error code if ODO target missing, invalid, or
 * out of range.
 */
NO_DISCARD c_orm_error_t c_orm_wire_resolve_occurs_count(
    const c_orm_cobol_record_t *rec, const c_orm_cobol_field_t *f,
    const c_orm_table_meta_t *meta, const void *c_struct,
    const cdd_c_abstract_struct_t *abs_struct, size_t *out_count);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_COPYBOOK_WIRE_INTERNAL_H */
