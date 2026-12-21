/**
 * @file c_orm_cache.c
 * @brief Implementation of statement caching and synchronization mutexes for
 * c-orm.
 */

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_api.h"
#include "c_orm_db.h"
#include "c_orm_log.h"
#include <stdlib.h>
#include <string.h>
#if !defined(_WIN32) && !defined(_WIN64) && !defined(EMSCRIPTEN_NO_THREADS) && !defined(C_ORM_NO_THREADS)
#include <pthread.h>
#endif
/* clang-format on */

#ifdef C_ORM_TEST_ALLOCATOR
/** @brief Test flag simulating cache mutex init failure. */
C_ORM_EXPORT int c_orm_mock_cache_init_fail = 0;
/** @brief Test flag simulating cache mutex lock failure. */
C_ORM_EXPORT int c_orm_mock_cache_lock_fail = 0;
/** @brief Test flag simulating cache mutex unlock failure. */
C_ORM_EXPORT int c_orm_mock_cache_unlock_fail = 0;
/** @brief Test flag simulating cache mutex destroy failure. */
C_ORM_EXPORT int c_orm_mock_cache_destroy_fail = 0;
#endif

#if defined(EMSCRIPTEN_NO_THREADS) || defined(C_ORM_NO_THREADS)
/**
 * @brief Allocates and initializes a no-op single-threaded synchronization
 * mutex.
 * @param out_lock Output pointer receiving allocated dummy lock token.
 * @return C_ORM_OK on success, or error code on failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_create(void **out_lock) {
  c_orm_error_t rc;
  rc = c_orm_system_malloc(1, out_lock);
  if (rc != C_ORM_OK) {
    return rc;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_init_fail) {
    c_orm_error_t frc = c_orm_system_free(*out_lock);
    *out_lock = NULL;
    if (frc != C_ORM_OK) {
      return frc;
    }
    return C_ORM_ERROR_BUSY;
  }
#endif
  return C_ORM_OK;
}

/**
 * @brief Acquires a no-op single-threaded mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY when invalid or mocked.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_lock(void *lock) {
  if (!lock) {
    return C_ORM_ERROR_BUSY;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_lock_fail) {
    return C_ORM_ERROR_BUSY;
  }
#endif
  return C_ORM_OK;
}

/**
 * @brief Releases a no-op single-threaded mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY when invalid or mocked.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_unlock(void *lock) {
  if (!lock) {
    return C_ORM_ERROR_BUSY;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_unlock_fail) {
    return C_ORM_ERROR_BUSY;
  }
#endif
  return C_ORM_OK;
}

/**
 * @brief Destroys and frees a no-op single-threaded mutex token.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or error code when mocked.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_destroy(void *lock) {
  c_orm_error_t frc;
  if (!lock) {
    return C_ORM_OK;
  }
  frc = c_orm_system_free(lock);
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_destroy_fail) {
    if (frc != C_ORM_OK) {
      return frc;
    }
    return C_ORM_ERROR_BUSY;
  }
#endif
  return frc;
}
#elif defined(_WIN32) || defined(_WIN64)
/**
 * @brief Exact ABI layout of Windows RTL_CRITICAL_SECTION (24 bytes on x86,
 * 40 bytes on x64/ARM64, pointer-aligned) without including windows.h.
 * @var DebugInfo Pointer to debug info record.
 * @var LockCount Lock contention count.
 * @var RecursionCount Owning thread recursion count.
 * @var OwningThread Handle to owning thread.
 * @var LockSemaphore Contention event handle.
 * @var SpinCount Busy-wait spin count.
 */
typedef struct c_orm_win32_critical_section {
  /** @brief Pointer to debug info record. */
  void *DebugInfo;
  /** @brief Lock contention count. */
  long LockCount;
  /** @brief Owning thread recursion count. */
  long RecursionCount;
  /** @brief Handle to owning thread. */
  void *OwningThread;
  /** @brief Contention event handle. */
  void *LockSemaphore;
  /** @brief Busy-wait spin count. */
  size_t SpinCount;
} c_orm_win32_critical_section_t;

