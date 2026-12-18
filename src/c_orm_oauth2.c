/**
 * @file c_orm_oauth2.c
 * @brief Implementation of OAuth 2.0 token JSON parsing and database
 * persistence.
 */

/* clang-format off */
#include "c_orm_safe_crt.h"
#include "c_orm_fs.h"
#include "c_orm_oauth2_internal.h"
#include "c_orm_api.h"
#include "c_orm_uuid.h"
#include "c_orm_sqlite.h"
#include "c_orm_postgres.h"
#include "c_orm_mysql.h"
#include "c_orm_log.h"
#include "c_cdd/json_dom.h"
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
/* clang-format on */

/**
 * @brief Constant-time string equality check to prevent timing side-channels.
 * @param a First null-terminated string.
 * @param b Second null-terminated string.
 * @return 1 if equal, 0 otherwise.
 */
static int oauth2_calc_constant_time_eq(const char *a, const char *b) {
  size_t len_a = strlen(a);
  size_t len_b = strlen(b);
  size_t i;
  unsigned char diff = (unsigned char)(len_a != len_b);
  for (i = 0; i < len_a; ++i) {
    unsigned char cb = (i < len_b) ? (unsigned char)b[i] : 0U;
    diff |= (unsigned char)((unsigned char)a[i] ^ cb);
  }
  return (diff == 0U) ? 1 : 0;
}

/**
 * @brief Frees a `JSON_Value` tree and returns `C_ORM_OK`.
 * @param val Root JSON value to free (safe if NULL).
 * @return `C_ORM_OK`.
 */
static c_orm_error_t oauth2_json_value_free(JSON_Value *val) {
  cdd_c_error_t jrc = cdd_json_value_free(val);
  return (c_orm_error_t)((jrc != CDD_C_SUCCESS) * (int)C_ORM_ERROR_UNKNOWN);
}

/**
 * @brief Releases heap-allocated string fields on a parsed OAuth2 token.
 * @param tok Token struct whose string fields should be freed and cleared.
 * @return C_ORM_OK.
 */
static c_orm_error_t oauth2_token_strings_free(c_orm_oauth2_token_t *tok) {
  c_orm_system_free(tok->access_token);
  c_orm_system_free(tok->refresh_token);
  c_orm_system_free(tok->token_type);
  c_orm_system_free(tok->user_id);
  c_orm_system_free(tok->scopes);
  tok->access_token = NULL;
  tok->refresh_token = NULL;
  tok->token_type = NULL;
  tok->user_id = NULL;
  tok->scopes = NULL;
  return C_ORM_OK;
}

/**
 * @brief Reads an optional JSON numeric field as int32_t.
 * @param obj The JSON object.
 * @param key The key name to look up.
 * @param out_i32 Output pointer receiving the truncated integer when present.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t oauth2_copy_json_int32_field(const JSON_Object *obj,
                                                  const char *key,
                                                  int32_t *out_i32) {
  double val = 0.0;
  if (cdd_json_object_get_number(obj, key, &val) != CDD_C_SUCCESS) {
    return C_ORM_OK;
  }
  *out_i32 = (int32_t)val;
  return C_ORM_OK;
}

/**
 * @brief Duplicates a JSON string field into a newly allocated buffer.
 * @param obj The JSON object.
 * @param key The key name to look up.
 * @param out_str Output pointer receiving the duplicated string.
 * @return C_ORM_OK on success, or C_ORM_ERROR_MEMORY on OOM.
 */
static c_orm_error_t copy_json_string_field(const JSON_Object *obj,
                                            const char *key, char **out_str) {
  const char *val = NULL;
  if (cdd_json_object_get_string(obj, key, &val) != CDD_C_SUCCESS) {
    return C_ORM_OK;
  }
  {
    size_t len = strlen(val);
    char *copy = NULL;
    c_orm_error_t rc = c_orm_system_malloc(len + 1, (void **)&copy);
    if (rc != C_ORM_OK) {
      LOG_DEBUG("copy_json_string_field: OOM");
      return rc;
    }
    memcpy(copy, val, len + 1);
    *out_str = copy;
  }
  return C_ORM_OK;
}

