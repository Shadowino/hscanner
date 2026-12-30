CC = gcc
CXX = g++

CFLAGS = -O3 -Wall -I/ucrt64/include/libhackrf 
CXXFLAGS = -O3 -Wall -std=c++17 -I/ucrt64/include/libhackrf $(shell wx-config --cxxflags) -finput-charset=UTF-8 -fexec-charset=CP1251

LDFLAGS_SWEEP = -lhackrf -lfftw3f -lm -lpthread
LDFLAGS_SCANNER = -lhackrf -lfftw3f -lm -lpthread -lwinmm $(shell wx-config --libs)

BIN_DIR = bin
SRC_DIR = src

all: h_sweep hscanner

$(BIN_DIR):
	mkdir -p $(BIN_DIR)

h_sweep: $(SRC_DIR)/hackrf_sweep.c | $(BIN_DIR)
	$(CC) $(CFLAGS) $< -o $(BIN_DIR)/h_sweep.exe $(LDFLAGS_SWEEP)

hscanner: $(SRC_DIR)/main.cpp $(SRC_DIR)/draw.cpp $(SRC_DIR)/device.cpp $(SRC_DIR)/fftanalyze.cpp $(SRC_DIR)/fmdemod.cpp $(SRC_DIR)/audioout.cpp $(SRC_DIR)/settingswin.cpp | $(BIN_DIR)
	$(CXX) $(CXXFLAGS) $^ -o $(BIN_DIR)/hscanner.exe $(LDFLAGS_SCANNER)

clean:
	rm -rf $(BIN_DIR)/*.exe

.PHONY: all h_sweep hscanner clean
