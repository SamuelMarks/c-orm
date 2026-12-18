/**
 * @file c_orm_copybook_wire.c
 * @brief Binary mainframe wire record packer (COMP-3, COMP, COMP-5, Zoned,
 * EBCDIC, UTF-16, ODO).
 */

/* clang-format off */
#include "c_orm_copybook_wire_internal.h"
#include "c_orm_log.h"
#include "c_orm_safe_crt.h"
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Case-insensitive identifier match treating `-` and `_` identically.
 * @param a First identifier (may be NULL).
 * @param b Second identifier (non-NULL).
 * @return 1 if matched, else 0.
 */
int c_orm_wire_calc_ident_eq(const char *a, const char *b) {
  size_t i = 0;
  if (!a) {
    return 0;
  }
  while (a[i] != '\0' && b[i] != '\0') {
    unsigned char ca = WIRE_TO_UPPER((unsigned char)a[i]);
    unsigned char cb = WIRE_TO_UPPER((unsigned char)b[i]);
    if (ca == '-') {
      ca = '_';
    }
    if (cb == '-') {
      cb = '_';
    }
    if (ca != cb) {
      return 0;
    }
    i++;
  }
  return (a[i] == '\0' && b[i] == '\0') ? 1 : 0;
}

/**
 * @brief Locates a matching `c_orm_column_meta_t` in `meta` for COBOL field
 * `f`.
 * @param meta Table metadata.
 * @param f COBOL field node.
 * @param out_col Output matched column descriptor, or NULL if unmapped.
 * @return C_ORM_OK if matched, else C_ORM_ERROR_NOT_FOUND.
 */
c_orm_error_t c_orm_wire_find_col_meta(const c_orm_table_meta_t *meta,
                                       const c_orm_cobol_field_t *f,
                                       const c_orm_column_meta_t **out_col) {
  size_t i;
  *out_col = NULL;
  if (!meta->columns) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  for (i = 0; i < meta->num_columns; ++i) {
    if (c_orm_wire_calc_ident_eq(meta->columns[i].name, f->c_name) ||
        c_orm_wire_calc_ident_eq(meta->columns[i].name, f->cobol_name)) {
      *out_col = &meta->columns[i];
      return C_ORM_OK;
    }
  }
  return C_ORM_ERROR_NOT_FOUND;
}

/**
 * @brief Locates a matching `cdd_c_variant_t` in `abs_struct` for COBOL field
 * `f`.
 * @param abs_struct Abstract struct dictionary.
 * @param f COBOL field node.
 * @param out_var Output matched variant pointer, or NULL if absent.
 * @return C_ORM_OK if matched, else C_ORM_ERROR_NOT_FOUND.
 */
static c_orm_error_t
wire_find_abs_val(const cdd_c_abstract_struct_t *abs_struct,
                  const c_orm_cobol_field_t *f,
                  const cdd_c_variant_t **out_var) {
  size_t i;
  *out_var = NULL;
  if (!abs_struct->kvs) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  for (i = 0; i < abs_struct->count; ++i) {
    if (c_orm_wire_calc_ident_eq(abs_struct->kvs[i].key, f->c_name) ||
        c_orm_wire_calc_ident_eq(abs_struct->kvs[i].key, f->cobol_name)) {
      *out_var = &abs_struct->kvs[i].value;
      return C_ORM_OK;
    }
  }
  return C_ORM_ERROR_NOT_FOUND;
}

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
    const cdd_c_abstract_struct_t *abs_struct) {
  const c_orm_column_meta_t *col = NULL;
  const cdd_c_variant_t *var = NULL;
  size_t i;
  if (meta && c_orm_wire_find_col_meta(meta, f, &col) == C_ORM_OK) {
    return 1;
  }
  if (abs_struct && wire_find_abs_val(abs_struct, f, &var) == C_ORM_OK) {
    return 1;
  }
  for (i = 0; i < f->num_children; ++i) {
    if (c_orm_wire_calc_subtree_is_mapped(&f->children[i], meta, abs_struct)) {
      return 1;
    }
  }
  return 0;
}

