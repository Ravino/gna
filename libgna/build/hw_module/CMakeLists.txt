# Copyright (C) 2026
# SPDX-License-Identifier: LGPL-2.1-or-later
#
# GNA 3.5 hardware-parameter builder.  It exposes the GNA3_* entry points
# used by HwModuleInterface and computes the uArch descriptor locally.
add_library(gnahw STATIC
  GNA_ArchCPkg.cpp
  cr_d0.cpp
  cr_d1.cpp
  cr_adapt.cpp
  cr_layout.cpp
  cr_ascent.cpp
  cr_popld.cpp)

set_target_properties(gnahw PROPERTIES POSITION_INDEPENDENT_CODE True)

target_include_directories(gnahw PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

target_link_libraries(gnahw PUBLIC m ${CMAKE_DL_LIBS})

# Reproducible floating-point evaluation: no FMA contraction and no
# reassociation of the divisions/multiplies that build the uArch schedule.
target_compile_options(gnahw PRIVATE
  -ffp-contract=off
  ${GNA_COMPILE_FLAGS}
  $<$<CONFIG:${OS_PREFIX}_DEBUG>:${GNA_COMPILE_FLAGS_DEBUG}>
  $<$<CONFIG:${OS_PREFIX}_RELEASE>:${GNA_COMPILE_FLAGS_RELEASE}>)

set(GNA_HW_LIB_INCLUDE_PATH ${CMAKE_CURRENT_SOURCE_DIR}/include PARENT_SCOPE)