/**
 * @brief Checks if an OAuth2 token is valid based on its expiration.
 * @param token The token to check.
 * @param current_time The current time timestamp.
 * @param out_is_valid Pointer to store the validity status.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_oauth2_is_token_valid(const c_orm_oauth2_token_t *token,
                            int64_t current_time, int *out_is_valid) {
  LOG_DEBUG("c_orm_oauth2_is_token_valid: entered");
  if (!token || !out_is_valid) {
    LOG_DEBUG("c_orm_oauth2_is_token_valid: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  if ((token->created_at + token->expires_in) > current_time) {
    *out_is_valid = 1;
  } else {
    *out_is_valid = 0;
  }

  LOG_DEBUG("c_orm_oauth2_is_token_valid: exiting");
  return C_ORM_OK;
}

/**
 * @brief Parses an OAuth2 token from a JSON string.
 * @param json The JSON string.
 * @param out_token Pointer to store the parsed token.
 * @return C_ORM_OK on success, C_ORM_ERROR_PARSE on malformed JSON, or
 * C_ORM_ERROR_MEMORY on OOM.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_token_parse_json(
    const char *json, c_orm_oauth2_token_t *out_token) {
  JSON_Value *root_val = NULL;
  JSON_Object *obj = NULL;
  cdd_c_error_t jrc;
  c_orm_error_t rc = C_ORM_OK;

  LOG_DEBUG("c_orm_oauth2_token_parse_json: entered");

  if (!json || !out_token) {
    LOG_DEBUG("c_orm_oauth2_token_parse_json: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  memset(out_token, 0, sizeof(*out_token));

  jrc = cdd_json_parse_string(json, &root_val);
  if (jrc != CDD_C_SUCCESS) {
    return (jrc == CDD_C_ERROR_MEMORY) ? C_ORM_ERROR_MEMORY : C_ORM_ERROR_PARSE;
  }

  if (root_val->type != JSONObject) {
    rc = C_ORM_ERROR_PARSE;
    goto token_parse_cleanup;
  }
  obj = root_val->object_val;

  rc = copy_json_string_field(obj, "access_token", &out_token->access_token);
  if (rc != C_ORM_OK) {
    goto token_parse_cleanup;
  }
  rc = copy_json_string_field(obj, "refresh_token", &out_token->refresh_token);
  if (rc != C_ORM_OK) {
    goto token_parse_cleanup;
  }
  rc = copy_json_string_field(obj, "token_type", &out_token->token_type);
  if (rc != C_ORM_OK) {
    goto token_parse_cleanup;
  }
  rc = oauth2_copy_json_int32_field(obj, "expires_in", &out_token->expires_in);

token_parse_cleanup: {
  c_orm_error_t jfree_rc = oauth2_json_value_free(root_val);
  rc = (c_orm_error_t)((rc != C_ORM_OK) * (int)rc +
                       (rc == C_ORM_OK) * (int)jfree_rc);
  if (rc != C_ORM_OK) {
    oauth2_token_strings_free(out_token);
  }
  LOG_DEBUG("c_orm_oauth2_token_parse_json: exiting");
  return rc;
}
}
/**
 * @brief Gets the current timestamp.
 * @param out_timestamp Pointer to store the timestamp.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_oauth2_get_current_timestamp(int64_t *out_timestamp) {
  LOG_DEBUG("c_orm_oauth2_get_current_timestamp: entered");
  if (!out_timestamp) {
    LOG_DEBUG("c_orm_oauth2_get_current_timestamp: validation error");
    return C_ORM_ERROR_VALIDATION;
  }
  *out_timestamp = (int64_t)time(NULL);
  LOG_DEBUG("c_orm_oauth2_get_current_timestamp: exiting");
  return C_ORM_OK;
}

/**
 * @brief Calculates the expiration timestamp for a token.
 * @param current_timestamp The current timestamp.
 * @param expires_in The token's expiration duration.
 * @param out_expiration Pointer to store the expiration timestamp.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_calculate_expiration(
    int64_t current_timestamp, int32_t expires_in, int64_t *out_expiration) {
  LOG_DEBUG("c_orm_oauth2_calculate_expiration: entered");
  if (!out_expiration) {
    LOG_DEBUG("c_orm_oauth2_calculate_expiration: validation error");
    return C_ORM_ERROR_VALIDATION;
  }
  *out_expiration = current_timestamp + (int64_t)expires_in;
  LOG_DEBUG("c_orm_oauth2_calculate_expiration: exiting");
  return C_ORM_OK;
}

/**
 * @brief Checks whether `db` uses the SQLite driver vtable.
 * @param db Validated non-null database handle.
 * @param out_is_sqlite Output flag set to 1 if `db->vtable` matches SQLite
 * vtable, 0 otherwise.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t oauth2_is_sqlite_db(const c_orm_db_t *db,
                                         int *out_is_sqlite) {
  const c_orm_driver_vtable_t *sqlite_vt = NULL;
  c_orm_error_t vrc = c_orm_sqlite_get_vtable(&sqlite_vt);
  *out_is_sqlite = ((vrc == C_ORM_OK) & (db->vtable == sqlite_vt)) ? 1 : 0;
  return C_ORM_OK;
}

/**
 * @brief Creates necessary tables for OAuth2 support.
 * @param db The database connection.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_create_tables(c_orm_db_t *db) {
  c_orm_error_t rc;
  int is_sqlite = 0;

  LOG_DEBUG("c_orm_oauth2_create_tables: entered");

  if (!db || !db->vtable) {
    LOG_DEBUG("c_orm_oauth2_create_tables: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  rc = oauth2_is_sqlite_db(db, &is_sqlite);
  if (is_sqlite) {
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS users ("
                               "id TEXT PRIMARY KEY, "
                               "username TEXT UNIQUE, "
                               "password_hash TEXT, "
                               "salt TEXT);");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: users table creation error");
      return rc;
    }
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS tokens ("
                               "access_token TEXT PRIMARY KEY, "
                               "refresh_token TEXT, "
                               "token_type TEXT, "
                               "expires_in INTEGER, "
                               "created_at INTEGER, "
                               "user_id TEXT, "
                               "scopes TEXT, "
                               "FOREIGN KEY(user_id) REFERENCES users(id));");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: tokens table creation error");
      return rc;
    }
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS clients ("
                               "id TEXT PRIMARY KEY, "
                               "client_secret TEXT, "
                               "redirect_uris TEXT, "
                               "scopes TEXT, "
                               "grant_types TEXT);");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: clients table creation error");
      return rc;
    }
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS auth_codes ("
                               "code TEXT PRIMARY KEY, "
                               "client_id TEXT, "
                               "redirect_uri TEXT, "
                               "user_id TEXT, "
                               "expires_at INTEGER, "
                               "scopes TEXT);");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: auth_codes table creation error");
      return rc;
    }
    LOG_DEBUG("c_orm_oauth2_create_tables: exiting");
    return C_ORM_OK;
  } else {
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS users ("
                               "id VARCHAR(255) PRIMARY KEY, "
                               "username VARCHAR(255) UNIQUE, "
                               "password_hash VARCHAR(255), "
                               "salt VARCHAR(255));");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: users table creation error");
      return rc;
    }
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS tokens ("
                               "access_token VARCHAR(255) PRIMARY KEY, "
                               "refresh_token VARCHAR(255), "
                               "token_type VARCHAR(255), "
                               "expires_in INT, "
                               "created_at BIGINT, "
                               "user_id VARCHAR(255), "
                               "scopes VARCHAR(255), "
                               "FOREIGN KEY(user_id) REFERENCES users(id));");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: tokens table creation error");
      return rc;
    }
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS clients ("
                               "id VARCHAR(255) PRIMARY KEY, "
                               "client_secret VARCHAR(255), "
                               "redirect_uris VARCHAR(255), "
                               "scopes VARCHAR(255), "
                               "grant_types VARCHAR(255));");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: clients table creation error");
      return rc;
    }
    rc = c_orm_execute_raw(db, "CREATE TABLE IF NOT EXISTS auth_codes ("
                               "code VARCHAR(255) PRIMARY KEY, "
                               "client_id VARCHAR(255), "
                               "redirect_uri VARCHAR(255), "
                               "user_id VARCHAR(255), "
                               "expires_at BIGINT, "
                               "scopes VARCHAR(255));");
    if (rc != C_ORM_OK) {
      LOG_DEBUG("c_orm_oauth2_create_tables: auth_codes table creation error");
      return rc;
    }
    LOG_DEBUG("c_orm_oauth2_create_tables: exiting");
    return C_ORM_OK;
  }
}

/**
 * @brief User table columns.
 */
