CC ?= gcc
CFLAGS = -Wall -Wextra -g -Iheaders -O3 -march=native
CFLAGS_VALGRIND = -Wall -Wextra -g -Iheaders -O3
# Note: add -march=native back to CFLAGS_VALGRIND if on native Linux (not WSL).

LDFLAGS = -lm

SRC_DIR = implementations

GRAPH_DIR = $(SRC_DIR)/graph
HEUR_DIR = $(SRC_DIR)/heuristics
META_DIR = $(SRC_DIR)/metaheuristics
MST_DIR = $(SRC_DIR)/mst
LOWER_BOUNDS_DIR = $(SRC_DIR)/lowerBounds
EXACT_DIR = $(SRC_DIR)/exact

BUILD_DIR = builds

LIB_SRCS = $(GRAPH_DIR)/Graph.c \
         $(GRAPH_DIR)/SortedList.c \
         $(GRAPH_DIR)/NamedGraph.c \
         $(GRAPH_DIR)/HashMap.c \
         $(GRAPH_DIR)/PriorityQueue.c \
         $(GRAPH_DIR)/NeighbourList.c \
         $(GRAPH_DIR)/DistanceMatrix.c \
         $(GRAPH_DIR)/Trace.c \
         $(GRAPH_DIR)/TSPLIB.c \
         $(MST_DIR)/Prim_MST.c \
         $(LOWER_BOUNDS_DIR)/LowerBound_MST.c \
         $(LOWER_BOUNDS_DIR)/LowerBound_HeldKarp.c \
         $(EXACT_DIR)/ExhaustiveSearch.c \
         $(EXACT_DIR)/ExhaustiveSearchPruning.c \
         $(EXACT_DIR)/BranchAndBound.c \
         $(EXACT_DIR)/BranchAndBoundOneTree.c \
         $(EXACT_DIR)/LinearProgram.c \
         $(EXACT_DIR)/BranchAndCut.c \
         $(EXACT_DIR)/HeldKarp.c \
         $(HEUR_DIR)/NearestNeighbour.c \
         $(HEUR_DIR)/Greedy.c \
         $(HEUR_DIR)/NearestInsertion.c \
         $(HEUR_DIR)/FarthestInsertion.c \
         $(HEUR_DIR)/ClarkeWright.c \
         $(HEUR_DIR)/Christofides.c \
         $(HEUR_DIR)/blossom/BlossomWrapper.c \
         $(META_DIR)/TwoOpt.c \
         $(META_DIR)/OrOpt.c \
         $(META_DIR)/ThreeOpt.c \
         $(META_DIR)/LocalSearch.c \
         $(META_DIR)/LinKernighan.c \
         $(META_DIR)/TabuSearch.c \
         $(META_DIR)/GRASP.c \
         $(META_DIR)/ISPO.c \
         $(META_DIR)/IteratedLocalSearch.c \
         $(META_DIR)/SimulatedAnnealing.c \
         $(META_DIR)/AntColony.c \
         $(META_DIR)/GeneticAlgorithm.c \
         $(SRC_DIR)/vrp/CVRP.c \
         $(SRC_DIR)/atsp/ATSP.c \
         AlgorithmRegistry.c \
         GraphFactory.c \
         Tour.c

LIB_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,$(LIB_SRCS))

TSP_COMPARISON = TSP_COMPARISON
TSP_CLI = TSP
TESTS = $(BUILD_DIR)/tests/run_tests
TEST_OBJS := $(patsubst %.c,$(BUILD_DIR)/%.o,tests/run_tests.c tests/common.c $(wildcard tests/test_*.c))

# Build targets

all: $(TSP_COMPARISON) $(TSP_CLI)

$(TSP_COMPARISON): $(LIB_OBJS) $(BUILD_DIR)/TSPTest.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TSP_CLI): $(LIB_OBJS) $(BUILD_DIR)/TSP.o
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(TESTS): $(LIB_OBJS) $(TEST_OBJS)
	$(CC) $(CFLAGS) $^ -o $@ $(LDFLAGS)

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

# rebuild objects when a header they include changes
-include $(shell find $(BUILD_DIR) -name '*.d' 2>/dev/null)

# `make rebuild -j` must not clean and build at the same time
rebuild:
	$(MAKE) clean
	$(MAKE) all

# Run targets

run: $(TSP_COMPARISON)
	./$(TSP_COMPARISON) $(N)

runvc: 
	$(MAKE) clean
	$(MAKE) CFLAGS="$(CFLAGS_VALGRIND)" $(TSP_COMPARISON)
	valgrind --leak-check=full --show-leak-kinds=all -s ./$(TSP_COMPARISON) $(N)
	$(MAKE) clean

