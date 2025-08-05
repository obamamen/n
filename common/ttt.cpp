#include "ttt.hpp"

bool game_board::has_won(piece_type type)
{
    auto get = [&](int x, int y) -> piece_type {
        if (x < 0 || y < 0 || x >= board_length || y >= board_length)
            return empty;
        return board[y * board_length + x];
    };

    for (int y = 0; y < board_length; ++y)
    {
        for (int x = 0; x < board_length; ++x)
        {
            // Skip cells that aren't the current player's
            if (get(x, y) != type) continue;

            // Directions: (dx, dy)
            constexpr int directions[4][2] = {
                {1, 0},   // Right
                {0, 1},   // Down
                {1, 1},   // Down-right (main diagonal)
                {1,-1}   // Up-right (anti-diagonal)
            };

            for (const auto& [dx, dy] : directions)
            {
                int count = 1;

                for (int i = 1; i < winning_length; ++i)
                {
                    const int nx = x + dx * i;
                    const int ny = y + dy * i;

                    if (get(nx, ny) == type)
                        count++;
                    else
                        break;
                }

                if (count >= winning_length)
                    return true;
            }
        }
    }

    return false;
}

bool game_board::make_shadow_move(int position)
{
    if (position < 0 || position >= board_length*board_length)
    {
        return false;
    }

    if (board[position] != piece_type::empty)
    {
        return false;
    }

    return true;
}


bool game_board::make_move(int position)
{
    if (!make_shadow_move(position))
    {
        return false;
    }

    board[position] = this->move_count%2==0 ? piece_type::p1 : piece_type::p2;
    this->move_count++;
    return true;
}

void game_board::set_piece(int position, piece_type type)
{
    if (position < 0 || position >= board_length*board_length)
    {
        return;
    }

    board[position] = type;
}

int game_board::point_to_index(int x, int y)
{
    if (x < 0 || x >= board_length || y < 0 || y >= board_length)
        return -1;

    return y*board_length + x;
}

void game_board::display(int starting) const
{
    std::cout << "   ";
    for (int x = 0; x < board_length; ++x)
        std::cout << x+starting << " ";
    std::cout << "\n";

    for (int y = 0; y < board_length; ++y) {
        std::cout << y << "  ";
        for (int x = 0; x+starting < board_length; ++x) {
            char c = '.';
            piece_type p = board[y * board_length + x];
            if (p == p1) c = 'X';
            else if (p == p2) c = 'O';
            std::cout << c << " ";
        }
        std::cout << "\n";
    }
}

int game_board::what_player()
{
    return this->move_count%2==0 ? 1 : 2;
}




