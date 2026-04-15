CXX      = g++
CXXFLAGS = -std=c++17 -Wall -Wextra -O2 -DDEBUG

all: server client

server: server.cpp protocol.h
	$(CXX) $(CXXFLAGS) -o server server.cpp

client: client.cpp protocol.h
	$(CXX) $(CXXFLAGS) -o client client.cpp

test_protocol: test_protocol.cpp protocol.h
	$(CXX) $(CXXFLAGS) -I. -o protocol_test test_protocol.cpp

run_tests: test_protocol
	./protocol_test

clean:
	rm -f server client protocol_test

.PHONY: all clean test_protocol run_tests

