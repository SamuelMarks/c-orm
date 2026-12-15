/**
 * @file c_orm_fs.c
 * @brief Cross-platform `c-fs` (`std::filesystem`-style) path, directory,
 * permission, and atomic file I/O utilities for `c-orm`.
 */

/* clang-format off */
#include "c_orm_fs.h"
#include "c_orm_log.h"
#include "cfs/cfs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
#include <wchar.h>
#endif
/* clang-format on */

#ifdef C_ORM_TEST_ALLOCATOR
/** @brief Countdown before `c-fs` wrapper calls inject a simulated failure. */
C_ORM_EXPORT int c_orm_mock_cfs_fail = 0;

/** @brief Optional `cfs_errc` integer value simulated on fault trigger. */
C_ORM_EXPORT int c_orm_mock_cfs_fail_errc = 0;

/** @brief Simulated stream I/O failure mode (`1` = read, `2` = write). */
C_ORM_EXPORT int c_orm_mock_fs_stream_fail = 0;
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Maps a non-zero `cfs_errc` status code to `c_orm_error_t`.
 * @param cfs_rc Non-zero `cfs_errc` status returned by `c-fs`.
 * @return Mapped `c_orm_error_t` enumerator.
 */
NO_DISCARD static c_orm_error_t c_orm_fs_map_errc(cfs_errc cfs_rc) {
  switch ((int)cfs_rc) {
  case (int)cfs_errc_not_enough_memory:
    return C_ORM_ERROR_MEMORY;
  case (int)cfs_errc_no_such_file_or_directory:
    return C_ORM_ERROR_NOT_FOUND;
  case (int)cfs_errc_invalid_argument:
  case (int)cfs_errc_filename_too_long:
    return C_ORM_ERROR_VALIDATION;
  case (int)cfs_errc_illegal_byte_sequence:
    return C_ORM_ERROR_CODEPAGE;
  case (int)cfs_errc_read_only_file_system:
    return C_ORM_ERROR_READ_ONLY;
  case (int)cfs_errc_function_not_supported:
  case (int)cfs_errc_not_supported:
  case (int)cfs_errc_operation_not_supported:
    return C_ORM_ERROR_NOT_IMPLEMENTED;
  case (int)cfs_errc_timed_out:
  case (int)cfs_errc_stream_timeout:
    return C_ORM_ERROR_TIMEOUT;
  default:
    return C_ORM_ERROR_IO;
  }
}

#ifdef C_ORM_TEST_ALLOCATOR
/**
 * @brief Evaluates the `c_orm_mock_cfs_fail` countdown hook in test builds.
 * @return `cfs_errc_success` when inactive, or simulated `cfs_errc` failure.
 */
