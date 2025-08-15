CXX := g++
CXXFLAGS := -Wall -Wextra -Wpedantic -Werror -std=gnu++20 -O2
LDFLAGS := -ldl -lpthread
INC := -I../common -I.

SRC := SimulatorMain.cpp Loader.cpp JobSystem.cpp Registration.cpp Registry.cpp MapLoader.cpp
OUT := simulator_206825176_319089256

all: $(OUT)

$(OUT): $(SRC)
	$(CXX) $(CXXFLAGS) $(INC) $(SRC) -o $(OUT) $(LDFLAGS)

clean:
	rm -f $(OUT)
