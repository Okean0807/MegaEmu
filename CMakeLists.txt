cmake_minimum_required(VERSION 3.16)
project(MegaEmuZ80 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# Intentionally excluded until integration headers exist:
#   core/megadrive.cpp
#   tests/cp_fast.cpp
#   tests/daa_final.cpp

add_library(megaemu_z80 STATIC core/z80.cpp)
target_include_directories(megaemu_z80 PUBLIC ${CMAKE_SOURCE_DIR}/core)

set(Z80_STANDALONE_TESTS
  smoke_primary|tests/smoke_primary.cpp|PRIMARY_256_SMOKE_OK
  test_100k|tests/test_100k.cpp|100000_INSTRUCTIONS_OK
  test_alu|tests/test_alu_standalone.cpp|ALU_CP_OK
  test_alu_exhaustive|tests/test_alu_exhaustive.cpp|ALU_EXHAUSTIVE_OK
  test_ed|tests/test_ed.cpp|ED_BASIC_OK
  test_index|tests/test_index.cpp|INDEXED_OK
  test_io|tests/test_io_standalone.cpp|IO_BLOCK_OK
  test_nmi_bus|tests/test_nmi_bus.cpp|NMI_BUS_OK
  test_prefix_refresh|tests/test_prefix_refresh.cpp|PREFIX_REFRESH_OK
)

enable_testing()

set(Z80_TEST_TARGETS "")
foreach(entry ${Z80_STANDALONE_TESTS})
  string(REPLACE "|" ";" parts "${entry}")
  list(GET parts 0 tname)
  list(GET parts 1 tsrc)
  list(GET parts 2 tpass)

  add_executable(${tname} ${tsrc})
  target_link_libraries(${tname} PRIVATE megaemu_z80)

  add_test(NAME ${tname} COMMAND ${tname})
  set_tests_properties(${tname} PROPERTIES PASS_REGULAR_EXPRESSION "${tpass}")

  list(APPEND Z80_TEST_TARGETS ${tname})
endforeach()

set_tests_properties(test_alu_exhaustive PROPERTIES TIMEOUT 120)

add_custom_target(z80_tests DEPENDS ${Z80_TEST_TARGETS})
