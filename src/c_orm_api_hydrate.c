/**
 * @file c_orm_api_hydrate.c
 * @brief Row-to-struct hydration, dynamic array growth, cache-row hydration,
 * and column memory teardown.
 */

/* clang-format off */
#include "c_orm_api_internal.h"
#include "c_orm_log.h"
#include "c_orm_ast.h"
#include "c_orm_query_builder.h"
#include "c_orm_uuid.h"
#include "c_orm_sql.h"
#include "hydrate_router.h"
#include "c_cdd/json_dom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
/* clang-format on */

/**
 * @brief Internal infallible helper to release heap-allocated column fields.
 *
 * @param meta The table metadata.
 * @param obj The structure instance to clear column allocations for.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_columns_free(const c_orm_table_meta_t *meta, void *obj) {
  size_t i;
  if (!meta || !obj)
    return C_ORM_OK;
  for (i = 0; i < meta->num_columns; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    void *field_ptr = (char *)obj + col->offset;
    if ((col->type == C_ORM_TYPE_CHAR_FIXED ||
         col->type == C_ORM_TYPE_BINARY_FIXED) &&
        col->fixed_length > 0) {
      /* Inline fixed-size array inside struct; no heap allocation to free. */
      continue;
    }
    if (col->type == C_ORM_TYPE_STRING || col->type == C_ORM_TYPE_DATE ||
        col->type == C_ORM_TYPE_TIME || col->type == C_ORM_TYPE_TIMESTAMP ||
        col->type == C_ORM_TYPE_ENUM || col->type == C_ORM_TYPE_SET ||
        col->type == C_ORM_TYPE_JSON || col->type == C_ORM_TYPE_GRAPHIC ||
        col->type == C_ORM_TYPE_VARGRAPHIC ||
        col->type == C_ORM_TYPE_CHAR_FIXED) {
      if (*(char **)field_ptr) {
        c_orm_system_free(*(char **)field_ptr);
        *(char **)field_ptr = NULL;
      }
    } else if (col->type == C_ORM_TYPE_BLOB ||
               col->type == C_ORM_TYPE_VARBINARY ||
               col->type == C_ORM_TYPE_BINARY_FIXED) {
      c_orm_blob_t *blob_ptr = (c_orm_blob_t *)field_ptr;
      if (blob_ptr->data) {
        c_orm_system_free(blob_ptr->data);
        blob_ptr->data = NULL;
        blob_ptr->size = 0;
      }
    } else if (col->type == C_ORM_TYPE_POLYGON) {
      c_orm_polygon_t *poly = (c_orm_polygon_t *)field_ptr;
      if (poly->points) {
        c_orm_system_free(poly->points);
        poly->points = NULL;
        poly->num_points = 0;
      }
    } else if (col->type == C_ORM_TYPE_POINT) {
      /* Inline c_orm_point_t struct; no heap allocation to free. */
    } else if (col->is_nullable) {
      if (*(void **)field_ptr) {
        c_orm_system_free(*(void **)field_ptr);
        *(void **)field_ptr = NULL;
      }
    }
  }
  return C_ORM_OK;
}

/**
 * @brief Free dynamically allocated column memory in an object.
 *
 * @param meta The table metadata.
 * @param obj The structure instance to free column allocations for.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_free_columns(const c_orm_table_meta_t *meta,
                                              void *obj) {
  return c_orm_columns_free(meta, obj);
}

/**
 * @brief Hydrate a struct from a row in a query, starting at a specific column
 index.
  *
  * @param db Database connection.
  * @param query Prepared and optionally bound query.
  * @param meta Table metadata.
  * @param out_struct Pointer to an already allocated struct to hydrate.
  * @param start_col The column index to start reading from.
  * @return C_ORM_OK on success.
  */