static const c_orm_column_meta_t user_cols[] = {
    {"id", C_ORM_TYPE_STRING, offsetof(c_orm_user_t, id), true, false, NULL,
     false, false, 0, 0, 0, 0},
    {"username", C_ORM_TYPE_STRING, offsetof(c_orm_user_t, username), false,
     false, NULL, false, false, 0, 0, 0, 0},
    {"password_hash", C_ORM_TYPE_STRING, offsetof(c_orm_user_t, password_hash),
     false, true, NULL, false, true, 0, 0, 0, 0},
    {"salt", C_ORM_TYPE_STRING, offsetof(c_orm_user_t, salt), false, true, NULL,
     false, false, 0, 0, 0, 0}};

/**
 * @brief User table metadata.
 */
C_ORM_EXPORT const c_orm_table_meta_t c_orm_user_meta = {
    "users",
    user_cols,
    4,
    sizeof(c_orm_user_t),
    "SELECT * FROM users",
    "SELECT * FROM users WHERE id = ?",
    "INSERT INTO users (id, username, password_hash, salt) VALUES (?, ?, ?, ?)",
    "UPDATE users SET username = ?, password_hash = ?, salt = ? WHERE id = ?",
    "DELETE FROM users WHERE id = ?",
    "SELECT * FROM users WHERE id = ? FOR UPDATE",
    false,
    false,
    0,
    0,
    {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL},
    NULL,
    0};

