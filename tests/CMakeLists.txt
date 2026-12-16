include(FetchContent)

find_package(GTest CONFIG QUIET)

if(NOT TARGET GTest::gtest)
  set(BUILD_GMOCK OFF CACHE BOOL "" FORCE)
  set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
  FetchContent_Declare(
    googletest
    GIT_REPOSITORY https://github.com/google/googletest.git
    GIT_TAG v1.17.0
    GIT_SHALLOW TRUE
  )
  FetchContent_MakeAvailable(googletest)
endif()

set(PTN_TEST_SOURCES
  tests_canonical_patterns.cpp
  tests_destructure.cpp
  tests_guard.cpp
  tests_literal_pattern.cpp
  tests_combinator.cpp
  tests_match_flow.cpp
  tests_pipeline_match.cpp
  tests_pred_pattern.cpp
  tests_public_api.cpp
  tests_terminal_semantics.cpp
  tests_type_pattern.cpp
  tests_named_placeholder.cpp
  tests_handler_forms.cpp
  tests_expression_handler.cpp
  tests_explicit_result.cpp
  tests_to_pipe.cpp
  tests_dispatch_fallback.cpp
  tests_dispatch_metadata.cpp
  tests_move_matching.cpp
  tests_member_names.cpp
  tests_header_first.cpp
  tests_bnd.cpp
  tests_narrowed_handler.cpp
  tests_has_subpatterns.cpp
  tests_exhaustiveness.cpp
  tests_eq.cpp
  tests_eq_cxx20.cpp
  tests_on_domain.cpp
  tests_tup.cpp
  tests_match_multiple.cpp
  tests_unqualified.cpp
  tests_wildcard_guard.cpp
  tests_some_none.cpp
  tests_lit_ci_deprecated.cpp
  tests_rng_deprecated.cpp
)

# Tests of deprecated API silence the deprecation warning for their
# own file only, so it stays visible everywhere else. A source file
# property applies to every target built from the file.
if(MSVC)
  set(_ptn_no_deprecation_warning /wd4996)
else()
  set(_ptn_no_deprecation_warning -Wno-deprecated-declarations)
endif()
set_source_files_properties(
  tests_member_names.cpp
  tests_lit_ci_deprecated.cpp
  tests_rng_deprecated.cpp
  tests_pred_pattern.cpp
  PROPERTIES
  COMPILE_OPTIONS "${_ptn_no_deprecation_warning}")
# PTN_BIND declares names that some of its tests leave unused.
if(MSVC)
  set_source_files_properties(tests_named_placeholder.cpp PROPERTIES
    COMPILE_OPTIONS "${_ptn_no_deprecation_warning}")
else()
  set_source_files_properties(tests_named_placeholder.cpp PROPERTIES
    COMPILE_OPTIONS
    "${_ptn_no_deprecation_warning};-Wno-unused-variable")
endif()

# Users build with warnings on, and a header-only library warns in
# their code: the suites are built with GCC's and Clang's -Wall
# -Wextra, as errors.
if(MSVC)
  set(_ptn_test_warnings "")
else()
  set(_ptn_test_warnings -Wall -Wextra -Werror)
endif()

add_executable(ptn_tests ${PTN_TEST_SOURCES})
target_compile_options(ptn_tests PRIVATE ${_ptn_test_warnings})

target_link_libraries(ptn_tests PRIVATE
  patternia
  GTest::gtest
  GTest::gtest_main
)

include(GoogleTest)
gtest_discover_tests(ptn_tests)

