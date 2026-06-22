# newinc/test/Makefile — native host build of the firmware logic unit tests.
# Compiles ism_if-based modules + fakes with g++; no ARM toolchain involved.
CXX      ?= g++
CXXFLAGS  = -std=c++11 -Wall -Wextra -g -I ../src -I .

SRC = test_main.cpp fake_ism.cpp \
      ../src/params.cpp ../src/proto.cpp \
      ../src/telemetry.cpp ../src/events.cpp \
      test_params.cpp test_params_full.cpp test_proto.cpp test_ringbuf.cpp \
      test_telemetry.cpp test_events.cpp

run: tests
	./tests

tests: $(SRC) $(wildcard *.h ../src/*.h)
	$(CXX) $(CXXFLAGS) $(SRC) -o tests

clean:
	rm -f tests
.PHONY: run clean
