#include "protocol.h"

#include <gtest/gtest.h>

#include <string>
#include <vector>

namespace {

std::string payload_as_string(const Packet& pkt) {
    return std::string(pkt.payload.begin(), pkt.payload.end());
}

}  // namespace

TEST(MessageTypeNameTest, ReturnsReadableNamesForKnownValues) {
    EXPECT_STREQ(msg_type_name(MessageType::CONNECT), "CONNECT");
    EXPECT_STREQ(msg_type_name(MessageType::CONNECT_ACK), "CONNECT_ACK");
    EXPECT_STREQ(msg_type_name(MessageType::DATA), "DATA");
    EXPECT_STREQ(msg_type_name(MessageType::DATA_ACK), "DATA_ACK");
    EXPECT_STREQ(msg_type_name(MessageType::PING), "PING");
    EXPECT_STREQ(msg_type_name(MessageType::PONG), "PONG");
    EXPECT_STREQ(msg_type_name(MessageType::ERROR), "ERROR");
    EXPECT_STREQ(msg_type_name(MessageType::DISCONNECT), "DISCONNECT");
}

TEST(MessageTypeNameTest, FallsBackToUnknownForUnexpectedValue) {
    EXPECT_STREQ(msg_type_name(static_cast<MessageType>(0xFF)), "UNKNOWN");
}

TEST(PacketFactoryTest, MakeDataPacketSetsPayloadAndSequence) {
    Packet pkt = make_data_packet("hello", 42);

    EXPECT_EQ(pkt.magic, ETP_MAGIC);
    EXPECT_EQ(pkt.type, MessageType::DATA);
    EXPECT_EQ(pkt.seq, 42u);
    EXPECT_EQ(payload_as_string(pkt), "hello");
    EXPECT_EQ(pkt.length, 0u);
    EXPECT_EQ(pkt.checksum, 0u);
}

TEST(PacketFactoryTest, MakeControlCreatesEmptyPayloadPacket) {
    Packet pkt = make_control(MessageType::PING, 7);

    EXPECT_EQ(pkt.magic, ETP_MAGIC);
    EXPECT_EQ(pkt.type, MessageType::PING);
    EXPECT_EQ(pkt.seq, 7u);
    EXPECT_TRUE(pkt.payload.empty());
    EXPECT_EQ(pkt.length, 0u);
}

TEST(SerializeTest, PopulatesLengthAndChecksum) {
    Packet pkt = make_data_packet("checksum", 9);

    const std::vector<uint8_t> bytes = serialize(pkt);

    EXPECT_EQ(pkt.length, 8u);
    EXPECT_EQ(bytes.size(), ETP_HEADER_SIZE + pkt.length + ETP_TRAILER_SIZE);
    EXPECT_NE(pkt.checksum, 0u);
}

TEST(SerializeDeserializeTest, RoundTripsDataPacket) {
    Packet original = make_data_packet("elementary transfer protocol", 1234);

    const std::vector<uint8_t> bytes = serialize(original);
    const Packet restored = deserialize(bytes);

    EXPECT_EQ(restored.magic, ETP_MAGIC);
    EXPECT_EQ(restored.type, MessageType::DATA);
    EXPECT_EQ(restored.seq, 1234u);
    EXPECT_EQ(restored.length, original.payload.size());
    EXPECT_EQ(restored.payload, original.payload);
    EXPECT_EQ(restored.checksum, original.checksum);
}

TEST(SerializeDeserializeTest, RoundTripsControlPacketWithoutPayload) {
    Packet original = make_control(MessageType::DISCONNECT, 88);

    const std::vector<uint8_t> bytes = serialize(original);
    const Packet restored = deserialize(bytes);

    EXPECT_EQ(restored.type, MessageType::DISCONNECT);
    EXPECT_EQ(restored.seq, 88u);
    EXPECT_TRUE(restored.payload.empty());
    EXPECT_EQ(restored.length, 0u);
}

TEST(DeserializeTest, RejectsTooShortBuffer) {
    const std::vector<uint8_t> bytes = {0xAB, 0xCD, 0x03};

    EXPECT_THROW((void)deserialize(bytes), std::runtime_error);
}

TEST(DeserializeTest, RejectsBadMagic) {
    Packet pkt = make_control(MessageType::PING, 3);
    std::vector<uint8_t> bytes = serialize(pkt);
    bytes[0] = 0x00;
    bytes[1] = 0x00;

    EXPECT_THROW((void)deserialize(bytes), std::runtime_error);
}

TEST(DeserializeTest, RejectsTruncatedPayload) {
    Packet pkt = make_data_packet("abc", 5);
    std::vector<uint8_t> bytes = serialize(pkt);
    bytes.pop_back();
    bytes.pop_back();
    bytes.pop_back();
    bytes.pop_back();

    EXPECT_THROW((void)deserialize(bytes), std::runtime_error);
}

TEST(DeserializeTest, RejectsCorruptedChecksum) {
    Packet pkt = make_data_packet("hello", 11);
    std::vector<uint8_t> bytes = serialize(pkt);
    bytes[ETP_HEADER_SIZE] ^= 0x01;

    EXPECT_THROW((void)deserialize(bytes), std::runtime_error);
}
