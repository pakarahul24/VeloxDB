CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -Wpedantic -O2

.PHONY: all clean

all: assignment1_server assignment2_server client buffer_test

assignment1_server: src/assignment1_server.cpp src/protocol.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/assignment1_server.cpp

assignment2_server: src/assignment2_server.cpp src/buffers.hpp src/protocol.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/assignment2_server.cpp

client: src/client.cpp src/protocol.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/client.cpp

buffer_test: src/buffer_test.cpp src/buffers.hpp
	$(CXX) $(CXXFLAGS) -o $@ src/buffer_test.cpp

clean:
	rm -f assignment1_server assignment2_server client buffer_test
