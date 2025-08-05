#ifndef TTT_HPP
#define TTT_HPP

#include "libnet.hpp"

#include <bit>
#include <array>
#include <bitset>
#include <cstdint>
#include <list>

inline void clear_screen()
{
#ifdef _WIN32
    system("cls");
#else
    system("clear");
#endif
}

enum packet_type : uint8_t // networking
{
    move, // any legal move
    client_wants_to_join, // client sends this when it is able to join, so at the start and after a game end
    client_has_joined, // server send this to client when it has found an opponent
    exit_game, // server send this to client if the opponent has disconected, or somethging went wrong server-side
};

enum state : uint8_t
{
    won,
    lost
};

enum piece_type : uint8_t
{
    empty,
    p1,
    p2
};

struct game_board
{
public:
    static constexpr int winning_length = 4;
    static constexpr int board_length = 8;
private:
    uint8_t move_count = 0;
    piece_type board[ board_length*board_length ] = {};

public:
    bool make_move(int position); // true if legal, false if not
    bool make_shadow_move(int position); // doesnt do anything, just return true if legal and false if not
    bool has_won(piece_type type); // check if a specific piece has won, should only be used for players
    void set_piece(int position, piece_type type); // force a piece, only for debugging or syncing
    void display(int starting = 1) const;
    int what_player(); // 1 = p1, 2 = p2;
    static int point_to_index(int x, int y);

};

#endif //TTT_HPP
