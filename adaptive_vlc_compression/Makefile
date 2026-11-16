# Host-side entry points. Everything runs inside the container.
export HOST_UID := $(shell id -u)
DC := docker compose run --rm lifod

DATA ?= data/synth
DISTANCE ?= 4
RUNS ?= 5
OUT ?= results/greedy_vs_proposed.csv
REPORT ?= $(basename $(OUT)).txt
OUTDIRS := results build data/synth

# Make output directories with correct permissions
$(OUTDIRS):
	mkdir -p $@ && chmod 777 $@

.PHONY: help image shell test synth ns3-build ns3-run compare ns3-compare clean

help:
	@echo "make image       build the Docker image (downloads + builds ns-3 core, slow once)"
	@echo "make shell       interactive shell in the container"
	@echo "make test        build and test the ns-3 integration using Aldalbahias/VLC calculations"
	@echo "make synth       generate synthetic *.bits windows into data/synth"
	@echo "make ns3-build   install the lifod module into ns-3 and build it"
	@echo "make ns3-run     run the ns-3 example (ARGS='--method=proposed --distance=4')"
	@echo "make ns3-compare compare greedy vs proposed over RUNS seeds (requires >=2 windows)"

image:
	docker compose build

shell:
	docker compose run --rm lifod bash

test: ns3-build
	$(DC) python3 scripts/test_vlc_backend.py

synth: | $(OUTDIRS)
	$(DC) python3 scripts/gen_synthetic.py --out $(DATA) --windows 24

ns3-build:
	$(DC) bash -lc "bash scripts/install_module.sh && cd /opt/ns3 && ./ns3 configure -d optimized --enable-examples --disable-tests --enable-modules=lifod,vlcnew && ./ns3 build lifod vlcnew lifod-compare"

ns3-run: ns3-build
	$(DC) bash -lc "cd /opt/ns3 && ./ns3 run 'lifod-compare --data=/workspace/$(DATA) $(ARGS)'"

compare: ns3-build | $(OUTDIRS)
	$(DC) python3 scripts/compare_methods.py --data "$(DATA)" --distance "$(DISTANCE)" --runs "$(RUNS)" --out "$(OUT)" --text-out "$(REPORT)"

ns3-compare: compare

clean:
	rm -rf build results
