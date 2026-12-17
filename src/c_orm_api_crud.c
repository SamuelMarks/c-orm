/**
 * @file c_orm_api_crud.c
 * @brief Core typed column parameter binders and single-record insert/update
 * operations.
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
 * @brief Set a field to null in a struct.
 * @param meta Table metadata.
 * @param struct_ptr Pointer to the structure instance.
 * @param field_name Name of the field to set null.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_api_set_null_field(const c_orm_table_meta_t *meta,
                                       void *struct_ptr,
                                       const char *field_name) {
  c_orm_error_t rc;

  size_t i;
  LOG_DEBUG("set_null_field: entry");
  for (i = 0; i < meta->num_columns; i++) {
    if (strcmp(meta->columns[i].name, field_name) == 0) {
      void *field_ptr = (char *)struct_ptr + meta->columns[i].offset;
      if (meta->columns[i].is_nullable) {
        if (*(void **)field_ptr) {
          c_orm_system_free(*(void **)field_ptr);
          *(void **)field_ptr = NULL;
        }
      } else {
        /* Not nullable, set to 0 for primitives */
        switch (meta->columns[i].type) {
        case C_ORM_TYPE_INT32:
          *(int32_t *)field_ptr = 0;
          break;
        case C_ORM_TYPE_INT64:
          *(int64_t *)field_ptr = 0;
          break;
        case C_ORM_TYPE_FLOAT:
          *(float *)field_ptr = 0.0f;
          break;
        case C_ORM_TYPE_DOUBLE:
          *(double *)field_ptr = 0.0;
          break;
        case C_ORM_TYPE_DECIMAL:
        case C_ORM_TYPE_DECFLOAT: {
          rc = c_orm_decimal_zero(meta->columns[i].scale,
                                  (c_orm_decimal_t *)field_ptr);
          if (rc != C_ORM_OK) {
            return rc;
          }
          break;
        }
        default:
          break;
        }
      }
      LOG_DEBUG("set_null_field: exit");
      return C_ORM_OK;
    }
  }
  LOG_DEBUG("set_null_field: exit");
  return C_ORM_ERROR_NOT_FOUND;
}

/**
 * @brief Set an integer field in a struct.
 * @param meta Table metadata.
 * @param struct_ptr Pointer to the structure instance.
 * @param field_name Name of the integer field.
 * @param val Integer value to assign.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_api_set_int_field(const c_orm_table_meta_t *meta,
                                      void *struct_ptr, const char *field_name,
                                      int64_t val) {
  c_orm_error_t rc;
  size_t i;
  LOG_DEBUG("set_int_field: entry");
  for (i = 0; i < meta->num_columns; i++) {
    if (strcmp(meta->columns[i].name, field_name) == 0) {
      void *field_ptr = (char *)struct_ptr + meta->columns[i].offset;
      switch (meta->columns[i].type) {
      case C_ORM_TYPE_INT32: {
        if (meta->columns[i].is_nullable) {
          if (!*(int32_t **)field_ptr) {
            rc = c_orm_system_malloc(sizeof(int32_t), (void **)field_ptr);
            if (rc != C_ORM_OK) {
              LOG_DEBUG("set_int_field: OOM");
              return rc;
            }
          }
          **(int32_t **)field_ptr = (int32_t)val;
        } else {
          *(int32_t *)field_ptr = (int32_t)val;
        }
        break;
      }
      case C_ORM_TYPE_INT64: {
        if (meta->columns[i].is_nullable) {
          if (!*(int64_t **)field_ptr) {
            rc = c_orm_system_malloc(sizeof(int64_t), (void **)field_ptr);
            if (rc != C_ORM_OK) {
              LOG_DEBUG("set_int_field: OOM");
              return rc;
            }
          }
          **(int64_t **)field_ptr = val;
        } else {
          *(int64_t *)field_ptr = val;
        }
        break;
      }
      default:
        break;
      }
      LOG_DEBUG("set_int_field: exit");
      return C_ORM_OK;
    }
  }
  LOG_DEBUG("set_int_field: exit");
  return C_ORM_ERROR_NOT_FOUND;
}

/**
 * @brief Get an integer field from a struct.
 * @param meta Table metadata.
 * @param struct_ptr Pointer to the structure instance.
 * @param field_name Name of the integer field.
 * @param out_val Pointer to store retrieved integer.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_api_get_int_field(const c_orm_table_meta_t *meta,
                                      const void *struct_ptr,
                                      const char *field_name,
                                      int64_t *out_val) {
  c_orm_error_t rc;

  size_t i;
  LOG_DEBUG("get_int_field: entry");
  for (i = 0; i < meta->num_columns; i++) {
    if (strcmp(meta->columns[i].name, field_name) == 0) {
      const void *field_ptr =
          (const char *)struct_ptr + meta->columns[i].offset;
      if (meta->columns[i].type == C_ORM_TYPE_INT32) {
        if (meta->columns[i].is_nullable) {
          if (!*(const int32_t *const *)field_ptr) {
            rc = C_ORM_ERROR_NOT_FOUND;
            LOG_DEBUG("get_int_field: exit");
            return rc;
          }
          *out_val = **(const int32_t *const *)field_ptr;
        } else {
          *out_val = *(const int32_t *)field_ptr;
        }
      } else if (meta->columns[i].type == C_ORM_TYPE_INT64) {
        if (meta->columns[i].is_nullable) {
          if (!*(const int64_t *const *)field_ptr) {
            rc = C_ORM_ERROR_NOT_FOUND;
            LOG_DEBUG("get_int_field: exit");
            return rc;
          }
          *out_val = **(const int64_t *const *)field_ptr;
        } else {
          *out_val = *(const int64_t *)field_ptr;
        }
      } else {
        {
          rc = C_ORM_ERROR_TYPE_MISMATCH;
          LOG_DEBUG("get_int_field: exit");
          return rc;
        }
      }
      {
        rc = C_ORM_OK;
        LOG_DEBUG("get_int_field: exit");
        return rc;
      }
    }
  }
  {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("get_int_field: exit");
    return rc;
  }
}

/**
 * @brief Reads an integer field from a struct or returns 0 if absent/null.
 * @param meta Table metadata.
 * @param struct_ptr Source struct pointer.
 * @param field_name Field name to look up.
 * @return Field integer value, or 0 if not found/null.
 */
