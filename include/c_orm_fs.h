/**
 * @file c_orm_fs.h
 * @brief Cross-platform `c-fs` (`std::filesystem`-style) path, directory,
 * permission, and atomic file I/O utilities for `c-orm`.
 */

#ifndef C_ORM_FS_H
#define C_ORM_FS_H

/* clang-format off */
#include "c_orm_meta.h"
#include "c_orm_safe_crt.h"
#include <stddef.h>
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

#ifdef C_ORM_TEST_ALLOCATOR
/**
 * @brief Countdown before `c-fs` wrapper calls simulate a failure (`<= 0` =
 * disabled).
 */
C_ORM_EXPORT extern int c_orm_mock_cfs_fail;

/**
 * @brief Optional `cfs_errc` integer value to simulate when
 * `c_orm_mock_cfs_fail` triggers (`0` defaults to
 * `cfs_errc_not_enough_memory`).
 */
C_ORM_EXPORT extern int c_orm_mock_cfs_fail_errc;

/**
 * @brief Simulated file-stream I/O error mode (`1` = read failure, `2` = write
 * failure, `0` = disabled).
 */
C_ORM_EXPORT extern int c_orm_mock_fs_stream_fail;
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Lexically normalizes a UTF-8 filesystem path using native OS
 * separators via `c-fs`.
 *
 * @param[in] path Source NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_normalized Output pointer receiving newly allocated UTF-8
 * path string (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_normalize_path(const char *path, char **out_normalized);

/**
 * @brief Resolves a UTF-8 path via `cfs_weakly_canonical` (canonicalizing any
 * existing prefix and lexically normalizing trailing non-existent components).
 *
 * @param[in] path Source NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_canonical Output pointer receiving newly allocated UTF-8
 * canonical path string (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_weakly_canonical(const char *path, char **out_canonical);

/**
 * @brief Joins a base directory path and a leaf component using native OS
 * separators via `c-fs` (`cfs_path_append`).
 *
 * @param[in] base Base directory UTF-8 path string (must be non-empty).
 * @param[in] leaf Child path component UTF-8 string (must be non-empty).
 * @param[out] out_joined Output pointer receiving newly allocated joined UTF-8
 * path string (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_join_path(const char *base,
                                                         const char *leaf,
                                                         char **out_joined);

/**
 * @brief Extracts the parent directory path of a UTF-8 path via `c-fs`.
 *
 * @param[in] path Source NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_parent Output pointer receiving newly allocated UTF-8 parent
 * path string (empty string `""` when no parent exists; caller frees via
 * `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_parent_path(const char *path,
                                                           char **out_parent);

/**
 * @brief Extracts the terminal filename component of a UTF-8 path via `c-fs`.
 *
 * @param[in] path Source NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_filename Output pointer receiving newly allocated UTF-8
 * filename string (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, `C_ORM_ERROR_VALIDATION` when @p path has no
 * terminal filename, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_filename(const char *path,
                                                        char **out_filename);

/**
 * @brief Extracts the filename stem (without final extension) of a UTF-8 path
 * via `c-fs`.
 *
 * @param[in] path Source NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_stem Output pointer receiving newly allocated UTF-8 stem
 * string (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_stem(const char *path,
                                                    char **out_stem);

/**
 * @brief Extracts the final file extension (including leading `.`, or `""` if
 * none) of a UTF-8 path via `c-fs`.
 *
 * @param[in] path Source NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_extension Output pointer receiving newly allocated UTF-8
 * extension string (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_extension(const char *path,
                                                         char **out_extension);

/**
 * @brief Replaces (or removes when empty) the final extension of a UTF-8 path
 * via `c-fs` (`cfs_path_replace_extension`).
 *
 * @param[in] path Source NUL-terminated UTF-8 path string (must be non-empty).
 * @param[in] new_extension Replacement UTF-8 extension (e.g. `".c"` or `""`;
 * must not be NULL).
 * @param[out] out_path Output pointer receiving newly allocated UTF-8 path
 * string (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_replace_extension(
    const char *path, const char *new_extension, char **out_path);

/**
 * @brief Joins a relative filename onto the OS temporary directory via `c-fs`
 * (`cfs_temp_directory_path`).
 *
 * @param[in] filename Relative filename component (must be non-empty).
 * @param[out] out_path Output pointer receiving newly allocated UTF-8 path
 * inside the OS temporary directory (caller frees via `c_orm_system_free`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_temp_file_path(const char *filename, char **out_path);

/**
 * @brief Checks whether a filesystem entry exists at @p path via `c-fs`.
 *
 * @param[in] path Target NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_exists Output pointer receiving `1` if @p path exists, `0`
 * otherwise.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_exists(const char *path,
                                                      int *out_exists);

/**
 * @brief Checks whether @p path exists and refers to a directory via `c-fs`.
 *
 * @param[in] path Target NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_is_dir Output pointer receiving `1` if @p path is an existing
 * directory, `0` otherwise.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_is_directory(const char *path,
                                                            int *out_is_dir);

/**
 * @brief Checks whether @p path exists and refers to a regular file via `c-fs`.
 *
 * @param[in] path Target NUL-terminated UTF-8 path string (must be non-empty).
 * @param[out] out_is_reg Output pointer receiving `1` if @p path is an existing
 * regular file, `0` otherwise.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_is_regular_file(const char *path,
                                                               int *out_is_reg);

/**
 * @brief Queries the byte size of a regular file via `c-fs` (`cfs_file_size`).
 *
 * @param[in] path Target NUL-terminated UTF-8 regular file path.
 * @param[out] out_size Output pointer receiving the file byte size.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_file_size(const char *path, c_orm_uint64_t *out_size);

/**
 * @brief Creates a single directory with C++17
 * `std::filesystem::create_directory` semantics via `c-fs`.
 *
 * Succeeds with `*out_created = 1` if newly created, succeeds with
 * `*out_created = 0` if an existing directory is already present, and fails
 * with `C_ORM_ERROR_IO` if blocked by a non-directory or missing parent.
 *
 * @param[in] path Target directory UTF-8 path string (must be non-empty).
 * @param[out] out_created Optional output pointer receiving `1` if created or
 * `0` if directory already existed (may be NULL).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_create_directory(const char *path, int *out_created);

/**
 * @brief Recursively creates a directory and all missing parent directories via
 * `c-fs` (`cfs_create_directories`).
 *
 * @param[in] path Target directory UTF-8 path string (must be non-empty).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_create_directories(const char *path);

/**
 * @brief Removes a single file or empty directory with C++17
 * `std::filesystem::remove` semantics via `c-fs`.
 *
 * Succeeds with `*out_removed = 1` when removed, succeeds with
 * `*out_removed = 0` when @p path did not exist, and returns `C_ORM_ERROR_IO`
 * if removal fails (e.g. non-empty directory).
 *
 * @param[in] path Target UTF-8 path string (must be non-empty).
 * @param[out] out_removed Optional output pointer receiving `1` if removed or
 * `0` if not found (may be NULL).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_remove(const char *path,
                                                      int *out_removed);

/**
 * @brief Recursively removes a file or directory tree via `c-fs`
 * (`cfs_remove_all`).
 *
 * @param[in] path Target UTF-8 file or directory path (must be non-empty).
 * @param[out] out_removed_count Optional output pointer receiving the count of
 * removed entries (may be NULL).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_remove_all(const char *path, size_t *out_removed_count);

/**
 * @brief Atomically renames or moves a filesystem entry via `c-fs`
 * (`cfs_rename`).
 *
 * @param[in] from_path Source UTF-8 path string (must be non-empty).
 * @param[in] to_path Destination UTF-8 path string (must be non-empty).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_rename(const char *from_path,
                                                      const char *to_path);

/**
 * @brief Copies a single regular file via `c-fs` (`cfs_copy_file`).
 *
 * @param[in] from_path Source UTF-8 file path (must be non-empty).
 * @param[in] to_path Destination UTF-8 file path (must be non-empty).
 * @param[in] overwrite Non-zero to overwrite an existing destination file.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_copy_file(const char *from_path,
                                                         const char *to_path,
                                                         int overwrite);

/**
 * @brief Replaces POSIX/Windows file permission bits on @p path via `c-fs`
 * (`cfs_permissions`).
 *
 * @param[in] path Target UTF-8 path string (must be non-empty).
 * @param[in] mode_bits Octal permission bitmask (e.g. `0600U`, `0644U`).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_set_permissions(const char *path, unsigned int mode_bits);

/**
 * @brief Restricts @p path to owner read/write (`0600`) via `c-fs`
 * (`cfs_perms_owner_read | cfs_perms_owner_write`).
 *
 * @param[in] path Target UTF-8 path string (must be non-empty).
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t
c_orm_fs_set_owner_only_permissions(const char *path);

/**
 * @brief Reads an entire regular file into a NUL-terminated `c-orm` heap buffer
 * via `c-fs`.
 *
 * Verifies via `cfs_status` and `cfs_is_regular_file` that @p path exists and
 * is a regular file (returning `C_ORM_ERROR_NOT_FOUND` if missing and
 * `C_ORM_ERROR_IO` if @p path is a directory or unreadable), pre-sizes via
 * `cfs_file_size`, and supports Windows UTF-16 paths natively.
 *
 * @param[in] path Source UTF-8 regular file path (must be non-empty).
 * @param[out] out_text Output pointer receiving newly allocated NUL-terminated
 * text buffer (always non-NULL on `C_ORM_OK`; caller frees via
 * `c_orm_system_free`).
 * @param[out] out_len Optional output pointer receiving byte length read (may
 * be NULL).
 * @return `C_ORM_OK` on success, `C_ORM_ERROR_NOT_FOUND` if missing, or an
 * error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_read_file_text(const char *path,
                                                              char **out_text,
                                                              size_t *out_len);

/**
 * @brief Writes a NUL-terminated string to disk with optional parent directory
 * creation and atomic staging rename via `c-fs`.
 *
 * @param[in] path Destination UTF-8 file path (must be non-empty).
 * @param[in] text NUL-terminated string to write (must not be NULL).
 * @param[in] create_parent_dirs Non-zero to create missing parent directories
 * via `cfs_create_directories`.
 * @param[in] atomic Non-zero to write a sibling `.tmp` staging file and commit
 * via `cfs_rename`.
 * @return `C_ORM_OK` on success, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_write_file_text(
    const char *path, const char *text, int create_parent_dirs, int atomic);

/**
 * @brief Lists terminal UTF-8 filenames of all entries in @p dir_path via
 * `c-fs` (`cfs_dir_itr_init` / `cfs_dir_itr_next` / `cfs_path_filename`).
 *
 * @param[in] dir_path Directory UTF-8 path string (must be non-empty).
 * @param[out] out_names Output pointer receiving heap-allocated array of UTF-8
 * filename strings (`NULL` when `*out_count == 0`; free via
 * `c_orm_fs_free_string_array`).
 * @param[out] out_count Output pointer receiving number of listed entries.
 * @return `C_ORM_OK` on success, `C_ORM_ERROR_NOT_FOUND` if @p dir_path does
 * not exist or is not a directory, or an error enum on failure.
 */
NO_DISCARD C_ORM_EXPORT c_orm_error_t c_orm_fs_list_dir_filenames(
    const char *dir_path, char ***out_names, size_t *out_count);

/**
 * @brief Releases a string array returned by `c_orm_fs_list_dir_filenames`.
 *
 * @param[in] items Heap-allocated array of strings (safe if NULL).
 * @param[in] count Number of elements in @p items.
 * @return `C_ORM_OK` on success, or first deallocation error encountered.
 */
C_ORM_EXPORT c_orm_error_t c_orm_fs_free_string_array(char **items,
                                                      size_t count);

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_FS_H */
