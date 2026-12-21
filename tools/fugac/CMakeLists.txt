add_executable(fugac main.cpp)
target_compile_options(fugac PRIVATE ${FUGA_WARNINGS})
target_compile_definitions(fugac PRIVATE FUGA_VERSION="${PROJECT_VERSION}")
target_link_libraries(fugac PRIVATE fuga_backend)