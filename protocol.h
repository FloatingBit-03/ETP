#pragma once

// ─────────────────────────────────────────────────────────────────────────────
//  Elementary Transfer Protocol  (ETP)
// ─────────────────────────────────────────────────────────────────────────────

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <stdexcept>

#include "logger.h"   // ✅ ADD LOGGER

#ifdef _WIN32
#include <winsock2.h>
#ifdef ERROR
#undef ERROR
#endif
#else
#include <arpa/inet.h>
#endif

// ── Constants ────────────────────────────────────────────────────────────────

constexpr uint16_t ETP_MAGIC        = 0xABCD;
constexpr size_t   ETP_HEADER_SIZE  = 2 + 1 + 4 + 4;
constexpr size_t   ETP_TRAILER_SIZE = 4;
constexpr size_t   ETP_MAX_PAYLOAD  = 65535;

// ── Message types ────────────────────────────────────────────────────────────

enum class MessageType : uint8_t {
    CONNECT      = 0x01,
    CONNECT_ACK  = 0x02,
    DATA         = 0x03,
    DATA_ACK     = 0x04,
    PING         = 0x05,
    PONG         = 0x06,
    ERROR        = 0x07,
    DISCONNECT   = 0x08,
};

inline const char* msg_type_name(MessageType t) {
    switch (t) {
        case MessageType::CONNECT:     return "CONNECT";
        case MessageType::CONNECT_ACK: return "CONNECT_ACK";
        case MessageType::DATA:        return "DATA";
        case MessageType::DATA_ACK:    return "DATA_ACK";
        case MessageType::PING:        return "PING";
        case MessageType::PONG:        return "PONG";
        case MessageType::ERROR:       return "ERROR";
        case MessageType::DISCONNECT:  return "DISCONNECT";
        default:                       return "UNKNOWN";
    }
}

// ── Packet structure ─────────────────────────────────────────────────────────

struct Packet {
    uint16_t    magic    = ETP_MAGIC;
    MessageType type     = MessageType::CONNECT;
    uint32_t    seq      = 0;
    uint32_t    length   = 0;
    std::vector<uint8_t> payload;
    uint32_t    checksum = 0;
};

// ── CRC-32 ───────────────────────────────────────────────────────────────────

inline uint32_t crc32(const uint8_t* data, size_t len) {
    uint32_t crc = 0xFFFFFFFF;
    while (len--) {
        crc ^= *data++;
        for (int i = 0; i < 8; ++i)
            crc = (crc >> 1) ^ (0xEDB88320u * (crc & 1));
    }
    return crc ^ 0xFFFFFFFF;
}

// ── SERIALIZE ────────────────────────────────────────────────────────────────

inline std::vector<uint8_t> serialize(Packet& pkt) {
    pkt.length = static_cast<uint32_t>(pkt.payload.size());
    pkt.magic  = ETP_MAGIC;

    LOG_DEBUG("[protocol] Serializing packet");
    LOG_DEBUG("[protocol] Type: " + std::string(msg_type_name(pkt.type)));
    LOG_DEBUG("[protocol] Seq: " + std::to_string(pkt.seq));
    LOG_DEBUG("[protocol] Payload size: " + std::to_string(pkt.length));

    if (pkt.length > ETP_MAX_PAYLOAD) {
        LOG_ERROR("[protocol] Payload too large: " + std::to_string(pkt.length));
        throw std::runtime_error("Payload exceeds maximum allowed size");
    }

    std::vector<uint8_t> buf;
    buf.reserve(ETP_HEADER_SIZE + pkt.length + ETP_TRAILER_SIZE);

    // magic
    uint16_t magic_be = htons(pkt.magic);
    buf.push_back(reinterpret_cast<uint8_t*>(&magic_be)[0]);
    buf.push_back(reinterpret_cast<uint8_t*>(&magic_be)[1]);

    // type
    buf.push_back(static_cast<uint8_t>(pkt.type));

    // seq
    uint32_t seq_be = htonl(pkt.seq);
    for (int i = 0; i < 4; ++i)
        buf.push_back(reinterpret_cast<uint8_t*>(&seq_be)[i]);

    // length
    uint32_t len_be = htonl(pkt.length);
    for (int i = 0; i < 4; ++i)
        buf.push_back(reinterpret_cast<uint8_t*>(&len_be)[i]);

    // payload
    buf.insert(buf.end(), pkt.payload.begin(), pkt.payload.end());

    // checksum
    pkt.checksum = crc32(buf.data(), buf.size());
    LOG_DEBUG("[protocol] Computed checksum: " + std::to_string(pkt.checksum));

    uint32_t csum_be = htonl(pkt.checksum);
    for (int i = 0; i < 4; ++i)
        buf.push_back(reinterpret_cast<uint8_t*>(&csum_be)[i]);

    return buf;
}

