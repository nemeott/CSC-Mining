# Host-side entry points. Everything runs inside the container.
export HOST_UID := $(shell id -u)
DC := docker compose run --rm lifod

DATA ?= data/synth
METHODS ?= ook,greedy,proposed
DISTANCES ?= 1,2,3,4,5,6
DISTANCE ?= 4
RUNS ?= 5
OUT ?= results/greedy_vs_proposed.csv
REPORT ?= $(basename $(OUT)).txt
CORE_OUT ?= results/core_greedy_vs_proposed.csv
CORE_REPORT ?= $(basename $(CORE_OUT)).txt
SNR_DISTANCES ?= 1,2,3,4,5,6
SNR_SEEDS ?= $(RUNS)
SNR_OUT ?= results/snr_sweep
SNR_HIGH_DB ?= 25
SNR_MID_DB ?= 15

.PHONY: help image shell core-build core-test synth bench ns3-build ns3-run compare ns3-compare compare-core core-compare sweep snr-sweep snr-compare clean

help:
	@echo "make image       build the Docker image (downloads + builds ns-3 core, slow once)"
	@echo "make shell       interactive shell in the container"
	@echo "make core-test   build the standalone C++ core and run unit tests (no ns-3)"
	@echo "make synth       generate synthetic *.bits windows into data/synth"
	@echo "make bench       run the standalone benchmark (CSV to stdout)"
	@echo "make ns3-build   install the lifod module into ns-3 and build it"
	@echo "make ns3-run     run the ns-3 example (ARGS='--method=proposed --distance=4')"
	@echo "make ns3-compare compare greedy vs proposed over RUNS seeds (requires >=2 windows)"
	@echo "make compare-core compare greedy vs proposed using standalone core (no ns-3)"
	@echo "make sweep       full sweep -> results/*.csv"
	@echo "make snr-sweep   compare greedy and proposed across distances/SNRs -> results/snr_sweep/"
	@echo "make snr-compare run paired greedy/proposed core and ns-3 SNR comparisons"

image:
	docker compose build

shell:
	docker compose run --rm lifod bash

core-build:
	$(DC) bash -lc "cmake -S core -B build/core -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build/core"

core-test: core-build
	$(DC) ctest --test-dir build/core --output-on-failure

synth:
	$(DC) python3 scripts/gen_synthetic.py --out $(DATA) --windows 24

bench: core-test
	$(DC) ./build/core/lifod_bench --data $(DATA) --methods $(METHODS) --distances $(DISTANCES)

ns3-build:
	$(DC) bash -lc "bash scripts/install_module.sh && cd /opt/ns3 && ./ns3 configure -d optimized --enable-examples --enable-modules=lifod && ./ns3 build lifod lifod-compare"

ns3-run:
	$(DC) bash -lc "cd /opt/ns3 && ./ns3 run 'lifod-compare --data=/workspace/$(DATA) $(ARGS)'"

compare: ns3-build
	$(DC) python3 scripts/compare_methods.py --data "$(DATA)" --distance "$(DISTANCE)" --runs "$(RUNS)" --out "$(OUT)" --text-out "$(REPORT)"

ns3-compare: compare

compare-core: core-test
	$(DC) python3 scripts/compare_core_methods.py --data "$(DATA)" --distance "$(DISTANCE)" --runs "$(RUNS)" --train prev --csv-out "$(CORE_OUT)" --text-out "$(CORE_REPORT)"

core-compare: compare-core

sweep: core-test
	$(DC) python3 scripts/run_sweep.py --data $(DATA) --out results

snr-sweep: core-build ns3-build
	$(DC) python3 scripts/run_sweep.py --data "$(DATA)" --out "$(SNR_OUT)" --text-out "$(SNR_OUT)/snr_sweep.txt" --methods greedy,proposed --distances "$(SNR_DISTANCES)" --seeds "$(SNR_SEEDS)" --train prev --snr-high "$(SNR_HIGH_DB)" --snr-mid "$(SNR_MID_DB)" --ns3

snr-compare: snr-sweep

clean:
	rm -rf build results