/**
 * @brief Initializes a Win32 critical section object without windows.h.
 * @param lpCriticalSection Pointer to the critical section object.
 */
__declspec(dllimport) void __stdcall InitializeCriticalSection(
    c_orm_win32_critical_section_t *lpCriticalSection);

/**
 * @brief Waits for ownership of the specified Win32 critical section object.
 * @param lpCriticalSection Pointer to the critical section object.
 */
__declspec(dllimport) void __stdcall EnterCriticalSection(
    c_orm_win32_critical_section_t *lpCriticalSection);

/**
 * @brief Releases ownership of the specified Win32 critical section object.
 * @param lpCriticalSection Pointer to the critical section object.
 */
__declspec(dllimport) void __stdcall LeaveCriticalSection(
    c_orm_win32_critical_section_t *lpCriticalSection);

/**
 * @brief Releases all resources used by an unowned Win32 critical section.
 * @param lpCriticalSection Pointer to the critical section object.
 */
__declspec(dllimport) void __stdcall DeleteCriticalSection(
    c_orm_win32_critical_section_t *lpCriticalSection);

/**
 * @brief Allocates and initializes a Windows CRITICAL_SECTION mutex.
 * @param out_lock Output pointer receiving allocated CRITICAL_SECTION.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on allocation failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_create(void **out_lock) {
  c_orm_error_t rc;
  rc = c_orm_system_malloc(sizeof(c_orm_win32_critical_section_t), out_lock);
  if (rc != C_ORM_OK) {
    return rc;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_init_fail) {
    c_orm_error_t frc = c_orm_system_free(*out_lock);
    *out_lock = NULL;
    if (frc != C_ORM_OK) {
      return frc;
    }
    return C_ORM_ERROR_BUSY;
  }
#endif
  InitializeCriticalSection((c_orm_win32_critical_section_t *)(*out_lock));
  return C_ORM_OK;
}

/**
 * @brief Acquires a Windows CRITICAL_SECTION mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on invalid lock.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_lock(void *lock) {
  if (!lock) {
    return C_ORM_ERROR_BUSY;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_lock_fail) {
    return C_ORM_ERROR_BUSY;
  }
#endif
  EnterCriticalSection((c_orm_win32_critical_section_t *)lock);
  return C_ORM_OK;
}

/**
 * @brief Releases a Windows CRITICAL_SECTION mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on invalid lock.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_unlock(void *lock) {
  if (!lock) {
    return C_ORM_ERROR_BUSY;
  }
  LeaveCriticalSection((c_orm_win32_critical_section_t *)lock);
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_unlock_fail) {
    return C_ORM_ERROR_BUSY;
  }
#endif
  return C_ORM_OK;
}

/**
 * @brief Destroys and frees a Windows CRITICAL_SECTION mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_destroy(void *lock) {
  c_orm_error_t frc;
  if (!lock) {
    return C_ORM_OK;
  }
  DeleteCriticalSection((c_orm_win32_critical_section_t *)lock);
  frc = c_orm_system_free(lock);
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_destroy_fail) {
    if (frc != C_ORM_OK) {
      return frc;
    }
    return C_ORM_ERROR_BUSY;
  }
#endif
  return frc;
}
#else
/**
 * @brief Callback signature for POSIX mutex initialization returning
 * c_orm_error_t.
 * @param mutex Mutex pointer to initialize.
 * @param attr Optional mutex attributes pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
typedef c_orm_error_t (*c_orm_mutex_init_fn_t)(pthread_mutex_t *mutex,
                                               const pthread_mutexattr_t *attr);

/**
 * @brief Callback signature for POSIX mutex lock/unlock/destroy returning
 * c_orm_error_t.
 * @param mutex Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
typedef c_orm_error_t (*c_orm_mutex_op_fn_t)(pthread_mutex_t *mutex);

/**
 * @brief Branchlessly maps a POSIX pthread status code (0 = success, non-zero =
 * errno) to C_ORM_OK or C_ORM_ERROR_BUSY.
 * @param prc Return code from a POSIX pthread_mutex_* call.
 * @return C_ORM_OK when prc is 0, or C_ORM_ERROR_BUSY otherwise.
 */
