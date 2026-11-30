#pragma comment (lib,"ws2_32.lib")

#include <iostream>
#include <WinSock2.h>
#include <ws2tcpip.h>
#include <string>
#include <thread>
#include <mutex>

#define SERVER_HOST "127.0.0.1"
#define PORT 18080

std::mutex printMutex;

void PrintJob(std::string username, int count) {
	for (int i = 0; i < count; i++) {
		std::lock_guard<std::mutex> lock(printMutex);
		std::cout << "[" << username << "] some message" << std::endl;
	}
}

void RecieveLoop(SOCKET connectSocket) {
	char messageBuffer[4096];
	int bytesReceived;

	while (true) {
		bytesReceived = recv(connectSocket, messageBuffer, sizeof(messageBuffer), 0);
		if (bytesReceived > 0) {
			messageBuffer[bytesReceived] = '\0';
			std::cout << "Server: " << messageBuffer << std::endl;
		}
		else {
			std::cout << "Connection closed by server" << std::endl;
			break;
		}
	}
}

int main() {
	SetConsoleOutputCP(CP_UTF8);
	SetConsoleCP(CP_UTF8);
	WSADATA wsaData;
	int result = WSAStartup(MAKEWORD(2, 2), &wsaData);
	if (result != 0) {
		std::cout << "Winsock Failed: " << result << std::endl;
		return 1;
	}

	SOCKET listenSocket = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	if (listenSocket == INVALID_SOCKET) {
		std::cout << "create socket failed: " << WSAGetLastError() << std::endl;
		return 1;
	}

	sockaddr_in clienInfo;
	clienInfo.sin_family = AF_INET;
	clienInfo.sin_port = htons(PORT);
	inet_pton(AF_INET, SERVER_HOST, &clienInfo.sin_addr);

	result = connect(listenSocket, (sockaddr*)&clienInfo, sizeof(clienInfo));

	std::string username;
	do {
		std::cout << "Enter username: ";
		std::getline(std::cin, username);
	} while (username.empty());
	std::string password;
	do {
		std::cout << "Enter password: ";
		std::getline(std::cin, password);
	} while (password.empty());
	std::string userInfo = username + ":" + password;
	int userInfoSend = send(listenSocket, userInfo.c_str(), userInfo.size(), 0);

	char responseBuffer[4096];
	int bytesRecieved = recv(listenSocket, responseBuffer, sizeof(responseBuffer), 0);
	responseBuffer[bytesRecieved] = '\0';
	std::cout << responseBuffer << std::endl;

	while (std::string(responseBuffer) == "Invalid password.") {
		do {
			std::cout << "Wrong password, enter password again: ";
			std::getline(std::cin, password);
		} while (password.empty());
		userInfoSend = send(listenSocket, password.c_str(), password.size(), 0);
		bytesRecieved = recv(listenSocket, responseBuffer, sizeof(responseBuffer), 0);
		responseBuffer[bytesRecieved] = '\0';
		std::cout << responseBuffer << std::endl;
	}

	if (userInfoSend == SOCKET_ERROR) {
		std::cerr << "send failed: " << WSAGetLastError() << std::endl;
	}

	std::thread threads[8];
	for (int i = 0; i < 8; i++) {
		threads[i] = std::thread(PrintJob, username, 625);
	}
	for (int i = 0; i < 8; i++) {
		threads[i].join();
	}

	std::thread recieveLoop(RecieveLoop, listenSocket);
	recieveLoop.detach();

	std::string message;
	std::cout << "Enter message: ";
	while (true) {
		std::getline(std::cin, message);

		if (message == "exit") {
			break;
		}

		int resultSend = send(listenSocket, message.c_str(), message.size(), 0);

		if (resultSend == SOCKET_ERROR) {
			std::cerr << "send failed: " << WSAGetLastError() << std::endl;
		}
	}
	closesocket(listenSocket);
	return 0;
}
