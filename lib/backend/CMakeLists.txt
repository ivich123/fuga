add_library(fuga_backend
  midi.cpp
)
target_include_directories(fuga_backend PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(fuga_backend PUBLIC cxx_std_20)
add_library(fuga::backend ALIAS fuga_backend)
target_link_libraries(fuga_backend PUBLIC fuga_sema)
target_compile_options(fuga_backend PRIVATE ${FUGA_WARNINGS})