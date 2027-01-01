/**
 * @file
 * @brief Host File object startup for this port.
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_BACFILE_INIT_H
#define BACNET_BACFILE_INIT_H
#include <stdbool.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"

#ifdef __cplusplus
extern "C" {
#endif /* __cplusplus */

BACNET_STACK_EXPORT
bool bacfile_same_file(const char *path1, const char *path2);
BACNET_STACK_EXPORT
void bacfile_port_init(void);

#ifdef __cplusplus
}
#endif /* __cplusplus */
#endif
