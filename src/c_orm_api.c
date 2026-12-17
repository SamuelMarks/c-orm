/**
 * @file c_orm_api.c
 * @brief Connection dispatch, raw SQL, transactions, savepoints, identity map,
 * sharding, session config, and lifecycle hooks.
 */

/* clang-format off */
#include "c_orm_api_internal.h"
#include "c_orm_log.h"
#include "c_orm_ast.h"
#include "c_orm_query_builder.h"
#include "c_orm_uuid.h"
#include "c_orm_sql.h"
#include "c_orm_sqlite.h"
#include "c_orm_postgres.h"
#include "c_orm_mysql.h"
#include "c_orm_memory.h"
#include "c_orm_odbc.h"
#include "c_orm_db2.h"
#include "hydrate_router.h"
#include "c_cdd/json_dom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif
/* clang-format on */

/**
 * @brief Execute a raw query string that returns no results.
 *
 * @param db Database connection.
 * @param sql Raw SQL statement string.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_execute_raw(c_orm_db_t *db, const char *sql) {
  c_orm_error_t rc;

  c_orm_query_t *query;
  int has_row;

  LOG_DEBUG("c_orm_execute_raw: entry");
  if (!db || !sql) {
    LOG_DEBUG("c_orm_execute_raw: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_execute_raw: exit");
    return rc;
  }

  if (db->query_interceptor) {
    rc = db->query_interceptor(db, sql, db->query_interceptor_ctx);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_execute_raw: aborted by query_interceptor");
      return rc;
    }
  }

  rc = c_orm_prepare_cached(db, sql, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_execute_raw: exit");
    return rc;
  }

  rc = db->vtable->step(query, &has_row);
  if (rc != C_ORM_OK) {
    c_orm_error_t fin_rc = c_orm_finalize_cached(db, query);
    if (fin_rc != C_ORM_OK)
      return fin_rc;
    return rc;
  }
  LOG_DEBUG("c_orm_execute_raw: exit");
  return c_orm_finalize_cached(db, query);
}

C_ORM_EXPORT c_orm_error_t c_orm_connect_url(const char *url,
                                             c_orm_db_t **out_db) {
  if (!url || !out_db) {
    return C_ORM_ERROR_NULL_POINTER;
  }
  *out_db = NULL;

  if (strncmp(url, "postgres://", 11) == 0 ||
      strncmp(url, "postgresql://", 13) == 0) {
    return c_orm_postgres_connect(url, out_db);
  }
  if (strncmp(url, "mysql://", 8) == 0 || strncmp(url, "mariadb://", 10) == 0) {
    return c_orm_mysql_connect(url, out_db);
  }
  if (strncmp(url, "memory://", 9) == 0) {
    return c_orm_memory_connect(url, out_db);
  }
  if (strncmp(url, "odbc://", 7) == 0 || strncmp(url, "ODBC://", 7) == 0 ||
      strncmp(url, "DRIVER=", 7) == 0 || strncmp(url, "driver=", 7) == 0 ||
      strncmp(url, "DSN=", 4) == 0 || strncmp(url, "dsn=", 4) == 0) {
    return c_orm_odbc_connect(url, out_db);
  }
  if (strncmp(url, "db2://", 6) == 0 || strncmp(url, "DB2://", 6) == 0) {
    return c_orm_db2_connect(url, out_db);
  }
  if (strncmp(url, "sqlite://", 9) == 0) {
    return c_orm_sqlite_connect(url + 9, out_db);
  }
  return c_orm_sqlite_connect(url, out_db);
}

/**
 * @brief Begin a database transaction.
 *
 * @param db Database connection.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_transaction_begin(c_orm_db_t *db) {
  c_orm_error_t rc;

  {
    LOG_DEBUG("c_orm_transaction_begin: entry");
    if (db && db->driver_name &&
        (strcmp(db->driver_name, "odbc") == 0 ||
         strcmp(db->driver_name, "db2") == 0)) {
      return c_orm_odbc_begin_transaction(db);
    }
    rc = c_orm_execute_raw(db, "BEGIN");
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_transaction_begin: exit");
    return rc;
  }
}

/**
 * @brief Commit an active database transaction.
 *
 * @param db Database connection.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_transaction_commit(c_orm_db_t *db) {
  c_orm_error_t rc;

  {
    LOG_DEBUG("c_orm_transaction_commit: entry");
    if (db && db->driver_name &&
        (strcmp(db->driver_name, "odbc") == 0 ||
         strcmp(db->driver_name, "db2") == 0)) {
      return c_orm_odbc_commit(db);
    }
    rc = c_orm_execute_raw(db, "COMMIT");
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_transaction_commit: exit");
    return rc;
  }
}

/**
 * @brief Rollback an active database transaction.
 *
 * @param db Database connection.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_transaction_rollback(c_orm_db_t *db) {
  c_orm_error_t rc;

  {
    LOG_DEBUG("c_orm_transaction_rollback: entry");
    if (db && db->driver_name &&
        (strcmp(db->driver_name, "odbc") == 0 ||
         strcmp(db->driver_name, "db2") == 0)) {
      return c_orm_odbc_rollback(db);
    }
    rc = c_orm_execute_raw(db, "ROLLBACK");
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_transaction_rollback: exit");
    return rc;
  }
}

/**
 * @brief Create a savepoint within an active transaction.
 *
 * @param db Database connection.
 * @param savepoint_name Name of the savepoint.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_savepoint_create(c_orm_db_t *db,
                                                  const char *savepoint_name) {
  c_orm_error_t rc;

  char sql[256];
  LOG_DEBUG("c_orm_savepoint_create: entry");
  if (!db || !savepoint_name) {
    LOG_DEBUG("c_orm_savepoint_create: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_savepoint_create: exit");
    return rc;
  }
  if (db->driver_name && strcmp(db->driver_name, "db2") == 0) {
    return c_orm_db2_savepoint_create(db, savepoint_name);
  }
  rc = C_ORM_SPRINTF(sql, sizeof(sql), "SAVEPOINT %s", savepoint_name);
  if (rc != C_ORM_OK)
    return rc;
  {
    rc = c_orm_execute_raw(db, sql);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_savepoint_create: exit");
    return rc;
  }
}

/**
 * @brief Rollback to a specific savepoint.
 *
 * @param db Database connection.
 * @param savepoint_name Name of the savepoint.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_savepoint_rollback(c_orm_db_t *db, const char *savepoint_name) {
  c_orm_error_t rc;

  char sql[256];
  LOG_DEBUG("c_orm_savepoint_rollback: entry");
  if (!db || !savepoint_name) {
    LOG_DEBUG("c_orm_savepoint_rollback: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_savepoint_rollback: exit");
    return rc;
  }
  rc = C_ORM_SPRINTF(sql, sizeof(sql), "ROLLBACK TO SAVEPOINT %s",
                     savepoint_name);
  if (rc != C_ORM_OK)
    return rc;
  {
    rc = c_orm_execute_raw(db, sql);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_savepoint_rollback: exit");
    return rc;
  }
}

/**
 * @brief Release a savepoint.
 *
 * @param db Database connection.
 * @param savepoint_name Name of the savepoint.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_savepoint_release(c_orm_db_t *db,
                                                   const char *savepoint_name) {
  c_orm_error_t rc;

  char sql[256];
  LOG_DEBUG("c_orm_savepoint_release: entry");
  if (!db || !savepoint_name) {
    LOG_DEBUG("c_orm_savepoint_release: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_savepoint_release: exit");
    return rc;
  }
  rc = C_ORM_SPRINTF(sql, sizeof(sql), "RELEASE SAVEPOINT %s", savepoint_name);
  if (rc != C_ORM_OK)
    return rc;
  {
    rc = c_orm_execute_raw(db, sql);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_savepoint_release: exit");
    return rc;
  }
}
#define C_ORM_IDENTITY_MAP_DEFAULT_BUCKETS 64

/**
 * @brief Initialize an identity map.
 * @param map Pointer to the identity map.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_init(c_orm_identity_map_t *map) {
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_identity_map_init: entry");
  if (!map) {
    LOG_DEBUG("c_orm_identity_map_init: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_identity_map_init: exit");
    return rc;
  }
  map->buckets = NULL;
  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_identity_map_init: exit");
    return rc;
  }
}

/**
 * @brief Free an identity map.
 * @param map Pointer to the identity map.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_free(c_orm_identity_map_t *map) {
  c_orm_identity_bucket_t *curr_bucket;
  c_orm_identity_bucket_t *next_bucket;
  size_t i;

  LOG_DEBUG("c_orm_identity_map_free: entry");
  if (!map) {
    LOG_DEBUG("c_orm_identity_map_free: OOM");
    LOG_DEBUG("c_orm_identity_map_free: exit");
    return C_ORM_ERROR_MEMORY;
  }

  curr_bucket = map->buckets;
  while (curr_bucket) {
    next_bucket = curr_bucket->next;
    if (curr_bucket->entries) {
      for (i = 0; i < curr_bucket->num_buckets; i++) {
        c_orm_identity_entry_t *entry = curr_bucket->entries[i];
        while (entry) {
          c_orm_identity_entry_t *next_entry = entry->next;
          if (entry->pk_str) {
            c_orm_system_free(entry->pk_str);
          }
          c_orm_system_free(entry);
          entry = next_entry;
        }
      }
      c_orm_system_free(curr_bucket->entries);
    }
    c_orm_system_free(curr_bucket);
    curr_bucket = next_bucket;
  }
  map->buckets = NULL;
  LOG_DEBUG("c_orm_identity_map_free: exit");
  return C_ORM_OK;
}

/**
 * @brief Get or create identity map bucket for a table.
 * @param map Identity map pointer.
 * @param table Table name string.
 * @param out_bucket Pointer to store the bucket pointer.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t
get_or_create_bucket(c_orm_identity_map_t *map, const c_orm_table_meta_t *table,
                     c_orm_identity_bucket_t **out_bucket) {
  c_orm_identity_bucket_t *bucket;
  size_t i;

  LOG_DEBUG("get_or_create_bucket: entry");
  bucket = map->buckets;
  while (bucket) {
    if (bucket->table == table) {
      *out_bucket = bucket;
      LOG_DEBUG("get_or_create_bucket: exit");
      return C_ORM_OK;
    }
    bucket = bucket->next;
  }

  bucket = NULL;
  {
    c_orm_error_t rc =
        c_orm_system_malloc(sizeof(c_orm_identity_bucket_t), (void **)&bucket);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("get_or_create_bucket: exit");
      return rc;
    }

    bucket->table = table;
    bucket->num_buckets = C_ORM_IDENTITY_MAP_DEFAULT_BUCKETS;
    bucket->entries = NULL;
    rc = c_orm_system_calloc(bucket->num_buckets,
                             sizeof(c_orm_identity_entry_t *),
                             (void **)&bucket->entries);
    if (rc != C_ORM_OK) {
      c_orm_system_free(bucket);
      LOG_DEBUG("get_or_create_bucket: exit");
      return rc;
    }
  }

  for (i = 0; i < bucket->num_buckets; i++) {
    bucket->entries[i] = NULL;
  }

  bucket->next = map->buckets;
  map->buckets = bucket;
  *out_bucket = bucket;

  LOG_DEBUG("get_or_create_bucket: exit");
  return C_ORM_OK;
}

/**
 * @brief Add or retrieve an object from the identity map by integer PK.
 * @param map Pointer to the identity map.
 * @param table Pointer to the table metadata.
 * @param pk_int The integer primary key.
 * @param object_ptr The object to store (if not found).
 * @param out_object Pointer to receive the cached object.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_get_or_set_int(
    c_orm_identity_map_t *map, const c_orm_table_meta_t *table, int32_t pk_int,
    void *object_ptr, void **out_object) {
  c_orm_error_t rc;

  c_orm_identity_bucket_t *bucket;
  c_orm_identity_entry_t *entry;
  size_t hash_index;

  LOG_DEBUG("c_orm_identity_map_get_or_set_int: entry");
  if (!map || !table || !out_object) {
    LOG_DEBUG("c_orm_identity_map_get_or_set_int: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_identity_map_get_or_set_int: exit");
    return rc;
  }

  rc = get_or_create_bucket(map, table, &bucket);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_identity_map_get_or_set_int: exit");
    return rc;
  }

  hash_index = (size_t)pk_int % bucket->num_buckets;
  entry = bucket->entries[hash_index];

  while (entry) {
    if (entry->pk_int == pk_int) {
      *out_object = entry->object_ptr;
      {
        rc = C_ORM_OK;
        LOG_DEBUG("c_orm_identity_map_get_or_set_int: exit");
        return rc;
      }
    }
    entry = entry->next;
  }

  if (!object_ptr) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_identity_map_get_or_set_int: exit");
    return rc;
  }

  entry = NULL;
  rc = c_orm_system_malloc(sizeof(c_orm_identity_entry_t), (void **)&entry);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_identity_map_get_or_set_int: OOM");
    LOG_DEBUG("c_orm_identity_map_get_or_set_int: exit");
    return rc;
  }

  entry->object_ptr = object_ptr;
  entry->pk_int = pk_int;
  entry->pk_str = NULL;
  entry->next = bucket->entries[hash_index];
  bucket->entries[hash_index] = entry;

  *out_object = object_ptr;
  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_identity_map_get_or_set_int: exit");
    return rc;
  }
}

/**
 * @brief Add or retrieve an object from the identity map by string PK.
 * @param map Pointer to the identity map.
 * @param table Pointer to the table metadata.
 * @param pk_str The string primary key.
 * @param object_ptr The object to store (if not found).
 * @param out_object Pointer to receive the cached object.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_identity_map_get_or_set_str(
    c_orm_identity_map_t *map, const c_orm_table_meta_t *table,
    const char *pk_str, void *object_ptr, void **out_object) {
  c_orm_error_t rc;

  c_orm_identity_bucket_t *bucket;
  c_orm_identity_entry_t *entry;
  size_t hash_index = 0;
  const char *p;

  LOG_DEBUG("c_orm_identity_map_get_or_set_str: entry");
  if (!map || !table || !pk_str || !out_object) {
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: exit");
    return rc;
  }

  rc = get_or_create_bucket(map, table, &bucket);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: exit");
    return rc;
  }

  /* djb2 string hash */
  for (p = pk_str; *p; p++) {
    hash_index = ((hash_index << 5) + hash_index) + (size_t)(unsigned char)*p;
  }
  hash_index = hash_index % bucket->num_buckets;

  entry = bucket->entries[hash_index];
  while (entry) {
    if (entry->pk_str && strcmp(entry->pk_str, pk_str) == 0) {
      *out_object = entry->object_ptr;
      {
        rc = C_ORM_OK;
        LOG_DEBUG("c_orm_identity_map_get_or_set_str: exit");
        return rc;
      }
    }
    entry = entry->next;
  }

  if (!object_ptr) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: exit");
    return rc;
  }

  entry = NULL;
  rc = c_orm_system_malloc(sizeof(c_orm_identity_entry_t), (void **)&entry);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: OOM");
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: exit");
    return rc;
  }

  entry->object_ptr = object_ptr;
  entry->pk_int = 0;

  entry->pk_str = NULL;
  rc = c_orm_system_malloc(strlen(pk_str) + 1, (void **)&entry->pk_str);
  if (rc != C_ORM_OK) {
    c_orm_system_free(entry);
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: OOM");
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: exit");
    return rc;
  }
  rc = C_ORM_STRCPY(entry->pk_str, strlen(pk_str) + 1, pk_str);
  if (rc != C_ORM_OK) {
    c_orm_system_free(entry->pk_str);
    c_orm_system_free(entry);
    return rc;
  }

  entry->next = bucket->entries[hash_index];
  bucket->entries[hash_index] = entry;

  *out_object = object_ptr;
  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_identity_map_get_or_set_str: exit");
    return rc;
  }
}
/**
 * @brief Add support for SQLite specific PRAGMAs via ORM config (Step 200).
 *
 * Executed automatically during connection initialization if provided.
 *
 * @param db Database connection.
 * @param pragma_string Raw PRAGMA statement to execute (e.g. `PRAGMA
 * foreign_keys = ON;`).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_config_sqlite_pragma(c_orm_db_t *db, const char *pragma_string) {
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_config_sqlite_pragma: entry");
  if (!db || !pragma_string) {
    LOG_DEBUG("c_orm_config_sqlite_pragma: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_config_sqlite_pragma: exit");
    return rc;
  }
  {
    rc = c_orm_execute_raw(db, pragma_string);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_config_sqlite_pragma: exit");
    return rc;
  }
}

/**
 * @brief Add support for Postgres specific SET statements via ORM config (Step
 * 201).
 *
 * @param db Database connection.
 * @param set_string Raw SET statement (e.g. `SET timezone = 'UTC';`).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_config_postgres_set(c_orm_db_t *db,
                                                     const char *set_string) {
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_config_postgres_set: entry");
  if (!db || !set_string) {
    LOG_DEBUG("c_orm_config_postgres_set: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_config_postgres_set: exit");
    return rc;
  }
  {
    rc = c_orm_execute_raw(db, set_string);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_config_postgres_set: exit");
    return rc;
  }
}

/**
 * @brief Add support for MySQL specific session variables via ORM config (Step
 * 202).
 *
 * @param db Database connection.
 * @param session_var_string Raw session string (e.g. `SET SESSION sql_mode =
 * 'STRICT_ALL_TABLES';`).
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_config_mysql_session(c_orm_db_t *db, const char *session_var_string) {
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_config_mysql_session: entry");
  if (!db || !session_var_string) {
    LOG_DEBUG("c_orm_config_mysql_session: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_config_mysql_session: exit");
    return rc;
  }
  {
    rc = c_orm_execute_raw(db, session_var_string);
    if (rc != C_ORM_OK)
      return rc;

    LOG_DEBUG("c_orm_config_mysql_session: exit");
    return rc;
  }
}

/**
 * @brief Horizontal sharding manager.
 * @var num_shards Total number of database shards configured.
 * @var nodes Array of database connections for each shard.
 */
