/**
 * @file c_orm_copybook_lex.c
 * @brief COBOL Copybook fixed/free format normalizer, REPLACING preprocessor,
 * DCLGEN extractor, lexer, and PIC analyzer.
 */

/* clang-format off */
#include "c_orm_copybook_internal.h"
#include "c_orm_log.h"
#include "c_orm_safe_crt.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
/* clang-format on */

/**
 * @brief Computes effective start pointer and byte length after stripping
 * optional COBOL `==...==` pseudo-text delimiters and outer spaces.
 * @param raw Raw pattern or replacement text.
 * @param out_ptr Output pointer into `raw` where effective text starts.
 * @return Effective byte length of stripped text.
 */
static size_t cpy_calc_pseudotext_bounds(const char *raw,
                                         const char **out_ptr) {
  size_t s = 0;
  size_t e = strlen(raw);
  while (s < e && (raw[s] == ' ' || raw[s] == '\t')) {
    s++;
  }
  while (e > s && (raw[e - 1] == ' ' || raw[e - 1] == '\t')) {
    e--;
  }
  if (e - s >= 4 && strncmp(raw + s, "==", 2) == 0 &&
      strncmp(raw + e - 2, "==", 2) == 0) {
    s += 2;
    e -= 2;
    while (s < e && (raw[s] == ' ' || raw[s] == '\t')) {
      s++;
    }
    while (e > s && (raw[e - 1] == ' ' || raw[e - 1] == '\t')) {
      e--;
    }
  }
  *out_ptr = raw + s;
  return e - s;
}

/**
 * @brief Applies a single `REPLACING` substring substitution across `src`.
 * @param src Null-terminated source buffer.
 * @param from_ptr Needle pointer.
 * @param from_len Needle byte length.
 * @param to_ptr Replacement pointer.
 * @param to_len Replacement byte length.
 * @param out_res Output heap-allocated string after replacement.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_replace_all(const char *src, const char *from_ptr,
                                     size_t from_len, const char *to_ptr,
                                     size_t to_len, char **out_res) {
  c_orm_string_builder_t *sb = NULL;
  const char *s_view = NULL;
  size_t src_len = strlen(src);
  size_t pos = 0;
  c_orm_error_t rc;

  if (from_len == 0) {
    return c_orm_strdup(src, out_res);
  }
  rc = c_orm_string_builder_init(&sb);
  if (rc != C_ORM_OK) {
    return rc;
  }
  while (pos < src_len) {
    if (pos + from_len <= src_len &&
        memcmp(src + pos, from_ptr, from_len) == 0) {
      rc = c_orm_cpy_sb_append_n(sb, to_ptr, to_len);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      pos += from_len;
    } else {
      size_t next = pos + 1;
      while (next < src_len && !(next + from_len <= src_len &&
                                 memcmp(src + next, from_ptr, from_len) == 0)) {
        next++;
      }
      rc = c_orm_cpy_sb_append_n(sb, src + pos, next - pos);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      pos = next;
    }
  }
  rc = c_orm_string_builder_get(sb, &s_view);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_strdup(s_view, out_res);

cleanup:
  c_orm_string_builder_free(sb);
  return rc;
}

/**
 * @brief Detects whether `cpy_source` uses fixed 80-column format or free
 * format when `C_ORM_COBOL_FORMAT_AUTO` is requested.
 * @param cpy_source Raw copybook source string.
 * @return Resolved `c_orm_cobol_format_t` cast to `int` (`FIXED` or `FREE`).
 */
static int cpy_calc_detected_format(const char *cpy_source) {
  size_t pos = 0;
  size_t len = strlen(cpy_source);

  while (pos < len) {
    size_t line_end = pos;
    size_t line_len;
    size_t first_non_sp;
    while (line_end < len && cpy_source[line_end] != '\n') {
      line_end++;
    }
    line_len = line_end - pos;
    if (line_len > 0 && cpy_source[pos + line_len - 1] == '\r') {
      line_len--;
    }
    first_non_sp = 0;
    while (first_non_sp < line_len &&
           (cpy_source[pos + first_non_sp] == ' ' ||
            cpy_source[pos + first_non_sp] == '\t')) {
      first_non_sp++;
    }
    if (first_non_sp < line_len) {
      int is_dir = c_orm_cpy_calc_match_kw_at(cpy_source + pos, line_len,
                                              first_non_sp, ">>SOURCE");
      if (!is_dir) {
        if (line_len >= 7) {
          size_t k;
          int all_digits = 1;
          int all_spaces = 1;
          char ind = cpy_source[pos + 6];
          for (k = 0; k < 6; ++k) {
            char ch = cpy_source[pos + k];
            if (!(ch >= '0' && ch <= '9')) {
              all_digits = 0;
            }
            if (ch != ' ') {
              all_spaces = 0;
            }
          }
          if (all_digits && strchr(" */-Dd", (unsigned char)ind) != NULL) {
            return (int)C_ORM_COBOL_FORMAT_FIXED;
          }
          if (all_spaces && strchr("*/-", (unsigned char)ind) != NULL) {
            return (int)C_ORM_COBOL_FORMAT_FIXED;
          }
        }
        return (int)C_ORM_COBOL_FORMAT_FREE;
      }
    }
    pos = (line_end < len) ? (line_end + 1) : len;
  }
  return (int)C_ORM_COBOL_FORMAT_FREE;
}