# Test targets
# Each group is a separate process, so `make -j test` runs them in parallel.

TEST_GROUPS = structures graphs parser exact heuristics robustness ils cvrp vrptw atsp cli
TEST_TARGETS = $(addprefix test-,$(TEST_GROUPS))

test: $(TEST_TARGETS)
	@echo "All test groups passed."

$(TEST_TARGETS): test-%: $(TESTS) $(TSP_CLI)
	@TSP_BIN=./$(TSP_CLI) $(TESTS) $*

# Same tests under AddressSanitizer + UBSan, in their own build directory
test-sanitize:
	$(MAKE) test BUILD_DIR=builds/sanitize TSP_CLI=builds/sanitize/TSP CFLAGS="-Wall -Wextra -g -O1 -Iheaders -fsanitize=address,undefined -fno-sanitize-recover=all"

# Damaged files for the readers (tests/fuzz_readers.c), under the sanitizers. Dimensions are kept small, to try more files.
FUZZ_SRCS = tests/fuzz_readers.c implementations/graph/TSPLIB.c implementations/graph/NamedGraph.c implementations/graph/HashMap.c implementations/graph/Graph.c implementations/graph/SortedList.c
FUZZ_FLAGS = -Wall -Wextra -g -O1 -Iheaders -DTSPLIB_MAX_DIMENSION=40
FUZZ_DIR = builds/fuzz
FUZZ_SECONDS = 20
FUZZ_SEED = 1