C_ORM_EXPORT c_orm_error_t c_orm_hydrate_row_from(
    c_orm_db_t *db, c_orm_query_t *query, const c_orm_table_meta_t *meta,
    void *out_struct, size_t start_col) {
  c_orm_error_t rc;

  size_t i;

  LOG_DEBUG("c_orm_hydrate_row_from: entry");
  if (!db || !query || !meta || !out_struct) {
    LOG_DEBUG("c_orm_hydrate_row_from: exit");
    return C_ORM_ERROR_MEMORY;
  }
  for (i = 0; i < meta->num_columns; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    void *field_ptr = (char *)out_struct + col->offset;
    int is_null = 0;
    size_t col_idx = start_col + i;

    rc = db->vtable->is_null(query, (int)col_idx, &is_null);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_hydrate_row_from: exit");
      goto error_out;
    }

    if (is_null) {
      if (!col->is_nullable) {
        /* This is actually a constraint violation */
        {
          rc = C_ORM_ERROR_TYPE_MISMATCH;
          LOG_DEBUG("c_orm_hydrate_row_from: exit");
          goto error_out;
        }
      }
      /* If it's nullable primitive, we need to set the pointer to NULL.
         For string, set char* to NULL. */
      switch (col->type) {
      case C_ORM_TYPE_CHAR_FIXED:
        if (col->fixed_length > 0) {
          memset(field_ptr, 0, col->fixed_length + 1);
        } else {
          if (*(char **)field_ptr)
            c_orm_system_free(*(char **)field_ptr);
          *(char **)field_ptr = NULL;
        }
        break;
      case C_ORM_TYPE_BINARY_FIXED:
        if (col->fixed_length > 0) {
          memset(field_ptr, 0, col->fixed_length);
        } else {
          c_orm_blob_t *bf = (c_orm_blob_t *)field_ptr;
          if (bf->data)
            c_orm_system_free(bf->data);
          bf->data = NULL;
          bf->size = 0;
        }
        break;
      case C_ORM_TYPE_STRING:
      case C_ORM_TYPE_JSON:
      case C_ORM_TYPE_SET:
      case C_ORM_TYPE_ENUM:
      case C_ORM_TYPE_TIMESTAMP:
      case C_ORM_TYPE_DATE:
      case C_ORM_TYPE_TIME:
      case C_ORM_TYPE_GRAPHIC:
      case C_ORM_TYPE_VARGRAPHIC:
        if (*(char **)field_ptr)
          c_orm_system_free(*(char **)field_ptr);
        *(char **)field_ptr = NULL;
        break;
      case C_ORM_TYPE_BLOB:
      case C_ORM_TYPE_VARBINARY: {
        c_orm_blob_t *b = (c_orm_blob_t *)field_ptr;
        if (b->data)
          c_orm_system_free(b->data);
        b->data = NULL;
        b->size = 0;
        break;
      }
      case C_ORM_TYPE_POINT:
        memset(field_ptr, 0, sizeof(c_orm_point_t));
        break;
      case C_ORM_TYPE_POLYGON: {
        c_orm_polygon_t *poly = (c_orm_polygon_t *)field_ptr;
        if (poly->points)
          c_orm_system_free(poly->points);
        poly->points = NULL;
        poly->num_points = 0;
        break;
      }
      default:
        if (*(void **)field_ptr)
          c_orm_system_free(*(void **)field_ptr);
        *(void **)field_ptr = NULL;
        break;
      }
      continue;
    }

    switch (col->type) {
    case C_ORM_TYPE_INT32: {
      int32_t val = 0;
      rc = db->vtable->get_int32(query, (int)col_idx, &val);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }
      if (col->is_nullable) {
        int32_t *ptr = NULL;
        rc = c_orm_system_malloc(sizeof(int32_t), (void **)&ptr);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_hydrate_row_from: OOM");
          goto error_out;
        }
        *ptr = val;
        *(int32_t **)field_ptr = ptr;
      } else {
        *(int32_t *)field_ptr = val;
      }
      break;
    }
    case C_ORM_TYPE_BOOL: {
      int32_t val = 0;
      rc = db->vtable->get_int32(query, (int)col_idx, &val);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }
      if (col->is_nullable) {
        bool *ptr = NULL;
        rc = c_orm_system_malloc(sizeof(bool), (void **)&ptr);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_hydrate_row_from: OOM");
          goto error_out;
        }
        *ptr = (bool)(val != 0 ? 1 : 0);
        *(bool **)field_ptr = ptr;
      } else {
        *(unsigned char *)field_ptr = (unsigned char)(val != 0 ? 1 : 0);
      }
      break;
    }
    case C_ORM_TYPE_INT64: {
      int64_t val = 0;
      rc = db->vtable->get_int64(query, (int)col_idx, &val);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }
      if (col->is_nullable) {
        int64_t *ptr = NULL;
        rc = c_orm_system_malloc(sizeof(int64_t), (void **)&ptr);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_hydrate_row_from: OOM");
          goto error_out;
        }
        *ptr = val;
        *(int64_t **)field_ptr = ptr;
      } else {
        *(int64_t *)field_ptr = val;
      }
      break;
    }
    case C_ORM_TYPE_FLOAT:
    case C_ORM_TYPE_DOUBLE: {
      double val = 0.0;
      rc = db->vtable->get_double(query, (int)col_idx, &val);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }
      if (col->is_nullable) {
        if (col->type == C_ORM_TYPE_FLOAT) {
          float *ptr = NULL;
          rc = c_orm_system_malloc(sizeof(float), (void **)&ptr);
          if (rc != C_ORM_OK) {
            LOG_DEBUG("c_orm_hydrate_row_from: OOM");
            goto error_out;
          }
          *ptr = (float)val;
          *(float **)field_ptr = ptr;
        } else {
          double *ptr = NULL;
          rc = c_orm_system_malloc(sizeof(double), (void **)&ptr);
          if (rc != C_ORM_OK) {
            LOG_DEBUG("c_orm_hydrate_row_from: OOM");
            goto error_out;
          }
          *ptr = val;
          *(double **)field_ptr = ptr;
        }
      } else {
        if (col->type == C_ORM_TYPE_FLOAT) {
          *(float *)field_ptr = (float)val;
        } else {
          *(double *)field_ptr = val;
        }
      }
      break;
    }
    case C_ORM_TYPE_DECIMAL:
    case C_ORM_TYPE_DECFLOAT: {
      c_orm_decimal_t dval;
      memset(&dval, 0, sizeof(dval));
      if (db->vtable->get_decimal) {
        rc = db->vtable->get_decimal(query, (int)col_idx, &dval);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_hydrate_row_from: decimal exit");
          goto error_out;
        }
      } else {
        const char *sval = NULL;
        rc = db->vtable->get_string(query, (int)col_idx, &sval);
        if (rc != C_ORM_OK) {
          goto error_out;
        }
        if (sval) {
          rc = c_orm_decimal_from_str(sval, &dval);
          if (rc != C_ORM_OK) {
            goto error_out;
          }
        } else {
          rc = c_orm_decimal_zero(col->scale, &dval);
          if (rc != C_ORM_OK) {
            goto error_out;
          }
        }
      }
      if (col->precision > 0) {
        rc = c_orm_decimal_rescale(&dval, col->precision, col->scale,
                                   C_ORM_ROUND_HALF_UP, &dval);
        if (rc != C_ORM_OK) {
          goto error_out;
        }
      }
      if (col->is_nullable) {
        c_orm_decimal_t *dptr = NULL;
        rc = c_orm_system_malloc(sizeof(c_orm_decimal_t), (void **)&dptr);
        if (rc != C_ORM_OK) {
          goto error_out;
        }
        *dptr = dval;
        *(c_orm_decimal_t **)field_ptr = dptr;
      } else {
        *(c_orm_decimal_t *)field_ptr = dval;
      }
      break;
    }
    case C_ORM_TYPE_CHAR_FIXED:
      if (col->fixed_length > 0) {
        const char *fval = NULL;
        size_t copy_n = 0;
        rc = db->vtable->get_string(query, (int)col_idx, &fval);
        if (rc != C_ORM_OK) {
          goto error_out;
        }
        memset(field_ptr, 0, col->fixed_length + 1);
        if (fval) {
          copy_n = strlen(fval);
          if (copy_n > col->fixed_length) {
            copy_n = col->fixed_length;
          }
          memcpy(field_ptr, fval, copy_n);
        }
        ((char *)field_ptr)[copy_n] = '\0';
        break;
      }
      /* fall through */
    case C_ORM_TYPE_STRING:
    case C_ORM_TYPE_DATE:
    case C_ORM_TYPE_TIME:
    case C_ORM_TYPE_TIMESTAMP:
    case C_ORM_TYPE_ENUM:
    case C_ORM_TYPE_SET:
    case C_ORM_TYPE_JSON:
    case C_ORM_TYPE_GRAPHIC:
    case C_ORM_TYPE_VARGRAPHIC: {
      const char *val;
      rc = db->vtable->get_string(query, (int)col_idx, &val);

      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }

      if (val) {
        if (col->type == C_ORM_TYPE_TIMESTAMP &&
            db->timezone.offset_minutes != 0) {
          char tz_buffer[64];
          struct tm tm_val = {0};
          int year, month, day, hour, min, sec;
          /* A real driver would pass raw timestamp objects. This string
           * approach tests dynamic mapping offsets. */
          if (C_ORM_SSCANF(val, "%d-%d-%d %d:%d:%d", &year, &month, &day, &hour,
                           &min, &sec) == 6) {
            tm_val.tm_year = year - 1900;
            tm_val.tm_mon = month - 1;
            tm_val.tm_mday = day;
            tm_val.tm_hour = hour;
            tm_val.tm_min = min;
            tm_val.tm_sec = sec;

            /* Shift back to local time by ADDING the offset when reading from
             * DB */
            tm_val.tm_min += db->timezone.offset_minutes;
            mktime(&tm_val);

            rc = C_ORM_SPRINTF(
                tz_buffer, sizeof(tz_buffer), "%04d-%02d-%02d %02d:%02d:%02d",
                tm_val.tm_year + 1900, tm_val.tm_mon + 1, tm_val.tm_mday,
                tm_val.tm_hour, tm_val.tm_min, tm_val.tm_sec);
            if (rc != C_ORM_OK) {
              goto error_out;
            }

            /* We need to re-copy tz_buffer since val is read-only */
            {
              size_t len = strlen(tz_buffer);
              *(char **)field_ptr = NULL;
              rc = c_orm_system_malloc(len + 1, (void **)field_ptr);
              if (rc != C_ORM_OK) {
                LOG_DEBUG("c_orm_hydrate_row_from: OOM");
                goto error_out;
              }
              rc = C_ORM_STRCPY(*(char **)field_ptr, len + 1, tz_buffer);
              if (rc != C_ORM_OK) {
                goto error_out;
              }
            }
            break; /* Skip the rest of string processing for this column since
                      we mapped it */
          }
        }

        if (col->is_secure &&
            db->decrypt_hook) { /* Decrypt from stored value */
          void *decrypted_data = NULL;
          size_t decrypted_size = 0;
          /* A real system reads length directly from blob API if it's blob
           * natively, but here we read string length if stored as base64 string
           */
          rc = db->decrypt_hook(val, strlen(val), db->crypto_context,
                                &decrypted_data, &decrypted_size);
          if (rc != C_ORM_OK) {
            LOG_DEBUG("c_orm_hydrate_row_from: exit");
            goto error_out;
          }
          *(char **)field_ptr = NULL;
          rc = c_orm_system_malloc(decrypted_size + 1, (void **)field_ptr);
          if (rc != C_ORM_OK) {
            c_orm_system_free(decrypted_data);
            LOG_DEBUG("c_orm_hydrate_row_from: OOM");
            goto error_out;
          }
          memcpy(*(char **)field_ptr, decrypted_data, decrypted_size);
          (*(char **)field_ptr)[decrypted_size] = '\0';
          c_orm_system_free(decrypted_data);
        } else {
          size_t len = strlen(val);
          *(char **)field_ptr = NULL;
          rc = c_orm_system_malloc(len + 1, (void **)field_ptr);
          if (rc != C_ORM_OK) {
            LOG_DEBUG("c_orm_hydrate_row_from: OOM");
            goto error_out;
          }
          rc = C_ORM_STRCPY(*(char **)field_ptr, len + 1, val);
          if (rc != C_ORM_OK) {
            goto error_out;
          }
        }
      } else {
        *(char **)field_ptr = NULL;
      }
      break;
    }
    case C_ORM_TYPE_POINT: {
      const void *val;
      size_t size;
      rc = db->vtable->get_blob(query, (int)col_idx, &val, &size);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }
      if (val && size == 21) {
        c_orm_point_t *pt = (c_orm_point_t *)field_ptr;
        const unsigned char *wkb = (const unsigned char *)val;
        memcpy(&pt->x, &wkb[5], 8);
        memcpy(&pt->y, &wkb[13], 8);
      }
      break;
    }
    case C_ORM_TYPE_POLYGON: {
      const void *val;
      size_t size;
      rc = db->vtable->get_blob(query, (int)col_idx, &val, &size);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }
      if (val && size >= 13) {
        c_orm_polygon_t *poly = (c_orm_polygon_t *)field_ptr;
        const unsigned char *wkb = (const unsigned char *)val;
        uint32_t num_points = 0;
        memcpy(&num_points, &wkb[9], 4);
        poly->num_points = num_points;
        if (num_points > 0 && size >= 13 + num_points * 16) {
          size_t j;
          poly->points = NULL;
          rc = c_orm_system_malloc(num_points * sizeof(c_orm_point_t),
                                   (void **)&poly->points);
          if (rc != C_ORM_OK) {
            LOG_DEBUG("c_orm_hydrate_row_from: OOM");
            goto error_out;
          }
          for (j = 0; j < num_points; ++j) {
            memcpy(&poly->points[j].x, &wkb[13 + j * 16], 8);
            memcpy(&poly->points[j].y, &wkb[13 + j * 16 + 8], 8);
          }
        } else {
          poly->points = NULL;
          poly->num_points = 0;
        }
      }
      break;
    }
    case C_ORM_TYPE_BINARY_FIXED:
      if (col->fixed_length > 0) {
        const void *bval = NULL;
        size_t bsize = 0;
        rc = db->vtable->get_blob(query, (int)col_idx, &bval, &bsize);
        if (rc != C_ORM_OK) {
          goto error_out;
        }
        memset(field_ptr, 0, col->fixed_length);
        if (bval && bsize > 0) {
          size_t copy_n = bsize > col->fixed_length ? col->fixed_length : bsize;
          memcpy(field_ptr, bval, copy_n);
        }
        break;
      }
      /* fall through */
    case C_ORM_TYPE_BLOB:
    case C_ORM_TYPE_VARBINARY: {
      const void *val;
      size_t size;
      rc = db->vtable->get_blob(query, (int)col_idx, &val, &size);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_row_from: exit");
        goto error_out;
      }

      if (val && size > 0) {
        c_orm_blob_t *blob_ptr = (c_orm_blob_t *)field_ptr;

        if (col->is_secure && db->decrypt_hook) {
          void *decrypted_data = NULL;
          size_t decrypted_size = 0;
          rc = db->decrypt_hook(val, size, db->crypto_context, &decrypted_data,
                                &decrypted_size);
          if (rc != C_ORM_OK) {
            LOG_DEBUG("c_orm_hydrate_row_from: exit");
            goto error_out;
          }

          blob_ptr->data = NULL;
          rc = c_orm_system_malloc(decrypted_size, &blob_ptr->data);
          if (rc != C_ORM_OK) {
            c_orm_system_free(decrypted_data);
            blob_ptr->size = 0;
            LOG_DEBUG("c_orm_hydrate_row_from: OOM");
            goto error_out;
          }
          memcpy(blob_ptr->data, decrypted_data, decrypted_size);
          blob_ptr->size = decrypted_size;
          c_orm_system_free(decrypted_data);
        } else {
          blob_ptr->data = NULL;
          rc = c_orm_system_malloc(size, &blob_ptr->data);
          if (rc != C_ORM_OK) {
            blob_ptr->size = 0;
            LOG_DEBUG("c_orm_hydrate_row_from: OOM");
            goto error_out;
          }
          memcpy(blob_ptr->data, val, size);
          blob_ptr->size = size;
        }
      } else {
        c_orm_blob_t *blob_ptr = (c_orm_blob_t *)field_ptr;
        blob_ptr->data = NULL;
        blob_ptr->size = 0;
      }
      break;
    }
    default: {
      rc = C_ORM_ERROR_TYPE_MISMATCH;
      LOG_DEBUG("c_orm_hydrate_row_from: exit");
      goto error_out;
    }
    }
  }

  if (meta->has_ttl) {
    int64_t created_at =
        *(int64_t *)(void *)((char *)out_struct + meta->created_at_offset);
    int32_t expires_in =
        *(int32_t *)(void *)((char *)out_struct + meta->expires_in_offset);
    int64_t current_time = (int64_t)time(NULL);
    if (created_at + (int64_t)expires_in < current_time) {
      if (db->expire_cb) {
        rc = db->expire_cb(db, meta, out_struct, db->expire_user_data);
        if (rc != C_ORM_OK) {
          goto error_out;
        }
      }
      rc = C_ORM_ERROR_EXPIRED;
      LOG_DEBUG("c_orm_hydrate_row_from: exit");
      goto error_out;
    }
  }

  LOG_DEBUG("c_orm_hydrate_row_from: exit");
  return C_ORM_OK;