NO_DISCARD static cfs_errc c_orm_cfs_check_fault(void) {
  if (c_orm_mock_cfs_fail > 0) {
    c_orm_mock_cfs_fail--;
    if (c_orm_mock_cfs_fail == 0) {
      return (c_orm_mock_cfs_fail_errc != 0)
                 ? (cfs_errc)c_orm_mock_cfs_fail_errc
                 : cfs_errc_not_enough_memory;
    }
  }
  return cfs_errc_success;
}
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Fault-injectable wrapper around `cfs_path_init_str`.
 * @param p Destination `cfs_path` structure.
 * @param src Native NUL-terminated character string.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_init_str(cfs_path *p,
                                                        const cfs_char_t *src) {
  cfs_errc cfs_rc;
  cfs_path_init(p);
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_init_str(p, src);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_make_preferred`.
 * @param p Initialized non-empty `cfs_path` to normalize separators in-place.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_make_preferred(cfs_path *p) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_make_preferred(p);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_lexically_normal`.
 * @param p Source `cfs_path`.
 * @param out Destination normalized `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t
c_orm_cfs_path_lexically_normal(const cfs_path *p, cfs_path *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_lexically_normal(p, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_c_str`.
 * @param p Source `cfs_path`.
 * @param out Receives pointer to native NUL-terminated buffer.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_c_str(const cfs_path *p,
                                                     const cfs_char_t **out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_c_str(p, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_is_empty`.
 * @param p Source `cfs_path`.
 * @param out Receives `cfs_true` when @p p is empty.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_is_empty(const cfs_path *p,
                                                        cfs_bool *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_is_empty(p, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_append`.
 * @param p Target `cfs_path` modified in-place.
 * @param comp Child component native string.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_append(cfs_path *p,
                                                      const cfs_char_t *comp) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_append(p, comp);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_concat`.
 * @param p Target `cfs_path` modified in-place.
 * @param suffix Trailing string to concatenate directly.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t
c_orm_cfs_path_concat(cfs_path *p, const cfs_char_t *suffix) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_concat(p, suffix);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_parent_path`.
 * @param p Source `cfs_path`.
 * @param out Output parent `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_parent_path(const cfs_path *p,
                                                           cfs_path *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_parent_path(p, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_filename`.
 * @param p Source `cfs_path`.
 * @param out Output terminal filename `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_filename(const cfs_path *p,
                                                        cfs_path *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_filename(p, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_stem`.
 * @param p Source `cfs_path`.
 * @param out Output stem `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_stem(const cfs_path *p,
                                                    cfs_path *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_stem(p, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_extension`.
 * @param p Source `cfs_path`.
 * @param out Output extension `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_path_extension(const cfs_path *p,
                                                         cfs_path *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_extension(p, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_path_replace_extension`.
 * @param p Target `cfs_path` modified in-place.
 * @param replacement Replacement native extension string.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t
c_orm_cfs_path_replace_extension(cfs_path *p, const cfs_char_t *replacement) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_path_replace_extension(p, replacement);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_weakly_canonical`.
 * @param p Source `cfs_path`.
 * @param out Output weakly-canonical `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_weakly_canonical(const cfs_path *p,
                                                           cfs_path *out) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_weakly_canonical(p, out, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_temp_directory_path`.
 * @param out Output OS temporary directory `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_temp_directory_path(cfs_path *out) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_temp_directory_path(out, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_exists_path`.
 * @param p Source `cfs_path`.
 * @param out Receives `cfs_true` if @p p exists on disk.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_exists_path(const cfs_path *p,
                                                      cfs_bool *out) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_exists_path(p, out, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_status` yielding raw `cfs_errc`.
 * @param p Source `cfs_path`.
 * @param out Output `cfs_file_status`.
 * @return Raw `cfs_errc` status code.
 */
NO_DISCARD static cfs_errc c_orm_cfs_status_raw(const cfs_path *p,
                                                cfs_file_status *out) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_status(p, out, &ec);
  }
  return cfs_rc;
}

/**
 * @brief Fault-injectable wrapper around `cfs_is_directory`.
 * @param st Queried `cfs_file_status`.
 * @param out Receives `cfs_true` when @p st is a directory.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_is_directory(cfs_file_status st,
                                                       cfs_bool *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_is_directory(st, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_is_regular_file`.
 * @param st Queried `cfs_file_status`.
 * @param out Receives `cfs_true` when @p st is a regular file.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_is_regular_file(cfs_file_status st,
                                                          cfs_bool *out) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_is_regular_file(st, out);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_file_size`.
 * @param p Source `cfs_path`.
 * @param out Receives byte size of @p p.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_file_size(const cfs_path *p,
                                                    cfs_uintmax_t *out) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_file_size(p, out, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_create_directory` returning raw
 * `cfs_errc`.
 * @param p Target directory `cfs_path`.
 * @return Raw `cfs_errc` status code.
 */
NO_DISCARD static cfs_errc c_orm_cfs_create_directory_raw(const cfs_path *p) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_create_directory(p, &ec);
  }
  return cfs_rc;
}

/**
 * @brief Fault-injectable wrapper around `cfs_create_directories`.
 * @param p Target directory `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t
c_orm_cfs_create_directories(const cfs_path *p) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_create_directories(p, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_remove` returning raw `cfs_errc`.
 * @param p Target `cfs_path`.
 * @return Raw `cfs_errc` status code.
 */
NO_DISCARD static cfs_errc c_orm_cfs_remove_raw(const cfs_path *p) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_remove(p, &ec);
  }
  return cfs_rc;
}

/**
 * @brief Fault-injectable wrapper around `cfs_remove_all` returning raw
 * `cfs_errc`.
 * @param p Target `cfs_path`.
 * @param out_count Receives count of removed entries.
 * @return Raw `cfs_errc` status code.
 */
NO_DISCARD static cfs_errc c_orm_cfs_remove_all_raw(const cfs_path *p,
                                                    cfs_size_t *out_count) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_remove_all(p, out_count, &ec);
  }
  return cfs_rc;
}