struct c_orm_shard_manager {
  /** @brief Total number of database shards configured. */
  size_t num_shards;
  /** @brief Array of database connections for each shard. */
  c_orm_db_t **nodes;
};

/**
 * @brief Initialize table partitioning helpers and sharding support (Steps 203,
 * 204).
 *
 * @param num_shards Total number of database shards configured.
 * @param out_manager Pointer to receive initialized manager instance.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_shard_manager_init(
    size_t num_shards, c_orm_shard_manager_t **out_manager) {
  c_orm_error_t rc;

  c_orm_shard_manager_t *manager;
  size_t i;

  LOG_DEBUG("c_orm_shard_manager_init: entry");
  if (num_shards == 0 || !out_manager) {
    LOG_DEBUG("c_orm_shard_manager_init: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_shard_manager_init: exit");
    return rc;
  }

  manager = NULL;
  rc = c_orm_system_malloc(sizeof(c_orm_shard_manager_t), (void **)&manager);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_shard_manager_init: OOM");
    LOG_DEBUG("c_orm_shard_manager_init: exit");
    return rc;
  }

  manager->num_shards = num_shards;
  manager->nodes = NULL;
  rc = c_orm_system_calloc(num_shards, sizeof(c_orm_db_t *),
                           (void **)&manager->nodes);
  if (rc != C_ORM_OK) {
    c_orm_system_free(manager);
    LOG_DEBUG("c_orm_shard_manager_init: OOM");
    LOG_DEBUG("c_orm_shard_manager_init: exit");
    return rc;
  }

  for (i = 0; i < num_shards; i++) {
    manager->nodes[i] = NULL;
  }

  *out_manager = manager;
  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_shard_manager_init: exit");
    return rc;
  }
}

/**
 * @brief Bind a database connection (node) to a shard index.
 *
 * @param manager The shard manager.
 * @param index Shard index (0 to num_shards - 1).
 * @param node Live connection to the specific database instance.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_shard_manager_add_node(
    c_orm_shard_manager_t *manager, size_t index, c_orm_db_t *node) {
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_shard_manager_add_node: entry");
  if (!manager || !node || index >= manager->num_shards) {
    rc = C_ORM_ERROR_VALIDATION;
    LOG_DEBUG("c_orm_shard_manager_add_node: exit");
    return rc;
  }
  manager->nodes[index] = node;
  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_shard_manager_add_node: exit");
    return rc;
  }
}

/**
 * @brief Implement hash-based shard routing algorithm (Step 205).
 *
 * @param manager The shard manager.
 * @param routing_key String key to hash across available shards.
 * @param out_node Pointer to receive the specific db connection to execute
 * against.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_shard_route_hash(c_orm_shard_manager_t *manager, const char *routing_key,
                       c_orm_db_t **out_node) {
  c_orm_error_t rc;

  size_t hash_index = 0;
  const char *p;

  LOG_DEBUG("c_orm_shard_route_hash: entry");
  if (!manager || !routing_key || !out_node) {
    LOG_DEBUG("c_orm_shard_route_hash: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_shard_route_hash: exit");
    return rc;
  }

  /* djb2 string hash algorithm to deterministically route key across nodes */
  for (p = routing_key; *p; p++) {
    hash_index = ((hash_index << 5) + hash_index) + (size_t)(unsigned char)*p;
  }

  hash_index = hash_index % manager->num_shards;

  *out_node = manager->nodes[hash_index];
  if (!*out_node) {
    rc = C_ORM_ERROR_NOT_FOUND;
    LOG_DEBUG("c_orm_shard_route_hash: exit");
    return rc;
  } /* Node isn't initialized yet */

  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_shard_route_hash: exit");
    return rc;
  }
}