error_out:
  c_orm_columns_free(meta, out_struct);
  return rc;
}
/**
 * @brief Checks whether a relation uses inline `(Type *data, size_t len)`
 * layout (`C_ORM_DEFINE_RELATION` sentinel `lazy_ctx_offset == (size_t)-1`).
 * @param rel Relation metadata descriptor.
 * @return 1 if inline macro layout, 0 if `Generic_Array` layout.
 */
int c_orm_api_api_calc_rel_is_inline(const c_orm_relation_meta_t *rel) {
  return (rel->lazy_ctx_offset == (size_t)-1) ? 1 : 0;
}

/**
 * @brief Resolves a relation's lazy-load context pointer into `*out_ctx`, or
 * sets `*out_ctx = NULL` when inline sentinel `(size_t)-1` is configured or
 * `lazy_ctx_offset` aliases `data_offset`.
 * @param obj Struct instance pointer.
 * @param rel Relation metadata descriptor.
 * @param out_ctx Output pointer receiving `c_orm_lazy_load_context_t *` or
 * NULL.
 * @param out_has_ctx Output flag set to 1 when `*out_ctx` is non-NULL, 0 when
 * absent.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_api_api_rel_lazy_ctx(void *obj,
                                         const c_orm_relation_meta_t *rel,
                                         c_orm_lazy_load_context_t **out_ctx,
                                         int *out_has_ctx) {
  if (rel->lazy_ctx_offset == (size_t)-1 ||
      rel->lazy_ctx_offset == rel->data_offset) {
    *out_ctx = NULL;
    *out_has_ctx = 0;
    return C_ORM_OK;
  }
  *out_ctx =
      (c_orm_lazy_load_context_t *)(void *)((char *)obj + rel->lazy_ctx_offset);
  *out_has_ctx = 1;
  return C_ORM_OK;
}

/**
 * @brief Determines whether a relation field on `obj` is currently loaded.
 * @param obj Struct instance pointer.
 * @param rel Relation metadata descriptor.
 * @return 1 if loaded, 0 otherwise.
 */
