/**
 * @file test_odbc_mock.c
 * @brief Mock ODBC 3.52 ABI driver implementation and symbol table builder for
 * ODBC unit tests.
 */

/* clang-format off */
#include "test_odbc_common.h"
/* clang-format on */

mock_odbc_state_t test_odbc_g_mock = {0};
static int g_dummy_env = 101;
int test_odbc_g_dummy_dbc = 202;
static int g_dummy_stmt = 303;
char test_odbc_g_large_clob[70000] = {0};
unsigned char test_odbc_g_large_blob[68000] = {0};

/**
 * @brief Resets `g_mock` and deterministic large CLOB/BLOB test payloads.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_reset_mock_state(void) {
  size_t i;
  memset(&test_odbc_g_mock, 0, sizeof(test_odbc_g_mock));
  test_odbc_g_mock.autocommit_mode = 1UL;
  C_ORM_STRCPY(test_odbc_g_mock.diag_sqlstate,
               sizeof(test_odbc_g_mock.diag_sqlstate), "HY000");
  test_odbc_g_mock.diag_native = -1;
  test_odbc_g_mock.diag_msg1 = "Mock ODBC error";
  test_odbc_g_mock.diag_msg2 = NULL;
  for (i = 0; i < sizeof(test_odbc_g_large_clob) - 1U; i++) {
    test_odbc_g_large_clob[i] = (char)('A' + (i % 26U));
  }
  test_odbc_g_large_clob[sizeof(test_odbc_g_large_clob) - 1U] = '\0';
  for (i = 0; i < sizeof(test_odbc_g_large_blob); i++) {
    test_odbc_g_large_blob[i] = (unsigned char)(i & 0xFFU);
  }
  return C_ORM_OK;
}

/**
 * @brief Checks if `op` matches `g_mock.fail_on_op`.
 * @param op Operation name.
 * @param out_fail Output set to 1 if `op` should fail, 0 otherwise.
 * @return C_ORM_OK on completion.
 */
static c_orm_error_t should_fail(const char *op, int *out_fail) {
  *out_fail = (test_odbc_g_mock.fail_on_op &&
               strcmp(test_odbc_g_mock.fail_on_op, op) == 0)
                  ? 1
                  : 0;
  return C_ORM_OK;
}