/**
 * @brief Free resources linked to the shard manager.
 *
 * @param manager The shard manager.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_shard_manager_free(c_orm_shard_manager_t *manager) {
  c_orm_error_t rc;
  LOG_DEBUG("c_orm_shard_manager_free: entry");
  if (!manager) {
    return C_ORM_OK;
  }
  rc = c_orm_system_free(manager->nodes);
  if (rc != C_ORM_OK) {
    c_orm_system_free(manager);
    return rc;
  }
  return c_orm_system_free(manager);
}

/**
 * @brief Releases a contiguous raw buffer of `count` hydrated structs.
 * @param meta Table metadata for elements.
 * @param rows Raw contiguous buffer pointer.
 * @param count Number of hydrated elements in `rows`.
 * @return C_ORM_OK.
 */
c_orm_error_t
c_orm_api_api_raw_rows_cleanup_free(const c_orm_table_meta_t *meta, void *rows,
                                    size_t count) {
  size_t j;
  for (j = 0; j < count; ++j) {
    c_orm_api_api_row_cleanup_free(meta,
                                   (char *)rows + (j * meta->struct_size));
  }
  return c_orm_system_free(rows);
}

/**
 * @brief Execute a scatter-gather find_all query across all shards in parallel.
 *
 * @param manager The shard manager.
 * @param meta The table metadata to query.
 * @param out_array Pointer to a void* to receive the dynamically allocated
 * combined results array.
 * @param out_count Pointer to receive the total number of combined results.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_scatter_gather_generic(
    c_orm_shard_manager_t *manager, const c_orm_table_meta_t *meta,
    void **out_array, size_t *out_count) {
  c_orm_error_t rc;
  size_t total_count = 0;
  size_t total_cap = 16;
  void *total_data = NULL;
  size_t i;
  c_orm_error_t last_err = C_ORM_OK;

  LOG_DEBUG("c_orm_scatter_gather_generic: entry");
  if (!manager || !meta || !out_array || !out_count) {
    LOG_DEBUG("c_orm_scatter_gather_generic: OOM");
    rc = C_ORM_ERROR_MEMORY;
    LOG_DEBUG("c_orm_scatter_gather_generic: exit");
    return rc;
  }
  *out_array = NULL;
  *out_count = 0;

  rc = c_orm_system_malloc(total_cap * meta->struct_size, &total_data);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_scatter_gather_generic: OOM");
    LOG_DEBUG("c_orm_scatter_gather_generic: exit");
    return rc;
  }

  for (i = 0; i < manager->num_shards; i++) {
    c_orm_db_t *shard_db = manager->nodes[i];
    void *shard_array = NULL;
    size_t shard_count = 0;

    if (!shard_db)
      continue;

    rc = c_orm_find_all_generic(shard_db, meta, &shard_array, &shard_count);
    if (rc != C_ORM_OK) {
      if (rc != C_ORM_ERROR_NOT_FOUND) {
        last_err = rc;
      }
      goto scatter_next_shard;
    }
    if (shard_count > 0) {
      if (total_count + shard_count > total_cap) {
        void *new_data = NULL;
        while (total_count + shard_count > total_cap) {
          total_cap *= 2;
        }
        rc = c_orm_system_realloc(total_data, total_cap * meta->struct_size,
                                  &new_data);
        if (rc != C_ORM_OK) {
          c_orm_api_api_raw_rows_cleanup_free(meta, total_data, total_count);
          c_orm_api_api_raw_rows_cleanup_free(meta, shard_array, shard_count);
          LOG_DEBUG("c_orm_scatter_gather_generic: OOM");
          LOG_DEBUG("c_orm_scatter_gather_generic: exit");
          return rc;
        }
        total_data = new_data;
      }

      memcpy((char *)total_data + (total_count * meta->struct_size),
             shard_array, shard_count * meta->struct_size);
      c_orm_system_free(shard_array);
      total_count += shard_count;
    } else {
      c_orm_system_free(shard_array);
    }
  scatter_next_shard:;
  }

  if (last_err != C_ORM_OK && total_count == 0) {
    c_orm_system_free(total_data);
    {
      rc = last_err;
      LOG_DEBUG("c_orm_scatter_gather_generic: exit");
      return rc;
    }
  }

  *out_array = total_data;
  *out_count = total_count;
  {
    rc = C_ORM_OK;
    LOG_DEBUG("c_orm_scatter_gather_generic: exit");
    return rc;
  }
}

/**
 * @brief Escapes a string to prevent SQL injection vulnerabilities (Steps 241,
 * 242).
 *
 * Designed to sanitize input buffers bound dynamically into abstract struct
 * mapping pipelines when parameterized bindings are unavailable (e.g., dynamic
 * IN clause array construction).
 *
 * @param db Database connection handling dialect-specific escaping rules.
 * @param input Raw string to sanitize.
 * @param output Pre-allocated buffer to store escaped string.
 * @param output_size Size of the pre-allocated output buffer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY if output buffer is too
 * small.
 */
