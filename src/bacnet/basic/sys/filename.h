/**
 * @file
 * @brief API for functions used to manipulate filenames
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2007
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_SYS_FILENAME_H
#define BACNET_SYS_FILENAME_H
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* standard includes */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* longest filename, without the directory, that most file systems accept */
#ifndef BACNET_FILE_NAME_LEN_MAX
#define BACNET_FILE_NAME_LEN_MAX 255
#endif

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

BACNET_STACK_EXPORT
const char *filename_remove_path(const char *filename_in);
BACNET_STACK_EXPORT
size_t filename_length_limit(const char *pathname, size_t name_max);
BACNET_STACK_EXPORT
bool filename_path_lexical_valid(const char *pathname);
BACNET_STACK_EXPORT
bool filename_path_valid(const char *pathname);
BACNET_STACK_EXPORT
bool filename_allowed_dir_add(const char *dir);
BACNET_STACK_EXPORT
bool filename_allowed_parent_dir_add(const char *pathname);
BACNET_STACK_EXPORT
void filename_allowed_dir_clear(void);
BACNET_STACK_EXPORT
size_t filename_allowed_dir_count(void);
BACNET_STACK_EXPORT
const char *filename_allowed_dir_get(size_t index);
BACNET_STACK_EXPORT
size_t filename_allowed_dirs_parse(const char *dirs);
BACNET_STACK_EXPORT
bool filename_denied_path_add(const char *pathname);
BACNET_STACK_EXPORT
void filename_denied_path_clear(void);
BACNET_STACK_EXPORT
bool filename_path_denied(const char *pathname);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif
