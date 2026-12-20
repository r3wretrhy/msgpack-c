#include <msgpack.h>

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#endif //defined(__GNUC__)

#include <gtest/gtest.h>

#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif //defined(__GNUC__)

#include <stdio.h>

TEST(pack, num)
{
    msgpack_sbuffer* sbuf = msgpack_sbuffer_new();
    msgpack_packer* pk = msgpack_packer_new(sbuf, msgpack_sbuffer_write);

    EXPECT_EQ(0, msgpack_pack_int(pk, 1));

    msgpack_sbuffer_free(sbuf);
    msgpack_packer_free(pk);
}


TEST(pack, array)
{
    msgpack_sbuffer* sbuf = msgpack_sbuffer_new();
    msgpack_packer* pk = msgpack_packer_new(sbuf, msgpack_sbuffer_write);

    EXPECT_EQ(0, msgpack_pack_array(pk, 3));
    EXPECT_EQ(0, msgpack_pack_int(pk, 1));
    EXPECT_EQ(0, msgpack_pack_int(pk, 2));
    EXPECT_EQ(0, msgpack_pack_int(pk, 3));

    msgpack_sbuffer_free(sbuf);
    msgpack_packer_free(pk);
}


TEST(unpack, sequence)
{
    msgpack_sbuffer* sbuf = msgpack_sbuffer_new();
    msgpack_packer* pk = msgpack_packer_new(sbuf, msgpack_sbuffer_write);

    EXPECT_EQ(0, msgpack_pack_int(pk, 1));
    EXPECT_EQ(0, msgpack_pack_int(pk, 2));
    EXPECT_EQ(0, msgpack_pack_int(pk, 3));

    msgpack_packer_free(pk);

    msgpack_unpack_return success;
    size_t offset = 0;

    msgpack_unpacked msg;
    msgpack_unpacked_init(&msg);

    success = msgpack_unpack_next(&msg, sbuf->data, sbuf->size, &offset);
    EXPECT_EQ(MSGPACK_UNPACK_SUCCESS, success);
    EXPECT_EQ(MSGPACK_OBJECT_POSITIVE_INTEGER, msg.data.type);
    EXPECT_EQ(1u, msg.data.via.u64);

    success = msgpack_unpack_next(&msg, sbuf->data, sbuf->size, &offset);
    EXPECT_EQ(MSGPACK_UNPACK_SUCCESS, success);
    EXPECT_EQ(MSGPACK_OBJECT_POSITIVE_INTEGER, msg.data.type);
    EXPECT_EQ(2u, msg.data.via.u64);

    success = msgpack_unpack_next(&msg, sbuf->data, sbuf->size, &offset);
    EXPECT_EQ(MSGPACK_UNPACK_SUCCESS, success);
    EXPECT_EQ(MSGPACK_OBJECT_POSITIVE_INTEGER, msg.data.type);
    EXPECT_EQ(3u, msg.data.via.u64);

    success = msgpack_unpack_next(&msg, sbuf->data, sbuf->size, &offset);
    EXPECT_EQ(MSGPACK_UNPACK_CONTINUE, success);

    msgpack_sbuffer_free(sbuf);
    msgpack_unpacked_destroy(&msg);
}

TEST(pack, insufficient)
{
    msgpack_sbuffer* sbuf = msgpack_sbuffer_new();
    msgpack_packer* pk = msgpack_packer_new(sbuf, msgpack_sbuffer_write);

    EXPECT_EQ(0, msgpack_pack_int(pk, 255)); // uint8 (2bytes)

    msgpack_unpack_return success;
    size_t offset = 0;

    msgpack_unpacked msg;
    msgpack_unpacked_init(&msg);

    success = msgpack_unpack_next(&msg, sbuf->data, 1, &offset);
    EXPECT_EQ(MSGPACK_UNPACK_CONTINUE, success);
    EXPECT_EQ(1u, offset);

    msgpack_unpacked_destroy(&msg);

    msgpack_sbuffer_free(sbuf);
    msgpack_packer_free(pk);
}

