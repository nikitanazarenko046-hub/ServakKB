#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <thread>
#include <mutex>
#include <Windows.h>
#include <list>
#include <algorithm>
#include <format>
#include<sqlite3.h>
#include "DbS.h"
#pragma comment(lib, "ws2_32.lib")

std::mutex coutMutex;
std::list<SOCKET> clients;
void HandleClient(SOCKET clientSocket) {
    char recvBuffer[512];
    int bytesReceived;

    bytesReceived = recv(clientSocket, recvBuffer, sizeof(recvBuffer) , 0);
    std::string userInfo;
    std::string username = "Неизвестный";
    std::string password;
    if (bytesReceived > 0) {
        recvBuffer[bytesReceived] = '\0';
        userInfo = recvBuffer;

        int pos = userInfo.find(":");
        username = userInfo.substr(0, pos);
        password = userInfo.substr(pos + 1);


        std::string respons;
        int result = checkAuth(username, password, respons);

        send(clientSocket, respons.c_str(), respons.size(), 0);

        // checkAuth вернул -1 - пароль неверный. Клиент вводит пароль заново,
        // а мы проверяем его снова, пока не придёт правильный
        while (result == -1) {
            bytesReceived = recv(clientSocket, recvBuffer, sizeof(recvBuffer) - 1, 0);
            if (bytesReceived <= 0) {
                // клиент отключился, не введя правильный пароль
                clients.remove(clientSocket);
                closesocket(clientSocket);
                return;
            }
            recvBuffer[bytesReceived] = '\0';
            password = recvBuffer;
            result = checkAuth(username, password, respons);
            send(clientSocket, respons.c_str(), respons.size(), 0);
        }

        std::lock_guard<std::mutex> lock(coutMutex);
        std::cout << std::format("Пользователь \"{}\" подключился.", username) << std::endl;
    }

    do {
        bytesReceived = recv(clientSocket, recvBuffer, sizeof(recvBuffer) , 0);
        if (bytesReceived > 0) {
            recvBuffer[bytesReceived] = '\0';

            std::string message = recvBuffer;
            {
                std::lock_guard<std::mutex> lock(coutMutex);
                std::cout << std::format("[{}]: {}", username, message) << std::endl;
            }

            std::string response = "[" + username + "]: " + recvBuffer;
        }
        else if (bytesReceived == 0) {
            {
                std::lock_guard<std::mutex> lock(coutMutex);
                std::cout << std::format("Пользователь \"{}\" отключился.", username) << std::endl;
            }
            clients.remove(clientSocket);
        }
        else {
            {
                std::lock_guard<std::mutex> lock(coutMutex);
                std::cerr << "recv failed: " << WSAGetLastError() << std::endl;
            }
            clients.remove(clientSocket);
        }
    } while (bytesReceived > 0);

    // Каждый поток закрывает только свой собственный сокет клиента.
    closesocket(clientSocket);
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
    if (result != 0) {
        std::cerr << "WSAStartup failed: " << result << std::endl;
        return 1;
    }

    SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (listenSocket == INVALID_SOCKET) {
        std::cerr << "socket failed: " << WSAGetLastError() << std::endl;
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr;
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(27020);

    result = bind(listenSocket, (sockaddr*)&serverAddr, sizeof(serverAddr));
    if (result == SOCKET_ERROR) {
        std::cerr << "bind failed: " << WSAGetLastError() << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    result = listen(listenSocket, SOMAXCONN);
    if (result == SOCKET_ERROR) {
        std::cerr << "listen failed: " << WSAGetLastError() << std::endl;
        closesocket(listenSocket);
        WSACleanup();
        return 1;
    }

    result = openDB();
    if (result != 0)
    {
    std::cerr << "failed Create data base with code:" << result;
    }
   createTable();
    if (result != 0)
    {
    std::cerr << "failed Create data base with code:" << result;
    }
    std::cout << "Сервер запущен, ожидание подключений на порту 27015..." << std::endl;

    // Главный цикл сервера: бесконечно принимает новые подключения.
    // Каждый accept() по-прежнему блокирующий (синхронный) - поток
    // main останавливается, пока не подключится очередной клиент.
    while (true) {
        SOCKET clientSocket = accept(listenSocket, NULL, NULL);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "accept failed: " << WSAGetLastError() << std::endl;
            continue;
        }
        {
            clients.push_back(clientSocket);
        }
        std::thread clientThread(HandleClient, clientSocket);

        clientThread.detach();
    }

    closesocket(listenSocket);
    WSACleanup();

    return 0;
}