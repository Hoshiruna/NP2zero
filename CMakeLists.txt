cmake_minimum_required(VERSION 3.15)

# CMake loads the toolchain during project().
if(CMAKE_HOST_WIN32 AND NOT DEFINED CMAKE_TOOLCHAIN_FILE AND NOT DEFINED ENV{CMAKE_TOOLCHAIN_FILE})
	if(DEFINED ENV{VCPKG_ROOT})
		set(CMAKE_TOOLCHAIN_FILE "$ENV{VCPKG_ROOT}/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "vcpkg toolchain")
	elseif(DEFINED ENV{VCINSTALLDIR} AND EXISTS "$ENV{VCINSTALLDIR}/vcpkg/scripts/buildsystems/vcpkg.cmake")
		set(CMAKE_TOOLCHAIN_FILE "$ENV{VCINSTALLDIR}/vcpkg/scripts/buildsystems/vcpkg.cmake" CACHE FILEPATH "vcpkg toolchain")
	endif()
endif()

project(
	NP2kai
	VERSION 0.86.0.22
	DESCRIPTION "NEC PC-98x1 and EPSON PC-x86 emulator"
	HOMEPAGE_URL "https://domisan.sakura.ne.jp/article/np2kai/np2kai.html"
	LANGUAGES C CXX
)

cmake_policy(SET CMP0076 NEW)
list(APPEND CMAKE_MODULE_PATH "${NP2kai_SOURCE_DIR}/cmake")

# PkgConfig
find_package(PkgConfig REQUIRED)

# Windows
if(WIN32 OR WIN64 OR MSVC_VERSION OR MINGW OR MSYS OR CYGWIN)
  set(NP2kai_Windows true)
endif()

# Git
find_package(Git)

# Does git work?
execute_process(COMMAND ${GIT_EXECUTABLE} version RESULT_VARIABLE git_result OUTPUT_QUIET ERROR_QUIET)
if(NOT git_result EQUAL 0)
	message(FATAL_ERROR "Need the Git command to build NP2kai.")
endif()

# NP2kai Git version
# Fall back on the cmake project version if no tag is defined or found (cloned repo)
if(DEFINED ENV{NP2KAI_VERSION})
	set(NP2kai_GIT_TAG $ENV{NP2KAI_VERSION})
else()
	execute_process(COMMAND ${GIT_EXECUTABLE} describe --tags --abbrev=0 OUTPUT_VARIABLE NP2kai_GIT_TAG OUTPUT_STRIP_TRAILING_WHITESPACE OUTPUT_QUIET ERROR_QUIET RESULT_VARIABLE git_result)
	#message(${git_result})
	if(NOT git_result EQUAL 0)
		if(NOT DEFINED CMAKE_PROJECT_VERSION)
			message(FATAL_ERROR "Need a Git tag to build NP2kai. Try setting NP2KAI_VERSION or add a tag: git tag -a TAG -m DESC")
		else()
			set(NP2kai_GIT_TAG ${CMAKE_PROJECT_VERSION})
		endif()
	endif()
endif()
if(DEFINED ENV{NP2KAI_HASH})
	set(NP2kai_GIT_HASH $ENV{NP2KAI_HASH})
else()
	execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short HEAD OUTPUT_VARIABLE NP2kai_GIT_HASH OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE git_result)
	if(NOT git_result EQUAL 0)
		set(NP2kai_GIT_HASH "unknown")
	endif()
endif()
if(NOT NP2kai_GIT_TAG)
#	message(FATAL_ERROR "Need a Git tag to build NP2kai.")
endif()
if(NOT NP2kai_GIT_HASH)
	message(FATAL_ERROR "Need a Git commit hash to build NP2kai.")
endif()
set(NP2kai_GIT_VERSION "${NP2kai_GIT_TAG} ${NP2kai_GIT_HASH}")


message("*** NP2kai version is ${NP2kai_GIT_TAG} ${NP2kai_GIT_HASH}")

# NP2kai include dirs
list(APPEND NP2kai_common_include_dirs
	"${NP2kai_SOURCE_DIR}/src"
	"${NP2kai_SOURCE_DIR}/src/core"
	"${NP2kai_SOURCE_DIR}/platform/shared"
)

