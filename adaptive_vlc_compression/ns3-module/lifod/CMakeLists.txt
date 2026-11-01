# ns-3 (>= 3.36, CMake build) module definition.
# model/lifod-*.{h,cc} other than lifod-link.* are copied from ../../core by
# scripts/install_module.sh, so the standalone and ns-3 builds share one codebase.
build_lib(
  LIBNAME lifod
  SOURCE_FILES
    model/lifod-link.cc
    model/lifod-channel.cc
    model/lifod-types.cc
    model/lifod-codec.cc
    model/lifod-miner.cc
    model/lifod-length.cc
    model/lifod-experiment.cc
  HEADER_FILES
    model/lifod-link.h
    model/lifod-types.h
    model/lifod-codec.h
    model/lifod-channel.h
    model/lifod-miner.h
    model/lifod-length.h
    model/lifod-experiment.h
  LIBRARIES_TO_LINK ${libcore}
)
