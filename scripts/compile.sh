#!/bin/bash

g++ -std=c++20 -pthread server.cpp -o server

g++ -std=c++20 -pthread producer.cpp -o producer

g++ -std=c++20 -pthread consumer.cpp -o consumer