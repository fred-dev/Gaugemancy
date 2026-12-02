# Build on the Pi:   make            -> ./hw787_demo
# Run:               ./hw787_demo    (Ctrl-C to stop; settings in ~/.hw787_demo.conf)
CXX      ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra -pthread
SRC      := src/I2CBus.cpp src/SSD1306.cpp src/Seesaw.cpp src/HW787Input.cpp src/LSM6DS3TRC.cpp demo/main.cpp
HDR      := $(wildcard src/*.h)

hw787_demo: $(SRC) $(HDR)
	$(CXX) $(CXXFLAGS) -Isrc -o $@ $(SRC)

clean:
	rm -f hw787_demo

.PHONY: clean