C_ORM_EXPORT c_orm_error_t c_orm_escape_string(c_orm_db_t *db,
                                               const char *input, char *output,
                                               size_t output_size) {
  size_t i = 0, j = 0;
  int is_mysql;
  LOG_DEBUG("c_orm_escape_string: entry");
  if (!db || !input || !output || output_size == 0) {
    return C_ORM_ERROR_MEMORY;
  }
  is_mysql = (db->driver_name && strcmp(db->driver_name, "mysql") == 0) ? 1 : 0;

  while (input[i] != '\0') {
    if (j >= output_size - 1) {
      return C_ORM_ERROR_MEMORY;
    }
    if (input[i] == '\'' || (is_mysql && input[i] == '\\')) {
      if (j >= output_size - 2) {
        return C_ORM_ERROR_MEMORY;
      }
      output[j++] = input[i];
      output[j++] = input[i];
    } else {
      output[j++] = input[i];
    }
    i++;
  }
  output[j] = '\0';
  LOG_DEBUG("c_orm_escape_string: exit");
  return C_ORM_OK;
}

/**
 * @brief Formats current UTC wall-clock time as `YYYY-MM-DD HH:MM:SS` and
 * returns UNIX epoch seconds.
 * @param out_iso Output 20+ byte buffer receiving `YYYY-MM-DD HH:MM:SS`.
 * @param iso_cap Capacity of `out_iso` in bytes.
 * @param out_epoch Output UNIX epoch timestamp.
 * @return C_ORM_OK on success.
 */