static c_orm_error_t c_orm_calc_pthread_err(int prc) {
  unsigned int u = (unsigned int)prc;
  unsigned int nz = ((u | (~u + 1U)) >> (sizeof(unsigned int) * 8U - 1U)) & 1U;
  return (c_orm_error_t)(nz * (unsigned int)C_ORM_ERROR_BUSY);
}

/**
 * @brief Default POSIX pthread_mutex_init wrapper returning c_orm_error_t.
 * @param mutex Mutex pointer to initialize.
 * @param attr Optional mutex attributes pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
static c_orm_error_t
c_orm_default_pthread_init(pthread_mutex_t *mutex,
                           const pthread_mutexattr_t *attr) {
  if (!mutex) {
    return C_ORM_ERROR_BUSY;
  }
  return c_orm_calc_pthread_err(pthread_mutex_init(mutex, attr));
}

/**
 * @brief Default POSIX pthread_mutex_lock wrapper returning c_orm_error_t.
 * @param mutex Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
static c_orm_error_t c_orm_default_pthread_lock(pthread_mutex_t *mutex) {
  if (!mutex) {
    return C_ORM_ERROR_BUSY;
  }
  return c_orm_calc_pthread_err(pthread_mutex_lock(mutex));
}

/**
 * @brief Default POSIX pthread_mutex_unlock wrapper returning c_orm_error_t.
 * @param mutex Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
static c_orm_error_t c_orm_default_pthread_unlock(pthread_mutex_t *mutex) {
  if (!mutex) {
    return C_ORM_ERROR_BUSY;
  }
  return c_orm_calc_pthread_err(pthread_mutex_unlock(mutex));
}

/**
 * @brief Default POSIX pthread_mutex_destroy wrapper returning c_orm_error_t.
 * @param mutex Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
static c_orm_error_t c_orm_default_pthread_destroy(pthread_mutex_t *mutex) {
  if (!mutex) {
    return C_ORM_ERROR_BUSY;
  }
  return c_orm_calc_pthread_err(pthread_mutex_destroy(mutex));
}

#ifdef C_ORM_TEST_ALLOCATOR
/** @brief Test hook for mutex initialization. */
C_ORM_EXPORT c_orm_mutex_init_fn_t c_orm_mutex_init_ptr =
    c_orm_default_pthread_init;
/** @brief Test hook for mutex locking. */
C_ORM_EXPORT c_orm_mutex_op_fn_t c_orm_mutex_lock_ptr =
    c_orm_default_pthread_lock;
/** @brief Test hook for mutex unlocking. */
C_ORM_EXPORT c_orm_mutex_op_fn_t c_orm_mutex_unlock_ptr =
    c_orm_default_pthread_unlock;
/** @brief Test hook for mutex destruction. */
C_ORM_EXPORT c_orm_mutex_op_fn_t c_orm_mutex_destroy_ptr =
    c_orm_default_pthread_destroy;
#endif

