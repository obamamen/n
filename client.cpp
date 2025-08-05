#include "common/ttt.hpp"

#define VISUAL_STARTING 1

bool game_is_over(game_board& board)
{
    return board.has_won(p1) || board.has_won(p2);
}

int player_ = -1;

void display_board(const game_board &b)
{
    clear_screen();
    std::cout << "[you are player " << player_ << "]\n";
    std::cout << "["<<game_board::board_length<<"x"<<game_board::board_length<<"][need "<<game_board::winning_length<<" in a row to to win]\n";
    std::cout << '\n';
    b.display();
}

int ask_for_input_when_legal(game_board b)
{
    if (b.what_player() != player_) return -1;
    if (game_is_over(b)) return -1;

    int x = -1, y = -1;
    while (true)
    {
        std::cout << "Enter your move (x y): ";
        std::cin >> x >> y;
        x -= VISUAL_STARTING;
        y -= VISUAL_STARTING;
        if (game_board::point_to_index(x,y) >= 0 && (b.make_shadow_move(game_board::point_to_index(x,y)) == true))
        {
            break;
        }
        std::cout << "Invalid input. Try again!\n";
    }

    return game_board::point_to_index(x, y);
}

void do_move_client_sent(game_board *b, ln::client *c, const int move_)
{
    if (move_ < 0) return;

    b->make_move(move_);
    auto bytes = std::bit_cast<std::array<uint8_t, sizeof(int)>>(move_);
    const std::vector<uint8_t> payload(bytes.begin(), bytes.end());
    c->send_payload(move, payload);
}


int main()
{
    std::mutex is_in_game_mutex;
    bool is_in_game = false;
    game_board board;


    ln::init_libnet();

    ln::client client([&](uint8_t type, const std::vector<uint8_t>& payload)
    {
        if (type == move)
        {
            int value = 0;
            for (size_t i = 0; i < payload.size() && i < sizeof(int); ++i)
            {
                value |= static_cast<int>(payload[i]) << (8 * i);
            }
            std::cout << "Client received move value: " << value << "\n";
            board.make_move(value);

            display_board(board);
            int move = ask_for_input_when_legal(board);
            do_move_client_sent(&board,&client,move);
            display_board(board);
        }
        {
            std::lock_guard<std::mutex> lock(is_in_game_mutex);
            if (type == client_has_joined)
            {
                is_in_game = true;
                player_ =  payload[0];

                display_board(board);
                int move = ask_for_input_when_legal(board);
                do_move_client_sent(&board,&client,move);
                display_board(board);
            }
            if (type == exit_game)
            {
                is_in_game = false;
                board = *(new game_board());
                clear_screen();
                std::cout << "Lost connection\n";
            }
        }
    });
    client.connect_to("127.0.0.1",9000);

    while (true)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        {
            std::lock_guard<std::mutex> lock(is_in_game_mutex);
            if (!is_in_game)
            {
                client.send_payload(client_wants_to_join,std::vector<uint8_t>(1));
            }
        }
    }

    client.disconnect();
    ln::shutdown_libnet();
}
