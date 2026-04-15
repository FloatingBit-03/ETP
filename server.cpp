// ─────────────────────────────────────────────────────────────────────────────
//  Elementary Transfer Protocol  –  Server
//  server.cpp
// ─────────────────────────────────────────────────────────────────────────────

#include "protocol.h"
#include "logger.h"

#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <cstring>
#include <cstdio>
#include <cctype>

// POSIX socket headers
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <errno.h>

// ── Session ───────────────────────────────────────────────────────────────────

static void handle_client(int client_fd, const std::string& peer_addr) {
    LOG_INFO("[server] Connection from " + peer_addr);

    uint32_t server_seq = 0;

    try {
        // CONNECT
        Packet conn = recv_packet(client_fd);
        if (conn.type != MessageType::CONNECT)
            throw std::runtime_error("Expected CONNECT");

        std::string client_id(conn.payload.begin(), conn.payload.end());

        LOG_INFO("[server] CONNECT from client-id=\"" + client_id +
                 "\" seq=" + std::to_string(conn.seq));

	std::cout << "[server] CONNECT from client-id=\"" << client_id
                  << "\"  seq=" << conn.seq << "\n";

        // CONNECT_ACK
        std::string ack_msg = "Welcome, " + client_id + "!";
        Packet ack = make_data_packet(ack_msg, server_seq++);
        ack.type = MessageType::CONNECT_ACK;

        send_packet(client_fd, ack);
        LOG_INFO("[server] Sent CONNECT_ACK");
	
	std::cout<<"[server sent CONNECT_ACK \n";
        // Loop
        while (true) {
            Packet incoming = recv_packet(client_fd);

            LOG_INFO("[server] Received " +
                     std::string(msg_type_name(incoming.type)) +
                     " seq=" + std::to_string(incoming.seq));

	    std::cout << "[server] Received " << msg_type_name(incoming.type)
                      << "  seq=" << incoming.seq << "\n";

            if (incoming.type == MessageType::DISCONNECT) {
                LOG_WARN("[server] Client sent DISCONNECT - closing session");
		std::cout<<"[server] Client sent DISCONNECT- closing session \n";
                break;
            }

            if (incoming.type == MessageType::PING) {
                Packet pong = make_control(MessageType::PONG, server_seq++);
                send_packet(client_fd, pong);
                LOG_INFO("[server] Sent PONG");
		std::cout<<"[server] Sent PONG \n";
                continue;
            }

            if (incoming.type == MessageType::DATA) {
                std::string text(incoming.payload.begin(), incoming.payload.end());

                LOG_INFO("[server] DATA payload (" +
                         std::to_string(incoming.length) +
                         " bytes): \"" + text + "\"");

		std::cout << "[server] DATA payload (" << incoming.length
                          << " bytes): \"" << text << "\"\n";

                // Uppercase transform
                for (auto& c : text)
                    c = static_cast<char>(toupper(static_cast<unsigned char>(c)));

                Packet reply = make_data_packet(text, server_seq++);
                reply.type = MessageType::DATA_ACK;

                send_packet(client_fd, reply);
                LOG_INFO("[server] Sent DATA_ACK");
		std::cout<<"[server] Sent DATA_ACK \n";
                continue;
            }

            // Unknown type
            std::string err_msg = "Unexpected message type";
            Packet err = make_data_packet(err_msg, server_seq++);
            err.type = MessageType::ERROR;
            send_packet(client_fd, err);

            LOG_ERROR("[server] Unexpected message type received");
        }

    } catch (const std::exception& ex) {
        LOG_ERROR(std::string("[server] Session error: ") + ex.what());
    }

    ::close(client_fd);
    LOG_WARN("[server] Connection with " + peer_addr + " closed");
    std::cout << "[server] Connection with " << peer_addr << " closed\n\n";
}

// ── main ──────────────────────────────────────────────────────────────────────

int main(int argc, char* argv[]) {
    int port = (argc > 1) ? std::stoi(argv[1]) : 9000;

    int server_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (server_fd < 0) {
        perror("socket");
        return 1;
    }

    int opt = 1;
    ::setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(static_cast<uint16_t>(port));

    if (::bind(server_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("bind");
        return 1;
    }

    if (::listen(server_fd, 5) < 0) {
        perror("listen");
        return 1;
    }

    LOG_INFO("[server] Listening on port " + std::to_string(port) + " (ETP/1.0)");
    std::cout << "[server] Listening on port " << port << "  (ETP/1.0)\n\n";

    
    while (true) {
        sockaddr_in peer_addr{};
        socklen_t peer_len = sizeof(peer_addr);

        int client_fd = ::accept(server_fd,
                                 reinterpret_cast<sockaddr*>(&peer_addr),
                                 &peer_len);

        if (client_fd < 0) {
            perror("accept");
            continue;
        }

        char peer_ip[INET_ADDRSTRLEN];
        ::inet_ntop(AF_INET, &peer_addr.sin_addr, peer_ip, sizeof(peer_ip));

        std::string peer =
            std::string(peer_ip) + ":" +
            std::to_string(ntohs(peer_addr.sin_port));

        handle_client(client_fd, peer);
    }

    ::close(server_fd);
    return 0;
}
