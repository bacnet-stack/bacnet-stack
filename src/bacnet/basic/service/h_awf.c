/**
 * @file
 * @brief AtomicWriteFile-Request service handler
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2006
 * @copyright SPDX-License-Identifier: MIT
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacstr.h"
#include "bacnet/bacerror.h"
#include "bacnet/bacdcode.h"
#include "bacnet/apdu.h"
#include "bacnet/npdu.h"
#include "bacnet/abort.h"
#include "bacnet/reject.h"
#include "bacnet/awf.h"
/* basic objects, services, TSM, and datalink */
#include "bacnet/basic/object/device.h"
#include "bacnet/basic/tsm/tsm.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/sys/debug.h"
#include "bacnet/datalink/datalink.h"
#include "bacnet/basic/object/bacfile.h"

/*
from BACnet SSPC-135-2004

14. FILE ACCESS SERVICES

This clause defines the set of services used to access and
manipulate files contained in BACnet devices. The concept of files
is used here as a network-visible representation for a collection
of octets of arbitrary length and meaning. This is an abstract
concept only and does not imply the use of disk, tape or other
mass storage devices in the server devices. These services may
be used to access vendor-defined files as well as specific
files defined in the BACnet protocol standard.
Every file that is accessible by File Access Services shall
have a corresponding File object in the BACnet device. This File
object is used to identify the particular file by name. In addition,
the File object provides access to "header information," such
as the file's total size, creation date, and type. File Access
Services may model files in two ways: as a continuous stream of
octets or as a contiguous sequence of numbered records.
The File Access Services provide atomic read and write operations.
In this context "atomic" means that during the execution
of a read or write operation, no other AtomicReadFile or
AtomicWriteFile operations are allowed for the same file.
Synchronization of these services with internal operations
of the BACnet device is a local matter and is not defined by this
standard.
*/

/**
 * @brief Encode an AtomicWriteFile ACK or Error response into a caller-supplied
 *        buffer.  The public handler_atomic_write_file() wrapper calls this
 *        function with Handler_Transmit_Buffer so that the encoding logic is
 *        independently testable.
 * @param apdu  Output buffer for the encoded PDU (NPDU + APDU), or NULL to
 *              calculate the required length only.
 * @param service_request  The raw APDU payload of the received request.
 * @param service_len  Length of service_request in bytes.
 * @param src  Source address of the request (used for NPDU encoding).
 * @param npdu_data  NPDU data structure to populate during encoding.
 * @param service_data  Confirmed-service metadata from the request.
 * @return Total number of bytes written (NPDU + APDU), or 0 on failure.
 */
