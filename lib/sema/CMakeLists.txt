add_library(fuga_sema
  analysis.cpp
  dynamics.cpp
  tempo.cpp
  convert.cpp
  timeline.cpp
  chords.cpp
  directives.cpp
  checks.cpp
  checks/chords.cpp
  checks/drums.cpp
  checks/dynamics.cpp
  checks/tempo.cpp
  checks/chord_tones.cpp
  checks/instruments.cpp
  checks/pickup.cpp
  checks/bar_length.cpp
  checks/range.cpp
  checks/parallels.cpp
  checks/ties.cpp
  checks/voice_crossing.cpp
  checks/voice_length.cpp
)
target_include_directories(fuga_sema PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(fuga_sema PUBLIC cxx_std_20)
add_library(fuga::sema ALIAS fuga_sema)
target_link_libraries(fuga_sema PUBLIC fuga_syntax fuga_theory)
target_compile_options(fuga_sema PRIVATE ${FUGA_WARNINGS})