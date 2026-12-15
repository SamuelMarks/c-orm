/**
 * @file c_orm_codegen.c
 * @brief Implementation of the c_orm code generation.
 */

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_fs.h"
#include "c_orm_codegen.h"
#include "c_orm_copybook.h"
#include "c_orm_log.h"
#include "c_orm_sql.h"
#include "c_orm_sql_to_c.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

#ifdef C_ORM_TEST_ALLOCATOR
/** @brief Mock hook to simulate sql_to_c_header_emit failure. */
C_ORM_EXPORT int c_orm_mock_codegen_header_emit_fail = 0;

/** @brief Mock hook to simulate sql_to_c_source_emit failure. */
C_ORM_EXPORT int c_orm_mock_codegen_source_emit_fail = 0;

/** @brief Mock hook to simulate file flush/close I/O failure (1=header,
 * 2=source). */
C_ORM_EXPORT int c_orm_mock_codegen_io_fail = 0;
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Checks via `c_orm_fs_extension` (`c-fs`) if non-empty `path` ends
 * with `.cpy` or `.cob` (ASCII case-insensitive).
 * @param path Validated non-NULL input file path.
 * @param out_is_cpy Output flag set to 1 for `.cpy`/`.cob`, 0 otherwise.
 * @return C_ORM_OK on success, or error code on allocation/validation failure.
 */
static c_orm_error_t codegen_has_copybook_ext(const char *path,
                                              int *out_is_cpy) {
  static const char *const exts[2] = {".cpy", ".cob"};
  char *ext = NULL;
  size_t elen;
  size_t e;
  c_orm_error_t rc;

  *out_is_cpy = 0;
  if (path[0] == '\0') {
    return C_ORM_ERROR_UNKNOWN;
  }
  rc = c_orm_fs_extension(path, &ext);
  if (rc != C_ORM_OK) {
    return rc;
  }
  elen = strlen(ext);
  if (elen == 4U) {
    for (e = 0; e < 2U; ++e) {
      size_t k;
      int matched = 1;
      for (k = 0; k < 4U; ++k) {
        unsigned char a = (unsigned char)ext[k];
        unsigned char b = (unsigned char)exts[e][k];
        if (a >= 'A' && a <= 'Z') {
          a = (unsigned char)(a + ('a' - 'A'));
        }
        if (a != b) {
          matched = 0;
          break;
        }
      }
      if (matched) {
        *out_is_cpy = 1;
        break;
      }
    }
  }
  c_orm_system_free(ext);
  return C_ORM_OK;
}

/**
 * @brief Best-effort removal of a partial generated file during error cleanup.
 * @param filepath Path to the partial output file to unlink.
 * @return C_ORM_OK on removal or missing file, or IO error code.
 */
static c_orm_error_t codegen_rm_cleanup_free(const char *filepath) {
  return c_orm_fs_remove(filepath, NULL);
}

/**
 * @brief Generates C code from a SQL schema file or COBOL Copybook (`.cpy` /
 * `.cob`).
 * @param schema_file The path to the SQL schema or COBOL Copybook file.
 * @param output_dir The directory to write the generated code to.
 * @return C_ORM_OK on success, or an error code.
 */
