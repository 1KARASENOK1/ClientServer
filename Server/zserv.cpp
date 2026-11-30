#include <winsock2.h>
#include <ws2tcpip.h>
#include <iostream>
#include <string>
#include <Windows.h>
#include <thread>
#include <mutex>
#include <list>
#include "DataBase.h"

#pragma comment(lib, "ws2_32.lib")

#define PORT 18080

std::mutex coutMutex;
std::list<SOCKET> clients;

void HandleThread(SOCKET clientSocket) {
    std::string username;
    std::string password;
    std::string userInfo;
    char buffer[4096];
    int bytesReceived = 0;

    bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
    buffer[bytesReceived] = '\0';
    userInfo = buffer;
    int pos = userInfo.find(":");
    username = userInfo.substr(0, pos);
    password = userInfo.substr(pos + 1);

    std::string response;
    int result = checkAuth(username, password, response);
    result = send(clientSocket, response.c_str(), response.size(), 0);

    while (response == "Invalid password.") {
        bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
        buffer[bytesReceived] = '\0';
        password = buffer;
        result = checkAuth(username, password, response);
        result = send(clientSocket, response.c_str(), response.size(), 0);
    }

    if (bytesReceived > 0) {
        std::lock_guard<std::mutex> lock(coutMutex);
        std::cout << "Client: " << username << " connected" << std::endl;
    }

    do {
        bytesReceived = recv(clientSocket, buffer, sizeof(buffer), 0);
        if (bytesReceived > 0) {
            buffer[bytesReceived] = '\0';
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "[" << username << "]: " << buffer << std::endl;
            std::string response = "Server: [";
            response += username;
            response += "] ";
            response += buffer;
            for (auto client : clients) {
                if (client == clientSocket) {
                    continue;
                }
                int sendResult = send(client, response.c_str(), response.size(), 0);
                if (sendResult == SOCKET_ERROR) {
                    std::cout << "Send failed" << WSAGetLastError() << std::endl;
                }
            }
        }
        else if (bytesReceived == 0) {
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "Client disconnected\n";
            clients.remove(clientSocket);
            closesocket(clientSocket);
        }
        else {
            std::lock_guard<std::mutex> lock(coutMutex);
            std::cout << "Client disconnected\n";
            clients.remove(clientSocket);
            closesocket(clientSocket);
        }
    } while (bytesReceived > 0);
}

int main() {
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);

    WSADATA wsaData;
    if (WSAStartup(MAKEWORD(2, 2), &wsaData) != 0) {
        std::cerr << "WSAStartup failed\n";
        return 1;
    }

    SOCKET serverSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (serverSocket == INVALID_SOCKET) {
        std::cerr << "Socket creation failed\n";
        WSACleanup();
        return 1;
    }

    sockaddr_in serverAddr{};
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(PORT);

    if (bind(serverSocket, (sockaddr*)&serverAddr, sizeof(serverAddr)) == SOCKET_ERROR) {
        std::cerr << "Bind failed\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    if (listen(serverSocket, SOMAXCONN) == SOCKET_ERROR) {
        std::cerr << "Listen failed\n";
        closesocket(serverSocket);
        WSACleanup();
        return 1;
    }

    int result = openDB();
    if (result != 0) {
        std::cerr << "Create data base ";
        return 0;
    }

    result = createTable();
    if (result != 0) {
        std::cerr << "Create createTable ";
        return 0;
    }

    std::cout << "Server is listening on port " << PORT << std::endl;

    while (true) {
        SOCKET clientSocket = accept(serverSocket, nullptr, nullptr);
        if (clientSocket == INVALID_SOCKET) {
            std::cerr << "Accept failed\n";
            continue;
        }

        clients.push_back(clientSocket);

        std::thread clientThread(HandleThread, clientSocket);
        clientThread.detach();
    }

    WSACleanup();

    std::cout << "Server closed.\n";
    return 0;
}
