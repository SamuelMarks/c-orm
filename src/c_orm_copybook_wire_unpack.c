/**
 * @file c_orm_copybook_wire_unpack.c
 * @brief Binary mainframe wire record unpacker and Level-88 condition
 * evaluator.
 */

/* clang-format off */
#include "c_orm_copybook_wire_internal.h"
#include "c_orm_log.h"
#include "c_orm_safe_crt.h"
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Converts a scaled 64-bit integer into `c_orm_decimal_t`.
 * @param val Unscaled 64-bit integer.
 * @param scale Number of fractional digits.
 * @param out_dec Output populated decimal.
 * @return 1 on completion.
 */
static int wire_calc_int64_to_scaled_decimal(c_orm_int64_t val,
                                             unsigned char scale,
                                             c_orm_decimal_t *out_dec) {
  c_orm_uint64_t mag;
  unsigned char idx = 0;
  memset(out_dec, 0, sizeof(*out_dec));
  if (val < 0) {
    out_dec->sign = 1;
    mag = (c_orm_uint64_t)(-(val + 1)) + 1U;
  } else {
    mag = (c_orm_uint64_t)val;
  }
  while (mag > 0U) {
    out_dec->digits[idx++] = (unsigned char)(mag % 10U);
    mag /= 10U;
  }
  out_dec->scale = scale;
  out_dec->precision = (idx <= scale) ? (unsigned char)(scale + 1U) : idx;
  return 1;
}

/**
 * @brief Converts an exact integer `c_orm_decimal_t` (`scale == 0`, `<= 18`
 * digits) into `c_orm_int64_t`.
 * @param dec Validated integer decimal (`<= 18` digits).
 * @return Signed 64-bit integer value.
 */
static c_orm_int64_t
wire_calc_decimal_to_i64_exact(const c_orm_decimal_t *dec) {
  c_orm_uint64_t mag = 0U;
  int k;
  for (k = 17; k >= 0; --k) {
    mag = mag * 10U + (c_orm_uint64_t)dec->digits[k];
  }
  if (dec->sign) {
    return -(c_orm_int64_t)(mag - 1U) - 1;
  }
  return (c_orm_int64_t)mag;
}

