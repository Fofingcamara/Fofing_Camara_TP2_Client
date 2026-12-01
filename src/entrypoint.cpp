
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#include <winsock2.h>
#include <ws2tcpip.h>

#include "entrypoint.h"
#include "raylib.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

constexpr int WINDOW_WIDTH = 600;
constexpr int WINDOW_HEIGHT = 600;
constexpr int BOARD_SIZE = 3;
constexpr int CELL_SIZE = 160;
constexpr int BOARD_X = (WINDOW_WIDTH - BOARD_SIZE * CELL_SIZE) / 2;
constexpr int BOARD_Y = (WINDOW_HEIGHT - BOARD_SIZE * CELL_SIZE) / 2;
std::string player = "";

SOCKET creer_socket_client(const char* host, const char* port)
{
    
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0)
    {
        fprintf(stderr, "WSAStartup failed\n");
        return INVALID_SOCKET;
    }

    struct addrinfo hints;
    struct addrinfo* result;
    struct addrinfo* rp;
    SOCKET sfd = INVALID_SOCKET;

    // 1. Decrire ce qu'on veut
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;      
    hints.ai_socktype = SOCK_STREAM;  
    hints.ai_flags = 0;               
    hints.ai_protocol = 0;

    int s = getaddrinfo(host, port, &hints, &result);
    if (s != 0)
    {
        fprintf(stderr, "getaddrinfo failed: %d\n", s);
        WSACleanup();
        return INVALID_SOCKET;
    }
    for (rp = result; rp != NULL; rp = rp->ai_next)
    {
        sfd = socket(rp->ai_family, rp->ai_socktype, rp->ai_protocol);
        if (sfd == INVALID_SOCKET)
            continue;

        if (connect(sfd, rp->ai_addr, (int)rp->ai_addrlen) != SOCKET_ERROR)
        {
             printf("Connexion au serveur reussie !\n");
            break;
        }

        printf("Erreur connect : %d\n", WSAGetLastError());
               
                        

        closesocket(sfd);
        sfd = INVALID_SOCKET;
    }

    freeaddrinfo(result);

    if (rp == NULL)
    {
        fprintf(stderr, "Could not connect\n");
        WSACleanup();
        return INVALID_SOCKET;
    }

    return sfd;
}

std::string Trim(const std::string& text)
{
    auto first = std::find_if_not(text.begin(), text.end(),
        [](unsigned char c) { return std::isspace(c); });
    auto last = std::find_if_not(text.rbegin(), text.rend(),
        [](unsigned char c) { return std::isspace(c); }).base();

    if (first >= last) return {};
    return std::string(first, last);
}

std::vector<std::vector<char>> ParseBoard(const std::string& text)
{
    std::vector<std::vector<char>> board;
    std::istringstream lines(text);
    std::string line;

    while (std::getline(lines, line) && board.size() < BOARD_SIZE)
    {
        std::vector<char> row;
        std::stringstream cells(line);
        std::string cell;

        while (std::getline(cells, cell, ';') && row.size() < BOARD_SIZE)
        {
            cell = Trim(cell);
            row.push_back(cell.empty() ? ' ' : cell[0]);
        }

        while (row.size() < BOARD_SIZE)
            row.push_back(' ');

        board.push_back(row);
    }

    while (board.size() < BOARD_SIZE)
        board.push_back(std::vector<char>(BOARD_SIZE, ' '));

    return board;
}

void DrawX(int centerX, int centerY)
{
    constexpr int halfMark = 45;

    DrawLineEx(
        { float(centerX - halfMark), float(centerY - halfMark) },
        { float(centerX + halfMark), float(centerY + halfMark) },
        8, RED);

    DrawLineEx(
        { float(centerX + halfMark), float(centerY - halfMark) },
        { float(centerX - halfMark), float(centerY + halfMark) },
        8, RED);
}

void DrawO(int centerX, int centerY)
{
    constexpr float radius = 45;

    DrawCircleLines(centerX, centerY, radius, BLUE);
    DrawCircleLines(centerX, centerY, radius - 1, BLUE);
}

void DrawBoard(int bx, int by)
{
    for (int i = 1; i < BOARD_SIZE; ++i)
    {
        int x = bx + i * CELL_SIZE;
        int y = by + i * CELL_SIZE;

        DrawLine(x, by, x, by + BOARD_SIZE * CELL_SIZE, DARKGRAY);
        DrawLine(bx, y, bx + BOARD_SIZE * CELL_SIZE, y, DARKGRAY);
    }
}

bool EnvoyerMessage(SOCKET client, const std::string& texte)
{
    std::string message = texte + "|";
    return send(client, message.c_str(), (int)message.size(), 0) != SOCKET_ERROR;
}

