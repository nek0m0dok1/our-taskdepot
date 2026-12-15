add_executable(foundation_smoke test_foundation.c)
target_include_directories(foundation_smoke PRIVATE "${cjson_SOURCE_DIR}")
target_link_libraries(foundation_smoke PRIVATE cjson unity)
add_custom_command(TARGET foundation_smoke POST_BUILD
  COMMAND "${CMAKE_COMMAND}" -E copy_if_different
          "${SCINTILLA_DLL}" "$<TARGET_FILE_DIR:foundation_smoke>/Scintilla.dll"
  VERBATIM
)
add_test(NAME foundation_smoke COMMAND foundation_smoke "$<TARGET_FILE_DIR:foundation_smoke>/Scintilla.dll")

add_executable(parser_tests test_parser.c)
target_link_libraries(parser_tests PRIVATE diagnostic_parser unity)
add_test(NAME parser_tests COMMAND parser_tests)

add_executable(matcher_tests test_matcher.c)
target_link_libraries(matcher_tests PRIVATE diagnostic_matcher unity)
add_test(NAME matcher_tests COMMAND matcher_tests)

add_executable(compiler_tests test_compiler.c)
target_link_libraries(compiler_tests PRIVATE compiler unity)
target_compile_options(compiler_tests PRIVATE /utf-8)

add_executable(compiler_fixture compiler_fixture.c)
set(_compiler_test_dir "${CMAKE_CURRENT_BINARY_DIR}/compiler-tests/$<CONFIG>")
set_target_properties(compiler_tests PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${_compiler_test_dir}")
set_target_properties(compiler_fixture PROPERTIES
  OUTPUT_NAME clang
  RUNTIME_OUTPUT_DIRECTORY "${_compiler_test_dir}/compiler/bin"
)
add_dependencies(compiler_tests compiler_fixture)
add_test(NAME compiler_tests COMMAND compiler_tests "$<TARGET_FILE:compiler_fixture>")
set_tests_properties(compiler_tests PROPERTIES TIMEOUT 30)

set(COMPILER_TEST_CLANG "${PROJECT_SOURCE_DIR}/.tools/llvm-mingw/bin/clang.exe" CACHE FILEPATH
    "LLVM-MinGW clang.exe for compiler integration tests")
if(EXISTS "${COMPILER_TEST_CLANG}")
  add_test(NAME compiler_llvm_mingw COMMAND compiler_tests --llvm-mingw "${COMPILER_TEST_CLANG}")
  set_tests_properties(compiler_llvm_mingw PROPERTIES TIMEOUT 45)
  add_executable(compile_explanation_tests test_compile_explanation.c)
  target_link_libraries(compile_explanation_tests PRIVATE compiler diagnostic_parser diagnostic_matcher explanations)
  target_compile_options(compile_explanation_tests PRIVATE /utf-8)
  add_test(NAME compile_explanation_tests COMMAND compile_explanation_tests "${COMPILER_TEST_CLANG}" "${PROJECT_SOURCE_DIR}/resources/explanations.json")
  set_tests_properties(compile_explanation_tests PROPERTIES TIMEOUT 30)
endif()

add_executable(test_file_import test_file_import.c)
target_link_libraries(test_file_import PRIVATE file_import unity)
target_compile_options(test_file_import PRIVATE /utf-8)
add_test(NAME file_import_test COMMAND test_file_import)

add_executable(test_editor_state test_editor_state.c)
target_link_libraries(test_editor_state PRIVATE file_import unity)
target_compile_options(test_editor_state PRIVATE /utf-8)
add_test(NAME editor_state_test COMMAND test_editor_state)

add_executable(manual_file_dialog manual_file_dialog.c)
target_link_libraries(manual_file_dialog PRIVATE file_import)
target_compile_options(manual_file_dialog PRIVATE /utf-8)
