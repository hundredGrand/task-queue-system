//
// server.c
// stores and sends data
// Author: Gwendolyn Goetz
// Last modified: 11/11/2025
//

#include <queue>
#include <arpa/inet.h>
#include <thread>
#include <iostream>
#include <cstring>

struct Message { // define message object
    double timestamp;
    char text[256];
    int priority;
    double duration;

    bool operator<(const Message& other) const {
        return priority < other.priority;
    }
};

std::atomic<bool> is_running(false);      // guard since I will be using two threads at once accessing same queue
std::priority_queue<Message> message_queue;
std::mutex queue_mutex;
int prod_socket;
int cons_socket;
std::atomic<int> active_consumers(0);
std::atomic<int> total_consumers(0);
int prod_port;
int cons_port;
char* ip;

/**
 * setup_sockets
 * pre: server.cpp is running nothing set up yet
 * post: consumer and producer sockets are open and listening
 */
void setup_sockets() {
    // Create producer and consumer sockets
    prod_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (prod_socket == -1) { // socket production failed
        perror("socket");
        exit(1);
    }
    struct sockaddr_in prod_address;
    prod_address.sin_family = AF_INET;
    prod_address.sin_port = htons(prod_port);
    prod_address.sin_addr.s_addr = inet_addr(ip);

    // bind producer socket
    if (bind(prod_socket, (struct sockaddr*)&prod_address, sizeof(prod_address)) == -1) { //bind socket
    close(prod_socket);
    exit(1);
    }

    // start listening
    listen(prod_socket, 5);
    std::cout << "[SERVER] Producer socket listening on localhost:"<< prod_port << std::endl;

    // create consumer socket
    cons_socket = socket(AF_INET, SOCK_STREAM, 0);
    if (cons_socket == -1) {
        perror("socket");
        exit(1);
    }
    struct sockaddr_in cons_address;
    cons_address.sin_family = AF_INET;
    cons_address.sin_port = htons(cons_port);
    cons_address.sin_addr.s_addr = inet_addr(ip);

    // bind consumer socket
    if (bind(cons_socket, (struct sockaddr*)&cons_address, sizeof(cons_address)) == -1) { //bind socket
    close(cons_socket);
    exit(1);
    }

    // start listening
    listen(cons_socket, 5);
        std::cout << "[SERVER] Consumer socket listening on localhost:"<< cons_port << std::endl;
}

/**
 * producer_worker
 * thread for producer side: accepts tasks and stores them to queue
 * pre: producer socket is open, queue is empty
 * Post: all messages loaded to message_queue, producer socket ready to be closed
 */
void producer_worker() {
	while (is_running) {
    	sockaddr_in prod_addr;
		socklen_t prod_len = sizeof(prod_addr);
		int prod_client_socket = accept(prod_socket, (struct sockaddr *)&prod_addr, &prod_len); // accept connection

        char prod_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &prod_addr.sin_addr, prod_ip, sizeof(prod_ip));
        prod_port = ntohs(prod_addr.sin_port);
        std::cout << "[Producer] Producer connected from ('" << prod_ip << "', " << prod_port << ")" << std::endl;

        // get message from socket and add to queue
        Message message;
    	int bytes_received;
    	while ((bytes_received = recv(prod_client_socket, &message, sizeof(message), 0)) > 0) {
    		queue_mutex.lock();
			message_queue.push(message);
			queue_mutex.unlock();
            std::cout << "[CREATE] " << message.priority << " " << message.text << " " << message.duration<< "\n";
        }
        close(prod_client_socket);
        std::cout << "[PRODUCER] Producer disconnected\n";
        is_running = false;
	}
}

/**
 * send_to_consumer
 * listens for request from consumer and either sends back notask or highest priority message in queue
 * @param cons_client_socket socket of connected consumer
 * @param consumer_id unique id assigned to each connected consumer
 * pre: consumer socket connected
 * post: tasks are sent to consumer
 */
void send_to_consumer(int cons_client_socket, int consumer_id) {
    char buffer[16];
    while (recv(cons_client_socket, buffer, sizeof(buffer), 0) > 0) {
        if (strcmp(buffer, "REQUEST") != 0) continue;

        queue_mutex.lock();
        if (!message_queue.empty()) {
            Message message = message_queue.top();
            message_queue.pop();
            queue_mutex.unlock();
            send(cons_client_socket, &message, sizeof(message), 0);
            std::cout << "[ASSIGN] " << message.text << " - consumer" << consumer_id << "\n";
        } else {
            queue_mutex.unlock();
            Message empty{};
            empty.priority = -1;
            send(cons_client_socket, &empty, sizeof(empty), 0);
        }
    }

    close(cons_client_socket);
    --active_consumers;
    std::cout << "[CONSUMER] Consumer " << consumer_id << " disconnected (" << active_consumers << " workers online)\n";
    if (active_consumers == 00 ){
        std::cout << "^C[SERVER] Shutting down...\n";
        shutdown(cons_socket, SHUT_RDWR);
        shutdown(prod_socket, SHUT_RDWR);
        close(prod_socket);
        close(cons_socket);
    }
}

/**
 * consumer_worker
 * pre: server sockets are open and listening ready to send data
 * post: no active consumers and all messages sent
 */
void consumer_worker() {
    // keep going until all messages are sent
    while (is_running || !message_queue.empty()) {
        sockaddr_in cons_client_addr;
        socklen_t cons_client_len = sizeof(cons_client_addr);
        int cons_client_socket = accept(cons_socket, (struct sockaddr*)&cons_client_addr, &cons_client_len);
        if (cons_client_socket == -1) {
            // If we're shutting down, break; otherwise keep trying
            if (!is_running) break;
            continue;
        }

        // new consumer connecting
        char cons_ip[INET_ADDRSTRLEN];
        inet_ntop(AF_INET, &cons_client_addr.sin_addr, cons_ip, sizeof(cons_ip));
        cons_port = ntohs(cons_client_addr.sin_port);

        ++active_consumers;
        ++total_consumers;
        int consumer_id = total_consumers.load();

        std::cout << "[CONSUMER] Consumer " << consumer_id << " connected from ('" << cons_ip << "', " << cons_port << ")\n";
        std::cout << "[CONSUMER] " << active_consumers << " workers online\n";

        // start new consumer thread
        std::thread(send_to_consumer, cons_client_socket, consumer_id).detach();
    }
}

int main(int argc, char *argv[]) {
    if (argc != 4) { // should be 4 params
        return 1;
    }

    ip = argv[1]; // ip
    prod_port = std::stoi(argv[2]); // producer port number
    cons_port = std::stoi(argv[3]); // consumer port number

    setup_sockets();

    std::cout << "[SERVER] Server is running..." << std::endl;


    std::thread consumer_thread(consumer_worker);// start consumer worker thread
    is_running = true;

    std::thread producer_thread(producer_worker); // start producer worker thread


    producer_thread.join(); // join them bc they work together on the same queue
    while (active_consumers > 0 || !message_queue.empty()) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    is_running = false;
    shutdown(cons_socket, SHUT_RDWR);

    consumer_thread.join();

    //end(); // shut down program
}

