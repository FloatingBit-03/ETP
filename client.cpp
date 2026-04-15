#include "protocol.h"
#include "logger.h"

#include <iostream>
#include <string>
#include <vector>
#include <cstring>
#include <unistd.h>
#include <arpa/inet.h>

int main() {
    int sock = socket(AF_INET, SOCK_STREAM, 0);

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(9000);
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);

    LOG_INFO("[client] Connecting to server...");
    std::cout<<"[client] connecting to server...\n";

    if (connect(sock, (sockaddr*)&addr, sizeof(addr)) < 0) {
        LOG_ERROR("[client] Connection failed");
        return 1;
    }

    LOG_INFO("[client] Connected to server");
    std::cout<<"[client] Connected to server \n";

    uint32_t seq = 0;

    // CONNECT
    std::string client_id = "Client-01";
    Packet conn = make_data_packet(client_id, seq++);
    conn.type = MessageType::CONNECT;

    LOG_INFO("[client] Sending CONNECT");
    std::cout<<"[client] Sending CONNECT... \n";
    send_packet(sock, conn);

    // receive ACK
    Packet ack = recv_packet(sock);
    LOG_INFO("[client] Received CONNECT_ACK");
    std::cout<<"[client] Received CONNECT_ACK \n";

    // SEND DATA
    std::vector<std::string> messages = {
        "hello, server!",
        "get ready for message transfer",
        "elementary transfer protocol"
    };

    for (const auto& msg : messages) {
        LOG_INFO("[client] Sending DATA");
	std::cout<<"[client] Sending DATA... \n";

        LOG_DEBUG("[client] Payload: " + msg);

        Packet data = make_data_packet(msg, seq++);
        send_packet(sock, data);

        Packet resp = recv_packet(sock);
        LOG_INFO("[client] Received DATA_ACK");
	std::cout<<"[client] Received DATA_ACK... \n";
    }

    // DISCONNECT
    Packet disc = make_control(MessageType::DISCONNECT, seq++);
    send_packet(sock, disc);

    LOG_WARN("[client] Disconnected");
    std::cout<<"[client] Disconnected... \n";

    close(sock);
    return 0;
}