/**
 * @brief Mock SQLAllocHandle.
 * @param HandleType Handle type identifier.
 * @param InputHandle Parent handle.
 * @param OutputHandlePtr Output handle pointer.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_AllocHandle(
    c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t InputHandle,
    c_orm_sqlhandle_t *OutputHandlePtr) {
  int fail = 0;
  (void)InputHandle;
  if (HandleType == C_ORM_SQL_HANDLE_ENV) {
    if (should_fail("AllocEnv", &fail) != C_ORM_OK || fail) {
      return C_ORM_SQL_ERROR;
    }
    *OutputHandlePtr = &g_dummy_env;
  } else if (HandleType == C_ORM_SQL_HANDLE_DBC) {
    if (should_fail("AllocDbc", &fail) != C_ORM_OK || fail) {
      return C_ORM_SQL_ERROR;
    }
    *OutputHandlePtr = &test_odbc_g_dummy_dbc;
  } else {
    if (should_fail("AllocStmt", &fail) != C_ORM_OK || fail) {
      return C_ORM_SQL_ERROR;
    }
    *OutputHandlePtr = &g_dummy_stmt;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFreeHandle.
 * @param HandleType Handle type identifier.
 * @param Handle Target handle to free.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
SQLMock_FreeHandle(c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t Handle) {
  (void)HandleType;
  (void)Handle;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLSetEnvAttr.
 * @param EnvironmentHandle Environment handle.
 * @param Attribute Attribute code.
 * @param ValuePtr Attribute value pointer.
 * @param StringLength Value byte length.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_SetEnvAttr(
    c_orm_sqlhenv_t EnvironmentHandle, c_orm_sqlinteger_t Attribute,
    c_orm_sqlpointer_t ValuePtr, c_orm_sqlinteger_t StringLength) {
  int fail = 0;
  (void)EnvironmentHandle;
  (void)Attribute;
  (void)ValuePtr;
  (void)StringLength;
  if (should_fail("SetEnvAttr", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLSetConnectAttr.
 * @param ConnectionHandle Connection handle.
 * @param Attribute Attribute code.
 * @param ValuePtr Attribute value pointer.
 * @param StringLength Value byte length.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_SetConnectAttr(
    c_orm_sqlhdbc_t ConnectionHandle, c_orm_sqlinteger_t Attribute,
    c_orm_sqlpointer_t ValuePtr, c_orm_sqlinteger_t StringLength) {
  int fail = 0;
  (void)ConnectionHandle;
  (void)StringLength;
  if (should_fail("SetConnectAttr", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (Attribute == C_ORM_SQL_ATTR_AUTOCOMMIT) {
    test_odbc_g_mock.autocommit_mode = (unsigned long)(size_t)ValuePtr;
  } else if (Attribute == C_ORM_SQL_ATTR_TXN_ISOLATION) {
    test_odbc_g_mock.isolation_mask = (unsigned long)(size_t)ValuePtr;
  } else {
    if ((int)Attribute != (int)C_ORM_SQL_ATTR_LOGIN_TIMEOUT) {
      return C_ORM_SQL_ERROR;
    }
    test_odbc_g_mock.login_timeout = (unsigned long)(size_t)ValuePtr;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDriverConnect (ANSI/UTF-8).
 * @param ConnectionHandle Connection handle.
 * @param WindowHandle Window handle.
 * @param InConnectionString Input connection string.
 * @param StringLength1 Input length.
 * @param OutConnectionString Output buffer.
 * @param BufferLength Output buffer capacity.
 * @param StringLength2Ptr Output written length.
 * @param DriverCompletion Prompt mode.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_DriverConnect(
    c_orm_sqlhdbc_t ConnectionHandle, c_orm_sqlhwnd_t WindowHandle,
    c_orm_sqlchar_t *InConnectionString, c_orm_sqlsmallint_t StringLength1,
    c_orm_sqlchar_t *OutConnectionString, c_orm_sqlsmallint_t BufferLength,
    c_orm_sqlsmallint_t *StringLength2Ptr,
    c_orm_sqlusmallint_t DriverCompletion) {
  int fail = 0;
  (void)ConnectionHandle;
  (void)WindowHandle;
  (void)StringLength1;
  (void)OutConnectionString;
  (void)BufferLength;
  (void)StringLength2Ptr;
  (void)DriverCompletion;
  if (should_fail("DriverConnect", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  C_ORM_STRCPY(test_odbc_g_mock.last_conn_str,
               sizeof(test_odbc_g_mock.last_conn_str),
               (const char *)InConnectionString);
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDriverConnectW (UTF-16).
 * @param ConnectionHandle Connection handle.
 * @param WindowHandle Window handle.
 * @param InConnectionString Input wide connection string.
 * @param StringLength1 Input code unit length.
 * @param OutConnectionString Output wide buffer.
 * @param BufferLength Output buffer capacity.
 * @param StringLength2Ptr Output written length.
 * @param DriverCompletion Prompt mode.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_DriverConnectW(
    c_orm_sqlhdbc_t ConnectionHandle, c_orm_sqlhwnd_t WindowHandle,
    c_orm_sqlwchar_t *InConnectionString, c_orm_sqlsmallint_t StringLength1,
    c_orm_sqlwchar_t *OutConnectionString, c_orm_sqlsmallint_t BufferLength,
    c_orm_sqlsmallint_t *StringLength2Ptr,
    c_orm_sqlusmallint_t DriverCompletion) {
  int fail = 0;
  size_t units = 0;
  (void)ConnectionHandle;
  (void)WindowHandle;
  (void)StringLength1;
  (void)OutConnectionString;
  (void)BufferLength;
  (void)StringLength2Ptr;
  (void)DriverCompletion;
  if (should_fail("DriverConnectW", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  while (InConnectionString[units] != 0) {
    units++;
  }
  c_orm_utf16_to_utf8(InConnectionString, units, 0,
                      test_odbc_g_mock.last_conn_str,
                      sizeof(test_odbc_g_mock.last_conn_str), NULL);
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLConnect fallback.
 * @param ConnectionHandle Connection handle.
 * @param ServerName DSN name.
 * @param NameLength1 DSN length.
 * @param UserName User ID.
 * @param NameLength2 User length.
 * @param Authentication Password.
 * @param NameLength3 Password length.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_Connect(
    c_orm_sqlhdbc_t ConnectionHandle, c_orm_sqlchar_t *ServerName,
    c_orm_sqlsmallint_t NameLength1, c_orm_sqlchar_t *UserName,
    c_orm_sqlsmallint_t NameLength2, c_orm_sqlchar_t *Authentication,
    c_orm_sqlsmallint_t NameLength3) {
  (void)ConnectionHandle;
  (void)NameLength1;
  (void)UserName;
  (void)NameLength2;
  (void)Authentication;
  (void)NameLength3;
  C_ORM_STRCPY(test_odbc_g_mock.last_conn_str,
               sizeof(test_odbc_g_mock.last_conn_str),
               (const char *)ServerName);
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDisconnect.
 * @param ConnectionHandle Connection handle.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
SQLMock_Disconnect(c_orm_sqlhdbc_t ConnectionHandle) {
  (void)ConnectionHandle;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLEndTran.
 * @param HandleType Handle type.
 * @param Handle Target handle.
 * @param CompletionType Commit or rollback action.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
SQLMock_EndTran(c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t Handle,
                c_orm_sqlsmallint_t CompletionType) {
  int fail = 0;
  (void)HandleType;
  (void)Handle;
  if (should_fail("EndTran", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (CompletionType == C_ORM_SQL_COMMIT) {
    test_odbc_g_mock.commit_count++;
  } else {
    test_odbc_g_mock.rollback_count++;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLSetStmtAttr.
 * @param StatementHandle Statement handle.
 * @param Attribute Attribute code.
 * @param ValuePtr Value pointer.
 * @param StringLength Value byte length.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_SetStmtAttr(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlinteger_t Attribute,
    c_orm_sqlpointer_t ValuePtr, c_orm_sqlinteger_t StringLength) {
  int fail = 0;
  (void)StatementHandle;
  (void)StringLength;
  if (should_fail("SetStmtAttr", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (Attribute == C_ORM_SQL_ATTR_PARAMSET_SIZE) {
    test_odbc_g_mock.batch_paramset_size = (size_t)ValuePtr;
  } else if (Attribute == C_ORM_SQL_ATTR_PARAMS_PROCESSED_PTR) {
    *(c_orm_sqlulen_t *)ValuePtr =
        test_odbc_g_mock.batch_zero_proc
            ? 0U
            : (c_orm_sqlulen_t)test_odbc_g_mock.batch_paramset_size;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLPrepare (ANSI/UTF-8).
 * @param StatementHandle Statement handle.
 * @param StatementText SQL text.
 * @param TextLength SQL byte length.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
SQLMock_Prepare(c_orm_sqlhstmt_t StatementHandle,
                c_orm_sqlchar_t *StatementText, c_orm_sqlinteger_t TextLength) {
  int fail = 0;
  (void)StatementHandle;
  (void)TextLength;
  if (should_fail("Prepare", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  C_ORM_STRCPY(test_odbc_g_mock.last_sql, sizeof(test_odbc_g_mock.last_sql),
               (const char *)StatementText);
  if (strstr(test_odbc_g_mock.last_sql, "@@IDENTITY") != NULL) {
    test_odbc_g_mock.result_mode = 4;
    test_odbc_g_mock.total_rows = 1;
  }
  test_odbc_g_mock.cur_row = 0;
  memset(test_odbc_g_mock.stream_offset, 0,
         sizeof(test_odbc_g_mock.stream_offset));
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLPrepareW (UTF-16).
 * @param StatementHandle Statement handle.
 * @param StatementText Wide SQL text.
 * @param TextLength Wide unit length.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_PrepareW(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlwchar_t *StatementText,
    c_orm_sqlinteger_t TextLength) {
  int fail = 0;
  size_t units = 0;
  (void)StatementHandle;
  (void)TextLength;
  if (should_fail("PrepareW", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  while (StatementText[units] != 0) {
    units++;
  }
  c_orm_utf16_to_utf8(StatementText, units, 0, test_odbc_g_mock.last_sql,
                      sizeof(test_odbc_g_mock.last_sql), NULL);
  if (strstr(test_odbc_g_mock.last_sql, "@@IDENTITY") != NULL) {
    test_odbc_g_mock.result_mode = 4;
    test_odbc_g_mock.total_rows = 1;
  }
  test_odbc_g_mock.cur_row = 0;
  memset(test_odbc_g_mock.stream_offset, 0,
         sizeof(test_odbc_g_mock.stream_offset));
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLExecute.
 * @param StatementHandle Statement handle.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
SQLMock_Execute(c_orm_sqlhstmt_t StatementHandle) {
  int fail = 0;
  int nodata = 0;
  (void)StatementHandle;
  if (test_odbc_g_mock.sleep_exec) {
#if defined(_WIN32) || defined(_WIN64)
    Sleep(5);
#else
    usleep(2500);
#endif
  }
  if (should_fail("Execute", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (should_fail("ExecuteNoData", &nodata) != C_ORM_OK) {
    return C_ORM_SQL_ERROR;
  }
  test_odbc_g_mock.exec_count++;
  test_odbc_g_mock.cur_row = 0;
  memset(test_odbc_g_mock.stream_offset, 0,
         sizeof(test_odbc_g_mock.stream_offset));
  return nodata ? C_ORM_SQL_NO_DATA : C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLBindParameter.
 * @param StatementHandle Statement handle.
 * @param ParameterNumber 1-based parameter number.
 * @param InputOutputType Direction indicator.
 * @param ValueType C value type.
 * @param ParameterType SQL parameter type.
 * @param ColumnSize Precision/size.
 * @param DecimalDigits Scale.
 * @param ParameterValuePtr Bound data buffer.
 * @param BufferLength Buffer capacity.
 * @param StrLen_or_IndPtr Bound length/NULL indicator pointer.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_BindParameter(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlusmallint_t ParameterNumber,
    c_orm_sqlsmallint_t InputOutputType, c_orm_sqlsmallint_t ValueType,
    c_orm_sqlsmallint_t ParameterType, c_orm_sqlulen_t ColumnSize,
    c_orm_sqlsmallint_t DecimalDigits, c_orm_sqlpointer_t ParameterValuePtr,
    c_orm_sqllen_t BufferLength, c_orm_sqllen_t *StrLen_or_IndPtr) {
  int fail = 0;
  (void)StatementHandle;
  (void)InputOutputType;
  (void)ColumnSize;
  (void)DecimalDigits;
  (void)BufferLength;
  if (ValueType == C_ORM_SQL_C_NUMERIC && test_odbc_g_mock.reject_c_numeric) {
    return C_ORM_SQL_ERROR;
  }
  if (should_fail("BindParameter", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (ParameterNumber < 16) {
    if ((int)ParameterNumber > test_odbc_g_mock.bound_param_max) {
      test_odbc_g_mock.bound_param_max = (int)ParameterNumber;
    }
    test_odbc_g_mock.bound_c_type[ParameterNumber] = ValueType;
    test_odbc_g_mock.bound_sql_type[ParameterNumber] = ParameterType;
    test_odbc_g_mock.bound_val_ptr[ParameterNumber] = ParameterValuePtr;
    test_odbc_g_mock.bound_ind_ptr[ParameterNumber] = StrLen_or_IndPtr;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLNumResultCols.
 * @param StatementHandle Statement handle.
 * @param ColumnCountPtr Output column count.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_NumResultCols(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlsmallint_t *ColumnCountPtr) {
  int fail = 0;
  (void)StatementHandle;
  if (should_fail("NumResultCols", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (test_odbc_g_mock.result_mode == 1) {
    *ColumnCountPtr = 7;
  } else if (test_odbc_g_mock.result_mode == 2) {
    *ColumnCountPtr = 3;
  } else if (test_odbc_g_mock.result_mode == 4 ||
             test_odbc_g_mock.result_mode >= 6) {
    *ColumnCountPtr = 1;
  } else {
    *ColumnCountPtr = 0;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDescribeCol (ANSI).
 * @param StatementHandle Statement handle.
 * @param ColumnNumber 1-based column index.
 * @param ColumnName Output column name buffer.
 * @param BufferLength Name buffer capacity.
 * @param NameLengthPtr Output name length.
 * @param DataTypePtr Output SQL data type.
 * @param ColumnSizePtr Output column precision.
 * @param DecimalDigitsPtr Output scale.
 * @param NullablePtr Output nullability.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_DescribeCol(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlusmallint_t ColumnNumber,
    c_orm_sqlchar_t *ColumnName, c_orm_sqlsmallint_t BufferLength,
    c_orm_sqlsmallint_t *NameLengthPtr, c_orm_sqlsmallint_t *DataTypePtr,
    c_orm_sqlulen_t *ColumnSizePtr, c_orm_sqlsmallint_t *DecimalDigitsPtr,
    c_orm_sqlsmallint_t *NullablePtr) {
  static const char *const m1_names[7] = {
      "id", "big_id", "ratio", "title", "amount", "raw_bin", "opt_null"};
  static const c_orm_sqlsmallint_t m1_types[7] = {
      C_ORM_SQL_INTEGER, C_ORM_SQL_BIGINT,  C_ORM_SQL_DOUBLE,
      C_ORM_SQL_VARCHAR, C_ORM_SQL_DECIMAL, C_ORM_SQL_VARBINARY,
      C_ORM_SQL_VARCHAR};
  static const char *const m2_names[3] = {"huge_clob", "huge_blob", "wide_col"};
  static const c_orm_sqlsmallint_t m2_types[3] = {
      C_ORM_SQL_CLOB, C_ORM_SQL_BLOB, C_ORM_SQL_WVARCHAR};
  int fail = 0;

  (void)StatementHandle;
  if (should_fail("DescribeCol", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  *ColumnSizePtr = 255;
  *DecimalDigitsPtr = 2;
  *NullablePtr = 1;

  if (test_odbc_g_mock.result_mode == 1) {
    C_ORM_STRCPY((char *)ColumnName, (size_t)BufferLength,
                 m1_names[ColumnNumber - 1]);
    *NameLengthPtr = (c_orm_sqlsmallint_t)strlen((const char *)ColumnName);
    *DataTypePtr = m1_types[ColumnNumber - 1];
  } else if (test_odbc_g_mock.result_mode == 2) {
    C_ORM_STRCPY((char *)ColumnName, (size_t)BufferLength,
                 m2_names[ColumnNumber - 1]);
    *NameLengthPtr = (c_orm_sqlsmallint_t)strlen((const char *)ColumnName);
    *DataTypePtr = m2_types[ColumnNumber - 1];
  } else if (test_odbc_g_mock.result_mode >= 6) {
    C_ORM_STRCPY((char *)ColumnName, (size_t)BufferLength, "c0");
    *NameLengthPtr = 2;
    *DataTypePtr = test_odbc_g_mock.custom_col_type;
  } else {
    C_ORM_STRCPY((char *)ColumnName, (size_t)BufferLength, "ident");
    *NameLengthPtr = 5;
    *DataTypePtr = C_ORM_SQL_BIGINT;
  }
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLDescribeColW (UTF-16).
 * @param StatementHandle Statement handle.
 * @param ColumnNumber 1-based column index.
 * @param ColumnName Output wide column name buffer.
 * @param BufferLength Capacity in code units.
 * @param NameLengthPtr Output name code unit length.
 * @param DataTypePtr Output SQL data type.
 * @param ColumnSizePtr Output column precision.
 * @param DecimalDigitsPtr Output scale.
 * @param NullablePtr Output nullability.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_DescribeColW(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlusmallint_t ColumnNumber,
    c_orm_sqlwchar_t *ColumnName, c_orm_sqlsmallint_t BufferLength,
    c_orm_sqlsmallint_t *NameLengthPtr, c_orm_sqlsmallint_t *DataTypePtr,
    c_orm_sqlulen_t *ColumnSizePtr, c_orm_sqlsmallint_t *DecimalDigitsPtr,
    c_orm_sqlsmallint_t *NullablePtr) {
  c_orm_sqlchar_t aname[128];
  c_orm_sqlsmallint_t alen = 0;
  size_t units = 0;
  int fail = 0;
  if (should_fail("DescribeColW", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (test_odbc_SQLMock_DescribeCol(
          StatementHandle, ColumnNumber, aname,
          (c_orm_sqlsmallint_t)sizeof(aname), &alen, DataTypePtr, ColumnSizePtr,
          DecimalDigitsPtr, NullablePtr) != C_ORM_SQL_SUCCESS) {
    return C_ORM_SQL_ERROR;
  }
  c_orm_utf8_to_utf16((const char *)aname, (size_t)alen, 0, ColumnName,
                      (size_t)BufferLength, &units);
  if (test_odbc_g_mock.bad_wide_mode == 3) {
    ColumnName[0] = 0xD800U;
  }
  *NameLengthPtr =
      test_odbc_g_mock.zero_wide_len ? 0 : (c_orm_sqlsmallint_t)units;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLFetch.
 * @param StatementHandle Statement handle.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API
SQLMock_Fetch(c_orm_sqlhstmt_t StatementHandle) {
  int fail = 0;
  (void)StatementHandle;
  if (should_fail("Fetch", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  memset(test_odbc_g_mock.stream_offset, 0,
         sizeof(test_odbc_g_mock.stream_offset));
  if (test_odbc_g_mock.cur_row >= test_odbc_g_mock.total_rows) {
    return C_ORM_SQL_NO_DATA;
  }
  test_odbc_g_mock.cur_row++;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLGetData supporting inline, binary numeric, and multi-chunk
 * LOBs.
 * @param StatementHandle Statement handle.
 * @param Col_or_Param_Num 1-based column index.
 * @param TargetType Requested C target type.
 * @param TargetValuePtr Destination buffer.
 * @param BufferLength Destination capacity in bytes.
 * @param StrLen_or_IndPtr Output byte length or NULL indicator.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_GetData(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlusmallint_t Col_or_Param_Num,
    c_orm_sqlsmallint_t TargetType, c_orm_sqlpointer_t TargetValuePtr,
    c_orm_sqllen_t BufferLength, c_orm_sqllen_t *StrLen_or_IndPtr) {
  int fail = 0;
  (void)StatementHandle;
  if (should_fail("GetData", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  if (test_odbc_g_mock.getdata_fail_after > 0) {
    test_odbc_g_mock.getdata_fail_after--;
    if (test_odbc_g_mock.getdata_fail_after == 0) {
      return C_ORM_SQL_ERROR;
    }
  }
  if (test_odbc_g_mock.getdata_nodata_after > 0) {
    test_odbc_g_mock.getdata_nodata_after--;
    if (test_odbc_g_mock.getdata_nodata_after == 0) {
      return C_ORM_SQL_NO_DATA;
    }
  }

  /* Catalog SQLColumns mode (mode 5) */
  if (test_odbc_g_mock.result_mode == 5) {
    if (test_odbc_g_mock.cur_row == 1) {
      /* Row 1: NULL column name -> skipped */
      *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 4 && test_odbc_g_mock.cur_row == 10) {
      /* Empty cname -> skipped */
      ((char *)TargetValuePtr)[0] = '\0';
      *StrLen_or_IndPtr = 0;
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 4 && test_odbc_g_mock.cur_row == 11) {
      /* SQL_ERROR on cname -> skipped */
      return C_ORM_SQL_ERROR;
    }
    if (Col_or_Param_Num == 4) {
      char cn[32];
      C_ORM_SPRINTF(cn, sizeof(cn), "COL_%02d", test_odbc_g_mock.cur_row);
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, cn);
      *StrLen_or_IndPtr = (c_orm_sqllen_t)strlen(cn);
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 6) {
      if (test_odbc_g_mock.cur_row == 2) {
        *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      } else if (test_odbc_g_mock.cur_row == 3) {
        ((char *)TargetValuePtr)[0] = '\0';
        *StrLen_or_IndPtr = 0;
      } else {
        C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, "DECIMAL");
        *StrLen_or_IndPtr = 7;
      }
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 7) {
      if (test_odbc_g_mock.cur_row == 2) {
        *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      } else {
        *(c_orm_sqlinteger_t *)TargetValuePtr = 18;
        *StrLen_or_IndPtr = 4;
      }
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 9) {
      if (test_odbc_g_mock.cur_row == 2) {
        *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      } else {
        *(c_orm_sqlsmallint_t *)TargetValuePtr = 2;
        *StrLen_or_IndPtr = 2;
      }
      return C_ORM_SQL_SUCCESS;
    }
    {
      const char *ns = (test_odbc_g_mock.cur_row % 2 == 0) ? "NO" : "YES";
      if ((int)Col_or_Param_Num != 18) {
        return C_ORM_SQL_ERROR;
      }
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, ns);
      *StrLen_or_IndPtr = (c_orm_sqllen_t)strlen(ns);
      return C_ORM_SQL_SUCCESS;
    }
  }

  /* Mode 6: custom single-column string / NULL / SQL_NUMERIC edge cases */
  if (test_odbc_g_mock.result_mode == 6) {
    if (!test_odbc_g_mock.custom_str) {
      *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      return C_ORM_SQL_SUCCESS;
    }
    if (TargetType == C_ORM_SQL_C_NUMERIC) {
      c_orm_sql_numeric_struct_t *ns =
          (c_orm_sql_numeric_struct_t *)TargetValuePtr;
      if (strcmp(test_odbc_g_mock.custom_str, "NUM_NULL") == 0) {
        *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
        return C_ORM_SQL_SUCCESS;
      }
      if (strcmp(test_odbc_g_mock.custom_str, "NUM_BAD_PREC") == 0) {
        ns->precision = 99;
        ns->scale = -1;
        ns->sign = 1;
        *StrLen_or_IndPtr = (c_orm_sqllen_t)sizeof(*ns);
        return C_ORM_SQL_SUCCESS;
      }
      {
        c_orm_decimal_t d;
        if (strcmp("NUM_BIG", test_odbc_g_mock.custom_str) != 0) {
          return C_ORM_SQL_ERROR;
        }
        c_orm_decimal_from_str("999999999999999999999999999999", &d);
        c_orm_decimal_to_odbc_numeric(&d, ns->val, &ns->precision, &ns->scale,
                                      &ns->sign);
        ns->scale = -2;
        *StrLen_or_IndPtr = (c_orm_sqllen_t)sizeof(*ns);
        return C_ORM_SQL_SUCCESS;
      }
    }
    {
      size_t sl = strlen(test_odbc_g_mock.custom_str);
      size_t off = test_odbc_g_mock.stream_offset[1];
      size_t rem = sl - off;
      size_t cap_c = (size_t)BufferLength - 1U;
      if (rem > cap_c) {
        memcpy(TargetValuePtr, test_odbc_g_mock.custom_str + off, cap_c);
        ((char *)TargetValuePtr)[cap_c] = '\0';
        test_odbc_g_mock.stream_offset[1] += cap_c;
        *StrLen_or_IndPtr = (c_orm_sqllen_t)rem;
        return C_ORM_SQL_SUCCESS_WITH_INFO;
      }
      memcpy(TargetValuePtr, test_odbc_g_mock.custom_str + off, rem + 1U);
      test_odbc_g_mock.stream_offset[1] = sl;
      *StrLen_or_IndPtr = (c_orm_sqllen_t)rem;
      return C_ORM_SQL_SUCCESS;
    }
  }

  /* Mode 7: wide inline >42 3-byte BMP chars (utf8_cap > 128) & surrogates */
  if (test_odbc_g_mock.result_mode == 7) {
    c_orm_sqlwchar_t *wdst = (c_orm_sqlwchar_t *)TargetValuePtr;
    if (!test_odbc_g_mock.custom_str) {
      *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      return C_ORM_SQL_SUCCESS;
    }
    if (strcmp(test_odbc_g_mock.custom_str, "WIDE_SHORT") == 0) {
      wdst[0] = 'H';
      wdst[1] = 'i';
      wdst[2] = 0;
      *StrLen_or_IndPtr = 4;
      return C_ORM_SQL_SUCCESS;
    }
    if (strcmp(test_odbc_g_mock.custom_str, "WIDE_BMP50") == 0) {
      size_t k;
      for (k = 0; k < 50; k++) {
        wdst[k] = 0x20ACU; /* Euro sign -> 3 UTF-8 bytes each = 150 > 128 */
      }
      if (test_odbc_g_mock.bad_wide_mode == 4) {
        wdst[49] = 0xD800U;
      }
      wdst[50] = 0;
      *StrLen_or_IndPtr = 100;
      return C_ORM_SQL_SUCCESS;
    }
    if (strcmp(test_odbc_g_mock.custom_str, "WIDE_BAD_SURR") == 0) {
      wdst[0] = 0xD800U; /* Unpaired high surrogate */
      wdst[1] = 0;
      *StrLen_or_IndPtr = 2;
      return C_ORM_SQL_SUCCESS;
    }
    {
      /* 300 wide units with small positive ind vs SQL_NO_TOTAL */
      size_t total_u = 300;
      size_t off_u = test_odbc_g_mock.stream_offset[1];
      size_t cap_u = ((size_t)BufferLength / sizeof(c_orm_sqlwchar_t)) - 1U;
      size_t rem_u = total_u - off_u;
      size_t k;
      if (rem_u > cap_u) {
        for (k = 0; k < cap_u; k++) {
          wdst[k] = 'W';
        }
        wdst[cap_u] = 0;
        test_odbc_g_mock.stream_offset[1] += cap_u;
        *StrLen_or_IndPtr = (off_u == 0 && strcmp(test_odbc_g_mock.custom_str,
                                                  "WIDE_STREAM_NO_TOTAL") == 0)
                                ? 140
                                : C_ORM_SQL_NO_TOTAL;
        return C_ORM_SQL_SUCCESS_WITH_INFO;
      }
      for (k = 0; k < rem_u; k++) {
        wdst[k] =
            (test_odbc_g_mock.zero_wide_len && k == rem_u - 1U) ? 0xD800U : 'W';
      }
      wdst[rem_u] = 0;
      test_odbc_g_mock.stream_offset[1] = total_u;
      *StrLen_or_IndPtr = (c_orm_sqllen_t)(rem_u * sizeof(c_orm_sqlwchar_t));
      return C_ORM_SQL_SUCCESS;
    }
  }

  /* Catalog SQLTables mode */
  if (test_odbc_g_mock.result_mode == 3) {
    char tbl[32];
    if (test_odbc_g_mock.cur_row == 1 && test_odbc_g_mock.zero_wide_len) {
      *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      return C_ORM_SQL_SUCCESS;
    }
    if (test_odbc_g_mock.cur_row == 2 && test_odbc_g_mock.zero_wide_len) {
      ((char *)TargetValuePtr)[0] = '\0';
      *StrLen_or_IndPtr = 0;
      return C_ORM_SQL_SUCCESS;
    }
    if (test_odbc_g_mock.cur_row == 3 && test_odbc_g_mock.zero_wide_len) {
      return C_ORM_SQL_ERROR;
    }
    C_ORM_SPRINTF(tbl, sizeof(tbl), "TBL_%02d", test_odbc_g_mock.cur_row);
    C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, tbl);
    *StrLen_or_IndPtr = (c_orm_sqllen_t)strlen(tbl);
    return C_ORM_SQL_SUCCESS;
  }

  /* @@IDENTITY mode */
  if (test_odbc_g_mock.result_mode == 4) {
    if (test_odbc_g_mock.custom_str &&
        strcmp(test_odbc_g_mock.custom_str, "ID_STREAM") == 0) {
      *StrLen_or_IndPtr = 300;
      return C_ORM_SQL_SUCCESS_WITH_INFO;
    }
    if (test_odbc_g_mock.custom_str &&
        strcmp(test_odbc_g_mock.custom_str, "ID_NULL") == 0) {
      *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
      return C_ORM_SQL_SUCCESS;
    }
    if (test_odbc_g_mock.custom_str &&
        strcmp(test_odbc_g_mock.custom_str, "ID_BAD") == 0) {
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, "abc");
      *StrLen_or_IndPtr = 3;
      return C_ORM_SQL_SUCCESS;
    }
    C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, "777");
    *StrLen_or_IndPtr = 3;
    return C_ORM_SQL_SUCCESS;
  }

  /* Standard 7-column typed rowset */
  if (test_odbc_g_mock.result_mode == 1) {
    if (Col_or_Param_Num == 1) {
      const char *v = (test_odbc_g_mock.cur_row == 1) ? "42" : "3000000000";
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, v);
      *StrLen_or_IndPtr = (c_orm_sqllen_t)strlen(v);
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 2) {
      const char *v =
          (test_odbc_g_mock.cur_row == 1) ? "-9007199254740993" : "not_an_int";
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, v);
      *StrLen_or_IndPtr = (c_orm_sqllen_t)strlen(v);
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 3) {
      const char *v = (test_odbc_g_mock.cur_row == 1) ? "3.14159" : "bad_dbl";
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength, v);
      *StrLen_or_IndPtr = (c_orm_sqllen_t)strlen(v);
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 4) {
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength,
                   "CobolMainframe");
      *StrLen_or_IndPtr = 14;
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 5) {
      if (TargetType == C_ORM_SQL_C_NUMERIC) {
        c_orm_decimal_t d;
        c_orm_sql_numeric_struct_t *ns =
            (c_orm_sql_numeric_struct_t *)TargetValuePtr;
        if (test_odbc_g_mock.reject_c_numeric) {
          return C_ORM_SQL_ERROR;
        }
        if (c_orm_decimal_from_str("-123456789.75", &d) != C_ORM_OK) {
          return C_ORM_SQL_ERROR;
        }
        if (c_orm_decimal_to_odbc_numeric(&d, ns->val, &ns->precision,
                                          &ns->scale, &ns->sign) != C_ORM_OK) {
          return C_ORM_SQL_ERROR;
        }
        *StrLen_or_IndPtr = (c_orm_sqllen_t)sizeof(*ns);
        return C_ORM_SQL_SUCCESS;
      }
      C_ORM_STRCPY((char *)TargetValuePtr, (size_t)BufferLength,
                   "-123456789.75");
      *StrLen_or_IndPtr = 13;
      return C_ORM_SQL_SUCCESS;
    }
    if (Col_or_Param_Num == 6) {
      static const unsigned char raw[5] = {0xDE, 0x00, 0xAD, 0xBE, 0xEF};
      memcpy(TargetValuePtr, raw, sizeof(raw));
      *StrLen_or_IndPtr = 5;
      return C_ORM_SQL_SUCCESS;
    }
    if ((int)Col_or_Param_Num != 7) {
      return C_ORM_SQL_ERROR;
    }
    *StrLen_or_IndPtr = C_ORM_SQL_NULL_DATA;
    return C_ORM_SQL_SUCCESS;
  }

  /* Mode 2: >64KB multi-chunk streaming CLOB, BLOB (SQL_NO_TOTAL), and WCHAR */
  if (test_odbc_g_mock.result_mode != 2) {
    return C_ORM_SQL_ERROR;
  }
  if (Col_or_Param_Num == 1) {
    size_t total = sizeof(test_odbc_g_large_clob) - 1U;
    size_t off = test_odbc_g_mock.stream_offset[1];
    size_t rem = total - off;
    size_t cap_chars = (size_t)BufferLength - 1U;
    if (rem > cap_chars) {
      memcpy(TargetValuePtr, test_odbc_g_large_clob + off, cap_chars);
      ((char *)TargetValuePtr)[cap_chars] = '\0';
      test_odbc_g_mock.stream_offset[1] += cap_chars;
      *StrLen_or_IndPtr = (c_orm_sqllen_t)rem;
      return C_ORM_SQL_SUCCESS_WITH_INFO;
    }
    memcpy(TargetValuePtr, test_odbc_g_large_clob + off, rem + 1U);
    test_odbc_g_mock.stream_offset[1] = total;
    *StrLen_or_IndPtr = (c_orm_sqllen_t)rem;
    return C_ORM_SQL_SUCCESS;
  }
  if (Col_or_Param_Num == 2) {
    size_t total = sizeof(test_odbc_g_large_blob);
    size_t off = test_odbc_g_mock.stream_offset[2];
    size_t rem = total - off;
    size_t cap_b = (size_t)BufferLength;
    if (rem > cap_b) {
      memcpy(TargetValuePtr, test_odbc_g_large_blob + off, cap_b);
      test_odbc_g_mock.stream_offset[2] += cap_b;
      *StrLen_or_IndPtr = C_ORM_SQL_NO_TOTAL;
      return C_ORM_SQL_SUCCESS_WITH_INFO;
    }
    memcpy(TargetValuePtr, test_odbc_g_large_blob + off, rem);
    test_odbc_g_mock.stream_offset[2] = total;
    *StrLen_or_IndPtr = (c_orm_sqllen_t)rem;
    return C_ORM_SQL_SUCCESS;
  }
  {
    /* Multi-chunk UTF-16 WCHAR stream (120 units > 64-unit inline buffer) */
    c_orm_sqlwchar_t full_w[121];
    size_t total_u = 120;
    size_t off_u = test_odbc_g_mock.stream_offset[3];
    size_t rem_u = total_u - off_u;
    size_t cap_u = ((size_t)BufferLength / sizeof(c_orm_sqlwchar_t)) - 1U;
    size_t k;
    if ((int)Col_or_Param_Num != 3) {
      return C_ORM_SQL_ERROR;
    }
    for (k = 0; k < total_u; k++) {
      full_w[k] = (c_orm_sqlwchar_t)('Z' - (k % 20U));
    }
    full_w[total_u] = 0;
    if (rem_u > cap_u) {
      memcpy(TargetValuePtr, full_w + off_u, cap_u * sizeof(c_orm_sqlwchar_t));
      ((c_orm_sqlwchar_t *)TargetValuePtr)[cap_u] = 0;
      test_odbc_g_mock.stream_offset[3] += cap_u;
      *StrLen_or_IndPtr = (c_orm_sqllen_t)(rem_u * sizeof(c_orm_sqlwchar_t));
      return C_ORM_SQL_SUCCESS_WITH_INFO;
    }
    memcpy(TargetValuePtr, full_w + off_u,
           (rem_u + 1U) * sizeof(c_orm_sqlwchar_t));
    test_odbc_g_mock.stream_offset[3] = total_u;
    *StrLen_or_IndPtr = (c_orm_sqllen_t)(rem_u * sizeof(c_orm_sqlwchar_t));
    return C_ORM_SQL_SUCCESS;
  }
}