c_orm_error_t c_orm_codegen_generate(const char *schema_file,
                                     const char *output_dir) {
  c_orm_error_t rc;
  char *sql_data = NULL;
  size_t sql_len = 0;
  struct sql_table_t *tables = NULL;
  size_t n_tables = 0;
  size_t i;
  int is_cpy = 0;
  int h_created = 0;
  int c_created = 0;
  char *h_path = NULL;
  char *c_path = NULL;
  FILE *fp = NULL;

  LOG_DEBUG("c_orm_codegen_generate: entry");

  if (!schema_file || !output_dir) {
    LOG_DEBUG("c_orm_codegen_generate: missing schema_file or output_dir");
    return C_ORM_ERROR_UNKNOWN;
  }

  rc = codegen_has_copybook_ext(schema_file, &is_cpy);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  if (is_cpy) {
    c_orm_cobol_record_t *rec = NULL;
    rc = c_orm_copybook_parse_file(schema_file, C_ORM_COBOL_FORMAT_AUTO, NULL,
                                   0, &rec);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_codegen_generate: c_orm_copybook_parse_file failed");
      goto cleanup;
    }
    rc = c_orm_copybook_generate_c_files(rec, output_dir);
    if (rc != C_ORM_OK) {
      c_orm_copybook_record_free(rec);
      goto cleanup;
    }
    c_orm_copybook_record_free(rec);
    goto cleanup;
  }

  rc = c_orm_fs_read_file_text(schema_file, &sql_data, &sql_len);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_codegen_generate: failed to read schema_file");
    goto cleanup;
  }
  if (sql_len == 0U) {
    LOG_DEBUG("c_orm_codegen_generate: empty schema file");
    rc = C_ORM_ERROR_UNKNOWN;
    goto cleanup;
  }

  rc = parse_sql_ddl(sql_data, &tables, &n_tables);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_codegen_generate: parse_sql_ddl failed");
    goto cleanup;
  }
  if (n_tables == 0) {
    LOG_DEBUG("c_orm_codegen_generate: no tables parsed from schema");
    rc = C_ORM_ERROR_UNKNOWN;
    goto cleanup;
  }

  rc = c_orm_fs_join_path(output_dir, "Models.h", &h_path);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_codegen_generate: join_path failed for Models.h");
    goto cleanup;
  }
  rc = c_orm_fs_join_path(output_dir, "Models.c", &c_path);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_codegen_generate: join_path failed for Models.c");
    goto cleanup;
  }

  rc = C_ORM_FOPEN(&fp, h_path, "wb");
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_codegen_generate: failed to write header");
    goto cleanup;
  }
  h_created = 1;
  fprintf(fp,
          "/**\n * @file Models.h\n * @defgroup e2e_pregen Pre-generated E2E "
          "Models\n * @brief Generated C models and arrays.\n */\n\n");
  fprintf(fp, "#ifndef MODELS_H\n#define MODELS_H\n\n");
  fprintf(fp, "/* clang-format "
              "off */\n");
  fprintf(fp, "#include \"c_orm_meta.h\"\n");
  fprintf(fp, "#include \"c_orm_decimal.h\"\n");
  fputs("#if defined(_MSC_VER)\n", fp);
  fputs("# if _MSC_VER < 1600\n", fp);
  fputs("typedef signed __int8 int8_t;\n", fp);
  fputs("typedef unsigned __int8 uint8_t;\n", fp);
  fputs("typedef signed __int16 int16_t;\n", fp);
  fputs("typedef unsigned __int16 uint16_t;\n", fp);
  fputs("typedef signed __int32 int32_t;\n", fp);
  fputs("typedef unsigned __int32 uint32_t;\n", fp);
  fputs("typedef signed __int64 int64_t;\n", fp);
  fputs("typedef unsigned __int64 uint64_t;\n", fp);
  fputs("# else\n", fp);
  fputs("#  include <stdint.h>\n", fp);
  fputs("# endif\n", fp);
  fputs("#  ifndef __cplusplus\n", fp);
  fputs("#   ifndef _STDBOOL_H\n", fp);
  fputs("#    define _STDBOOL_H\n", fp);
  fputs("#    ifndef __STDBOOL_H\n", fp);
  fputs("#     define __STDBOOL_H\n", fp);
  fputs("#    endif\n", fp);
  fputs("#    ifndef __bool_true_false_are_defined\n", fp);
  fputs("#     define __bool_true_false_are_defined 1\n", fp);
  fputs("#    endif\n", fp);
  fputs("typedef unsigned char bool;\n", fp);
  fputs("#    define true 1\n", fp);
  fputs("#    define false 0\n", fp);
  fputs("#   endif\n", fp);
  fputs("#  endif\n", fp);
  fputs("#else\n", fp);
  fputs("# include <stdint.h>\n", fp);
  fputs("# ifndef __cplusplus\n", fp);
  fputs("#  ifndef _STDBOOL_H\n", fp);
  fputs("#   define _STDBOOL_H\n", fp);
  fputs("#   ifndef __STDBOOL_H\n", fp);
  fputs("#    define __STDBOOL_H\n", fp);
  fputs("#   endif\n", fp);
  fputs("#   ifndef __bool_true_false_are_defined\n", fp);
  fputs("#    define __bool_true_false_are_defined 1\n", fp);
  fputs("#   endif\n", fp);
  fputs("typedef unsigned char bool;\n", fp);
  fputs("#   define true 1\n", fp);
  fputs("#   define false 0\n", fp);
  fputs("#  endif\n", fp);
  fputs("# endif\n", fp);
  fputs("#endif\n", fp);
  fputs("#include <stddef.h>\n", fp);
  fprintf(fp, "/* clang-format "
              "on */\n\n");
  fprintf(fp,
          "#ifdef __cplusplus\nextern \"C\" {\n#endif /* __cplusplus */\n\n");

  for (i = 0; i < n_tables; ++i) {
#ifdef C_ORM_TEST_ALLOCATOR
    if (c_orm_mock_codegen_header_emit_fail) {
      rc = C_ORM_ERROR_UNKNOWN;
      goto cleanup;
    }
#endif
    rc = sql_to_c_header_emit_body(fp, &tables[i]);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }
  fprintf(fp, "#ifdef __cplusplus\n}\n#endif /* __cplusplus */\n\n");
  fprintf(fp, "#endif /* MODELS_H */\n");
  {
    int f_err = ferror(fp);
    c_orm_error_t c_rc = c_orm_fclose(fp);
    int io_err = (f_err != 0) + (c_rc != C_ORM_OK);
    fp = NULL;
#ifdef C_ORM_TEST_ALLOCATOR
    if (c_orm_mock_codegen_io_fail == 1) {
      io_err = 1;
    }
#endif
    if (io_err) {
      rc = C_ORM_ERROR_IO;
      goto cleanup;
    }
  }

  rc = C_ORM_FOPEN(&fp, c_path, "wb");
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_codegen_generate: failed to write source");
    goto cleanup;
  }
  c_created = 1;
  fprintf(fp,
          "/**\n * @file Models.c\n * @defgroup e2e_pregen Pre-generated E2E "
          "Models\n * @brief Generated implementation for models and arrays.\n "
          "*/\n\n");
  fprintf(fp, "/* clang-format "
              "off */\n");
  fprintf(fp, "#include \"Models.h\"\n#include \"c_orm_safe_crt.h\"\n");
  fprintf(fp, "#include <errno.h>\n");
  fprintf(fp, "#include <stdlib.h>\n");
  fprintf(fp, "#include <string.h>\n");
  fprintf(fp, "/* clang-format "
              "on */\n\n");
  for (i = 0; i < n_tables; ++i) {
#ifdef C_ORM_TEST_ALLOCATOR
    if (c_orm_mock_codegen_source_emit_fail) {
      rc = C_ORM_ERROR_UNKNOWN;
      goto cleanup;
    }
#endif
    rc = sql_to_c_source_emit(fp, &tables[i], "Models.h");
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }
  {
    int f_err = ferror(fp);
    c_orm_error_t c_rc = c_orm_fclose(fp);
    int io_err = (f_err != 0) + (c_rc != C_ORM_OK);
    fp = NULL;
#ifdef C_ORM_TEST_ALLOCATOR
    if (c_orm_mock_codegen_io_fail == 2) {
      io_err = 1;
    }
#endif
    if (io_err) {
      rc = C_ORM_ERROR_IO;
      goto cleanup;
    }
  }

  rc = C_ORM_OK;

cleanup: {
  c_orm_error_t c_rc = c_orm_fclose(fp);
  rc = (c_orm_error_t)((rc != C_ORM_OK) * (int)rc +
                       (rc == C_ORM_OK) * (int)c_rc);
}
  if (rc != C_ORM_OK) {
    if (c_created) {
      codegen_rm_cleanup_free(c_path);
    }
    if (h_created) {
      codegen_rm_cleanup_free(h_path);
    }
  }
  c_orm_system_free(sql_data);
  c_orm_system_free(h_path);
  c_orm_system_free(c_path);
  if (tables) {
    for (i = 0; i < n_tables; ++i) {
      sql_table_free(&tables[i]);
    }
    c_orm_system_free(tables);
  }

  LOG_DEBUG("c_orm_codegen_generate: exit");
  return (c_orm_error_t)rc;
}