/**
 * @brief Decodes a single elementary wire slice into a `cdd_c_variant_t`
 * (owning any heap string or blob buffer).
 * @param f Elementary COBOL field.
 * @param src Source wire pointer of `f->element_byte_size` bytes.
 * @param cp Source wire codepage.
 * @param big_endian_comp Non-zero for big-endian `COMP` / `GRAPHIC` / floats.
 * @param out_var Output populated variant (caller frees via
 * `cdd_c_variant_free`).
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t wire_decode_elementary_to_variant(
    const c_orm_cobol_field_t *f, const unsigned char *src, c_orm_codepage_t cp,
    int big_endian_comp, cdd_c_variant_t *out_var) {
  c_orm_error_t rc;
  int use_ebcdic = (cp >= C_ORM_CP_IBM037) ? 1 : 0;

  memset(out_var, 0, sizeof(*out_var));

  switch (f->usage) {
  case C_ORM_COBOL_USAGE_COMP_3: {
    out_var->type = CDD_C_VARIANT_TYPE_DECIMAL;
    return c_orm_decimal_from_comp3(src, f->element_byte_size, f->frac_digits,
                                    &out_var->value.d_val);
  }

  case C_ORM_COBOL_USAGE_COMP:
  case C_ORM_COBOL_USAGE_COMP_5: {
    c_orm_int64_t iv = 0;
    int is_be = (f->usage == C_ORM_COBOL_USAGE_COMP) ? big_endian_comp : 0;
    rc = c_orm_int64_from_cobol_comp(src, f->element_byte_size, f->is_signed,
                                     is_be, &iv);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (f->frac_digits > 0) {
      out_var->type = CDD_C_VARIANT_TYPE_DECIMAL;
      wire_calc_int64_to_scaled_decimal(iv, f->frac_digits,
                                        &out_var->value.d_val);
      return C_ORM_OK;
    }
    out_var->type = CDD_C_VARIANT_TYPE_INT;
    out_var->value.i_val = iv;
    return C_ORM_OK;
  }

  case C_ORM_COBOL_USAGE_COMP_1: {
    float fv = 0.0f;
    unsigned char raw4[4];
    if (c_orm_wire_calc_need_byte_swap(big_endian_comp)) {
      raw4[0] = src[3];
      raw4[1] = src[2];
      raw4[2] = src[1];
      raw4[3] = src[0];
      memcpy(&fv, raw4, 4);
      out_var->type = CDD_C_VARIANT_TYPE_FLOAT;
      out_var->value.f_val = (double)fv;
      return C_ORM_OK;
    }
    memcpy(raw4, src, 4);
    memcpy(&fv, raw4, 4);
    out_var->type = CDD_C_VARIANT_TYPE_FLOAT;
    out_var->value.f_val = (double)fv;
    return C_ORM_OK;
  }

  case C_ORM_COBOL_USAGE_COMP_2: {
    double dv = 0.0;
    unsigned char raw8[8];
    size_t k;
    if (c_orm_wire_calc_need_byte_swap(big_endian_comp)) {
      for (k = 0; k < 8; ++k) {
        raw8[k] = src[7 - k];
      }
      memcpy(&dv, raw8, 8);
      out_var->type = CDD_C_VARIANT_TYPE_FLOAT;
      out_var->value.f_val = dv;
      return C_ORM_OK;
    }
    memcpy(raw8, src, 8);
    memcpy(&dv, raw8, 8);
    out_var->type = CDD_C_VARIANT_TYPE_FLOAT;
    out_var->value.f_val = dv;
    return C_ORM_OK;
  }

  case C_ORM_COBOL_USAGE_DISPLAY_1: {
    size_t units = f->display_length;
    unsigned short *u16 = NULL;
    char *utf8 = NULL;
    size_t utf8_cap = units * 4 + 1;
    unsigned char sp0 = big_endian_comp ? 0x00U : 0x20U;
    unsigned char sp1 = big_endian_comp ? 0x20U : 0x00U;

    while (units > 0 && src[(units - 1) * 2] == sp0 &&
           src[(units - 1) * 2 + 1] == sp1) {
      units--;
    }
    rc = c_orm_system_malloc((units + 1) * sizeof(unsigned short),
                             (void **)&u16);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (units > 0) {
      memcpy(u16, src, units * 2);
    }
    rc = c_orm_system_malloc(utf8_cap, (void **)&utf8);
    if (rc != C_ORM_OK) {
      c_orm_system_free(u16);
      return rc;
    }
    rc = c_orm_utf16_to_utf8(u16, units, big_endian_comp, utf8, utf8_cap, NULL);
    if (rc != C_ORM_OK) {
      c_orm_system_free(u16);
      c_orm_system_free(utf8);
      return rc;
    }
    c_orm_system_free(u16);
    out_var->type = CDD_C_VARIANT_TYPE_STRING;
    out_var->value.s_val = utf8;
    return C_ORM_OK;
  }

  default:
    if (f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
      if (f->is_blank_when_zero) {
        size_t bi;
        int all_sp = 1;
        unsigned char sp = use_ebcdic ? 0x40U : 0x20U;
        for (bi = 0; bi < f->element_byte_size; ++bi) {
          if (src[bi] != sp) {
            all_sp = 0;
            break;
          }
        }
        if (all_sp) {
          out_var->type = CDD_C_VARIANT_TYPE_DECIMAL;
          return c_orm_decimal_zero(f->frac_digits, &out_var->value.d_val);
        }
      }
      rc = c_orm_decimal_from_zoned(
          src, f->element_byte_size, f->frac_digits, f->is_signed,
          f->sign_leading, f->sign_separate, use_ebcdic, &out_var->value.d_val);
      if (rc != C_ORM_OK) {
        return rc;
      }
      if (f->frac_digits == 0 && f->total_digits <= 18) {
        out_var->value.i_val =
            wire_calc_decimal_to_i64_exact(&out_var->value.d_val);
        out_var->type = CDD_C_VARIANT_TYPE_INT;
        return C_ORM_OK;
      }
      out_var->type = CDD_C_VARIANT_TYPE_DECIMAL;
      return C_ORM_OK;
    }
    if (f->sql_for_bit_data) {
      unsigned char *bcopy = NULL;
      rc = c_orm_system_malloc(f->element_byte_size, (void **)&bcopy);
      if (rc != C_ORM_OK) {
        return rc;
      }
      memcpy(bcopy, src, f->element_byte_size);
      out_var->type = CDD_C_VARIANT_TYPE_BLOB;
      out_var->value.b_val.data = bcopy;
      out_var->value.b_val.size = f->element_byte_size;
      return C_ORM_OK;
    }
    {
      size_t cap = f->element_byte_size * 3 + 2;
      char *utf8 = NULL;
      rc = c_orm_system_malloc(cap, (void **)&utf8);
      if (rc != C_ORM_OK) {
        return rc;
      }
      rc = c_orm_cobol_extract_alpha(src, f->element_byte_size, cp, 1, utf8,
                                     cap, NULL);
      if (rc != C_ORM_OK) {
        c_orm_system_free(utf8);
        return rc;
      }
      out_var->type = CDD_C_VARIANT_TYPE_STRING;
      out_var->value.s_val = utf8;
      return C_ORM_OK;
    }
  }
}

/**
 * @brief Decodes a `DCLGEN` `49`-level `VARCHAR`/`VARGRAPHIC` group into a
 * string `cdd_c_variant_t`.
 * @param f Group field with `is_dclgen_varchar != 0`.
 * @param src Wire bytes at `f->byte_offset`.
 * @param cp Source wire codepage.
 * @param big_endian_comp Non-zero for big-endian `COMP` / `GRAPHIC`.
 * @param out_var Output populated string variant.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t wire_decode_dclgen_varchar(const c_orm_cobol_field_t *f,
                                                const unsigned char *src,
                                                c_orm_codepage_t cp,
                                                int big_endian_comp,
                                                cdd_c_variant_t *out_var) {
  const c_orm_cobol_field_t *len_f = &f->children[0];
  const c_orm_cobol_field_t *txt_f = &f->children[1];
  int len_be = (len_f->usage == C_ORM_COBOL_USAGE_COMP) ? big_endian_comp : 0;
  const unsigned char *txt_src = src + (txt_f->byte_offset - f->byte_offset);
  c_orm_int64_t actual_len = 0;
  c_orm_error_t rc;

  memset(out_var, 0, sizeof(*out_var));
  rc = c_orm_int64_from_cobol_comp(src, len_f->element_byte_size,
                                   len_f->is_signed, len_be, &actual_len);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (actual_len < 0 || (size_t)actual_len > f->dclgen_max_chars) {
    return C_ORM_ERROR_VALIDATION;
  }

  if (f->is_dclgen_vargraphic) {
    size_t units = (size_t)actual_len;
    unsigned short *u16 = NULL;
    char *utf8 = NULL;
    size_t cap = units * 4 + 2;
    rc = c_orm_system_malloc((units + 1) * sizeof(unsigned short),
                             (void **)&u16);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (units > 0) {
      memcpy(u16, txt_src, units * 2);
    }
    rc = c_orm_system_malloc(cap, (void **)&utf8);
    if (rc != C_ORM_OK) {
      c_orm_system_free(u16);
      return rc;
    }
    rc = c_orm_utf16_to_utf8(u16, units, big_endian_comp, utf8, cap, NULL);
    if (rc != C_ORM_OK) {
      c_orm_system_free(u16);
      c_orm_system_free(utf8);
      return rc;
    }
    c_orm_system_free(u16);
    out_var->type = CDD_C_VARIANT_TYPE_STRING;
    out_var->value.s_val = utf8;
    return C_ORM_OK;
  }

  {
    size_t bytes_n = (size_t)actual_len;
    size_t cap = bytes_n * 3 + 2;
    char *utf8 = NULL;
    rc = c_orm_system_malloc(cap, (void **)&utf8);
    if (rc != C_ORM_OK) {
      return rc;
    }
    rc = c_orm_ebcdic_to_utf8(cp, txt_src, bytes_n, utf8, cap, NULL);
    if (rc != C_ORM_OK) {
      c_orm_system_free(utf8);
      return rc;
    }
    out_var->type = CDD_C_VARIANT_TYPE_STRING;
    out_var->value.s_val = utf8;
    return C_ORM_OK;
  }
}

/**
 * @brief Coerces a `cdd_c_variant_t` into a `c_orm_decimal_t` for struct
 * hydration.
 * @param var Source variant value.
 * @param out_d Output populated decimal value.
 * @return C_ORM_OK on success, or decimal parse error code.
 */