# The same suite against the generated single header
# (single_include/ptn/patternia.hpp), regenerated into the build tree
# from the current headers so it tests what scripts/amalgamate.py
# produces now. CI separately checks that the committed copy is
# current with `scripts/amalgamate.py --check`.
if(PTN_TEST_SINGLE_HEADER)
  find_package(Python3 REQUIRED COMPONENTS Interpreter)

  set(_ptn_single_dir "${CMAKE_CURRENT_BINARY_DIR}/single_include")
  set(_ptn_single_header "${_ptn_single_dir}/ptn/patternia.hpp")
  list(TRANSFORM PTN_HEADERS PREPEND "${PROJECT_SOURCE_DIR}/"
       OUTPUT_VARIABLE _ptn_header_paths)
  add_custom_command(
    OUTPUT "${_ptn_single_header}"
    COMMAND "${Python3_EXECUTABLE}"
            "${PROJECT_SOURCE_DIR}/scripts/amalgamate.py"
            --output "${_ptn_single_header}"
    DEPENDS "${PROJECT_SOURCE_DIR}/scripts/amalgamate.py"
            "${PROJECT_SOURCE_DIR}/CMakeLists.txt"
            ${_ptn_header_paths}
    COMMENT "Generating the Patternia single header"
    VERBATIM
  )
  add_custom_target(ptn_single_header DEPENDS "${_ptn_single_header}")

  add_executable(ptn_tests_single_header ${PTN_TEST_SOURCES})
  add_dependencies(ptn_tests_single_header ptn_single_header)
  # Only the generated header is on the include path: no include/.
  target_include_directories(ptn_tests_single_header PRIVATE
    "${_ptn_single_dir}"
  )
  target_compile_features(ptn_tests_single_header PRIVATE cxx_std_17)
  target_compile_options(ptn_tests_single_header PRIVATE
    ${_ptn_test_warnings})
  target_link_libraries(ptn_tests_single_header PRIVATE
    GTest::gtest
    GTest::gtest_main
  )
  gtest_discover_tests(ptn_tests_single_header TEST_PREFIX "single_header.")
endif()

# eq is declared differently in C++17 and C++20 translation units, in
# different inline namespaces, so one program may contain both.
add_library(ptn_mixed_std_cxx17 OBJECT mixed_std/eq_cxx17.cpp)
set_target_properties(ptn_mixed_std_cxx17 PROPERTIES CXX_STANDARD 17)
target_link_libraries(ptn_mixed_std_cxx17 PRIVATE patternia)
add_executable(ptn_tests_mixed_std mixed_std/main.cpp
  $<TARGET_OBJECTS:ptn_mixed_std_cxx17>)
set_target_properties(ptn_tests_mixed_std PROPERTIES CXX_STANDARD 20)
target_link_libraries(ptn_tests_mixed_std PRIVATE patternia)
add_test(NAME mixed_std.eq COMMAND ptn_tests_mixed_std)

# PTN_NO_DOLLAR leaves out `$`, so the headers must compile without
# any `$` identifier. GCC and Clang reject one under
# -fno-dollars-in-identifiers, and -pedantic-errors keeps the headers
# free of other extensions; other compilers only check that `bnd`
# works with the switch defined.
add_executable(ptn_tests_no_dollar tests_bnd.cpp)
target_compile_definitions(ptn_tests_no_dollar PRIVATE PTN_NO_DOLLAR)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(ptn_tests_no_dollar PRIVATE
    -fno-dollars-in-identifiers -pedantic-errors)
endif()
target_link_libraries(ptn_tests_no_dollar PRIVATE
  patternia
  GTest::gtest
  GTest::gtest_main
)
gtest_discover_tests(ptn_tests_no_dollar TEST_PREFIX "no_dollar.")

# Exercise static structured bindings even when the main suite is
# built with the project's C++17 default.
if("cxx_std_20" IN_LIST CMAKE_CXX_COMPILE_FEATURES)
  add_executable(ptn_member_names_cpp20 tests_member_names.cpp)
  target_compile_features(ptn_member_names_cpp20 PRIVATE cxx_std_20)
  target_link_libraries(ptn_member_names_cpp20 PRIVATE
    patternia
    GTest::gtest
    GTest::gtest_main
  )
  gtest_discover_tests(ptn_member_names_cpp20 TEST_PREFIX "cxx20.")
endif()

