//
// producer.cpp
// Accepts tasks from task.txt and sends them to server
// Author: Gwendolyn Goetz
// Last modified: 11/11/2025
//

#include <arpa/inet.h>
#include <thread>
#include <iostream>
#include <fstream>
#include <vector>
#include <cstring>
#include <iomanip>

int sock;

// define message object with attributes timestamp, text, priority, and duration
struct Message {
    double timestamp;
    char text[256];
    int priority;
    double duration;

    bool operator<(const Message& other) const { // defines priority as the < operator
        return priority < other.priority;
    }
};

/**
 * create_socket
 * creates socket to connect to server
 * @param host ip address
 * @param port integer port number
 * pre: no socket open
 * post: socket open and connected to server
 */
void create_socket(const char* host, int port) {
    // create socket
    sock = socket(AF_INET, SOCK_STREAM, 0);

    struct sockaddr_in server_addr{};
    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(port);
    server_addr.sin_addr.s_addr = inet_addr(host);

    // Connect to the server's producer port
    if (connect(sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        close(sock);
        exit(1);
    }
}

/**
 * read_file
 * @param file_name name of input file
 * @return vector of all the Message objects from the file
 * pre: socket created and connected
 * post: messges are loaded into vector to be sent to server
 */
std::vector<Message> read_file(const char* file_name) {
    std::vector<Message> messages;
    std::ifstream ifile(file_name);

    double timestamp;
    int priority;
    std::string text;
    double duration;
    while (ifile >> timestamp >> priority >> text >> duration) {
        // get all input from file and create message objects to push to vector
        Message m {};
        m.timestamp = timestamp;
        strncpy(m.text, text.c_str(), sizeof(m.text) - 1);
        m.priority = priority;
        m.duration = duration;
        messages.push_back(m);
    }
    return messages;
}

/**
 * send_messages
 * @param messages vector with all message objects
 * pre: socket connected, no messages sent
 * post: all messages have been sent to server, all tasks created. Ready to shut down producer
 */
void send_messages(std::vector<Message> messages) {
    int num_tasks = messages.size();
    int tasks_created = 0;
    double beginning_time = messages[0].timestamp;
    double end_time = messages[messages.size() - 1].timestamp;

    std::cout << "\n=== Starting task execution ===\n";
    std::cout << "Total tasks: " << messages.size() << "\n";
    std::cout << "Time span: " << beginning_time << "s to " << end_time << "s\n\n";

    // start time = 0 and continue to send messages while vector isn't empty
    auto start = std::chrono::steady_clock::now();
    while (messages.size() > 0) {
        Message current = messages.front();
        while (std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count() < current.timestamp) {
            // time hasn't been reached to send next message
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        std::cout << std::fixed << std::setprecision(1);
        std::cout << current.priority << " " << current.text << " " << current.duration << "\n";
        messages.erase(messages.begin());
        send(sock, &current, sizeof(current), 0);
        tasks_created++;
    }
    std::cout << "\n=== Task creation complete ===\n";
    std::cout << "Tasks created: " << tasks_created << "/" << num_tasks << "\n";
}

/**
 * end
 * closes socket to shut down producer
 */
void end() {
    std::cout << "\nConnection closed\n";
    close(sock);
}

int main(int argc, char *argv[]) {
    if (argc != 4) { // should be 4 params
        return 1;
    }

    const char* host = argv[1];
    int port = std::stoi(argv[2]);
    char* task_file_name = argv[3];

    if (std::string(host) == "localhost") { // convert from localhost to ip address
        host = "127.0.0.1";
    }

    create_socket(host, port);

    // 127.0.0.1 and localhost are the same thing
    if (strcmp(host, "127.0.0.1") == 0 || strcmp(host, "localhost") == 0) {
    	std::cout << "Connected to server at localhost:" << port << "\n\n";
	} else {
    	std::cout << "Connected to server at " << host << ":" << port << "\n\n";
	}

    std::vector<Message>  messages = read_file(task_file_name);

    std::cout << "\n";
    std::cout << "Loaded " << messages.size() << " tasks from " << task_file_name << "\n";
    send_messages(messages);

    end();
}
