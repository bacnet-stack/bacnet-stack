/**
 * @file
 * @brief Deprecated names of the stdio BACnet File object backend.
 * @details The backend moved to bacnet/basic/sys/bstdiofs.h, and the host
 *  startup moved to bacfile-init.h in each port directory. Use those names in
 *  new code. This header keeps existing applications building.
 * @copyright SPDX-License-Identifier: MIT
 */
#ifndef BACNET_FILE_POSIX_H
#define BACNET_FILE_POSIX_H
#include "bacnet/basic/sys/bstdiofs.h"
#include "bacfile-init.h"

#ifndef BACNET_FILE_POSIX_MAX_PAD_RECORDS
#define BACNET_FILE_POSIX_MAX_PAD_RECORDS BACNET_FILE_STDIO_MAX_PAD_RECORDS
#endif
#ifndef BACNET_FILE_POSIX_MAX_PAD_BYTES
#define BACNET_FILE_POSIX_MAX_PAD_BYTES BACNET_FILE_STDIO_MAX_PAD_BYTES
#endif

#define bacfile_posix_file_size bacfile_stdio_file_size
#define bacfile_posix_record_count bacfile_stdio_record_count
#define bacfile_posix_file_size_set bacfile_stdio_file_size_set
#define bacfile_posix_read_stream_data bacfile_stdio_read_stream_data
#define bacfile_posix_write_stream_data bacfile_stdio_write_stream_data
#define bacfile_posix_write_record_data bacfile_stdio_write_record_data
#define bacfile_posix_read_record_data bacfile_stdio_read_record_data
#define bacfile_posix_local_file_size bacfile_stdio_local_file_size
#define bacfile_posix_local_record_count bacfile_stdio_local_record_count
#define bacfile_posix_local_file_size_set bacfile_stdio_local_file_size_set
#define bacfile_posix_local_read_stream_data \
    bacfile_stdio_local_read_stream_data
#define bacfile_posix_local_write_stream_data \
    bacfile_stdio_local_write_stream_data
#define bacfile_posix_local_write_record_data \
    bacfile_stdio_local_write_record_data
#define bacfile_posix_local_read_record_data \
    bacfile_stdio_local_read_record_data
/* also registers the host file-identity check */
#define bacfile_posix_init bacfile_port_init

#endif