/**
 * @brief Reads a neutral `cpy_wire_val_t` from a C89 struct slot described by
 * `col`.
 * @param c_struct Source C struct pointer.
 * @param col Column metadata descriptor.
 * @param out_val Output populated neutral value.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t c_orm_wire_read_struct_col(const void *c_struct,
                                         const c_orm_column_meta_t *col,
                                         cpy_wire_val_t *out_val) {
  const unsigned char *ptr = (const unsigned char *)c_struct + col->offset;
  memset(out_val, 0, sizeof(*out_val));

  switch (col->type) {
  case C_ORM_TYPE_INT32:
    if (col->is_nullable) {
      const int32_t *p = NULL;
      memcpy(&p, ptr, sizeof(p));
      if (!p) {
        return C_ORM_OK;
      }
      out_val->i64 = (c_orm_int64_t)(*p);
    } else {
      int32_t v32 = 0;
      memcpy(&v32, ptr, sizeof(v32));
      out_val->i64 = (c_orm_int64_t)v32;
    }
    out_val->tag = CPY_VAL_INT64;
    return C_ORM_OK;

  case C_ORM_TYPE_INT64:
    if (col->is_nullable) {
      const c_orm_int64_t *p = NULL;
      memcpy(&p, ptr, sizeof(p));
      if (!p) {
        return C_ORM_OK;
      }
      out_val->i64 = *p;
    } else {
      c_orm_int64_t v64 = 0;
      memcpy(&v64, ptr, sizeof(v64));
      out_val->i64 = v64;
    }
    out_val->tag = CPY_VAL_INT64;
    return C_ORM_OK;

  case C_ORM_TYPE_BOOL:
    if (col->is_nullable) {
      const unsigned char *p = NULL;
      memcpy(&p, ptr, sizeof(p));
      if (!p) {
        return C_ORM_OK;
      }
      out_val->i64 = (*p != 0) ? 1 : 0;
    } else {
      out_val->i64 = (*ptr != 0) ? 1 : 0;
    }
    out_val->tag = CPY_VAL_INT64;
    return C_ORM_OK;

  case C_ORM_TYPE_FLOAT:
    if (col->is_nullable) {
      const float *p = NULL;
      memcpy(&p, ptr, sizeof(p));
      if (!p) {
        return C_ORM_OK;
      }
      out_val->dbl = (double)(*p);
    } else {
      float fv = 0.0f;
      memcpy(&fv, ptr, sizeof(fv));
      out_val->dbl = (double)fv;
    }
    out_val->tag = CPY_VAL_DOUBLE;
    return C_ORM_OK;

  case C_ORM_TYPE_DOUBLE:
    if (col->is_nullable) {
      const double *p = NULL;
      memcpy(&p, ptr, sizeof(p));
      if (!p) {
        return C_ORM_OK;
      }
      out_val->dbl = *p;
    } else {
      double dv = 0.0;
      memcpy(&dv, ptr, sizeof(dv));
      out_val->dbl = dv;
    }
    out_val->tag = CPY_VAL_DOUBLE;
    return C_ORM_OK;

  case C_ORM_TYPE_DECIMAL:
  case C_ORM_TYPE_DECFLOAT:
    if (col->is_nullable) {
      const c_orm_decimal_t *p = NULL;
      memcpy(&p, ptr, sizeof(p));
      if (!p) {
        return C_ORM_OK;
      }
      out_val->dec = *p;
    } else {
      memcpy(&out_val->dec, ptr, sizeof(out_val->dec));
    }
    out_val->tag = CPY_VAL_DECIMAL;
    return C_ORM_OK;

  case C_ORM_TYPE_CHAR_FIXED:
    if (col->fixed_length > 0) {
      out_val->str = (const char *)ptr;
      out_val->tag = CPY_VAL_STRING;
      return C_ORM_OK;
    }
    /* Fallthrough for pointer CHAR_FIXED */
    memcpy(&out_val->str, ptr, sizeof(out_val->str));
    if (out_val->str) {
      out_val->tag = CPY_VAL_STRING;
    }
    return C_ORM_OK;

  case C_ORM_TYPE_STRING:
  case C_ORM_TYPE_DATE:
  case C_ORM_TYPE_TIME:
  case C_ORM_TYPE_TIMESTAMP:
  case C_ORM_TYPE_GRAPHIC:
  case C_ORM_TYPE_VARGRAPHIC:
    memcpy(&out_val->str, ptr, sizeof(out_val->str));
    if (out_val->str) {
      out_val->tag = CPY_VAL_STRING;
    }
    return C_ORM_OK;

  case C_ORM_TYPE_BINARY_FIXED:
    if (col->fixed_length > 0) {
      out_val->bytes = ptr;
      out_val->bytes_len = col->fixed_length;
      out_val->tag = CPY_VAL_BYTES;
      return C_ORM_OK;
    }
    {
      c_orm_blob_t b;
      memcpy(&b, ptr, sizeof(b));
      if (b.data) {
        out_val->bytes = (const unsigned char *)b.data;
        out_val->bytes_len = b.size;
        out_val->tag = CPY_VAL_BYTES;
      }
    }
    return C_ORM_OK;

  case C_ORM_TYPE_BLOB:
  case C_ORM_TYPE_VARBINARY: {
    c_orm_blob_t b;
    memcpy(&b, ptr, sizeof(b));
    if (b.data) {
      out_val->bytes = (const unsigned char *)b.data;
      out_val->bytes_len = b.size;
      out_val->tag = CPY_VAL_BYTES;
    }
    return C_ORM_OK;
  }

  default:
    return C_ORM_OK;
  }
}