// ── DESERIALIZE ──────────────────────────────────────────────────────────────

inline Packet deserialize(const std::vector<uint8_t>& buf) {
    LOG_DEBUG("[protocol] Deserializing packet");
    LOG_DEBUG("[protocol] Buffer size: " + std::to_string(buf.size()));

    const size_t min_size = ETP_HEADER_SIZE + ETP_TRAILER_SIZE;
    if (buf.size() < min_size) {
        LOG_ERROR("[protocol] Buffer too short");
        throw std::runtime_error("Buffer too short");
    }

    size_t pos = 0;
    Packet pkt;

    // magic
    uint16_t magic_be;
    std::memcpy(&magic_be, buf.data() + pos, 2); pos += 2;
    pkt.magic = ntohs(magic_be);

    if (pkt.magic != ETP_MAGIC) {
        LOG_ERROR("[protocol] Invalid magic");
        throw std::runtime_error("Bad magic bytes");
    }

    // type
    pkt.type = static_cast<MessageType>(buf[pos++]);

    // seq
    uint32_t seq_be;
    std::memcpy(&seq_be, buf.data() + pos, 4); pos += 4;
    pkt.seq = ntohl(seq_be);

    // length
    uint32_t len_be;
    std::memcpy(&len_be, buf.data() + pos, 4); pos += 4;
    pkt.length = ntohl(len_be);

    LOG_DEBUG("[protocol] Type: " + std::string(msg_type_name(pkt.type)));
    LOG_DEBUG("[protocol] Seq: " + std::to_string(pkt.seq));
    LOG_DEBUG("[protocol] Length: " + std::to_string(pkt.length));

    if (pkt.length > ETP_MAX_PAYLOAD) {
        LOG_ERROR("[protocol] Payload length too large: " + std::to_string(pkt.length));
        throw std::runtime_error("Payload too large");
    }

    if (buf.size() < pos + pkt.length + ETP_TRAILER_SIZE) {
        LOG_ERROR("[protocol] Buffer too short for payload");
        throw std::runtime_error("Buffer too short for payload");
    }

    // payload
    pkt.payload.assign(buf.begin() + pos, buf.begin() + pos + pkt.length);
    pos += pkt.length;

    // checksum
    uint32_t computed = crc32(buf.data(), pos);

    uint32_t csum_be;
    std::memcpy(&csum_be, buf.data() + pos, 4);
    pkt.checksum = ntohl(csum_be);

    LOG_DEBUG("[protocol] Received checksum: " + std::to_string(pkt.checksum));
    LOG_DEBUG("[protocol] Computed checksum: " + std::to_string(computed));

    if (pkt.checksum != computed) {
        LOG_ERROR("[protocol] Checksum mismatch");
        throw std::runtime_error("Checksum mismatch");
    }

    return pkt;
}

// ── Helpers ──────────────────────────────────────────────────────────────────

inline Packet make_data_packet(const std::string& text, uint32_t seq) {
    Packet p;
    p.type    = MessageType::DATA;
    p.seq     = seq;
    p.payload = std::vector<uint8_t>(text.begin(), text.end());
    return p;
}

inline Packet make_control(MessageType type, uint32_t seq) {
    Packet p;
    p.type = type;
    p.seq  = seq;
    return p;
}
    
  // ── Framed send / receive (shared) ───────────────────────────────────────────

inline void send_all(int fd, const uint8_t* buf, size_t n) {
    size_t sent = 0;
    while (sent < n) {
        ssize_t r = ::send(fd, buf + sent, n - sent, 0);
        if (r <= 0)
            throw std::runtime_error("send() failed");
        sent += r;
    }
}

inline void recv_all(int fd, uint8_t* buf, size_t n) {
    size_t got = 0;
    while (got < n) {
        ssize_t r = ::recv(fd, buf + got, n - got, 0);
        if (r <= 0)
            throw std::runtime_error("recv() failed");
        got += r;
    }
}

inline void send_packet(int fd, Packet& pkt) {
    auto bytes = serialize(pkt);
    uint32_t frame_len = htonl(static_cast<uint32_t>(bytes.size()));

    send_all(fd, reinterpret_cast<uint8_t*>(&frame_len), 4);
    send_all(fd, bytes.data(), bytes.size());

    LOG_DEBUG("[protocol] Sent packet, size: " + std::to_string(bytes.size()));
}

inline Packet recv_packet(int fd) {
    uint32_t frame_len_be = 0;
    recv_all(fd, reinterpret_cast<uint8_t*>(&frame_len_be), 4);

    uint32_t frame_len = ntohl(frame_len_be);

    LOG_DEBUG("[protocol] Receiving packet, size: " + std::to_string(frame_len));

    std::vector<uint8_t> buf(frame_len);
    recv_all(fd, buf.data(), frame_len);

    return deserialize(buf);
}