static c_orm_error_t c_orm_now_utc(char *out_iso, size_t iso_cap,
                                   c_orm_int64_t *out_epoch) {
  time_t now = time(NULL);
  struct tm tm_utc;
  *out_epoch = (c_orm_int64_t)now;
#if defined(_MSC_VER)
  gmtime_s(&tm_utc, &now);
#else
  tm_utc = *gmtime(&now);
#endif
  return C_ORM_SPRINTF(out_iso, iso_cap, "%04d-%02d-%02d %02d:%02d:%02d",
                       tm_utc.tm_year + 1900, tm_utc.tm_mon + 1, tm_utc.tm_mday,
                       tm_utc.tm_hour, tm_utc.tm_min, tm_utc.tm_sec);
}

/**
 * @brief Applies UTC timestamp values to `created_at` and/or `updated_at`
 * columns on `obj`.
 * @param meta Table metadata.
 * @param obj Target struct instance.
 * @param set_created Non-zero to stamp `created_at` in addition to
 * `updated_at`.
 * @return C_ORM_OK on success, or allocation error code.
 */
static c_orm_error_t c_orm_apply_timestamp_cols(const c_orm_table_meta_t *meta,
                                                void *obj, int set_created) {
  char iso[32];
  c_orm_int64_t epoch = 0;
  cdd_c_variant_t v_str;
  cdd_c_variant_t v_int;
  char **first_slot = NULL;
  size_t i;
  c_orm_error_t rc;

  rc = c_orm_now_utc(iso, sizeof(iso), &epoch);
  if (rc != C_ORM_OK) {
    return rc;
  }
  memset(&v_str, 0, sizeof(v_str));
  v_str.type = CDD_C_VARIANT_TYPE_STRING;
  v_str.value.s_val = iso;
  memset(&v_int, 0, sizeof(v_int));
  v_int.type = CDD_C_VARIANT_TYPE_INT;
  v_int.value.i_val = epoch;

  for (i = 0; i < meta->num_columns; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    if ((set_created && strcmp(col->name, "created_at") == 0) ||
        strcmp(col->name, "updated_at") == 0) {
      int is_i64 = (col->type == C_ORM_TYPE_INT64);
      const cdd_c_variant_t *vp = is_i64 ? &v_int : &v_str;
      char **sptr =
          is_i64 ? NULL : (char **)(void *)((char *)obj + col->offset);
      int was_null = (sptr && *sptr == NULL) ? 1 : 0;
      rc = c_orm_set_field_value(meta, obj, col->name, vp);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      if ((was_null * (first_slot == NULL)) != 0) {
        first_slot = sptr;
      }
    }
  }
  return C_ORM_OK;

cleanup:
  if (first_slot) {
    c_orm_system_free(*first_slot);
    *first_slot = NULL;
  }
  return rc;
}