int64_t c_orm_api_api_calc_get_int_or_zero(const c_orm_table_meta_t *meta,
                                           const void *struct_ptr,
                                           const char *field_name) {
  int64_t val = 0;
  return (c_orm_api_get_int_field(meta, struct_ptr, field_name, &val) ==
          C_ORM_OK)
             ? val
             : 0;
}

/**
 * @brief Allocates and populates a 37-byte UUIDv4 string if heap allocation
 * succeeds.
 * @param out_uuid Output pointer receiving the allocated UUID string.
 * @return C_ORM_OK on success, or error code on allocation/UUID failure.
 */
static c_orm_error_t api_try_alloc_uuid(char **out_uuid) {
  c_orm_error_t rc;
  *out_uuid = NULL;
  rc = c_orm_system_malloc(37, (void **)out_uuid);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_uuid_v4(*out_uuid);
  if (rc != C_ORM_OK) {
    c_orm_system_free(*out_uuid);
    *out_uuid = NULL;
    return rc;
  }
  return C_ORM_OK;
}

/**
 * @brief Binds a single struct column value into a prepared statement.
 *
 * @param db Database connection.
 * @param query Prepared statement handle.
 * @param col Column metadata descriptor.
 * @param in_struct Source struct instance.
 * @param bind_idx In/out 1-based parameter index, incremented on success.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_api_bind_single_col(c_orm_db_t *db, c_orm_query_t *query,
                                        const c_orm_column_meta_t *col,
                                        const void *in_struct, int *bind_idx) {
  c_orm_error_t rc;
  const void *field_ptr = (const char *)in_struct + col->offset;

  if (col->type == C_ORM_TYPE_CHAR_FIXED && col->fixed_length > 0) {
    return db->vtable->bind_string(query, (*bind_idx)++,
                                   (const char *)field_ptr);
  }

  if (col->type == C_ORM_TYPE_BINARY_FIXED && col->fixed_length > 0) {
    return db->vtable->bind_blob(query, (*bind_idx)++, field_ptr,
                                 col->fixed_length);
  }

  if (col->type == C_ORM_TYPE_STRING || col->type == C_ORM_TYPE_DATE ||
      col->type == C_ORM_TYPE_TIME || col->type == C_ORM_TYPE_TIMESTAMP ||
      col->type == C_ORM_TYPE_ENUM || col->type == C_ORM_TYPE_SET ||
      col->type == C_ORM_TYPE_JSON || col->type == C_ORM_TYPE_GRAPHIC ||
      col->type == C_ORM_TYPE_VARGRAPHIC ||
      col->type == C_ORM_TYPE_CHAR_FIXED) {
    const char *str_val = *(const char *const *)field_ptr;
    const char *orig_str_val = str_val;
    char *new_uuid = NULL;
    char tz_buffer[64];

    if (col->is_pk && col->type == C_ORM_TYPE_STRING &&
        (!str_val || str_val[0] == '\0')) {
      if (api_try_alloc_uuid(&new_uuid) == C_ORM_OK) {
        *(char **)(size_t)field_ptr = new_uuid;
        str_val = new_uuid;
      }
    }

    if (!str_val) {
      return db->vtable->bind_null(query, (*bind_idx)++);
    }

    if (col->type == C_ORM_TYPE_TIMESTAMP && db->timezone.offset_minutes != 0) {
      struct tm tm_val = {0};
      int year, month, day, hour, min, sec;
      if (C_ORM_SSCANF(str_val, "%d-%d-%d %d:%d:%d", &year, &month, &day, &hour,
                       &min, &sec) == 6) {
        tm_val.tm_year = year - 1900;
        tm_val.tm_mon = month - 1;
        tm_val.tm_mday = day;
        tm_val.tm_hour = hour;
        tm_val.tm_min = min;
        tm_val.tm_sec = sec;
        tm_val.tm_min -= db->timezone.offset_minutes;
        mktime(&tm_val);
        rc = C_ORM_SPRINTF(
            tz_buffer, sizeof(tz_buffer), "%04d-%02d-%02d %02d:%02d:%02d",
            tm_val.tm_year + 1900, tm_val.tm_mon + 1, tm_val.tm_mday,
            tm_val.tm_hour, tm_val.tm_min, tm_val.tm_sec);
        if (rc != C_ORM_OK) {
          return rc;
        }
        str_val = tz_buffer;
      }
    }

    if (col->is_secure && db->encrypt_hook) {
      void *encrypted_data = NULL;
      size_t encrypted_size = 0;
      rc = db->encrypt_hook(str_val, strlen(str_val), db->crypto_context,
                            &encrypted_data, &encrypted_size);
      if (rc == C_ORM_OK) {
        rc = db->vtable->bind_blob(query, (*bind_idx)++, encrypted_data,
                                   encrypted_size);
        c_orm_system_free(encrypted_data);
      }
    } else {
      rc = db->vtable->bind_string(query, (*bind_idx)++, str_val);
    }
    if (((rc != C_ORM_OK) * (new_uuid != NULL)) != 0) {
      c_orm_system_free(new_uuid);
      *(const char **)(size_t)field_ptr = orig_str_val;
    }
    return rc;
  }

  if (col->type == C_ORM_TYPE_BLOB || col->type == C_ORM_TYPE_VARBINARY ||
      col->type == C_ORM_TYPE_BINARY_FIXED) {
    const c_orm_blob_t *blob_val = (const c_orm_blob_t *)field_ptr;
    if (!blob_val->data || blob_val->size == 0) {
      return db->vtable->bind_null(query, (*bind_idx)++);
    }
    if (col->is_secure && db->encrypt_hook) {
      void *encrypted_data = NULL;
      size_t encrypted_size = 0;
      rc = db->encrypt_hook(blob_val->data, blob_val->size, db->crypto_context,
                            &encrypted_data, &encrypted_size);
      if (rc != C_ORM_OK) {
        return rc;
      }
      rc = db->vtable->bind_blob(query, (*bind_idx)++, encrypted_data,
                                 encrypted_size);
      c_orm_system_free(encrypted_data);
      return rc;
    }
    return db->vtable->bind_blob(query, (*bind_idx)++, blob_val->data,
                                 blob_val->size);
  }

  if (col->is_nullable && col->type != C_ORM_TYPE_POINT &&
      col->type != C_ORM_TYPE_POLYGON) {
    const void *ptr_val = *(const void *const *)field_ptr;
    if (!ptr_val) {
      return db->vtable->bind_null(query, (*bind_idx)++);
    }
    field_ptr = ptr_val;
  }

  switch (col->type) {
  case C_ORM_TYPE_INT32: {
    return db->vtable->bind_int32(query, (*bind_idx)++,
                                  *(const int32_t *)field_ptr);
  }
  case C_ORM_TYPE_BOOL: {
    return db->vtable->bind_int32(query, (*bind_idx)++,
                                  (*(const unsigned char *)field_ptr) ? 1 : 0);
  }
  case C_ORM_TYPE_INT64: {
    return db->vtable->bind_int64(query, (*bind_idx)++,
                                  *(const int64_t *)field_ptr);
  }
  case C_ORM_TYPE_FLOAT: {
    return db->vtable->bind_double(query, (*bind_idx)++,
                                   (double)*(const float *)field_ptr);
  }
  case C_ORM_TYPE_DOUBLE: {
    return db->vtable->bind_double(query, (*bind_idx)++,
                                   *(const double *)field_ptr);
  }
  case C_ORM_TYPE_DECIMAL:
  case C_ORM_TYPE_DECFLOAT: {
    const c_orm_decimal_t *dptr = (const c_orm_decimal_t *)field_ptr;
    c_orm_decimal_t aligned;
    if (col->precision > 0) {
      rc = c_orm_decimal_rescale(dptr, col->precision, col->scale,
                                 C_ORM_ROUND_HALF_UP, &aligned);
      if (rc != C_ORM_OK) {
        return rc;
      }
      dptr = &aligned;
    }
    if (db->vtable->bind_decimal) {
      return db->vtable->bind_decimal(query, (*bind_idx)++, dptr);
    } else {
      char dbuf[64];
      rc = c_orm_decimal_to_str(dptr, dbuf, sizeof(dbuf), NULL);
      if (rc != C_ORM_OK) {
        return rc;
      }
      return db->vtable->bind_string(query, (*bind_idx)++, dbuf);
    }
  }
  case C_ORM_TYPE_POINT: {
    const c_orm_point_t *pt = (const c_orm_point_t *)field_ptr;
    unsigned char wkb[21];
    wkb[0] = 1;
    wkb[1] = 1;
    wkb[2] = 0;
    wkb[3] = 0;
    wkb[4] = 0;
    memcpy(&wkb[5], &pt->x, 8);
    memcpy(&wkb[13], &pt->y, 8);
    return db->vtable->bind_blob(query, (*bind_idx)++, wkb, 21);
  }
  case C_ORM_TYPE_POLYGON: {
    const c_orm_polygon_t *poly = (const c_orm_polygon_t *)field_ptr;
    size_t size = 1 + 4 + 4 + 4 + (poly->num_points * 16);
    unsigned char *wkb = NULL;
    rc = c_orm_system_malloc(size, (void **)&wkb);
    if (rc != C_ORM_OK) {
      return rc;
    }
    wkb[0] = 1;
    wkb[1] = 3;
    wkb[2] = 0;
    wkb[3] = 0;
    wkb[4] = 0;
    wkb[5] = 1;
    wkb[6] = 0;
    wkb[7] = 0;
    wkb[8] = 0;
    {
      uint32_t pts = (uint32_t)poly->num_points;
      size_t offset = 13;
      size_t p;
      memcpy(&wkb[9], &pts, 4);
      for (p = 0; p < poly->num_points; p++) {
        memcpy(&wkb[offset], &poly->points[p].x, 8);
        offset += 8;
        memcpy(&wkb[offset], &poly->points[p].y, 8);
        offset += 8;
      }
    }
    rc = db->vtable->bind_blob(query, (*bind_idx)++, wkb, size);
    c_orm_system_free(wkb);
    return rc;
  }
  default: {
    return C_ORM_ERROR_TYPE_MISMATCH;
  }
  }
}

/**
 * @brief Binds all columns of a struct into a prepared statement.
 *
 * @param db Database connection.
 * @param query Prepared statement handle.
 * @param meta Table metadata.
 * @param in_struct Source struct instance.
 * @param skip_pk Non-zero to skip primary key column.
 * @param bind_idx Pointer to current bind index (1-based), updated on exit.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_api_bind_row(c_orm_db_t *db, c_orm_query_t *query,
                                 const c_orm_table_meta_t *meta,
                                 const void *in_struct, int skip_pk,
                                 int *bind_idx) {
  c_orm_error_t rc;
  size_t i;

  for (i = 0; i < meta->num_columns; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    if (skip_pk && col->is_pk) {
      continue;
    }
    rc = c_orm_api_bind_single_col(db, query, col, in_struct, bind_idx);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("bind_row: exit");
      return rc;
    }
  }
  LOG_DEBUG("bind_row: exit");
  return C_ORM_OK;
}
/**
 * @brief Insert a new record into the database.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Pointer to the struct containing data to insert.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_insert(c_orm_db_t *db,
                                        const c_orm_table_meta_t *meta,
                                        const void *in_struct) {
  c_orm_error_t rc;

  c_orm_query_t *query;
  int has_row;
  size_t i;
  int bind_idx = 1;

  LOG_DEBUG("c_orm_insert: entry");
  if (!db || !meta || !in_struct) {
    LOG_DEBUG("c_orm_insert: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_insert: exit");
    return rc;
  }

  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_insert: exit");
    return rc;
  }

  db->active_hook_meta = meta;
  if (meta->hooks[C_ORM_HOOK_BEFORE_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_insert: exit");
      return rc;
    }
  }
  if (meta->hooks[C_ORM_HOOK_BEFORE_INSERT]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_INSERT]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_insert: exit");
      return rc;
    }
  }

  /* BELONGS_TO: Insert children first, get their PK, assign to parent's FK */
  for (i = 0; i < meta->num_relations; i++) {
    const c_orm_relation_meta_t *rel = &meta->relations[i];
    if (rel->target_meta && rel->type == C_ORM_RELATION_BELONGS_TO) {
      const void *context_ptr = (const char *)in_struct + rel->struct_offset;
      const void *target_data_ptr =
          (const char *)context_ptr + (rel->data_offset - rel->struct_offset);
      void *nested_ptr = *(void *const *)target_data_ptr;
      if (nested_ptr) {
        int64_t new_id = 0;
        int got_lid = 0;
        rc = c_orm_insert(db, rel->target_meta, nested_ptr);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_insert: exit");
          return rc;
        }
        if (db->vtable->get_last_insert_rowid) {
          c_orm_error_t lid_err =
              db->vtable->get_last_insert_rowid(db, &new_id);
          if (lid_err != C_ORM_OK) {
            if (lid_err == C_ORM_ERROR_MEMORY) {
              return lid_err;
            }
          } else if (new_id > 0) {
            got_lid = 1;
          }
        }
        if (got_lid) {
          rc = c_orm_api_set_int_field(meta, (void *)(size_t)in_struct,
                                       rel->local_key, new_id);
          if (rc != C_ORM_OK)
            return rc;
          rc = c_orm_api_set_int_field(rel->target_meta, nested_ptr,
                                       rel->foreign_key, new_id);
          if (rc != C_ORM_OK)
            return rc;
        } else {
          new_id = c_orm_api_api_calc_get_int_or_zero(
              rel->target_meta, nested_ptr, rel->foreign_key);
          if (new_id > 0) {
            rc = c_orm_api_set_int_field(meta, (void *)(size_t)in_struct,
                                         rel->local_key, new_id);
            if (rc != C_ORM_OK)
              return rc;
          }
        }
      } else {
        /* Validate required BelongsTo */
        size_t j;
        for (j = 0; j < meta->num_columns; ++j) {
          if (strcmp(meta->columns[j].name, rel->local_key) == 0) {
            if (!meta->columns[j].is_nullable) {
              int64_t existing_fk = c_orm_api_api_calc_get_int_or_zero(
                  meta, in_struct, rel->local_key);
              if (existing_fk == 0) {
                LOG_DEBUG("c_orm_insert: exit");
                return C_ORM_ERROR_VALIDATION;
              } else {
                int exists = 0;
                c_orm_error_t exists_err = c_orm_exists_int32(
                    db, rel->target_meta, (int32_t)existing_fk, &exists);
                if (exists_err != C_ORM_OK)
                  return exists_err;

                if (!exists) {
                  LOG_DEBUG("c_orm_insert: exit");
                  return C_ORM_ERROR_VALIDATION;
                }
              }
            } else {
              int64_t existing_fk = c_orm_api_api_calc_get_int_or_zero(
                  meta, in_struct, rel->local_key);
              if (existing_fk != 0) {
                int exists = 0;
                c_orm_error_t exists_err = c_orm_exists_int32(
                    db, rel->target_meta, (int32_t)existing_fk, &exists);
                if (exists_err != C_ORM_OK)
                  return exists_err;

                if (!exists) {
                  LOG_DEBUG("c_orm_insert: exit");
                  return C_ORM_ERROR_VALIDATION;
                }
              }
            }
            break;
          }
        }
      }
    }
  }

  {
    int db2_auto_pk = 0;
    size_t pk_idx = 0;
    size_t pk_total = 0;

    if (db->driver_name && strcmp(db->driver_name, "db2") == 0) {
      for (i = 0; i < meta->num_columns; ++i) {
        if (meta->columns[i].is_pk) {
          pk_total++;
          pk_idx = i;
        }
      }
      if (pk_total == 1 && !meta->columns[pk_idx].is_nullable &&
          (meta->columns[pk_idx].type == C_ORM_TYPE_INT32 ||
           meta->columns[pk_idx].type == C_ORM_TYPE_INT64)) {
        if (c_orm_api_api_calc_get_int_or_zero(
                meta, in_struct, meta->columns[pk_idx].name) == 0) {
          db2_auto_pk = 1;
        }
      }
    }

    if (db2_auto_pk) {
      c_orm_string_builder_t *sb_ft = NULL;
      const char *ft_sql = NULL;
      size_t non_pk = 0;
      size_t k = 0;
      int64_t gen_id = 0;
      c_orm_error_t fin_rc;

      rc = c_orm_string_builder_init(&sb_ft);
      if (rc != C_ORM_OK) {
        return rc;
      }
      if ((rc = c_orm_string_builder_append(sb_ft, "SELECT ")) != C_ORM_OK ||
          (rc = c_orm_quote_identifier(sb_ft, meta->columns[pk_idx].name,
                                       '"')) != C_ORM_OK ||
          (rc = c_orm_string_builder_append(
               sb_ft, " FROM FINAL TABLE (INSERT INTO ")) != C_ORM_OK ||
          (rc = c_orm_quote_qualified_identifier(sb_ft, meta->name, '"')) !=
              C_ORM_OK) {
        goto insert_ft_sb_err;
      }
      for (i = 0; i < meta->num_columns; ++i) {
        if (!meta->columns[i].is_pk) {
          non_pk++;
        }
      }
      if (non_pk == 0) {
        rc = c_orm_string_builder_append(sb_ft, " DEFAULT VALUES)");
        if (rc != C_ORM_OK) {
          goto insert_ft_sb_err;
        }
      } else {
        if ((rc = c_orm_string_builder_append(sb_ft, " (")) != C_ORM_OK) {
          goto insert_ft_sb_err;
        }
        for (i = 0; i < meta->num_columns; ++i) {
          if (!meta->columns[i].is_pk) {
            if (k > 0 &&
                (rc = c_orm_string_builder_append(sb_ft, ", ")) != C_ORM_OK) {
              goto insert_ft_sb_err;
            }
            rc = c_orm_quote_identifier(sb_ft, meta->columns[i].name, '"');
            if (rc != C_ORM_OK) {
              goto insert_ft_sb_err;
            }
            k++;
          }
        }
        if ((rc = c_orm_string_builder_append(sb_ft, ") VALUES (")) !=
            C_ORM_OK) {
          goto insert_ft_sb_err;
        }
        for (k = 0; k < non_pk; ++k) {
          if (k > 0 &&
              (rc = c_orm_string_builder_append(sb_ft, ", ")) != C_ORM_OK) {
            goto insert_ft_sb_err;
          }
          rc = c_orm_string_builder_append(sb_ft, "?");
          if (rc != C_ORM_OK) {
            goto insert_ft_sb_err;
          }
        }
        if ((rc = c_orm_string_builder_append(sb_ft, "))")) != C_ORM_OK) {
          goto insert_ft_sb_err;
        }
      }
      rc = c_orm_string_builder_get(sb_ft, &ft_sql);
      if (rc != C_ORM_OK) {
        goto insert_ft_sb_err;
      }
      rc = c_orm_prepare_cached(db, ft_sql, &query);
      if (rc != C_ORM_OK) {
        goto insert_ft_sb_err;
      }
      c_orm_string_builder_free(sb_ft);
      sb_ft = NULL;
      rc = c_orm_api_bind_row(db, query, meta, in_struct, 1, &bind_idx);
      if (rc != C_ORM_OK) {
        goto insert_ft_q_err;
      }
      rc = db->vtable->step(query, &has_row);
      if (rc != C_ORM_OK) {
        goto insert_ft_q_err;
      }
      if (has_row && db->vtable->get_int64) {
        c_orm_error_t grc = db->vtable->get_int64(query, 0, &gen_id);
        if (grc != C_ORM_OK) {
          if (grc == C_ORM_ERROR_MEMORY) {
            rc = grc;
            goto insert_ft_q_err;
          }
        } else if (gen_id > 0) {
          void *pk_dst =
              (char *)(size_t)in_struct + meta->columns[pk_idx].offset;
          if (meta->columns[pk_idx].type == C_ORM_TYPE_INT32) {
            *(int32_t *)pk_dst = (int32_t)gen_id;
          } else {
            *(int64_t *)pk_dst = gen_id;
          }
        }
      }
      fin_rc = c_orm_finalize_cached(db, query);
      if (fin_rc != C_ORM_OK) {
        return fin_rc;
      }
      if (gen_id <= 0 && db->vtable->get_last_insert_rowid) {
        c_orm_error_t lrc = db->vtable->get_last_insert_rowid(db, &gen_id);
        if (lrc != C_ORM_OK) {
          if (lrc == C_ORM_ERROR_MEMORY) {
            return lrc;
          }
        } else if (gen_id > 0) {
          void *pk_dst =
              (char *)(size_t)in_struct + meta->columns[pk_idx].offset;
          if (meta->columns[pk_idx].type == C_ORM_TYPE_INT32) {
            *(int32_t *)pk_dst = (int32_t)gen_id;
          } else {
            *(int64_t *)pk_dst = gen_id;
          }
        }
      }
      goto insert_after_exec;

    insert_ft_q_err:
      fin_rc = c_orm_finalize_cached(db, query);
      if (fin_rc != C_ORM_OK) {
        return fin_rc;
      }
      return rc;

    insert_ft_sb_err:
      c_orm_string_builder_free(sb_ft);
      return rc;
    } else {
      rc = c_orm_prepare_cached(db, meta->query_insert, &query);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_insert: exit");
        return rc;
      }

      rc = c_orm_api_bind_row(db, query, meta, in_struct, 0,
                              &bind_idx); /* Bind all */
      if (rc != C_ORM_OK) {
        goto insert_q_err;
      }

      rc = db->vtable->step(query, &has_row);
      if (rc != C_ORM_OK) {
        goto insert_q_err;
      }
      rc = c_orm_finalize_cached(db, query);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_insert: exit");
        return rc;
      }
      goto insert_after_exec;

    insert_q_err: {
      c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
      if (fin_rc != C_ORM_OK)
        return fin_rc;
      LOG_DEBUG("c_orm_insert: exit");
      return rc;
    }
    }
  insert_after_exec:;
  }

  /* HAS_ONE / ONE_TO_ONE: Insert parent, get its PK, assign to child's FK,
   * insert child */
  for (i = 0; i < meta->num_relations; i++) {
    const c_orm_relation_meta_t *rel = &meta->relations[i];
    if (rel->target_meta && rel->type == C_ORM_RELATION_ONE_TO_ONE) {
      const void *context_ptr = (const char *)in_struct + rel->struct_offset;
      const void *target_data_ptr =
          (const char *)context_ptr + (rel->data_offset - rel->struct_offset);
      void *nested_ptr = *(void *const *)target_data_ptr;
      if (nested_ptr) {
        int64_t parent_id = 0;
        if (db->vtable->get_last_insert_rowid) {
          c_orm_error_t lrc = db->vtable->get_last_insert_rowid(db, &parent_id);
          if (lrc != C_ORM_OK) {
            if (lrc == C_ORM_ERROR_MEMORY) {
              return lrc;
            }
            parent_id = 0;
          }
        }
        if (parent_id <= 0) {
          parent_id = c_orm_api_api_calc_get_int_or_zero(meta, in_struct,
                                                         rel->local_key);
        }
        if (parent_id > 0) {
          rc = c_orm_api_set_int_field(rel->target_meta, nested_ptr,
                                       rel->foreign_key, parent_id);
          if (rc != C_ORM_OK)
            return rc;
        }
        rc = c_orm_insert(db, rel->target_meta, nested_ptr);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_insert: exit");
          return rc;
        }
      }
    }
  }

  if (meta->hooks[C_ORM_HOOK_AFTER_INSERT]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_INSERT]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_insert: exit");
      return rc;
    }
  }
  if (meta->hooks[C_ORM_HOOK_AFTER_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_insert: exit");
      return rc;
    }
  }

  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_insert: exit");
    return rc;
  }
}