int c_orm_api_api_calc_rel_is_loaded(const void *obj,
                                     const c_orm_relation_meta_t *rel) {
  if (rel->lazy_ctx_offset == (size_t)-1 ||
      rel->lazy_ctx_offset == rel->data_offset) {
    return (*(void *const *)(const void *)((const char *)obj +
                                           rel->data_offset) != NULL)
               ? 1
               : 0;
  }
  return ((const c_orm_lazy_load_context_t
               *)(const void *)((const char *)obj + rel->lazy_ctx_offset))
                 ->is_loaded
             ? 1
             : 0;
}

/**
 * @brief Releases heap allocations for a single relation `rel` on `obj`.
 * @param obj Parent struct instance pointer.
 * @param rel Relation metadata descriptor to release.
 * @return C_ORM_OK.
 */
c_orm_error_t
c_orm_api_api_single_rel_cleanup_free(void *obj,
                                      const c_orm_relation_meta_t *rel) {
  void *target_data_ptr = (char *)obj + rel->data_offset;
  c_orm_lazy_load_context_t *ctx = NULL;
  int has_ctx = 0;
  int is_inline = c_orm_api_api_calc_rel_is_inline(rel);
  c_orm_error_t rc = c_orm_api_api_rel_lazy_ctx(obj, rel, &ctx, &has_ctx);

  if (c_orm_api_api_calc_rel_is_loaded(obj, rel) && rel->target_meta) {
    switch (rel->type) {
    case C_ORM_RELATION_ONE_TO_ONE:
    case C_ORM_RELATION_BELONGS_TO: {
      void *ptr = *(void **)target_data_ptr;
      if (ptr) {
        c_orm_relations_free(rel->target_meta, ptr);
        c_orm_columns_free(rel->target_meta, ptr);
        c_orm_system_free(ptr);
        *(void **)target_data_ptr = NULL;
      }
      break;
    }
    default: {
      if (!is_inline) {
        struct Generic_Array *arr = (struct Generic_Array *)target_data_ptr;
        if (arr->data) {
          size_t j;
          for (j = 0; j < arr->length; j++) {
            void *child =
                (char *)arr->data + (j * rel->target_meta->struct_size);
            c_orm_relations_free(rel->target_meta, child);
            c_orm_columns_free(rel->target_meta, child);
          }
          c_orm_system_free(arr->data);
          arr->data = NULL;
          arr->length = 0;
          arr->capacity = 0;
        }
      } else {
        void *inline_data = *(void **)target_data_ptr;
        size_t *inline_len =
            (size_t *)(void *)((char *)obj + rel->target_array_len_offset);
        size_t j;
        for (j = 0; j < *inline_len; j++) {
          void *child =
              (char *)inline_data + (j * rel->target_meta->struct_size);
          c_orm_relations_free(rel->target_meta, child);
          c_orm_columns_free(rel->target_meta, child);
        }
        c_orm_system_free(inline_data);
        *(void **)target_data_ptr = NULL;
        *inline_len = 0;
      }
      break;
    }
    }
    if (has_ctx) {
      ctx->is_loaded = 0;
    }
  }
  return rc;
}

