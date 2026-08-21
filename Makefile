# Makefile for Forex Trading Bot
# Compile with: make
# Clean with: make clean

CXX = g++
CXXFLAGS = -std=c++17 -O2 -Wall
LDFLAGS = -lgdi32
TARGET = forex_bot.exe
SRC = forex_bot.cpp

all: $(TARGET)

$(TARGET): $(SRC)
	$(CXX) $(CXXFLAGS) $(SRC) -o $(TARGET) $(LDFLAGS)

clean:
	del /Q $(TARGET) 2>nul || rm -f $(TARGET)

.PHONY: all clean