/**
 * @brief Update an existing record in the database by its primary key.
 *
 * @param db Database connection.
 * @param meta Table metadata.
 * @param in_struct Pointer to the struct containing the updated data (and PK).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_update(c_orm_db_t *db,
                                        const c_orm_table_meta_t *meta,
                                        const void *in_struct) {
  c_orm_error_t rc;

  c_orm_query_t *query;
  int has_row;
  int32_t pk_val = 0; /* Fallback assuming int PK */
  int bind_idx = 1;
  size_t i;

  LOG_DEBUG("c_orm_update: entry");
  if (!db || !meta || !in_struct) {
    LOG_DEBUG("c_orm_update: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_update: exit");
    return rc;
  }
  if (meta->is_view) {
    rc = C_ORM_ERROR_READ_ONLY;
    LOG_DEBUG("c_orm_update: exit");
    return rc;
  }
  if (!meta->query_update) {
    rc = C_ORM_ERROR_UNKNOWN;
    LOG_DEBUG("c_orm_update: exit");
    return rc;
  }

  db->active_hook_meta = meta;
  if (meta->hooks[C_ORM_HOOK_BEFORE_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update: exit");
      return rc;
    }
  }
  if (meta->hooks[C_ORM_HOOK_BEFORE_UPDATE]) {
    rc = meta->hooks[C_ORM_HOOK_BEFORE_UPDATE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update: exit");
      return rc;
    }
  }

  /* Step 92: Implement cascading update for nested structs */
  /* BELONGS_TO: Update children first */
  for (i = 0; i < meta->num_relations; i++) {
    const c_orm_relation_meta_t *rel = &meta->relations[i];
    if (rel->target_meta && rel->type == C_ORM_RELATION_BELONGS_TO) {
      const void *context_ptr = (const char *)in_struct + rel->struct_offset;
      const void *target_data_ptr =
          (const char *)context_ptr + (rel->data_offset - rel->struct_offset);
      void *nested_ptr = *(void *const *)target_data_ptr;
      if (nested_ptr && rel->on_update == C_ORM_CASCADE_UPDATE) {
        rc = c_orm_save(db, rel->target_meta, nested_ptr);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_update: exit");
          return rc;
        }
      } else if (!nested_ptr) {
        /* Validate required BelongsTo */
        size_t j;
        for (j = 0; j < meta->num_columns; ++j) {
          if (strcmp(meta->columns[j].name, rel->local_key) == 0) {
            if (!meta->columns[j].is_nullable) {
              int64_t existing_fk = c_orm_api_api_calc_get_int_or_zero(
                  meta, in_struct, rel->local_key);
              if (existing_fk == 0) {
                LOG_DEBUG("c_orm_update: exit");
                return C_ORM_ERROR_VALIDATION;
              } else {
                int exists = 0;
                c_orm_error_t exists_err = c_orm_exists_int32(
                    db, rel->target_meta, (int32_t)existing_fk, &exists);
                if (exists_err != C_ORM_OK)
                  return exists_err;

                if (!exists) {
                  LOG_DEBUG("c_orm_update: exit");
                  return C_ORM_ERROR_VALIDATION;
                }
              }
            } else {
              int64_t existing_fk = c_orm_api_api_calc_get_int_or_zero(
                  meta, in_struct, rel->local_key);
              if (existing_fk != 0) {
                int exists = 0;
                c_orm_error_t exists_err = c_orm_exists_int32(
                    db, rel->target_meta, (int32_t)existing_fk, &exists);
                if (exists_err != C_ORM_OK)
                  return exists_err;

                if (!exists) {
                  LOG_DEBUG("c_orm_update: exit");
                  return C_ORM_ERROR_VALIDATION;
                }
              }
            }
            break;
          }
        }
      }
    }
  }

  rc = c_orm_prepare_cached(db, meta->query_update, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_update: exit");
    return rc;
  }

  /* We bind all fields, then the PK at the end. */
  rc = c_orm_api_bind_row(db, query, meta, in_struct, 0, &bind_idx);
  if (rc != C_ORM_OK) {
    goto update_q_err;
  }

  bind_idx = (int)(meta->num_columns + 1);

  /* Find PK to bind to WHERE clause */
  for (i = 0; i < meta->num_columns; ++i) {
    if (meta->columns[i].is_pk) {
      const void *field_ptr = (const char *)in_struct + meta->columns[i].offset;
      switch (meta->columns[i].type) {
      case C_ORM_TYPE_INT32: {
        pk_val = *(const int32_t *)field_ptr;
        rc = db->vtable->bind_int32(query, bind_idx, pk_val);
        if (rc != C_ORM_OK) {
          goto update_q_err;
        }
        break;
      }
      case C_ORM_TYPE_STRING: {
        const char *pk_str = *(const char *const *)field_ptr;
        rc = db->vtable->bind_string(query, bind_idx, pk_str);
        if (rc != C_ORM_OK) {
          goto update_q_err;
        }
        break;
      }
      case C_ORM_TYPE_INT64: {
        int64_t pk_64 = *(const int64_t *)field_ptr;
        rc = db->vtable->bind_int64(query, bind_idx, pk_64);
        if (rc != C_ORM_OK) {
          goto update_q_err;
        }
        break;
      }
      default:
        break;
      }
      bind_idx++;
    }
  }
  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    goto update_q_err;
  }
  rc = c_orm_finalize_cached(db, query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_update: exit");
    return rc;
  }

  if (meta->hooks[C_ORM_HOOK_AFTER_UPDATE]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_UPDATE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update: exit");
      return rc;
    }
  }
  if (meta->hooks[C_ORM_HOOK_AFTER_SAVE]) {
    rc = meta->hooks[C_ORM_HOOK_AFTER_SAVE]((void *)(size_t)in_struct, db);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_update: exit");
      return rc;
    }
  }

  LOG_DEBUG("c_orm_update: exit");
  return C_ORM_OK;

update_q_err: {
  c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK)
    return fin_rc;
  LOG_DEBUG("c_orm_update: exit");
  return rc;
}
}
