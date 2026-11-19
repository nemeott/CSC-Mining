# ns-3 (>= 3.36, CMake build) module definition.
# Shared experiment and compression sources are copied from ../../core by
# scripts/install_module.sh.
build_lib(
  LIBNAME lifod
  SOURCE_FILES
    model/lifod-link.cc
    model/lifod-types.cc
    model/lifod-codec.cc
    model/lifod-greedy-miner.cc
    model/lifod-optimal-miner.cc
    model/lifod-length.cc
    model/lifod-experiment.cc
  HEADER_FILES
    model/lifod-link.h
    model/lifod-types.h
    model/lifod-codec.h
    model/lifod-miner.h
    model/lifod-greedy-miner.h
    model/lifod-optimal-miner.h
    model/lifod-length.h
    model/lifod-experiment.h
  LIBRARIES_TO_LINK ${libcore} ${libvlcnew}
)