/**
 * @brief Fault-injectable wrapper around `cfs_rename`.
 * @param from_p Source `cfs_path`.
 * @param to_p Destination `cfs_path`.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_rename(const cfs_path *from_p,
                                                 const cfs_path *to_p) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_rename(from_p, to_p, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_copy_file`.
 * @param from_p Source `cfs_path`.
 * @param to_p Destination `cfs_path`.
 * @param opts `cfs_copy_options` bitmask.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_copy_file(const cfs_path *from_p,
                                                    const cfs_path *to_p,
                                                    cfs_copy_options opts) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_copy_file(from_p, to_p, opts, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_permissions`.
 * @param p Target `cfs_path`.
 * @param prms Permission mask.
 * @param opts Permission replacement/add/remove options.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_permissions(const cfs_path *p,
                                                      cfs_perms prms,
                                                      cfs_perm_options opts) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_permissions(p, prms, opts, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_dir_itr_init`.
 * @param p Directory `cfs_path`.
 * @param out_it Output directory iterator pointer.
 * @return `C_ORM_OK` on success, `C_ORM_ERROR_NOT_FOUND` on non-directory or
 * missing directory, or `C_ORM_ERROR_MEMORY` on OOM.
 */
NO_DISCARD static c_orm_error_t
c_orm_cfs_dir_itr_init(const cfs_path *p, cfs_directory_iterator **out_it) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_dir_itr_init(p, out_it, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    if (cfs_rc == cfs_errc_not_enough_memory) {
      return C_ORM_ERROR_MEMORY;
    }
    return C_ORM_ERROR_NOT_FOUND;
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_dir_itr_next`.
 * @param it Active directory iterator.
 * @param out_entry Output directory entry pointer (`NULL` at end of directory).
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t
c_orm_cfs_dir_itr_next(cfs_directory_iterator *it,
                       const cfs_directory_entry **out_entry) {
  cfs_error_code ec;
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_dir_itr_next(it, out_entry, &ec);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
/**
 * @brief Fault-injectable wrapper around `cfs_malloc`.
 * @param sz Number of bytes to allocate on the `c-fs` heap.
 * @param out_ptr Receives allocated pointer.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_malloc(cfs_size_t sz,
                                                 void **out_ptr) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_malloc(sz, out_ptr);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_utf8_to_utf16`.
 * @param utf8_str Source NUL-terminated UTF-8 string.
 * @param dst Optional destination wide buffer.
 * @param dst_cap Capacity of @p dst in `wchar_t` elements.
 * @param out_req Optional output required length.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_utf8_to_utf16(const char *utf8_str,
                                                        wchar_t *dst,
                                                        cfs_size_t dst_cap,
                                                        cfs_size_t *out_req) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_utf8_to_utf16(utf8_str, dst, dst_cap, out_req);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}

/**
 * @brief Fault-injectable wrapper around `cfs_utf16_to_utf8`.
 * @param wide_str Source NUL-terminated UTF-16 string.
 * @param dst Optional destination UTF-8 buffer.
 * @param dst_cap Capacity of @p dst in bytes.
 * @param out_req Optional output required byte length.
 * @return `C_ORM_OK` on success, or mapped `c_orm_error_t`.
 */
NO_DISCARD static c_orm_error_t c_orm_cfs_utf16_to_utf8(const wchar_t *wide_str,
                                                        char *dst,
                                                        cfs_size_t dst_cap,
                                                        cfs_size_t *out_req) {
  cfs_errc cfs_rc;
#ifdef C_ORM_TEST_ALLOCATOR
  cfs_rc = c_orm_cfs_check_fault();
  if (cfs_rc == cfs_errc_success)
#endif
  {
    cfs_rc = cfs_utf16_to_utf8(wide_str, dst, dst_cap, out_req);
  }
  if (cfs_rc != cfs_errc_success) {
    return c_orm_fs_map_errc(cfs_rc);
  }
  return C_ORM_OK;
}
#endif /* CFS_OS_WINDOWS && CFS_UNICODE */