/**
 * @brief Token table columns.
 */
static const c_orm_column_meta_t token_cols[] = {
    {"access_token", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_token_t, access_token), true, false, NULL, false,
     true, 0, 0, 0, 0},
    {"refresh_token", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_token_t, refresh_token), false, true, NULL, false,
     true, 0, 0, 0, 0},
    {"token_type", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_token_t, token_type), false, true, NULL, false,
     false, 0, 0, 0, 0},
    {"expires_in", C_ORM_TYPE_INT32, offsetof(c_orm_oauth2_token_t, expires_in),
     false, false, NULL, false, false, 0, 0, 0, 0},
    {"created_at", C_ORM_TYPE_INT64, offsetof(c_orm_oauth2_token_t, created_at),
     false, false, NULL, false, false, 0, 0, 0, 0},
    {"user_id", C_ORM_TYPE_STRING, offsetof(c_orm_oauth2_token_t, user_id),
     false, true, "users", false, false, 0, 0, 0, 0},
    {"scopes", C_ORM_TYPE_STRING, offsetof(c_orm_oauth2_token_t, scopes), false,
     true, NULL, false, false, 0, 0, 0, 0}};

/**
 * @brief Token table metadata.
 */
C_ORM_EXPORT const c_orm_table_meta_t c_orm_token_meta = {
    "tokens",
    token_cols,
    7,
    sizeof(c_orm_oauth2_token_t),
    "SELECT * FROM tokens",
    "SELECT * FROM tokens WHERE access_token = ?",
    "INSERT INTO tokens (access_token, refresh_token, token_type, expires_in, "
    "created_at, user_id, scopes) VALUES (?, ?, ?, ?, ?, ?, ?)",
    "UPDATE tokens SET refresh_token = ?, token_type = ?, expires_in = ?, "
    "created_at = ?, user_id = ?, scopes = ? WHERE access_token = ?",
    "DELETE FROM tokens WHERE access_token = ?",
    "SELECT * FROM tokens WHERE access_token = ? FOR UPDATE",
    false,
    true,
    offsetof(c_orm_oauth2_token_t, created_at),
    offsetof(c_orm_oauth2_token_t, expires_in),
    {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL},
    NULL,
    0};

/**
 * @brief Client table columns.
 */
static const c_orm_column_meta_t client_cols[] = {
    {"id", C_ORM_TYPE_STRING, offsetof(c_orm_oauth2_client_t, id), true, false,
     NULL, false, false, 0, 0, 0, 0},
    {"client_secret", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_client_t, client_secret), false, true, NULL, false,
     true, 0, 0, 0, 0},
    {"redirect_uris", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_client_t, redirect_uris), false, true, NULL, false,
     false, 0, 0, 0, 0},
    {"grant_types", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_client_t, grant_types), false, true, NULL, false,
     false, 0, 0, 0, 0},
    {"scopes", C_ORM_TYPE_STRING, offsetof(c_orm_oauth2_client_t, scopes),
     false, true, NULL, false, false, 0, 0, 0, 0}};

/**
 * @brief Client table metadata.
 */
C_ORM_EXPORT const c_orm_table_meta_t c_orm_oauth2_client_meta = {
    "clients",
    client_cols,
    5,
    sizeof(c_orm_oauth2_client_t),
    "SELECT * FROM clients",
    "SELECT * FROM clients WHERE id = ?",
    "INSERT INTO clients (id, client_secret, redirect_uris, grant_types, "
    "scopes) VALUES (?, ?, ?, ?, ?)",
    "UPDATE clients SET client_secret = ?, redirect_uris = ?, grant_types = ?, "
    "scopes = ? WHERE id = ?",
    "DELETE FROM clients WHERE id = ?",
    "SELECT * FROM clients WHERE id = ? FOR UPDATE",
    false,
    false,
    0,
    0,
    {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL},
    NULL,
    0};

