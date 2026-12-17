/**
 * @file c_orm_api.h
 * @brief Umbrella public header for the c-orm high-level ORM API.
 */

#ifndef C_ORM_API_H
#define C_ORM_API_H

/* clang-format off */
#include "c_orm_db.h"
#include "c_orm_meta.h"
#include "abstract_struct.h"
#include "c_orm_api_crud.h"
#include "c_orm_api_relations.h"
#include "c_orm_api_reflection.h"
#include "c_orm_api_session.h"
/* clang-format on */

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

/** @brief Macro marker indicating the modular c-orm high-level API headers are
 * loaded. */
#define C_ORM_API_MODULAR_HEADERS 1

#ifdef __cplusplus
}
#endif /* __cplusplus */

#endif /* C_ORM_API_H */
