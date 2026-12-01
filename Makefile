CXX ?= g++
CXXFLAGS ?= -O2 -std=c++17 -Wall -Wextra
BUILD := build
SRC := src
BINS := $(BUILD)/test_engine $(BUILD)/ac_check $(BUILD)/greedy $(BUILD)/batch $(BUILD)/census $(BUILD)/membership $(BUILD)/bidir_raw
HDRS := $(wildcard $(SRC)/*.hpp)

all: $(BINS)

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%: $(SRC)/%.cpp $(HDRS) | $(BUILD)
	$(CXX) $(CXXFLAGS) -pthread -o $@ $<

# fast checks (seconds)
test: all
	$(BUILD)/test_engine
	$(BUILD)/census selftest
	cd data && ../$(BUILD)/membership selftest
	python3 tools/sair_official.py
	python3 tools/pool_convert.py --self-test

# regression against published numbers + an end-to-end greedy solve (about a minute)
regress: all
	sh tools/regress.sh

clean:
	rm -rf $(BUILD)

.PHONY: all test regress clean
