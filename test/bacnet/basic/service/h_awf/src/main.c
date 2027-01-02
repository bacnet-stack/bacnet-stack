/**
 * @file
 * @brief Functional tests for handler_atomic_write_file bounds checks
 * @author Steve Karg <skarg@users.sourceforge.net>
 * @date 2026
 * @copyright SPDX-License-Identifier: MIT
 *
 * Tests exercise the two guards added to handler_atomic_write_file:
 *   1. fileStartPosition < -1  -> PDU_TYPE_ERROR (INVALID_FILE_START_POSITION)
 *   2. fileStartRecord < -1    -> PDU_TYPE_ERROR (INVALID_FILE_START_POSITION)
 * and verify the success paths still produce PDU_TYPE_COMPLEX_ACK.
 */
#include <string.h>
#include <stdbool.h>
#include <stdint.h>
#include <zephyr/ztest.h>
/* BACnet Stack defines - first */
#include "bacnet/bacdef.h"
/* BACnet Stack API */
#include "bacnet/bacenum.h"
#include "bacnet/bacstr.h"
#include "bacnet/bacerror.h"
#include "bacnet/apdu.h"
#include "bacnet/npdu.h"
#include "bacnet/awf.h"
#include "bacnet/basic/services.h"
#include "bacnet/basic/tsm/tsm.h"

/* Stub control variables defined in bacfile_stub.c */
extern bool Bacfile_Valid_Instance_Result;
extern bool Bacfile_Write_Stream_Data_Result;
extern bool Bacfile_Stream_Capacity_Exceeded_Result;
extern bool Bacfile_Write_Record_Data_Result;
extern bool Bacfile_File_Access_Stream_Result;
extern bool Bacfile_Record_Count_Known;
extern size_t Bacfile_Record_Count_Result;

/**
 * @brief Build a minimal BACNET_CONFIRMED_SERVICE_DATA for use as the
 *        service_data argument.
 */
static void
make_service_data(BACNET_CONFIRMED_SERVICE_DATA *sd, uint8_t invoke_id)
{
    memset(sd, 0, sizeof(BACNET_CONFIRMED_SERVICE_DATA));
    sd->invoke_id = invoke_id;
    sd->priority = MESSAGE_PRIORITY_NORMAL;
    sd->segmented_message = false;
}

/**
 * @brief Build a minimal AWF stream request into service_request[].
 * @return number of bytes encoded, or negative on failure
 */
static int make_stream_request(
    uint8_t *service_request,
    int32_t fileStartPosition,
    const uint8_t *payload,
    size_t payload_len)
{
    BACNET_ATOMIC_WRITE_FILE_DATA req = { 0 };

    req.object_type = OBJECT_FILE;
    req.object_instance = 0;
    req.access = FILE_STREAM_ACCESS;
    req.type.stream.fileStartPosition = fileStartPosition;
    octetstring_init(&req.fileData[0], payload, payload_len);
    return awf_service_encode_apdu(service_request, &req);
}

/**
 * @brief Build a minimal AWF record request into service_request[].
 * @return number of bytes encoded, or negative on failure
 */
static int make_record_request(
    uint8_t *service_request,
    int32_t fileStartRecord,
    const uint8_t *payload,
    size_t payload_len)
{
    BACNET_ATOMIC_WRITE_FILE_DATA req = { 0 };

    req.object_type = OBJECT_FILE;
    req.object_instance = 0;
    req.access = FILE_RECORD_ACCESS;
    req.type.record.fileStartRecord = fileStartRecord;
    req.type.record.returnedRecordCount = 1;
    octetstring_init(&req.fileData[0], payload, payload_len);
    return awf_service_encode_apdu(service_request, &req);
}

/* -------------------------------------------------------------------------
 * Test 1: service_len == 0  -> REJECT (missing required parameter)
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_EmptyRequest)
#else
static void testHandlerAWF_EmptyRequest(void)
#endif
{
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    int pdu_len, apdu_offset;

    make_service_data(&service_data, 1);
    Bacfile_Valid_Instance_Result = false;
    Bacfile_Write_Stream_Data_Result = false;
    pdu_len = handler_atomic_write_file_encode(
        transmit_buffer, NULL, 0, &src, &npdu_data, &service_data);
    zassert_true(pdu_len > 0, "encoding failed: len=%d", pdu_len);
    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)pdu_len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_REJECT,
        "Expected PDU_TYPE_REJECT (0x%02x), got 0x%02x",
        (unsigned)PDU_TYPE_REJECT, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * Test 2: stream access with fileStartPosition < -1  -> ERROR
 *
 * The staged change added a guard that returns
 * ERROR_CODE_INVALID_FILE_START_POSITION when fileStartPosition < -1.
 * The special value -1 means "append"; anything below -1 is invalid.
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_InvalidStreamStartPosition)
#else
static void testHandlerAWF_InvalidStreamStartPosition(void)
#endif
{
    uint8_t payload[] = { "test data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_stream_request(service_request, -2, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 2);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = true;
    Bacfile_Write_Stream_Data_Result = false;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_ERROR,
        "Expected PDU_TYPE_ERROR (0x%02x) for fileStartPosition=-2, got 0x%02x",
        (unsigned)PDU_TYPE_ERROR, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * Test 3: valid stream write (fileStartPosition=0)  -> ComplexACK
 *
 * Verify the stream success path still works after the new guard.
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_ValidStreamWrite)
#else
static void testHandlerAWF_ValidStreamWrite(void)
#endif
{
    uint8_t payload[] = { "test data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_stream_request(service_request, 0, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 3);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = true;
    Bacfile_Write_Stream_Data_Result = true;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_COMPLEX_ACK,
        "Expected PDU_TYPE_COMPLEX_ACK (0x%02x) for valid stream write, "
        "got 0x%02x",
        (unsigned)PDU_TYPE_COMPLEX_ACK, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * Test 4: valid stream append (fileStartPosition=-1)  -> ComplexACK
 *
 * -1 is the special "append to end of file" value and must be accepted.
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_ValidStreamAppend)
#else
static void testHandlerAWF_ValidStreamAppend(void)
#endif
{
    uint8_t payload[] = { "append data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_stream_request(service_request, -1, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 4);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = true;
    Bacfile_Write_Stream_Data_Result = true;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_COMPLEX_ACK,
        "Expected PDU_TYPE_COMPLEX_ACK (0x%02x) for stream append "
        "(fileStartPosition=-1), got 0x%02x",
        (unsigned)PDU_TYPE_COMPLEX_ACK, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * Test 5: record access with fileStartRecord < -1  -> ERROR
 *
 * The staged change added a guard that returns
 * ERROR_CODE_INVALID_FILE_START_POSITION when fileStartRecord < -1.
 * The special value -1 means "append"; anything below -1 is invalid.
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_InvalidRecordStartPosition)
#else
static void testHandlerAWF_InvalidRecordStartPosition(void)
#endif
{
    uint8_t payload[] = { "record data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_record_request(service_request, -2, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 5);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = false;
    Bacfile_Write_Record_Data_Result = false;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_ERROR,
        "Expected PDU_TYPE_ERROR (0x%02x) for fileStartRecord=-2, got 0x%02x",
        (unsigned)PDU_TYPE_ERROR, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * Test 6: valid record write (fileStartRecord=0)  -> ComplexACK
 *
 * Verify the record success path still works after the new guard.
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_ValidRecordWrite)
#else
static void testHandlerAWF_ValidRecordWrite(void)
#endif
{
    uint8_t payload[] = { "record data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_record_request(service_request, 0, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 6);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = false;
    Bacfile_Write_Record_Data_Result = true;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_COMPLEX_ACK,
        "Expected PDU_TYPE_COMPLEX_ACK (0x%02x) for valid record write, "
        "got 0x%02x",
        (unsigned)PDU_TYPE_COMPLEX_ACK, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * Test 7: valid record append (fileStartRecord=-1)  -> ComplexACK
 *
 * -1 is the special "append to end of file" value and must be accepted.
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_ValidRecordAppend)
#else
static void testHandlerAWF_ValidRecordAppend(void)
#endif
{
    uint8_t payload[] = { "append record" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_record_request(service_request, -1, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 7);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = false;
    Bacfile_Write_Record_Data_Result = true;
    Bacfile_Record_Count_Known = true;
    Bacfile_Record_Count_Result = 3;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    Bacfile_Record_Count_Known = false;
    Bacfile_Record_Count_Result = 0;
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_COMPLEX_ACK,
        "Expected PDU_TYPE_COMPLEX_ACK (0x%02x) for record append "
        "(fileStartRecord=-1), got 0x%02x",
        (unsigned)PDU_TYPE_COMPLEX_ACK, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * The ack of a record append has the actual start record
 * ------------------------------------------------------------------------- */