static c_orm_error_t wire_var_to_col_decimal(const cdd_c_variant_t *var,
                                             c_orm_decimal_t *out_d) {
  if (var->type == CDD_C_VARIANT_TYPE_DECIMAL) {
    *out_d = var->value.d_val;
    return C_ORM_OK;
  }
  if (var->type == CDD_C_VARIANT_TYPE_INT) {
    return c_orm_decimal_from_int64(var->value.i_val, out_d);
  }
  if (var->type == CDD_C_VARIANT_TYPE_STRING) {
    return c_orm_decimal_from_str(var->value.s_val, out_d);
  }
  return c_orm_decimal_zero(0, out_d);
}

/**
 * @brief Stores a decoded `cdd_c_variant_t` into a target C89 struct column
 * slot (transferring or copying heap buffers cleanly).
 * @param out_c_struct Target C struct instance.
 * @param col Column metadata descriptor.
 * @param var Decoded variant value.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t wire_write_struct_col(void *out_c_struct,
                                           const c_orm_column_meta_t *col,
                                           const cdd_c_variant_t *var) {
  unsigned char *ptr = (unsigned char *)out_c_struct + col->offset;
  c_orm_error_t rc;

  switch (col->type) {
  case C_ORM_TYPE_INT32: {
    int32_t v32 = 0;
    if (var->type == CDD_C_VARIANT_TYPE_INT) {
      v32 = (int32_t)var->value.i_val;
    } else if (var->type == CDD_C_VARIANT_TYPE_DECIMAL) {
      c_orm_int64_t t64 = 0;
      rc =
          c_orm_decimal_to_int64(&var->value.d_val, C_ORM_ROUND_TRUNCATE, &t64);
      if (rc != C_ORM_OK) {
        return rc;
      }
      v32 = (int32_t)t64;
    }
    if (col->is_nullable) {
      int32_t *hp = NULL;
      memcpy(&hp, ptr, sizeof(hp));
      if (!hp) {
        rc = c_orm_system_malloc(sizeof(int32_t), (void **)&hp);
        if (rc != C_ORM_OK) {
          return rc;
        }
        memcpy(ptr, &hp, sizeof(hp));
      }
      *hp = v32;
    } else {
      memcpy(ptr, &v32, sizeof(v32));
    }
    return C_ORM_OK;
  }

  case C_ORM_TYPE_INT64: {
    c_orm_int64_t v64 = 0;
    if (var->type == CDD_C_VARIANT_TYPE_INT) {
      v64 = var->value.i_val;
    } else if (var->type == CDD_C_VARIANT_TYPE_DECIMAL) {
      rc =
          c_orm_decimal_to_int64(&var->value.d_val, C_ORM_ROUND_TRUNCATE, &v64);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
    if (col->is_nullable) {
      c_orm_int64_t *hp = NULL;
      memcpy(&hp, ptr, sizeof(hp));
      if (!hp) {
        rc = c_orm_system_malloc(sizeof(c_orm_int64_t), (void **)&hp);
        if (rc != C_ORM_OK) {
          return rc;
        }
        memcpy(ptr, &hp, sizeof(hp));
      }
      *hp = v64;
    } else {
      memcpy(ptr, &v64, sizeof(v64));
    }
    return C_ORM_OK;
  }

  case C_ORM_TYPE_BOOL: {
    unsigned char bv = 0;
    if (var->type == CDD_C_VARIANT_TYPE_INT) {
      bv = (var->value.i_val != 0) ? 1U : 0U;
    } else if (var->type == CDD_C_VARIANT_TYPE_STRING) {
      bv = (strchr("1YT", (unsigned char)var->value.s_val[0]) != NULL &&
            var->value.s_val[0] != '\0')
               ? 1U
               : 0U;
    }
    if (col->is_nullable) {
      unsigned char *hp = NULL;
      memcpy(&hp, ptr, sizeof(hp));
      if (!hp) {
        rc = c_orm_system_malloc(1, (void **)&hp);
        if (rc != C_ORM_OK) {
          return rc;
        }
        memcpy(ptr, &hp, sizeof(hp));
      }
      *hp = bv;
    } else {
      *ptr = bv;
    }
    return C_ORM_OK;
  }

  case C_ORM_TYPE_FLOAT: {
    float fv = (var->type == CDD_C_VARIANT_TYPE_FLOAT)
                   ? (float)var->value.f_val
                   : (float)var->value.i_val;
    if (col->is_nullable) {
      float *hp = NULL;
      memcpy(&hp, ptr, sizeof(hp));
      if (!hp) {
        rc = c_orm_system_malloc(sizeof(float), (void **)&hp);
        if (rc != C_ORM_OK) {
          return rc;
        }
        memcpy(ptr, &hp, sizeof(hp));
      }
      *hp = fv;
    } else {
      memcpy(ptr, &fv, sizeof(fv));
    }
    return C_ORM_OK;
  }

  case C_ORM_TYPE_DOUBLE: {
    double dv = (var->type == CDD_C_VARIANT_TYPE_FLOAT)
                    ? var->value.f_val
                    : (double)var->value.i_val;
    if (col->is_nullable) {
      double *hp = NULL;
      memcpy(&hp, ptr, sizeof(hp));
      if (!hp) {
        rc = c_orm_system_malloc(sizeof(double), (void **)&hp);
        if (rc != C_ORM_OK) {
          return rc;
        }
        memcpy(ptr, &hp, sizeof(hp));
      }
      *hp = dv;
    } else {
      memcpy(ptr, &dv, sizeof(dv));
    }
    return C_ORM_OK;
  }

  case C_ORM_TYPE_DECIMAL:
  case C_ORM_TYPE_DECFLOAT: {
    c_orm_decimal_t d;
    rc = wire_var_to_col_decimal(var, &d);
    if (rc != C_ORM_OK) {
      return rc;
    }
    if (col->is_nullable) {
      c_orm_decimal_t *hp = NULL;
      memcpy(&hp, ptr, sizeof(hp));
      if (!hp) {
        rc = c_orm_system_malloc(sizeof(c_orm_decimal_t), (void **)&hp);
        if (rc != C_ORM_OK) {
          return rc;
        }
        memcpy(ptr, &hp, sizeof(hp));
      }
      *hp = d;
    } else {
      memcpy(ptr, &d, sizeof(d));
    }
    return C_ORM_OK;
  }

  case C_ORM_TYPE_CHAR_FIXED:
    if (col->fixed_length > 0) {
      char num_tmp[64];
      const char *s = "";
      memset(ptr, 0, col->fixed_length + 1);
      if (var->type == CDD_C_VARIANT_TYPE_STRING) {
        s = var->value.s_val;
      } else if (var->type == CDD_C_VARIANT_TYPE_DECIMAL) {
        rc = c_orm_decimal_to_str(&var->value.d_val, num_tmp, sizeof(num_tmp),
                                  NULL);
        if (rc != C_ORM_OK) {
          return rc;
        }
        s = num_tmp;
      } else if (var->type == CDD_C_VARIANT_TYPE_INT) {
        rc = C_ORM_SPRINTF(num_tmp, sizeof(num_tmp), C_ORM_INT64_FORMAT,
                           var->value.i_val);
        if (rc != C_ORM_OK) {
          return rc;
        }
        s = num_tmp;
      }
      {
        size_t sl = strlen(s);
        if (sl > col->fixed_length) {
          sl = col->fixed_length;
        }
        memcpy(ptr, s, sl);
      }
      return C_ORM_OK;
    }
    /* Fallthrough to heap char* */
    /* FALLTHROUGH */
  case C_ORM_TYPE_STRING:
  case C_ORM_TYPE_DATE:
  case C_ORM_TYPE_TIME:
  case C_ORM_TYPE_TIMESTAMP:
  case C_ORM_TYPE_GRAPHIC:
  case C_ORM_TYPE_VARGRAPHIC: {
    char num_tmp[64];
    const char *s = "";
    char *dup = NULL;
    char *prev = NULL;
    if (var->type == CDD_C_VARIANT_TYPE_STRING) {
      s = var->value.s_val;
    } else if (var->type == CDD_C_VARIANT_TYPE_DECIMAL) {
      rc = c_orm_decimal_to_str(&var->value.d_val, num_tmp, sizeof(num_tmp),
                                NULL);
      if (rc != C_ORM_OK) {
        return rc;
      }
      s = num_tmp;
    } else if (var->type == CDD_C_VARIANT_TYPE_INT) {
      rc = C_ORM_SPRINTF(num_tmp, sizeof(num_tmp), C_ORM_INT64_FORMAT,
                         var->value.i_val);
      if (rc != C_ORM_OK) {
        return rc;
      }
      s = num_tmp;
    }
    rc = c_orm_strdup(s, &dup);
    if (rc != C_ORM_OK) {
      return rc;
    }
    memcpy(&prev, ptr, sizeof(prev));
    if (prev) {
      c_orm_system_free(prev);
    }
    memcpy(ptr, &dup, sizeof(dup));
    return C_ORM_OK;
  }

  case C_ORM_TYPE_BINARY_FIXED:
    if (col->fixed_length > 0) {
      memset(ptr, 0, col->fixed_length);
      if (var->type == CDD_C_VARIANT_TYPE_BLOB) {
        size_t n = (var->value.b_val.size < col->fixed_length)
                       ? var->value.b_val.size
                       : col->fixed_length;
        memcpy(ptr, var->value.b_val.data, n);
      } else if (var->type == CDD_C_VARIANT_TYPE_STRING) {
        size_t sl = strlen(var->value.s_val);
        size_t n = (sl < col->fixed_length) ? sl : col->fixed_length;
        memcpy(ptr, var->value.s_val, n);
      }
      return C_ORM_OK;
    }
    /* FALLTHROUGH */
  case C_ORM_TYPE_BLOB:
  case C_ORM_TYPE_VARBINARY: {
    c_orm_blob_t b;
    const unsigned char *src_b = NULL;
    size_t src_n = 0;
    unsigned char *bdup = NULL;
    memcpy(&b, ptr, sizeof(b));
    if (var->type == CDD_C_VARIANT_TYPE_BLOB) {
      src_b = var->value.b_val.data;
      src_n = var->value.b_val.size;
    } else if (var->type == CDD_C_VARIANT_TYPE_STRING) {
      src_b = (const unsigned char *)var->value.s_val;
      src_n = strlen(var->value.s_val);
    }
    if (b.data) {
      c_orm_system_free(b.data);
      b.data = NULL;
      b.size = 0;
    }
    if (src_n > 0) {
      rc = c_orm_system_malloc(src_n, (void **)&bdup);
      if (rc != C_ORM_OK) {
        memcpy(ptr, &b, sizeof(b));
        return rc;
      }
      memcpy(bdup, src_b, src_n);
      b.data = bdup;
      b.size = src_n;
    }
    memcpy(ptr, &b, sizeof(b));
    return C_ORM_OK;
  }

  default:
    return C_ORM_OK;
  }
}