int handler_atomic_write_file_encode(
    uint8_t *apdu,
    uint8_t *service_request,
    uint16_t service_len,
    BACNET_ADDRESS *src,
    BACNET_NPDU_DATA *npdu_data,
    BACNET_CONFIRMED_SERVICE_DATA *service_data)
{
    BACNET_ATOMIC_WRITE_FILE_DATA data;
    int len = 0;
    int pdu_len = 0;
    bool error = false;
    size_t record_count = 0;
    BACNET_ADDRESS my_address;
    BACNET_ERROR_CLASS error_class = ERROR_CLASS_OBJECT;
    BACNET_ERROR_CODE error_code = ERROR_CODE_UNKNOWN_OBJECT;

    debug_log_fprintf(
        DEBUG_LOG_DEBUG, stderr, "Received AtomicWriteFile Request!\n");
    /* encode the NPDU portion of the packet */
    datalink_get_my_address(&my_address);
    npdu_encode_npdu_data(npdu_data, false, service_data->priority);
    len = npdu_encode_pdu(apdu, src, &my_address, npdu_data);
    pdu_len += len;
    if (apdu) {
        apdu += len;
    }
    if (service_len == 0) {
        len = reject_encode_apdu(
            apdu, service_data->invoke_id,
            REJECT_REASON_MISSING_REQUIRED_PARAMETER);
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "AWF: Missing Required Parameter. Sending Reject!\n");
        pdu_len += len;
        return pdu_len;
    } else if (service_data->segmented_message) {
        len = abort_encode_apdu(
            apdu, service_data->invoke_id,
            ABORT_REASON_SEGMENTATION_NOT_SUPPORTED, true);
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr,
            "AWF: Segmented Message. Sending Abort!\n");
        pdu_len += len;
        return pdu_len;
    }
    len = awf_decode_service_request(service_request, service_len, NULL);
    if (len < 0) {
        /* bad decoding - send an abort */
        len = abort_encode_apdu(
            apdu, service_data->invoke_id, ABORT_REASON_OTHER, true);
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "AWF: Bad Encoding. Sending Abort!\n");
        pdu_len += len;
        return pdu_len;
    }
    len = awf_decode_service_request(service_request, service_len, &data);
    if (len < 0) {
        /* an input buffer capacity has been exceeded in this device */
        len = abort_encode_apdu(
            apdu, service_data->invoke_id, ABORT_REASON_BUFFER_OVERFLOW, true);
        debug_log_fprintf(
            DEBUG_LOG_ERROR, stderr, "AWF: Buffer Overflow. Sending Abort!\n");
        pdu_len += len;
        return pdu_len;
    }
    if (data.object_type == OBJECT_FILE) {
#if defined BACNET_BACKUP_RESTORE
        if (Device_Is_Configuration_File(data.object_instance)) {
            Device_Backup_Failure_Timeout_Restart();
        }
#endif
        if (!bacfile_valid_instance(data.object_instance)) {
            error = true;
        } else if (
            bacfile_file_access_stream(data.object_instance) !=
            (data.access == FILE_STREAM_ACCESS)) {
            error = true;
            error_class = ERROR_CLASS_SERVICES;
            error_code = ERROR_CODE_INVALID_FILE_ACCESS_METHOD;
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "AWF: File Access Method Mismatch. Sending Error!\n");
        } else if (data.access == FILE_STREAM_ACCESS) {
            if (data.type.stream.fileStartPosition < -1) {
                error = true;
                error_class = ERROR_CLASS_SERVICES;
                error_code = ERROR_CODE_INVALID_FILE_START_POSITION;
            } else if (bacfile_stream_capacity_exceeded(
                           data.object_instance,
                           data.type.stream.fileStartPosition,
                           octetstring_length(&data.fileData[0]))) {
                /* 135-2024 Clause 14.2: the File object is full. */
                error = true;
                error_class = ERROR_CLASS_OBJECT;
                error_code = ERROR_CODE_FILE_FULL;
            } else if (bacfile_write_stream_data(&data)) {
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "AWF: Stream offset %d, %d bytes\n",
                    data.type.stream.fileStartPosition,
                    (int)octetstring_length(&data.fileData[0]));
                len = awf_ack_encode_apdu(apdu, service_data->invoke_id, &data);
                pdu_len += len;
            } else {
                error = true;
                error_class = ERROR_CLASS_OBJECT;
                error_code = ERROR_CODE_FILE_ACCESS_DENIED;
            }
        } else if (data.access == FILE_RECORD_ACCESS) {
            if (data.type.record.fileStartRecord < -1) {
                error = true;
                error_class = ERROR_CLASS_SERVICES;
                error_code = ERROR_CODE_INVALID_FILE_START_POSITION;
            } else if (
                (data.type.record.fileStartRecord == -1) &&
                (!bacfile_record_count(data.object_instance, &record_count) ||
                 (record_count > INT32_MAX))) {
                /* an append must report where the data were written */
                error = true;
                error_class = ERROR_CLASS_OBJECT;
                error_code = ERROR_CODE_FILE_ACCESS_DENIED;
            } else if (bacfile_write_record_data(&data)) {
                if (data.type.record.fileStartRecord == -1) {
                    /* the ack has the actual start record of an append */
                    data.type.record.fileStartRecord = (int32_t)record_count;
                }
                debug_log_fprintf(
                    DEBUG_LOG_DEBUG, stderr,
                    "AWF: StartRecord %d, RecordCount %u\n",
                    data.type.record.fileStartRecord,
                    data.type.record.returnedRecordCount);
                len = awf_ack_encode_apdu(apdu, service_data->invoke_id, &data);
                pdu_len += len;
            } else {
                error = true;
                error_class = ERROR_CLASS_OBJECT;
                error_code = ERROR_CODE_FILE_ACCESS_DENIED;
            }
        } else {
            error = true;
            error_class = ERROR_CLASS_SERVICES;
            error_code = ERROR_CODE_INVALID_FILE_ACCESS_METHOD;
            debug_log_fprintf(
                DEBUG_LOG_ERROR, stderr,
                "AWF: Invalid File Access Method. Sending Error!\n");
        }
    } else {
        error = true;
        error_class = ERROR_CLASS_SERVICES;
        error_code = ERROR_CODE_INCONSISTENT_OBJECT_TYPE;
    }
    if (error) {
        len = bacerror_encode_apdu(
            apdu, service_data->invoke_id, SERVICE_CONFIRMED_ATOMIC_WRITE_FILE,
            error_class, error_code);
        pdu_len += len;
    }

    return pdu_len;
}

/**
 * @brief Handler for the AtomicWriteFile service. Encodes and sends an ACK or
 * Error response based on the provided request and service data.
 * @param service_request The APDU portion of the request.
 * @param service_len The length of the service_request buffer.
 * @param src The source address to send the response to.
 * @param service_data The confirmed service data from the request.
 */
void handler_atomic_write_file(
    uint8_t *service_request,
    uint16_t service_len,
    BACNET_ADDRESS *src,
    BACNET_CONFIRMED_SERVICE_DATA *service_data)
{
    int pdu_len = 0;
    int bytes_sent = 0;
    BACNET_NPDU_DATA npdu_data = { 0 };

    pdu_len = handler_atomic_write_file_encode(
        Handler_Transmit_Buffer, service_request, service_len, src, &npdu_data,
        service_data);
    bytes_sent = datalink_send_pdu(
        src, &npdu_data, &Handler_Transmit_Buffer[0], pdu_len);
    if (bytes_sent <= 0) {
        debug_perror("AWF: Failed to send PDU\n");
    }
}
