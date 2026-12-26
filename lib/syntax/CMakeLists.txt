add_library(fuga_syntax
  token.cpp
  lexer.cpp
  diagnostics.cpp
  source.cpp
  ast.cpp
  key.cpp
  decode.cpp
  parser.cpp
  parse_header.cpp
  parse_notes.cpp
  parse_chords.cpp
  parse_drums.cpp
  expand.cpp
  loader.cpp
)
target_include_directories(fuga_syntax PUBLIC ${PROJECT_SOURCE_DIR}/include)
target_compile_features(fuga_syntax PUBLIC cxx_std_20)
add_library(fuga::syntax ALIAS fuga_syntax)
target_compile_options(fuga_syntax PRIVATE ${FUGA_WARNINGS})