CXX ?= g++
OUT ?= build
CXXFLAGS ?= -O2 -g
FLAGS = -std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Iinclude $(CXXFLAGS)
LIB = $(OUT)/libkeelkv.a
CLI = $(OUT)/keelkv
UNIT = $(OUT)/store_test

.PHONY: all test demo sanitize clean
all: $(CLI)

$(OUT):
	mkdir -p $@

$(OUT)/%.o: src/%.cpp | $(OUT)
	$(CXX) $(FLAGS) -MMD -MP -c $< -o $@

$(LIB): $(OUT)/store.o $(OUT)/log.o
	$(AR) rcs $@ $^

$(CLI): $(OUT)/main.o $(LIB)
	$(CXX) $(FLAGS) $^ $(LDFLAGS) -o $@

$(UNIT): tests/store_test.cpp $(LIB) include/keelkv/store.hpp
	$(CXX) $(FLAGS) $< $(LIB) $(LDFLAGS) -o $@

test: $(CLI) $(UNIT)
	$(UNIT)
	python3 tests/cli.py $(CLI)

demo: $(CLI)
	python3 examples/recovery.py $(CLI)

sanitize:
	UBSAN_OPTIONS=halt_on_error=1 ASAN_OPTIONS="abort_on_error=1:$(ASAN_OPTIONS)" $(MAKE) OUT=build/san CXXFLAGS="-O1 -g -fno-omit-frame-pointer -fno-pie -fsanitize=address,undefined" LDFLAGS="-no-pie" test

clean:
	rm -rf build

-include $(wildcard $(OUT)/*.d)