/**
 * @brief Auth code table columns.
 */
static const c_orm_column_meta_t auth_code_cols[] = {
    {"code", C_ORM_TYPE_STRING, offsetof(c_orm_oauth2_auth_code_t, code), true,
     false, NULL, false, true, 0, 0, 0, 0},
    {"client_id", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_auth_code_t, client_id), false, true, NULL, false,
     false, 0, 0, 0, 0},
    {"redirect_uri", C_ORM_TYPE_STRING,
     offsetof(c_orm_oauth2_auth_code_t, redirect_uri), false, true, NULL, false,
     false, 0, 0, 0, 0},
    {"user_id", C_ORM_TYPE_STRING, offsetof(c_orm_oauth2_auth_code_t, user_id),
     false, true, NULL, false, false, 0, 0, 0, 0},
    {"expires_at", C_ORM_TYPE_INT64,
     offsetof(c_orm_oauth2_auth_code_t, expires_at), false, false, NULL, false,
     false, 0, 0, 0, 0},
    {"scopes", C_ORM_TYPE_STRING, offsetof(c_orm_oauth2_auth_code_t, scopes),
     false, true, NULL, false, false, 0, 0, 0, 0}};

/**
 * @brief Auth code table metadata.
 */
C_ORM_EXPORT const c_orm_table_meta_t c_orm_auth_code_meta = {
    "auth_codes",
    auth_code_cols,
    6,
    sizeof(c_orm_oauth2_auth_code_t),
    "SELECT * FROM auth_codes",
    "SELECT * FROM auth_codes WHERE code = ?",
    "INSERT INTO auth_codes (code, client_id, redirect_uri, user_id, "
    "expires_at, scopes) VALUES (?, ?, ?, ?, ?, ?)",
    "UPDATE auth_codes SET client_id = ?, redirect_uri = ?, user_id = ?, "
    "expires_at = ?, scopes = ? WHERE code = ?",
    "DELETE FROM auth_codes WHERE code = ?",
    "SELECT * FROM auth_codes WHERE code = ? FOR UPDATE",
    false,
    false,
    0,
    0,
    {NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL},
    NULL,
    0};

/**
 * @brief Releases heap-allocated string fields on a `c_orm_user_t`.
 * @param user User struct whose fields should be freed.
 * @return C_ORM_OK.
 */
static c_orm_error_t oauth2_user_strings_free(c_orm_user_t *user) {
  c_orm_system_free(user->id);
  c_orm_system_free(user->username);
  c_orm_system_free(user->password_hash);
  c_orm_system_free(user->salt);
  user->id = NULL;
  user->username = NULL;
  user->password_hash = NULL;
  user->salt = NULL;
  return C_ORM_OK;
}

/**
 * @brief Releases heap-allocated string fields on a `c_orm_oauth2_client_t`.
 * @param client Client struct whose fields should be freed.
 * @return C_ORM_OK.
 */
static c_orm_error_t oauth2_client_strings_free(c_orm_oauth2_client_t *client) {
  c_orm_system_free(client->id);
  c_orm_system_free(client->client_secret);
  c_orm_system_free(client->redirect_uris);
  c_orm_system_free(client->grant_types);
  c_orm_system_free(client->scopes);
  client->id = NULL;
  client->client_secret = NULL;
  client->redirect_uris = NULL;
  client->grant_types = NULL;
  client->scopes = NULL;
  return C_ORM_OK;
}

/**
 * @brief Releases heap-allocated string fields on a
 * `c_orm_oauth2_auth_code_t` and zeroes the struct.
 * @param ac Auth code struct whose fields should be freed.
 * @return C_ORM_OK.
 */
static c_orm_error_t
oauth2_auth_code_strings_free(c_orm_oauth2_auth_code_t *ac) {
  c_orm_system_free(ac->code);
  c_orm_system_free(ac->client_id);
  c_orm_system_free(ac->redirect_uri);
  c_orm_system_free(ac->user_id);
  c_orm_system_free(ac->scopes);
  memset(ac, 0, sizeof(*ac));
  return C_ORM_OK;
}