/**
 * @brief Allocates and initializes a POSIX pthread mutex.
 * @param out_lock Output pointer receiving allocated pthread_mutex_t.
 * @return C_ORM_OK on success, C_ORM_ERROR_MEMORY on OOM, or C_ORM_ERROR_BUSY
 * on pthread failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_create(void **out_lock) {
  c_orm_error_t rc;
  rc = c_orm_system_malloc(sizeof(pthread_mutex_t), out_lock);
  if (rc != C_ORM_OK) {
    return rc;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_init_fail) {
    c_orm_error_t frc = c_orm_system_free(*out_lock);
    *out_lock = NULL;
    if (frc != C_ORM_OK) {
      return frc;
    }
    return C_ORM_ERROR_BUSY;
  }
  rc = c_orm_mutex_init_ptr((pthread_mutex_t *)(*out_lock), NULL);
  if (rc != C_ORM_OK) {
    c_orm_error_t frc = c_orm_system_free(*out_lock);
    *out_lock = NULL;
    if (frc != C_ORM_OK) {
      return frc;
    }
    return rc;
  }
#else
  rc = c_orm_default_pthread_init((pthread_mutex_t *)(*out_lock), NULL);
  if (rc != C_ORM_OK) {
    c_orm_error_t frc = c_orm_system_free(*out_lock);
    *out_lock = NULL;
    if (frc != C_ORM_OK) {
      return frc;
    }
    return rc;
  }
#endif
  return C_ORM_OK;
}

/**
 * @brief Acquires a POSIX pthread mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_lock(void *lock) {
  if (!lock) {
    return C_ORM_ERROR_BUSY;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_lock_fail) {
    return C_ORM_ERROR_BUSY;
  }
  return c_orm_mutex_lock_ptr((pthread_mutex_t *)lock);
#else
  return c_orm_default_pthread_lock((pthread_mutex_t *)lock);
#endif
}

/**
 * @brief Releases a POSIX pthread mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or C_ORM_ERROR_BUSY on failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_unlock(void *lock) {
  if (!lock) {
    return C_ORM_ERROR_BUSY;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_cache_unlock_fail) {
    c_orm_error_t urc = c_orm_mutex_unlock_ptr((pthread_mutex_t *)lock);
    return (c_orm_error_t)((urc == C_ORM_OK) * (int)C_ORM_ERROR_BUSY +
                           (urc != C_ORM_OK) * (int)urc);
  }
  return c_orm_mutex_unlock_ptr((pthread_mutex_t *)lock);
#else
  return c_orm_default_pthread_unlock((pthread_mutex_t *)lock);
#endif
}

/**
 * @brief Destroys and frees a POSIX pthread mutex.
 * @param lock Mutex pointer.
 * @return C_ORM_OK on success, or error code on failure.
 */
C_ORM_EXPORT c_orm_error_t c_orm_mutex_destroy(void *lock) {
  c_orm_error_t rc;
  if (!lock) {
    return C_ORM_OK;
  }
#ifdef C_ORM_TEST_ALLOCATOR
  rc = c_orm_mutex_destroy_ptr((pthread_mutex_t *)lock);
  if (rc != C_ORM_OK) {
    c_orm_error_t frc = c_orm_system_free(lock);
    if (frc != C_ORM_OK) {
      return frc;
    }
    return rc;
  }
  if (c_orm_mock_cache_destroy_fail) {
    c_orm_error_t frc = c_orm_system_free(lock);
    if (frc != C_ORM_OK) {
      return frc;
    }
    return C_ORM_ERROR_BUSY;
  }
#else
  rc = c_orm_default_pthread_destroy((pthread_mutex_t *)lock);
  if (rc != C_ORM_OK) {
    c_orm_error_t frc = c_orm_system_free(lock);
    if (frc != C_ORM_OK) {
      return frc;
    }
    return rc;
  }
#endif
  return c_orm_system_free(lock);
}
#endif

/**
 * @brief Finalizes a prepared statement during error cleanup.
 * @param db Database connection handle.
 * @param q Prepared query handle.
 * @return C_ORM_OK on success, or driver finalize error code.
 */
static c_orm_error_t cache_stmt_cleanup_free(c_orm_db_t *db, c_orm_query_t *q) {
  return db->vtable->finalize(q);
}

/**
 * @brief Releases the cache mutex during error cleanup.
 * @param lock Cache mutex pointer.
 * @return C_ORM_OK on success, or mutex unlock error code.
 */
static c_orm_error_t cache_lock_cleanup_free(void *lock) {
  return c_orm_mutex_unlock(lock);
}

/**
 * @brief Structure representing a cached statement entry.
 */
typedef struct c_orm_stmt_entry {
  char *sql;            /**< @brief The SQL string associated with this query */
  c_orm_query_t *query; /**< @brief The prepared query object */
  struct c_orm_stmt_entry
      *next; /**< @brief Pointer to the next entry in the LRU list */
  struct c_orm_stmt_entry
      *prev;  /**< @brief Pointer to the previous entry in the LRU list */
  int in_use; /**< @brief Flag indicating if the entry is currently in use */
} c_orm_stmt_entry_t;

