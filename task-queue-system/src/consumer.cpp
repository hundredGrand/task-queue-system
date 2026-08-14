//
// consumer.cpp
// requests and execuctes tasks from server
// Author: Gwendolyn Goetz
// Last Edited: 11/11/2025
//

#include <arpa/inet.h>
#include <thread>
#include <iostream>
#include <cstring>
#include <csignal>

struct Message { // define message object
    double timestamp;
    char text[256];
    int priority;
    double duration;
};

std::atomic<bool> running(true);

void handle_sigint(int) { // handle the ^C signal to end program
    running = false;
}

int sock;

/**
 * create_socket
 * creates and connects socket to server
 * @param host host ip
 * @param port unique port number
 * pre: consumer is running but no socket setup
 * post: socket is connected to server and ready to start requesting messages
 */
void create_socket(const char* host, int port) {
    //create socket
    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock == -1) { // socket production failed
        perror("socket");
        exit(1);
    }
    struct sockaddr_in address;
    address.sin_family = AF_INET;
    address.sin_port = htons(port);
    address.sin_addr.s_addr = inet_addr(host);

    // connect socket
    if (connect(sock, (struct sockaddr*)&address, sizeof(address)) == -1) {
        perror("connect");
        close(sock);
        exit(1);
    }
}

/**
 * request_tasks
 * request tasks from server and handle them when received
 * @param sock socket to server side
 * @param worker_name name of unique consumer thread
 * pre: socket open and ready to request and handle tasks
 * post: all tasks handled and ready to exit
 */
void request_tasks(int sock, const std::string& worker_name) {
    std::cout << worker_name << " started" << std::endl;
    while (running) {
        std::cout << "[REQUEST]" << std::endl;

        const char* request = "REQUEST";
        send(sock, request, strlen(request) + 1, 0);

        Message message{};
        int bytes_received = recv(sock, &message, sizeof(message), 0);
        if (message.priority == -1) {
            std::cout << "NOTASK\n";
        } else {
            std::cout << "[COMPLETE] " << message.text << std::endl;
            std::this_thread::sleep_for(std::chrono::seconds((int)message.duration));
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }
}

/**
 * end
 * @param worker_name name of unique consumer thread
 * pre: all messages handled, ready to exit
 * post: socket closed
 */
void end(std::string worker_name) {
    std::cout <<"\n" <<  worker_name << " interrupted by user" << std::endl;
    std::cout << worker_name << " connection closed\n";
    close(sock);
}

int main(int argc, char *argv[]) {
    const char* host = argv[1];
    int port = std::stoi(argv[2]);
    int consumer_number = std::stoi(argv[3]);
    create_socket(host, port);

    signal(SIGINT, handle_sigint);

    std::string worker_name = "Consumer" + std::to_string(consumer_number);

    std::cout << worker_name << " connected to server at: " << host << ":" << port << std::endl;
    request_tasks(sock, worker_name);

    end(worker_name);
}