/**
 * @brief Converts a `cdd_c_variant_t` into a neutral `cpy_wire_val_t`.
 * @param var Source variant.
 * @param out_val Output neutral value.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t wire_read_variant(const cdd_c_variant_t *var,
                                       cpy_wire_val_t *out_val) {
  memset(out_val, 0, sizeof(*out_val));
  switch (var->type) {
  case CDD_C_VARIANT_TYPE_INT:
    out_val->tag = CPY_VAL_INT64;
    out_val->i64 = var->value.i_val;
    break;
  case CDD_C_VARIANT_TYPE_FLOAT:
    out_val->tag = CPY_VAL_DOUBLE;
    out_val->dbl = var->value.f_val;
    break;
  case CDD_C_VARIANT_TYPE_DECIMAL:
    out_val->tag = CPY_VAL_DECIMAL;
    out_val->dec = var->value.d_val;
    break;
  case CDD_C_VARIANT_TYPE_STRING:
    if (var->value.s_val) {
      out_val->tag = CPY_VAL_STRING;
      out_val->str = var->value.s_val;
    }
    break;
  case CDD_C_VARIANT_TYPE_BLOB:
    if (var->value.b_val.data) {
      out_val->tag = CPY_VAL_BYTES;
      out_val->bytes = var->value.b_val.data;
      out_val->bytes_len = var->value.b_val.size;
    }
    break;
  default:
    break;
  }
  return C_ORM_OK;
}

/**
 * @brief Coerces a `cpy_wire_val_t` (or field `VALUE` default) into a
 * `c_orm_decimal_t`.
 * @param f COBOL field descriptor.
 * @param val Neutral input value.
 * @param out_dec Output decimal value.
 * @return C_ORM_OK on success, or decimal error code.
 */
c_orm_error_t c_orm_wire_val_to_decimal(const c_orm_cobol_field_t *f,
                                        const cpy_wire_val_t *val,
                                        c_orm_decimal_t *out_dec) {
  char buf[64];
  c_orm_error_t rc;
  if (val->tag == CPY_VAL_DECIMAL) {
    *out_dec = val->dec;
    return C_ORM_OK;
  }
  if (val->tag == CPY_VAL_INT64) {
    return c_orm_decimal_from_int64(val->i64, out_dec);
  }
  if (val->tag == CPY_VAL_DOUBLE) {
    rc = C_ORM_SPRINTF(buf, sizeof(buf), "%.12g", val->dbl);
    if (rc != C_ORM_OK) {
      return rc;
    }
    return c_orm_decimal_from_str(buf, out_dec);
  }
  if (val->tag == CPY_VAL_STRING) {
    return c_orm_decimal_from_str(val->str, out_dec);
  }
  if (f->value_kind == C_ORM_COBOL_VALUE_NUMERIC) {
    return c_orm_decimal_from_str(f->default_value, out_dec);
  }
  return c_orm_decimal_zero(f->frac_digits, out_dec);
}

/**
 * @brief Coerces a `cpy_wire_val_t` into an unscaled `c_orm_int64_t` (scaling
 * fractional digits by 10^frac_digits when `f->frac_digits > 0`).
 * @param f COBOL field descriptor.
 * @param val Neutral input value.
 * @param out_i64 Output unscaled 64-bit integer.
 * @return C_ORM_OK on success, or decimal overflow/syntax error.
 */
static c_orm_error_t wire_val_to_unscaled_int64(const c_orm_cobol_field_t *f,
                                                const cpy_wire_val_t *val,
                                                c_orm_int64_t *out_i64) {
  c_orm_decimal_t dec;
  c_orm_decimal_t scaled;
  c_orm_error_t rc;

  if (f->frac_digits == 0 && val->tag == CPY_VAL_INT64) {
    *out_i64 = val->i64;
    return C_ORM_OK;
  }
  rc = c_orm_wire_val_to_decimal(f, val, &dec);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_decimal_rescale(&dec, f->total_digits, f->frac_digits,
                             C_ORM_ROUND_TRUNCATE, &scaled);
  if (rc != C_ORM_OK) {
    return rc;
  }
  /* Shift decimal point right by frac_digits (total_digits <= 18) */
  scaled.scale = 0;
  return c_orm_decimal_to_int64(&scaled, C_ORM_ROUND_TRUNCATE, out_i64);
}

/**
 * @brief Determines whether host byte order differs from requested wire
 * endianness `big_endian_comp`.
 * @param big_endian_comp Non-zero when wire format is big-endian.
 * @return 1 when bytes must be reversed, else 0.
 */