/**
 * @brief Verifies user credentials.
 * @param db The database connection.
 * @param username The username.
 * @param password The password.
 * @param out_is_valid Pointer to store the validity status.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_user_verify_credentials(c_orm_db_t *db,
                                                         const char *username,
                                                         const char *password,
                                                         int *out_is_valid) {
  c_orm_error_t rc;
  c_orm_user_t user;

  LOG_DEBUG("c_orm_user_verify_credentials: entered");

  if (!db || !username || !password || !out_is_valid) {
    LOG_DEBUG("c_orm_user_verify_credentials: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  *out_is_valid = 0;
  memset(&user, 0, sizeof(user));

  rc = c_orm_find_one_by_string(db, &c_orm_user_meta, "username", username,
                                &user);
  if (rc != C_ORM_OK) {
    oauth2_user_strings_free(&user);
    if (rc == C_ORM_ERROR_NOT_FOUND) {
      LOG_DEBUG("c_orm_user_verify_credentials: user not found");
      return C_ORM_OK; /* No user found, but query succeeded */
    }
    LOG_DEBUG("c_orm_user_verify_credentials: query error");
    return rc;
  }

  {
    c_orm_error_t prc = C_ORM_OK;
    if (user.password_hash) {
      char derived_hex[65];
      prc = c_orm_oauth2_pbkdf2_password_hex(
          password, user.salt ? user.salt : "", derived_hex);
      *out_is_valid =
          oauth2_calc_constant_time_eq(user.password_hash, derived_hex);
      memset(derived_hex, 0, sizeof(derived_hex));
    }

    rc = oauth2_user_strings_free(&user);
    rc = (c_orm_error_t)((prc != C_ORM_OK) * (int)prc +
                         (prc == C_ORM_OK) * (int)rc);
  }
  LOG_DEBUG("c_orm_user_verify_credentials: exiting");
  return rc;
}

/**
 * @brief Verifies a client's credentials.
 * @param db The database connection.
 * @param client_id The client ID.
 * @param client_secret The client secret.
 * @param out_is_valid Pointer to store the validity status.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_verify_client(c_orm_db_t *db,
                                                      const char *client_id,
                                                      const char *client_secret,
                                                      int *out_is_valid) {
  c_orm_error_t rc;
  c_orm_oauth2_client_t client;

  LOG_DEBUG("c_orm_oauth2_verify_client: entered");

  if (!db || !client_id || !out_is_valid) {
    LOG_DEBUG("c_orm_oauth2_verify_client: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  *out_is_valid = 0;
  memset(&client, 0, sizeof(client));

  rc = c_orm_find_by_id_string(db, &c_orm_oauth2_client_meta, client_id,
                               &client);
  if (rc != C_ORM_OK) {
    oauth2_client_strings_free(&client);
    if (rc == C_ORM_ERROR_NOT_FOUND) {
      LOG_DEBUG("c_orm_oauth2_verify_client: client not found");
      return C_ORM_OK;
    }
    LOG_DEBUG("c_orm_oauth2_verify_client: query error");
    return rc;
  }

  if (client.client_secret && strlen(client.client_secret) > 0) {
    if (client_secret) {
      *out_is_valid =
          oauth2_calc_constant_time_eq(client.client_secret, client_secret);
    }
  } else {
    /* Public client (no secret required) */
    *out_is_valid = 1;
  }

  oauth2_client_strings_free(&client);
  LOG_DEBUG("c_orm_oauth2_verify_client: exiting");
  return C_ORM_OK;
}

