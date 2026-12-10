CXX ?= g++
CXXFLAGS ?= -std=c++17 -O2 -Wall -Wextra

ascii_animation: ascii_animation.cpp
	$(CXX) $(CXXFLAGS) $< -o $@

run: ascii_animation
	./ascii_animation

clean:
	rm -f ascii_animation

.PHONY: run clean