/**
 * @brief Finalizes a cached statement on an error cleanup path.
 * @param db Database connection.
 * @param query Cached prepared query handle.
 * @return Result of `c_orm_finalize_cached`.
 */
static c_orm_error_t api_cached_stmt_cleanup_free(c_orm_db_t *db,
                                                  c_orm_query_t *query) {
  return c_orm_finalize_cached(db, query);
}

/**
 * @brief Releases both loaded relations and column heap allocations on `obj`.
 * @param meta Table metadata.
 * @param obj Struct instance to clean up.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_api_api_row_cleanup_free(const c_orm_table_meta_t *meta,
                                             void *obj) {
  c_orm_relations_free(meta, obj);
  return c_orm_columns_free(meta, obj);
}

/**
 * @brief Hydrate a single record from a prepared query into the struct.
 *
 * @param db Database connection.
 * @param query Prepared and optionally bound query.
 * @param meta Table metadata.
 * @param out_struct Pointer to an already allocated struct to hydrate.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_hydrate_row(c_orm_db_t *db,
                                             c_orm_query_t *query,
                                             const c_orm_table_meta_t *meta,
                                             void *out_struct) {
  c_orm_error_t rc;
  int col_count = 0;
  int i;
  void *cached_row = NULL;

  LOG_DEBUG("c_orm_hydrate_row: entry");
  rc = c_orm_hydrate_row_from(db, query, meta, out_struct, 0);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_hydrate_row: exit");
    return rc;
  }

  /* Dynamic nested hydration for prefix columns (e.g. "company_id") */
  if (db->vtable->get_column_count && db->vtable->get_column_name) {
    int had_prefix_nested = 0;
    rc = db->vtable->get_column_count(query, &col_count);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    for (i = (int)meta->num_columns; i < col_count; i++) {
      const char *col_name = NULL;
      rc = db->vtable->get_column_name(query, i, &col_name);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      if (col_name) {
        size_t rel_idx;
        for (rel_idx = 0; rel_idx < meta->num_relations; rel_idx++) {
          const c_orm_relation_meta_t *rel = &meta->relations[rel_idx];
          size_t prefix_len = strlen(rel->field_name);
          if (strncmp(col_name, rel->field_name, prefix_len) == 0 &&
              col_name[prefix_len] == '_') {
            const char *target_col_name = col_name + prefix_len + 1;
            size_t tc;
            for (tc = 0; tc < rel->target_meta->num_columns; tc++) {
              if (strcmp(rel->target_meta->columns[tc].name, target_col_name) ==
                  0) {
                /* We found a match! Initialize proxy if needed and hydrate */
                c_orm_lazy_load_context_t *ctx = NULL;
                int has_ctx = 0;
                void *target_data_ptr = (char *)out_struct + rel->data_offset;
                rc =
                    c_orm_api_api_rel_lazy_ctx(out_struct, rel, &ctx, &has_ctx);

                if (rel->type == C_ORM_RELATION_ONE_TO_ONE ||
                    rel->type == C_ORM_RELATION_BELONGS_TO) {
                  void *nested_struct = *(void **)target_data_ptr;
                  int is_null = 0;

                  if (!nested_struct) {
                    /* Check if this prefix column itself is null first to
                     * avoid instantiating empty structs */
                    rc = db->vtable->is_null(query, i, &is_null);
                    if (rc != C_ORM_OK) {
                      goto cleanup;
                    }
                    if (!is_null) {
                      rc = c_orm_system_calloc(1, rel->target_meta->struct_size,
                                               &nested_struct);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      *(void **)target_data_ptr = nested_struct;
                      had_prefix_nested = 1;
                      if (has_ctx) {
                        ctx->is_loaded = 1;
                      }
                    }
                  }

                  if (nested_struct) {
                    const c_orm_column_meta_t *tcol =
                        &rel->target_meta->columns[tc];
                    void *field_ptr = (char *)nested_struct + tcol->offset;

                    switch (tcol->type) {
                    case C_ORM_TYPE_INT32: {
                      rc =
                          db->vtable->get_int32(query, i, (int32_t *)field_ptr);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      break;
                    }
                    case C_ORM_TYPE_INT64: {
                      rc =
                          db->vtable->get_int64(query, i, (int64_t *)field_ptr);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      break;
                    }
                    case C_ORM_TYPE_FLOAT: {
                      double fval = 0.0;
                      rc = db->vtable->get_double(query, i, &fval);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      *(float *)field_ptr = (float)fval;
                      break;
                    }
                    case C_ORM_TYPE_DOUBLE: {
                      rc =
                          db->vtable->get_double(query, i, (double *)field_ptr);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      break;
                    }
                    case C_ORM_TYPE_DECIMAL:
                    case C_ORM_TYPE_DECFLOAT: {
                      if (db->vtable->get_decimal) {
                        rc = db->vtable->get_decimal(
                            query, i, (c_orm_decimal_t *)field_ptr);
                        if (rc != C_ORM_OK) {
                          goto cleanup;
                        }
                      }
                      break;
                    }
                    case C_ORM_TYPE_STRING: {
                      const char *str_val = NULL;
                      rc = db->vtable->get_string(query, i, &str_val);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      if (str_val) {
                        char **dst = (char **)field_ptr;
                        c_orm_system_free(*dst);
                        *dst = NULL;
                        rc = c_orm_system_malloc(strlen(str_val) + 1,
                                                 (void **)dst);
                        if (rc != C_ORM_OK) {
                          goto cleanup;
                        }
                        rc = C_ORM_STRCPY(*dst, strlen(str_val) + 1, str_val);
                        if (rc != C_ORM_OK) {
                          goto cleanup;
                        }
                      }
                      break;
                    }
                    case C_ORM_TYPE_BLOB: {
                      const void *blob_val = NULL;
                      size_t blob_size = 0;
                      rc =
                          db->vtable->get_blob(query, i, &blob_val, &blob_size);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      break;
                    }
                    case C_ORM_TYPE_BOOL: {
                      int32_t bool_val = 0;
                      rc = db->vtable->get_int32(query, i, &bool_val);
                      if (rc != C_ORM_OK) {
                        goto cleanup;
                      }
                      *(unsigned char *)field_ptr =
                          (unsigned char)(bool_val != 0 ? 1 : 0);
                      break;
                    }
                    default:
                      break;
                    }
                  }
                }
                break;
              }
            }
          }
        }
      }
    }
    if (had_prefix_nested) {
      size_t rel_i;
      for (rel_i = 0; rel_i < meta->num_relations; rel_i++) {
        const c_orm_relation_meta_t *rel = &meta->relations[rel_i];
        if (rel->type == C_ORM_RELATION_ONE_TO_ONE ||
            rel->type == C_ORM_RELATION_BELONGS_TO) {
          void **slot =
              (void **)(void *)((char *)out_struct + rel->data_offset);
          void *nested_struct = *slot;
          if (nested_struct) {
            void *cached_nested = NULL;
            rc = c_orm_hydrate_cache_row(db, rel->target_meta, nested_struct,
                                         &cached_nested);
            if (rc != C_ORM_OK) {
              goto cleanup;
            }
            if (cached_nested != nested_struct) {
              c_orm_columns_free(rel->target_meta, nested_struct);
              c_orm_system_free(nested_struct);
            }
            *slot = cached_nested;
          }
        }
      }
    }
  }

  rc = c_orm_hydrate_cache_row(db, meta, out_struct, &cached_row);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  LOG_DEBUG("c_orm_hydrate_row: exit");
  return C_ORM_OK;