set(PTN_COMPILE_FAIL_CASES
  compile_fail/owned_guard_cannot_consume.cpp
  compile_fail/owned_mixed_void_results.cpp
  compile_fail/owned_incompatible_results.cpp
  compile_fail/owned_const_binding_cannot_mutate.cpp
  compile_fail/owned_lvalue_pack_rvalue_handler.cpp
  compile_fail/owned_lvalue_pack_move_only_value.cpp
  compile_fail/borrowed_subject_cannot_move.cpp
  compile_fail/handler_rejects_bindings.cpp
  compile_fail/to_bindings_mismatch.cpp
  compile_fail/to_owned_bindings_mismatch.cpp
  compile_fail/to_pipe_mismatch.cpp
  compile_fail/pipe_mismatch_class_result_borrowed.cpp
  compile_fail/pipe_mismatch_class_result_owned.cpp
  compile_fail/pipe_mismatch_class_result_explicit.cpp
  compile_fail/eq_runtime_without_value.cpp
  compile_fail/eq_empty_call.cpp
  compile_fail/eq_subpattern_partial_not_coverage.cpp
  compile_fail/on_builtin_shift.cpp
  compile_fail/on_builtin_shift_stored.cpp
  compile_fail/on_non_case.cpp
  compile_fail/on_non_case_lvalue.cpp
  compile_fail/on_non_case_validation.cpp
  compile_fail/on_result_unselected_case.cpp
  compile_fail/on_result_owned_unconvertible.cpp
  compile_fail/on_result_void_handler.cpp
  compile_fail/on_result_reference_temporary.cpp
  compile_fail/on_result_explicit_conversion.cpp
  compile_fail/on_result_array_type.cpp
  compile_fail/on_result_function_type.cpp
  compile_fail/on_result_abstract_type.cpp
  compile_fail/on_result_missing_fallback.cpp
  compile_fail/on_result_removed.cpp
  compile_fail/on_domain_wide_enum.cpp
  compile_fail/on_domain_bad_subject.cpp
  compile_fail/on_result_bad_handler.cpp
  compile_fail/pipe_pattern_operand.cpp
  compile_fail/pipe_non_callable.cpp
  compile_fail/pipe_void_handler.cpp
  compile_fail/pipe_target_mismatch.cpp
  compile_fail/to_invalid_type.cpp
  compile_fail/to_cv_type.cpp
  compile_fail/to_function_type.cpp
  compile_fail/to_abstract_type.cpp
  compile_fail/case_result_invalid_handler.cpp
  compile_fail/narrowed_handler_type_mismatch.cpp
  compile_fail/narrowed_handler_owned_mismatch.cpp
  compile_fail/narrowed_handler_borrowed_cannot_move.cpp
  compile_fail/narrowed_handler_combinator_keeps_subject.cpp
  compile_fail/expression_handler_foreign_member.cpp
  compile_fail/expression_handler_non_structural_member.cpp
  compile_fail/expression_handler_out_of_range.cpp
  compile_fail/chained_when_removed.cpp
  compile_fail/chained_otherwise_removed.cpp
  compile_fail/chained_end_removed.cpp
  compile_fail/cases_factory_removed.cpp
  compile_fail/direct_match_removed.cpp
  compile_fail/bind_function_removed.cpp
  compile_fail/guard_placeholder_alias_removed.cpp
  compile_fail/zero_placeholder_removed.cpp
  compile_fail/indexed_placeholder_removed.cpp
  compile_fail/ptn_let_removed.cpp
  compile_fail/ptn_where_removed.cpp
  compile_fail/double_wildcard_alias_removed.cpp
  compile_fail/has_factory_removed.cpp
  compile_fail/lit_v_factory_removed.cpp
  compile_fail/lit_factory_removed.cpp
  compile_fail/lit_removed.cpp
  compile_fail/val_removed.cpp
  compile_fail/any_requires_subpattern.cpp
  compile_fail/all_requires_subpattern.cpp
  compile_fail/any_requires_pattern_args.cpp
  compile_fail/all_requires_pattern_args.cpp
  compile_fail/static_on_with_capture.cpp
  compile_fail/on_pipeline_without_wildcard.cpp
  compile_fail/on_pipeline_guarded_dollar_without_fallback.cpp
  compile_fail/on_pipeline_guarded_dollar_call_without_fallback.cpp
  compile_fail/on_pipeline_subpattern_without_fallback.cpp
  compile_fail/on_pipeline_dollar_not_last.cpp
  compile_fail/on_pipeline_wildcard_before_dollar.cpp
  compile_fail/eq_requires_compile_time_constant.cpp
  compile_fail/member_placeholder_not_in_pattern.cpp
  compile_fail/member_placeholder_non_structural.cpp
  compile_fail/member_names_foreign_pattern.cpp
  compile_fail/member_names_ignored_member.cpp
  compile_fail/member_names_non_structural.cpp
  compile_fail/ptn_bind_unknown_member.cpp
  compile_fail/member_names_local_ptn_on.cpp
  compile_fail/member_names_whole_alternative_handler.cpp
  compile_fail/member_names_whole_alternative_guard.cpp
  compile_fail/has_get_out_of_range.cpp
  compile_fail/has_get_empty.cpp
  compile_fail/has_get_ignored.cpp
  compile_fail/has_tuple_element_out_of_range.cpp
  compile_fail/has_tuple_element_empty.cpp
  compile_fail/has_tuple_element_ignored.cpp
  compile_fail/has_subpattern_count_mismatch.cpp
  compile_fail/has_subpattern_ignored_slot.cpp
  compile_fail/has_subpattern_unknown_member.cpp
  compile_fail/has_subpattern_owned_unknown_member.cpp
  compile_fail/exhaustive_variant_missing_alternative.cpp
  compile_fail/exhaustive_guard_does_not_cover.cpp
  compile_fail/exhaustive_runtime_subpattern_does_not_cover.cpp
  compile_fail/exhaustive_bool_missing_value.cpp
  compile_fail/redundant_variant_alternative.cpp
  compile_fail/redundant_bool_value.cpp
  compile_fail/redundant_after_complete_list.cpp
  compile_fail/redundant_optional_state.cpp
  compile_fail/exhaustive_enum_missing_value.cpp
  compile_fail/exhaustive_tuple_missing_combination.cpp
  compile_fail/exhaustive_tuple_redundant_case.cpp
  compile_fail/exhaustive_nested_missing_value.cpp
  compile_fail/redundant_nested_value.cpp
  compile_fail/range_reversed_bounds.cpp
  compile_fail/range_non_integer_subject.cpp
  compile_fail/within_missing_interval.cpp
  compile_fail/within_redundant_case.cpp
  compile_fail/within_reversed_bounds.cpp
  compile_fail/within_non_integer_subject.cpp
  compile_fail/within_wide_missing_interval.cpp
  compile_fail/redundant_enum_alias.cpp
  compile_fail/is_foreign_type_not_redundant.cpp
  compile_fail/some_missing_none.cpp
  compile_fail/some_partial_value.cpp
  compile_fail/none_non_nullable.cpp
  compile_fail/some_non_nullable.cpp
  compile_fail/exhaustive_total_case_not_last.cpp
  compile_fail/tup_not_tuple_like.cpp
  compile_fail/tup_size_mismatch.cpp
  compile_fail/tup_owned_size_mismatch.cpp
  compile_fail/tup_partial_not_exhaustive.cpp
  compile_fail/wildcard_guard_not_fallback.cpp
  compile_fail/wildcard_guard_not_coverage.cpp
  compile_fail/lit_ci_deprecated.cpp
  compile_fail/pred_deprecated.cpp
  compile_fail/rng_deprecated.cpp
  compile_fail/rng_mode_deprecated.cpp
  compile_fail/ptn_bind_deprecated.cpp
  compile_fail/has_get_deprecated.cpp
)

