#include <iostream>
#include <cassert>
#include <vector>
#include <stdexcept>

#include "protocol.h"

extern bool ENABLE_LOGGING;

//--------------------------------------------------
// Helper for comparing packets
//--------------------------------------------------
void expect_packet_eq(const Packet& a, const Packet& b) {
    assert(a.magic == b.magic);
    assert(a.type == b.type);
    assert(a.seq == b.seq);
    assert(a.length == b.length);
    assert(a.payload == b.payload);
}

//--------------------------------------------------
// 1. Test msg_type_name()
//--------------------------------------------------
void test_msg_type_name() {
    assert(std::string(msg_type_name(MessageType::CONNECT)) == "CONNECT");
    assert(std::string(msg_type_name(MessageType::DATA)) == "DATA");
    assert(std::string(msg_type_name(MessageType::PING)) == "PING");
}

//--------------------------------------------------
// 2. Test CRC32
//--------------------------------------------------
void test_crc32() {
    const uint8_t data[] = {1, 2, 3, 4};
    uint32_t c1 = crc32(data, 4);
    uint32_t c2 = crc32(data, 4);

    assert(c1 == c2); // deterministic
}

//--------------------------------------------------
// 3. Serialize + Deserialize (CORE TEST)
//--------------------------------------------------
void test_serialize_deserialize() {
    Packet p;
    p.type = MessageType::DATA;
    p.seq = 42;
    p.payload = { 'H', 'e', 'l', 'l', 'o' };

    auto bytes = serialize(p);
    Packet out = deserialize(bytes);

    expect_packet_eq(p, out);
}

//--------------------------------------------------
// 4. Empty Payload
//--------------------------------------------------
void test_empty_payload() {
    Packet p;
    p.type = MessageType::PING;
    p.seq = 1;

    auto bytes = serialize(p);
    Packet out = deserialize(bytes);

    assert(out.payload.empty());
}

//--------------------------------------------------
// 5. Max Payload Boundary
//--------------------------------------------------
void test_max_payload() {
    Packet p;
    p.type = MessageType::DATA;
    p.seq = 99;
    p.payload = std::vector<uint8_t>(ETP_MAX_PAYLOAD, 'A');

    auto bytes = serialize(p);
    Packet out = deserialize(bytes);

    assert(out.payload.size() == ETP_MAX_PAYLOAD);
}

//--------------------------------------------------
// 6. Payload Too Large (should throw)
//--------------------------------------------------
void test_payload_too_large() {
    Packet p;
    p.payload = std::vector<uint8_t>(ETP_MAX_PAYLOAD + 1);

    try {
        serialize(p);
        assert(false); // should not reach
    } catch (const std::runtime_error&) {
        // expected
    }
}

//--------------------------------------------------
// 7. Bad Magic (corrupt packet)
//--------------------------------------------------
void test_bad_magic() {
    Packet p = make_data_packet("Hello", 1);
    auto bytes = serialize(p);

    // corrupt magic
    bytes[0] = 0x00;

    try {
        deserialize(bytes);
        assert(false);
    } catch (const std::runtime_error&) {
        // expected
    }
}

//--------------------------------------------------
// 8. Checksum Mismatch
//--------------------------------------------------
void test_checksum_mismatch() {
    Packet p = make_data_packet("Hello", 1);
    auto bytes = serialize(p);

    // corrupt payload
    bytes[10] ^= 0xFF;

    try {
        deserialize(bytes);
        assert(false);
    } catch (const std::runtime_error&) {
        // expected
    }
}

//--------------------------------------------------
// 9. Buffer Too Short
//--------------------------------------------------
void test_buffer_too_short() {
    std::vector<uint8_t> buf = {1, 2, 3};

    try {
        deserialize(buf);
        assert(false);
    } catch (const std::runtime_error&) {
        // expected
    }
}

//--------------------------------------------------
// 10. Helper: make_data_packet()
//--------------------------------------------------
void test_make_data_packet() {
    Packet p = make_data_packet("ABC", 7);

    assert(p.type == MessageType::DATA);
    assert(p.seq == 7);
    assert(p.payload.size() == 3);
}

//--------------------------------------------------
// 11. Helper: make_control()
//--------------------------------------------------
void test_make_control() {
    Packet p = make_control(MessageType::PING, 5);

    assert(p.type == MessageType::PING);
    assert(p.seq == 5);
    assert(p.payload.empty());
}
//---------------------------------------------------
// 12. Unknown Message Type (Edge Case)
//---------------------------------------------------
void test_unknown_message_type() {
    Packet p;
    p.type = static_cast<MessageType>(0xFF); // invalid
    p.seq = 1;

    auto bytes = serialize(p);
    Packet out = deserialize(bytes);

    assert(out.type == static_cast<MessageType>(0xFF));
}

//------------------------------------------------------
// 13. Corrupt Length Field (Critical Bug Catcher)
//------------------------------------------------------
void test_corrupt_length() {
    Packet p = make_data_packet("Hello", 1);
    auto bytes = serialize(p);

    // corrupt length field (byte 7-10)
    bytes[7] = 0xFF;

    try {
        deserialize(bytes);
        assert(false);
    } catch (...) {
        // expected
    }
}

//--------------------------------------------------------
// 14. CRC Sensitivity Test
//--------------------------------------------------------
void test_crc_sensitivity() {
    Packet p = make_data_packet("Hello", 1);
    auto bytes = serialize(p);

    auto original = bytes;

    // change one byte
    bytes[5] ^= 0x01;

    try {
        deserialize(bytes);
        assert(false);
    } catch (...) {
        // expected
    }
}

//-----------------------------------------------------------
// 15. Large Sequence Numbers
//-----------------------------------------------------------
void test_large_seq() {
    Packet p = make_data_packet("Test", 0xFFFFFFFF);
    auto bytes = serialize(p);

    Packet out = deserialize(bytes);

    assert(out.seq == 0xFFFFFFFF);
}

//------------------------------------------------------------
// 16. Binary Payload (Not Just Text)
//------------------------------------------------------------
void test_binary_payload() {
    Packet p;
    p.type = MessageType::DATA;
    p.seq = 10;
    p.payload = {0x00, 0xFF, 0x10, 0x20};

    auto bytes = serialize(p);
    Packet out = deserialize(bytes);

    assert(out.payload == p.payload);
}

//--------------------------------------------------
// MAIN
//--------------------------------------------------
int main() {
    ENABLE_LOGGING = false; // 🔥 disable logs for testing
    std::cout << "Running ETP Protocol Tests...\n";

    test_msg_type_name();
    test_crc32();
    test_serialize_deserialize();
    test_empty_payload();
    test_max_payload();
    test_payload_too_large();
    test_bad_magic();
    test_checksum_mismatch();
    test_buffer_too_short();
    test_make_data_packet();
    test_make_control();

    std::cout << "All tests passed ✅\n";
    return 0;
}