/**
 * @brief Saves an OAuth2 token to the database.
 * @param db The database connection.
 * @param token The token to save.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_oauth2_save_token(c_orm_db_t *db, const c_orm_oauth2_token_t *token) {
  c_orm_query_t *query = NULL;
  c_orm_error_t rc;
  c_orm_error_t fin_rc;
  int has_row;

  LOG_DEBUG("c_orm_oauth2_save_token: entered");

  if (!db || !token || !token->access_token) {
    LOG_DEBUG("c_orm_oauth2_save_token: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  rc = c_orm_prepare_cached(db, c_orm_token_meta.query_insert, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_oauth2_save_token: prepare error");
    return rc;
  }

  rc = db->vtable->bind_string(query, 1, token->access_token);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  if (token->refresh_token) {
    rc = db->vtable->bind_string(query, 2, token->refresh_token);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 2);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  if (token->token_type) {
    rc = db->vtable->bind_string(query, 3, token->token_type);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 3);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  rc = db->vtable->bind_int32(query, 4, token->expires_in);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = db->vtable->bind_int64(query, 5, token->created_at);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  if (token->user_id) {
    rc = db->vtable->bind_string(query, 6, token->user_id);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 6);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  if (token->scopes) {
    rc = db->vtable->bind_string(query, 7, token->scopes);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 7);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  rc = db->vtable->step(query, &has_row);
  if (rc == C_ORM_ERROR_NOT_FOUND) {
    rc = C_ORM_OK;
  }

cleanup:
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  LOG_DEBUG("c_orm_oauth2_save_token: exiting");
  return rc;
}

/**
 * @brief Retrieves a token from the database.
 * @param db The database connection.
 * @param access_token The access token string.
 * @param out_token Pointer to store the retrieved token.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_get_token(
    c_orm_db_t *db, const char *access_token, c_orm_oauth2_token_t *out_token) {
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_oauth2_get_token: entered");

  if (!db || !access_token || !out_token) {
    LOG_DEBUG("c_orm_oauth2_get_token: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  memset(out_token, 0, sizeof(*out_token));
  rc = c_orm_find_by_id_string(db, &c_orm_token_meta, access_token, out_token);
  if (rc != C_ORM_OK) {
    oauth2_token_strings_free(out_token);
    return rc;
  }

  LOG_DEBUG("c_orm_oauth2_get_token: exiting");
  return C_ORM_OK;
}

/**
 * @brief Revokes an OAuth2 token.
 * @param db The database connection.
 * @param token_str The access token string to revoke.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_revoke_token(c_orm_db_t *db,
                                                     const char *token_str) {
  c_orm_error_t rc;

  LOG_DEBUG("c_orm_oauth2_revoke_token: entered");

  if (!db || !token_str) {
    LOG_DEBUG("c_orm_oauth2_revoke_token: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  rc = c_orm_delete_by_id_string(db, &c_orm_token_meta, token_str);
  if (rc != C_ORM_OK) {
    return rc;
  }

  LOG_DEBUG("c_orm_oauth2_revoke_token: exiting");
  return C_ORM_OK;
}

/**
 * @brief Validates if the requested scopes are within the granted scopes.
 * @param granted_scopes The granted scopes string.
 * @param requested_scopes The requested scopes string.
 * @param out_is_valid Pointer to store the validation result.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_oauth2_validate_scope(const char *granted_scopes,
                            const char *requested_scopes, int *out_is_valid) {
  LOG_DEBUG("c_orm_oauth2_validate_scope: entered");

  if (!out_is_valid) {
    LOG_DEBUG("c_orm_oauth2_validate_scope: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  *out_is_valid = 0;

  if (!granted_scopes) {
    LOG_DEBUG("c_orm_oauth2_validate_scope: exiting (no granted scopes)");
    return C_ORM_OK;
  }

  if (!requested_scopes || requested_scopes[0] == '\0') {
    *out_is_valid = 1;
    LOG_DEBUG("c_orm_oauth2_validate_scope: exiting (no requested scopes)");
    return C_ORM_OK;
  }

  {
    const char *p = requested_scopes;
    int valid = 1;

    while (*p) {
      const char *req_start;
      size_t req_len = 0;
      const char *g;
      int matched = 0;

      while (*p == ' ' || *p == '\t') {
        p++;
      }
      if (*p == '\0') {
        break;
      }

      req_start = p;
      while (*p && *p != ' ' && *p != '\t') {
        req_len++;
        p++;
      }

      g = granted_scopes;
      while (*g) {
        const char *g_start;
        size_t g_len = 0;
        while (*g == ' ' || *g == '\t') {
          g++;
        }
        if (*g == '\0') {
          break;
        }
        g_start = g;
        while (*g && *g != ' ' && *g != '\t') {
          g_len++;
          g++;
        }
        if (g_len == req_len && memcmp(g_start, req_start, req_len) == 0) {
          matched = 1;
          break;
        }
      }

      if (!matched) {
        valid = 0;
        break;
      }
    }
    *out_is_valid = valid;
  }

  LOG_DEBUG("c_orm_oauth2_validate_scope: exiting");
  return C_ORM_OK;
}

/**
 * @brief Saves an authorization code to the database.
 * @param db The database connection.
 * @param auth_code The authorization code to save.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_save_auth_code(
    c_orm_db_t *db, const c_orm_oauth2_auth_code_t *auth_code) {
  c_orm_query_t *query = NULL;
  c_orm_error_t rc;
  c_orm_error_t fin_rc;
  int has_row;

  LOG_DEBUG("c_orm_oauth2_save_auth_code: entered");

  if (!db || !auth_code || !auth_code->code) {
    LOG_DEBUG("c_orm_oauth2_save_auth_code: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  rc = c_orm_prepare_cached(db, c_orm_auth_code_meta.query_insert, &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_oauth2_save_auth_code: prepare error");
    return rc;
  }

  rc = db->vtable->bind_string(query, 1, auth_code->code);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  if (auth_code->client_id) {
    rc = db->vtable->bind_string(query, 2, auth_code->client_id);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 2);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  if (auth_code->redirect_uri) {
    rc = db->vtable->bind_string(query, 3, auth_code->redirect_uri);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 3);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  if (auth_code->user_id) {
    rc = db->vtable->bind_string(query, 4, auth_code->user_id);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 4);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  rc = db->vtable->bind_int64(query, 5, auth_code->expires_at);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }

  if (auth_code->scopes) {
    rc = db->vtable->bind_string(query, 6, auth_code->scopes);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  } else {
    rc = db->vtable->bind_null(query, 6);
    if (rc != C_ORM_OK) {
      goto cleanup;
    }
  }

  rc = db->vtable->step(query, &has_row);
  if (rc == C_ORM_ERROR_NOT_FOUND) {
    rc = C_ORM_OK;
  }

cleanup:
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  LOG_DEBUG("c_orm_oauth2_save_auth_code: exiting");
  return rc;
}

/**
 * @brief Consumes an authorization code from the database.
 * @param db The database connection.
 * @param code The authorization code string.
 * @param out_auth_code Pointer to store the consumed auth code data.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t c_orm_oauth2_consume_auth_code(
    c_orm_db_t *db, const char *code, c_orm_oauth2_auth_code_t *out_auth_code) {
  c_orm_error_t rc;
  c_orm_error_t rb_rc;

  LOG_DEBUG("c_orm_oauth2_consume_auth_code: entered");

  if (!db || !code || !out_auth_code) {
    LOG_DEBUG("c_orm_oauth2_consume_auth_code: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  memset(out_auth_code, 0, sizeof(*out_auth_code));

  rc = c_orm_transaction_begin(db);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_oauth2_consume_auth_code: begin transaction error");
    return rc;
  }

  rc = c_orm_find_by_id_string(db, &c_orm_auth_code_meta, code, out_auth_code);

  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_oauth2_consume_auth_code: auth code not found");
    goto consume_err;
  }

  rc = c_orm_delete_by_id_string(db, &c_orm_auth_code_meta, code);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_oauth2_consume_auth_code: delete error");
    goto consume_err;
  }

  rc = c_orm_transaction_commit(db);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_oauth2_consume_auth_code: commit failed");
    goto consume_err;
  }

  LOG_DEBUG("c_orm_oauth2_consume_auth_code: exiting");
  return C_ORM_OK;

consume_err:
  oauth2_auth_code_strings_free(out_auth_code);
  rb_rc = c_orm_transaction_rollback(db);
  if (rb_rc != C_ORM_OK)
    return rb_rc;
  return rc;
}

/**
 * @brief Cleans up expired tokens from the database.
 * @param db The database connection.
 * @param current_time The current time timestamp.
 * @return C_ORM_OK on success, or an error code.
 */
