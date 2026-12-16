# Local Darwin build. The release toolchain and package checks stay in Shipyard.
if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Darwin")
  message(FATAL_ERROR "AVXEMU_STANDALONE requires a Mac")
endif()
if(AVXEMU_BUILD_UPDATER)
  message(FATAL_ERROR "AVXEMU_BUILD_UPDATER requires the family build")
endif()
if(NOT CMAKE_OSX_ARCHITECTURES)
  set(CMAKE_OSX_ARCHITECTURES x86_64)
elseif(NOT CMAKE_OSX_ARCHITECTURES STREQUAL "x86_64")
  message(FATAL_ERROR "AVXEmu requires x86-64")
endif()
set(CMAKE_OSX_DEPLOYMENT_TARGET 10.9)

set(AVXEMU_RECAULK_PREFIX "" CACHE PATH "Local Recaulk installation")
if(NOT AVXEMU_RECAULK_PREFIX)
  message(FATAL_ERROR "Set AVXEMU_RECAULK_PREFIX to a local Recaulk installation")
endif()
set(AVXEMU_RECAULK_INCLUDE "${AVXEMU_RECAULK_PREFIX}/include/recaulk")
set(AVXEMU_RECAULK_ARCHIVE "${AVXEMU_RECAULK_PREFIX}/lib/librecaulk.a")
foreach(input IN ITEMS "${AVXEMU_RECAULK_INCLUDE}/math.h"
                       "${AVXEMU_RECAULK_INCLUDE}/recaulk/_names_math.h"
                       "${AVXEMU_RECAULK_ARCHIVE}")
  if(NOT EXISTS "${input}")
    message(FATAL_ERROR "Incomplete AVXEMU_RECAULK_PREFIX, missing ${input}")
  endif()
endforeach()

# Scope the include overlay and builtin suppression to sources calling fma.
set(AVXEMU_FMA_FLAGS -DRECAULK_NO_CPU_DISPATCH -fno-builtin)
function(avxemu_map_fma)
  set_source_files_properties(${ARGN} PROPERTIES
    INCLUDE_DIRECTORIES "${AVXEMU_RECAULK_INCLUDE}" COMPILE_OPTIONS "${AVXEMU_FMA_FLAGS}")
endfunction()

function(avxemu_probe_fma)
  set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)
  set(probe "${CMAKE_BINARY_DIR}/softfma-probe.a")
  try_compile(ok SOURCES "${PROJECT_SOURCE_DIR}/src/softfma.c"
    CMAKE_FLAGS "-DINCLUDE_DIRECTORIES:STRING=${AVXEMU_RECAULK_INCLUDE}"
    COMPILE_DEFINITIONS ${AVXEMU_CORE_FLAGS} ${AVXEMU_FMA_FLAGS}
    COPY_FILE "${probe}" OUTPUT_VARIABLE log NO_CACHE)
  if(NOT ok)
    message(FATAL_ERROR "Cannot compile softfma with this Recaulk prefix: ${log}")
  endif()
  execute_process(COMMAND "${CMAKE_NM}" -u "${probe}"
    OUTPUT_VARIABLE refs COMMAND_ERROR_IS_FATAL ANY)
  if(NOT refs MATCHES "___recaulk_fma_software([\n\r]|$)" OR
     refs MATCHES "(^|[ \n\r])(_fma|___recaulk_fma)([\n\r]|$)")
    message(FATAL_ERROR "Compiler must call ___recaulk_fma_software from softfma. Got: ${refs}")
  endif()
endfunction()

function(avxemu_link_recaulk target)
  if("avxemu_core" IN_LIST ARGN OR "t_exec" IN_LIST ARGN)
    # Keep ordinary imports (including fma-cancel's libm control) on libSystem.
    target_link_libraries(${target} PRIVATE System "${AVXEMU_RECAULK_ARCHIVE}")
  endif()
endfunction()