if(CMAKE_CXX_STANDARD LESS 20)
  list(APPEND PTN_COMPILE_FAIL_CASES
    compile_fail/eq_float_requires_cpp20.cpp
  )
endif()

function(ptn_add_compile_fail_test SOURCE_REL)
  get_filename_component(_name "${SOURCE_REL}" NAME_WE)
  set(_source "${CMAKE_CURRENT_LIST_DIR}/${SOURCE_REL}")
  set(_obj "${CMAKE_CURRENT_BINARY_DIR}/compile_fail/${_name}.o")

  add_test(
    NAME "compile_fail.${_name}"
    COMMAND
      ${CMAKE_COMMAND}
      -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
      -DCXX_COMPILER_ID=${CMAKE_CXX_COMPILER_ID}
      -DCXX_SIMULATE_ID=${CMAKE_CXX_SIMULATE_ID}
      -DCXX_STANDARD=${CMAKE_CXX_STANDARD}
      "-DSTD_FLAG=${CMAKE_CXX${CMAKE_CXX_STANDARD}_STANDARD_COMPILE_OPTION}"
      -DINCLUDE_DIR=${PROJECT_SOURCE_DIR}/include
      -DSOURCE_FILE=${_source}
      -DOBJECT_FILE=${_obj}
      -P ${CMAKE_CURRENT_LIST_DIR}/compile_fail/run_compile_fail.cmake
  )