list(APPEND NP2kai_normal_include_dirs "${NP2kai_SOURCE_DIR}/src/cpu/i286c")

list(APPEND NP2kai_ia32_include_dirs "${NP2kai_SOURCE_DIR}/src/cpu/i386c" "${NP2kai_SOURCE_DIR}/src/cpu/i386c/ia32")

list(APPEND NP2kai_SDL_include_dirs "${NP2kai_SOURCE_DIR}/platform/sdl/host" "${NP2kai_SOURCE_DIR}/platform/sdl")
list(APPEND NP2kai_SDL_Windows_include_dirs ${NP2kai_SDL_include_dirs} "${NP2kai_SOURCE_DIR}/platform/sdl/windows")
list(APPEND NP2kai_SDL_UNIX_include_dirs ${NP2kai_SDL_include_dirs} "${NP2kai_SOURCE_DIR}/platform/sdl/unix")

list(APPEND NP2kai_Windows_include_dirs
	"${NP2kai_SOURCE_DIR}/platform/win32"
	"${NP2kai_SOURCE_DIR}/platform/win32/misc"
	"${NP2kai_SOURCE_DIR}/src/common"
	"${NP2kai_SOURCE_DIR}/src/common/generic"
	"${NP2kai_SOURCE_DIR}/src/memory"
	"${NP2kai_SOURCE_DIR}/src/devices/io"
	"${NP2kai_SOURCE_DIR}/src/devices/cbus"
	"${NP2kai_SOURCE_DIR}/src/video/vram"
	"${NP2kai_SOURCE_DIR}/src/audio"
)

