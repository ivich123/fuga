add_executable(fugac main.cpp)
target_compile_options(fugac PRIVATE ${FUGA_WARNINGS})
target_link_libraries(fugac PRIVATE fuga_backend)