/**
 * @brief Initializes a `cfs_path` from a UTF-8 string without altering literal
 * characters on POSIX or losing Unicode codepoints on Windows.
 * @param utf8_str Validated non-NULL UTF-8 string.
 * @param out_path Output initialized `cfs_path`.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD static c_orm_error_t c_orm_fs_utf8_to_path(const char *utf8_str,
                                                      cfs_path *out_path) {
  c_orm_error_t rc;
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
  wchar_t *wide_buf = NULL;
  cfs_size_t req_len = 0;
  cfs_path_init(out_path);
  rc = c_orm_cfs_utf8_to_utf16(utf8_str, NULL, 0, &req_len);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_cfs_malloc((req_len + 1U) * sizeof(wchar_t), (void **)&wide_buf);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_cfs_utf8_to_utf16(utf8_str, wide_buf, req_len + 1U, &req_len);
  if (rc != C_ORM_OK) {
    cfs_free(wide_buf);
    return rc;
  }
  rc = c_orm_cfs_path_init_str(out_path, wide_buf);
  cfs_free(wide_buf);
  return rc;
#else
  cfs_path_init(out_path);
  rc = c_orm_cfs_path_init_str(out_path, utf8_str);
  return rc;
#endif
}

/**
 * @brief Converts a `cfs_path` into a newly allocated UTF-8 string on the
 * `c-orm` system allocator.
 * @param p Source `cfs_path`.
 * @param out_utf8 Output pointer receiving newly allocated UTF-8 string.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD static c_orm_error_t c_orm_fs_path_to_utf8(const cfs_path *p,
                                                      char **out_utf8) {
  const cfs_char_t *native_str = NULL;
  c_orm_error_t rc;
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
  cfs_size_t req_bytes = 0;
  char *dup = NULL;
#endif

  rc = c_orm_cfs_path_c_str(p, &native_str);
  if (rc != C_ORM_OK) {
    return rc;
  }

#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
  rc = c_orm_cfs_utf16_to_utf8(native_str, NULL, 0, &req_bytes);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_system_malloc(req_bytes + 1U, (void **)&dup);
  if (rc != C_ORM_OK) {
    return rc;
  }
  rc = c_orm_cfs_utf16_to_utf8(native_str, dup, req_bytes + 1U, &req_bytes);
  if (rc != C_ORM_OK) {
    c_orm_system_free(dup);
    return rc;
  }
  *out_utf8 = dup;
  return C_ORM_OK;
#else
  return c_orm_strdup(native_str, out_utf8);
#endif
}

/**
 * @brief Opens a `cfs_path` as a binary `FILE *` stream (`"rb"` or `"wb"`).
 * @param p Target `cfs_path`.
 * @param is_write Non-zero for `"wb"`, zero for `"rb"`.
 * @param out_fp Output `FILE *` handle.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD static c_orm_error_t
c_orm_fs_open_stream(const cfs_path *p, int is_write, FILE **out_fp) {
  const cfs_char_t *native_str = NULL;
  c_orm_error_t rc;
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
  FILE *fp = NULL;
#endif

  rc = c_orm_cfs_path_c_str(p, &native_str);
  if (rc != C_ORM_OK) {
    return rc;
  }
#if defined(CFS_OS_WINDOWS) && defined(CFS_UNICODE)
#if defined(_MSC_VER)
  if (_wfopen_s(&fp, native_str, is_write ? L"wb" : L"rb") != 0 || !fp) {
    return C_ORM_ERROR_IO;
  }
#else
  fp = _wfopen(native_str, is_write ? L"wb" : L"rb");
  if (!fp) {
    return C_ORM_ERROR_IO;
  }
#endif
  *out_fp = fp;
  return C_ORM_OK;
#else
  rc = C_ORM_FOPEN(out_fp, native_str, is_write ? "wb" : "rb");
  if (rc != C_ORM_OK) {
    return C_ORM_ERROR_IO;
  }
  return C_ORM_OK;
#endif
}

/**
 * @brief Closes an open `FILE *` stream during error unwinding.
 * @param fp Open `FILE *` stream.
 * @return `C_ORM_OK` on success, or `c_orm_fclose` status.
 */
static c_orm_error_t c_orm_fs_stream_cleanup_free(FILE *fp) {
  return c_orm_fclose(fp);
}

/**
 * @brief Best-effort removal of a staging or partial destination `cfs_path`
 * during write error recovery.
 * @param p Target `cfs_path` to unlink.
 * @return `C_ORM_OK` on removal, or `C_ORM_ERROR_IO` if unlink failed.
 */