# NP2kai sources
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/platform/shared/audio/playback.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/calendar.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/debug/debugsnapshot.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/keystat.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/nevent.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/pccore.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/np2_session.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/statsave.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/timing.c")
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/firmware/bios/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/devices/cbus/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/eucsjis.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/eucucs2.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/jisucs2.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/sjiseuc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/sjisucs2.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/tcswap16.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/tcswap32.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/ucs2sjis.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/ucs2ucs4.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/ucs2utf8.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/ucs4ucs2.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/ucs4utf8.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/utf8ucs2.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/utf8ucs4.c")
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/common/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/cd/cdd_ccd.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/cd/cdd_cue.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/cd/cdd_iso.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/cd/cdd_mds.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/cd/cdd_nrg.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/cd/cdd_libcdio.c")
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/fd/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/fdd/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/video/font/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/cmjasts.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/cmndraw.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/cmver.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/dipswbmp.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/hostdrv.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/hostdrvs.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/hostdrv9x.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/hostdrvnt.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/hostdrvwincompat.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/keydisp.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/memdbg32.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/np2info.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/softkbd.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/generic/unasm.c")
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/devices/io/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/firmware/lio/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/memory/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/adpcmc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/adpcmg.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/beepc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/beepg.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/cs4231c.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/cs4231g.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/ct1741c.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/ct1741g.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/fmboard.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/oplgenc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/oplgeng.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/opngenc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/opngeng.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/opntimer.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/pcm86c.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/pcm86g.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/pcmmix.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/psggenc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/psggeng.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/rhythmc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/s98.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/sndcsec.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/sound.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/soundrom.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/ymzadpcmc.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/ymzadpcmg.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/tms3631c.c")
list(APPEND NP2kai_common_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/tms3631g.c")
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/fmgen/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/fmgen/*.cpp")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/getsnd/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/mame/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/mamebsd/*.cpp")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/vermouth/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/core/trap/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/video/vram/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/video/wab/*.c")
list(APPEND NP2kai_common_sources ${NP2kai_temp})

list(APPEND NP2kai_normal_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/debug/debugsub.c")
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i286c/*.c")
list(APPEND NP2kai_normal_sources ${NP2kai_temp})

list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/core/debug/debugsub386.c")
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/*.c")
list(APPEND NP2kai_ia32_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/*.c")
list(APPEND NP2kai_ia32_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/*.c")
list(APPEND NP2kai_ia32_sources ${NP2kai_temp})
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/fpu/fpdummy.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/fpu/fpemul_dosbox.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/fpu/fpemul_dosbox2.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/fpu/fpemul_softfloat.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/fpu/fpemul_softfloat3.cpp")
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/fpu/softfloat/*.c")
list(APPEND NP2kai_ia32_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/fpu/softfloat3/*.c")
list(APPEND NP2kai_ia32_sources ${NP2kai_temp})
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/mmx/3dnow.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/mmx/mmx.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/sse/sse.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/sse2/sse2.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/sse3/sse3.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/ssse3/ssse3.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/sse4/sse4_1.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/sse4/sse4_2.c")
list(APPEND NP2kai_ia32_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386c/ia32/instructions/sse4a/sse4a.c")
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/cpu/i386hax/*.c")
list(APPEND NP2kai_HAXM_sources ${NP2kai_temp})

file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/sdl/host/*.c")
list(APPEND NP2kai_SDL_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/sdl/menu/*.c")
list(APPEND NP2kai_SDL_sources ${NP2kai_temp})
list(APPEND NP2kai_SDL_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/common/codecnv/textcnv.c")
list(APPEND NP2kai_SDL_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/opl3.c")
list(APPEND NP2kai_SDL_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/audio/opna.c")
list(APPEND NP2kai_SDL_Windows_sources "${CMAKE_CURRENT_SOURCE_DIR}/platform/sdl/windows/main.c")
list(APPEND NP2kai_SDL_UNIX_sources "${CMAKE_CURRENT_SOURCE_DIR}/platform/sdl/unix/main.c")

list(APPEND NP2kai_Windows_sources "${CMAKE_CURRENT_SOURCE_DIR}/src/storage/diskimage/cd/cdd_real.c")
#file(GLOB_RECURSE NP2kai_temp "platform/win32/*.c" "platform/win32/*.cpp")
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/commng/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/commng/wintab/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/debuguty/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/dialog/*.c" "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/dialog/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/ext/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/misc/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/resources/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
file(GLOB NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/subwnd/*.cpp")
list(APPEND NP2kai_Windows_sources ${NP2kai_temp})
list(APPEND NP2kai_Windows_sources "${CMAKE_CURRENT_SOURCE_DIR}/platform/win32/resources/1252/np2.rc")

# NP2kai definitions
list(APPEND NP2kai_common_definitions "BIOS_IO_EMULATION" "OSLANG_UTF8" "SUPPORT_8BPP" "SUPPORT_16BPP" "SUPPORT_24BPP" "SUPPORT_32BPP" "SUPPORT_CL_GD5430" "SUPPORT_CRT15KHZ" "SUPPORT_FAST_MEMORYCHECK" "SUPPORT_FMGEN" "SUPPORT_GPIB" "SUPPORT_HRTIMER" "SUPPORT_KAI_IMAGES" "SUPPORT_LARGE_HDD" "SUPPORT_NORMALDISP" "SUPPORT_PC9861K" "SUPPORT_PX" "SUPPORT_RESUME" "SUPPORT_RS232C_FIFO" "SUPPORT_S98" "SUPPORT_EMU_SOUNDBIOS" "SUPPORT_SCSI" "SUPPORT_HOSTDRV" "SUPPORT_SMPU98" "SUPPORT_SOFTKBD=0" "SUPPORT_SOUND_SB16" "SUPPORT_STATSAVE=10" "SUPPORT_UTF8" "SUPPORT_V30EXT" "SUPPORT_V30ORIGINAL" "SUPPORT_VIDEOFILTER" "SUPPORT_VPCVHD" "SUPPORT_WAB" "USE_MAME" "USE_MAME_BSD" "VAEG_FIX" "VERMOUTH_LIB" "SUPPORT_PNG")

set(NP2kai_normal_definitions "")

list(APPEND NP2kai_extra_definitions "SUPPORT_SMPU98" "SUPPORT_NVL_IMAGES")

list(APPEND NP2kai_ia32_definitions "CPUCORE_IA32" "IA32_PAGING_EACHSIZE" "IA32_REBOOT_ON_PANIC" "SUPPORT_CRT31KHZ" "SUPPORT_PC9801_119" "SUPPORT_PC9821" "SUPPORT_IDEIO" "SUPPORT_LARGE_MEMORY" "SUPPORT_FPU_DOSBOX2_COMPATIBLE" "SUPPORT_PEGC" "SUPPORT_VGA_MODEX" "SUPPORT_GAMEPORT" "SUPPORT_IDEIO_48BIT" "SUPPORT_FPU_SOFTFLOAT3" "SUPPORT_PCI" "USE_FPU" "USE_MMX" "USE_3DNOW" "USE_SSE" "USE_SSE2" "USE_SSE3" "USE_SSSE3" "USE_SSE4_1" "USE_SSE4_2" "USE_SSE4A" "USE_TSC" "USE_FASTPAGING" "USE_VME" "SUPPORT_MEMDBG32")
if(WIN32)
  list(APPEND NP2kai_ia32_definitions "USE_CPU_MODRMPREFETCH" "USE_CPU_INLINEINST" "USE_CPU_DIRECTREG" "USE_CPU_EIPMASK")
endif()

list(APPEND NP2kai_SDL_definitions "NP2_SDL" "SUPPORT_BMS")
if(NP2kai_Windows)
	list(APPEND NP2kai_LinkBreak_definitions "OSLINEBREAK_CRLF")
else()
	list(APPEND NP2kai_LinkBreak_definitions "OSLINEBREAK_LF")
endif()

list(APPEND NP2kai_Windows_definitions "NP2_WIN" "USE_RESOURCE_BMP" "SUPPORT_MULTITHREAD")

# build option
option(BUILD_I286 "Build normal(i286 older) NP2" OFF)
option(USE_HAXM "Use HAXM" OFF)
option(USE_NETWORK "Use Network" ON)
option(USE_ASYNCCPU "Use AsyncCPU" OFF)
option(USE_VST3SDK "Use VST3SDK" OFF)

option(USE_DOSBOX_FPU "Enable the two DOSBox FPU backends for IA-32 (GPL-2.0-or-later)" OFF)
if(USE_DOSBOX_FPU)
	list(APPEND NP2kai_ia32_definitions SUPPORT_FPU_DOSBOX SUPPORT_FPU_DOSBOX2)
endif()

# Platform-specific port selection
if(MSVC)
	set(BUILD_WINDOWS ON)
	set(BUILD_SDL OFF)
	option(BUILD_DLL "Build as DLL" ON)
else()
	option(BUILD_SDL "Build SDL port" ON)
	set(BUILD_WINDOWS OFF)
endif()

# HAXM detection
if(NOT CMAKE_CROSSCOMPILING)
	if(WIN32)
		if(EXISTS "\\\\.\\HAX")
			set(HAXM_FOUND TRUE)
		endif()
	else()
		# cmake's EXISTS does not detect character devices, so use shell test
		execute_process(COMMAND test -e /dev/HAX RESULT_VARIABLE _hax_test_result)
		if(_hax_test_result EQUAL 0)
			set(HAXM_FOUND TRUE)
		endif()
		unset(_hax_test_result)
	endif()
	if(HAXM_FOUND OR USE_HAXM)
		set(BUILD_HAXM ON)
		message("-- HAXM found or requested")
	else()
		set(BUILD_HAXM OFF)
	endif()
endif()

# VST3 SDK auto-detection if not specified
if(NOT DEFINED USE_VST3SDK)
	if(EXISTS "${NP2kai_SOURCE_DIR}/third_party/vst3sdk/CMakeLists.txt")
		set(USE_VST3SDK ON)
	endif()
endif()

# build type
if(NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE "RelWithDebInfo")
endif()
if(NOT MSVC)
	# Compiler options shared by C and C++ sources.
	set(COMMON_C_FLAGS "-Wno-implicit-function-declaration -Wno-incompatible-pointer-types -Wno-int-conversion")
	set(COMMON_CXX_FLAGS "${COMMON_C_FLAGS} -fno-sized-deallocation")
	set(CMAKE_CXX_FLAGS_DEBUG "-O0 -g -Wall -DDEBUG -DTRACE ${COMMON_CXX_FLAGS}")
	set(CMAKE_CXX_FLAGS_RELEASE "-O2 -Wall -DNDEBUG ${COMMON_CXX_FLAGS}")
	set(CMAKE_CXX_FLAGS_MINSIZEREL "-Os -Wall")
	set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "-Og -g -Wall -DNDEBUG")
	set(CMAKE_C_FLAGS ${COMMON_C_FLAGS})
endif()

# function
if(USE_NETWORK)
	list(APPEND NP2kai_Network_definitions "SUPPORT_NET" "SUPPORT_LGY98")
	file(GLOB_RECURSE NP2kai_temp "${CMAKE_CURRENT_SOURCE_DIR}/src/devices/network/*.c")
	list(APPEND NP2kai_Network_sources ${NP2kai_temp})
endif()

if(USE_ASYNCCPU)
	list(APPEND NP2kai_common_definitions "SUPPORT_ASYNC_CPU")
endif()


# math
if(NOT NP2kai_Windows)
	list(APPEND lib_math_libraries m)
endif()

# dynamic link
if(NOT NP2kai_Windows)
	list(APPEND lib_dl_libraries ${CMAKE_DL_LIBS})
endif()

find_package(SDL3 3.2 CONFIG REQUIRED)
if(BUILD_SDL)
	find_package(SDL3_ttf CONFIG REQUIRED)
	list(APPEND lib_SDL_ttf_definitions "SUPPORT_SDL_TTF")
endif()

# libpng
find_package(PNG REQUIRED)

# libcdio
pkg_check_modules(LIBCDIO libcdio)
if(LIBCDIO_FOUND)
	list(APPEND libcdio_definitions "SUPPORT_LIBCDIO")
else()
	message("-- Not found: libcdio (CD image support disabled)")
endif()

# libusb
if(NOT MSVC_VERSION)  # temporaly
if(USE_USB)
	pkg_check_modules(LIBUSB_1 REQUIRED libusb-1.0)
	list(APPEND libusb_1_definitions "SUPPORT_USB")
endif()
endif()

# cmd-f to toggle fullscreen mode
if(CMAKE_HOST_APPLE)
	add_compile_definitions(CMD_F_FSTOGGLE)
endif()

# HAXM
if(NOT CMAKE_CROSSCOMPILING)
	if(NP2kai_Windows)
		if(EXISTS "\\\\.\\HAX")
			set(HAXM true)
		endif()
	else()
		# cmake's EXISTS does not detect character devices, so use shell test
		execute_process(COMMAND test -e /dev/HAX RESULT_VARIABLE _hax_test_result)
		if(_hax_test_result EQUAL 0)
			set(HAXM true)
		endif()
		unset(_hax_test_result)
	endif()
	if(HAXM)
		message("-- Found HAXM")
	else()
		if(USE_HAXM)
			message(FATAL_ERROR "-- Not found: HAXM")
		else()
			message("-- Not found: HAXM")
		endif()
	endif()
	if(HAXM OR USE_HAXM)
		list(APPEND NP2kai_HAXM_definitions "SUPPORT_IA32_HAXM" "USE_CUSTOM_HOOKINST")
	endif()
endif()

# VST3 SDK
if(USE_VST3SDK)
	find_path(VST3SDK_CMAKE "README.md" "cmake/vst3_cmake")
	if(NOT VST3SDK)
		execute_process(COMMAND ${GIT_EXECUTABLE} submodule update --init --recursive ${NP2kai_SOURCE_DIR}/cmake/vst3_cmake)
	endif()
	set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${NP2kai_SOURCE_DIR}/cmake/vst3_cmake/modules")
	find_path(VST3SDK "CMakeLists.txt" "${NP2kai_SOURCE_DIR}/third_party/vst3sdk")
	if(NOT VST3SDK)
		execute_process(COMMAND ${GIT_EXECUTABLE} submodule update --init --recursive ${NP2kai_SOURCE_DIR}/third_party/vst3sdk)
	endif()
	add_subdirectory("third_party/vst3sdk")
	list(APPEND lib_vst3sdk_libraries "vst3sdk")
endif()

# target base
add_library(NP2kai_bbase INTERFACE)
target_compile_definitions(NP2kai_bbase INTERFACE ${NP2kai_common_definitions} "NP2KAI_GIT_TAG=\"${NP2kai_GIT_TAG}\"" "NP2KAI_GIT_HASH=\"${NP2kai_GIT_HASH}\"")
target_include_directories(NP2kai_bbase INTERFACE ${NP2kai_common_include_dirs})
target_sources(NP2kai_bbase INTERFACE ${NP2kai_common_sources})
# Force compiler.h as the first include for all C translation units to fix
# alphabetically-sorted include order introduced in recent upstream merges.
if(MSVC)
	target_compile_options(NP2kai_bbase INTERFACE "$<$<COMPILE_LANGUAGE:C>:/FIcompiler.h>")
else()
	target_compile_options(NP2kai_bbase INTERFACE "$<$<COMPILE_LANGUAGE:C>:-include;compiler.h>")
endif()

add_library(np2_runtime STATIC
	platform/shared/runtime/np2_tickcount.c
	platform/shared/runtime/np2_thread.c
	platform/shared/runtime/np2_waitqueue.c
)
add_library(np2_audio STATIC platform/shared/audio/np2_audio.c)
foreach(module IN ITEMS np2_runtime np2_audio)
	target_link_libraries(${module} PUBLIC SDL3::SDL3)
	target_compile_features(${module} PRIVATE c_std_99)
	if(MSVC)
		if(CMAKE_BUILD_TYPE STREQUAL "Debug")
			set_property(TARGET ${module} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreadedDebug")
		else()
			set_property(TARGET ${module} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded")
		endif()
	endif()
endforeach()
target_link_libraries(NP2kai_bbase INTERFACE np2_audio np2_runtime)
if(NP2kai_Windows AND NOT MSVC_VERSION)
	target_link_libraries(NP2kai_bbase INTERFACE stdc++)
endif()
target_link_libraries(NP2kai_bbase INTERFACE PNG::PNG)

add_library(NP2kai_base INTERFACE)
target_compile_definitions(NP2kai_base INTERFACE ${NP2kai_normal_definitions})
target_include_directories(NP2kai_base INTERFACE ${NP2kai_normal_include_dirs})
target_sources(NP2kai_base INTERFACE ${NP2kai_normal_sources})
target_link_libraries(NP2kai_base INTERFACE NP2kai_bbase)

add_library(NP21kai_base INTERFACE)
target_compile_definitions(NP21kai_base INTERFACE ${NP2kai_ia32_definitions})
target_include_directories(NP21kai_base INTERFACE ${NP2kai_ia32_include_dirs})
target_sources(NP21kai_base INTERFACE ${NP2kai_ia32_sources})
target_link_libraries(NP21kai_base INTERFACE NP2kai_bbase)

add_library(NP21kai_HAXM_base INTERFACE)
target_compile_definitions(NP21kai_HAXM_base INTERFACE ${NP2kai_HAXM_definitions})
target_sources(NP21kai_HAXM_base INTERFACE ${NP2kai_HAXM_sources})
target_link_libraries(NP21kai_HAXM_base INTERFACE NP21kai_base)

if(BUILD_SDL)
	add_library(np2_input STATIC platform/sdl/input/np2_input.c platform/sdl/input/gamepad.c)
	target_link_libraries(np2_input PUBLIC SDL3::SDL3)
	target_compile_features(np2_input PRIVATE c_std_99)

	add_library(np2_video STATIC platform/sdl/video/np2_video.c)
	target_link_libraries(np2_video PUBLIC SDL3::SDL3)
	target_compile_features(np2_video PRIVATE c_std_99)

	add_library(NP2kai_SDL3_base INTERFACE)
	target_link_libraries(NP2kai_SDL3_base INTERFACE np2_video np2_input)
	target_sources(NP2kai_SDL3_base INTERFACE ${NP2kai_SDL_sources} ${NP2kai_Network_sources})
	target_compile_definitions(NP2kai_SDL3_base INTERFACE ${NP2kai_SDL_definitions} "USE_SDL=3" ${lib_SDL_ttf_definitions} ${NP2kai_extra_definitions} ${NP2kai_LinkBreak_definitions} ${NP2kai_Network_definitions} ${libcdio_definitions} ${libusb_1_definitions})
	target_include_directories(NP2kai_SDL3_base INTERFACE ${LIBCDIO_INCLUDE_DIRS} ${LIBUSB_1_INCLUDE_DIRS} ${lib_vst3sdk_include_dirs})
	if(MINGW OR MSYS OR CYGWIN)
		target_link_libraries(NP2kai_SDL3_base INTERFACE ${lib_math_libraries} ${lib_vst3sdk_libraries} SDL3::SDL3 SDL3_ttf::SDL3_ttf ${LIBCDIO_LINK_LIBRARIES} ${LIBUSB_1_LINK_LIBRARIES} ${lib_dl_libraries} dxguid winmm mad)
	else()
		target_link_libraries(NP2kai_SDL3_base INTERFACE ${lib_math_libraries} ${lib_vst3sdk_libraries} SDL3::SDL3 SDL3_ttf::SDL3_ttf ${LIBCDIO_LINK_LIBRARIES} ${LIBUSB_1_LINK_LIBRARIES} ${lib_dl_libraries})
	endif()
endif()

if(MSVC_VERSION)
	add_subdirectory(platform/win32/resources/932)
	add_subdirectory(platform/win32/resources/936)
	add_subdirectory(platform/win32/resources/950)
	add_subdirectory(platform/win32/resources/1252)

	add_library(NP2kai_Windows_base INTERFACE)
	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
		target_compile_options(NP2kai_Windows_base INTERFACE /utf-8 /GS /MTd)
	else()
		target_compile_options(NP2kai_Windows_base INTERFACE /utf-8 /GS /MT)
	endif()
	target_compile_definitions(NP2kai_Windows_base INTERFACE ${NP2kai_Windows_definitions} ${NP2kai_extra_definitions} ${NP2kai_LinkBreak_definitions} ${NP2kai_Network_definitions} ${libcdio_definitions} ${libusb_1_definitions})
	target_include_directories(NP2kai_Windows_base INTERFACE ${NP2kai_Windows_include_dirs} ${LIBCDIO_INCLUDE_DIRS} ${Libusb1_INCLUDE_DIRS} ${lib_vst3sdk_include_dirs})
	target_sources(NP2kai_Windows_base INTERFACE ${NP2kai_Windows_sources} ${NP2kai_Network_sources})
	if(CMAKE_BUILD_TYPE STREQUAL "Debug")
		target_link_libraries(NP2kai_Windows_base INTERFACE winmm shlwapi comctl32 atls libcmtd libucrtd libvcruntimed libcpmtd dxguid d3d9 ddraw dinput8 ws2_32 ${LIBCDIO_LINK_LIBRARIES} ${LIBUSB_1_LINK_LIBRARIES} ${lib_vst3sdk_libraries})
	else()
		target_link_libraries(NP2kai_Windows_base INTERFACE winmm shlwapi comctl32 atls libcmt libucrt libvcruntime libcpmt dxguid d3d9 ddraw dinput8 ws2_32 ${LIBCDIO_LINK_LIBRARIES} ${LIBUSB_1_LINK_LIBRARIES} ${lib_vst3sdk_libraries})
	endif()
endif()
if(BUILD_SDL)
	if(NP2kai_Windows)
		list(APPEND NP2kai_target_include_dirs ${NP2kai_SDL_Windows_include_dirs})
		list(APPEND NP2kai_target_sources ${NP2kai_SDL_Windows_sources})
	else()
		list(APPEND NP2kai_target_include_dirs ${NP2kai_SDL_UNIX_include_dirs})
		list(APPEND NP2kai_target_sources ${NP2kai_SDL_UNIX_sources})
	endif()

	set_target_properties(np2_audio np2_input np2_runtime np2_video PROPERTIES
		POSITION_INDEPENDENT_CODE ON
		C_VISIBILITY_PRESET hidden
	)
	add_library(np2_host SHARED EXCLUDE_FROM_ALL)
	target_compile_definitions(np2_host PRIVATE NP2_HOST_SHARED SDL_MAIN_HANDLED SUPPORT_WAVEREC SUPPORT_ASYNC_CPU SUPPORT_KEYDISP)
	target_include_directories(np2_host PRIVATE ${NP2kai_target_include_dirs})
	if(BUILD_I286)
		target_link_libraries(np2_host PRIVATE NP2kai_base NP2kai_SDL3_base)
	else()
		target_link_libraries(np2_host PRIVATE NP21kai_base NP2kai_SDL3_base)
	endif()
	set_target_properties(np2_host PROPERTIES
		C_VISIBILITY_PRESET hidden
		CXX_VISIBILITY_PRESET hidden
		VISIBILITY_INLINES_HIDDEN ON
	)
	if(WIN32)
		target_link_libraries(np2_host PRIVATE comctl32)
		set_target_properties(np2_host PROPERTIES PREFIX "")
	endif()

	# Only the optional desktop controller needs the .NET SDK.
	add_custom_target(np2_avalonia
		COMMAND dotnet publish "${CMAKE_CURRENT_SOURCE_DIR}/platform/avalonia/NP2.Desktop.csproj"
			--configuration Release --output "${CMAKE_CURRENT_BINARY_DIR}/avalonia"
			"-p:NP2HostPath=$<TARGET_FILE:np2_host>"
		VERBATIM
	)
	add_dependencies(np2_avalonia np2_host)

	add_executable(sdlnp2kai ${NP2kai_target_sources})
	target_include_directories(sdlnp2kai PUBLIC ${NP2kai_target_include_dirs})
	target_link_libraries(sdlnp2kai NP2kai_base NP2kai_SDL3_base)

	add_executable(sdlnp21kai ${NP2kai_target_sources})
	target_include_directories(sdlnp21kai PUBLIC ${NP2kai_target_include_dirs})
	target_link_libraries(sdlnp21kai NP21kai_base NP2kai_SDL3_base)

	add_executable(sdlnp21kai_HAXM ${NP2kai_target_sources})
	target_include_directories(sdlnp21kai_HAXM PUBLIC ${NP2kai_target_include_dirs})
	target_link_libraries(sdlnp21kai_HAXM NP21kai_HAXM_base NP2kai_SDL3_base)

	if(BUILD_I286)
		set_target_properties(sdlnp21kai sdlnp21kai_HAXM PROPERTIES EXCLUDE_FROM_ALL TRUE)
		install(TARGETS sdlnp2kai RUNTIME DESTINATION bin)
	else()
		set_target_properties(sdlnp2kai PROPERTIES EXCLUDE_FROM_ALL TRUE)
		install(TARGETS sdlnp21kai RUNTIME DESTINATION bin)
		if(BUILD_HAXM)
			install(TARGETS sdlnp21kai_HAXM RUNTIME DESTINATION bin)
		else()
			set_target_properties(sdlnp21kai_HAXM PROPERTIES EXCLUDE_FROM_ALL TRUE)
		endif()
	endif()
endif()

if(MSVC)
	add_executable(NP2kai_windows WIN32 ${NP2kai_Windows_sources})
	target_link_libraries(NP2kai_windows NP2kai_base NP2kai_Windows_base)

	add_executable(NP21kai_windows WIN32 ${NP2kai_Windows_sources})
	target_link_libraries(NP21kai_windows NP21kai_base NP2kai_Windows_base)

	add_executable(NP21kai_HAXM_windows WIN32 ${NP2kai_Windows_sources})
	target_link_libraries(NP21kai_HAXM_windows NP21kai_HAXM_base NP2kai_Windows_base)

	if(BUILD_DLL)
		add_library(NP2kai_dll SHARED ${NP2kai_Windows_sources})
		target_link_libraries(NP2kai_dll NP2kai_base NP2kai_Windows_base)
		set_target_properties(NP2kai_dll PROPERTIES OUTPUT_NAME "NP2kai")

		add_library(NP21kai_dll SHARED ${NP2kai_Windows_sources})
		target_link_libraries(NP21kai_dll NP21kai_base NP2kai_Windows_base)
		set_target_properties(NP21kai_dll PROPERTIES OUTPUT_NAME "NP21kai")
	endif()

	if(NOT BUILD_I286)
		set_target_properties(NP2kai_windows PROPERTIES EXCLUDE_FROM_ALL true)
		if(BUILD_DLL)
			set_target_properties(NP2kai_dll PROPERTIES EXCLUDE_FROM_ALL true)
		endif()
	else()
		set_target_properties(NP21kai_windows PROPERTIES EXCLUDE_FROM_ALL true)
		set_target_properties(NP21kai_HAXM_windows PROPERTIES EXCLUDE_FROM_ALL true)
		if(BUILD_DLL)
			set_target_properties(NP21kai_dll PROPERTIES EXCLUDE_FROM_ALL true)
		endif()
	endif()
	if(NOT BUILD_HAXM)
		set_target_properties(NP21kai_HAXM_windows PROPERTIES EXCLUDE_FROM_ALL true)
	endif()
endif()