int c_orm_wire_calc_need_byte_swap(int big_endian_comp) {
  unsigned short probe = 0x0102U;
  const unsigned char *p = (const unsigned char *)&probe;
  return ((big_endian_comp != 0) != (p[0] == 0x01U)) ? 1 : 0;
}

/**
 * @brief Encodes a single elementary COBOL item at `dst`
 * (`f->element_byte_size` bytes).
 * @param f Elementary COBOL field descriptor.
 * @param val Neutral input value.
 * @param cp Target wire codepage.
 * @param big_endian_comp Non-zero for big-endian `COMP` / `GRAPHIC` / floats.
 * @param dst Destination wire slice of `f->element_byte_size` bytes.
 * @return C_ORM_OK on success, or specific error code.
 */
static c_orm_error_t wire_encode_elementary(const c_orm_cobol_field_t *f,
                                            const cpy_wire_val_t *val,
                                            c_orm_codepage_t cp,
                                            int big_endian_comp,
                                            unsigned char *dst) {
  c_orm_error_t rc;
  int use_ebcdic = (cp >= C_ORM_CP_IBM037) ? 1 : 0;

  if (f->is_filler) {
    if (f->value_kind == C_ORM_COBOL_VALUE_LOW_VALUES) {
      memset(dst, 0x00, f->element_byte_size);
      return C_ORM_OK;
    }
    if (f->value_kind == C_ORM_COBOL_VALUE_HIGH_VALUES) {
      memset(dst, 0xFF, f->element_byte_size);
      return C_ORM_OK;
    }
    if (f->value_kind == C_ORM_COBOL_VALUE_STRING) {
      return c_orm_cobol_format_alpha(f->default_value, f->element_byte_size,
                                      cp, 1, f->is_justified_right, dst,
                                      f->element_byte_size);
    }
    if (f->value_kind != C_ORM_COBOL_VALUE_ZEROS &&
        f->pic_category != C_ORM_COBOL_PIC_NUMERIC) {
      memset(dst, use_ebcdic ? 0x40 : 0x20, f->element_byte_size);
      return C_ORM_OK;
    }
  }

  switch (f->usage) {
  case C_ORM_COBOL_USAGE_COMP_3: {
    c_orm_decimal_t dec;
    rc = c_orm_wire_val_to_decimal(f, val, &dec);
    if (rc != C_ORM_OK) {
      return rc;
    }
    return c_orm_decimal_to_comp3(&dec, f->int_digits, f->frac_digits,
                                  f->is_signed, dst, f->element_byte_size,
                                  NULL);
  }

  case C_ORM_COBOL_USAGE_COMP:
  case C_ORM_COBOL_USAGE_COMP_5: {
    c_orm_int64_t iv = 0;
    int is_be = (f->usage == C_ORM_COBOL_USAGE_COMP) ? big_endian_comp : 0;
    rc = wire_val_to_unscaled_int64(f, val, &iv);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (!f->is_signed && iv < 0) {
      return C_ORM_ERROR_DECIMAL_OVERFLOW;
    }
    return c_orm_int64_to_cobol_comp(iv, f->element_byte_size, is_be, dst,
                                     f->element_byte_size);
  }

  case C_ORM_COBOL_USAGE_COMP_1: {
    float fv = 0.0f;
    unsigned char raw4[4];
    if (val->tag == CPY_VAL_DOUBLE) {
      fv = (float)val->dbl;
    } else if (val->tag == CPY_VAL_INT64) {
      fv = (float)val->i64;
    } else if (val->tag == CPY_VAL_DECIMAL) {
      char sbuf[64];
      rc = c_orm_decimal_to_str(&val->dec, sbuf, sizeof(sbuf), NULL);
      if (rc != C_ORM_OK) {
        return rc;
      }
      fv = (float)atof(sbuf);
    }
    memcpy(raw4, &fv, 4);
    if (c_orm_wire_calc_need_byte_swap(big_endian_comp)) {
      dst[0] = raw4[3];
      dst[1] = raw4[2];
      dst[2] = raw4[1];
      dst[3] = raw4[0];
      return C_ORM_OK;
    }
    memcpy(dst, raw4, 4);
    return C_ORM_OK;
  }

  case C_ORM_COBOL_USAGE_COMP_2: {
    double dv = 0.0;
    unsigned char raw8[8];
    size_t k;
    if (val->tag == CPY_VAL_DOUBLE) {
      dv = val->dbl;
    } else if (val->tag == CPY_VAL_INT64) {
      dv = (double)val->i64;
    } else if (val->tag == CPY_VAL_DECIMAL) {
      char sbuf[64];
      rc = c_orm_decimal_to_str(&val->dec, sbuf, sizeof(sbuf), NULL);
      if (rc != C_ORM_OK) {
        return rc;
      }
      dv = atof(sbuf);
    }
    memcpy(raw8, &dv, 8);
    if (c_orm_wire_calc_need_byte_swap(big_endian_comp)) {
      for (k = 0; k < 8; ++k) {
        dst[k] = raw8[7 - k];
      }
      return C_ORM_OK;
    }
    memcpy(dst, raw8, 8);
    return C_ORM_OK;
  }

  case C_ORM_COBOL_USAGE_DISPLAY_1: {
    const char *s =
        (val->tag == CPY_VAL_STRING)
            ? val->str
            : ((f->value_kind == C_ORM_COBOL_VALUE_STRING) ? f->default_value
                                                           : "");
    size_t cap_units = f->display_length;
    unsigned short *u16 = NULL;
    size_t written_units = 0;
    size_t k;

    rc = c_orm_system_malloc((cap_units + 1) * sizeof(unsigned short),
                             (void **)&u16);
    if (rc != C_ORM_OK) {
      return rc;
    }
    rc = c_orm_utf8_to_utf16(s, strlen(s), big_endian_comp, u16, cap_units + 1,
                             &written_units);
    if (rc != C_ORM_OK) {
      c_orm_system_free(u16);
      return (rc == C_ORM_ERROR_OVERFLOW) ? C_ORM_ERROR_TRUNCATION : rc;
    }
    if (written_units > 0) {
      memcpy(dst, u16, written_units * 2);
    }
    c_orm_system_free(u16);
    for (k = written_units; k < cap_units; ++k) {
      dst[k * 2] = big_endian_comp ? 0x00U : 0x20U;
      dst[k * 2 + 1] = big_endian_comp ? 0x20U : 0x00U;
    }
    return C_ORM_OK;
  }

  default:
    if (f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
      c_orm_decimal_t dec;
      int is_z = 0;
      rc = c_orm_wire_val_to_decimal(f, val, &dec);
      if (rc != C_ORM_OK) {
        return rc;
      }
      if (f->is_blank_when_zero) {
        rc = c_orm_decimal_is_zero(&dec, &is_z);
        if (rc != C_ORM_OK) {
          return rc;
        }
        if (is_z) {
          memset(dst, use_ebcdic ? 0x40 : 0x20, f->element_byte_size);
          return C_ORM_OK;
        }
      }
      return c_orm_decimal_to_zoned(
          &dec, f->int_digits, f->frac_digits, f->is_signed, f->sign_leading,
          f->sign_separate, use_ebcdic, dst, f->element_byte_size, NULL);
    }
    if (f->sql_for_bit_data || val->tag == CPY_VAL_BYTES) {
      memset(dst, 0, f->element_byte_size);
      if (val->tag == CPY_VAL_BYTES) {
        if (val->bytes_len > f->element_byte_size) {
          return C_ORM_ERROR_TRUNCATION;
        }
        memcpy(dst, val->bytes, val->bytes_len);
      } else if (val->tag == CPY_VAL_STRING) {
        size_t sl = strlen(val->str);
        if (sl > f->element_byte_size) {
          return C_ORM_ERROR_TRUNCATION;
        }
        memcpy(dst, val->str, sl);
      }
      return C_ORM_OK;
    }
    {
      char num_str[64];
      const char *s = "";
      if (val->tag == CPY_VAL_STRING) {
        s = val->str;
      } else if (val->tag == CPY_VAL_DECIMAL) {
        rc = c_orm_decimal_to_str(&val->dec, num_str, sizeof(num_str), NULL);
        if (rc != C_ORM_OK) {
          return rc;
        }
        s = num_str;
      } else if (val->tag == CPY_VAL_INT64) {
        rc = C_ORM_SPRINTF(num_str, sizeof(num_str), C_ORM_INT64_FORMAT,
                           val->i64);
        if (rc != C_ORM_OK) {
          return rc;
        }
        s = num_str;
      } else if (f->value_kind == C_ORM_COBOL_VALUE_STRING) {
        s = f->default_value;
      }
      return c_orm_cobol_format_alpha(s, f->element_byte_size, cp, 0,
                                      f->is_justified_right, dst,
                                      f->element_byte_size);
    }
  }
}

