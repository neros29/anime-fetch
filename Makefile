# Compiler
CXX = g++

# Flags
CXXFLAGS = -std=c++20 -MMD -MP -O3 -g

# Source files
SOURCES = \
	src/main.cpp

# Object / dependency files
OBJECTS = $(SOURCES:.cpp=.o)
DEPS    = $(OBJECTS:.o=.d)

# Executable
EXECUTABLE = build/test

# Default target
all: $(EXECUTABLE)

# Link
$(EXECUTABLE): $(OBJECTS)
	$(CXX) $(OBJECTS) -o $(EXECUTABLE)

# Compile
%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $< -o $@

# Pull in header dependencies
-include $(DEPS)

# Clean
clean:
	rm -f $(OBJECTS) $(DEPS)
	rm -rf build/*