/**
 * @brief Structure representing the statement cache.
 */
typedef struct {
  size_t capacity; /**< @brief Maximum number of entries allowed in the cache */
  size_t count;    /**< @brief Current number of entries in the cache */
  c_orm_stmt_entry_t
      *head; /**< @brief Pointer to the most recently used entry */
  c_orm_stmt_entry_t
      *tail;  /**< @brief Pointer to the least recently used entry */
  void *lock; /**< @brief Mutex lock for thread safety */
} c_orm_stmt_cache_t;

/**
 * @brief Enables statement caching for the specified database connection.
 *
 * @param db The database connection.
 * @param cache_size The maximum number of statements to cache.
 * @return c_orm_error_t result code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_enable_statement_caching(c_orm_db_t *db,
                                                          size_t cache_size) {
  c_orm_stmt_cache_t *cache = NULL;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_enable_statement_caching: entry");

  if (!db) {
    LOG_DEBUG("c_orm_enable_statement_caching: invalid arguments");
    return C_ORM_ERROR_MEMORY;
  }
  if (db->stmt_cache) {
    LOG_DEBUG("c_orm_enable_statement_caching: already enabled");
    return C_ORM_OK;
  }
  if (cache_size == 0) {
    cache_size = 128;
  }

  rc = c_orm_system_malloc(sizeof(c_orm_stmt_cache_t), (void **)&cache);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_enable_statement_caching: OOM for cache");
    return rc;
  }

  cache->capacity = cache_size;
  cache->count = 0;
  cache->head = NULL;
  cache->tail = NULL;
  cache->lock = NULL;

  rc = c_orm_mutex_create(&cache->lock);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_enable_statement_caching: mutex init failed");
    c_orm_system_free(cache);
    return rc;
  }

  db->stmt_cache = cache;
  LOG_DEBUG("c_orm_enable_statement_caching: exit");
  return C_ORM_OK;
}

/**
 * @brief Disables statement caching for the specified database connection.
 *
 * @param db The database connection.
 * @return c_orm_error_t result code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_disable_statement_caching(c_orm_db_t *db) {
  c_orm_stmt_cache_t *cache;
  c_orm_stmt_entry_t *entry, *next;
  c_orm_error_t modality_rc = C_ORM_OK;
  c_orm_error_t rc;
  c_orm_error_t unlock_rc;
  c_orm_error_t destroy_rc;

  LOG_DEBUG("c_orm_disable_statement_caching: entry");

  if (db && db->modality_lock) {
    modality_rc = c_orm_mutex_destroy(db->modality_lock);
    db->modality_lock = NULL;
  }

  if (!db || !db->stmt_cache) {
    LOG_DEBUG("c_orm_disable_statement_caching: not enabled or invalid args");
    return modality_rc;
  }
  cache = (c_orm_stmt_cache_t *)db->stmt_cache;

  rc = c_orm_mutex_lock(cache->lock);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_disable_statement_caching: mutex lock failed");
    return rc;
  }
  entry = cache->head;
  while (entry) {
    next = entry->next;
    rc = db->vtable->finalize(entry->query);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_disable_statement_caching: finalize failed");
      entry->prev = NULL;
      cache->head = entry;
      unlock_rc = c_orm_mutex_unlock(cache->lock);
      if (unlock_rc != C_ORM_OK) {
        return unlock_rc;
      }
      return rc;
    }
    c_orm_system_free(entry->sql);
    c_orm_system_free(entry);
    cache->count--;
    entry = next;
  }
  unlock_rc = c_orm_mutex_unlock(cache->lock);
  if (unlock_rc != C_ORM_OK) {
    c_orm_mutex_destroy(cache->lock);
    c_orm_system_free(cache);
    db->stmt_cache = NULL;
    return unlock_rc;
  }
  destroy_rc = c_orm_mutex_destroy(cache->lock);
  if (destroy_rc != C_ORM_OK) {
    c_orm_system_free(cache);
    db->stmt_cache = NULL;
    return destroy_rc;
  }
  db->stmt_cache = NULL;
  LOG_DEBUG("c_orm_disable_statement_caching: exit");
  rc = c_orm_system_free(cache);
  return rc != C_ORM_OK ? rc : modality_rc;
}

/**
 * @brief Prepares a statement, utilizing the cache if enabled.
 *
 * @param db The database connection.
 * @param sql The SQL statement to prepare.
 * @param out_query Pointer to store the prepared query object.
 * @return c_orm_error_t result code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_prepare_cached(c_orm_db_t *db, const char *sql,
                                                c_orm_query_t **out_query) {
  c_orm_stmt_cache_t *cache;
  c_orm_stmt_entry_t *entry = NULL;
  c_orm_stmt_entry_t *evict;
  size_t sql_len;
  c_orm_error_t err;
  c_orm_error_t rc;
  c_orm_error_t unlock_rc;

  LOG_DEBUG("c_orm_prepare_cached: entry");

  if (!db || !sql || !out_query) {
    LOG_DEBUG("c_orm_prepare_cached: invalid arguments");
    return C_ORM_ERROR_MEMORY;
  }
  *out_query = NULL;

  if (!db->stmt_cache) {
    rc = db->vtable->prepare(db, sql, out_query);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_prepare_cached: direct prepare failed");
      return rc;
    }
    LOG_DEBUG("c_orm_prepare_cached: cache not enabled, direct prepare exit");
    return rc;
  }

  cache = (c_orm_stmt_cache_t *)db->stmt_cache;

  rc = c_orm_mutex_lock(cache->lock);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_prepare_cached: mutex lock failed");
    return rc;
  }
  entry = cache->head;
  while (entry) {
    if (!entry->in_use && strcmp(entry->sql, sql) == 0) {
      rc = db->vtable->reset(entry->query);
      if (rc != C_ORM_OK) {
        LOG_DEBUG("c_orm_prepare_cached: reset failed");
        cache_lock_cleanup_free(cache->lock);
        return rc;
      }
      /* Found! Mark in use and move to front of LRU */
      entry->in_use = 1;

      if (entry != cache->head) {
        /* Unlink */
        entry->prev->next = entry->next;
        if (entry->next) {
          entry->next->prev = entry->prev;
        }
        if (entry == cache->tail) {
          cache->tail = entry->prev;
        }

        /* Re-insert at head */
        entry->next = cache->head;
        entry->prev = NULL;
        cache->head->prev = entry;
        cache->head = entry;
      }

      *out_query = entry->query;
      LOG_DEBUG("c_orm_prepare_cached: found in cache exit");
      return c_orm_mutex_unlock(cache->lock);
    }
    entry = entry->next;
  }

  /* Not found or all in use. Prepare new query. */
  err = db->vtable->prepare(db, sql, out_query);
  if (err != C_ORM_OK) {
    unlock_rc = c_orm_mutex_unlock(cache->lock);
    if (unlock_rc != C_ORM_OK) {
      return unlock_rc;
    }
    LOG_DEBUG("c_orm_prepare_cached: prepare failed exit");
    return err;
  }

  /* Create cache entry */
  entry = NULL;
  rc = c_orm_system_malloc(sizeof(c_orm_stmt_entry_t), (void **)&entry);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_prepare_cached: OOM for cache entry");
    goto cleanup_miss;
  }

  sql_len = strlen(sql);
  entry->sql = NULL;
  rc = c_orm_system_malloc(sql_len + 1, (void **)&entry->sql);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_prepare_cached: OOM for cache entry sql");
    goto cleanup_miss;
  }
  memcpy(entry->sql, sql, sql_len + 1);

  entry->query = *out_query;
  entry->in_use = 1;

  /* Insert at head */
  entry->next = cache->head;
  entry->prev = NULL;
  if (cache->head) {
    cache->head->prev = entry;
  } else {
    cache->tail = entry;
  }
  cache->head = entry;
  cache->count++;

  /* Evict if capacity exceeded. Only evict items NOT in use! */
  if (cache->count > cache->capacity) {
    evict = cache->tail;
    while (evict) {
      if (!evict->in_use) {
        c_orm_query_t *evict_q = evict->query;
        evict->prev->next = evict->next;
        if (evict->next) {
          evict->next->prev = evict->prev;
        }
        if (evict == cache->tail) {
          cache->tail = evict->prev;
        }

        c_orm_system_free(evict->sql);
        c_orm_system_free(evict);
        cache->count--;
        rc = db->vtable->finalize(evict_q);
        if (rc != C_ORM_OK) {
          LOG_DEBUG("c_orm_prepare_cached: finalize failed during eviction");
          unlock_rc = c_orm_mutex_unlock(cache->lock);
          if (unlock_rc != C_ORM_OK) {
            return unlock_rc;
          }
          return rc;
        }
        break;
      }
      evict = evict->prev;
    }
  }

  LOG_DEBUG("c_orm_prepare_cached: added to cache exit");
  return c_orm_mutex_unlock(cache->lock);