/**
 * @brief Encodes an IBM Db2 `DCLGEN` `49`-level `VARCHAR` or `VARGRAPHIC` group
 * (`LEN PIC S9(4) COMP` + `TEXT PIC X/G(n)`).
 * @param f Group COBOL field with `is_dclgen_varchar != 0`.
 * @param val Neutral input value.
 * @param cp Target wire codepage.
 * @param big_endian_comp Non-zero for big-endian `COMP` / `GRAPHIC`.
 * @param dst Destination slice at `f->byte_offset`.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t wire_encode_dclgen_varchar(const c_orm_cobol_field_t *f,
                                                const cpy_wire_val_t *val,
                                                c_orm_codepage_t cp,
                                                int big_endian_comp,
                                                unsigned char *dst) {
  const char *s = (val->tag == CPY_VAL_STRING) ? val->str : "";
  const c_orm_cobol_field_t *len_f = &f->children[0];
  const c_orm_cobol_field_t *txt_f = &f->children[1];
  int len_be = (len_f->usage == C_ORM_COBOL_USAGE_COMP) ? big_endian_comp : 0;
  unsigned char *txt_dst = dst + (txt_f->byte_offset - f->byte_offset);
  c_orm_error_t rc;

  if (f->is_dclgen_vargraphic) {
    unsigned short *u16 = NULL;
    size_t units = 0;
    size_t k;

    rc = c_orm_system_malloc((f->dclgen_max_chars + 1) * sizeof(unsigned short),
                             (void **)&u16);
    if (rc != C_ORM_OK) {
      return rc;
    }
    rc = c_orm_utf8_to_utf16(s, strlen(s), big_endian_comp, u16,
                             f->dclgen_max_chars + 1, &units);
    if (rc != C_ORM_OK) {
      c_orm_system_free(u16);
      return (rc == C_ORM_ERROR_OVERFLOW) ? C_ORM_ERROR_TRUNCATION : rc;
    }
    if (units > 0) {
      memcpy(txt_dst, u16, units * 2);
    }
    c_orm_system_free(u16);
    for (k = units; k < f->dclgen_max_chars; ++k) {
      txt_dst[k * 2] = big_endian_comp ? 0x00U : 0x20U;
      txt_dst[k * 2 + 1] = big_endian_comp ? 0x20U : 0x00U;
    }
    return c_orm_int64_to_cobol_comp((c_orm_int64_t)units,
                                     len_f->element_byte_size, len_be, dst,
                                     len_f->element_byte_size);
  }

  {
    size_t written = 0;
    unsigned char sp = (cp >= C_ORM_CP_IBM037) ? 0x40U : 0x20U;
    memset(txt_dst, sp, txt_f->element_byte_size);
    rc = c_orm_utf8_to_ebcdic(cp, s, strlen(s), txt_dst,
                              txt_f->element_byte_size, &written);
    if (rc != C_ORM_OK) {
      return (rc == C_ORM_ERROR_OVERFLOW) ? C_ORM_ERROR_TRUNCATION : rc;
    }
    return c_orm_int64_to_cobol_comp((c_orm_int64_t)written,
                                     len_f->element_byte_size, len_be, dst,
                                     len_f->element_byte_size);
  }
}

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
c_orm_error_t c_orm_wire_resolve_occurs_count(
    const c_orm_cobol_record_t *rec, const c_orm_cobol_field_t *f,
    const c_orm_table_meta_t *meta, const void *c_struct,
    const cdd_c_abstract_struct_t *abs_struct, size_t *out_count) {
  const c_orm_cobol_field_t *odo_f = NULL;
  cpy_wire_val_t v;
  c_orm_int64_t cnt = 0;
  c_orm_error_t rc;

  if (!f->has_occurs) {
    *out_count = 1;
    return C_ORM_OK;
  }
  if (!f->odo_field_name) {
    *out_count = f->max_occurs;
    return C_ORM_OK;
  }
  rc = c_orm_copybook_find_field(rec, f->odo_field_name, &odo_f);
  if (rc != C_ORM_OK) {
    return rc;
  }
  memset(&v, 0, sizeof(v));
  {
    c_orm_error_t rrc = C_ORM_OK;
    if (c_struct) {
      const c_orm_column_meta_t *col = NULL;
      if (c_orm_wire_find_col_meta(meta, odo_f, &col) == C_ORM_OK) {
        rrc = c_orm_wire_read_struct_col(c_struct, col, &v);
      }
    } else {
      const cdd_c_variant_t *var = NULL;
      if (wire_find_abs_val(abs_struct, odo_f, &var) == C_ORM_OK) {
        rrc = wire_read_variant(var, &v);
      }
    }
    rc = wire_val_to_unscaled_int64(odo_f, &v, &cnt);
    rc = (c_orm_error_t)((rrc != C_ORM_OK) * (int)rrc +
                         (rrc == C_ORM_OK) * (int)rc);
  }
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (cnt < (c_orm_int64_t)f->min_occurs ||
      cnt > (c_orm_int64_t)f->max_occurs) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_count = (size_t)cnt;
  return C_ORM_OK;
}

/**
 * @brief Computes effective wire record byte length accounting for any
 * variable-length `OCCURS DEPENDING ON` array.
 * @param rec Parsed Copybook record.
 * @param meta Optional C struct metadata.
 * @param c_struct Optional C struct pointer.
 * @param abs_struct Optional abstract struct pointer.
 * @param out_len Output effective wire byte length.
 * @return C_ORM_OK on success, or C_ORM_ERROR_VALIDATION if ODO out of bounds.
 */
