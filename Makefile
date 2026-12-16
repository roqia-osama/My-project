CXX := g++
CXXFLAGS := -std=c++17 -O2 -Wall -Wextra -Wpedantic -Isrc
LDFLAGS := -pthread -ldl

BUILD_DIR := build

.PHONY: all clean test run

all: $(BUILD_DIR)/ecc_server $(BUILD_DIR)/ecc_tests

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/core.o: src/core.cpp src/core.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c src/core.cpp -o $@

$(BUILD_DIR)/authentication.o: src/authentication.cpp src/authentication.hpp src/sqlite_db.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c src/authentication.cpp -o $@

$(BUILD_DIR)/main.o: src/main.cpp src/core.hpp src/authentication.hpp src/http_server.hpp src/json.hpp src/sqlite_db.hpp | $(BUILD_DIR)
	$(CXX) $(CXXFLAGS) -c src/main.cpp -o $@

$(BUILD_DIR)/ecc_server: $(BUILD_DIR)/core.o $(BUILD_DIR)/authentication.o $(BUILD_DIR)/main.o
	$(CXX) $(CXXFLAGS) $^ -o $@ $(LDFLAGS)
	@for p in /usr/lib/x86_64-linux-gnu/libsqlite3.so.0 /lib/x86_64-linux-gnu/libsqlite3.so.0 /usr/lib/aarch64-linux-gnu/libsqlite3.so.0; do \
		if [ -f "$$p" ]; then cp -fL "$$p" "$(BUILD_DIR)/libsqlite3.so.0"; break; fi; \
	done

$(BUILD_DIR)/ecc_tests: tests/test.cpp $(BUILD_DIR)/core.o $(BUILD_DIR)/authentication.o
	$(CXX) $(CXXFLAGS) tests/test.cpp $(BUILD_DIR)/core.o $(BUILD_DIR)/authentication.o -o $@ $(LDFLAGS)

test: $(BUILD_DIR)/ecc_tests
	./$(BUILD_DIR)/ecc_tests

run: $(BUILD_DIR)/ecc_server
	./$(BUILD_DIR)/ecc_server

clean:
	rm -rf $(BUILD_DIR)