/**
 * @brief Recursively unpacks wire bytes into `out_c_struct` or
 * `out_abs_struct`.
 * @param rec Top-level record AST.
 * @param fields Array of sibling fields.
 * @param count Number of sibling fields.
 * @param base_shift Byte offset shift inside `OCCURS` groups.
 * @param raw_buf Source raw COBOL record buffer.
 * @param raw_len Length of `raw_buf` in bytes.
 * @param cp Source wire codepage.
 * @param big_endian_comp Non-zero for big-endian `COMP` / `GRAPHIC`.
 * @param meta Optional C struct metadata.
 * @param out_c_struct Optional target C struct.
 * @param out_abs Optional target abstract struct.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t
wire_unpack_fields_rec(const c_orm_cobol_record_t *rec,
                       const c_orm_cobol_field_t *fields, size_t count,
                       size_t base_shift, const unsigned char *raw_buf,
                       size_t raw_len, c_orm_codepage_t cp, int big_endian_comp,
                       const c_orm_table_meta_t *meta, void *out_c_struct,
                       cdd_c_abstract_struct_t *out_abs) {
  size_t i;
  cdd_c_variant_t var;
  c_orm_error_t rc;

  for (i = 0; i < count; ++i) {
    const c_orm_cobol_field_t *f = &fields[i];
    size_t occ_count = 1;
    size_t occ_i;

    if (f->level == 66 || f->is_filler) {
      continue;
    }
    if (f->redefines_target && out_c_struct) {
      if (!c_orm_wire_calc_subtree_is_mapped(f, meta, NULL)) {
        continue;
      }
    }

    rc = c_orm_wire_resolve_occurs_count(rec, f, meta, out_c_struct, out_abs,
                                         &occ_count);
    if (rc != C_ORM_OK) {
      return rc;
    }

    /* Pre-allocate c_orm_cobol_odo_array_t if C struct maps ODO/OCCURS to ARRAY
     */
    if (f->has_occurs && f->num_children == 0 && out_c_struct) {
      const c_orm_column_meta_t *arr_col = NULL;
      if (c_orm_wire_find_col_meta(meta, f, &arr_col) == C_ORM_OK &&
          arr_col->type == C_ORM_TYPE_ARRAY) {
        unsigned char *arr_ptr =
            (unsigned char *)out_c_struct + arr_col->offset;
        c_orm_cobol_odo_array_t arr;
        size_t elem_c_sz = sizeof(char *);
        int is_dec = WIRE_IS_DECIMAL_ELEM(f);
        memcpy(&arr, arr_ptr, sizeof(arr));
        if (is_dec) {
          elem_c_sz = sizeof(c_orm_decimal_t);
        } else if (f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
          elem_c_sz =
              (f->total_digits > 9) ? sizeof(c_orm_int64_t) : sizeof(int32_t);
        }
        if (arr.data) {
          if (!is_dec && f->pic_category != C_ORM_COBOL_PIC_NUMERIC) {
            size_t str_i;
            for (str_i = 0; str_i < arr.length; ++str_i) {
              c_orm_system_free(((char **)arr.data)[str_i]);
            }
          }
          c_orm_system_free(arr.data);
          arr.data = NULL;
        }
        arr.length = 0;
        arr.capacity = occ_count;
        if (occ_count > 0) {
          rc = c_orm_system_calloc(occ_count, elem_c_sz, &arr.data);
          if (rc != C_ORM_OK) {
            memcpy(arr_ptr, &arr, sizeof(arr));
            return rc;
          }
          arr.length = occ_count;
        }
        memcpy(arr_ptr, &arr, sizeof(arr));
      }
    }

    for (occ_i = 0; occ_i < occ_count; ++occ_i) {
      size_t elem_off =
          f->byte_offset + base_shift + (occ_i * f->element_byte_size);

      if (elem_off + f->element_byte_size > raw_len) {
        return C_ORM_ERROR_TRUNCATION;
      }

      if (f->is_dclgen_varchar) {
        rc = wire_decode_dclgen_varchar(f, raw_buf + elem_off, cp,
                                        big_endian_comp, &var);
        if (rc != C_ORM_OK) {
          return rc;
        }
        if (out_c_struct) {
          const c_orm_column_meta_t *col = NULL;
          if (c_orm_wire_find_col_meta(meta, f, &col) == C_ORM_OK) {
            rc = wire_write_struct_col(out_c_struct, col, &var);
            if (rc != C_ORM_OK) {
              goto unpack_var_err;
            }
          }
          cdd_c_variant_free(&var);
        } else {
          rc = cdd_c_abstract_set(out_abs, f->c_name, &var);
          if (rc != C_ORM_OK) {
            goto unpack_var_err;
          }
          cdd_c_variant_free(&var);
        }
        continue;
      }

      if (f->num_children > 0) {
        rc = wire_unpack_fields_rec(rec, f->children, f->num_children,
                                    base_shift + (occ_i * f->element_byte_size),
                                    raw_buf, raw_len, cp, big_endian_comp, meta,
                                    out_c_struct, out_abs);
        if (rc != C_ORM_OK) {
          return rc;
        }
        continue;
      }

      rc = wire_decode_elementary_to_variant(f, raw_buf + elem_off, cp,
                                             big_endian_comp, &var);
      if (rc != C_ORM_OK) {
        return rc;
      }

      if (out_c_struct) {
        const c_orm_column_meta_t *col = NULL;
        if (f->has_occurs) {
          char idx_name[96];
          c_orm_cobol_field_t probe = *f;
          rc = C_ORM_SPRINTF(idx_name, sizeof(idx_name), "%s_" C_ORM_FMT_SIZE_T,
                             f->c_name, C_ORM_CAST_SIZE_T(occ_i + 1));
          if (rc != C_ORM_OK) {
            goto unpack_var_err;
          }
          probe.c_name = idx_name;
          probe.sql_name = idx_name;
          probe.cobol_name = idx_name;
          if (c_orm_wire_find_col_meta(meta, &probe, &col) != C_ORM_OK) {
            if (c_orm_wire_find_col_meta(meta, f, &col) == C_ORM_OK &&
                col->type == C_ORM_TYPE_ARRAY) {
              c_orm_cobol_odo_array_t arr;
              int is_dec = WIRE_IS_DECIMAL_ELEM(f);
              memcpy(&arr, (unsigned char *)out_c_struct + col->offset,
                     sizeof(arr));
              if (is_dec) {
                ((c_orm_decimal_t *)arr.data)[occ_i] = var.value.d_val;
              } else if (f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
                if (f->total_digits > 9) {
                  ((c_orm_int64_t *)arr.data)[occ_i] = var.value.i_val;
                } else {
                  ((int32_t *)arr.data)[occ_i] = (int32_t)var.value.i_val;
                }
              } else if (var.type == CDD_C_VARIANT_TYPE_BLOB) {
                char *bdup = NULL;
                size_t bsz = var.value.b_val.size;
                rc = c_orm_system_malloc(bsz + 1U, (void **)&bdup);
                if (rc != C_ORM_OK) {
                  goto unpack_var_err;
                }
                memcpy(bdup, var.value.b_val.data, bsz);
                bdup[bsz] = '\0';
                ((char **)arr.data)[occ_i] = bdup;
              } else {
                rc = c_orm_strdup(var.value.s_val, &((char **)arr.data)[occ_i]);
                if (rc != C_ORM_OK) {
                  goto unpack_var_err;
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
          rc = wire_write_struct_col(out_c_struct, col, &var);
          if (rc != C_ORM_OK) {
            goto unpack_var_err;
          }
        }
        cdd_c_variant_free(&var);
      } else {
        if (f->has_occurs) {
          char idx_name[96];
          rc = C_ORM_SPRINTF(idx_name, sizeof(idx_name), "%s_" C_ORM_FMT_SIZE_T,
                             f->c_name, C_ORM_CAST_SIZE_T(occ_i + 1));
          if (rc != C_ORM_OK) {
            goto unpack_var_err;
          }
          rc = cdd_c_abstract_set(out_abs, idx_name, &var);
          if (rc != C_ORM_OK) {
            goto unpack_var_err;
          }
        } else {
          rc = cdd_c_abstract_set(out_abs, f->c_name, &var);
          if (rc != C_ORM_OK) {
            goto unpack_var_err;
          }
        }
        cdd_c_variant_free(&var);
      }
    }
  }
  return C_ORM_OK;

unpack_var_err:
  cdd_c_variant_free(&var);
  return rc;
}

/**
 * @brief Recursively releases partially unpacked ODO array buffers on a target
 * C struct when wire unpacking aborts mid-record.
 * @param fields COBOL field sibling array.
 * @param count Number of sibling fields.
 * @param meta Table reflection metadata.
 * @param out_c_struct Partially unpacked target C struct.
 * @return C_ORM_OK.
 */
static c_orm_error_t
wire_odo_fields_cleanup_free(const c_orm_cobol_field_t *fields, size_t count,
                             const c_orm_table_meta_t *meta,
                             void *out_c_struct) {
  size_t i;
  for (i = 0; i < count; ++i) {
    const c_orm_cobol_field_t *f = &fields[i];
    if (f->has_occurs && f->num_children == 0) {
      const c_orm_column_meta_t *arr_col = NULL;
      if (c_orm_wire_find_col_meta(meta, f, &arr_col) == C_ORM_OK &&
          arr_col->type == C_ORM_TYPE_ARRAY) {
        unsigned char *arr_ptr =
            (unsigned char *)out_c_struct + arr_col->offset;
        c_orm_cobol_odo_array_t arr;
        int is_dec = WIRE_IS_DECIMAL_ELEM(f);
        memcpy(&arr, arr_ptr, sizeof(arr));
        if (arr.data) {
          if (!is_dec && f->pic_category != C_ORM_COBOL_PIC_NUMERIC) {
            size_t str_i;
            for (str_i = 0; str_i < arr.length; ++str_i) {
              c_orm_system_free(((char **)arr.data)[str_i]);
            }
          }
          c_orm_system_free(arr.data);
        }
        memset(&arr, 0, sizeof(arr));
        memcpy(arr_ptr, &arr, sizeof(arr));
      }
    } else if (f->num_children > 0) {
      wire_odo_fields_cleanup_free(f->children, f->num_children, meta,
                                   out_c_struct);
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Classifies a `c_orm_column_meta_t` entry for partial-unpack heap
 * cleanup (`0` = inline, `1` = `void *` heap pointer, `2` = `c_orm_blob_t`).
 * @param col Column reflection descriptor.
 * @return `0`, `1`, or `2`.
 */
static int wire_calc_col_cleanup_kind(const c_orm_column_meta_t *col) {
  static const unsigned char k_kind[24] = {
      3, /* C_ORM_TYPE_INT32 */
      3, /* C_ORM_TYPE_INT64 */
      3, /* C_ORM_TYPE_FLOAT */
      3, /* C_ORM_TYPE_DOUBLE */
      3, /* C_ORM_TYPE_BOOL */
      1, /* C_ORM_TYPE_STRING */
      2, /* C_ORM_TYPE_BLOB */
      1, /* C_ORM_TYPE_DATE */
      1, /* C_ORM_TYPE_TIMESTAMP */
      1, /* C_ORM_TYPE_JSON */
      0, /* C_ORM_TYPE_ENUM */
      0, /* C_ORM_TYPE_SET */
      0, /* C_ORM_TYPE_ARRAY */
      0, /* C_ORM_TYPE_POINT */
      0, /* C_ORM_TYPE_POLYGON */
      3, /* C_ORM_TYPE_DECIMAL */
      3, /* C_ORM_TYPE_DECFLOAT */
      4, /* C_ORM_TYPE_CHAR_FIXED */
      5, /* C_ORM_TYPE_BINARY_FIXED */
      2, /* C_ORM_TYPE_VARBINARY */
      1, /* C_ORM_TYPE_GRAPHIC */
      1, /* C_ORM_TYPE_VARGRAPHIC */
      1, /* C_ORM_TYPE_TIME */
      0  /* C_ORM_TYPE_UNKNOWN */
  };
  unsigned char k =
      ((unsigned int)col->type < 24U) ? k_kind[(unsigned int)col->type] : 0U;
  if (k == 1U || k == 2U) {
    return (int)k;
  }
  if (k == 3U) {
    return col->is_nullable ? 1 : 0;
  }
  if (k == 4U) {
    return (col->fixed_length == 0U) ? 1 : 0;
  }
  if (k == 5U) {
    return (col->fixed_length == 0U) ? 2 : 0;
  }
  return 0;
}

/**
 * @brief Releases any dynamic column or ODO array allocations written into
 * `out_c_struct` before an unpack error occurred.
 * @param rec COBOL record AST.
 * @param meta Table reflection metadata.
 * @param out_c_struct Partially unpacked C struct.
 * @return C_ORM_OK.
 */
static c_orm_error_t
wire_partial_struct_cleanup_free(const c_orm_cobol_record_t *rec,
                                 const c_orm_table_meta_t *meta,
                                 void *out_c_struct) {
  size_t i;
  for (i = 0; i < meta->num_columns; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    unsigned char *ptr = (unsigned char *)out_c_struct + col->offset;
    int kind = wire_calc_col_cleanup_kind(col);
    if (kind == 1) {
      void *hp = NULL;
      memcpy(&hp, ptr, sizeof(hp));
      c_orm_system_free(hp);
      hp = NULL;
      memcpy(ptr, &hp, sizeof(hp));
    } else if (kind == 2) {
      c_orm_blob_t bl;
      memcpy(&bl, ptr, sizeof(bl));
      c_orm_system_free(bl.data);
      memset(&bl, 0, sizeof(bl));
      memcpy(ptr, &bl, sizeof(bl));
    }
  }
  return wire_odo_fields_cleanup_free(rec->fields, rec->num_fields, meta,
                                      out_c_struct);
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_unpack_struct(
    const c_orm_cobol_record_t *rec, const c_orm_table_meta_t *meta,
    const unsigned char *raw_buf, size_t raw_len, c_orm_codepage_t cp,
    int big_endian_comp, void *out_c_struct) {
  c_orm_error_t rc;
  if (!rec || !meta || !raw_buf || !out_c_struct) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = wire_unpack_fields_rec(rec, rec->fields, rec->num_fields, 0, raw_buf,
                              raw_len, cp, big_endian_comp, meta, out_c_struct,
                              NULL);
  if (rc != C_ORM_OK) {
    wire_partial_struct_cleanup_free(rec, meta, out_c_struct);
  }
  return rc;
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_unpack_abstract(
    const c_orm_cobol_record_t *rec, const unsigned char *raw_buf,
    size_t raw_len, c_orm_codepage_t cp, int big_endian_comp,
    cdd_c_abstract_struct_t *out_abs_struct) {
  c_orm_error_t rc;
  if (!rec || !raw_buf || !out_abs_struct) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  rc = wire_unpack_fields_rec(rec, rec->fields, rec->num_fields, 0, raw_buf,
                              raw_len, cp, big_endian_comp, NULL, NULL,
                              out_abs_struct);
  if (rc != C_ORM_OK) {
    cdd_c_abstract_struct_free(out_abs_struct);
  }
  return rc;
}

/**
 * @brief Compares two strings after ignoring trailing ASCII spaces (COBOL
 * fixed-width character comparison semantics).
 * @param a First string.
 * @param b Second string.
 * @return `<0`, `0`, or `>0`.
 */
static int wire_cmp_cobol_str(const char *a, const char *b) {
  size_t la = strlen(a);
  size_t lb = strlen(b);
  size_t n;
  int r;
  while (la > 0 && a[la - 1] == ' ') {
    la--;
  }
  while (lb > 0 && b[lb - 1] == ' ') {
    lb--;
  }
  n = (la < lb) ? la : lb;
  r = (n > 0) ? memcmp(a, b, n) : 0;
  if (r != 0) {
    return r;
  }
  if (la < lb) {
    return -1;
  }
  if (la > lb) {
    return 1;
  }
  return 0;
}

/**
 * @brief Evaluates a single `c_orm_cobol_condition_t` against `val`.
 * @param f Parent COBOL field.
 * @param cond Level-`88` condition node.
 * @param val Current field value extracted from `c_struct`.
 * @param out_matched Output flag set to 1 if satisfied, else 0.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t wire_eval_condition(const c_orm_cobol_field_t *f,
                                         const c_orm_cobol_condition_t *cond,
                                         const cpy_wire_val_t *val,
                                         int *out_matched) {
  size_t i;
  c_orm_error_t rc = C_ORM_OK;
  *out_matched = 0;
  for (i = 0; i < cond->num_values; ++i) {
    const c_orm_cobol_value_range_t *vr = &cond->values[i];
    if (vr->is_numeric || f->pic_category == C_ORM_COBOL_PIC_NUMERIC) {
      c_orm_decimal_t cur_d;
      c_orm_decimal_t low_d;
      int cmp_lo = 0;
      if (c_orm_wire_val_to_decimal(f, val, &cur_d) != C_ORM_OK) {
        continue;
      }
      if (c_orm_decimal_from_str(vr->low_val, &low_d) != C_ORM_OK) {
        continue;
      }
      rc = c_orm_decimal_cmp(&cur_d, &low_d, &cmp_lo);
      if (rc != C_ORM_OK) {
        return rc;
      }
      if (vr->is_range) {
        c_orm_decimal_t high_d;
        int cmp_hi = 0;
        if (c_orm_decimal_from_str(vr->high_val, &high_d) != C_ORM_OK) {
          continue;
        }
        rc = c_orm_decimal_cmp(&cur_d, &high_d, &cmp_hi);
        if (cmp_lo >= 0 && cmp_hi <= 0) {
          *out_matched = 1;
          return rc;
        }
      } else if (cmp_lo == 0) {
        *out_matched = 1;
        return rc;
      }
    } else {
      const char *s = (val->tag == CPY_VAL_STRING) ? val->str : "";
      int cmp_lo = wire_cmp_cobol_str(s, vr->low_val);
      if (vr->is_range) {
        int cmp_hi = wire_cmp_cobol_str(s, vr->high_val);
        if (cmp_lo >= 0 && cmp_hi <= 0) {
          *out_matched = 1;
          return C_ORM_OK;
        }
      } else if (cmp_lo == 0) {
        *out_matched = 1;
        return C_ORM_OK;
      }
    }
  }
  return rc;
}

/**
 * @brief Recursively validates level-`88` conditions across `fields`.
 * @param fields Field array.
 * @param count Number of fields.
 * @param meta C struct metadata.
 * @param c_struct Hydrated C struct.
 * @return C_ORM_OK if valid, or C_ORM_ERROR_VALIDATION if violated.
 */
static c_orm_error_t wire_validate_88_rec(const c_orm_cobol_field_t *fields,
                                          size_t count,
                                          const c_orm_table_meta_t *meta,
                                          const void *c_struct) {
  size_t i;
  c_orm_error_t rc;
  for (i = 0; i < count; ++i) {
    const c_orm_cobol_field_t *f = &fields[i];
    if (f->num_conditions > 0) {
      const c_orm_column_meta_t *col = NULL;
      if (c_orm_wire_find_col_meta(meta, f, &col) == C_ORM_OK) {
        cpy_wire_val_t val;
        size_t ci;
        int any_ok = 0;
        rc = c_orm_wire_read_struct_col(c_struct, col, &val);
        if (val.tag == CPY_VAL_EMPTY && col->is_nullable) {
          any_ok = 1;
        }
        for (ci = 0; ci < f->num_conditions && !any_ok; ++ci) {
          rc = wire_eval_condition(f, &f->conditions[ci], &val, &any_ok);
          if (rc != C_ORM_OK) {
            return rc;
          }
        }
        if (!any_ok) {
          return C_ORM_ERROR_VALIDATION;
        }
      }
    }
    if (f->num_children > 0) {
      rc = wire_validate_88_rec(f->children, f->num_children, meta, c_struct);
      if (rc != C_ORM_OK) {
        return rc;
      }
    }
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_validate_88(
    const c_orm_cobol_record_t *rec, const c_orm_table_meta_t *meta,
    const void *c_struct) {
  if (!rec || !meta || !c_struct) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  return wire_validate_88_rec(rec->fields, rec->num_fields, meta, c_struct);
}

/**
 * @brief Searches `fields` recursively for a named level-`88` condition and
 * evaluates it against `c_struct`.
 * @param fields Field array.
 * @param count Number of fields.
 * @param meta C struct metadata.
 * @param c_struct Hydrated C struct.
 * @param condition_name Condition name to locate.
 * @param out_found Output flag set to 1 when condition was located.
 * @param out_matched Output flag set to 1 if condition holds.
 * @return C_ORM_OK on success, or error code.
 */
static c_orm_error_t wire_check_cond_rec(const c_orm_cobol_field_t *fields,
                                         size_t count,
                                         const c_orm_table_meta_t *meta,
                                         const void *c_struct,
                                         const char *condition_name,
                                         int *out_found, int *out_matched) {
  size_t i;
  c_orm_error_t rc;
  for (i = 0; i < count; ++i) {
    const c_orm_cobol_field_t *f = &fields[i];
    size_t ci;
    for (ci = 0; ci < f->num_conditions; ++ci) {
      if (c_orm_wire_calc_ident_eq(f->conditions[ci].cobol_name,
                                   condition_name) ||
          c_orm_wire_calc_ident_eq(f->conditions[ci].c_name, condition_name)) {
        const c_orm_column_meta_t *col = NULL;
        cpy_wire_val_t val;
        *out_found = 1;
        if (c_orm_wire_find_col_meta(meta, f, &col) != C_ORM_OK) {
          return C_ORM_ERROR_VALIDATION;
        }
        rc = c_orm_wire_read_struct_col(c_struct, col, &val);
        rc = wire_eval_condition(f, &f->conditions[ci], &val, out_matched);
        return rc;
      }
    }
    if (f->num_children > 0) {
      rc = wire_check_cond_rec(f->children, f->num_children, meta, c_struct,
                               condition_name, out_found, out_matched);
      if (rc != C_ORM_OK || *out_found) {
        return rc;
      }
    }
  }
  return C_ORM_OK;
}

C_ORM_EXPORT c_orm_error_t c_orm_copybook_check_condition(
    const c_orm_cobol_record_t *rec, const c_orm_table_meta_t *meta,
    const void *c_struct, const char *condition_name, int *out_matched) {
  int found = 0;
  c_orm_error_t rc;
  if (!rec || !meta || !c_struct || !condition_name || !out_matched) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_matched = 0;
  rc = wire_check_cond_rec(rec->fields, rec->num_fields, meta, c_struct,
                           condition_name, &found, out_matched);
  if (rc != C_ORM_OK) {
    return rc;
  }
  if (!found) {
    return C_ORM_ERROR_NOT_FOUND;
  }
  return C_ORM_OK;
}
