CXX := g++
CXXFLAGS := -fPIC -shared -Wall -Wextra -Wpedantic -Werror -std=gnu++20 -O2
INC := -I../common -I../UserCommon

# replace with your real GM sources
SRC := GameManager_*.cpp

OUT := GameManager_206825176_319089256.so

all: $(OUT)

$(OUT): $(SRC)
	$(CXX) $(CXXFLAGS) $(INC) $(SRC) -o $(OUT)

clean:
	rm -f $(OUT)
