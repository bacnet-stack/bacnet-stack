/**
 * @file
 * @brief Host File object startup for this port.
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_BACFILE_INIT_H
#define BACNET_BACFILE_INIT_H
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
#include "bacnet/basic/sys/filename.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

BACNET_STACK_EXPORT
FILENAME_IDENTITY bacfile_path_identity(const char *path1, const char *path2);
BACNET_STACK_EXPORT
void bacfile_port_init(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif
