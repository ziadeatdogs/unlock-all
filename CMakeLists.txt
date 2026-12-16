cmake_minimum_required(VERSION 3.24)
project(r6unlockall VERSION 0.1.0 LANGUAGES C CXX RC)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(NOT WIN32)
  message(FATAL_ERROR "r6unlockall targets 64-bit Windows only")
endif()
if(NOT CMAKE_SIZEOF_VOID_P EQUAL 8)
  message(FATAL_ERROR "r6unlockall requires a 64-bit toolchain")
endif()

# ---------------------------------------------------------------------------
# Third-party libraries, compiled from the vendored sources.
# ---------------------------------------------------------------------------

# Zydis (decoder only; the encoder is disabled to keep the build small).
set(ZYDIS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/zydis)
add_library(zydis STATIC
  ${ZYDIS_DIR}/src/decoder.c
  ${ZYDIS_DIR}/src/decoderdata.c
  ${ZYDIS_DIR}/src/disassembler.c
  ${ZYDIS_DIR}/src/encoder.c
  ${ZYDIS_DIR}/src/encoderdata.c
  ${ZYDIS_DIR}/src/formatter.c
  ${ZYDIS_DIR}/src/formatteratt.c
  ${ZYDIS_DIR}/src/formatterbase.c
  ${ZYDIS_DIR}/src/formatterbuffer.c
  ${ZYDIS_DIR}/src/formatterintel.c
  ${ZYDIS_DIR}/src/metainfo.c
  ${ZYDIS_DIR}/src/mnemonic.c
  ${ZYDIS_DIR}/src/register.c
  ${ZYDIS_DIR}/src/segment.c
  ${ZYDIS_DIR}/src/shareddata.c
  ${ZYDIS_DIR}/src/string.c
  ${ZYDIS_DIR}/src/utils.c
  ${ZYDIS_DIR}/src/zydis.c
  ${ZYDIS_DIR}/dependencies/zycore/src/allocator.c
  ${ZYDIS_DIR}/dependencies/zycore/src/argparse.c
  ${ZYDIS_DIR}/dependencies/zycore/src/bitset.c
  ${ZYDIS_DIR}/dependencies/zycore/src/format.c
  ${ZYDIS_DIR}/dependencies/zycore/src/list.c
  ${ZYDIS_DIR}/dependencies/zycore/src/string.c
  ${ZYDIS_DIR}/dependencies/zycore/src/vector.c
  ${ZYDIS_DIR}/dependencies/zycore/src/zycore.c
  ${ZYDIS_DIR}/dependencies/zycore/src/API/memory.c
  ${ZYDIS_DIR}/dependencies/zycore/src/API/process.c
  ${ZYDIS_DIR}/dependencies/zycore/src/API/synchronization.c
  ${ZYDIS_DIR}/dependencies/zycore/src/API/terminal.c
  ${ZYDIS_DIR}/dependencies/zycore/src/API/thread.c
)
target_include_directories(zydis PUBLIC ${ZYDIS_DIR}/include ${ZYDIS_DIR}/dependencies/zycore/include)
target_include_directories(zydis PRIVATE ${ZYDIS_DIR}/src ${ZYDIS_DIR}/dependencies/zycore/src)
target_compile_definitions(zydis PUBLIC ZYDIS_STATIC_BUILD ZYCORE_STATIC_BUILD ZYDIS_DISABLE_ENCODER)

# Capstone (x86 only).
set(CAPSTONE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/capstone)
add_library(capstone STATIC
  ${CAPSTONE_DIR}/cs.c
  ${CAPSTONE_DIR}/mapping.c
  ${CAPSTONE_DIR}/mcinst.c
  ${CAPSTONE_DIR}/mcinstrdesc.c
  ${CAPSTONE_DIR}/mcregisterinfo.c
  ${CAPSTONE_DIR}/sstream.c
  ${CAPSTONE_DIR}/utils.c
  ${CAPSTONE_DIR}/arch/X86/x86attinstprinter.c
  ${CAPSTONE_DIR}/arch/X86/x86disassembler.c
  ${CAPSTONE_DIR}/arch/X86/x86disassemblerdecoder.c
  ${CAPSTONE_DIR}/arch/X86/x86instprintercommon.c
  ${CAPSTONE_DIR}/arch/X86/x86intelinstprinter.c
  ${CAPSTONE_DIR}/arch/X86/x86mapping.c
  ${CAPSTONE_DIR}/arch/X86/x86module.c
)
target_include_directories(capstone PUBLIC ${CAPSTONE_DIR}/include)
target_include_directories(capstone PRIVATE ${CAPSTONE_DIR})
target_compile_definitions(capstone PRIVATE CAPSTONE_HAS_X86 CAPSTONE_USE_SYS_DYN_MEM)

# Triton (binary analysis framework used by the route locator).
set(TRITON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/triton)
set(TRITON_SOURCES
  src/arch/architecture.cpp
  src/arch/arm/aarch64/aarch64cpu.cpp
  src/arch/arm/aarch64/aarch64semantics.cpp
  src/arch/arm/aarch64/aarch64specifications.cpp
  src/arch/arm/arm32/arm32cpu.cpp
  src/arch/arm/arm32/arm32semantics.cpp
  src/arch/arm/arm32/arm32specifications.cpp
  src/arch/arm/armoperandproperties.cpp
  src/arch/basicblock.cpp
  src/arch/bitsvector.cpp
  src/arch/immediate.cpp
  src/arch/instruction.cpp
  src/arch/irbuilder.cpp
  src/arch/memoryaccess.cpp
  src/arch/operandwrapper.cpp
  src/arch/register.cpp
  src/arch/riscv/riscv32cpu.cpp
  src/arch/riscv/riscv64cpu.cpp
  src/arch/riscv/riscvsemantics.cpp
  src/arch/riscv/riscvspecifications.cpp
  src/arch/x86/x8664cpu.cpp
  src/arch/x86/x86cpu.cpp
  src/arch/x86/x86semantics.cpp
  src/arch/x86/x86specifications.cpp
  src/ast/ast.cpp
  src/ast/astcontext.cpp
  src/ast/representations/astpcoderepresentation.cpp
  src/ast/representations/astpythonrepresentation.cpp
  src/ast/representations/astrepresentation.cpp
  src/ast/representations/astsmtrepresentation.cpp
  src/callbacks/callbacks.cpp
  src/context/context.cpp
  src/engines/lifters/liftingtodot.cpp
  src/engines/lifters/liftingtopython.cpp
  src/engines/lifters/liftingtosmt.cpp
  src/engines/solver/solverengine.cpp
  src/engines/solver/solvermodel.cpp
  src/engines/symbolic/pathconstraint.cpp
  src/engines/symbolic/pathmanager.cpp
  src/engines/symbolic/symbolicengine.cpp
  src/engines/symbolic/symbolicexpression.cpp
  src/engines/symbolic/symbolicsimplification.cpp
  src/engines/symbolic/symbolicvariable.cpp
  src/engines/synthesis/oracletable.cpp
  src/engines/synthesis/synthesisresult.cpp
  src/engines/synthesis/synthesizer.cpp
  src/engines/taint/taintengine.cpp
  src/modes/modes.cpp
  src/stubs/aarch64-libc.cpp
  src/stubs/i386-systemv-libc.cpp
  src/stubs/x8664-ms-libc.cpp
  src/stubs/x8664-systemv-libc.cpp
  src/utils/coreutils.cpp
  src/utils/softfloat.cpp
)
list(TRANSFORM TRITON_SOURCES PREPEND ${TRITON_DIR}/)
add_library(triton STATIC ${TRITON_SOURCES})
target_include_directories(triton PUBLIC ${TRITON_DIR}/include ${CAPSTONE_DIR}/include)
target_compile_definitions(triton PUBLIC LITTLE_ENDIAN TRITON_STATIC)
target_compile_definitions(triton PRIVATE _CRT_SECURE_NO_WARNINGS)
target_compile_features(triton PRIVATE cxx_std_17)

# Dear ImGui with the Win32 + Direct3D 11 backends.
set(IMGUI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/imgui)
add_library(imgui STATIC
  ${IMGUI_DIR}/imgui.cpp
  ${IMGUI_DIR}/imgui_draw.cpp
  ${IMGUI_DIR}/imgui_tables.cpp
  ${IMGUI_DIR}/imgui_widgets.cpp
  ${IMGUI_DIR}/backends/imgui_impl_dx11.cpp
  ${IMGUI_DIR}/backends/imgui_impl_win32.cpp
)
target_include_directories(imgui PUBLIC ${IMGUI_DIR} ${IMGUI_DIR}/backends)
target_compile_definitions(imgui PUBLIC IMGUI_DISABLE_DEMO_WINDOWS IMGUI_DISABLE_DEBUG_TOOLS)

# miniz (tinfl inflater only, used for the shop item cache).
set(MINIZ_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/miniz)
add_library(miniz STATIC
  ${MINIZ_DIR}/miniz.c
  ${MINIZ_DIR}/miniz_tinfl.c
  ${MINIZ_DIR}/miniz_tdef.c
)
target_include_directories(miniz PUBLIC ${MINIZ_DIR})
target_compile_definitions(miniz PUBLIC MINIZ_NO_ZLIB_COMPATIBLE_NAMES MINIZ_NO_STDIO MINIZ_NO_TIME)

# ---------------------------------------------------------------------------
# unlockall
# ---------------------------------------------------------------------------
set(APP_DIR ${CMAKE_CURRENT_SOURCE_DIR}/uwu/lifus/unlockall)
set(R6_PROJECT_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
# The shipped binary requests elevation because the transport device only grants
# access to administrators. The asInvoker variant exists for offline CLI tests
# that never open the driver (catalog and inventory generation).
option(R6_AS_INVOKER "Build with an asInvoker manifest for offline CLI testing" OFF)
if(R6_AS_INVOKER)
  file(READ ${CMAKE_CURRENT_SOURCE_DIR}/assets/windows/unlockall.manifest R6_MANIFEST_TEXT)
  string(REPLACE "requireAdministrator" "asInvoker" R6_MANIFEST_TEXT "${R6_MANIFEST_TEXT}")
  file(WRITE ${CMAKE_CURRENT_BINARY_DIR}/unlockall.asinvoker.manifest "${R6_MANIFEST_TEXT}")
  set(R6_MANIFEST ${CMAKE_CURRENT_BINARY_DIR}/unlockall.asinvoker.manifest)
else()
  set(R6_MANIFEST ${CMAKE_CURRENT_SOURCE_DIR}/assets/windows/unlockall.manifest)
endif()
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/assets/windows/unlockall.rc.in
  ${CMAKE_CURRENT_BINARY_DIR}/unlockall.rc @ONLY)
set(APP_SOURCES
  ${APP_DIR}/main.cpp
  ${APP_DIR}/gui/d3d.cpp
  ${APP_DIR}/gui/input.cpp
  ${APP_DIR}/gui/menu.cpp
  ${APP_DIR}/gui/overlay.cpp
  ${APP_DIR}/gui/target.cpp
  ${APP_DIR}/gui/unlock.cpp
  ${APP_DIR}/log/keep.cpp
  ${APP_DIR}/log/log.cpp
  ${APP_DIR}/log/sys.cpp
  ${APP_DIR}/log/zip.cpp
  ${APP_DIR}/mem/emu.cpp
  ${APP_DIR}/mem/memory.cpp
  ${APP_DIR}/mem/paths.cpp
  ${APP_DIR}/mem/shadow.cpp
  ${APP_DIR}/mem/triton.cpp
  ${APP_DIR}/mem/branch.cpp
  ${APP_DIR}/qb/fault.cpp
  ${APP_DIR}/qb/scan.cpp
  ${APP_DIR}/qb/image.cpp
  ${APP_DIR}/qb/fields.cpp
  ${APP_DIR}/qb/alias.cpp
  ${APP_DIR}/qb/exit.cpp
  ${APP_DIR}/qb/registry.cpp
  ${APP_DIR}/unlock/cache.cpp
  ${APP_DIR}/unlock/catalog.cpp
  ${APP_DIR}/unlock/discover.cpp
  ${APP_DIR}/unlock/inventory.cpp
  ${APP_DIR}/unlock/job.cpp
  ${APP_DIR}/unlock/json.cpp
  ${APP_DIR}/unlock/profile.cpp
  ${APP_DIR}/unlock/reconnect.cpp
  ${APP_DIR}/unlock/route.cpp
  ${APP_DIR}/unlock/server.cpp
  ${APP_DIR}/unlock/update.cpp
  ${CMAKE_CURRENT_BINARY_DIR}/unlockall.rc
)

add_executable(unlockall WIN32 ${APP_SOURCES})
target_include_directories(unlockall PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/uwu ${CMAKE_CURRENT_SOURCE_DIR}/assets/windows)
target_compile_definitions(unlockall PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0a00 _CRT_SECURE_NO_WARNINGS
)
target_link_libraries(unlockall PRIVATE triton zydis capstone imgui miniz
  bcrypt crypt32 iphlpapi ws2_32 advapi32 shell32 ole32 psapi
  d3d11 d3dcompiler dwmapi dcomp dxgi user32 gdi32 uuid
)
if(MINGW)
  target_compile_options(unlockall PRIVATE -municode)
  target_link_options(unlockall PRIVATE -municode -static-libgcc -static-libstdc++ -static)
endif()
set_property(TARGET unlockall PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")

# loader (console app: installs + starts lifus.sys, then launches unlockall as admin)
add_executable(loader WIN32 ${APP_DIR}/loader/loader.cpp)
target_include_directories(loader PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/uwu)
target_compile_definitions(loader PRIVATE
  UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX _WIN32_WINNT=0x0a00 _CRT_SECURE_NO_WARNINGS
)
target_link_libraries(loader PRIVATE shlwapi shell32)
if(MINGW)
  target_compile_options(loader PRIVATE -municode)
  target_link_options(loader PRIVATE -municode -static-libgcc -static-libstdc++ -static)
endif()
set_property(TARGET loader PROPERTY VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}")