static c_orm_error_t c_orm_fs_stage_cleanup_free(const cfs_path *p) {
  cfs_errc cfs_rc;
  cfs_rc = c_orm_cfs_remove_raw(p);
  if (cfs_rc != cfs_errc_success) {
    return C_ORM_ERROR_IO;
  }
  return C_ORM_OK;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_normalize_path(const char *path, char **out_normalized) {
  cfs_path raw_p;
  cfs_path norm_p;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_normalized) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_normalized = NULL;
  cfs_path_init(&raw_p);
  cfs_path_init(&norm_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_make_preferred(&raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_lexically_normal(&raw_p, &norm_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_make_preferred(&norm_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&norm_p, out_normalized);

cleanup:
  cfs_path_destroy(&norm_p);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_weakly_canonical(const char *path, char **out_canonical) {
  cfs_path raw_p;
  cfs_path canon_p;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_canonical) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_canonical = NULL;
  cfs_path_init(&raw_p);
  cfs_path_init(&canon_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_weakly_canonical(&raw_p, &canon_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&canon_p, out_canonical);

cleanup:
  cfs_path_destroy(&canon_p);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_join_path(const char *base,
                                                         const char *leaf,
                                                         char **out_joined) {
  cfs_path base_p;
  cfs_path leaf_p;
  const cfs_char_t *leaf_native = NULL;
  c_orm_error_t rc;

  if (!base || base[0] == '\0' || !leaf || leaf[0] == '\0' || !out_joined) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_joined = NULL;
  cfs_path_init(&base_p);
  cfs_path_init(&leaf_p);

  rc = c_orm_fs_utf8_to_path(base, &base_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_utf8_to_path(leaf, &leaf_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_c_str(&leaf_p, &leaf_native);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_append(&base_p, leaf_native);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&base_p, out_joined);

cleanup:
  cfs_path_destroy(&leaf_p);
  cfs_path_destroy(&base_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_parent_path(const char *path,
                                                           char **out_parent) {
  cfs_path raw_p;
  cfs_path parent_p;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_parent) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_parent = NULL;
  cfs_path_init(&raw_p);
  cfs_path_init(&parent_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_parent_path(&raw_p, &parent_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&parent_p, out_parent);

cleanup:
  cfs_path_destroy(&parent_p);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_filename(const char *path,
                                                        char **out_filename) {
  cfs_path raw_p;
  cfs_path fname_p;
  cfs_bool is_empty = cfs_true;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_filename) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_filename = NULL;
  cfs_path_init(&raw_p);
  cfs_path_init(&fname_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_filename(&raw_p, &fname_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_is_empty(&fname_p, &is_empty);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  if (is_empty) {
    rc = C_ORM_ERROR_VALIDATION;
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&fname_p, out_filename);

cleanup:
  cfs_path_destroy(&fname_p);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_stem(const char *path,
                                                    char **out_stem) {
  cfs_path raw_p;
  cfs_path stem_p;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_stem) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_stem = NULL;
  cfs_path_init(&raw_p);
  cfs_path_init(&stem_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_stem(&raw_p, &stem_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&stem_p, out_stem);

cleanup:
  cfs_path_destroy(&stem_p);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_extension(const char *path,
                                                         char **out_extension) {
  cfs_path raw_p;
  cfs_path ext_p;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_extension) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_extension = NULL;
  cfs_path_init(&raw_p);
  cfs_path_init(&ext_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_extension(&raw_p, &ext_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&ext_p, out_extension);

cleanup:
  cfs_path_destroy(&ext_p);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_replace_extension(
    const char *path, const char *new_extension, char **out_path) {
  cfs_path raw_p;
  cfs_path ext_p;
  const cfs_char_t *ext_native = NULL;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !new_extension || !out_path) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_path = NULL;
  cfs_path_init(&raw_p);
  cfs_path_init(&ext_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_utf8_to_path(new_extension, &ext_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_c_str(&ext_p, &ext_native);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_replace_extension(&raw_p, ext_native);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&raw_p, out_path);

cleanup:
  cfs_path_destroy(&ext_p);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_temp_file_path(const char *filename, char **out_path) {
  cfs_path tmp_dir;
  cfs_path leaf_p;
  const cfs_char_t *leaf_native = NULL;
  c_orm_error_t rc;

  if (!filename || filename[0] == '\0' || !out_path) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_path = NULL;
  cfs_path_init(&tmp_dir);
  cfs_path_init(&leaf_p);

  rc = c_orm_cfs_temp_directory_path(&tmp_dir);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_utf8_to_path(filename, &leaf_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_c_str(&leaf_p, &leaf_native);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_path_append(&tmp_dir, leaf_native);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_path_to_utf8(&tmp_dir, out_path);

cleanup:
  cfs_path_destroy(&leaf_p);
  cfs_path_destroy(&tmp_dir);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_exists(const char *path,
                                                      int *out_exists) {
  cfs_path raw_p;
  cfs_bool ex = cfs_false;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_exists) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_exists = 0;
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_exists_path(&raw_p, &ex);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  *out_exists = (ex != cfs_false) ? 1 : 0;

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_is_directory(const char *path,
                                                            int *out_is_dir) {
  cfs_path raw_p;
  cfs_file_status st;
  cfs_bool is_dir = cfs_false;
  cfs_errc cfs_rc;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_is_dir) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_is_dir = 0;
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  cfs_rc = c_orm_cfs_status_raw(&raw_p, &st);
  if (cfs_rc == cfs_errc_no_such_file_or_directory) {
    rc = C_ORM_OK;
    goto cleanup;
  }
  if (cfs_rc != cfs_errc_success) {
    rc = c_orm_fs_map_errc(cfs_rc);
    goto cleanup;
  }
  rc = c_orm_cfs_is_directory(st, &is_dir);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  *out_is_dir = (is_dir != cfs_false) ? 1 : 0;

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_is_regular_file(const char *path, int *out_is_reg) {
  cfs_path raw_p;
  cfs_file_status st;
  cfs_bool is_reg = cfs_false;
  cfs_errc cfs_rc;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_is_reg) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_is_reg = 0;
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  cfs_rc = c_orm_cfs_status_raw(&raw_p, &st);
  if (cfs_rc == cfs_errc_no_such_file_or_directory) {
    rc = C_ORM_OK;
    goto cleanup;
  }
  if (cfs_rc != cfs_errc_success) {
    rc = c_orm_fs_map_errc(cfs_rc);
    goto cleanup;
  }
  rc = c_orm_cfs_is_regular_file(st, &is_reg);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  *out_is_reg = (is_reg != cfs_false) ? 1 : 0;

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_file_size(const char *path, c_orm_uint64_t *out_size) {
  cfs_path raw_p;
  cfs_uintmax_t fsz = 0;
  c_orm_error_t rc;

  if (!path || path[0] == '\0' || !out_size) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_size = 0;
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_file_size(&raw_p, &fsz);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  *out_size = (c_orm_uint64_t)fsz;

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_create_directory(const char *path, int *out_created) {
  cfs_path raw_p;
  cfs_file_status st;
  cfs_bool is_dir = cfs_false;
  cfs_errc cfs_rc;
  c_orm_error_t rc;

  if (out_created) {
    *out_created = 0;
  }
  if (!path || path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  cfs_rc = c_orm_cfs_create_directory_raw(&raw_p);
  if (cfs_rc == cfs_errc_success) {
    if (out_created) {
      *out_created = 1;
    }
    rc = C_ORM_OK;
    goto cleanup;
  }
  if (cfs_rc == cfs_errc_file_exists) {
    cfs_rc = c_orm_cfs_status_raw(&raw_p, &st);
    if (cfs_rc != cfs_errc_success) {
      rc = c_orm_fs_map_errc(cfs_rc);
      goto cleanup;
    }
    rc = c_orm_cfs_is_directory(st, &is_dir);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    if (is_dir != cfs_false) {
      rc = C_ORM_OK;
      goto cleanup;
    }
    rc = C_ORM_ERROR_IO;
    goto cleanup;
  }
  rc = c_orm_fs_map_errc(cfs_rc);

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_create_directories(const char *path) {
  cfs_path raw_p;
  c_orm_error_t rc;

  if (!path || path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_create_directories(&raw_p);

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_remove(const char *path,
                                                      int *out_removed) {
  cfs_path raw_p;
  cfs_errc cfs_rc;
  c_orm_error_t rc;

  if (out_removed) {
    *out_removed = 0;
  }
  if (!path || path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  cfs_rc = c_orm_cfs_remove_raw(&raw_p);
  if (cfs_rc == cfs_errc_success) {
    if (out_removed) {
      *out_removed = 1;
    }
    rc = C_ORM_OK;
    goto cleanup;
  }
  if (cfs_rc == cfs_errc_no_such_file_or_directory) {
    rc = C_ORM_OK;
    goto cleanup;
  }
  rc = c_orm_fs_map_errc(cfs_rc);

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_remove_all(const char *path, size_t *out_removed_count) {
  cfs_path raw_p;
  cfs_size_t count = 0;
  cfs_errc cfs_rc;
  c_orm_error_t rc;

  if (out_removed_count) {
    *out_removed_count = 0;
  }
  if (!path || path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  cfs_rc = c_orm_cfs_remove_all_raw(&raw_p, &count);
  if (cfs_rc == cfs_errc_no_such_file_or_directory) {
    rc = C_ORM_OK;
    goto cleanup;
  }
  if (cfs_rc != cfs_errc_success) {
    rc = c_orm_fs_map_errc(cfs_rc);
    goto cleanup;
  }
  if (out_removed_count) {
    *out_removed_count = (size_t)count;
  }
  rc = C_ORM_OK;

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_rename(const char *from_path,
                                                      const char *to_path) {
  cfs_path from_p;
  cfs_path to_p;
  c_orm_error_t rc;

  if (!from_path || from_path[0] == '\0' || !to_path || to_path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  cfs_path_init(&from_p);
  cfs_path_init(&to_p);

  rc = c_orm_fs_utf8_to_path(from_path, &from_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_utf8_to_path(to_path, &to_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_rename(&from_p, &to_p);

cleanup:
  cfs_path_destroy(&to_p);
  cfs_path_destroy(&from_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_copy_file(const char *from_path,
                                                         const char *to_path,
                                                         int overwrite) {
  cfs_path from_p;
  cfs_path to_p;
  cfs_copy_options opts;
  c_orm_error_t rc;

  if (!from_path || from_path[0] == '\0' || !to_path || to_path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  opts =
      overwrite ? cfs_copy_options_overwrite_existing : cfs_copy_options_none;
  cfs_path_init(&from_p);
  cfs_path_init(&to_p);

  rc = c_orm_fs_utf8_to_path(from_path, &from_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_utf8_to_path(to_path, &to_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_copy_file(&from_p, &to_p, opts);

cleanup:
  cfs_path_destroy(&to_p);
  cfs_path_destroy(&from_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_set_permissions(const char *path, unsigned int mode_bits) {
  cfs_path raw_p;
  c_orm_error_t rc;

  if (!path || path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_cfs_permissions(&raw_p, (cfs_perms)mode_bits,
                             cfs_perm_options_replace);

cleanup:
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_set_owner_only_permissions(const char *path) {
  return c_orm_fs_set_permissions(
      path, (unsigned int)(cfs_perms_owner_read | cfs_perms_owner_write));
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_read_file_text(const char *path,
                                                              char **out_text,
                                                              size_t *out_len) {
  cfs_path raw_p;
  cfs_file_status st;
  cfs_bool is_reg = cfs_false;
  cfs_uintmax_t file_sz = 0;
  cfs_errc cfs_rc;
  FILE *fp = NULL;
  char *buf = NULL;
  size_t alloc_sz;
  size_t nread = 0;
  c_orm_error_t rc;
  c_orm_error_t crc;

  if (out_len) {
    *out_len = 0;
  }
  if (!path || path[0] == '\0' || !out_text) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_text = NULL;
  cfs_path_init(&raw_p);

  rc = c_orm_fs_utf8_to_path(path, &raw_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  cfs_rc = c_orm_cfs_status_raw(&raw_p, &st);
  if (cfs_rc != cfs_errc_success) {
    rc = c_orm_fs_map_errc(cfs_rc);
    goto cleanup;
  }
  rc = c_orm_cfs_is_regular_file(st, &is_reg);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  if (is_reg == cfs_false) {
    rc = C_ORM_ERROR_IO;
    goto cleanup;
  }
  rc = c_orm_cfs_file_size(&raw_p, &file_sz);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = c_orm_fs_open_stream(&raw_p, 0, &fp);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  alloc_sz = (size_t)file_sz;
  rc = c_orm_system_malloc(alloc_sz + 1U, (void **)&buf);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  if (alloc_sz > 0U) {
    nread = fread(buf, 1U, alloc_sz, fp);
  }
  {
    int f_err = ferror(fp);
    int io_err = (f_err != 0);
#ifdef C_ORM_TEST_ALLOCATOR
    if (c_orm_mock_fs_stream_fail == 1) {
      io_err = 1;
    }
#endif
    crc = c_orm_fclose(fp);
    fp = NULL;
    io_err += (crc != C_ORM_OK);
    if (io_err != 0) {
      rc = C_ORM_ERROR_IO;
      goto cleanup;
    }
  }

  buf[nread] = '\0';
  *out_text = buf;
  buf = NULL;
  if (out_len) {
    *out_len = nread;
  }
  rc = C_ORM_OK;

cleanup:
  c_orm_fs_stream_cleanup_free(fp);
  c_orm_system_free(buf);
  cfs_path_destroy(&raw_p);
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_write_file_text(
    const char *path, const char *text, int create_parent_dirs, int atomic) {
  cfs_path dst_p;
  cfs_path parent_p;
  cfs_path stage_p;
  cfs_bool parent_empty = cfs_true;
  FILE *fp = NULL;
  size_t text_len;
  size_t nwritten = 0;
  int io_err;
  c_orm_error_t rc;
  c_orm_error_t crc;

  if (!path || path[0] == '\0' || !text) {
    return C_ORM_ERROR_VALIDATION;
  }
  cfs_path_init(&dst_p);
  cfs_path_init(&parent_p);
  cfs_path_init(&stage_p);

  rc = c_orm_fs_utf8_to_path(path, &dst_p);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  if (create_parent_dirs) {
    rc = c_orm_cfs_path_parent_path(&dst_p, &parent_p);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_cfs_path_is_empty(&parent_p, &parent_empty);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    if (!parent_empty) {
      rc = c_orm_cfs_create_directories(&parent_p);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
    }
  }

  if (atomic) {
    rc = c_orm_fs_utf8_to_path(path, &stage_p);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_cfs_path_concat(&stage_p, CFS_STR(".c_orm_tmp"));
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
    rc = c_orm_fs_open_stream(&stage_p, 1, &fp);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = c_orm_fs_open_stream(&dst_p, 1, &fp);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  text_len = strlen(text);
  if (text_len > 0U) {
    nwritten = fwrite(text, 1U, text_len, fp);
  }
  crc = c_orm_fclose(fp);
  io_err = (nwritten != text_len) + (crc != C_ORM_OK);
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_fs_stream_fail == 2) {
    io_err = 1;
  }
#endif
  if (io_err != 0) {
    c_orm_fs_stage_cleanup_free(atomic ? &stage_p : &dst_p);
    rc = C_ORM_ERROR_IO;
    goto cleanup;
  }

  if (atomic) {
    rc = c_orm_cfs_rename(&stage_p, &dst_p);
    if (rc != C_ORM_OK) {
      c_orm_fs_stage_cleanup_free(&stage_p);
      goto cleanup;
    }
  }

  rc = C_ORM_OK;

cleanup:
  cfs_path_destroy(&stage_p);
  cfs_path_destroy(&parent_p);
  cfs_path_destroy(&dst_p);
  return rc;
}

C_ORM_EXPORT c_orm_error_t c_orm_fs_free_string_array(char **items,
                                                      size_t count) {
  size_t i;
  c_orm_error_t rc = C_ORM_OK;
  c_orm_error_t frc;

  if (!items) {
    return C_ORM_OK;
  }
  for (i = 0; i < count; ++i) {
    if (items[i]) {
      frc = c_orm_system_free(items[i]);
      if (frc != C_ORM_OK) {
        rc = frc;
      }
    }
  }
  frc = c_orm_system_free(items);
  if (frc != C_ORM_OK) {
    rc = frc;
  }
  return rc;
}

NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_list_dir_filenames(
    const char *dir_path, char ***out_names, size_t *out_count) {
  cfs_path dir_p;
  cfs_directory_iterator *it = NULL;
  char **names = NULL;
  size_t count = 0;
  size_t cap = 0;
  c_orm_error_t rc;

  if (!out_names || !out_count) {
    return C_ORM_ERROR_VALIDATION;
  }
  *out_names = NULL;
  *out_count = 0;
  if (!dir_path || dir_path[0] == '\0') {
    return C_ORM_ERROR_VALIDATION;
  }

  cfs_path_init(&dir_p);
  rc = c_orm_fs_utf8_to_path(dir_path, &dir_p);
  if (rc != C_ORM_OK) {
    cfs_path_destroy(&dir_p);
    return rc;
  }
  rc = c_orm_cfs_dir_itr_init(&dir_p, &it);
  cfs_path_destroy(&dir_p);
  if (rc != C_ORM_OK) {
    return rc;
  }

  for (;;) {
    const cfs_directory_entry *entry = NULL;
    cfs_path fname_p;
    char *utf8_name = NULL;

    rc = c_orm_cfs_dir_itr_next(it, &entry);
    if (rc != C_ORM_OK) {
      goto fail;
    }
    if (!entry) {
      break;
    }

    cfs_path_init(&fname_p);
    rc = c_orm_cfs_path_filename(&entry->path, &fname_p);
    if (rc != C_ORM_OK) {
      cfs_path_destroy(&fname_p);
      goto fail;
    }
    rc = c_orm_fs_path_to_utf8(&fname_p, &utf8_name);
    cfs_path_destroy(&fname_p);
    if (rc != C_ORM_OK) {
      goto fail;
    }

    if (count >= cap) {
      size_t new_cap = (cap == 0U) ? 8U : (cap * 2U);
      char **grown = NULL;
      rc = c_orm_system_realloc(names, new_cap * sizeof(char *),
                                (void **)&grown);
      if (rc != C_ORM_OK) {
        c_orm_system_free(utf8_name);
        goto fail;
      }
      names = grown;
      cap = new_cap;
    }
    names[count++] = utf8_name;
  }

  cfs_dir_itr_close(it);
  *out_names = names;
  *out_count = count;
  return C_ORM_OK;

fail:
  cfs_dir_itr_close(it);
  {
    c_orm_error_t f_rc = c_orm_fs_free_string_array(names, count);
    rc = (c_orm_error_t)((rc != C_ORM_OK) * (int)rc +
                         (rc == C_ORM_OK) * (int)f_rc);
  }
  return rc;
}