/**
 * @brief Strips inline `*>` comments outside quoted literals within a line.
 * @param line Pointer to line content.
 * @param line_len Length of `line`.
 * @param io_open_quote Input/output active quote char (`'\0'`, `'\''`, or
 * `'"'`).
 * @return Effective length excluding `*>` comment and trailing spaces.
 */
static size_t cpy_calc_effective_line_len(const char *line, size_t line_len,
                                          char *io_open_quote) {
  size_t i = 0;
  char q = *io_open_quote;
  size_t eff = line_len;
  while (i < line_len) {
    char c = line[i];
    if (q != '\0') {
      if (c == q) {
        if (i + 1 < line_len && line[i + 1] == q) {
          i += 2;
          continue;
        }
        q = '\0';
      }
      i++;
    } else {
      if (c == '\'' || c == '"') {
        q = c;
        i++;
      } else if (c == '*' && i + 1 < line_len && line[i + 1] == '>') {
        eff = i;
        break;
      } else {
        i++;
      }
    }
  }
  if (q == '\0') {
    while (eff > 0 && (line[eff - 1] == ' ' || line[eff - 1] == '\t')) {
      eff--;
    }
  }
  *io_open_quote = q;
  return eff;
}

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
c_orm_error_t
c_orm_cpy_normalize_source(const char *cpy_source, c_orm_cobol_format_t format,
                           const c_orm_cobol_replace_pair_t *replacements,
                           size_t num_replacements, char **out_clean) {
  c_orm_cobol_format_t active_fmt = format;
  c_orm_string_builder_t *sb = NULL;
  const char *sb_str = NULL;
  char *stage = NULL;
  size_t len = strlen(cpy_source);
  size_t pos = 0;
  char open_quote = '\0';
  size_t i;
  c_orm_error_t rc;

  if (active_fmt == C_ORM_COBOL_FORMAT_AUTO) {
    active_fmt = (c_orm_cobol_format_t)cpy_calc_detected_format(cpy_source);
  }
  rc = c_orm_string_builder_init(&sb);
  if (rc != C_ORM_OK) {
    return rc;
  }

  while (pos < len) {
    size_t line_end = pos;
    size_t line_len;
    size_t trim_s;
    int is_src_dir = 0;

    while (line_end < len && cpy_source[line_end] != '\n') {
      line_end++;
    }
    line_len = line_end - pos;
    if (line_len > 0 && cpy_source[pos + line_len - 1] == '\r') {
      line_len--;
    }

    trim_s = 0;
    while (trim_s < line_len &&
           (cpy_source[pos + trim_s] == ' ' ||
            cpy_source[pos + trim_s] == '\t' ||
            (active_fmt == C_ORM_COBOL_FORMAT_FIXED && trim_s < 6 &&
             cpy_source[pos + trim_s] >= '0' &&
             cpy_source[pos + trim_s] <= '9'))) {
      trim_s++;
    }
    if (trim_s < line_len) {
      is_src_dir = c_orm_cpy_calc_match_kw_at(cpy_source + pos, line_len,
                                              trim_s, ">>SOURCE");
    }
    if (is_src_dir) {
      size_t scan = trim_s;
      int switched = 0;
      while (scan < line_len) {
        if (c_orm_cpy_calc_match_kw_at(cpy_source + pos, line_len, scan,
                                       "FREE")) {
          active_fmt = C_ORM_COBOL_FORMAT_FREE;
          switched = 1;
          break;
        }
        if (c_orm_cpy_calc_match_kw_at(cpy_source + pos, line_len, scan,
                                       "FIXED")) {
          active_fmt = C_ORM_COBOL_FORMAT_FIXED;
          switched = 1;
          break;
        }
        scan++;
      }
      if (!switched) {
        c_orm_string_builder_free(sb);
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      pos = (line_end < len) ? (line_end + 1) : len;
      continue;
    }

    if (active_fmt == C_ORM_COBOL_FORMAT_FIXED) {
      size_t area_end;
      char ind;
      const char *area_ptr;
      size_t area_len;
      size_t eff_len = 0;

      if (line_len < 7) {
        pos = (line_end < len) ? (line_end + 1) : len;
        continue;
      }
      ind = cpy_source[pos + 6];
      if (ind == '*' || ind == '/' || ind == 'D' || ind == 'd') {
        pos = (line_end < len) ? (line_end + 1) : len;
        continue;
      }
      area_end = (line_len > 72) ? 72 : line_len;
      area_ptr = cpy_source + pos + 7;
      area_len = area_end - 7;

      if (ind == '-') {
        size_t cs = 0;
        while (cs < area_len && area_ptr[cs] == ' ') {
          cs++;
        }
        if (open_quote != '\0' && cs < area_len && area_ptr[cs] == open_quote) {
          cs++;
        }
        eff_len = cpy_calc_effective_line_len(area_ptr + cs, area_len - cs,
                                              &open_quote);
        rc = c_orm_cpy_sb_append_n(sb, area_ptr + cs, eff_len);
        if (rc != C_ORM_OK) {
          c_orm_string_builder_free(sb);
          return rc;
        }
      } else if (ind == ' ') {
        char prev_q = open_quote;
        eff_len = cpy_calc_effective_line_len(area_ptr, area_len, &open_quote);
        if (prev_q == '\0' && eff_len > 0) {
          rc = c_orm_string_builder_append(sb, " ");
          if (rc != C_ORM_OK) {
            c_orm_string_builder_free(sb);
            return rc;
          }
        }
        rc = c_orm_cpy_sb_append_n(sb, area_ptr, eff_len);
        if (rc != C_ORM_OK) {
          c_orm_string_builder_free(sb);
          return rc;
        }
      } else {
        c_orm_string_builder_free(sb);
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
    } else {
      size_t eff_len =
          cpy_calc_effective_line_len(cpy_source + pos, line_len, &open_quote);
      if (eff_len > 0) {
        rc = c_orm_string_builder_append(sb, " ");
        if (rc != C_ORM_OK) {
          c_orm_string_builder_free(sb);
          return rc;
        }
        rc = c_orm_cpy_sb_append_n(sb, cpy_source + pos, eff_len);
        if (rc != C_ORM_OK) {
          c_orm_string_builder_free(sb);
          return rc;
        }
      }
    }
    pos = (line_end < len) ? (line_end + 1) : len;
  }

  if (open_quote != '\0') {
    c_orm_string_builder_free(sb);
    return C_ORM_ERROR_COPYBOOK_SYNTAX;
  }

  rc = c_orm_string_builder_get(sb, &sb_str);
  if (rc != C_ORM_OK) {
    c_orm_string_builder_free(sb);
    return rc;
  }
  rc = c_orm_strdup(sb_str, &stage);
  if (rc != C_ORM_OK) {
    c_orm_string_builder_free(sb);
    return rc;
  }
  c_orm_string_builder_free(sb);

  /* Process optional leading inline REPLACING ==from== BY ==to== [.] */
  {
    size_t sp = 0;
    size_t slen = strlen(stage);
    while (sp < slen && stage[sp] == ' ') {
      sp++;
    }
    if (c_orm_cpy_calc_match_kw_at(stage, slen, sp, "REPLACING")) {
      sp += 9;
      for (;;) {
        size_t f_start;
        size_t f_end;
        size_t t_start;
        size_t t_end;
        while (sp < slen && stage[sp] == ' ') {
          sp++;
        }
        if (sp < slen && stage[sp] == '.') {
          sp++;
          break;
        }
        if (sp + 4 > slen || strncmp(stage + sp, "==", 2) != 0) {
          break;
        }
        sp += 2;
        f_start = sp;
        while (sp + 1 < slen && strncmp(stage + sp, "==", 2) != 0) {
          sp++;
        }
        if (sp + 1 >= slen) {
          c_orm_system_free(stage);
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        f_end = sp;
        sp += 2;
        while (sp < slen && stage[sp] == ' ') {
          sp++;
        }
        if (!c_orm_cpy_calc_match_kw_at(stage, slen, sp, "BY")) {
          c_orm_system_free(stage);
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        sp += 2;
        while (sp < slen && stage[sp] == ' ') {
          sp++;
        }
        if (sp + 2 > slen || strncmp(stage + sp, "==", 2) != 0) {
          c_orm_system_free(stage);
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        sp += 2;
        t_start = sp;
        while (sp + 1 < slen && strncmp(stage + sp, "==", 2) != 0) {
          sp++;
        }
        if (sp + 1 >= slen) {
          c_orm_system_free(stage);
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        t_end = sp;
        sp += 2;
        {
          char *replaced = NULL;
          char *from_copy = NULL;
          char *to_copy = NULL;
          rc = c_orm_system_malloc((f_end - f_start) + 1, (void **)&from_copy);
          if (rc != C_ORM_OK) {
            c_orm_system_free(stage);
            return rc;
          }
          rc = c_orm_system_malloc((t_end - t_start) + 1, (void **)&to_copy);
          if (rc != C_ORM_OK) {
            c_orm_system_free(from_copy);
            c_orm_system_free(stage);
            return rc;
          }
          memcpy(from_copy, stage + f_start, f_end - f_start);
          from_copy[f_end - f_start] = '\0';
          memcpy(to_copy, stage + t_start, t_end - t_start);
          to_copy[t_end - t_start] = '\0';
          rc = cpy_replace_all(stage + sp, from_copy, f_end - f_start, to_copy,
                               t_end - t_start, &replaced);
          if (rc != C_ORM_OK) {
            c_orm_system_free(from_copy);
            c_orm_system_free(to_copy);
            c_orm_system_free(stage);
            return rc;
          }
          c_orm_system_free(from_copy);
          c_orm_system_free(to_copy);
          c_orm_system_free(stage);
          stage = replaced;
          slen = strlen(stage);
          sp = 0;
        }
      }
      if (sp > 0) {
        memmove(stage, stage + sp, slen - sp + 1);
      }
    }
  }

  /* Apply caller-supplied REPLACING pairs */
  for (i = 0; i < num_replacements; ++i) {
    const char *fp = NULL;
    size_t fl = 0;
    const char *tp = NULL;
    size_t tl = 0;
    char *next_stage = NULL;
    if (!replacements || !replacements[i].from_text ||
        !replacements[i].to_text) {
      c_orm_system_free(stage);
      return C_ORM_ERROR_NULL_POINTER;
    }
    fl = cpy_calc_pseudotext_bounds(replacements[i].from_text, &fp);
    tl = cpy_calc_pseudotext_bounds(replacements[i].to_text, &tp);
    rc = cpy_replace_all(stage, fp, fl, tp, tl, &next_stage);
    if (rc != C_ORM_OK) {
      c_orm_system_free(stage);
      return rc;
    }
    c_orm_system_free(stage);
    stage = next_stage;
  }

  *out_clean = stage;
  return C_ORM_OK;
}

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
c_orm_error_t c_orm_cpy_extract_exec_sql(const char *src, char **out_cobol_only,
                                         char **out_schema,
                                         struct sql_table_t **out_sql_tbl) {
  c_orm_string_builder_t *sb = NULL;
  const char *sb_str = NULL;
  size_t len = strlen(src);
  size_t pos = 0;
  char quote = '\0';
  c_orm_error_t rc;

  *out_cobol_only = NULL;
  *out_schema = NULL;
  *out_sql_tbl = NULL;

  rc = c_orm_string_builder_init(&sb);
  if (rc != C_ORM_OK) {
    return rc;
  }

  while (pos < len) {
    char c = src[pos];
    if (quote != '\0') {
      if (c == quote) {
        if (pos + 1 < len && src[pos + 1] == quote) {
          rc = c_orm_cpy_sb_append_n(sb, src + pos, 2);
          if (rc != C_ORM_OK) {
            goto sb_fail;
          }
          pos += 2;
          continue;
        }
        quote = '\0';
      }
      rc = c_orm_cpy_sb_append_n(sb, src + pos, 1);
      if (rc != C_ORM_OK) {
        goto sb_fail;
      }
      pos++;
      continue;
    }
    if (c == '\'' || c == '"') {
      quote = c;
      rc = c_orm_cpy_sb_append_n(sb, src + pos, 1);
      if (rc != C_ORM_OK) {
        goto sb_fail;
      }
      pos++;
      continue;
    }

    if (c_orm_cpy_calc_match_kw_at(src, len, pos, "EXEC")) {
      size_t scan = pos + 4;
      while (scan < len && src[scan] == ' ') {
        scan++;
      }
      if (c_orm_cpy_calc_match_kw_at(src, len, scan, "SQL")) {
        size_t body_start = scan + 3;
        size_t body_end = body_start;
        int found_end = 0;
        while (body_end < len) {
          if (c_orm_cpy_calc_match_kw_at(src, len, body_end, "END-EXEC")) {
            found_end = 1;
            break;
          }
          body_end++;
        }
        if (!found_end) {
          rc = C_ORM_ERROR_COPYBOOK_SYNTAX;
          goto sb_fail;
        }

        /* Inspect body for DECLARE [schema.]table TABLE (...) */
        if (!*out_sql_tbl) {
          size_t bp = body_start;
          while (src[bp] == ' ') {
            bp++;
          }
          if (c_orm_cpy_calc_match_kw_at(src, body_end, bp, "DECLARE")) {
            size_t q_start;
            size_t q_end;
            bp += 7;
            while (src[bp] == ' ') {
              bp++;
            }
            q_start = bp;
            while (bp < body_end && src[bp] != ' ' && src[bp] != '(') {
              bp++;
            }
            q_end = bp;
            while (src[bp] == ' ') {
              bp++;
            }
            if (c_orm_cpy_calc_match_kw_at(src, body_end, bp, "TABLE")) {
              bp += 5;
              while (src[bp] == ' ') {
                bp++;
              }
              if (src[bp] == '(') {
                const char *dot = NULL;
                size_t qi;
                const char *t_ptr = src + q_start;
                size_t t_len = q_end - q_start;
                c_orm_string_builder_t *ddl_sb = NULL;
                const char *ddl_str = NULL;
                struct sql_table_t *parsed_tbls = NULL;
                size_t n_tbls = 0;

                for (qi = q_start; qi < q_end; ++qi) {
                  if (src[qi] == '.') {
                    dot = src + qi;
                    break;
                  }
                }
                if (dot) {
                  size_t sl = (size_t)(dot - (src + q_start));
                  size_t so = 0;
                  if (sl >= 2 && t_ptr[0] == '"' && t_ptr[sl - 1] == '"') {
                    so = 1;
                    sl -= 2;
                  }
                  rc = c_orm_system_malloc(sl + 1, (void **)out_schema);
                  if (rc != C_ORM_OK) {
                    goto sb_fail;
                  }
                  memcpy(*out_schema, t_ptr + so, sl);
                  (*out_schema)[sl] = '\0';
                  t_ptr = dot + 1;
                  t_len = (size_t)((src + q_end) - t_ptr);
                }
                if (t_len >= 2 && t_ptr[0] == '"' && t_ptr[t_len - 1] == '"') {
                  t_ptr++;
                  t_len -= 2;
                }

                rc = c_orm_string_builder_init(&ddl_sb);
                if (rc != C_ORM_OK) {
                  goto sb_fail;
                }
                rc = c_orm_string_builder_append(ddl_sb, "CREATE TABLE ");
                if (rc != C_ORM_OK) {
                  c_orm_string_builder_free(ddl_sb);
                  goto sb_fail;
                }
                rc = c_orm_cpy_sb_append_n(ddl_sb, t_ptr, t_len);
                if (rc != C_ORM_OK) {
                  c_orm_string_builder_free(ddl_sb);
                  goto sb_fail;
                }
                rc = c_orm_string_builder_append(ddl_sb, " ");
                if (rc != C_ORM_OK) {
                  c_orm_string_builder_free(ddl_sb);
                  goto sb_fail;
                }
                rc = c_orm_cpy_sb_append_n(ddl_sb, src + bp, body_end - bp);
                if (rc != C_ORM_OK) {
                  c_orm_string_builder_free(ddl_sb);
                  goto sb_fail;
                }
                rc = c_orm_string_builder_append(ddl_sb, ";");
                if (rc != C_ORM_OK) {
                  c_orm_string_builder_free(ddl_sb);
                  goto sb_fail;
                }
                rc = c_orm_string_builder_get(ddl_sb, &ddl_str);
                if (rc != C_ORM_OK) {
                  c_orm_string_builder_free(ddl_sb);
                  goto sb_fail;
                }
                rc = parse_sql_ddl(ddl_str, &parsed_tbls, &n_tbls);
                if (rc != C_ORM_OK) {
                  c_orm_string_builder_free(ddl_sb);
                  goto sb_fail;
                }
                if (n_tbls > 0) {
                  size_t ti;
                  for (ti = 1; ti < n_tbls; ++ti) {
                    sql_table_free(&parsed_tbls[ti]);
                  }
                  *out_sql_tbl = parsed_tbls;
                } else {
                  c_orm_system_free(parsed_tbls);
                  c_orm_system_free(*out_schema);
                  *out_schema = NULL;
                }
                c_orm_string_builder_free(ddl_sb);
              }
            }
          }
        }

        pos = body_end + 8;
        while (pos < len && src[pos] == ' ') {
          pos++;
        }
        if (pos < len && src[pos] == '.') {
          pos++;
        }
        continue;
      }
    }

    rc = c_orm_cpy_sb_append_n(sb, src + pos, 1);
    if (rc != C_ORM_OK) {
      goto sb_fail;
    }
    pos++;
  }

  rc = c_orm_string_builder_get(sb, &sb_str);
  if (rc != C_ORM_OK) {
    goto sb_fail;
  }
  rc = c_orm_strdup(sb_str, out_cobol_only);
  if (rc != C_ORM_OK) {
    goto sb_fail;
  }
  c_orm_string_builder_free(sb);
  return C_ORM_OK;

sb_fail:
  c_orm_string_builder_free(sb);
  c_orm_system_free(*out_schema);
  *out_schema = NULL;
  if (*out_sql_tbl) {
    sql_table_free(*out_sql_tbl);
    c_orm_system_free(*out_sql_tbl);
    *out_sql_tbl = NULL;
  }
  return rc;
}

/**
 * @brief Frees all tokens inside a `cpy_tok_vec_t`.
 * @param vec Token vector to release.
 * @return C_ORM_OK on success.
 */
c_orm_error_t c_orm_cpy_tok_vec_free(cpy_tok_vec_t *vec) {
  size_t i;
  if (!vec->items) {
    return C_ORM_OK;
  }
  for (i = 0; i < vec->count; ++i) {
    c_orm_system_free(vec->items[i].text);
  }
  c_orm_system_free(vec->items);
  vec->items = NULL;
  vec->count = 0;
  vec->cap = 0;
  return C_ORM_OK;
}

/**
 * @brief Appends a lexical token to `vec`.
 * @param vec Destination token vector.
 * @param kind Lexical token kind.
 * @param raw Raw character slice.
 * @param raw_len Byte length of `raw`.
 * @param uppercase Non-zero to fold ASCII lowercase letters to uppercase.
 * @param is_hex Non-zero when token came from `X'...'` hex literal.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t cpy_tok_vec_push(cpy_tok_vec_t *vec, cpy_tok_kind_t kind,
                                      const char *raw, size_t raw_len,
                                      int uppercase, int is_hex) {
  char *copy = NULL;
  size_t i;
  c_orm_error_t rc;
  if (vec->count == vec->cap) {
    size_t new_cap = (vec->cap == 0) ? 32 : (vec->cap * 2);
    void *new_items = NULL;
    rc = c_orm_system_realloc(vec->items, new_cap * sizeof(cpy_token_t),
                              &new_items);
    if (rc != C_ORM_OK) {
      return rc;
    }
    vec->items = (cpy_token_t *)new_items;
    vec->cap = new_cap;
  }
  rc = c_orm_system_malloc(raw_len + 1, (void **)&copy);
  if (rc != C_ORM_OK) {
    return rc;
  }
  for (i = 0; i < raw_len; ++i) {
    unsigned char c = (unsigned char)raw[i];
    if (uppercase) {
      c = c_orm_cpy_calc_to_upper(c);
    }
    copy[i] = (char)c;
  }
  copy[raw_len] = '\0';
  vec->items[vec->count].kind = kind;
  vec->items[vec->count].text = copy;
  vec->items[vec->count].is_hex_lit = is_hex;
  vec->count++;
  return C_ORM_OK;
}

/**
 * @brief Converts a single hexadecimal ASCII character to `0..15`, or `-1` if
 * not a valid hex digit.
 * @param hc Input character.
 * @return Nybble value `0..15`, or `-1` if invalid.
 */
static int cpy_calc_hex_nibble(char hc) {
  unsigned char u = c_orm_cpy_calc_to_upper((unsigned char)hc);
  if (u >= '0' && u <= '9') {
    return (int)(u - '0');
  }
  if (u >= 'A' && u <= 'F') {
    return (int)(u - 'A') + 10;
  }
  return -1;
}

/**
 * @brief Tokenizes normalized COBOL Copybook text, handling `PIC` / `PICTURE`
 * character-strings, quoted/hex literals, signed decimal numbers, and separator
 * periods.
 * @param src Normalized COBOL text without `EXEC SQL`.
 * @param out_vec Output populated token vector.
 * @return C_ORM_OK on success, C_ORM_ERROR_COPYBOOK_SYNTAX on malformed
 * literal, or C_ORM_ERROR_MEMORY on OOM.
 */
c_orm_error_t c_orm_cpy_lex_source(const char *src, cpy_tok_vec_t *out_vec) {
  size_t len = strlen(src);
  size_t pos = 0;
  int expect_pic = 0;
  c_orm_error_t rc;

  memset(out_vec, 0, sizeof(*out_vec));

  while (pos < len) {
    char c = src[pos];
    if (strchr(" \t,;", (unsigned char)c) != NULL) {
      pos++;
      continue;
    }

    if (expect_pic) {
      if (c_orm_cpy_calc_match_kw_at(src, len, pos, "IS")) {
        pos += 2;
        continue;
      }
      {
        size_t p_start = pos;
        size_t p_end;
        int trailing_dot = 0;
        while (pos < len && strchr(" \t;", (unsigned char)src[pos]) == NULL) {
          pos++;
        }
        p_end = pos;
        if (src[p_end - 1] == ',') {
          p_end--;
        } else if (src[p_end - 1] == '.') {
          p_end--;
          trailing_dot = 1;
        }
        if (p_end == p_start) {
          c_orm_cpy_tok_vec_free(out_vec);
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        rc = cpy_tok_vec_push(out_vec, CPY_TOK_PIC_STR, src + p_start,
                              p_end - p_start, 1, 0);
        if (rc != C_ORM_OK) {
          c_orm_cpy_tok_vec_free(out_vec);
          return rc;
        }
        if (trailing_dot) {
          rc = cpy_tok_vec_push(out_vec, CPY_TOK_DOT, ".", 1, 0, 0);
          if (rc != C_ORM_OK) {
            c_orm_cpy_tok_vec_free(out_vec);
            return rc;
          }
        }
        expect_pic = 0;
        continue;
      }
    }

    if (c == '.' &&
        !(pos + 1 < len && src[pos + 1] >= '0' && src[pos + 1] <= '9')) {
      rc = cpy_tok_vec_push(out_vec, CPY_TOK_DOT, ".", 1, 0, 0);
      if (rc != C_ORM_OK) {
        c_orm_cpy_tok_vec_free(out_vec);
        return rc;
      }
      pos++;
      continue;
    }

    /* Hex literal X'...' or character literal '...' / "..." */
    if ((c == 'X' || c == 'x') && pos + 1 < len &&
        (src[pos + 1] == '\'' || src[pos + 1] == '"')) {
      char q = src[pos + 1];
      size_t h_start = pos + 2;
      size_t h_end;
      size_t hex_len;
      char *decoded = NULL;
      size_t k;
      pos += 2;
      while (src[pos] != q) {
        pos++;
      }
      h_end = pos;
      pos++;
      hex_len = h_end - h_start;
      if (hex_len == 0 || (hex_len % 2) != 0) {
        c_orm_cpy_tok_vec_free(out_vec);
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      rc = c_orm_system_malloc((hex_len / 2) + 1, (void **)&decoded);
      if (rc != C_ORM_OK) {
        c_orm_cpy_tok_vec_free(out_vec);
        return rc;
      }
      for (k = 0; k < hex_len; k += 2) {
        int hi_v = cpy_calc_hex_nibble(src[h_start + k]);
        int lo_v = cpy_calc_hex_nibble(src[h_start + k + 1]);
        if (hi_v < 0 || lo_v < 0) {
          c_orm_system_free(decoded);
          c_orm_cpy_tok_vec_free(out_vec);
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        decoded[k / 2] = (char)(((unsigned int)hi_v << 4) | (unsigned int)lo_v);
      }
      decoded[hex_len / 2] = '\0';
      rc =
          cpy_tok_vec_push(out_vec, CPY_TOK_STRING, decoded, hex_len / 2, 0, 1);
      if (rc != C_ORM_OK) {
        c_orm_system_free(decoded);
        c_orm_cpy_tok_vec_free(out_vec);
        return rc;
      }
      c_orm_system_free(decoded);
      continue;
    }

    if (c == '\'' || c == '"') {
      char q = c;
      c_orm_string_builder_t *qsb = NULL;
      const char *qstr = NULL;
      pos++;
      rc = c_orm_string_builder_init(&qsb);
      if (rc != C_ORM_OK) {
        c_orm_cpy_tok_vec_free(out_vec);
        return rc;
      }
      for (;;) {
        if (src[pos] == q) {
          if (src[pos + 1] == q) {
            rc = c_orm_cpy_sb_append_n(qsb, &q, 1);
            if (rc != C_ORM_OK) {
              c_orm_string_builder_free(qsb);
              c_orm_cpy_tok_vec_free(out_vec);
              return rc;
            }
            pos += 2;
            continue;
          }
          pos++;
          break;
        }
        rc = c_orm_cpy_sb_append_n(qsb, src + pos, 1);
        if (rc != C_ORM_OK) {
          c_orm_string_builder_free(qsb);
          c_orm_cpy_tok_vec_free(out_vec);
          return rc;
        }
        pos++;
      }
      rc = c_orm_string_builder_get(qsb, &qstr);
      if (rc != C_ORM_OK) {
        c_orm_string_builder_free(qsb);
        c_orm_cpy_tok_vec_free(out_vec);
        return rc;
      }
      rc = cpy_tok_vec_push(out_vec, CPY_TOK_STRING, qstr, strlen(qstr), 0, 0);
      if (rc != C_ORM_OK) {
        c_orm_string_builder_free(qsb);
        c_orm_cpy_tok_vec_free(out_vec);
        return rc;
      }
      c_orm_string_builder_free(qsb);
      continue;
    }

    if (c == '(' || c == ')') {
      pos++;
      continue;
    }

    /* Word or signed numeric literal */
    {
      size_t w_start = pos;
      size_t w_end;
      int trailing_dot = 0;
      while (pos < len &&
             strchr(" \t,;()'\"", (unsigned char)src[pos]) == NULL) {
        if (src[pos] == '.' &&
            !(pos + 1 < len && src[pos + 1] >= '0' && src[pos + 1] <= '9')) {
          trailing_dot = 1;
          break;
        }
        pos++;
      }
      w_end = pos;
      if (trailing_dot) {
        pos++;
      }
      {
        const char *word_text;
        rc = cpy_tok_vec_push(out_vec, CPY_TOK_WORD, src + w_start,
                              w_end - w_start, 1, 0);
        if (rc != C_ORM_OK) {
          c_orm_cpy_tok_vec_free(out_vec);
          return rc;
        }
        word_text = out_vec->items[out_vec->count - 1].text;
        if (!trailing_dot && (strcmp(word_text, "PIC") == 0 ||
                              strcmp(word_text, "PICTURE") == 0)) {
          expect_pic = 1;
        }
      }
      if (trailing_dot) {
        rc = cpy_tok_vec_push(out_vec, CPY_TOK_DOT, ".", 1, 0, 0);
        if (rc != C_ORM_OK) {
          c_orm_cpy_tok_vec_free(out_vec);
          return rc;
        }
      }
    }
  }

  if (expect_pic) {
    c_orm_cpy_tok_vec_free(out_vec);
    return C_ORM_ERROR_COPYBOOK_SYNTAX;
  }
  return C_ORM_OK;
}

/**
 * @brief Analyzes an uppercase COBOL `PIC` character-string and populates
 * numeric precision/scale, display length, sign flag, and `pic_category` on
 * `field`.
 * @param pic Uppercase `PIC` descriptor string.
 * @param field Target field node to populate.
 * @return C_ORM_OK on success, or C_ORM_ERROR_COPYBOOK_SYNTAX on invalid `PIC`.
 */
c_orm_error_t c_orm_cpy_analyze_pic(const char *pic,
                                    c_orm_cobol_field_t *field) {
  size_t len = strlen(pic);
  size_t i = 0;
  size_t int_d = 0;
  size_t frac_d = 0;
  long scale_p = 0;
  size_t disp_len = 0;
  int seen_v = 0;
  int seen_9_after_v = 0;
  int has_x = 0;
  int has_a = 0;
  int has_g = 0;
  int has_non_g = 0;
  int has_edit = 0;

  while (i < len) {
    char sym = pic[i];
    size_t rep = 1;
    size_t sym_width = 1;
    int is_cr_db = 0;

    if (i + 1 < len && ((sym == 'C' && pic[i + 1] == 'R') ||
                        (sym == 'D' && pic[i + 1] == 'B'))) {
      is_cr_db = 1;
      sym_width = 2;
      i += 2;
    } else {
      i++;
    }

    if (i < len && pic[i] == '(') {
      size_t r_val = 0;
      size_t digits_seen = 0;
      if (is_cr_db || sym == 'S' || sym == 'V') {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      i++;
      while (i < len && pic[i] >= '0' && pic[i] <= '9') {
        r_val = r_val * 10 + (size_t)(pic[i] - '0');
        digits_seen++;
        if (r_val > 65535) {
          return C_ORM_ERROR_COPYBOOK_SYNTAX;
        }
        i++;
      }
      if (digits_seen == 0 || r_val == 0 || i >= len || pic[i] != ')') {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      i++;
      rep = r_val;
    }

    if (is_cr_db) {
      has_edit = 1;
      has_non_g = 1;
      disp_len += sym_width;
    } else if (sym == 'S') {
      if (i > 1) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      field->is_signed = 1;
      has_non_g = 1;
    } else if (sym == 'V') {
      if (seen_v || has_x || has_a || has_g) {
        return C_ORM_ERROR_COPYBOOK_SYNTAX;
      }
      seen_v = 1;
      has_non_g = 1;
    } else if (sym == '9') {
      if (seen_v) {
        frac_d += rep;
        seen_9_after_v = 1;
      } else {
        int_d += rep;
      }
      has_non_g = 1;
      disp_len += rep;
    } else if (sym == 'P') {
      if (seen_v && !seen_9_after_v) {
        scale_p -= (long)rep;
      } else {
        scale_p += (long)rep;
      }
      has_non_g = 1;
    } else if (sym == 'X') {
      has_x = 1;
      has_non_g = 1;
      disp_len += rep;
    } else if (sym == 'A') {
      has_a = 1;
      has_non_g = 1;
      disp_len += rep;
    } else if (sym == 'G' || sym == 'N') {
      has_g = 1;
      disp_len += rep;
    } else if (strchr("Z*$,.+-B0/", (unsigned char)sym) != NULL) {
      has_edit = 1;
      has_non_g = 1;
      disp_len += rep;
    } else {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
  }

  field->display_length = disp_len;
  field->scale_p = (signed char)scale_p;

  if (has_g) {
    if (has_non_g) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    field->pic_category = C_ORM_COBOL_PIC_NATIONAL;
    return C_ORM_OK;
  }
  if (has_edit) {
    if (field->is_signed) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    field->pic_category = (has_x || has_a) ? C_ORM_COBOL_PIC_ALPHANUMERIC_EDITED
                                           : C_ORM_COBOL_PIC_NUMERIC_EDITED;
    return C_ORM_OK;
  }
  if (has_x || (has_a && (int_d + frac_d) > 0)) {
    if (field->is_signed || seen_v) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    field->pic_category = C_ORM_COBOL_PIC_ALPHANUMERIC;
    return C_ORM_OK;
  }
  if (has_a) {
    if (field->is_signed || seen_v) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    field->pic_category = C_ORM_COBOL_PIC_ALPHABETIC;
    return C_ORM_OK;
  }
  if ((int_d + frac_d) > 0) {
    if ((int_d + frac_d) > C_ORM_DECIMAL_MAX_DIGITS) {
      return C_ORM_ERROR_COPYBOOK_SYNTAX;
    }
    field->int_digits = (unsigned char)int_d;
    field->frac_digits = (unsigned char)frac_d;
    field->total_digits = (unsigned char)(int_d + frac_d);
    field->pic_category = C_ORM_COBOL_PIC_NUMERIC;
    return C_ORM_OK;
  }
  return C_ORM_ERROR_COPYBOOK_SYNTAX;
}