C_ORM_EXPORT c_orm_error_t
c_orm_oauth2_cleanup_expired_tokens(c_orm_db_t *db, int64_t current_time) {
  c_orm_query_t *query = NULL;
  c_orm_error_t rc;
  c_orm_error_t fin_rc;
  int has_row;

  LOG_DEBUG("c_orm_oauth2_cleanup_expired_tokens: entered");

  if (!db) {
    LOG_DEBUG("c_orm_oauth2_cleanup_expired_tokens: validation error");
    return C_ORM_ERROR_VALIDATION;
  }

  rc = c_orm_prepare_cached(
      db, "DELETE FROM tokens WHERE created_at + expires_in < ?", &query);
  if (rc != C_ORM_OK) {
    LOG_DEBUG("c_orm_oauth2_cleanup_expired_tokens: prepare error");
    return rc;
  }

  rc = db->vtable->bind_int64(query, 1, current_time);
  if (rc != C_ORM_OK) {
    goto cleanup;
  }
  rc = db->vtable->step(query, &has_row);
  if (rc == C_ORM_ERROR_NOT_FOUND) {
    rc = C_ORM_OK;
  }

cleanup:
  fin_rc = c_orm_finalize_cached(db, query);
  if (fin_rc != C_ORM_OK) {
    return fin_rc;
  }
  LOG_DEBUG("c_orm_oauth2_cleanup_expired_tokens: exiting");
  return rc;
}
