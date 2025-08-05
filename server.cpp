#include "common/ttt.hpp"
#include <thread>
#include <chrono>
#include <mutex>
#include <list>
#include <algorithm>
#include <iostream>

struct net_game
{
    ln::socket_t _player1;
    ln::socket_t _player2;
    game_board _board{};

    net_game(ln::socket_t player1, ln::socket_t player2)
        : _player1(player1), _player2(player2)
    {}
};

std::mutex active_clients_mutex;
std::list<ln::socket_t> active_clients;

std::mutex active_games_mutex;
std::list<net_game> active_games;

std::mutex waiting_client_mutex;
ln::socket_t waiting_client = 0;

void notify_exit_game(ln::server& server, ln::socket_t client)
{
    server.send_payload(client, exit_game, {1});
}

net_game* find_game_by_client(ln::socket_t client)
{
    std::lock_guard<std::mutex> lock(active_games_mutex);
    auto it = std::find_if(active_games.begin(), active_games.end(),
        [&](const net_game& game) {
            return game._player1 == client || game._player2 == client;
        });
    if (it == active_games.end())
        return nullptr;

    return &(*it);
}

bool is_client_in_any_game(ln::socket_t client)
{
    return find_game_by_client(client) != nullptr;
}

void remove_game_by_client(ln::server& server, ln::socket_t client)
{
    std::lock_guard<std::mutex> lock(active_games_mutex);

    auto it = std::find_if(active_games.begin(), active_games.end(),
        [&](const net_game& game) {
            return game._player1 == client || game._player2 == client;
        });

    if (it != active_games.end())
    {
        ln::socket_t player1 = it->_player1;
        ln::socket_t player2 = it->_player2;

        notify_exit_game(server, player1);
        notify_exit_game(server, player2);

        std::cout << "remove_game_by_client\n";

        active_games.erase(it);
    }
}


bool game_is_over(game_board& board)
{
    return board.has_won(p1) || board.has_won(p2);
}

int main()
{
    ln::init_libnet();
    std::cout << "Server started!\n";

    ln::server server(9000,
        [&](ln::socket_t client, uint8_t type, std::vector<uint8_t> payload)
        {
            if (type == client_wants_to_join)
            {
                std::cout << "Client " << client << " wants to join\n";

                if (is_client_in_any_game(client))
                    return; // Already in a game

                {
                    std::lock_guard<std::mutex> lock(waiting_client_mutex);
                    if (waiting_client == 0)
                    {
                        waiting_client = client;
                        std::cout << "Client " << client << " is waiting for an opponent\n";
                    }
                    else if (waiting_client != client)
                    {
                        {
                            std::lock_guard<std::mutex> lock(active_games_mutex);
                            active_games.emplace_front(client, waiting_client);
                        }

                        server.send_payload(client, client_has_joined, {2});
                        server.send_payload(waiting_client, client_has_joined, {1});

                        std::cout << "Game started between " << client << " and " << waiting_client << "\n";

                        waiting_client = 0;
                    }
                }
            }
            else if (type == move)
            {
                net_game* game = find_game_by_client(client);
                if (!game)
                    return;

                // bool isp1 = (game->_player1 == client);
                // if ((int)game->_board.what_player() != isp1+1)
                //     return;

                if (payload.size() != sizeof(int))
                    return;

                int move_value = std::bit_cast<int>(*reinterpret_cast<const std::array<uint8_t, sizeof(int)>*>(payload.data()));

                std::cout << "Client " << client << " sent " << move_value << "\n";

                {
                    if (game->_board.make_move(move_value))
                    {

                    }
                    else
                    {
                        std::cout << "Illegal move by " << client << "\n";
                        return;
                    }

                    std::lock_guard<std::mutex> lock(active_games_mutex);
                    game->_board.display();

                    server.send_payload(game->_player1 == client ? game->_player2 : game->_player1, move, payload);

                    if (game_is_over(game->_board))
                    {
                        notify_exit_game(server, game->_player1);
                        notify_exit_game(server, game->_player2);

                        active_games.remove_if([&](const net_game& g) {
                            return (g._player1 == game->_player1 && g._player2 == game->_player2);
                        });

                        std::cout << "Game ended between " << game->_player1 << " and " << game->_player2 << "\n";
                    }
                }
            }
        },
        [&](ln::socket_t client) // disconnect handler
        {
            std::cout << "Client " << client << " disconnected\n";

            remove_game_by_client(server, client);

            {
                std::lock_guard<std::mutex> lock(active_clients_mutex);
                active_clients.remove(client);
            }

            {
                std::lock_guard<std::mutex> lock(waiting_client_mutex);
                if (waiting_client == client)
                    waiting_client = 0;
            }

        }
    );

    server.start();

    while (true)
    {
        {
            // std::lock_guard<std::mutex> lock(active_games_mutex);
            // for (const auto& game : active_games)
            // {
            //     std::cout << "Game active: " << game._player1 << " vs " << game._player2 << "\n";
            // }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }

    std::cout << "Press ENTER to stop server...\n";
    std::cin.get();

    server.stop();
    ln::shutdown_libnet();

    return 0;
}