endfunction()

foreach(_case IN LISTS PTN_COMPILE_FAIL_CASES)
  ptn_add_compile_fail_test("${_case}")
endforeach()

# Codegen gate: each probe holds one match that must compile down to
# inlined, keyed code; see scripts/check_codegen.py. The probes are
# compiled with optimization here, independent of the build type.
#
# Every probe is checked for calls and stack use: a match that stops
# being fully inlined writes its whole case pack to the stack on every
# call. Options after the name add limits:
#
#   max-branches=N      conditional branches. A keyed match has only
#                       its bounds check; a chain or tree of
#                       comparisons has one branch per step.
#   max-instructions=N  only where code size does not grow with the
#                       number of cases: a dense match may legitimately
#                       become a jump table with a few instructions per
#                       case.
#   reference=F         no more instructions than function F in the
#                       same file, plus a small slack. Compares two
#                       spellings of one match under each compiler's
#                       own switch lowering.
#   std=S               the language standard, c++17 by default.
#   allow-call=F        a library function the match may call, such
#                       as memcmp after an inlined length test.
#   reference-slack=N   the slack for `reference`, 4 by default.
#                       variant_guarded_2 needs more: Clang 14 and 16
#                       lower it with a few spills (26 and 29
#                       instructions against 17), while the code it
#                       guards against was 59 to 91. literal_cached_64
#                       too: Clang 14 and 16 do not fold loads from the
#                       static case pack PTN_ON caches, so its match
#                       reads each result through a table of addresses
#                       into the pack (12 instructions), while on(...)
#                       folds to 6. structural_subpatterns_owned too:
#                       Clang 16 picks the final guard's result (3 or
#                       -1) from a two-entry table it stores on the
#                       stack, 22 instructions against 17, still fully
#                       inlined with no calls. A match that stops being
#                       inlined is hundreds of instructions.
#                       text_literal_16 checks only that the match
#                       makes no call but memcmp, which GCC makes for
#                       strings of five or more bytes after an inlined
#                       length test. Its size against an if chain varies
#                       with the compiler (GCC 11: 102 to 88, Clang 16:
#                       142 to 123), and Clang 14 and 16 build its
#                       table of results on the stack (up to 17
#                       stores), so it has no reference. Before strings
#                       used the literal plan, GCC kept 6 calls to
#                       operator== on string views out of line.
set(PTN_CODEGEN_PROBES
  literal_dense_16:max-branches=4
  literal_dense_16_explicit_result:max-branches=4:reference=ptn_codegen_reference
  literal_dense_16_pipe:max-branches=4:reference=ptn_codegen_reference
  literal_dense_64:max-branches=4:reference=ptn_codegen_reference
  literal_dense_64_owned:max-branches=4:max-instructions=40
  literal_dense_enum_class_16:max-branches=4:reference=ptn_codegen_reference
  literal_runtime_8:max-instructions=60
  literal_runtime_8_owned:max-instructions=60
  literal_runtime_dense_8:max-branches=4:reference=ptn_codegen_reference
  literal_runtime_dense_8_owned:max-branches=4:max-instructions=40
  enum_exhaustive_8:max-branches=4:max-stack-stores=0:allow-call=_ZN3ptn6detail4core6common6detail16domain_violationEv
  on_domain_8:max-branches=4:max-stack-stores=0:allow-call=_ZN3ptn6detail4core6common6detail16domain_violationEv
  text_literal_16:std=c++20:allow-call=memcmp:max-stack-stores=20
  literal_sparse_15:max-branches=4:reference=ptn_codegen_reference
  guard_chain:max-instructions=45
  structural_guard:max-instructions=45
  structural_guard_owned:max-instructions=45:reference=ptn_codegen_reference
  structural_subpatterns:reference=ptn_codegen_reference
  structural_subpatterns_owned:reference=ptn_codegen_reference:reference-slack=6
  tuple_pattern:reference=ptn_codegen_reference
  tuple_pattern_owned:reference=ptn_codegen_reference
  variant_simple_16:max-branches=3
  variant_bind_16:max-branches=3
  variant_owned_16:max-branches=3
  variant_narrowed_16:max-branches=3
  variant_narrowed_owned_16:max-branches=3
  variant_guarded_2:reference=ptn_codegen_reference:reference-slack=14
  variant_cached_16:max-branches=3:reference=ptn_codegen_reference
  literal_cached_64:max-branches=4:reference=ptn_codegen_reference:reference-slack=6
)