int raylib_start(SOCKET client)
{
    auto board = ParseBoard("");

    std::string reception;
    std::string status = "Connected to server";
    std::string currentTurn = "";
    std::string endText = "";

    bool gameOver = false; 
    bool rematchPending = false;   
    bool connectionClosed = false; 
    bool grilleRecue = false;      

    std::string errorText = "";    
    double errorUntil = 0.0;

    u_long mode = 1;

    if (ioctlsocket(client, FIONBIO, &mode) == SOCKET_ERROR)
    {
        return 1;
    }

    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Tic-Tac-Toe");
    SetTargetFPS(60);

    while (!WindowShouldClose())
    {
        std::string playertext;

        while (!connectionClosed)
        {
            char buffer[256];
            int resultat = recv(client, buffer, sizeof(buffer), 0);

            if (resultat > 0)
            {
                reception.append(buffer, resultat);
                printf("Donnees recues : [%s]\n", reception.c_str());
                continue;
            }

            if (resultat == 0)
            {
                connectionClosed = true;
            }
            else if (WSAGetLastError() != WSAEWOULDBLOCK)
            {
                connectionClosed = true;
            }
            break;
        }
        size_t fin;

        while ((fin = reception.find('|')) != std::string::npos)
        {
            std::string message = reception.substr(0, fin);
            reception.erase(0, fin + 1);

            if (message == "PLAYER;X")
            {
                player = "X";
            }
            else if (message == "PLAYER;O")
            {
                player = "O";
            }
            else if (message == "WAIT")
            {
                status = "Waiting for another player";
            }
            else if (message.compare(0, 6, "BOARD;") == 0)
            {
                board = ParseBoard(message.substr(6));
                grilleRecue = true;

                status = "Game in progress";
                gameOver = false;
                rematchPending = false;
            }
            else if (message.compare(0, 5, "TURN;") == 0)
            {
                currentTurn = message.substr(5);

                if (currentTurn == player)
                    status = "Your turn";
                else
                    status = "Opponent's turn";
            }
            else if (message.compare(0, 6, "ERROR;") == 0)
            {
                errorText = message.substr(6);
                errorUntil = GetTime() + 2.0;
            }
            else if (message == "END;WIN")
            {
                endText = "You win!";
                status = endText;
                gameOver = true;
            }
            else if (message == "END;LOSE")
            {
                endText = "You lose";
                status = endText;
                gameOver = true;
            }
            else if (message == "END;DRAW")
            {
                endText = "Draw";
                status = endText;
                gameOver = true;
            }
            else if (message == "REMATCH?")
            {
                rematchPending = true;
                status = endText + " - Play again? (Y / N)";
            }
            else if (message == "OPPONENT_LEFT")
            {
                status = "Opponent left the game";
                gameOver = true;
                rematchPending = false;
            }
        }

        if (connectionClosed)
        {
            rematchPending = false;
            if (!gameOver)
                status = "Disconnected from server";
        }

        
        if (rematchPending)
        {
            if (IsKeyPressed(KEY_Y))
            {
                EnvoyerMessage(client, "YES");
                rematchPending = false;
                status = "Waiting for the opponent's answer...";
            }
            else if (IsKeyPressed(KEY_N))
            {
                EnvoyerMessage(client, "NO");
                rematchPending = false;
                status = "You declined the rematch";
            }
        }

        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && grilleRecue && !gameOver && !connectionClosed && currentTurn == player)
        {
            int mouseX = GetMouseX();
            int mouseY = GetMouseY();

            if (mouseX >= BOARD_X &&
                mouseX < BOARD_X + BOARD_SIZE * CELL_SIZE &&
                mouseY >= BOARD_Y &&
                mouseY < BOARD_Y + BOARD_SIZE * CELL_SIZE)
            {
                int col = (mouseX - BOARD_X) / CELL_SIZE;
                int row = (mouseY - BOARD_Y) / CELL_SIZE;

                if (!EnvoyerMessage(client, std::to_string(row) + ";" + std::to_string(col)))
                {
                    errorText = "Error sending move";
                    errorUntil = GetTime() + 2.0;
                }
            }
        }

        if (player.empty())
        {
            playertext = "Waiting for player assignment...";
        }
        else
        {
            playertext = "Playing as: " + player;
        }

        BeginDrawing();

        ClearBackground(RAYWHITE);

        DrawText(playertext.c_str(), 20, 10, 30, RED);
        DrawText(status.c_str(), 20, 50, 20, DARKGRAY);

        if (GetTime() < errorUntil)
            DrawText(errorText.c_str(), 20, 80, 20, MAROON);

        if (grilleRecue && (!connectionClosed || gameOver))
        {
            DrawBoard(BOARD_X, BOARD_Y);

            for (int row = 0; row < BOARD_SIZE; ++row)
            {
                for (int col = 0; col < BOARD_SIZE; ++col)
                {
                    int centerX = BOARD_X + col * CELL_SIZE + CELL_SIZE / 2;
                    int centerY = BOARD_Y + row * CELL_SIZE + CELL_SIZE / 2;

                    if (board[row][col] == 'x' || board[row][col] == 'X')
                        DrawX(centerX, centerY);
                    else if (board[row][col] == 'o' || board[row][col] == 'O')
                        DrawO(centerX, centerY);
                }
            }
        }

        EndDrawing();
    }

    CloseWindow();
    return 0;
}

int lancer_client(const char* host, const char* port)
{
    SOCKET client = creer_socket_client(host, port);
    if (client == INVALID_SOCKET)
        return 1;

    int r = raylib_start(client);

    closesocket(client);
    WSACleanup();
    return r;
}