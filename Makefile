CXX := g++
CXXFLAGS := -std=c++17 -Wall -Wextra -O2 $(shell pkg-config --cflags sdl2 SDL2_mixer yaml-cpp)
LDLIBS := $(shell pkg-config --libs sdl2 SDL2_mixer yaml-cpp) -lbox2d
SOURCES := main.cpp Engine.cpp Input.cpp Components.cpp ComponentFactory.cpp View.cpp AssetManager.cpp AudioManager.cpp SaveManager.cpp BossComponent.cpp
TARGET := EscapeThroughTime.exe

all: $(TARGET)
$(TARGET): $(SOURCES)
	$(CXX) $(CXXFLAGS) $(SOURCES) -o $(TARGET) $(LDLIBS) -mconsole
run: $(TARGET)
	./$(TARGET)
clean:
	rm -f $(TARGET)
.PHONY: all run clean