find_package(Python3 COMPONENTS Interpreter QUIET)

if(Python3_Interpreter_FOUND
   AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"
   AND NOT MSVC
   AND NOT CMAKE_CXX_SIMULATE_ID STREQUAL "MSVC"
   AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86_64|AMD64|aarch64|arm64")
  foreach(_probe IN LISTS PTN_CODEGEN_PROBES)
    string(REPLACE ":" ";" _probe_fields "${_probe}")
    list(GET _probe_fields 0 _probe_name)
    list(REMOVE_AT _probe_fields 0)

    set(_probe_args "")
    foreach(_probe_option IN LISTS _probe_fields)
      string(REPLACE "=" ";" _probe_pair "${_probe_option}")
      list(GET _probe_pair 0 _probe_key)
      list(GET _probe_pair 1 _probe_value)
      list(APPEND _probe_args "--${_probe_key}" "${_probe_value}")
    endforeach()

    add_test(
      NAME "codegen.${_probe_name}"
      COMMAND
        ${Python3_EXECUTABLE}
        ${PROJECT_SOURCE_DIR}/scripts/check_codegen.py
        --compiler ${CMAKE_CXX_COMPILER}
        --include ${PROJECT_SOURCE_DIR}/include
        --source ${CMAKE_CURRENT_LIST_DIR}/codegen/${_probe_name}.cpp
        ${_probe_args}
    )
  endforeach()
endif()

# Install the package into a scratch prefix and build a consumer
# against it with find_package(), so a header left out of the install
# fails here rather than for users of the package.
if(PTN_INSTALL AND NOT CMAKE_VERSION VERSION_LESS 3.15)
  add_test(
    NAME install.consumer
    COMMAND
      ${CMAKE_COMMAND}
      -DBUILD_DIR=${PROJECT_BINARY_DIR}
      -DSOURCE_DIR=${PROJECT_SOURCE_DIR}
      -DWORK_DIR=${CMAKE_CURRENT_BINARY_DIR}/install_test
      -DCXX_COMPILER=${CMAKE_CXX_COMPILER}
      "-DGENERATOR=${CMAKE_GENERATOR}"
      -DCONFIG=$<CONFIG>
      -P ${CMAKE_CURRENT_LIST_DIR}/install/run_install_test.cmake
  )
endif()