fuzz:
	mkdir -p $(FUZZ_DIR)
	$(CC) $(FUZZ_FLAGS) -DFUZZ_STANDALONE -fsanitize=address,undefined -fno-sanitize-recover=all $(FUZZ_SRCS) -o $(FUZZ_DIR)/fuzz_readers $(LDFLAGS)
	ASAN_OPTIONS=handle_abort=1 FUZZ_FILE=$(FUZZ_DIR)/input $(FUZZ_DIR)/fuzz_readers $(FUZZ_SECONDS) $(FUZZ_SEED) tests/fuzz/*

# With libFuzzer. What it learns stays in $(FUZZ_DIR)/corpus, and a file that breaks something in $(FUZZ_DIR)/crash-*.
CLANG = clang
fuzz-libfuzzer:
	mkdir -p $(FUZZ_DIR)/corpus
	$(CLANG) $(FUZZ_FLAGS) -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all $(FUZZ_SRCS) -o $(FUZZ_DIR)/libfuzzer_readers $(LDFLAGS)
	FUZZ_FILE=$(FUZZ_DIR)/input $(FUZZ_DIR)/libfuzzer_readers -max_total_time=$(FUZZ_SECONDS) -close_fd_mask=2 -timeout=10 -max_len=4096 -artifact_prefix=$(FUZZ_DIR)/ $(FUZZ_DIR)/corpus tests/fuzz

# Quality and time of every algorithm: adds a line to the history that docs/benchmarks shows
benchmark: $(TSP_CLI)
	python3 tools/benchmark.py run docs/benchmarks/history.json
	python3 tools/benchmark.py check docs/benchmarks/history.json

# Images of the README, from the mermaid in docs/ARCHITECTURE.md
diagrams:
	python3 tools/make_diagrams.py

# Utility targets

# Local CodeQL (local static analysis) run. 
# Override CODEQL if the CLI is not on your PATH, e.g.: make codeql CODEQL=/path/to/codeql-bundle/codeql/codeql
CODEQL = codeql
CODEQL_DB = .codeql-db
CODEQL_SUITE = cpp-security-and-quality.qls
CODEQL_SARIF = codeql-results.sarif

# First checks the CLI is installed (else prints how to get it), then builds a database by tracing a clean build and analyses it with the security-and-quality suite. 
# Needs the CodeQL CLI *bundle* (ships the C/C++ query packs).
codeql:
	@command -v $(CODEQL) >/dev/null 2>&1 || { \
		echo "CodeQL CLI not found (tried '$(CODEQL)')."; \
		echo "Install the bundle (includes the query packs) from:"; \
		echo "  https://github.com/github/codeql-action/releases  (codeql-bundle-<os>.tar.gz)"; \
		echo "then add its 'codeql/' directory to PATH, or point this target at it:"; \
		echo "  make codeql CODEQL=/path/to/codeql-bundle/codeql/codeql"; \
		exit 1; \
	}
	@echo "Using $$($(CODEQL) version | head -n 1)"
	$(CODEQL) database create $(CODEQL_DB) --language=cpp --overwrite --command="$(MAKE) rebuild"
	$(CODEQL) database analyze $(CODEQL_DB) $(CODEQL_SUITE) --format=sarif-latest --output=$(CODEQL_SARIF) --threads=0
	@echo ""
	@echo "SARIF written to $(CODEQL_SARIF)."
	@if command -v jq >/dev/null 2>&1; then \
		echo "Findings: $$(jq '[.runs[].results[]] | length' $(CODEQL_SARIF))"; \
		jq -r '.runs[].results[] | "  \(.rule.id)\t\(.locations[0].physicalLocation.artifactLocation.uri):\(.locations[0].physicalLocation.region.startLine)"' $(CODEQL_SARIF); \
	else \
		echo "(install 'jq' to print a findings summary here, or open the SARIF in your editor.)"; \
	fi

gifs:
	@bash tools/make_gifs.sh

# Web demo (docs/demo): the algorithms as WebAssembly. Any clang with a WASI libc works; the easiest to get is `pip install ziglang`.
WASM_CC = python3 -m ziglang cc -target wasm32-wasi
WASM = docs/demo/tsp.wasm

wasm: $(WASM)

$(WASM): web/tsp_wasm.c $(LIB_SRCS) $(wildcard headers/*.h) TravelingSalesmanProblem.h
	$(WASM_CC) -mexec-model=reactor -O2 -s -Iheaders $(filter %.c,$^) -o $@

# The page must be served over HTTP: browsers do not load WebAssembly from file://
demo: $(WASM)
	@echo "Open http://localhost:8000/demo/"
	python3 -m http.server 8000 --bind 127.0.0.1 --directory docs

clean:
	rm -rf $(BUILD_DIR) $(TSP_COMPARISON) $(TSP_CLI) $(CODEQL_DB) $(CODEQL_SARIF) $(WASM)

loc:
	@echo "Lines of code (C/H source files):"
	@find . \( -name '*.c' -o -name '*.h' -o -name '*Makefile' \) | grep -v builds | xargs wc -l | sort -rn | head -20

help:
	@echo ""
	@echo "========================================"
	@echo "  TSP Solver — Makefile Targets"
	@echo "========================================"
	@echo ""
	@echo "Build targets:"
	@echo "  make              - Build TSP_COMPARISON and the TSP command line tool"
	@echo "  make rebuild      - Clean then build"
	@echo "  make clean        - Remove build directory and binary"
	@echo ""
	@echo "Run targets:"
	@echo "  make run          - Build and run all graphs"
	@echo "  make run N=3      - Build and run first 3 graphs"
	@echo "  make runvc        - Build (no -march=native), run with Valgrind, clean"
	@echo "  make runvc N=1    - Valgrind on 1 graph (fast, recommended)"
	@echo ""
	@echo "Test targets:"
	@echo "  make -j test      - Run the automated tests (groups: $(TEST_GROUPS))"
	@echo "  make test-exact   - Run one group"
	@echo "  make -j test-sanitize - Same tests with AddressSanitizer and UBSan"
	@echo "  make fuzz         - Damaged files for the readers (FUZZ_SECONDS=$(FUZZ_SECONDS) FUZZ_SEED=$(FUZZ_SEED))"
	@echo "  make fuzz-libfuzzer - Same with libFuzzer (needs clang)"
	@echo "  make benchmark    - Quality and time of every algorithm, for docs/benchmarks (minutes)"
	@echo ""
	@echo "Analysis targets:"
	@echo "  make codeql       - Check CodeQL CLI, build a DB and run security-and-quality"
	@echo "  make codeql CODEQL=/path/to/codeql - Use a CodeQL CLI not on PATH"
	@echo ""
	@echo "Web demo targets:"
	@echo "  make wasm         - Compile the algorithms to WebAssembly (needs: pip install ziglang)"
	@echo "  make demo         - Same, then serve the demo on http://localhost:8000/demo/"
	@echo ""
	@echo "Documentation targets:"
	@echo "  make diagrams     - Draw the diagrams of docs/ARCHITECTURE.md (needs playwright)"
	@echo "  make gifs         - Make the animations (needs matplotlib and Pillow)"
	@echo ""
	@echo "Info targets:"
	@echo "  make loc          - Line count per source file"
	@echo "  make help         - Show this message"
	@echo ""
	@echo "Cleaning:"
	@echo "  make clean        - Remove build directory, the binary and the local CodeQL database and SARIF"
	@echo ""

.PHONY: all diagrams benchmark fuzz fuzz-libfuzzer run runvc clean rebuild loc help codeql gifs wasm demo test test-sanitize $(TEST_TARGETS)