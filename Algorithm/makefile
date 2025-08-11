CXX := g++
CXXFLAGS := -fPIC -shared -Wall -Wextra -Wpedantic -Werror -std=gnu++20 -O2
INC := -I../common

# replace with your real files
SRC := Player_*.cpp TankAlgorithm_*.cpp

OUT := Algorithm_206825176_319089256.so

all: $(OUT)

$(OUT): $(SRC)
	$(CXX) $(CXXFLAGS) $(INC) $(SRC) -o $(OUT)

clean:
	rm -f $(OUT)