/**
 * @brief Mock SQLFreeStmt.
 * @param StatementHandle Statement handle.
 * @param Option Reset/close option.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_FreeStmt(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlusmallint_t Option) {
  (void)StatementHandle;
  (void)Option;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLGetDiagRec (ANSI).
 * @param HandleType Handle type.
 * @param Handle Target handle.
 * @param RecNumber 1-based diagnostic record number.
 * @param SQLState Output 5-char SQLSTATE buffer.
 * @param NativeErrorPtr Output native error code.
 * @param MessageText Output diagnostic message buffer.
 * @param BufferLength Message buffer capacity.
 * @param TextLengthPtr Output message length.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_GetDiagRec(
    c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t Handle,
    c_orm_sqlsmallint_t RecNumber, c_orm_sqlchar_t *SQLState,
    c_orm_sqlinteger_t *NativeErrorPtr, c_orm_sqlchar_t *MessageText,
    c_orm_sqlsmallint_t BufferLength, c_orm_sqlsmallint_t *TextLengthPtr) {
  (void)HandleType;
  (void)Handle;
  if (test_odbc_g_mock.flood_diag_recs) {
    C_ORM_STRCPY((char *)SQLState, 6, "HY000");
    *NativeErrorPtr = -1;
    memset(MessageText, 'D', 200);
    MessageText[200] = '\0';
    *TextLengthPtr = test_odbc_g_mock.zero_wide_len ? -1 : 200;
    return C_ORM_SQL_SUCCESS;
  }
  if (RecNumber == 1 && test_odbc_g_mock.diag_msg1) {
    C_ORM_STRCPY((char *)SQLState, 6, test_odbc_g_mock.diag_sqlstate);
    *NativeErrorPtr = test_odbc_g_mock.diag_native;
    C_ORM_STRCPY((char *)MessageText, (size_t)BufferLength,
                 test_odbc_g_mock.diag_msg1);
    *TextLengthPtr =
        test_odbc_g_mock.zero_wide_len
            ? -1
            : (c_orm_sqlsmallint_t)strlen((const char *)MessageText);
    return C_ORM_SQL_SUCCESS;
  }
  if (RecNumber == 2 && test_odbc_g_mock.diag_msg2) {
    C_ORM_STRCPY((char *)SQLState, 6, test_odbc_g_mock.diag_sqlstate);
    *NativeErrorPtr = test_odbc_g_mock.diag_native;
    C_ORM_STRCPY((char *)MessageText, (size_t)BufferLength,
                 test_odbc_g_mock.diag_msg2);
    *TextLengthPtr = (c_orm_sqlsmallint_t)strlen((const char *)MessageText);
    return C_ORM_SQL_SUCCESS;
  }
  return C_ORM_SQL_NO_DATA;
}

/**
 * @brief Mock SQLGetDiagRecW (UTF-16).
 * @param HandleType Handle type.
 * @param Handle Target handle.
 * @param RecNumber 1-based diagnostic record number.
 * @param SQLState Output wide 5-char SQLSTATE buffer.
 * @param NativeErrorPtr Output native error code.
 * @param MessageText Output wide diagnostic message buffer.
 * @param BufferLength Capacity in code units.
 * @param TextLengthPtr Output message unit length.
 * @return SQLRETURN status.
 */
