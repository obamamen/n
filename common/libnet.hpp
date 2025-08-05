#ifndef LIBNET_HPP
#define LIBNET_HPP

#include <vector>
#include <iostream>
#include <functional>
#include <thread>
#include <mutex>
#include <cstdint>
#include <cstring>
#include <algorithm>

#ifdef _WIN32
    #include <winsock2.h>
    #include <ws2tcpip.h>
    #pragma comment(lib, "Ws2_32.lib")
#else
    #include <sys/socket.h>
    #include <netinet/in.h>
    #include <arpa/inet.h>
    #include <unistd.h>
    #define INVALID_SOCKET (-1)
    #define SOCKET_ERROR (-1)
#endif

namespace ln
{
#ifdef _WIN32
    using socket_t = SOCKET;
#else
    using socket_t = int;
#endif

    inline bool init_libnet()
    {
    #ifdef _WIN32
        WSADATA wsa;
        return WSAStartup(MAKEWORD(2, 2), &wsa) == 0;
    #else
        return true;
    #endif
    }

    inline void shutdown_libnet()
    {
    #ifdef _WIN32
        WSACleanup();
    #endif
    }

    inline void close_socket(socket_t sock)
    {
    #ifdef _WIN32
        closesocket(sock);
    #else
        close(sock);
    #endif
    }

    class server
    {
        public: // ------ PUBLIC ------
        explicit server(const u_short port, std::function<void(socket_t, uint8_t, const std::vector<uint8_t>&)> handler, std::function<void(socket_t)> disconnect_handler = nullptr)
            : _port(port), _handler(std::move(handler)), _disconnect_handler(std::move(disconnect_handler)) {}

        bool start()
        {
            _sock = socket(AF_INET, SOCK_STREAM, 0);
            if (_sock == INVALID_SOCKET) {
                std::cerr << "Failed to create socket.\n";
                return false;
            }

            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_addr.s_addr = INADDR_ANY;
            addr.sin_port = htons(_port);

            if (bind(_sock, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) == SOCKET_ERROR)
            {
                std::cerr << "Bind failed.\n";
                close_socket(_sock);
                return false;
            }

            if (listen(_sock, 5) == SOCKET_ERROR)
            {
                std::cerr << "Listen failed.\n";
                close_socket(_sock);
                return false;
            }

            _running = true;
            _accept_thread = std::thread(&server::accept_loop, this);
            std::cout << "Server listening on port " << _port << "\n";
            return true;
        }

        void stop()
        {
            {
                std::lock_guard<std::mutex> lock(_mutex);
                _running = false;
            }

            close_socket(_sock);

            {
                std::lock_guard<std::mutex> lock(_mutex);
                for (auto client : _clients) {
                    close_socket(client);
                }
                _clients.clear();
            }

            if (_accept_thread.joinable()) {
                _accept_thread.join();
            }
        }

        std::vector<socket_t> get_clients() {
            std::lock_guard<std::mutex> lock(_mutex);
            return _clients;
        }

        bool send_payload(socket_t client, uint8_t type, const std::vector<uint8_t>& payload)
        {
            std::vector<uint8_t> buffer;
            buffer.push_back(type);
            buffer.insert(buffer.end(), payload.begin(), payload.end());

            int sent = send(client, reinterpret_cast<const char*>(buffer.data()), (int)buffer.size(), 0);
            return sent == (int)buffer.size();
        }

        private: // ------ PRIVATE ------

        void accept_loop()
        {
            while (_running)
            {
                socket_t client = accept(_sock, nullptr, nullptr);
                if (client == INVALID_SOCKET) continue;

                {
                    std::lock_guard<std::mutex> lock(_mutex);
                    _clients.push_back(client);
                    std::cout << "Client " << client << " connected.\n";
                }

                std::thread(&server::client_loop, this, client).detach();
            }
        }

        void client_loop(const socket_t client)
        {
            while (true)
            {
                uint8_t type;
                int recv_type = recv(client, reinterpret_cast<char*>(&type), 1, 0);
                if (recv_type <= 0) break;

                char buffer[2048];
                int recv_data = recv(client, buffer, sizeof(buffer), 0);
                if (recv_data <= 0) break;

                std::vector<uint8_t> payload(buffer, buffer + recv_data);
                _handler(client, type, payload);
            }


            remove_client(client);
        }

        void remove_client(socket_t client)
        {
            {
                std::lock_guard<std::mutex> lock(_mutex);
                const auto new_end = std::remove(_clients.begin(), _clients.end(), client);
                _clients.erase(new_end, _clients.end());
            }
            close_socket(client);
            if (_disconnect_handler != nullptr) _disconnect_handler(client);
        }

        socket_t _sock{};
        u_short _port;
        std::vector<socket_t> _clients;
        std::function<void(socket_t, uint8_t, const std::vector<uint8_t>&)> _handler;
        std::function<void(socket_t)> _disconnect_handler = nullptr;
        std::thread _accept_thread;
        std::mutex _mutex;
        bool _running{false};
    };

    class client
    {
    public: // ------ PUBLIC ------
    explicit client(std::function<void(uint8_t, const std::vector<uint8_t>&)> handler)
        : _handler(std::move(handler)) {}

    bool connect_to(const std::string& host, u_short port)
    {
        _sock = socket(AF_INET, SOCK_STREAM, 0);
        if (_sock == INVALID_SOCKET) {
            std::cerr << "Socket creation failed.\n";
            return false;
        }

        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(port);

        if (inet_pton(AF_INET, host.c_str(), &addr.sin_addr) <= 0) {
            std::cerr << "Invalid address: " << host << "\n";
            return false;
        }

        if (connect(_sock, (sockaddr*)&addr, sizeof(addr)) == SOCKET_ERROR) {
            std::cerr << "Connection failed.\n";
            close_socket(_sock);
            return false;
        }

        _running = true;
        _recv_thread = std::thread(&client::recv_loop, this);
        return true;
    }

    void disconnect()
    {
        _running = false;
        close_socket(_sock);
        if (_recv_thread.joinable())
            _recv_thread.join();
    }

    ~client()
    {
        disconnect();
    }

    bool send_payload(uint8_t type, const std::vector<uint8_t>& payload)
    {
        std::vector<uint8_t> buffer;
        buffer.push_back(type);
        buffer.insert(buffer.end(), payload.begin(), payload.end());

        int sent = send(_sock, reinterpret_cast<const char*>(buffer.data()), buffer.size(), 0);
        return sent == static_cast<int>(buffer.size());
    }

    private: // ------ PRIVATE ------
    void recv_loop()
    {
        char buffer[2048];
        while (_running)
        {
            uint8_t type;
            int t = recv(_sock, reinterpret_cast<char*>(&type), 1, 0);
            if (t <= 0) break;

            int len = recv(_sock, buffer, sizeof(buffer), 0);
            if (len <= 0) break;

            std::vector<uint8_t> payload(buffer, buffer + len);
            _handler(type, payload);
        }

        _running = false;
        close_socket(_sock);
    }

    socket_t _sock{};
    std::function<void(uint8_t, const std::vector<uint8_t>&)> _handler;
    std::thread _recv_thread;
    bool _running{false};
};


}

#endif //LIBNET_HPP