/**
 * @brief Lifecycle before-insert hook applying `created_at` and `updated_at`
 * timestamps via `db->active_hook_meta`.
 * @param obj Target struct instance.
 * @param user_data Active `c_orm_db_t *` connection handle.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t c_orm_ts_before_insert_hook(void *obj, void *user_data) {
  c_orm_db_t *db = (c_orm_db_t *)user_data;
  if (!obj || !db || !db->active_hook_meta) {
    return C_ORM_ERROR_MEMORY;
  }
  return c_orm_apply_timestamp_cols(db->active_hook_meta, obj, 1);
}

/**
 * @brief Lifecycle before-update hook applying `updated_at` timestamp via
 * `db->active_hook_meta`.
 * @param obj Target struct instance.
 * @param user_data Active `c_orm_db_t *` connection handle.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t c_orm_ts_before_update_hook(void *obj, void *user_data) {
  c_orm_db_t *db = (c_orm_db_t *)user_data;
  if (!obj || !db || !db->active_hook_meta) {
    return C_ORM_ERROR_MEMORY;
  }
  return c_orm_apply_timestamp_cols(db->active_hook_meta, obj, 0);
}

/**
 * @brief Executes soft-delete column updates (`deleted_at` / `is_deleted`) via
 * `c_orm_update_partial`.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param obj Struct instance being soft-deleted.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t c_orm_exec_soft_delete(c_orm_db_t *db,
                                            const c_orm_table_meta_t *meta,
                                            void *obj);

/**
 * @brief Lifecycle before-delete hook executing soft-delete updates via
 * `db->active_hook_meta`.
 * @param obj Target struct instance.
 * @param user_data Active `c_orm_db_t *` connection handle.
 * @return C_ORM_OK on success, or error code on failure.
 */