cleanup_miss: {
  c_orm_query_t *tmp_q = *out_query;
  *out_query = NULL;
  c_orm_system_free(entry);
  cache_stmt_cleanup_free(db, tmp_q);
  cache_lock_cleanup_free(cache->lock);
  return rc;
}
}

#ifdef C_ORM_TEST_ALLOCATOR
/**
 * @brief Flag to simulate cached finalize failure.
 */
C_ORM_EXPORT int c_orm_mock_finalize_cached_fail = 0;

/**
 * @brief Countdown counter to simulate cached finalize failure.
 */
C_ORM_EXPORT int c_orm_mock_finalize_cached_countdown = -1;
#endif /* C_ORM_TEST_ALLOCATOR */

/**
 * @brief Finalizes a cached statement, releasing it back to the cache pool.
 *
 * @param db The database connection.
 * @param query The prepared query object to finalize.
 * @return c_orm_error_t result code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_finalize_cached(c_orm_db_t *db,
                                                 c_orm_query_t *query) {
  c_orm_stmt_cache_t *cache;
  c_orm_stmt_entry_t *entry;
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_finalize_cached: entry");

  if (!db || !query) {
    LOG_DEBUG("c_orm_finalize_cached: invalid arguments");
    return C_ORM_ERROR_MEMORY;
  }

#ifdef C_ORM_TEST_ALLOCATOR
  if (c_orm_mock_finalize_cached_fail) {
    LOG_DEBUG("c_orm_finalize_cached: mock failure");
    return C_ORM_ERROR_UNKNOWN;
  }

  if (c_orm_mock_finalize_cached_countdown >= 0) {
    if (c_orm_mock_finalize_cached_countdown == 0) {
      c_orm_mock_finalize_cached_countdown = -1;
      LOG_DEBUG("c_orm_finalize_cached: mock countdown failure");
      return C_ORM_ERROR_UNKNOWN;
    }
    c_orm_mock_finalize_cached_countdown--;
  }
#endif

  if (!db->stmt_cache) {
    rc = db->vtable->finalize(query);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_finalize_cached: direct finalize failed");
      return rc;
    }
    LOG_DEBUG("c_orm_finalize_cached: cache not enabled, direct finalize exit");
    return rc;
  }

  cache = (c_orm_stmt_cache_t *)db->stmt_cache;

  rc = c_orm_mutex_lock(cache->lock);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_finalize_cached: mutex lock failed");
    return rc;
  }
  entry = cache->head;
  while (entry) {
    if (entry->query == query) {
      entry->in_use = 0; /* Release back to pool */
      LOG_DEBUG("c_orm_finalize_cached: released to cache exit");
      return c_orm_mutex_unlock(cache->lock);
    }
    entry = entry->next;
  }
  {
    c_orm_error_t unlock_rc = c_orm_mutex_unlock(cache->lock);

    /* Query not managed by cache, finalize normally */
    rc = db->vtable->finalize(query);
    if (unlock_rc != C_ORM_OK) {
      return unlock_rc;
    }
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_finalize_cached: normal finalize failed");
      return rc;
    }
    LOG_DEBUG("c_orm_finalize_cached: direct finalize exit");
    return rc;
  }
}