static c_orm_sqlreturn_t C_ORM_SQL_API SQLMock_GetDiagRecW(
    c_orm_sqlsmallint_t HandleType, c_orm_sqlhandle_t Handle,
    c_orm_sqlsmallint_t RecNumber, c_orm_sqlwchar_t *SQLState,
    c_orm_sqlinteger_t *NativeErrorPtr, c_orm_sqlwchar_t *MessageText,
    c_orm_sqlsmallint_t BufferLength, c_orm_sqlsmallint_t *TextLengthPtr) {
  c_orm_sqlchar_t astate[8];
  c_orm_sqlchar_t amsg[256];
  c_orm_sqlsmallint_t alen = 0;
  size_t su = 0;
  size_t mu = 0;
  c_orm_sqlreturn_t r =
      SQLMock_GetDiagRec(HandleType, Handle, RecNumber, astate, NativeErrorPtr,
                         amsg, (c_orm_sqlsmallint_t)sizeof(amsg), &alen);
  if (!C_ORM_SQL_SUCCEEDED(r)) {
    return r;
  }
  c_orm_utf8_to_utf16((const char *)astate, strlen((const char *)astate), 0,
                      SQLState, 6, &su);
  c_orm_utf8_to_utf16((const char *)amsg, strlen((const char *)amsg), 0,
                      MessageText, (size_t)BufferLength, &mu);
  if (test_odbc_g_mock.bad_wide_mode == 1) {
    SQLState[0] = 0xD800U;
  } else if (test_odbc_g_mock.bad_wide_mode == 2) {
    MessageText[0] = 0xD800U;
  }
  *TextLengthPtr = test_odbc_g_mock.zero_wide_len ? 0 : (c_orm_sqlsmallint_t)mu;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLColumns.
 * @param StatementHandle Statement handle.
 * @param CatalogName Catalog pattern.
 * @param NameLength1 Catalog length.
 * @param SchemaName Schema pattern.
 * @param NameLength2 Schema length.
 * @param TableName Table pattern.
 * @param NameLength3 Table length.
 * @param ColumnName Column pattern.
 * @param NameLength4 Column length.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_Columns(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlchar_t *CatalogName,
    c_orm_sqlsmallint_t NameLength1, c_orm_sqlchar_t *SchemaName,
    c_orm_sqlsmallint_t NameLength2, c_orm_sqlchar_t *TableName,
    c_orm_sqlsmallint_t NameLength3, c_orm_sqlchar_t *ColumnName,
    c_orm_sqlsmallint_t NameLength4) {
  int fail = 0;
  (void)StatementHandle;
  (void)CatalogName;
  (void)NameLength1;
  (void)SchemaName;
  (void)NameLength2;
  (void)TableName;
  (void)NameLength3;
  (void)ColumnName;
  (void)NameLength4;
  if (should_fail("Columns", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  test_odbc_g_mock.result_mode = 5;
  test_odbc_g_mock.cur_row = 0;
  test_odbc_g_mock.total_rows = 13;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Mock SQLTables.
 * @param StatementHandle Statement handle.
 * @param CatalogName Catalog pattern.
 * @param NameLength1 Catalog length.
 * @param SchemaName Schema pattern.
 * @param NameLength2 Schema length.
 * @param TableName Table pattern.
 * @param NameLength3 Table length.
 * @param TableType Type filter.
 * @param NameLength4 Type length.
 * @return SQLRETURN status.
 */
c_orm_sqlreturn_t C_ORM_SQL_API test_odbc_SQLMock_Tables(
    c_orm_sqlhstmt_t StatementHandle, c_orm_sqlchar_t *CatalogName,
    c_orm_sqlsmallint_t NameLength1, c_orm_sqlchar_t *SchemaName,
    c_orm_sqlsmallint_t NameLength2, c_orm_sqlchar_t *TableName,
    c_orm_sqlsmallint_t NameLength3, c_orm_sqlchar_t *TableType,
    c_orm_sqlsmallint_t NameLength4) {
  int fail = 0;
  (void)StatementHandle;
  (void)CatalogName;
  (void)NameLength1;
  (void)SchemaName;
  (void)NameLength2;
  (void)TableName;
  (void)NameLength3;
  (void)TableType;
  (void)NameLength4;
  if (should_fail("Tables", &fail) != C_ORM_OK || fail) {
    return C_ORM_SQL_ERROR;
  }
  test_odbc_g_mock.result_mode = 3;
  test_odbc_g_mock.cur_row = 0;
  test_odbc_g_mock.total_rows = 10;
  return C_ORM_SQL_SUCCESS;
}

/**
 * @brief Populates a complete mock `c_orm_odbc_api_t` dispatch table.
 * @param out_api Output dispatch table.
 * @return C_ORM_OK on completion.
 */
c_orm_error_t test_odbc_build_mock_odbc_api(c_orm_odbc_api_t *out_api) {
  memset(out_api, 0, sizeof(*out_api));
  out_api->SQLAllocHandle = test_odbc_SQLMock_AllocHandle;
  out_api->SQLFreeHandle = SQLMock_FreeHandle;
  out_api->SQLSetEnvAttr = SQLMock_SetEnvAttr;
  out_api->SQLSetConnectAttr = SQLMock_SetConnectAttr;
  out_api->SQLDriverConnect = SQLMock_DriverConnect;
  out_api->SQLDriverConnectW = SQLMock_DriverConnectW;
  out_api->SQLConnect = SQLMock_Connect;
  out_api->SQLDisconnect = SQLMock_Disconnect;
  out_api->SQLEndTran = SQLMock_EndTran;
  out_api->SQLSetStmtAttr = test_odbc_SQLMock_SetStmtAttr;
  out_api->SQLPrepare = SQLMock_Prepare;
  out_api->SQLPrepareW = SQLMock_PrepareW;
  out_api->SQLExecute = SQLMock_Execute;
  out_api->SQLBindParameter = SQLMock_BindParameter;
  out_api->SQLNumResultCols = SQLMock_NumResultCols;
  out_api->SQLDescribeCol = test_odbc_SQLMock_DescribeCol;
  out_api->SQLDescribeColW = test_odbc_SQLMock_DescribeColW;
  out_api->SQLFetch = SQLMock_Fetch;
  out_api->SQLGetData = SQLMock_GetData;
  out_api->SQLFreeStmt = SQLMock_FreeStmt;
  out_api->SQLGetDiagRec = SQLMock_GetDiagRec;
  out_api->SQLGetDiagRecW = SQLMock_GetDiagRecW;
  out_api->SQLTables = test_odbc_SQLMock_Tables;
  out_api->SQLColumns = test_odbc_SQLMock_Columns;
  return C_ORM_OK;
}