static c_orm_error_t wire_compute_active_record_len(
    const c_orm_cobol_record_t *rec, const c_orm_table_meta_t *meta,
    const void *c_struct, const cdd_c_abstract_struct_t *abs_struct,
    size_t *out_len) {
  size_t total = rec->total_byte_size;
  size_t i;
  c_orm_error_t rc;
  for (i = 0; i < rec->num_fields; ++i) {
    const c_orm_cobol_field_t *f = &rec->fields[i];
    if (f->has_occurs && f->odo_field_name && !f->redefines_target) {
      size_t active_n = 0;
      rc = c_orm_wire_resolve_occurs_count(rec, f, meta, c_struct, abs_struct,
                                           &active_n);
      if (rc != C_ORM_OK) {
        return rc;
      }
      total -= (f->max_occurs - active_n) * f->element_byte_size;
    }
  }
  *out_len = total;
  return C_ORM_OK;
}

/**
 * @brief Recursively packs sibling COBOL fields into `out_buf`.
 * @param rec Top-level record AST.
 * @param fields Array of sibling fields.
 * @param count Number of sibling fields.
 * @param base_shift Byte offset shift applied when inside an `OCCURS` group.
 * @param meta Optional C struct metadata.
 * @param c_struct Optional C struct source.
 * @param abs_struct Optional abstract struct source.
 * @param cp Target wire codepage.
 * @param big_endian_comp Non-zero for big-endian `COMP` / `GRAPHIC`.
 * @param out_buf Destination wire buffer.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t wire_pack_fields_rec(
    const c_orm_cobol_record_t *rec, const c_orm_cobol_field_t *fields,
    size_t count, size_t base_shift, const c_orm_table_meta_t *meta,
    const void *c_struct, const cdd_c_abstract_struct_t *abs_struct,
    c_orm_codepage_t cp, int big_endian_comp, unsigned char *out_buf) {
  size_t i;
  c_orm_error_t rc;

  for (i = 0; i < count; ++i) {
    const c_orm_cobol_field_t *f = &fields[i];
    size_t occ_count = 1;
    size_t occ_i;

    if (f->level == 66) {
      continue;
    }
    if (f->redefines_target) {
      int base_mapped = c_orm_wire_calc_subtree_is_mapped(f->redefines_target,
                                                          meta, abs_struct);
      int redef_mapped = c_orm_wire_calc_subtree_is_mapped(f, meta, abs_struct);
      if (!redef_mapped || base_mapped) {
        continue;
      }
    }

    rc = c_orm_wire_resolve_occurs_count(rec, f, meta, c_struct, abs_struct,
                                         &occ_count);
    if (rc != C_ORM_OK) {
      return rc;
    }

    for (occ_i = 0; occ_i < occ_count; ++occ_i) {
      size_t elem_off =
          f->byte_offset + base_shift + (occ_i * f->element_byte_size);
      cpy_wire_val_t val;
      memset(&val, 0, sizeof(val));

      if (f->is_dclgen_varchar) {
        if (c_struct) {
          const c_orm_column_meta_t *col = NULL;
          if (c_orm_wire_find_col_meta(meta, f, &col) == C_ORM_OK) {
            rc = c_orm_wire_read_struct_col(c_struct, col, &val);
          }
        } else {
          const cdd_c_variant_t *var = NULL;
          if (wire_find_abs_val(abs_struct, f, &var) == C_ORM_OK) {
            rc = wire_read_variant(var, &val);
          }
        }
        rc = wire_encode_dclgen_varchar(f, &val, cp, big_endian_comp,
                                        out_buf + elem_off);
        if (rc != C_ORM_OK) {
          return rc;
        }
        continue;
      }

      if (f->num_children > 0) {
        rc = wire_pack_fields_rec(rec, f->children, f->num_children,
                                  base_shift + (occ_i * f->element_byte_size),
                                  meta, c_struct, abs_struct, cp,
                                  big_endian_comp, out_buf);
        if (rc != C_ORM_OK) {
          return rc;
        }
        continue;
      }

      /* Elementary item (supports scalar or indexed/ODO array column) */
      if (!f->is_filler) {
        if (c_struct) {
          const c_orm_column_meta_t *col = NULL;
          if (f->has_occurs) {
            char idx_name[96];
            c_orm_cobol_field_t probe = *f;
            rc = C_ORM_SPRINTF(idx_name, sizeof(idx_name),
                               "%s_" C_ORM_FMT_SIZE_T, f->c_name,
                               C_ORM_CAST_SIZE_T(occ_i + 1));
            if (rc != C_ORM_OK) {
              return rc;
            }
            probe.c_name = idx_name;
            probe.sql_name = idx_name;
            probe.cobol_name = idx_name;
            if (c_orm_wire_find_col_meta(meta, &probe, &col) != C_ORM_OK) {
              if (c_orm_wire_find_col_meta(meta, f, &col) == C_ORM_OK &&
                  col->type == C_ORM_TYPE_ARRAY) {
                c_orm_cobol_odo_array_t arr;
                int is_dec = WIRE_IS_DECIMAL_ELEM(f);
                memcpy(&arr, (const unsigned char *)c_struct + col->offset,
                       sizeof(arr));
                if (arr.data && occ_i < arr.length) {
                  if (is_dec) {
                    val.tag = CPY_VAL_DECIMAL;
                    val.dec = ((const c_orm_decimal_t *)arr.data)[occ_i];
                  } else if (f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
                    val.tag = CPY_VAL_INT64;
                    val.i64 = (f->total_digits > 9)
                                  ? ((const c_orm_int64_t *)arr.data)[occ_i]
                                  : (c_orm_int64_t)((
                                        (const int32_t *)arr.data)[occ_i]);
                  } else {
                    const char *const *sarr = (const char *const *)arr.data;
                    if (sarr[occ_i]) {
                      val.tag = CPY_VAL_STRING;
                      val.str = sarr[occ_i];
                    }
                  }
                }
                col = NULL;
              } else if (occ_i > 0) {
                col = NULL;
              }
            }
          } else {
            rc = c_orm_wire_find_col_meta(meta, f, &col);
          }
          if (col) {
            rc = c_orm_wire_read_struct_col(c_struct, col, &val);
          }
        } else {
          const cdd_c_variant_t *var = NULL;
          if (f->has_occurs) {
            char idx_name[96];
            c_orm_cobol_field_t probe = *f;
            rc = C_ORM_SPRINTF(idx_name, sizeof(idx_name),
                               "%s_" C_ORM_FMT_SIZE_T, f->c_name,
                               C_ORM_CAST_SIZE_T(occ_i + 1));
            if (rc != C_ORM_OK) {
              return rc;
            }
            probe.c_name = idx_name;
            probe.sql_name = idx_name;
            probe.cobol_name = idx_name;
            if (wire_find_abs_val(abs_struct, &probe, &var) != C_ORM_OK &&
                occ_i == 0) {
              rc = wire_find_abs_val(abs_struct, f, &var);
            }
          } else {
            rc = wire_find_abs_val(abs_struct, f, &var);
          }
          if (var) {
            rc = wire_read_variant(var, &val);
          }
        }
      }

      rc = wire_encode_elementary(f, &val, cp, big_endian_comp,
                                  out_buf + elem_off);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_pack_struct(
    const c_orm_cobol_record_t *rec, const c_orm_table_meta_t *meta,
    const void *c_struct, c_orm_codepage_t cp, int big_endian_comp,
    unsigned char *out_buf, size_t buf_cap, size_t *out_record_len) {
  size_t active_len = 0;
  unsigned char pad = (cp >= C_ORM_CP_IBM037) ? 0x40U : 0x20U;
  c_orm_error_t rc;

  if (!rec || !meta || !c_struct || !out_buf) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = wire_compute_active_record_len(rec, meta, c_struct, NULL, &active_len);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (buf_cap < active_len) {
    return C_ORM_ERROR_OVERFLOW;
  }
  memset(out_buf, pad, active_len);
  rc = wire_pack_fields_rec(rec, rec->fields, rec->num_fields, 0, meta,
                            c_struct, NULL, cp, big_endian_comp, out_buf);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (out_record_len) {
    *out_record_len = active_len;
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_pack_abstract(
    const c_orm_cobol_record_t *rec, const cdd_c_abstract_struct_t *abs_struct,
    c_orm_codepage_t cp, int big_endian_comp, unsigned char *out_buf,
    size_t buf_cap, size_t *out_record_len) {
  size_t active_len = 0;
  unsigned char pad = (cp >= C_ORM_CP_IBM037) ? 0x40U : 0x20U;
  c_orm_error_t rc;

  if (!rec || !abs_struct || !out_buf) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = wire_compute_active_record_len(rec, NULL, NULL, abs_struct, &active_len);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (buf_cap < active_len) {
    return C_ORM_ERROR_OVERFLOW;
  }
  memset(out_buf, pad, active_len);
  rc = wire_pack_fields_rec(rec, rec->fields, rec->num_fields, 0, NULL, NULL,
                            abs_struct, cp, big_endian_comp, out_buf);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (out_record_len) {
    *out_record_len = active_len;
  }
  return C_ORM_OK;
}
