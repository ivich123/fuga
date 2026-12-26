# Music theory library. Depends on nothing else in Fuga, so it can be
# reused on its own (e.g. by the jam companion).
add_library(fuga_theory
  rational.cpp
  pitch.cpp
  interval.cpp
  chord.cpp
  harmony.cpp
  instrument.cpp
  drums.cpp
)
target_include_directories(fuga_theory PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(fuga_theory PUBLIC cxx_std_20)
add_library(fuga::theory ALIAS fuga_theory)
target_compile_options(fuga_theory PRIVATE ${FUGA_WARNINGS})