TEST(unpack, container_header_does_not_allocate)
{
    /* Declared counts with no payload. A 5-byte array32/map32 used to ask
     * the zone for every element up front. */
    const char inputs[][5] = {
        { '\xdd', '\xff', '\xff', '\x00', '\x03' }, /* array32, 0xffff0003 */
        { '\xdf', '\xff', '\xff', '\xff', '\xff' }, /* map32, 2^32-1 pairs */
        { '\xdc', '\xff', '\xff', '\x00', '\x00' }, /* array16, 65535 */
        { '\xde', '\xff', '\xff', '\x00', '\x00' }, /* map16, 65535 */
        { '\xdd', '\x00', '\x40', '\x00', '\x00' }, /* array32, 2^22 */
    };
    const size_t lens[] = { 5u, 5u, 3u, 3u, 5u };

    for (size_t i = 0; i < sizeof(lens) / sizeof(lens[0]); ++i) {
        msgpack_unpacked msg;
        msgpack_unpacked_init(&msg);
        size_t off = 0;
        msgpack_unpack_return ret = msgpack_unpack_next(&msg, inputs[i], lens[i], &off);
        EXPECT_EQ(MSGPACK_UNPACK_CONTINUE, ret) << i;
        EXPECT_TRUE(msg.zone == NULL) << i;
        msgpack_unpacked_destroy(&msg);

        msgpack_zone zone;
        ASSERT_TRUE(msgpack_zone_init(&zone, 2048));
        msgpack_object obj;
        off = 0;
        ret = msgpack_unpack(inputs[i], lens[i], &off, &zone, &obj);
        EXPECT_EQ(MSGPACK_UNPACK_CONTINUE, ret) << i;
        EXPECT_TRUE(msgpack_zone_is_empty(&zone)) << i;
        msgpack_zone_destroy(&zone);
    }

    msgpack_unpacked msg;
    msgpack_unpacked_init(&msg);
    size_t off = 0;

    const char empty_array[] = { '\xdd', '\x00', '\x00', '\x00', '\x00' };
    ASSERT_EQ(MSGPACK_UNPACK_SUCCESS, msgpack_unpack_next(&msg, empty_array, sizeof(empty_array), &off));
    EXPECT_EQ(MSGPACK_OBJECT_ARRAY, msg.data.type);
    EXPECT_EQ(0u, msg.data.via.array.size);

    const char empty_map[] = { '\xdf', '\x00', '\x00', '\x00', '\x00' };
    off = 0;
    ASSERT_EQ(MSGPACK_UNPACK_SUCCESS, msgpack_unpack_next(&msg, empty_map, sizeof(empty_map), &off));
    EXPECT_EQ(MSGPACK_OBJECT_MAP, msg.data.type);
    EXPECT_EQ(0u, msg.data.via.map.size);

    const char two_nils[] = { '\xdd', '\x00', '\x00', '\x00', '\x02', '\xc0', '\xc0' };
    off = 0;
    ASSERT_EQ(MSGPACK_UNPACK_SUCCESS, msgpack_unpack_next(&msg, two_nils, sizeof(two_nils), &off));
    EXPECT_EQ(MSGPACK_OBJECT_ARRAY, msg.data.type);
    EXPECT_EQ(2u, msg.data.via.array.size);
    EXPECT_EQ(MSGPACK_OBJECT_NIL, msg.data.via.array.ptr[0].type);
    EXPECT_EQ(MSGPACK_OBJECT_NIL, msg.data.via.array.ptr[1].type);

    const char array16_two[] = { '\xdc', '\x00', '\x02', '\x01', '\x02' };
    off = 0;
    ASSERT_EQ(MSGPACK_UNPACK_SUCCESS, msgpack_unpack_next(&msg, array16_two, sizeof(array16_two), &off));
    EXPECT_EQ(2u, msg.data.via.array.size);
    EXPECT_EQ(1u, msg.data.via.array.ptr[0].via.u64);
    EXPECT_EQ(2u, msg.data.via.array.ptr[1].via.u64);

    /* empty array32 leaves the following object for the next call */
    const char seq[] = { '\xdd', '\x00', '\x00', '\x00', '\x00', '\x07' };
    off = 0;
    ASSERT_EQ(MSGPACK_UNPACK_SUCCESS, msgpack_unpack_next(&msg, seq, sizeof(seq), &off));
    EXPECT_EQ(0u, msg.data.via.array.size);
    ASSERT_EQ(MSGPACK_UNPACK_SUCCESS, msgpack_unpack_next(&msg, seq, sizeof(seq), &off));
    EXPECT_EQ(7u, msg.data.via.u64);

    msgpack_unpacked_destroy(&msg);
}