static int32_t record_write_ack_start(int32_t start, size_t records)
{
    uint8_t payload[] = { "record data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    BACNET_ATOMIC_WRITE_FILE_DATA ack = { 0 };
    uint8_t invoke_id = 0;
    int apdu_offset, len, service_len;

    service_len =
        make_record_request(service_request, start, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);
    make_service_data(&service_data, 31);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = false;
    Bacfile_Write_Record_Data_Result = true;
    Bacfile_Record_Count_Known = true;
    Bacfile_Record_Count_Result = records;
    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    Bacfile_Record_Count_Known = false;
    Bacfile_Record_Count_Result = 0;
    zassert_true(len > 0, "encoding failed: len=%d", len);
    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_COMPLEX_ACK, NULL);
    len = awf_ack_decode_apdu(
        &transmit_buffer[apdu_offset], (unsigned)(len - apdu_offset),
        &invoke_id, &ack);
    zassert_true(len > 0, "ack decoding failed: len=%d", len);
    zassert_equal(ack.access, FILE_RECORD_ACCESS, NULL);

    return ack.type.record.fileStartRecord;
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_RecordAckStartRecord)
#else
static void testHandlerAWF_RecordAckStartRecord(void)
#endif
{
    /* append reports the record number where the data were written */
    zassert_equal(record_write_ack_start(-1, 5), 5, NULL);
    zassert_equal(record_write_ack_start(-1, 0), 0, NULL);
    /* other start records are echoed */
    zassert_equal(record_write_ack_start(2, 5), 2, NULL);
    zassert_equal(record_write_ack_start(5, 5), 5, NULL);
    zassert_equal(record_write_ack_start(9, 5), 9, NULL);
}

/* -------------------------------------------------------------------------
 * An append without a known, representable record count is an error
 * ------------------------------------------------------------------------- */
static uint8_t record_append_pdu_type(bool known, size_t records)
{
    uint8_t payload[] = { "record data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_record_request(service_request, -1, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);
    make_service_data(&service_data, 33);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = false;
    Bacfile_Write_Record_Data_Result = true;
    Bacfile_Record_Count_Known = known;
    Bacfile_Record_Count_Result = records;
    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    Bacfile_Record_Count_Known = false;
    Bacfile_Record_Count_Result = 0;
    zassert_true(len > 0, "encoding failed: len=%d", len);
    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);

    return transmit_buffer[apdu_offset];
}

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_RecordAppendCountUnavailable)
#else
static void testHandlerAWF_RecordAppendCountUnavailable(void)
#endif
{
    zassert_equal(
        record_append_pdu_type(false, 0), (uint8_t)PDU_TYPE_ERROR, NULL);
    zassert_equal(
        record_append_pdu_type(true, (size_t)INT32_MAX),
        (uint8_t)PDU_TYPE_COMPLEX_ACK, NULL);
#if (SIZE_MAX > INT32_MAX)
    zassert_equal(
        record_append_pdu_type(true, (size_t)INT32_MAX + 1),
        (uint8_t)PDU_TYPE_ERROR, NULL);
#endif
}

/* -------------------------------------------------------------------------
 * A failed record write is reported as an error
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_RecordWriteFailure)
#else
static void testHandlerAWF_RecordWriteFailure(void)
#endif
{
    uint8_t payload[] = { "record data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_record_request(service_request, 0, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);
    make_service_data(&service_data, 32);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = false;
    Bacfile_Write_Record_Data_Result = false;
    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);
    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_ERROR, NULL);
}

/* -------------------------------------------------------------------------
 * Test 8: stream request against a record-configured File object -> ERROR
 *
 * bacfile_file_access_stream() reports the File object is configured for
 * FILE_RECORD_ACCESS, but the request asks for FILE_STREAM_ACCESS.  The
 * handler must reject the mismatch with ERROR_CODE_INVALID_FILE_ACCESS_METHOD
 * before ever calling bacfile_write_stream_data().
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_StreamRequestOnRecordFile)
#else
static void testHandlerAWF_StreamRequestOnRecordFile(void)
#endif
{
    uint8_t payload[] = { "test data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_stream_request(service_request, 0, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 8);
    Bacfile_Valid_Instance_Result = true;
    /* File object is configured for FILE_RECORD_ACCESS */
    Bacfile_File_Access_Stream_Result = false;
    /* backend must never be reached: force it to fail if it is called */
    Bacfile_Write_Stream_Data_Result = true;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_ERROR,
        "Expected PDU_TYPE_ERROR (0x%02x) for stream request on a "
        "record-configured file, got 0x%02x",
        (unsigned)PDU_TYPE_ERROR, (unsigned)transmit_buffer[apdu_offset]);
}

/* -------------------------------------------------------------------------
 * Test 9: record request against a stream-configured File object -> ERROR
 *
 * bacfile_file_access_stream() reports the File object is configured for
 * FILE_STREAM_ACCESS, but the request asks for FILE_RECORD_ACCESS.  The
 * handler must reject the mismatch with ERROR_CODE_INVALID_FILE_ACCESS_METHOD
 * before ever calling bacfile_write_record_data().
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_RecordRequestOnStreamFile)
#else
static void testHandlerAWF_RecordRequestOnStreamFile(void)
#endif
{
    uint8_t payload[] = { "record data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int apdu_offset, len, service_len;

    service_len =
        make_record_request(service_request, 0, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);

    make_service_data(&service_data, 9);
    Bacfile_Valid_Instance_Result = true;
    /* File object is configured for FILE_STREAM_ACCESS */
    Bacfile_File_Access_Stream_Result = true;
    /* backend must never be reached: force it to fail if it is called */
    Bacfile_Write_Record_Data_Result = true;

    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    zassert_true(len > 0, "encoding failed: len=%d", len);

    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_equal(
        transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_ERROR,
        "Expected PDU_TYPE_ERROR (0x%02x) for record request on a "
        "stream-configured file, got 0x%02x",
        (unsigned)PDU_TYPE_ERROR, (unsigned)transmit_buffer[apdu_offset]);
}

#if defined(BACNET_BACKUP_RESTORE)
/* Stub control variables defined in device_stub.c */
extern const uint32_t Device_Stub_Configuration_File;
extern unsigned Device_Stub_Restart_Count;

/**
 * @brief Send a stream AtomicWriteFile request and count the backup
 *  failure timeout restarts it caused
 * @param instance [in] The File object instance to write
 * @return The number of restarts
 */
static unsigned awf_restart_count(uint32_t instance)
{
    uint8_t payload[] = { "test data" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ATOMIC_WRITE_FILE_DATA req = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    int service_len;

    req.object_type = OBJECT_FILE;
    req.object_instance = instance;
    req.access = FILE_STREAM_ACCESS;
    req.type.stream.fileStartPosition = 0;
    octetstring_init(&req.fileData[0], payload, sizeof(payload));
    service_len = awf_service_encode_apdu(service_request, &req);
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);
    make_service_data(&service_data, 20);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = true;
    Bacfile_Write_Stream_Data_Result = true;
    Device_Stub_Restart_Count = 0;
    (void)handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);

    return Device_Stub_Restart_Count;
}

/* -------------------------------------------------------------------------
 * Only writing a configuration file restarts the backup failure timeout
 * ------------------------------------------------------------------------- */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_BackupFailureTimeout)
#else
static void testHandlerAWF_BackupFailureTimeout(void)
#endif
{
    zassert_equal(awf_restart_count(Device_Stub_Configuration_File), 1, NULL);
    zassert_equal(
        awf_restart_count(Device_Stub_Configuration_File + 1), 0, NULL);
}
#endif

/**
 * @brief A stream write past the designed limit returns FILE_FULL.
 *  135-2024 Clause 14.2.
 */
#if defined(CONFIG_ZTEST_NEW_API)
ZTEST(h_awf_tests, testHandlerAWF_StreamFileFull)
#else
static void testHandlerAWF_StreamFileFull(void)
#endif
{
    uint8_t payload[] = { "x" };
    uint8_t service_request[480] = { 0 };
    uint8_t transmit_buffer[480] = { 0 };
    BACNET_ADDRESS src = { 0 };
    BACNET_CONFIRMED_SERVICE_DATA service_data = { 0 };
    BACNET_NPDU_DATA npdu_data = { 0 };
    BACNET_ERROR_CLASS error_class = ERROR_CLASS_DEVICE;
    BACNET_ERROR_CODE error_code = ERROR_CODE_OTHER;
    uint8_t invoke_id = 0;
    BACNET_CONFIRMED_SERVICE service = SERVICE_CONFIRMED_ACKNOWLEDGE_ALARM;
    int apdu_offset = 0;
    int len = 0;
    int service_len = 0;
    int decoded = 0;

    service_len =
        make_stream_request(service_request, 0, payload, sizeof(payload));
    zassert_true(service_len > 0, "encoding failed: len=%d", service_len);
    make_service_data(&service_data, 11);
    Bacfile_Valid_Instance_Result = true;
    Bacfile_File_Access_Stream_Result = true;
    Bacfile_Write_Stream_Data_Result = true;
    Bacfile_Stream_Capacity_Exceeded_Result = true;
    len = handler_atomic_write_file_encode(
        transmit_buffer, service_request, (uint16_t)service_len, &src,
        &npdu_data, &service_data);
    Bacfile_Stream_Capacity_Exceeded_Result = false;
    zassert_true(len > 0, "encoding failed: len=%d", len);
    apdu_offset = bacnet_npdu_decode(
        transmit_buffer, (uint16_t)len, NULL, NULL, &npdu_data);
    zassert_true(apdu_offset >= 0, NULL);
    zassert_equal(transmit_buffer[apdu_offset], (uint8_t)PDU_TYPE_ERROR, NULL);
    decoded = bacerror_decode_service_request(
        &transmit_buffer[apdu_offset + 1], (unsigned)(len - apdu_offset - 1),
        &invoke_id, &service, &error_class, &error_code);
    zassert_true(decoded > 0, NULL);
    zassert_equal(error_class, ERROR_CLASS_OBJECT, NULL);
    zassert_equal(error_code, ERROR_CODE_FILE_FULL, NULL);
}

/**
 * @}
 */

#if defined(CONFIG_ZTEST_NEW_API)
ZTEST_SUITE(h_awf_tests, NULL, NULL, NULL, NULL, NULL);
#else
void test_main(void)
{
#if defined(BACNET_BACKUP_RESTORE)
    ztest_test_suite(
        h_awf_tests, ztest_unit_test(testHandlerAWF_EmptyRequest),
        ztest_unit_test(testHandlerAWF_InvalidStreamStartPosition),
        ztest_unit_test(testHandlerAWF_ValidStreamWrite),
        ztest_unit_test(testHandlerAWF_ValidStreamAppend),
        ztest_unit_test(testHandlerAWF_InvalidRecordStartPosition),
        ztest_unit_test(testHandlerAWF_ValidRecordWrite),
        ztest_unit_test(testHandlerAWF_ValidRecordAppend),
        ztest_unit_test(testHandlerAWF_RecordAckStartRecord),
        ztest_unit_test(testHandlerAWF_RecordAppendCountUnavailable),
        ztest_unit_test(testHandlerAWF_RecordWriteFailure),
        ztest_unit_test(testHandlerAWF_StreamRequestOnRecordFile),
        ztest_unit_test(testHandlerAWF_RecordRequestOnStreamFile),
        ztest_unit_test(testHandlerAWF_StreamFileFull),
        ztest_unit_test(testHandlerAWF_BackupFailureTimeout));
#else
    ztest_test_suite(
        h_awf_tests, ztest_unit_test(testHandlerAWF_EmptyRequest),
        ztest_unit_test(testHandlerAWF_InvalidStreamStartPosition),
        ztest_unit_test(testHandlerAWF_ValidStreamWrite),
        ztest_unit_test(testHandlerAWF_ValidStreamAppend),
        ztest_unit_test(testHandlerAWF_InvalidRecordStartPosition),
        ztest_unit_test(testHandlerAWF_ValidRecordWrite),
        ztest_unit_test(testHandlerAWF_ValidRecordAppend),
        ztest_unit_test(testHandlerAWF_RecordAckStartRecord),
        ztest_unit_test(testHandlerAWF_RecordAppendCountUnavailable),
        ztest_unit_test(testHandlerAWF_RecordWriteFailure),
        ztest_unit_test(testHandlerAWF_StreamRequestOnRecordFile),
        ztest_unit_test(testHandlerAWF_RecordRequestOnStreamFile),
        ztest_unit_test(testHandlerAWF_StreamFileFull));
#endif

    ztest_run_test_suite(h_awf_tests);
}
#endif