cleanup:
  c_orm_api_api_row_cleanup_free(meta, out_struct);
  return rc;
}

/**
 * @brief Releases all elements and the data buffer of a `Generic_Array`.
 * @param meta Table metadata for elements.
 * @param arr Array container to clean up and reset.
 * @return C_ORM_OK.
 */
c_orm_error_t c_orm_api_api_array_cleanup_free(const c_orm_table_meta_t *meta,
                                               struct Generic_Array *arr) {
  size_t j;
  for (j = 0; j < arr->length; ++j) {
    c_orm_api_api_row_cleanup_free(meta,
                                   (char *)arr->data + (j * meta->struct_size));
  }
  c_orm_system_free(arr->data);
  arr->data = NULL;
  arr->length = 0;
  arr->capacity = 0;
  return C_ORM_OK;
}

/**
 * @brief Find all records.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param out_array Pointer to the generic Array struct. Data will be allocated
 * dynamically.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_find_all(c_orm_db_t *db,
                                          const c_orm_table_meta_t *meta,
                                          void *out_array) {
  c_orm_error_t rc;

  c_orm_query_t *query;

  LOG_DEBUG("c_orm_find_all: entry");
  if (!db || !meta || !out_array) {
    LOG_DEBUG("c_orm_find_all: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_find_all: exit");
    return rc;
  }

  rc = c_orm_prepare_cached(db, meta->query_select_all, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_find_all: exit");
    return rc;
  }

  rc = c_orm_hydrate_all(db, query, meta, out_array);
  if (rc != C_ORM_OK) {
    api_cached_stmt_cleanup_free(db, query);
    return rc;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    c_orm_api_api_array_cleanup_free(meta, (struct Generic_Array *)out_array);
  }
  LOG_DEBUG("c_orm_find_all: exit");
  return rc;
}

/**
 * @brief Hydrate an array from an already prepared and optionally bound query.
 *
 * @param db Database connection.
 * @param query Prepared and optionally bound query.
 * @param meta Table metadata.
 * @param out_array Pointer to the generic Array struct.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_hydrate_all(c_orm_db_t *db,
                                             c_orm_query_t *query,
                                             const c_orm_table_meta_t *meta,
                                             void *out_array) {
  c_orm_error_t rc;

  int has_row;
  struct Generic_Array *arr;
  size_t count;
  size_t cap;
  void *data;

  LOG_DEBUG("c_orm_hydrate_all: entry");
  if (!db || !query || !meta || !out_array) {
    LOG_DEBUG("c_orm_hydrate_all: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_hydrate_all: exit");
    return rc;
  }

  arr = (struct Generic_Array *)out_array;
  count = 0;
  cap = arr->capacity;
  data = arr->data;

  for (;;) {
    rc = db->vtable->step(query, &has_row);
    if (rc != C_ORM_OK) {
      {
        LOG_DEBUG("c_orm_hydrate_all: exit");
        goto error_out;
      }
    }
    if (!has_row)
      break;

    if (count >= cap) {
      size_t new_cap = cap == 0 ? 16 : cap * 2;
      void *new_data = NULL;
      rc = c_orm_system_realloc(data, new_cap * meta->struct_size, &new_data);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_hydrate_all: OOM");
        goto error_out;
      }
      /* Step 47: Initialize structure fully including child arrays/relations to
       * 0 */
      memset((char *)new_data + (cap * meta->struct_size), 0,
             (new_cap - cap) * meta->struct_size);
      data = new_data;
      cap = new_cap;
    }

    /* Hydrate into data[count] */
    rc = c_orm_hydrate_row(db, query, meta,
                           (char *)data + (count * meta->struct_size));
    if (rc != C_ORM_OK) {
      if (rc == C_ORM_ERROR_EXPIRED) {
        continue;
      }
      LOG_DEBUG("c_orm_hydrate_all: exit");
      goto error_out;
    }
    count++;
  }

  arr->data = data;
  arr->capacity = cap;
  arr->length = count;

  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_hydrate_all: exit");
    return rc;
  error_out:
    if (data) {
      size_t j;
      for (j = 0; j <= count && j < cap; j++) {
        c_orm_columns_free(meta, (char *)data + (j * meta->struct_size));
        c_orm_relations_free(meta, (char *)data + (j * meta->struct_size));
      }
      c_orm_system_free(data);
    }
    arr->data = NULL;
    arr->length = 0;
    arr->capacity = 0;
    return rc;
  }
}
/**
 * @brief Implement row caching in c_orm_identity_map_t during hydration
 *
 * @param db Database connection handling hydration.
 * @param meta Table metadata for the row being cached.
 * @param hydrated_row The raw generated struct pointer just hydrated.
 * @param out_cached_row Returns the pointer to the unique instance to use
 * (aliased).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_hydrate_cache_row(c_orm_db_t *db, const c_orm_table_meta_t *meta,
                        void *hydrated_row, void **out_cached_row) {
  c_orm_error_t rc;

  size_t i;
  int32_t pk_val_int = 0;
  const char *pk_val_str = NULL;

  LOG_DEBUG("c_orm_hydrate_cache_row: entry");
  if (!db || !meta || !hydrated_row || !out_cached_row) {
    LOG_DEBUG("c_orm_hydrate_cache_row: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_hydrate_cache_row: exit");
    return rc;
  }
  if (!db->identity_map) {
    /* If no identity map is mounted to the db session, memory identity acts as
     * a passthrough */
    *out_cached_row = hydrated_row;
    {
      rc = C_ORM_OK;
      LOG_DEBUG("c_orm_hydrate_cache_row: exit");
      return rc;
    }
  }

  /* Identify Primary Key recursively if necessary */
  for (i = 0; i < meta->num_columns; i++) {
    if (meta->columns[i].is_pk) {
      void *pk_ptr = (char *)hydrated_row + meta->columns[i].offset;
      if (meta->columns[i].type == C_ORM_TYPE_INT32) {
        pk_val_int = *(int32_t *)pk_ptr;
        LOG_DEBUG("c_orm_hydrate_cache_row: exit");
        return c_orm_identity_map_get_or_set_int(
            db->identity_map, meta, pk_val_int, hydrated_row, out_cached_row);
      } else if (meta->columns[i].type == C_ORM_TYPE_STRING) {
        pk_val_str = *(const char **)pk_ptr;
        if (!pk_val_str) {
          rc = C_ORM_ERROR_TYPE_MISMATCH;
          LOG_DEBUG("c_orm_hydrate_cache_row: exit");
          return rc;
        }
        LOG_DEBUG("c_orm_hydrate_cache_row: exit");
        return c_orm_identity_map_get_or_set_str(
            db->identity_map, meta, pk_val_str, hydrated_row, out_cached_row);
      } else {
        /* Unsupported primary key mapping constraint for identity layer */
        rc = C_ORM_ERROR_UNKNOWN;
        LOG_DEBUG("c_orm_hydrate_cache_row: exit");
        return rc;
      }
    }
  }

  /* No explicit Primary Key declared, caching bypassed */
  *out_cached_row = hydrated_row;
  LOG_DEBUG("c_orm_hydrate_cache_row: exit");
  return C_ORM_OK;
}