c_orm_error_t c_orm_soft_delete_before_hook(void *obj, void *user_data) {
  c_orm_db_t *db = (c_orm_db_t *)user_data;
  if (!obj || !db || !db->active_hook_meta) {
    return C_ORM_ERROR_MEMORY;
  }
  return c_orm_exec_soft_delete(db, db->active_hook_meta, obj);
}

/**
 * @brief Executes soft-delete column updates (`deleted_at` / `is_deleted`) via
 * `c_orm_update_partial`.
 * @param db Database handle.
 * @param meta Table metadata.
 * @param obj Struct instance being soft-deleted.
 * @return C_ORM_OK on success, or error code on failure.
 */
static c_orm_error_t c_orm_exec_soft_delete(c_orm_db_t *db,
                                            const c_orm_table_meta_t *meta,
                                            void *obj) {
  char iso[32];
  c_orm_int64_t epoch = 0;
  const char *fields[2];
  size_t n_fields = 0;
  size_t i;
  char **del_slot = NULL;
  cdd_c_variant_t v_str;
  cdd_c_variant_t v_int;
  cdd_c_variant_t v_one;
  c_orm_error_t rc;

  rc = c_orm_now_utc(iso, sizeof(iso), &epoch);
  if (rc != C_ORM_OK) {
    return rc;
  }
  memset(&v_str, 0, sizeof(v_str));
  v_str.type = CDD_C_VARIANT_TYPE_STRING;
  v_str.value.s_val = iso;
  memset(&v_int, 0, sizeof(v_int));
  v_int.type = CDD_C_VARIANT_TYPE_INT;
  v_int.value.i_val = epoch;
  memset(&v_one, 0, sizeof(v_one));
  v_one.type = CDD_C_VARIANT_TYPE_INT;
  v_one.value.i_val = 1;

  for (i = 0; i < meta->num_columns && n_fields < 2; ++i) {
    const c_orm_column_meta_t *col = &meta->columns[i];
    if (strcmp(col->name, "deleted_at") == 0) {
      int is_i64 = (col->type == C_ORM_TYPE_INT64);
      const cdd_c_variant_t *vp = is_i64 ? &v_int : &v_str;
      char **sptr =
          is_i64 ? NULL : (char **)(void *)((char *)obj + col->offset);
      int was_null = (sptr && *sptr == NULL) ? 1 : 0;
      rc = c_orm_set_field_value(meta, obj, col->name, vp);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      if (was_null) {
        del_slot = sptr;
      }
      fields[n_fields++] = col->name;
    } else if (strcmp(col->name, "is_deleted") == 0) {
      rc = c_orm_set_field_value(meta, obj, col->name, &v_one);
      if (rc != C_ORM_OK) {
        goto cleanup;
      }
      fields[n_fields++] = col->name;
    }
  }
  rc = c_orm_update_partial(db, meta, obj, fields, n_fields);
  if (rc == C_ORM_OK) {
    return C_ORM_OK;
  }

cleanup:
  if (del_slot) {
    c_orm_system_free(*del_slot);
    *del_slot = NULL;
  }
  return rc;
}

/**
 * @brief Registers default hooks on the given table metadata to automatically
 * set 'updated_at' to the current timestamp on update, and 'created_at' on
 * insert.
 *
 * @param meta Table metadata to modify (must be mutable before first use).
 * @return C_ORM_OK on success, or C_ORM_ERROR_UNKNOWN if no timestamp columns
 * exist on `meta`.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_register_timestamp_hooks(c_orm_table_meta_t *meta) {
  size_t i;
  int found = 0;

  LOG_DEBUG("c_orm_register_timestamp_hooks: entry");
  if (!meta) {
    return C_ORM_ERROR_MEMORY;
  }
  for (i = 0; i < meta->num_columns; ++i) {
    if (strcmp(meta->columns[i].name, "created_at") == 0 ||
        strcmp(meta->columns[i].name, "updated_at") == 0) {
      found = 1;
      break;
    }
  }
  if (!found) {
    return C_ORM_ERROR_UNKNOWN;
  }
  meta->hooks[C_ORM_HOOK_BEFORE_INSERT] = c_orm_ts_before_insert_hook;
  meta->hooks[C_ORM_HOOK_BEFORE_UPDATE] = c_orm_ts_before_update_hook;
  LOG_DEBUG("c_orm_register_timestamp_hooks: exit");
  return C_ORM_OK;
}

/**
 * @brief Registers a soft-delete hook on the given table metadata.
 * Instead of deleting the row, it will update 'deleted_at' or 'is_deleted'.
 *
 * @param meta Table metadata to modify.
 * @return C_ORM_OK on success, or C_ORM_ERROR_UNKNOWN if no soft-delete column
 * exists on `meta`.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_register_soft_delete_hook(c_orm_table_meta_t *meta) {
  size_t i;
  int found = 0;

  LOG_DEBUG("c_orm_register_soft_delete_hook: entry");
  if (!meta) {
    return C_ORM_ERROR_MEMORY;
  }
  for (i = 0; i < meta->num_columns; ++i) {
    if (strcmp(meta->columns[i].name, "deleted_at") == 0 ||
        strcmp(meta->columns[i].name, "is_deleted") == 0) {
      found = 1;
      break;
    }
  }
  if (!found) {
    return C_ORM_ERROR_UNKNOWN;
  }
  meta->hooks[C_ORM_HOOK_BEFORE_DELETE] = c_orm_soft_delete_before_hook;
  LOG_DEBUG("c_orm_register_soft_delete_hook: exit");
  return C_ORM_OK;
}
#ifdef __EMSCRIPTEN__

c_orm_error_t c_orm_wasm_init_fs(c_orm_wasm_sync_cb_t callback) {
  static const char js_dispatch[] =
      "function f(s){if(d||!c)return;d=1;"
      "if(typeof dynCall_ii!='undefined'){dynCall_ii(c,s);return;}"
      "if(typeof Module!='undefined'&&Module['dynCall_ii']){"
      "Module['dynCall_ii'](c,s);return;}"
      "if(typeof wasmTable!='undefined'&&wasmTable.get){"
      "var w=wasmTable.get(c);try{w(s);}catch(t){w(BigInt(s));}}}";
  char script[640];
  c_orm_error_t rc;
  rc = C_ORM_SPRINTF(
      script, sizeof(script),
      "(function(){var c=%ld,d=0;%s"
      "var ok=0;try{try{FS.mkdir('/data');}catch(i){}"
      "if(typeof indexedDB!='undefined'){FS.mount(IDBFS,{},'/data');ok=1;}"
      "}catch(x){ok=0;}if(!ok){f(%d);return;}"
      "FS.syncfs(true,function(e){f(e?%d:%d);});})();",
      (long)(uintptr_t)callback, js_dispatch, (int)C_ORM_ERROR_IO,
      (int)C_ORM_ERROR_IO, (int)C_ORM_OK);
  if (rc != C_ORM_OK) {
    return rc;
  }
  emscripten_run_script(script);
  return C_ORM_OK;
}
#endif
